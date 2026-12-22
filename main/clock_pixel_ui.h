#pragma once

#include "lvgl.h"

enum { CLOCK_PIXEL_BACKGROUND = 0x000000, CLOCK_PIXEL_TEXT = 0xffff00 };
enum { CLOCK_PIXEL_PITCH = 9, CLOCK_PIXEL_CELL = 7 };

LV_FONT_DECLARE(clock_pixel_small);
LV_FONT_DECLARE(clock_pixel_title);
LV_FONT_DECLARE(clock_pixel_time);

void clock_pixel_grid_create(lv_obj_t *screen);
void clock_pixel_style_controls(lv_obj_t *parent);
