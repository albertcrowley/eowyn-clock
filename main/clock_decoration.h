#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"

enum { CLOCK_DECORATION_DURATION_MS = 10000, CLOCK_DECORATION_CHAR_TEST_MS = 5000 };

void clock_decoration_create(lv_obj_t *screen);
void clock_decoration_show(int64_t now_us);
void clock_decoration_clock_tick(int64_t now_us, unsigned hour, unsigned minute, bool rebase);
void clock_decoration_test(int64_t now_us);
void clock_decoration_test_chars(int64_t now_us);
bool clock_decoration_char_test_active(void);
void clock_decoration_poll(int64_t now_us);
