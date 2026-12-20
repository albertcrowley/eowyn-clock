#include "network_internal.h"

#include "esp_efuse.h"
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "nvs_sec_provider.h"

static bool available;

esp_err_t clock_store_init(void)
{
    esp_efuse_block_t block;
    if (!esp_efuse_find_purpose(ESP_EFUSE_KEY_PURPOSE_HMAC_UP, &block)) {
        return ESP_ERR_NVS_SEC_HMAC_KEY_NOT_FOUND;
    }
    if (!esp_efuse_get_key_dis_read(block) || !esp_efuse_get_key_dis_write(block)) {
        return ESP_ERR_INVALID_STATE;
    }
    nvs_sec_config_hmac_t config = {.hmac_key_id = (hmac_key_id_t)(block - EFUSE_BLK_KEY0)};
    nvs_sec_scheme_t *scheme = NULL;
    nvs_sec_cfg_t keys = {0};
    esp_err_t err = nvs_sec_provider_register_hmac(&config, &scheme);
    if (err == ESP_OK) {
        // Reading derives keys only. Never call the API that creates an eFuse key.
        err = nvs_flash_read_security_cfg_v2(scheme, &keys);
    }
    if (err == ESP_OK) {
        err = nvs_flash_secure_init_partition("clock_wifi", &keys);
    }
    clock_secret_clear(&keys, sizeof(keys));
    available = err == ESP_OK;
    if (available) ESP_LOGI("clock_store", "Encrypted Wi-Fi storage ready");
    else ESP_LOGW("clock_store", "Encrypted Wi-Fi storage unavailable: %s", esp_err_to_name(err));
    return err;
}

static esp_err_t open_store(nvs_open_mode_t mode, nvs_handle_t *handle)
{
    return available ? nvs_open_from_partition("clock_wifi", "wifi", mode, handle) : ESP_ERR_INVALID_STATE;
}

esp_err_t clock_store_load(clock_wifi_credentials_t *credentials)
{
    nvs_handle_t handle;
    esp_err_t err = open_store(NVS_READONLY, &handle);
    if (err != ESP_OK) return err;
    size_t size = sizeof(*credentials);
    err = nvs_get_blob(handle, "credentials", credentials, &size);
    nvs_close(handle);
    if (err == ESP_OK && (size != sizeof(*credentials) || !clock_credentials_valid(credentials))) {
        err = ESP_ERR_INVALID_RESPONSE;
    }
    if (err != ESP_OK) clock_secret_clear(credentials, sizeof(*credentials));
    return err;
}

esp_err_t clock_store_save(const clock_wifi_credentials_t *credentials)
{
    nvs_handle_t handle;
    esp_err_t err = open_store(NVS_READWRITE, &handle);
    if (err != ESP_OK) return err;
    err = nvs_set_blob(handle, "credentials", credentials, sizeof(*credentials));
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    return err;
}

esp_err_t clock_store_reset(void)
{
    if (!available) return ESP_OK;
    nvs_handle_t handle;
    esp_err_t err = open_store(NVS_READWRITE, &handle);
    if (err != ESP_OK) return err;
    err = nvs_erase_all(handle);
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    return err;
}
