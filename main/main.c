#include "board.h"
#include "clock_ui.h"
#include "chime.h"
#include "clock_platform.h"
#include "clock_network.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

void app_main(void)
{
    board_init();
    chime_init();
    clock_ui_create();
    lv_refr_now(NULL);
    board_backlight_on();
    clock_network_start();
    while (true) {
        lv_timer_handler();
        if (chime_poll(clock_platform_now_us()) == 0) {
            clock_ui_hour_chime();
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
