#include "clock_hour_scene.h"
#include "clock_hour_cat.h"
#include "clock_hour_kiki.h"
#include "clock_hour_broom_girl.h"
#include "clock_hour_dragon.h"
#include "clock_hour_pet_cat.h"
#include "clock_pixel_ui.h"

enum { SCENE_PITCH = 4, CAT_X = 200, YARN_END = 190, YARN_Y = 55, SLEEP_FRAME_MS = 5000 };
enum { HEALTH_X = 48, HEALTH_CELLS = 180, HEALTH_Y = 31, HOUR_MS = 3600000 };
static unsigned health_cells;
static const clock_hour_scene_kind_t hour_rotation[] = {
    CLOCK_HOUR_CAT, CLOCK_HOUR_KIKI, CLOCK_HOUR_BROOM_GIRL, CLOCK_HOUR_DRAGON,
    CLOCK_HOUR_HEALTH_BAR,
};
enum { HOUR_ROTATION_COUNT = sizeof(hour_rotation) / sizeof(hour_rotation[0]) };

clock_hour_scene_kind_t clock_hour_scene_pick(unsigned roll)
{
    return hour_rotation[roll % HOUR_ROTATION_COUNT];
}

static lv_obj_t *scene;
static clock_hour_scene_kind_t active, next_scene, preview_kind;
static bool finale, preview;
static int64_t finale_at;
static int64_t preview_at;
static unsigned cat_pose, yarn_column;
static int yarn_x;
static unsigned flight_pose, flight_x;
static unsigned dragon_pose, dragon_elapsed, dragon_tick;
static clock_pet_cat_action_t pet_cat_action;
static unsigned pet_cat_pose, pet_cat_x;

