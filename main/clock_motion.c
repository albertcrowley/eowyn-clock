#include "clock_motion.h"

unsigned clock_motion_position(const clock_motion_t *motion, uint64_t elapsed_us)
{
    // Reflect at the edges, preserving the full elapsed time if a refresh is delayed.
    uint64_t distance = elapsed_us * motion->cells_per_second / 1000000;
    uint64_t period = 2 * CLOCK_MOTION_MAX_CELL;
    uint64_t origin = motion->direction < 0 ? period - motion->start_cell : motion->start_cell;
    unsigned point = (unsigned)((origin + distance) % period);
    return point <= CLOCK_MOTION_MAX_CELL ? point : period - point;
}
