#ifdef CLOCK_NETWORK_SELF_TEST
#include "network_internal.h"

#include <stdio.h>
#include <string.h>
#include "cJSON.h"
#include "esp_http_client.h"
#include "esp_log.h"

static int request(const char *path, const char *token, const char *body, char *response, unsigned size)
{
    char url[96];
    snprintf(url, sizeof(url), "http://192.168.4.1%s", path);
    esp_http_client_config_t config = {.url = url, .timeout_ms = 3000, .disable_auto_redirect = true};
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return -1;
    if (token) esp_http_client_set_header(client, "X-Clock-Session", token);
    if (body) {
        esp_http_client_set_method(client, HTTP_METHOD_POST);
        esp_http_client_set_header(client, "Content-Type", "application/json");
    }
    int length = body ? strlen(body) : 0;
    int code = -1;
    if (esp_http_client_open(client, length) == ESP_OK &&
        (!length || esp_http_client_write(client, body, length) == length) &&
        esp_http_client_fetch_headers(client) >= 0) {
        code = esp_http_client_get_status_code(client);
        int read = esp_http_client_read_response(client, response, size - 1);
        if (read >= 0) response[read] = 0;
        else code = -1;
    }
    esp_http_client_cleanup(client);
    ESP_LOGI("clock_network_test", "%s => HTTP %d", path, code);
    return code;
}

void clock_network_smoke_test(void)
{
    char response[1024] = {0}, token[33] = {0};
    bool passed = request("/api/status", NULL, NULL, response, sizeof(response)) == 200;
    cJSON *object = cJSON_Parse(response);
    cJSON *session = cJSON_GetObjectItemCaseSensitive(object, "session");
    if (cJSON_IsString(session) && strlen(session->valuestring) == 32) memcpy(token, session->valuestring, 32);
    else passed = false;
    cJSON_Delete(object);
    passed &= request("/", NULL, NULL, response, sizeof(response)) == 200;
    passed &= strstr(response, "Eowyn Clock Wi-Fi") != NULL;
    passed &= request("/api/networks", NULL, NULL, response, sizeof(response)) == 200;
    passed &= request("/api/connect", "invalid", "{}", response, sizeof(response)) == 403;
    passed &= request("/api/connect", token, "{}", response, sizeof(response)) == 400;
    passed &= request("/api/scan", token, "{}", response, sizeof(response)) == 200;
    ESP_LOGI("clock_network_test", "%s: HTTP portal, status, scan queue, credential validation, and session guard",
             passed ? "PASS" : "FAIL");
    clock_secret_clear(token, sizeof(token));
    clock_secret_clear(response, sizeof(response));
}
#endif
