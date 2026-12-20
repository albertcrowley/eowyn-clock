#pragma once

#include <stdint.h>

typedef enum {
    CHIME_MODE_OFF,
    CHIME_MODE_DAYTIME,
    CHIME_MODE_ALWAYS,
} chime_mode_t;

void chime_init(void);
void chime_set_mode(chime_mode_t mode);
chime_mode_t chime_get_mode(void);
void chime_set_volume(unsigned percent);
unsigned chime_get_volume(void);
void chime_clock_started(unsigned hour, unsigned minute, int64_t now_us);
void chime_clock_sync_utc(int64_t utc_seconds, int64_t now_us);
int chime_poll(int64_t now_us);
