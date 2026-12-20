#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t seconds_at_set;
    int64_t set_at_us;
    bool is_set;
    bool utc_set;
    int64_t utc_at_set;
} clock_model_t;

typedef struct {
    unsigned hour;
    unsigned minute;
    unsigned second;
    unsigned year;
    unsigned month;
    unsigned day;
    bool date_valid;
} clock_time_t;

bool clock_model_set(clock_model_t *clock, unsigned hour, unsigned minute, int64_t now_us);
bool clock_model_sync_utc(clock_model_t *clock, int64_t utc_seconds, int64_t now_us);
bool clock_model_read(const clock_model_t *clock, int64_t now_us, clock_time_t *result);
