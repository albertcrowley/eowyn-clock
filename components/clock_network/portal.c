#include "network_internal.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "cJSON.h"
#include "esp_http_server.h"
#include "esp_random.h"
#include "lwip/sockets.h"

static httpd_handle_t server;
static char session[33];
extern const char portal_start[] asm("_binary_portal_html_start");
extern const char portal_end[] asm("_binary_portal_html_end");

static esp_err_t busy(httpd_req_t *request)
{
    httpd_resp_set_status(request, "503 Service Unavailable");
    return httpd_resp_sendstr(request, "Busy; try again.");
}

static bool setup_client(httpd_req_t *request)
{
    clock_network_status_t status;
    clock_network_get_status(&status);
    union { struct sockaddr_in v4; struct sockaddr_in6 v6; } local = {0};
    socklen_t length = sizeof(local);
    uint32_t local_ip = 0;
    if (getsockname(httpd_req_to_sockfd(request), (struct sockaddr *)&local, &length) == 0) {
        if (local.v4.sin_family == AF_INET) local_ip = local.v4.sin_addr.s_addr;
        else if (local.v6.sin6_family == AF_INET6 && IN6_IS_ADDR_V4MAPPED(&local.v6.sin6_addr)) {
            memcpy(&local_ip, &local.v6.sin6_addr.s6_addr[12], sizeof(local_ip));
        }
    }
    if (!status.provisioning || local_ip != inet_addr("192.168.4.1")) {
        httpd_resp_send_err(request, HTTPD_403_FORBIDDEN, "Setup is available only on the clock's setup Wi-Fi.");
        return false;
    }
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_hdr(request, "X-Content-Type-Options", "nosniff");
    httpd_resp_set_hdr(request, "Referrer-Policy", "no-referrer");
    return true;
}

static bool authorized(httpd_req_t *request)
{
    if (!setup_client(request)) return false;
    char host[32];
    if (httpd_req_get_hdr_value_str(request, "Host", host, sizeof(host)) != ESP_OK ||
        (strcmp(host, "192.168.4.1") && strcmp(host, "192.168.4.1:80"))) {
        httpd_resp_send_err(request, HTTPD_403_FORBIDDEN, "Use http://192.168.4.1");
        return false;
    }
    if (request->method == HTTP_POST) {
        char token[33];
        if (httpd_req_get_hdr_value_str(request, "X-Clock-Session", token, sizeof(token)) != ESP_OK ||
            strcmp(token, session) != 0) {
            httpd_resp_send_err(request, HTTPD_403_FORBIDDEN, "Reload the setup page.");
            return false;
        }
    }
    return true;
}

static esp_err_t json_response(httpd_req_t *request, cJSON *object)
{
    char *body = cJSON_PrintUnformatted(object);
    cJSON_Delete(object);
    if (!body) return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "Out of memory");
    httpd_resp_set_type(request, "application/json");
    esp_err_t result = httpd_resp_sendstr(request, body);
    free(body);
    return result;
}

static esp_err_t page(httpd_req_t *request)
{
    if (!setup_client(request)) return ESP_OK;
    char host[32];
    if (httpd_req_get_hdr_value_str(request, "Host", host, sizeof(host)) != ESP_OK ||
        (strcmp(host, "192.168.4.1") && strcmp(host, "192.168.4.1:80"))) {
        httpd_resp_set_status(request, "302 Found");
        httpd_resp_set_hdr(request, "Location", "http://192.168.4.1/");
        return httpd_resp_sendstr(request, "Open the clock Wi-Fi setup page.");
    }
    httpd_resp_set_hdr(request, "Content-Security-Policy",
        "default-src 'self'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; frame-ancestors 'none'; form-action 'self'");
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    return httpd_resp_send(request, portal_start, portal_end - portal_start);
}

static esp_err_t get_status(httpd_req_t *request)
{
    if (!authorized(request)) return ESP_OK;
    clock_network_status_t status;
    clock_network_get_status(&status);
    cJSON *object = cJSON_CreateObject();
    if (!object) return ESP_ERR_NO_MEM;
    cJSON_AddStringToObject(object, "session", session);
    cJSON_AddStringToObject(object, "message", status.message);
    cJSON_AddStringToObject(object, "ip", status.ip);
    cJSON_AddBoolToObject(object, "connected", status.connected);
    cJSON_AddBoolToObject(object, "secure_storage", status.secure_storage);
    cJSON_AddBoolToObject(object, "time_synced", status.time_valid);
    return json_response(request, object);
}

