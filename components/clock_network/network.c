#include "network_internal.h"

#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include "bootloader_random.h"
#include "esp_event.h"
#include "esp_hosted.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs_flash.h"

enum { OPEN_SETUP, CLOSE_SETUP, RESET_WIFI, CONNECT_WIFI, SCAN_WIFI };
enum { GOT_IP = BIT0, DISCONNECTED = BIT1, SCAN_DONE = BIT2, AP_READY = BIT3 };
typedef struct { unsigned action; clock_wifi_credentials_t credentials; } command_t;
static QueueHandle_t commands;
static EventGroupHandle_t events;
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static clock_network_status_t status;
static wifi_ap_record_t networks[20];
static unsigned network_count;
static esp_netif_t *ap;
static int64_t portal_deadline, close_after;
static bool scan_running;

void clock_network_random(void *data, unsigned size)
{
    // The P4 has no local radio to supply RNG entropy; use its internal entropy source.
    bootloader_random_enable();
    esp_fill_random(data, size);
    bootloader_random_disable();
}

static void message(const char *text)
{
    portENTER_CRITICAL(&lock);
    snprintf(status.message, sizeof(status.message), "%s", text);
    portEXIT_CRITICAL(&lock);
}

void clock_network_get_status(clock_network_status_t *destination)
{
    portENTER_CRITICAL(&lock);
    *destination = status;
    portEXIT_CRITICAL(&lock);
}

static bool submit(unsigned action, const clock_wifi_credentials_t *credentials)
{
    command_t command = {.action = action};
    if (credentials) command.credentials = *credentials;
    bool queued = commands && xQueueSend(commands, &command, 0) == pdTRUE;
    clock_secret_clear(&command, sizeof(command));
    return queued;
}

bool clock_network_configure(void) { return submit(OPEN_SETUP, NULL); }
bool clock_network_reset(void) { return submit(RESET_WIFI, NULL); }
bool clock_network_stop_setup(void) { return submit(CLOSE_SETUP, NULL); }
bool clock_network_scan(void) { return submit(SCAN_WIFI, NULL); }
bool clock_network_connect(const clock_wifi_credentials_t *credentials)
{
    return clock_credentials_valid(credentials) && submit(CONNECT_WIFI, credentials);
}

unsigned clock_network_scan_results(wifi_ap_record_t *records, unsigned capacity)
{
    portENTER_CRITICAL(&lock);
    unsigned count = network_count < capacity ? network_count : capacity;
    memcpy(records, networks, count * sizeof(*records));
    portEXIT_CRITICAL(&lock);
    return count;
}

static void synced(struct timeval *time)
{
    if (time->tv_sec < INT64_C(1577836800) || time->tv_sec >= INT64_C(4102444800)) return;
    int64_t sampled = esp_timer_get_time() - time->tv_usec;
    portENTER_CRITICAL(&lock);
    status.utc_seconds = time->tv_sec;
    status.sampled_at_us = sampled;
    status.time_valid = true;
    ++status.time_generation;
    portEXIT_CRITICAL(&lock);
}

static void event_handler(void *argument, esp_event_base_t base, int32_t id, void *data)
{
    (void)argument;
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = data;
        char ip[16];
        snprintf(ip, sizeof(ip), IPSTR, IP2STR(&event->ip_info.ip));
        portENTER_CRITICAL(&lock);
        status.connected = true;
        memcpy(status.ip, ip, sizeof(ip));
        portEXIT_CRITICAL(&lock);
        xEventGroupSetBits(events, GOT_IP);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        portENTER_CRITICAL(&lock);
        status.connected = false;
        status.ip[0] = 0;
        portEXIT_CRITICAL(&lock);
        xEventGroupSetBits(events, DISCONNECTED);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_SCAN_DONE) {
        xEventGroupSetBits(events, SCAN_DONE);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_AP_START) {
        xEventGroupSetBits(events, AP_READY);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_AP_STOP) {
        xEventGroupClearBits(events, AP_READY);
    }
}

static void stop_setup(void)
{
    clock_portal_stop();
    esp_wifi_set_mode(WIFI_MODE_STA);
    portENTER_CRITICAL(&lock);
    status.provisioning = false;
    clock_secret_clear(status.setup_password, sizeof(status.setup_password));
    portEXIT_CRITICAL(&lock);
    portal_deadline = close_after = 0;
}

