#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"

enum { CLOCK_HOUR_SCENE_FINALE_MS = 3000, CLOCK_HOUR_SCENE_TEST_MS = 30000 };
typedef enum { CLOCK_HOUR_NONE, CLOCK_HOUR_CAT, CLOCK_HOUR_KIKI, CLOCK_HOUR_BROOM_GIRL, CLOCK_HOUR_DRAGON, CLOCK_HOUR_PET_CAT, CLOCK_HOUR_HEALTH_BAR, CLOCK_HOUR_COUNT } clock_hour_scene_kind_t;
clock_hour_scene_kind_t clock_hour_scene_pick(unsigned roll);
void clock_hour_scene_create(lv_obj_t *screen);
void clock_hour_scene_hour(int64_t now_us, clock_hour_scene_kind_t selected);
void clock_hour_scene_poll(int64_t now_us, unsigned minute, unsigned second, unsigned millisecond);
void clock_hour_scene_reset(void);
void clock_hour_scene_test(int64_t now_us);
bool clock_hour_scene_test_active(void);
bool clock_hour_scene_active(void);
clock_hour_scene_kind_t clock_hour_scene_current(void);
clock_hour_scene_kind_t clock_hour_scene_preview_kind(void);
unsigned clock_hour_scene_yarn_column(unsigned minute, unsigned second);
unsigned clock_hour_scene_kiki_column(unsigned minute, unsigned second);
