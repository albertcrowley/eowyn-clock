#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { CLOCK_REVEAL_COUNT = 4, CLOCK_REVEAL_ROWS = 31, CLOCK_REVEAL_COLUMNS = 114,
       CLOCK_REVEAL_MS = 1200 };

bool clock_reveal_cell(unsigned mode, unsigned progress_ms, unsigned x, unsigned y,
                       const uint16_t row_delays[CLOCK_REVEAL_ROWS]);
