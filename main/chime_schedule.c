#include "chime_schedule.h"

#define QUARTER_US (INT64_C(900) * 1000000)

void chime_schedule_start(chime_schedule_t *schedule, unsigned minute, int64_t now_us)
{
    schedule->next_us = now_us + (15 - minute % 15) * INT64_C(60000000);
    schedule->next_quarter = (minute / 15 + 1) % 4;
    schedule->running = true;
}

int chime_schedule_poll(chime_schedule_t *schedule, int64_t now_us)
{
    if (!schedule->running || now_us < schedule->next_us) {
        return -1;
    }
    int64_t skipped = (now_us - schedule->next_us) / QUARTER_US;
    unsigned quarter = (schedule->next_quarter + skipped % 4) % 4;
    schedule->next_us += (skipped + 1) * QUARTER_US;
    schedule->next_quarter = (quarter + 1) % 4;
    return (int)quarter;
}
