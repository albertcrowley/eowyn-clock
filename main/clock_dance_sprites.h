#pragma once
#include <stdint.h>
#include "clock_kitty_sprite.h"
enum { CLOCK_DANCE_COUNT = 17, CLOCK_DANCE_TEST_MS = 5000 };
typedef struct { const char *name; uint32_t background; } clock_dance_style_t;
extern const clock_dance_style_t clock_dance_styles[CLOCK_DANCE_COUNT];
extern const uint16_t clock_dance_pixels[CLOCK_DANCE_COUNT - 1][CLOCK_KITTY_FRAMES][CLOCK_KITTY_WIDTH * CLOCK_KITTY_HEIGHT];
