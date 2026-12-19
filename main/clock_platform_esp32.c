#include "clock_platform.h"
#include "esp_timer.h"

int64_t clock_platform_now_us(void)
{
    return esp_timer_get_time();
}
