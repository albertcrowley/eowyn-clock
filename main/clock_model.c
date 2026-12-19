#include "clock_model.h"

bool clock_model_set(clock_model_t *clock, unsigned hour, unsigned minute, int64_t now_us)
{
    if (hour >= 24 || minute >= 60) {
        return false;
    }
    clock->seconds_at_set = hour * 3600 + minute * 60;
    clock->set_at_us = now_us;
    clock->is_set = true;
    return true;
}

bool clock_model_read(const clock_model_t *clock, int64_t now_us, clock_time_t *result)
{
    if (!clock->is_set) {
        return false;
    }
    uint32_t elapsed = (uint32_t)(((now_us - clock->set_at_us) / 1000000) % 86400);
    uint32_t seconds = (clock->seconds_at_set + elapsed) % 86400;
    result->hour = seconds / 3600;
    result->minute = (seconds / 60) % 60;
    result->second = seconds % 60;
    return true;
}
