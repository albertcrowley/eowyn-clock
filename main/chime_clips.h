#pragma once

#include <stddef.h>
#include <stdint.h>

enum { CHIME_CLIP_COUNT = 12 };

typedef struct {
    const char *name;
    const int16_t *samples;
    size_t frames;
} chime_clip_t;

extern const chime_clip_t chime_clips[CHIME_CLIP_COUNT];
