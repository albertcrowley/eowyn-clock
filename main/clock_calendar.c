#include "clock_calendar.h"

#ifdef ESP_PLATFORM
#include <stdlib.h>
#include <time.h>

bool clock_calendar_eastern(int64_t utc_seconds, clock_time_t *result)
{
    static bool configured;
    if (!configured) {
        if (setenv("TZ", "EST5EDT,M3.2.0/2,M11.1.0/2", 1) != 0) {
            return false;
        }
        tzset();
        configured = true;
    }
    time_t value = (time_t)utc_seconds;
    struct tm local;
    if (!localtime_r(&value, &local)) {
        return false;
    }
    *result = (clock_time_t){.hour = local.tm_hour, .minute = local.tm_min,
        .second = local.tm_sec, .year = local.tm_year + 1900, .month = local.tm_mon + 1,
        .day = local.tm_mday, .date_valid = true};
    return true;
}
#else
#include <windows.h>

bool clock_calendar_eastern(int64_t utc_seconds, clock_time_t *result)
{
    ULARGE_INTEGER ticks = {.QuadPart = (uint64_t)utc_seconds * 10000000 + UINT64_C(116444736000000000)};
    FILETIME file = {.dwLowDateTime = ticks.LowPart, .dwHighDateTime = ticks.HighPart};
    SYSTEMTIME utc, local;
    const TIME_ZONE_INFORMATION eastern = {
        .Bias = 300, .DaylightBias = -60,
        .StandardDate = {.wMonth = 11, .wDay = 1, .wHour = 2},
        .DaylightDate = {.wMonth = 3, .wDay = 2, .wHour = 2},
    };
    if (!FileTimeToSystemTime(&file, &utc) || !SystemTimeToTzSpecificLocalTime(&eastern, &utc, &local)) {
        return false;
    }
    *result = (clock_time_t){.hour = local.wHour, .minute = local.wMinute,
        .second = local.wSecond, .year = local.wYear, .month = local.wMonth,
        .day = local.wDay, .date_valid = true};
    return true;
}
#endif