static esp_err_t get_networks(httpd_req_t *request)
{
    if (!authorized(request)) return ESP_OK;
    wifi_ap_record_t *records = calloc(20, sizeof(*records));
    if (!records) return ESP_ERR_NO_MEM;
    unsigned count = clock_network_scan_results(records, 20);
    cJSON *array = cJSON_CreateArray();
    if (!array) { free(records); return ESP_ERR_NO_MEM; }
    for (unsigned i = 0; i < count; ++i) {
        if (!records[i].ssid[0]) continue;
        records[i].ssid[32] = 0;
        cJSON *object = cJSON_CreateObject();
        if (!object) break;
        cJSON_AddStringToObject(object, "ssid", (char *)records[i].ssid);
        cJSON_AddNumberToObject(object, "rssi", records[i].rssi);
        cJSON_AddBoolToObject(object, "open", records[i].authmode == WIFI_AUTH_OPEN);
        cJSON_AddItemToArray(array, object);
    }
    free(records);
    return json_response(request, array);
}

static esp_err_t scan(httpd_req_t *request)
{
    if (!authorized(request)) return ESP_OK;
    if (!clock_network_scan()) return busy(request);
    return httpd_resp_sendstr(request, "Scanning");
}

static esp_err_t connect_wifi(httpd_req_t *request)
{
    if (!authorized(request)) return ESP_OK;
    char type[48];
    if (httpd_req_get_hdr_value_str(request, "Content-Type", type, sizeof(type)) != ESP_OK ||
        strcmp(type, "application/json") || request->content_len == 0 || request->content_len > 768) {
        return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Invalid request");
    }
    char body[769] = {0};
    unsigned received = 0;
    while (received < request->content_len) {
        int result = httpd_req_recv(request, body + received, request->content_len - received);
        if (result <= 0) {
            clock_secret_clear(body, sizeof(body));
            return httpd_resp_send_err(request, HTTPD_408_REQ_TIMEOUT, "Request timed out");
        }
        received += result;
    }
    bool valid = !memchr(body, 0, received) && !strstr(body, "\\u0000");
    const char *end = NULL;
    cJSON *object = valid ? cJSON_ParseWithLengthOpts(body, received + 1, &end, true) : NULL;
    cJSON *ssid = cJSON_GetObjectItemCaseSensitive(object, "ssid");
    cJSON *password = cJSON_GetObjectItemCaseSensitive(object, "password");
    clock_wifi_credentials_t credentials = {0};
    valid = cJSON_IsString(ssid) && cJSON_IsString(password) &&
            strlen(ssid->valuestring) <= 32 && strlen(password->valuestring) <= 64;
    if (valid) {
        memcpy(credentials.ssid, ssid->valuestring, strlen(ssid->valuestring));
        memcpy(credentials.password, password->valuestring, strlen(password->valuestring));
        valid = clock_credentials_valid(&credentials);
    }
    if (cJSON_IsString(password)) clock_secret_clear(password->valuestring, strlen(password->valuestring));
    cJSON_Delete(object);
    clock_secret_clear(body, sizeof(body));
    bool queued = valid && clock_network_connect(&credentials);
    clock_secret_clear(&credentials, sizeof(credentials));
    if (!valid) return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Check the network name and password length.");
    if (!queued) return busy(request);
    return httpd_resp_sendstr(request, "Connecting. Keep this page open for the result.");
}

esp_err_t clock_portal_start(void)
{
    if (server) return ESP_OK;
    uint8_t random[16];
    clock_network_random(random, sizeof(random));
    for (unsigned i = 0; i < sizeof(random); ++i) snprintf(session + i * 2, 3, "%02x", random[i]);
    clock_secret_clear(random, sizeof(random));
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.uri_match_fn = httpd_uri_match_wildcard;
    config.max_uri_handlers = 8;
    config.max_open_sockets = 4;
    config.recv_wait_timeout = 3;
    config.send_wait_timeout = 3;
    config.stack_size = 8192;
    config.lru_purge_enable = true;
    esp_err_t err = httpd_start(&server, &config);
    if (err != ESP_OK) return err;
    const httpd_uri_t routes[] = {
        {.uri = "/api/status", .method = HTTP_GET, .handler = get_status},
        {.uri = "/api/networks", .method = HTTP_GET, .handler = get_networks},
        {.uri = "/api/scan", .method = HTTP_POST, .handler = scan},
        {.uri = "/api/connect", .method = HTTP_POST, .handler = connect_wifi},
        {.uri = "/*", .method = HTTP_GET, .handler = page},
    };
    for (unsigned i = 0; i < sizeof(routes) / sizeof(routes[0]); ++i) {
        err = httpd_register_uri_handler(server, &routes[i]);
        if (err != ESP_OK) { clock_portal_stop(); return err; }
    }
    err = clock_dns_start();
    if (err != ESP_OK) clock_portal_stop();
    return err;
}

void clock_portal_stop(void)
{
    if (server) { httpd_stop(server); server = NULL; }
    clock_dns_stop();
    clock_secret_clear(session, sizeof(session));
}
