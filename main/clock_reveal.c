#include "clock_reveal.h"

bool clock_reveal_cell(unsigned mode, unsigned progress_ms, unsigned x, unsigned y,
                       const uint16_t row_delays[CLOCK_REVEAL_ROWS])
{
    if (x >= CLOCK_REVEAL_COLUMNS || y >= CLOCK_REVEAL_ROWS) return false;
    if (progress_ms >= CLOCK_REVEAL_MS) return true;
    if (mode == 0)
        return (CLOCK_REVEAL_ROWS - y) * CLOCK_REVEAL_MS <= progress_ms * CLOCK_REVEAL_ROWS;
    if (mode == 1) {
        if (((x / 2 + y / 2) & 1) == 0)
            return (x / 2) * (CLOCK_REVEAL_MS / 2) < progress_ms * (CLOCK_REVEAL_COLUMNS / 2);
        return progress_ms >= CLOCK_REVEAL_MS / 2 &&
               ((CLOCK_REVEAL_COLUMNS / 2) - 1 - x / 2) * (CLOCK_REVEAL_MS / 2) <
               (progress_ms - CLOCK_REVEAL_MS / 2) * (CLOCK_REVEAL_COLUMNS / 2);
    }
    if (mode == 2) {
        int crest = (y % 12 < 6 ? y % 12 : 12 - y % 12) - 3;
        return (x + crest + 3) * CLOCK_REVEAL_MS < progress_ms * (CLOCK_REVEAL_COLUMNS + 6);
    }
    if (mode == 3) {
        unsigned delay = row_delays[y];
        return progress_ms > delay &&
               x * (CLOCK_REVEAL_MS - delay) < (progress_ms - delay) * CLOCK_REVEAL_COLUMNS;
    }
    return false;
}
