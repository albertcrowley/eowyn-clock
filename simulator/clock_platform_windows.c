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
