#include "clock_decoration.h"
#include "clock_pixel_ui.h"
#include "clock_kitty_sprite.h"
#include "clock_dance_sprites.h"
#include "clock_reveal.h"
#include "clock_motion.h"
#include "clock_hour_scene.h"
#include <stdlib.h>

enum { HOUR_SCENE_CHANCE_PERCENT = 10, VISIT_CHANCE_PERCENT = 10, PERCENT_TOTAL = 100, SCENE_PITCH = 4, SPRITE_TOP_CELL = 6 };

static lv_obj_t *sprite;
static lv_obj_t *backdrop;
static int64_t hide_at_us;
static int64_t started_at_us;
static unsigned pose;
static unsigned character;
static unsigned transition, progress;
static unsigned transition_bag[CLOCK_REVEAL_COUNT];
static uint16_t row_delays[CLOCK_REVEAL_ROWS];
static unsigned transitions_left;
static bool random_seeded;
static bool char_test;
static int last_minute_of_day = -1;
static clock_motion_t motion;

static void choose_motion(unsigned duration_ms)
{
    static const unsigned speeds[] = {0, CLOCK_MOTION_SLOW, CLOCK_MOTION_FAST};
    motion.start_cell = (unsigned)rand() % (CLOCK_MOTION_MAX_CELL + 1);
    motion.cells_per_second = speeds[(unsigned)rand() % 3];
    unsigned distance = motion.cells_per_second * duration_ms / 1000;
    unsigned left = motion.start_cell;
    unsigned right = CLOCK_MOTION_MAX_CELL - motion.start_cell;
    if (left >= distance && right >= distance) motion.direction = (rand() & 1) ? 1 : -1;
    else motion.direction = right >= left ? 1 : -1;
    lv_obj_set_x(sprite, motion.start_cell * SCENE_PITCH);
}

static void seed_random(int64_t now_us)
{
    if (!random_seeded) {
        srand((unsigned)now_us);
        random_seeded = true;
    }
}

static unsigned next_transition(void)
{
    if (!transitions_left) {
        for (unsigned i = 0; i < CLOCK_REVEAL_COUNT; ++i) transition_bag[i] = i;
        for (unsigned i = CLOCK_REVEAL_COUNT - 1; i > 0; --i) {
            unsigned j = (unsigned)rand() % (i + 1);
            unsigned temp = transition_bag[i];
            transition_bag[i] = transition_bag[j];
            transition_bag[j] = temp;
        }
        transitions_left = CLOCK_REVEAL_COUNT;
    }
    unsigned selected = transition_bag[--transitions_left];
    if (selected == 3) {
        unsigned delay = 0;
        for (int row = CLOCK_REVEAL_ROWS - 1; row >= 0; --row) {
            row_delays[row] = delay;
            delay += 7 + (unsigned)rand() % 15;
        }
        if (delay > 450) {
            for (unsigned row = 0; row < CLOCK_REVEAL_ROWS; ++row)
                row_delays[row] = row_delays[row] * 450 / delay;
        }
    }
    return selected;
}

const clock_dance_style_t clock_dance_styles[CLOCK_DANCE_COUNT] = {
    {"Hello Kitty", 0x284b72}, {"Cinnamoroll", 0x466b9e},
    {"Kuromi", 0xc7a6df}, {"Chococat", 0xe4bc70},
    {"Pompompurin", 0x48779c}, {"Badtz-Maru", 0xc2d6e4},
    {"Pochacco", 0x709b83}, {"Tuxedo Sam", 0xe8c994},
    {"Keroppi", 0x466cab}, {"Mimmy", 0x9b668c},
    {"Snoopy", 0x476f92}, {"Woodstock", 0x527ca6},
    {"Kiki", 0x86a9ca}, {"Jiji", 0xe4bb89},
    {"Calcifer", 0x41576b}, {"Soot sprites", 0xd3b696},
    {"Totoro", 0x6b9b83}, {"Yoshi", 0x5c82b0},
    {"Raccoon", 0x587c82},
};

static void draw_color_run(lv_layer_t *layer, lv_draw_rect_dsc_t *cell,
                           const lv_area_t *bounds, int x1, int x2, int y)
{
    lv_area_t run = {bounds->x1 + x1 * SCENE_PITCH, bounds->y1 + y * SCENE_PITCH,
                     bounds->x1 + (x2 + 1) * SCENE_PITCH - 1,
                     bounds->y1 + (y + 1) * SCENE_PITCH - 1};
    lv_draw_rect(layer, cell, &run);
}

