#include "clock_decoration.h"
#include "clock_pixel_ui.h"
#include "clock_kitty_sprite.h"
#include "clock_dance_sprites.h"
#include "clock_reveal.h"
#include "clock_motion.h"
#include <stdlib.h>

static lv_obj_t *sprite;
static lv_obj_t *backdrop;
static int64_t hide_at_us;
static int64_t started_at_us;
static unsigned pose;
static unsigned character;
static bool testing;
static unsigned transition, progress;
static unsigned transition_bag[CLOCK_REVEAL_COUNT];
static uint16_t row_delays[CLOCK_REVEAL_ROWS];
static unsigned transitions_left;
static bool random_seeded;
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
    lv_obj_set_x(sprite, motion.start_cell * CLOCK_PIXEL_PITCH);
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

unsigned clock_decoration_transition(void)
{
    return transition;
}
unsigned clock_decoration_character(void) { return character; }

const clock_dance_style_t clock_dance_styles[CLOCK_DANCE_COUNT] = {
    {"Hello Kitty", 0x284b72}, {"Cinnamoroll", 0x466b9e},
    {"Kuromi", 0xc7a6df}, {"Chococat", 0xe4bc70},
    {"Pompompurin", 0x48779c}, {"Badtz-Maru", 0xc2d6e4},
    {"Pochacco", 0x709b83}, {"Tuxedo Sam", 0xe8c994},
    {"Keroppi", 0x466cab}, {"Mimmy", 0x9b668c},
    {"Snoopy", 0x476f92}, {"Woodstock", 0x527ca6},
    {"Kiki", 0x86a9ca}, {"Jiji", 0xe4bb89},
    {"Calcifer", 0x41576b}, {"Soot sprites", 0xd3b696},
    {"Totoro", 0x6b9b83},
};

static void draw_backdrop(lv_event_t *event)
{
    lv_area_t bounds;
    lv_obj_get_coords(lv_event_get_target(event), &bounds);
    lv_draw_rect_dsc_t cell;
    lv_draw_rect_dsc_init(&cell);
    cell.bg_opa = LV_OPA_COVER;
    cell.bg_color = lv_color_hex(clock_dance_styles[character].background);
    if (progress >= CLOCK_REVEAL_MS) {
        lv_draw_rect(lv_event_get_layer(event), &cell, &bounds);
        cell.bg_color = lv_obj_get_style_bg_color(lv_obj_get_parent(lv_event_get_target(event)), 0);
        for (int x = 7; x < 1024; x += CLOCK_PIXEL_PITCH) {
            lv_area_t gap = {bounds.x1 + x, bounds.y1, bounds.x1 + x + 1, bounds.y2};
            lv_draw_rect(lv_event_get_layer(event), &cell, &gap);
        }
        for (int y = 7; y < 276; y += CLOCK_PIXEL_PITCH) {
            lv_area_t gap = {bounds.x1, bounds.y1 + y, bounds.x2, bounds.y1 + y + 1};
            lv_draw_rect(lv_event_get_layer(event), &cell, &gap);
        }
        return;
    }
    for (int y = 0; y < CLOCK_REVEAL_ROWS; ++y) {
        for (int x = 0; x < CLOCK_REVEAL_COLUMNS; ++x) {
            if (!clock_reveal_cell(transition, progress, x, y, row_delays)) continue;
            lv_area_t pixel = {bounds.x1 + x * CLOCK_PIXEL_PITCH, bounds.y1 + y * CLOCK_PIXEL_PITCH,
                               bounds.x1 + x * CLOCK_PIXEL_PITCH + CLOCK_PIXEL_CELL - 1,
                               bounds.y1 + y * CLOCK_PIXEL_PITCH + CLOCK_PIXEL_CELL - 1};
            lv_draw_rect(lv_event_get_layer(event), &cell, &pixel);
        }
    }
}

