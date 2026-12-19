#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int64_t next_us;
    unsigned next_quarter;
    bool running;
} chime_schedule_t;

void chime_schedule_start(chime_schedule_t *schedule, unsigned minute, int64_t now_us);
int chime_schedule_poll(chime_schedule_t *schedule, int64_t now_us);
