#include "clock_timer.h"
#define SECOND INT64_C(1000000)

bool clock_timer_start(clock_timer_t *timer, unsigned seconds, int64_t now_us)
{
    if (!seconds || seconds > 5999) return false;
    timer->running = true;
    timer->alarming = false;
    timer->due_us = now_us + (int64_t)seconds * SECOND;
    return true;
}
void clock_timer_stop(clock_timer_t *timer)
{
    timer->running = timer->alarming = false;
}
unsigned clock_timer_remaining(const clock_timer_t *timer, int64_t now_us)
{
    if (!timer->running || now_us >= timer->due_us) return 0;
    return (unsigned)((timer->due_us - now_us + SECOND - 1) / SECOND);
}
clock_timer_event_t clock_timer_poll(clock_timer_t *timer, int64_t now_us)
{
    if (timer->running && now_us >= timer->due_us) {
        timer->running = false;
        timer->alarming = true;
        timer->alarm_end_us = timer->due_us + CLOCK_TIMER_ALARM_DURATION_S * SECOND;
        timer->next_alarm_us = timer->due_us;
    }
    if (!timer->alarming) return CLOCK_TIMER_NONE;
    if (now_us >= timer->alarm_end_us) {
        timer->alarming = false;
        return CLOCK_TIMER_FINISHED;
    }
    if (now_us >= timer->next_alarm_us) {
        int64_t interval = CLOCK_TIMER_ALARM_INTERVAL_S * SECOND;
        timer->next_alarm_us += ((now_us - timer->next_alarm_us) / interval + 1) * interval;
        return CLOCK_TIMER_RING;
    }
    return CLOCK_TIMER_NONE;
}
