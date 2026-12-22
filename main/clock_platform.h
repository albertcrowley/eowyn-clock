#pragma once

#include <stdbool.h>
#include <stdint.h>

int64_t clock_platform_now_us(void);


// Only user preferences. The time, active timer, and Wi-Fi credentials live separately.
typedef struct {
    uint32_t background;
    uint32_t text;
    uint32_t volume;
    uint32_t beep_mode;
    uint32_t sound;
} clock_preferences_t;

bool clock_platform_load_preferences(clock_preferences_t *preferences);
bool clock_platform_save_preferences(const clock_preferences_t *preferences);
