#pragma once
#include <stdint.h>

enum { CLOCK_PET_CAT_WALK_FRAMES = 6 };

typedef enum {
    CLOCK_PET_CAT_WALK,
    CLOCK_PET_CAT_GROOM,
    CLOCK_PET_CAT_SIT,
    CLOCK_PET_CAT_STRETCH,
    CLOCK_PET_CAT_ACTION_COUNT
} clock_pet_cat_action_t;

extern const uint16_t (*const clock_hour_pet_cat_pixels[CLOCK_PET_CAT_ACTION_COUNT])[56 * 56];