static void draw_sprite(lv_event_t *event)
{
    lv_area_t bounds;
    lv_obj_get_coords(lv_event_get_target(event), &bounds);
    lv_draw_rect_dsc_t cell;
    lv_draw_rect_dsc_init(&cell);
    cell.bg_opa = LV_OPA_COVER;
    // Each pose shares a fixed canvas; articulated motion is in the sprite data.
    for (unsigned y = 0; y < CLOCK_KITTY_HEIGHT; ++y) {
        for (unsigned x = 0; x < CLOCK_KITTY_WIDTH; ++x) {
            unsigned index = y * CLOCK_KITTY_WIDTH + x;
            unsigned ink = character ? clock_dance_pixels[character - 1][pose][index] : clock_kitty_pixels[pose][index];
            if (!ink) continue;
            if (character) {
                unsigned r = (ink >> 11) & 31, g = (ink >> 5) & 63, b = ink & 31;
                cell.bg_color = lv_color_make((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2));
            } else cell.bg_color = lv_color_hex(clock_kitty_palette[ink]);
            lv_area_t pixel = {
                .x1 = bounds.x1 + x * CLOCK_PIXEL_PITCH,
                .y1 = bounds.y1 + (y + 1) * CLOCK_PIXEL_PITCH,
            };
            pixel.x2 = pixel.x1 + CLOCK_PIXEL_CELL - 1;
            pixel.y2 = pixel.y1 + CLOCK_PIXEL_CELL - 1;
            lv_draw_rect(lv_event_get_layer(event), &cell, &pixel);
        }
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
    lv_obj_set_size(sprite, CLOCK_KITTY_WIDTH * CLOCK_PIXEL_PITCH,
                    (CLOCK_KITTY_HEIGHT + 1) * CLOCK_PIXEL_PITCH);
    lv_obj_set_pos(sprite, 378, 324);
    lv_obj_remove_flag(sprite, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(sprite, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(sprite, draw_sprite, LV_EVENT_DRAW_MAIN, NULL);
}

void clock_decoration_show(int64_t now_us)
{
    if (!sprite || testing) return;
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

void clock_decoration_test(int64_t now_us)
{
    if (!sprite) return;
    seed_random(now_us);
    testing = true;
    transitions_left = 0;
    character = CLOCK_DANCE_COUNT - 1;
    transition = next_transition();
    choose_motion(CLOCK_DANCE_TEST_MS - CLOCK_REVEAL_MS);
    progress = 0;
    pose = 0;
    started_at_us = now_us;
    hide_at_us = now_us + (int64_t)CLOCK_DANCE_COUNT * CLOCK_DANCE_TEST_MS * 1000;
    lv_obj_add_flag(sprite, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_invalidate(backdrop);
}

void clock_decoration_poll(int64_t now_us)
{
    if (!sprite || !hide_at_us) return;
    if (now_us >= hide_at_us) {
        lv_obj_add_flag(sprite, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(backdrop, LV_OBJ_FLAG_HIDDEN);
        hide_at_us = 0;
        testing = false;
    } else {
        int64_t elapsed = now_us - started_at_us;
        unsigned next_character = testing ? CLOCK_DANCE_COUNT - 1 - (unsigned)(elapsed / ((int64_t)CLOCK_DANCE_TEST_MS * 1000)) : character;
        unsigned next_progress = (unsigned)((testing ? elapsed % ((int64_t)CLOCK_DANCE_TEST_MS * 1000) : elapsed) / 1000);
        if (next_progress > CLOCK_REVEAL_MS) next_progress = CLOCK_REVEAL_MS;
        if (character != next_character) {
            transition = next_transition();
            choose_motion(CLOCK_DANCE_TEST_MS - CLOCK_REVEAL_MS);
        }
        if (progress != next_progress || character != next_character) {
            progress = next_progress;
            lv_obj_invalidate(backdrop);
        }
        unsigned next_pose = (unsigned)((elapsed % ((int64_t)CLOCK_DANCE_TEST_MS * 1000)) /
                                       ((int64_t)CLOCK_KITTY_FRAME_MS * 1000)) % CLOCK_KITTY_FRAMES;
        if (pose != next_pose || character != next_character) {
            pose = next_pose;
            character = next_character;
            lv_obj_invalidate(sprite);
        }
        if (progress == CLOCK_REVEAL_MS) {
            uint64_t animation_us = (uint64_t)((testing ? elapsed % ((int64_t)CLOCK_DANCE_TEST_MS * 1000) : elapsed) - (int64_t)CLOCK_REVEAL_MS * 1000);
            lv_obj_set_x(sprite, clock_motion_position(&motion, animation_us) * CLOCK_PIXEL_PITCH);
            lv_obj_remove_flag(sprite, LV_OBJ_FLAG_HIDDEN);
        }
        else lv_obj_add_flag(sprite, LV_OBJ_FLAG_HIDDEN);
    }
}