static esp_err_t start_setup(void)
{
    clock_network_status_t current;
    clock_network_get_status(&current);
    portal_deadline = esp_timer_get_time() + INT64_C(600000000);
    close_after = 0;
    if (current.provisioning) return ESP_OK;
    wifi_config_t config = {0};
    uint8_t mac[6];
    esp_err_t err = esp_read_mac(mac, ESP_MAC_BASE);
    if (err != ESP_OK) return err;
    snprintf((char *)config.ap.ssid, sizeof(config.ap.ssid), "Eowyn-Clock-%02X%02X", mac[4], mac[5]);
    memcpy(config.ap.password, "fastcat1", sizeof("fastcat1"));
    config.ap.ssid_len = strlen((char *)config.ap.ssid);
    config.ap.authmode = WIFI_AUTH_WPA2_PSK;
    config.ap.max_connection = 3;
    config.ap.channel = 1;
    // Configure the protected AP while stopped, avoiding a transient open hotspot.
    err = esp_wifi_stop();
    xEventGroupClearBits(events, AP_READY);
    if (err == ESP_OK) err = esp_wifi_set_mode(WIFI_MODE_APSTA);
    if (err == ESP_OK) err = esp_wifi_set_config(WIFI_IF_AP, &config);
    if (err == ESP_OK) err = esp_wifi_start();
    if (err == ESP_OK && !(xEventGroupWaitBits(events, AP_READY, pdFALSE, pdFALSE,
                                               pdMS_TO_TICKS(5000)) & AP_READY)) {
        err = ESP_ERR_TIMEOUT;
    }
    if (err == ESP_OK) {
        portENTER_CRITICAL(&lock);
        status.provisioning = true;
        snprintf(status.setup_ssid, sizeof(status.setup_ssid), "%s", (char *)config.ap.ssid);
        memcpy(status.setup_password, config.ap.password, sizeof(status.setup_password));
        portEXIT_CRITICAL(&lock);
        err = clock_portal_start();
    }
    clock_secret_clear(&config, sizeof(config));
    if (err != ESP_OK) {
        stop_setup();
        message("Wi-Fi setup could not start. The clock continues offline.");
    } else {
        message("Join the setup Wi-Fi on your phone, then open http://192.168.4.1");
    }
    return err;
}

static esp_err_t connect_to(const clock_wifi_credentials_t *credentials)
{
    wifi_config_t config = {0};
    memcpy(config.sta.ssid, credentials->ssid, strlen(credentials->ssid));
    memcpy(config.sta.password, credentials->password, strlen(credentials->password));
    config.sta.pmf_cfg.capable = true;
    config.sta.threshold.authmode = credentials->password[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    esp_wifi_disconnect();
    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &config);
    clock_secret_clear(&config, sizeof(config));
    if (err == ESP_OK) err = esp_wifi_connect();
    return err;
}

static void worker(void *argument)
{
    (void)argument;
    message("Starting Wi-Fi...");
    esp_err_t err = nvs_flash_init();
    if (err != ESP_OK) goto unavailable;
    err = esp_netif_init();
    if (err != ESP_OK) goto unavailable;
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) goto unavailable;
    if (!esp_netif_create_default_wifi_sta() || !(ap = esp_netif_create_default_wifi_ap())) goto unavailable;
    esp_netif_set_hostname(esp_netif_get_handle_from_ifkey("WIFI_STA_DEF"), "eowyn-clock");
    err = esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, event_handler, NULL);
    if (err != ESP_OK) goto unavailable;
    err = esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, event_handler, NULL);
    if (err != ESP_OK) goto unavailable;
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&config);
    if (err != ESP_OK) goto unavailable;
    err = esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (err != ESP_OK) goto unavailable;
    err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (err != ESP_OK) goto unavailable;
    err = esp_wifi_start();
    if (err != ESP_OK) goto unavailable;
    esp_hosted_coprocessor_fwver_t version = {0};
    err = esp_hosted_get_coprocessor_fwversion(&version);
    if (err != ESP_OK || version.major1 != 2 || version.minor1 != 12) {
        message("C6 firmware mismatch; Wi-Fi disabled. Clock continues offline.");
        esp_wifi_stop();
        vTaskDelete(NULL);
        return;
    }
    err = clock_store_init();
    portENTER_CRITICAL(&lock);
    status.secure_storage = err == ESP_OK;
    status.ready = true;
    portEXIT_CRITICAL(&lock);
    esp_sntp_config_t ntp = ESP_NETIF_SNTP_DEFAULT_CONFIG("time.cloudflare.com");
    ntp.num_of_servers = 3;
    ntp.servers[1] = "time.google.com";
    ntp.servers[2] = "pool.ntp.org";
    ntp.start = false;
    ntp.sync_cb = synced;
    ntp.wait_for_sync = false;
    bool ntp_ready = esp_netif_sntp_init(&ntp) == ESP_OK;
    clock_wifi_credentials_t saved = {0}, active = {0};
    bool have_saved = clock_store_load(&saved) == ESP_OK;
    bool have_active = have_saved, candidate = false;
    int64_t candidate_deadline = 0, retry_at = 0;
    if (have_saved) {
        active = saved;
        connect_to(&active);
        retry_at = esp_timer_get_time() + INT64_C(30000000);
        message("Connecting to saved Wi-Fi...");
    } else {
        start_setup();
    }
