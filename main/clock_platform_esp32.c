#include "clock_platform.h"
#include "board.h"
#include <stddef.h>
#include "esp_timer.h"
#include "esp_log.h"
#include "nvs_flash.h"

int64_t clock_platform_now_us(void)
{
    return esp_timer_get_time();
}

void clock_platform_set_brightness(unsigned percent)
{
    board_set_brightness(percent);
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

    clock_preferences_t saved = { .show_date = 1, .show_seconds = 0, .brightness = 100, .hour_sound = UINT32_MAX };
    size_t size = sizeof(saved);
    result = nvs_get_blob(handle, preferences_key, &saved, &size);
    nvs_close(handle);
    if (result != ESP_OK ||
        (size != offsetof(clock_preferences_t, show_date) &&
         size != offsetof(clock_preferences_t, show_seconds) &&
         size != offsetof(clock_preferences_t, brightness) &&
         size != offsetof(clock_preferences_t, hour_sound) &&
         size != sizeof(saved))) return false;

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