static void draw_backdrop(lv_event_t *event)
{
    lv_obj_t *target = lv_event_get_target(event);
    lv_area_t bounds;
    lv_obj_get_coords(target, &bounds);
    lv_layer_t *layer = lv_event_get_layer(event);
    lv_draw_rect_dsc_t cell;
    lv_draw_rect_dsc_init(&cell);
    cell.bg_opa = LV_OPA_COVER;
    cell.bg_color = lv_color_hex(clock_dance_styles[character].background);
    if (progress >= CLOCK_REVEAL_MS) {
        lv_draw_rect(layer, &cell, &bounds);
    } else {
        for (int y = 0; y < CLOCK_REVEAL_ROWS; ++y) {
            for (int x = 0; x < CLOCK_REVEAL_COLUMNS;) {
                if (!clock_reveal_cell(transition, progress, x, y, row_delays)) { ++x; continue; }
                int end = x;
                while (end + 1 < CLOCK_REVEAL_COLUMNS &&
                       clock_reveal_cell(transition, progress, end + 1, y, row_delays)) ++end;
                draw_color_run(layer, &cell, &bounds, x, end, y);
                x = end + 1;
            }
        }
    }
    cell.bg_color = lv_obj_get_style_bg_color(lv_obj_get_parent(target), 0);
    for (int x = SCENE_PITCH - 1; x < 1024; x += SCENE_PITCH) {
        lv_area_t gap = {bounds.x1 + x, bounds.y1, bounds.x1 + x, bounds.y2};
        lv_draw_rect(layer, &cell, &gap);
    }
    for (int y = SCENE_PITCH - 1; y < 276; y += SCENE_PITCH) {
        lv_area_t gap = {bounds.x1, bounds.y1 + y, bounds.x2, bounds.y1 + y};
        lv_draw_rect(layer, &cell, &gap);
    }
}

static void draw_sprite(lv_event_t *event)
{
    lv_obj_t *target = lv_event_get_target(event);
    lv_area_t bounds;
    lv_obj_get_coords(target, &bounds);
    lv_layer_t *layer = lv_event_get_layer(event);
    lv_draw_rect_dsc_t cell;
    lv_draw_rect_dsc_init(&cell);
    cell.bg_opa = LV_OPA_COVER;
    // Each pose shares a fixed canvas; articulated motion is in the sprite data.
    for (unsigned y = 0; y < CLOCK_KITTY_HEIGHT; ++y) {
        for (unsigned x = 0; x < CLOCK_KITTY_WIDTH;) {
            unsigned index = y * CLOCK_KITTY_WIDTH + x;
            unsigned ink = character ? clock_dance_pixels[character - 1][pose][index] : clock_kitty_pixels[pose][index];
            if (!ink) { ++x; continue; }
            unsigned end = x;
            while (end + 1 < CLOCK_KITTY_WIDTH) {
                unsigned next_ink = character ? clock_dance_pixels[character - 1][pose][y * CLOCK_KITTY_WIDTH + end + 1]
                                              : clock_kitty_pixels[pose][y * CLOCK_KITTY_WIDTH + end + 1];
                if (next_ink != ink) break;
                ++end;
            }
            if (character) {
                unsigned r = (ink >> 11) & 31, g = (ink >> 5) & 63, b = ink & 31;
                cell.bg_color = lv_color_make((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2));
            } else cell.bg_color = lv_color_hex(clock_kitty_palette[ink]);
            draw_color_run(layer, &cell, &bounds, (int)x, (int)end, (int)y);
            x = end + 1;
        }
    }
    cell.bg_color = lv_obj_get_style_bg_color(lv_obj_get_parent(target), 0);
    for (int x = SCENE_PITCH - 1; x < CLOCK_KITTY_WIDTH * SCENE_PITCH; x += SCENE_PITCH) {
        lv_area_t gap = {bounds.x1 + x, bounds.y1, bounds.x1 + x, bounds.y2};
        lv_draw_rect(layer, &cell, &gap);
    }
    for (int y = SCENE_PITCH - 1; y < CLOCK_KITTY_HEIGHT * SCENE_PITCH; y += SCENE_PITCH) {
        lv_area_t gap = {bounds.x1, bounds.y1 + y, bounds.x2, bounds.y1 + y};
        lv_draw_rect(layer, &cell, &gap);
    }
}

