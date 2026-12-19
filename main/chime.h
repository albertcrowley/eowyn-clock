#pragma once

#include <stdint.h>

void chime_init(void);
void chime_set_volume(unsigned percent);
unsigned chime_get_volume(void);
void chime_clock_started(unsigned minute, int64_t now_us);
void chime_poll(int64_t now_us);
