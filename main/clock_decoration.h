#pragma once

#include <stdint.h>
#include "lvgl.h"

enum { CLOCK_DECORATION_DURATION_MS = 10000 };

void clock_decoration_create(lv_obj_t *screen);
void clock_decoration_show(int64_t now_us);
void clock_decoration_test(int64_t now_us);
void clock_decoration_poll(int64_t now_us);
unsigned clock_decoration_transition(void);
unsigned clock_decoration_character(void);