void clock_decoration_create(lv_obj_t *screen)
{
    backdrop = lv_obj_create(screen);
    lv_obj_remove_style_all(backdrop);
    lv_obj_set_pos(backdrop, 0, 324);
    lv_obj_set_size(backdrop, 1024, 276);
    lv_obj_remove_flag(backdrop, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(backdrop, draw_backdrop, LV_EVENT_DRAW_MAIN, NULL);
    sprite = lv_obj_create(screen);
    lv_obj_remove_style_all(sprite);
    lv_obj_set_size(sprite, CLOCK_KITTY_WIDTH * SCENE_PITCH,
                    CLOCK_KITTY_HEIGHT * SCENE_PITCH);
    lv_obj_set_pos(sprite, 400, 324 + SPRITE_TOP_CELL * SCENE_PITCH);
    lv_obj_remove_flag(sprite, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(sprite, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(sprite, draw_sprite, LV_EVENT_DRAW_MAIN, NULL);
    clock_hour_scene_create(screen);
}

void clock_decoration_show(int64_t now_us)
{
    if (!sprite || char_test || clock_hour_scene_test_active() || clock_hour_scene_active()) return;
    seed_random(now_us);
    character = (unsigned)rand() % CLOCK_DANCE_COUNT;
    transition = next_transition();
    choose_motion(CLOCK_DECORATION_DURATION_MS - CLOCK_REVEAL_MS);
    progress = 0;
    started_at_us = now_us;
    hide_at_us = now_us + (int64_t)CLOCK_DECORATION_DURATION_MS * 1000;
    pose = 0;
    lv_obj_add_flag(sprite, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_invalidate(backdrop);
}

static void clock_decoration_hour(int64_t now_us)
{
    if (!sprite) return;
    seed_random(now_us);
    clock_hour_scene_kind_t selected = (unsigned)rand() % PERCENT_TOTAL < HOUR_SCENE_CHANCE_PERCENT
                                     ? clock_hour_scene_pick((unsigned)rand())
                                     : CLOCK_HOUR_NONE;
    clock_hour_scene_hour(now_us, selected);
    if (clock_hour_scene_active()) {
        if (!clock_hour_scene_test_active()) {
            lv_obj_add_flag(sprite, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(backdrop, LV_OBJ_FLAG_HIDDEN);
            hide_at_us = 0;
        }
    }
}

void clock_decoration_clock_tick(int64_t now_us, unsigned hour, unsigned minute, bool rebase)
{
    int minute_of_day = (int)(hour * 60 + minute);
    int previous = last_minute_of_day;
    last_minute_of_day = minute_of_day;

    // A clock adjustment or missed minute must not replay an animation.
    if (rebase || previous < 0 || minute_of_day != (previous + 1) % (24 * 60) || minute % 5 != 0)
        return;

    if (minute == 0) clock_decoration_hour(now_us);
    if (char_test || clock_hour_scene_active() || clock_hour_scene_test_active()) return;

    seed_random(now_us);
    if ((unsigned)rand() % PERCENT_TOTAL < VISIT_CHANCE_PERCENT)
        clock_decoration_show(now_us);
}

void clock_decoration_test(int64_t now_us)
{
    if (!sprite) return;
    char_test = false;
    hide_at_us = 0;
    lv_obj_add_flag(sprite, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(backdrop, LV_OBJ_FLAG_HIDDEN);
    clock_hour_scene_test(now_us);
}

bool clock_decoration_char_test_active(void) { return char_test; }

void clock_decoration_test_chars(int64_t now_us)
{
    if (!sprite) return;
    char_test = true;
    character = 0;
    pose = 0;
    progress = CLOCK_REVEAL_MS;
    started_at_us = now_us;
    hide_at_us = now_us + (int64_t)CLOCK_DANCE_COUNT * CLOCK_DECORATION_CHAR_TEST_MS * 1000;
    lv_obj_set_x(sprite, (CLOCK_MOTION_MAX_CELL / 2) * SCENE_PITCH);
    lv_obj_remove_flag(backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(sprite, LV_OBJ_FLAG_HIDDEN);
    lv_obj_invalidate(backdrop);
    lv_obj_invalidate(sprite);
}

void clock_decoration_poll(int64_t now_us)
{
    if (!sprite || !hide_at_us) return;
    if (now_us >= hide_at_us) {
        lv_obj_add_flag(sprite, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(backdrop, LV_OBJ_FLAG_HIDDEN);
        hide_at_us = 0;
        char_test = false;
    } else if (char_test) {
        int64_t elapsed = now_us - started_at_us;
        unsigned next_character = (unsigned)(elapsed /
                                             ((int64_t)CLOCK_DECORATION_CHAR_TEST_MS * 1000));
        if (next_character >= CLOCK_DANCE_COUNT) {
            lv_obj_add_flag(sprite, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(backdrop, LV_OBJ_FLAG_HIDDEN);
            hide_at_us = 0;
            char_test = false;
            return;
        }
        if (character != next_character) {
            character = next_character;
            lv_obj_invalidate(backdrop);
            lv_obj_invalidate(sprite);
        }
        unsigned next_pose = (unsigned)(elapsed /
                                       ((int64_t)CLOCK_KITTY_FRAME_MS * 1000)) % CLOCK_KITTY_FRAMES;
        if (pose != next_pose) {
            pose = next_pose;
            lv_obj_invalidate(sprite);
        }
    } else {
        int64_t elapsed = now_us - started_at_us;
        unsigned next_progress = (unsigned)(elapsed / 1000);
        if (next_progress > CLOCK_REVEAL_MS) next_progress = CLOCK_REVEAL_MS;
        if (progress != next_progress) {
            progress = next_progress;
            lv_obj_invalidate(backdrop);
        }
        unsigned next_pose = (unsigned)(elapsed /
                                       ((int64_t)CLOCK_KITTY_FRAME_MS * 1000)) % CLOCK_KITTY_FRAMES;
        if (pose != next_pose) {
            pose = next_pose;
            lv_obj_invalidate(sprite);
        }
        if (progress == CLOCK_REVEAL_MS) {
            uint64_t animation_us = (uint64_t)(elapsed - (int64_t)CLOCK_REVEAL_MS * 1000);
            lv_obj_set_x(sprite, clock_motion_position(&motion, animation_us) * SCENE_PITCH);
            lv_obj_remove_flag(sprite, LV_OBJ_FLAG_HIDDEN);
        }
        else lv_obj_add_flag(sprite, LV_OBJ_FLAG_HIDDEN);
    }
}