#ifdef CLOCK_NETWORK_SELF_TEST
    extern void clock_network_smoke_test(void);
    clock_network_smoke_test();
#endif
    for (;;) {
        command_t command = {0};
        if (xQueueReceive(commands, &command, pdMS_TO_TICKS(100)) == pdTRUE) {
            switch (command.action) {
            case OPEN_SETUP: start_setup(); retry_at = 0; break;
            case CLOSE_SETUP: stop_setup(); message("Setup closed."); break;
            case RESET_WIFI:
                if (clock_store_reset() == ESP_OK) {
                    esp_wifi_disconnect();
                    clock_secret_clear(&saved, sizeof(saved));
                    clock_secret_clear(&active, sizeof(active));
                    have_saved = have_active = candidate = false;
                    command_t discarded;
                    while (xQueueReceive(commands, &discarded, 0) == pdTRUE) {
                        clock_secret_clear(&discarded, sizeof(discarded));
                    }
                    stop_setup();
                    start_setup();
                } else message("Could not forget saved Wi-Fi; credentials retained.");
                break;
            case CONNECT_WIFI:
                if (scan_running) { esp_wifi_scan_stop(); scan_running = false; }
                active = command.credentials;
                have_active = candidate = true;
                close_after = 0;
                connect_to(&active);
                candidate_deadline = esp_timer_get_time() + INT64_C(25000000);
                retry_at = candidate_deadline + INT64_C(30000000);
                message("Trying the selected network...");
                break;
            case SCAN_WIFI:
                if (!scan_running && !candidate) {
                    wifi_scan_config_t scan = {.show_hidden = true};
                    scan_running = esp_wifi_scan_start(&scan, false) == ESP_OK;
                }
                break;
            }
        }
        clock_secret_clear(&command, sizeof(command));
        EventBits_t bits = xEventGroupClearBits(events, GOT_IP | DISCONNECTED | SCAN_DONE);
        clock_network_status_t current;
        clock_network_get_status(&current);
        int64_t now = esp_timer_get_time();
        if (bits & SCAN_DONE) {
            wifi_ap_record_t results[20];
            uint16_t count = 20;
            if (esp_wifi_scan_get_ap_records(&count, results) == ESP_OK) {
                portENTER_CRITICAL(&lock);
                memcpy(networks, results, count * sizeof(*results));
                network_count = count;
                portEXIT_CRITICAL(&lock);
                ESP_LOGI("clock_network", "Scan completed: %u networks", count);
            }
            scan_running = false;
        }
        if ((bits & GOT_IP) && current.connected) {
            if (ntp_ready) esp_netif_sntp_start();
            if (candidate) {
                wifi_ap_record_t connected_ap;
                if (esp_wifi_sta_get_ap_info(&connected_ap) != ESP_OK ||
                    strncmp((char *)connected_ap.ssid, active.ssid, sizeof(connected_ap.ssid)) != 0) {
                    continue;
                }
                esp_err_t stored = clock_store_save(&active);
                if (stored == ESP_OK) { saved = active; have_saved = true; }
                message(stored == ESP_OK ? "Connected. Wi-Fi saved securely. Time synchronization started." :
                    "Connected for this session. Secure storage needs a hardware key; Wi-Fi was not saved.");
                candidate = false;
                close_after = current.provisioning ? now + INT64_C(15000000) : 0;
            } else message("Wi-Fi connected. Automatic Eastern Time synchronization is active.");
        }
        if (candidate && now >= candidate_deadline) {
            candidate = false;
            have_active = have_saved;
            clock_secret_clear(&active, sizeof(active));
            if (have_saved) { active = saved; connect_to(&active); }
            else esp_wifi_disconnect();
            message("Connection failed. Check the network/password and try again. Previous saved Wi-Fi was kept.");
        }
        if (!current.connected && have_active && !candidate && now >= retry_at) {
            connect_to(&active);
            retry_at = now + INT64_C(30000000);
            if (!current.provisioning) message("Wi-Fi unavailable; retrying. Clock continues offline.");
        }
        if (current.provisioning && ((close_after && now >= close_after) || now >= portal_deadline)) {
            stop_setup();
            if (!current.connected) message("Setup timed out. Open Wi-Fi in Options to try again.");
        }
    }
unavailable:
    ESP_LOGE("clock_network", "Network startup failed: %s", esp_err_to_name(err));
    message("Wi-Fi unavailable. Clock continues offline.");
    vTaskDelete(NULL);
}

void clock_network_start(void)
{
    if (commands) return;
    commands = xQueueCreate(4, sizeof(command_t));
    events = xEventGroupCreate();
    if (!commands || !events || xTaskCreate(worker, "clock_network", 8192, NULL, 3, NULL) != pdPASS) {
        if (commands) vQueueDelete(commands);
        if (events) vEventGroupDelete(events);
        commands = NULL;
        events = NULL;
        message("Wi-Fi could not start. Clock continues offline.");
    }
}
