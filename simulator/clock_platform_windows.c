#include "clock_platform.h"
#include <windows.h>

int64_t clock_platform_now_us(void)
{
    LARGE_INTEGER now, frequency;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&frequency);
    return (now.QuadPart / frequency.QuadPart) * INT64_C(1000000)
           + (now.QuadPart % frequency.QuadPart) * INT64_C(1000000) / frequency.QuadPart;
}

// Keep simulator settings within this run so UI tests can inspect committed values.
static clock_preferences_t saved_preferences;
static bool preferences_saved;

bool clock_platform_load_preferences(clock_preferences_t *preferences)
{
    if (!preferences_saved) return false;
    *preferences = saved_preferences;
    return true;
}

bool clock_platform_save_preferences(const clock_preferences_t *preferences)
{
    saved_preferences = *preferences;
    preferences_saved = true;
    return true;
}

// The simulator has no physical backlight.
void clock_platform_set_brightness(unsigned percent)
{
    (void)percent;
}
