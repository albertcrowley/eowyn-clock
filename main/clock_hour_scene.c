#include "clock_hour_scene.h"
#include "clock_hour_cat.h"
#include "clock_hour_kiki.h"
#include "clock_hour_broom_girl.h"
#include "clock_pixel_ui.h"

enum { SCENE_PITCH = 4, CAT_X = 200, YARN_END = 190, YARN_Y = 55, SLEEP_FRAME_MS = 5000 };
static lv_obj_t *scene;
static clock_hour_scene_kind_t active, next_scene, preview_kind, next_preview = CLOCK_HOUR_CAT;
static bool finale, preview;
static int64_t finale_at;
static int64_t preview_at;
static unsigned cat_pose, yarn_column;
static int yarn_x;
static unsigned flight_pose, flight_x;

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
    d.bg_color = lv_color_hex(shown == CLOCK_HOUR_CAT ? 0x38566b : 0x688eac);
    lv_draw_rect(layer, &d, &area);
    const uint16_t (*pixels)[56 * 56] = shown == CLOCK_HOUR_CAT ? clock_hour_cat_pixels :
                                         shown == CLOCK_HOUR_KIKI ? clock_hour_kiki_pixels : clock_hour_broom_girl_pixels;
    unsigned frame = shown == CLOCK_HOUR_CAT ? cat_pose : flight_pose;
    int sprite_x = shown == CLOCK_HOUR_CAT ? CAT_X : (int)flight_x;
    int sprite_y = shown == CLOCK_HOUR_CAT ? (cat_pose < 2 ? 19 : 14) : 6;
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
    preview_kind = next_preview;
    next_preview = (clock_hour_scene_kind_t)(next_preview + 1);
    if (next_preview >= CLOCK_HOUR_COUNT) next_preview = CLOCK_HOUR_CAT;
    preview_at = now_us;
    cat_pose = flight_pose = yarn_column = flight_x = 0;
    yarn_x = 0;
    set_visibility();
    if (scene) lv_obj_invalidate(scene);
}
void clock_hour_scene_hour(int64_t now_us, clock_hour_scene_kind_t selected)
{
    if (selected < CLOCK_HOUR_NONE || selected >= CLOCK_HOUR_COUNT) selected = CLOCK_HOUR_NONE;
    if (active == CLOCK_HOUR_CAT && !finale) {
        finale = true; finale_at = now_us; next_scene = selected;
        if (!preview) { cat_pose = 2; yarn_x = YARN_END; yarn_column = YARN_END; }
    } else {
        active = selected; finale = false;
        if (!preview) { cat_pose = flight_pose = flight_x = yarn_column = 0; yarn_x = 0; }
    }
    set_visibility();
    if (scene) lv_obj_invalidate(scene);
}
void clock_hour_scene_poll(int64_t now_us, unsigned minute, unsigned second)
{
    if ((!active && !preview) || !scene) return;
    if (finale && now_us - finale_at >= (int64_t)CLOCK_HOUR_SCENE_FINALE_MS * 1000) {
        active = next_scene; next_scene = CLOCK_HOUR_NONE; finale = false; set_visibility();
        if (!active && !preview) return;
        lv_obj_invalidate(scene);
    }
    int64_t preview_ms = preview ? (now_us - preview_at) / 1000 : 0;
    if (preview && preview_ms >= CLOCK_HOUR_SCENE_TEST_MS) {
        preview = false;
        set_visibility();
        if (!active) return;
        lv_obj_invalidate(scene);
    }
    clock_hour_scene_kind_t shown = preview ? preview_kind : active;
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
