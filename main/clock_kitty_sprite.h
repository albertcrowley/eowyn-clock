#pragma once
#include <stdint.h>

enum {
    CLOCK_KITTY_WIDTH = 28,
    CLOCK_KITTY_HEIGHT = 28,
    CLOCK_KITTY_FRAMES = 4,
    CLOCK_KITTY_FRAME_MS = 220,
};
extern const uint32_t clock_kitty_palette[6];
extern const uint8_t clock_kitty_pixels[CLOCK_KITTY_FRAMES][CLOCK_KITTY_WIDTH * CLOCK_KITTY_HEIGHT];
