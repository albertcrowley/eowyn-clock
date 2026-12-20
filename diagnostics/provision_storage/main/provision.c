// This one-time P4 application permanently provisions KEY0. Never part of the clock firmware.
#include <string.h>
#include "bootloader_random.h"
#include "esp_efuse.h"
#include "esp_log.h"
#include "esp_random.h"

void app_main(void)
{
    esp_efuse_block_t existing;
    if (esp_efuse_find_purpose(ESP_EFUSE_KEY_PURPOSE_HMAC_UP, &existing)) {
        ESP_LOGI("provision", "HMAC key already present; no eFuses changed");
        return;
    }
    if (!esp_efuse_key_block_unused(EFUSE_BLK_KEY0)) {
        ESP_LOGE("provision", "KEY0 is not unused; refusing to change any eFuse");
        return;
    }
    uint8_t key[32];
    bootloader_random_enable();
    esp_fill_random(key, sizeof(key));
    bootloader_random_disable();
    esp_err_t result = esp_efuse_write_key(EFUSE_BLK_KEY0, ESP_EFUSE_KEY_PURPOSE_HMAC_UP, key, sizeof(key));
    volatile uint8_t *bytes = key;
    for (unsigned i = 0; i < sizeof(key); ++i) bytes[i] = 0;
    if (result != ESP_OK || !esp_efuse_get_key_dis_read(EFUSE_BLK_KEY0) ||
        !esp_efuse_get_key_dis_write(EFUSE_BLK_KEY0)) {
        ESP_LOGE("provision", "Key provisioning or protection verification failed: %s", esp_err_to_name(result));
        return;
    }
    ESP_LOGI("provision", "PASS: KEY0 provisioned for HMAC; read/write protection verified. Restore the clock application.");
}
