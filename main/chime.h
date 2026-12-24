#pragma once

#include <stdint.h>
#include "chime_clips.h"

typedef enum {
    CHIME_MODE_OFF,
    CHIME_MODE_DAYTIME,
    CHIME_MODE_ALWAYS,
} chime_mode_t;

typedef enum {
    CHIME_SOUND_ORIGINAL, CHIME_SOUND_BELLS, CHIME_SOUND_ARCADE,
    CHIME_SOUND_MUSIC_BOX, CHIME_SOUND_BIRDS, CHIME_SOUND_CAT,
    CHIME_SOUND_GENTLE, CHIME_SOUND_FAIRY, CHIME_SOUND_RETRO,
    CHIME_SOUND_FIRST_CLIP,
    CHIME_SOUND_COUNT = CHIME_SOUND_FIRST_CLIP + CHIME_CLIP_COUNT
} chime_sound_t;

typedef enum {
    CHIME_SLOT_HOUR,
    CHIME_SLOT_QUARTER,
    CHIME_SLOT_COUNT
} chime_slot_t;

void chime_set_sound(chime_slot_t slot, chime_sound_t sound);
chime_sound_t chime_get_sound(chime_slot_t slot);
const char *chime_sound_name(chime_sound_t sound);
void chime_preview_sound(void);
void chime_preview_slot(chime_slot_t slot);
void chime_alarm_start(void);
void chime_alarm_ring(void);
void chime_alarm_stop(void);

void chime_init(void);
void chime_set_mode(chime_mode_t mode);
chime_mode_t chime_get_mode(void);
void chime_set_volume(unsigned percent);
unsigned chime_get_volume(void);
void chime_clock_started(unsigned hour, unsigned minute, int64_t now_us);
void chime_clock_sync_utc(int64_t utc_seconds, int64_t now_us);
int chime_poll(int64_t now_us);
