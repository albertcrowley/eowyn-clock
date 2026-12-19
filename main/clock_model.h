#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t seconds_at_set;
    int64_t set_at_us;
    bool is_set;
} clock_model_t;

typedef struct {
    unsigned hour;
    unsigned minute;
    unsigned second;
} clock_time_t;

bool clock_model_set(clock_model_t *clock, unsigned hour, unsigned minute, int64_t now_us);
bool clock_model_read(const clock_model_t *clock, int64_t now_us, clock_time_t *result);
