#pragma once
#include <stdint.h>

enum { CLOCK_MOTION_MAX_CELL = 200, CLOCK_MOTION_SLOW = 5, CLOCK_MOTION_FAST = 11 };
typedef struct {
    unsigned start_cell;
    int direction;
    unsigned cells_per_second;
} clock_motion_t;

unsigned clock_motion_position(const clock_motion_t *motion, uint64_t elapsed_us);
