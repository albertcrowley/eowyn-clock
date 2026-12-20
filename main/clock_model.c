#include "clock_model.h"
#include "clock_calendar.h"

bool clock_model_sync_utc(clock_model_t *clock, int64_t utc_seconds, int64_t now_us)
{
    if (utc_seconds < INT64_C(1577836800) || utc_seconds >= INT64_C(4102444800)) {
        return false;
    }
    clock->utc_at_set = utc_seconds;
    clock->set_at_us = now_us;
    clock->is_set = true;
    clock->utc_set = true;
    return true;
}

bool clock_model_set(clock_model_t *clock, unsigned hour, unsigned minute, int64_t now_us)
{
    if (hour >= 24 || minute >= 60) {
        return false;
    }
    clock->seconds_at_set = hour * 3600 + minute * 60;
    clock->set_at_us = now_us;
    clock->is_set = true;
    clock->utc_set = false;
    return true;
}

bool clock_model_read(const clock_model_t *clock, int64_t now_us, clock_time_t *result)
{
    if (!clock->is_set) {
        return false;
    }
    if (now_us < clock->set_at_us) {
        return false;
    }
    if (clock->utc_set) {
        return clock_calendar_eastern(clock->utc_at_set + (now_us - clock->set_at_us) / 1000000, result);
    }
    *result = (clock_time_t){0};
    uint32_t elapsed = (uint32_t)(((now_us - clock->set_at_us) / 1000000) % 86400);
    uint32_t seconds = (clock->seconds_at_set + elapsed) % 86400;
    result->hour = seconds / 3600;
    result->minute = (seconds / 60) % 60;
    result->second = seconds % 60;
    return true;
}
