#include "clock_platform.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "nvs_flash.h"

int64_t clock_platform_now_us(void)
{
    return esp_timer_get_time();
}

static const char *const preferences_tag = "clock_preferences";
static const char *const preferences_namespace = "clock_prefs";
static const char *const preferences_key = "options_v1";
static bool preferences_ready;

bool clock_platform_load_preferences(clock_preferences_t *preferences)
{
    esp_err_t result = nvs_flash_init();
    preferences_ready = result == ESP_OK;
    if (!preferences_ready) {
        ESP_LOGW(preferences_tag, "Could not initialize settings storage: %s", esp_err_to_name(result));
        return false;
    }

    nvs_handle_t handle;
    result = nvs_open(preferences_namespace, NVS_READONLY, &handle);
    if (result != ESP_OK) return false;

    clock_preferences_t saved;
    size_t size = sizeof(saved);
    result = nvs_get_blob(handle, preferences_key, &saved, &size);
    nvs_close(handle);
    if (result != ESP_OK || size != sizeof(saved)) return false;

    *preferences = saved;
    return true;
}

bool clock_platform_save_preferences(const clock_preferences_t *preferences)
{
    if (!preferences_ready) return false;

    nvs_handle_t handle;
    esp_err_t result = nvs_open(preferences_namespace, NVS_READWRITE, &handle);
    if (result == ESP_OK) {
        result = nvs_set_blob(handle, preferences_key, preferences, sizeof(*preferences));
        if (result == ESP_OK) result = nvs_commit(handle);
        nvs_close(handle);
    }
    if (result != ESP_OK) {
        ESP_LOGW(preferences_tag, "Could not save settings: %s", esp_err_to_name(result));
    }
    return result == ESP_OK;
}
