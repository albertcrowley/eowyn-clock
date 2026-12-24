#pragma once

#include <stdbool.h>
#include <stdint.h>

int64_t clock_platform_now_us(void);
void clock_platform_set_brightness(unsigned percent);


// Only user preferences. The time, active timer, and Wi-Fi credentials live separately.
typedef struct {
    uint32_t background;
    uint32_t text;
    uint32_t volume;
    uint32_t beep_mode;
    uint32_t sound;
    uint32_t show_date;
    uint32_t show_seconds;
    uint32_t brightness;
    uint32_t hour_sound;
} clock_preferences_t;

bool clock_platform_load_preferences(clock_preferences_t *preferences);
bool clock_platform_save_preferences(const clock_preferences_t *preferences);
