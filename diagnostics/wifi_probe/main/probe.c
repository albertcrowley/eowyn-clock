#include "esp_event.h"
#include "esp_hosted.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"

void app_main(void)
{
    ESP_LOGI("probe", "Read-only C6 compatibility diagnostic; no slave OTA or credential writes");
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(nvs_flash_init());
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    esp_hosted_coprocessor_fwver_t version = {0};
    esp_err_t result = esp_hosted_get_coprocessor_fwversion(&version);
    if (result == ESP_OK) {
        ESP_LOGI("probe", "Factory C6 firmware: %lu.%lu.%lu", (unsigned long)version.major1,
                 (unsigned long)version.minor1, (unsigned long)version.patch1);
    } else {
        ESP_LOGW("probe", "Version RPC unavailable: %s; check SDIO startup version", esp_err_to_name(result));
    }
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    wifi_scan_config_t scan = {.show_hidden = true};
    result = esp_wifi_scan_start(&scan, true);
    if (result == ESP_OK) {
        uint16_t count = 0;
        ESP_ERROR_CHECK(esp_wifi_scan_get_ap_num(&count));
        ESP_LOGI("probe", "PASS: factory C6 scan returned %u networks", count);
        esp_wifi_clear_ap_list();
    } else {
        ESP_LOGE("probe", "FAIL: scan: %s", esp_err_to_name(result));
    }
    esp_wifi_stop();
}