unsigned clock_hour_scene_yarn_column(unsigned minute, unsigned second)
{
    unsigned elapsed = (minute < 60 && second < 60) ? minute * 60 + second : 0;
    return elapsed * YARN_END / 3599;
}
unsigned clock_hour_scene_kiki_column(unsigned minute, unsigned second)
{
    unsigned elapsed = (minute < 60 && second < 60) ? minute * 60 + second : 0;
    return elapsed * 200 / 3599;
}
static void set_visibility(void)
{
    if (!scene) return;
    if (active || preview) lv_obj_remove_flag(scene, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(scene, LV_OBJ_FLAG_HIDDEN);
}
static void draw_color_run(lv_layer_t *layer, lv_draw_rect_dsc_t *d,
                           const lv_area_t *area, int x1, int x2, int y)
{
    lv_area_t run = {area->x1 + x1 * SCENE_PITCH, area->y1 + y * SCENE_PITCH,
                     area->x1 + (x2 + 1) * SCENE_PITCH - 1,
                     area->y1 + (y + 1) * SCENE_PITCH - 1};
    lv_draw_rect(layer, d, &run);
}

static void draw_health_bar(lv_layer_t *layer, lv_draw_rect_dsc_t *d, const lv_area_t *area)
{
    static const uint16_t heart[] = {0x0c6, 0x1ef, 0x1ff, 0x1ff, 0x0fe, 0x07c, 0x038, 0x010};
    for (unsigned y = 0; y < sizeof(heart) / sizeof(heart[0]); ++y) {
        d->bg_color = lv_color_hex(y < 3 ? 0xff6380 : 0xe84460);
        for (int x = 0; x < 9; ++x)
            if (heart[y] & (1u << x)) draw_color_run(layer, d, area, 30 + x, 30 + x, 33 + (int)y);
    }

    for (int y = HEALTH_Y; y <= HEALTH_Y + 11; ++y) {
        bool edge = y == HEALTH_Y || y == HEALTH_Y + 11;
        d->bg_color = lv_color_hex(y < HEALTH_Y + 6 ? 0xd0e4ee : 0x819aaf);
        draw_color_run(layer, d, area, HEALTH_X - (edge ? 1 : 2),
                       HEALTH_X + HEALTH_CELLS + (edge ? 0 : 1), y);
        if (edge) continue;
        d->bg_color = lv_color_hex(0x293a52);
        draw_color_run(layer, d, area, HEALTH_X, HEALTH_X + HEALTH_CELLS - 1, y);
        if (health_cells) {
            uint32_t fill = health_cells > HEALTH_CELLS / 2 ? 0x48d986 :
                            health_cells > HEALTH_CELLS / 4 ? 0xffc252 : 0xf05267;
            d->bg_color = lv_color_hex(y == HEALTH_Y + 1 ? 0xffecce : fill);
            draw_color_run(layer, d, area, HEALTH_X, HEALTH_X + (int)health_cells - 1, y);
        }
        d->bg_color = lv_color_hex(0x172238);
        for (int x = HEALTH_X + 18; x < HEALTH_X + HEALTH_CELLS; x += 18)
            draw_color_run(layer, d, area, x, x, y);
    }
}

static void draw_scene(lv_event_t *event)
{
    lv_obj_t *object = lv_event_get_target(event);
    lv_area_t area;
    lv_obj_get_coords(object, &area);
    lv_layer_t *layer = lv_event_get_layer(event);
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_COVER;
    clock_hour_scene_kind_t shown = preview ? preview_kind : active;
    if (shown == CLOCK_HOUR_HEALTH_BAR) {
        d.bg_color = lv_color_hex(0x172238);
        lv_draw_rect(layer, &d, &area);
        draw_health_bar(layer, &d, &area);
        return;
    }
    d.bg_color = lv_color_hex(shown == CLOCK_HOUR_CAT ? 0x38566b :
                              shown == CLOCK_HOUR_DRAGON ? 0x292b43 :
                              shown == CLOCK_HOUR_PET_CAT ? 0x59615c : 0x688eac);
    lv_draw_rect(layer, &d, &area);
    const uint16_t (*pixels)[56 * 56] = shown == CLOCK_HOUR_CAT ? clock_hour_cat_pixels :
                                         shown == CLOCK_HOUR_KIKI ? clock_hour_kiki_pixels :
                                         shown == CLOCK_HOUR_DRAGON ? clock_hour_dragon_pixels :
                                         shown == CLOCK_HOUR_PET_CAT ? clock_hour_pet_cat_pixels[pet_cat_action] : clock_hour_broom_girl_pixels;
    unsigned frame = shown == CLOCK_HOUR_CAT ? cat_pose : shown == CLOCK_HOUR_DRAGON ? dragon_pose :
                     shown == CLOCK_HOUR_PET_CAT ? pet_cat_pose : flight_pose;
    int sprite_x = (shown == CLOCK_HOUR_CAT || shown == CLOCK_HOUR_DRAGON) ? CAT_X :
                   shown == CLOCK_HOUR_PET_CAT ? (int)pet_cat_x : (int)flight_x;
    int sprite_y = shown == CLOCK_HOUR_CAT ? (cat_pose < 2 ? 19 : 14) :
                   shown == CLOCK_HOUR_DRAGON ? 13 : shown == CLOCK_HOUR_PET_CAT ? 13 : 6;
    for (int y = 0; y < 56; ++y) {
        for (int x = 0; x < 56;) {
            unsigned ink = pixels[frame][y * 56 + x];
            if (!ink) { ++x; continue; }
            int end = x;
            while (end + 1 < 56 && pixels[frame][y * 56 + end + 1] == ink) ++end;
            unsigned r = (ink >> 11) & 31, g = (ink >> 5) & 63, b = ink & 31;
            d.bg_color = lv_color_make((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2));
            draw_color_run(layer, &d, &area, sprite_x + x, sprite_x + end, sprite_y + y);
            x = end + 1;
        }
    }
    if (shown == CLOCK_HOUR_CAT) {
        static const uint8_t ball[5][5] = {{0,1,1,1,0},{1,1,2,1,1},{1,2,1,2,1},{1,1,2,1,1},{0,1,1,1,0}};
        for (int y = 0; y < 10; ++y) for (int x = 0; x < 10; ++x) {
            unsigned ink = ball[y / 2][x / 2];
            if (!ink) continue;
            bool stripe = ink == 2 && ((yarn_column / 2 & 1) == 0);
            if (ink == 1 && (yarn_column / 2 & 1) && x / 2 == y / 2 && x >= 2 && x < 8) stripe = true;
            d.bg_color = lv_color_hex(stripe ? 0xa64a68 : 0xffa7be);
            draw_color_run(layer, &d, &area, yarn_x + x, yarn_x + x, YARN_Y + y);
        }
    }
    if (shown == CLOCK_HOUR_DRAGON) {
        // Coins appear steadily throughout the hour, forming a small pile.
        unsigned coins = dragon_elapsed / 300;
        if (coins > 12) coins = 12;
        for (unsigned i = 0; i < coins; ++i) {
            int x = 177 + (int)(i % 4) * 4 + (int)(i / 4 % 2) * 2;
            int y = 61 - (int)(i / 4) * 3;
            d.bg_color = lv_color_hex(i % 3 ? 0xf2bb45 : 0xffe582);
            draw_color_run(layer, &d, &area, x, x + 2, y);
            draw_color_run(layer, &d, &area, x, x + 2, y + 1);
        }
        if (dragon_elapsed < 900) {
            // Three drifting smoke curls, timed to the slow breathing cycle.
            d.bg_color = lv_color_hex(0xadb6be);
            for (int i = 0; i < 3; ++i) {
                int x = 217 - i * 3 - (int)(dragon_tick % 2);
                int y = 57 - i * 3;
                draw_color_run(layer, &d, &area, x, x + 2, y);
                draw_color_run(layer, &d, &area, x - 1, x, y - 1);
            }
        } else if ((dragon_elapsed >= 1800 && dragon_elapsed < 2700 && dragon_tick % 8 < 2) || dragon_pose == 3) {
            // A little flame puff while asleep, or a larger sneeze at the hour.
            d.bg_color = lv_color_hex(0xe85528);
            draw_color_run(layer, &d, &area, 215, 218, 57);
            draw_color_run(layer, &d, &area, 213, 219, 58);
            draw_color_run(layer, &d, &area, 211, 220, 59);
            draw_color_run(layer, &d, &area, 214, 220, 60);
            draw_color_run(layer, &d, &area, 217, 219, 61);
            d.bg_color = lv_color_hex(0xffa52f);
            draw_color_run(layer, &d, &area, 216, 219, 58);
            draw_color_run(layer, &d, &area, 214, 220, 59);
            draw_color_run(layer, &d, &area, 217, 220, 60);
            d.bg_color = lv_color_hex(0xffe478);
            draw_color_run(layer, &d, &area, 218, 220, 59);
        } else if (dragon_elapsed >= 2700 && dragon_tick % 4 < 2) {
            d.bg_color = lv_color_hex(0xffce5c);
            draw_color_run(layer, &d, &area, 213, 214, 55);
            draw_color_run(layer, &d, &area, 209, 209, 51);
            draw_color_run(layer, &d, &area, 218, 218, 49);
        }
        if (dragon_elapsed >= 2700 && dragon_pose != 3 && dragon_tick % 15 < 2) {
            d.bg_color = lv_color_hex(0xf8efb0);
            draw_color_run(layer, &d, &area, 224, 225, 56);
        }
    }
    // Draw the fine grid last; sprite runs can then be batched by color.
    d.bg_color = lv_obj_get_style_bg_color(lv_obj_get_parent(object), 0);
    for (int x = 3; x < 1024; x += SCENE_PITCH) {
        lv_area_t gap = {area.x1 + x, area.y1, area.x1 + x, area.y2};
        lv_draw_rect(layer, &d, &gap);
    }
    for (int y = 3; y < 276; y += SCENE_PITCH) {
        lv_area_t gap = {area.x1, area.y1 + y, area.x2, area.y1 + y};
        lv_draw_rect(layer, &d, &gap);
    }
}
void clock_hour_scene_create(lv_obj_t *screen)
{
    scene = lv_obj_create(screen);
    lv_obj_remove_style_all(scene);
    lv_obj_set_pos(scene, 0, 324);
    lv_obj_set_size(scene, 1024, 276);
    lv_obj_remove_flag(scene, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(scene, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(scene, draw_scene, LV_EVENT_DRAW_MAIN, NULL);
}
bool clock_hour_scene_active(void) { return active != CLOCK_HOUR_NONE; }
clock_hour_scene_kind_t clock_hour_scene_current(void) { return active; }
clock_hour_scene_kind_t clock_hour_scene_preview_kind(void) { return preview ? preview_kind : CLOCK_HOUR_NONE; }
void clock_hour_scene_reset(void) { active = next_scene = CLOCK_HOUR_NONE; finale = false; set_visibility(); }
bool clock_hour_scene_test_active(void) { return preview; }
void clock_hour_scene_test(int64_t now_us)
{
    preview = true;
    preview_kind = hour_rotation[HOUR_ROTATION_COUNT - 1];
    health_cells = HEALTH_CELLS;
    preview_at = now_us;
    pet_cat_action = CLOCK_PET_CAT_SIT;
    pet_cat_pose = pet_cat_x = 0;
    cat_pose = flight_pose = yarn_column = flight_x = 0;
    yarn_x = 0;
    set_visibility();
    if (scene) lv_obj_invalidate(scene);
}
void clock_hour_scene_hour(int64_t now_us, clock_hour_scene_kind_t selected)
{
    if (selected < CLOCK_HOUR_NONE || selected >= CLOCK_HOUR_COUNT) selected = CLOCK_HOUR_NONE;
    if ((active == CLOCK_HOUR_CAT || active == CLOCK_HOUR_DRAGON || active == CLOCK_HOUR_PET_CAT || active == CLOCK_HOUR_HEALTH_BAR) && !finale) {
        finale = true; finale_at = now_us; next_scene = selected;
        if (active == CLOCK_HOUR_HEALTH_BAR && !preview) health_cells = 0;
        if (!preview) { cat_pose = 2; yarn_x = YARN_END; yarn_column = YARN_END; }
    } else {
        active = selected; finale = false;
        if (active == CLOCK_HOUR_HEALTH_BAR && !preview) health_cells = HEALTH_CELLS;
        if (!preview) { cat_pose = flight_pose = flight_x = yarn_column = 0; yarn_x = 0; }
    }
    set_visibility();
    if (scene) lv_obj_invalidate(scene);
}
static void poll_pet_cat(int64_t now_us, int64_t preview_ms, unsigned hour_ms)
{
    enum {
        CAT_STOPS = 12,
        CAT_LAST_STOP_X = 170,
        CAT_WALK_MS = 1200,
        CAT_PREVIEW_STROLL_MS = CLOCK_HOUR_SCENE_TEST_MS - CLOCK_HOUR_SCENE_FINALE_MS
    };
    unsigned time_ms = preview ? (unsigned)preview_ms : hour_ms;
    unsigned stop_ms = preview ? CAT_PREVIEW_STROLL_MS / CAT_STOPS : 5 * 60 * 1000;
    bool ending = preview ? time_ms >= CAT_PREVIEW_STROLL_MS : finale;
    unsigned x, pose;
    clock_pet_cat_action_t action;

    if (ending) {
        unsigned end_ms = preview ? time_ms - CAT_PREVIEW_STROLL_MS : (unsigned)((now_us - finale_at) / 1000);
        x = CAT_LAST_STOP_X;
        if (end_ms < 1000) {
            action = CLOCK_PET_CAT_STRETCH;
            pose = end_ms / 500;
        } else {
            unsigned exit_ms = end_ms - 1000;
            x += exit_ms * (256 - CAT_LAST_STOP_X) / (CLOCK_HOUR_SCENE_FINALE_MS - 1000);
            action = CLOCK_PET_CAT_WALK;
            pose = (exit_ms / 87) % CLOCK_PET_CAT_WALK_FRAMES;
        }
    } else {
        unsigned stop = time_ms / stop_ms;
        unsigned at_stop_ms = time_ms % stop_ms;
        x = stop * CAT_LAST_STOP_X / (CAT_STOPS - 1);
        if (stop > 0 && at_stop_ms < CAT_WALK_MS) {
            unsigned previous_x = (stop - 1) * CAT_LAST_STOP_X / (CAT_STOPS - 1);
            x = previous_x + (x - previous_x) * at_stop_ms / CAT_WALK_MS;
            action = CLOCK_PET_CAT_WALK;
            pose = (at_stop_ms / 140) % CLOCK_PET_CAT_WALK_FRAMES;
        } else {
            unsigned resting_ms = stop > 0 ? at_stop_ms - CAT_WALK_MS : at_stop_ms;
            unsigned stretch_at = preview ? 150 : 20000;
            unsigned stretch_ms = preview ? 600 : 5000;
            bool stretch_stop = stop == 3 || stop == 7 || stop == 10;
            if (stretch_stop && resting_ms >= stretch_at && resting_ms < stretch_at + stretch_ms) {
                action = CLOCK_PET_CAT_STRETCH;
                pose = (resting_ms - stretch_at) >= stretch_ms / 2;
            } else {
                unsigned rest_phase = resting_ms / (preview ? 450 : 30000);
                action = (rest_phase % 2) ? CLOCK_PET_CAT_GROOM : CLOCK_PET_CAT_SIT;
                unsigned pose_tick = resting_ms / (preview ? 220 : 700);
                pose = action == CLOCK_PET_CAT_GROOM ? (pose_tick % 2) : (pose_tick % 8 == 7);
            }
        }
    }
    if (x != pet_cat_x || action != pet_cat_action || pose != pet_cat_pose) {
        pet_cat_action = action;
        pet_cat_x = x;
        pet_cat_pose = pose;
        lv_obj_invalidate(scene);
    }
}

void clock_hour_scene_poll(int64_t now_us, unsigned minute, unsigned second, unsigned millisecond)
{
    if ((!active && !preview) || !scene) return;
    if (finale && now_us - finale_at >= (int64_t)CLOCK_HOUR_SCENE_FINALE_MS * 1000) {
        active = next_scene; next_scene = CLOCK_HOUR_NONE; finale = false; set_visibility();
        if (!active && !preview) return;
        lv_obj_invalidate(scene);
    }
    int64_t preview_ms = preview ? (now_us - preview_at) / 1000 : 0;
    if (preview) {
        int64_t index = preview_ms / CLOCK_HOUR_SCENE_TEST_MS;
        if (index >= HOUR_ROTATION_COUNT) {
            preview = false;
            set_visibility();
            if (!active) return;
            lv_obj_invalidate(scene);
        } else {
            clock_hour_scene_kind_t next = hour_rotation[HOUR_ROTATION_COUNT - 1 - index];
            if (preview_kind != next) {
                preview_kind = next;
                lv_obj_invalidate(scene);
            }
            preview_ms %= CLOCK_HOUR_SCENE_TEST_MS;
        }
    }
    clock_hour_scene_kind_t shown = preview ? preview_kind : active;
    if (shown == CLOCK_HOUR_HEALTH_BAR) {
        unsigned duration = preview ? CLOCK_HOUR_SCENE_TEST_MS - CLOCK_HOUR_SCENE_FINALE_MS : HOUR_MS;
        unsigned elapsed = preview ? (unsigned)preview_ms :
                           finale ? duration : (minute * 60 + second) * 1000 + millisecond;
        unsigned cells = elapsed >= duration ? 0 :
                         ((duration - elapsed) * HEALTH_CELLS + duration - 1) / duration;
        if (cells != health_cells) {
            health_cells = cells;
            lv_obj_invalidate(scene);
        }
        return;
    }
    if (shown == CLOCK_HOUR_PET_CAT) {
        unsigned hour_ms = (minute * 60 + second) * 1000 + millisecond;
        poll_pet_cat(now_us, preview_ms, hour_ms);
        return;
    }
    if (shown == CLOCK_HOUR_DRAGON) {
        bool ending = preview ? preview_ms >= CLOCK_HOUR_SCENE_TEST_MS - CLOCK_HOUR_SCENE_FINALE_MS : finale;
        unsigned elapsed = preview ? (unsigned)(preview_ms * 3600 / (CLOCK_HOUR_SCENE_TEST_MS - CLOCK_HOUR_SCENE_FINALE_MS))
                                   : minute * 60 + second;
        if (elapsed > 3599) elapsed = 3599;
        unsigned tick = (unsigned)((preview ? preview_ms : now_us / 1000) / 1000);
        unsigned pose = ending ? 3 : (elapsed >= 900 && elapsed < 2700 && tick % 10 >= 5) ? 2 : (tick / 5) % 2;
        if (pose != dragon_pose || elapsed != dragon_elapsed || tick != dragon_tick) {
            dragon_pose = pose; dragon_elapsed = elapsed; dragon_tick = tick;
            lv_obj_invalidate(scene);
        }
        return;
    }
    if (shown != CLOCK_HOUR_CAT) {
        unsigned new_x = preview ? (unsigned)(preview_ms * 200 / CLOCK_HOUR_SCENE_TEST_MS)
                                 : clock_hour_scene_kiki_column(minute, second);
        unsigned new_pose = (unsigned)((preview ? preview_ms : now_us / 1000) / 900) % 4;
        if (flight_x != new_x || flight_pose != new_pose) {
            flight_x = new_x; flight_pose = new_pose; lv_obj_invalidate(scene);
        }
        return;
    }
    unsigned new_pose, new_col; int new_x;
    if (preview && preview_ms < CLOCK_HOUR_SCENE_TEST_MS - CLOCK_HOUR_SCENE_FINALE_MS) {
        new_pose = (unsigned)(preview_ms / SLEEP_FRAME_MS) % 2;
        new_col = (unsigned)(preview_ms * YARN_END / (CLOCK_HOUR_SCENE_TEST_MS - CLOCK_HOUR_SCENE_FINALE_MS));
        new_x = (int)new_col;
    } else if (preview || finale) {
        int64_t ms = preview ? preview_ms - (CLOCK_HOUR_SCENE_TEST_MS - CLOCK_HOUR_SCENE_FINALE_MS) : (now_us - finale_at) / 1000;
        new_pose = ms < 600 ? 2 : 3;
        new_x = ms < 600 ? YARN_END : YARN_END - (int)((ms - 600) * (YARN_END + 11) / (CLOCK_HOUR_SCENE_FINALE_MS - 600));
        new_col = (unsigned)(new_x < 0 ? -new_x : new_x);
    } else {
        new_pose = (unsigned)((now_us / 1000) / SLEEP_FRAME_MS) % 2;
        new_col = clock_hour_scene_yarn_column(minute, second);
        new_x = (int)new_col;
    }
    if (cat_pose != new_pose || yarn_x != new_x || yarn_column != new_col) {
        cat_pose = new_pose; yarn_x = new_x; yarn_column = new_col;
        lv_obj_invalidate(scene);
    }
}
