#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { CLOCK_TIMER_ALARM_DURATION_S = 60, CLOCK_TIMER_ALARM_INTERVAL_S = 2 };
typedef struct {
    bool running, alarming;
    int64_t due_us, next_alarm_us, alarm_end_us;
} clock_timer_t;

typedef enum { CLOCK_TIMER_NONE, CLOCK_TIMER_RING, CLOCK_TIMER_FINISHED } clock_timer_event_t;
bool clock_timer_start(clock_timer_t *timer, unsigned seconds, int64_t now_us);
void clock_timer_stop(clock_timer_t *timer);
clock_timer_event_t clock_timer_poll(clock_timer_t *timer, int64_t now_us);
unsigned clock_timer_remaining(const clock_timer_t *timer, int64_t now_us);
