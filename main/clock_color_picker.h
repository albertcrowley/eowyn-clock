#pragma once

#include "lvgl.h"

typedef void (*clock_colors_changed_cb_t)(uint32_t background, uint32_t text);

lv_obj_t *clock_color_picker_create(lv_obj_t *parent, uint32_t background,
                                    uint32_t text, clock_colors_changed_cb_t changed);
