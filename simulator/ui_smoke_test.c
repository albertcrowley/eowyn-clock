#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "lvgl.h"
#include "chime.h"
#include "clock_decoration.h"
#include "clock_hour_scene.h"
#include "clock_kitty_sprite.h"
#include "clock_reveal.h"
#include "clock_motion.h"
#include "clock_dance_sprites.h"
#include "clock_platform.h"
#include "clock_ui.h"
#include "clock_network.h"

void clock_network_simulate_utc(int64_t utc_seconds, int64_t sampled_at_us);

static uint32_t test_tick;
static lv_point_t test_pointer_point;
static lv_indev_state_t test_pointer_state;

static void read_test_pointer(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    data->point = test_pointer_point;
    data->state = test_pointer_state;
}

static lv_indev_t *create_test_pointer(void)
{
    lv_indev_t *pointer = lv_indev_create();
    lv_indev_set_type(pointer, LV_INDEV_TYPE_POINTER);
    lv_indev_set_mode(pointer, LV_INDEV_MODE_EVENT);
    lv_indev_set_read_cb(pointer, read_test_pointer);
    return pointer;
}

static void test_click(lv_indev_t *pointer, lv_obj_t *target)
{
    lv_obj_update_layout(lv_screen_active());
    lv_area_t area;
    lv_obj_get_coords(target, &area);
    test_pointer_point = (lv_point_t){(area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2};
    test_pointer_state = LV_INDEV_STATE_PRESSED;
    lv_indev_read(pointer);
    lv_indev_read(pointer);
    test_pointer_state = LV_INDEV_STATE_RELEASED;
    lv_indev_read(pointer);
}

static uint32_t rgb(lv_color_t color)
{
    return lv_color_to_u32(color) & 0xffffff;
}

static uint32_t read_test_tick(void)
{
    return test_tick;
}

static int hidden(lv_obj_t *object)
{
    for (; object; object = lv_obj_get_parent(object)) {
        if (lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN)) {
            return 1;
        }
    }
    return 0;
}

static lv_obj_t *find_sprite(lv_obj_t *screen)
{
    for (uint32_t i = 0; i < lv_obj_get_child_count(screen); ++i) {
        lv_obj_t *child = lv_obj_get_child(screen, i);
        if (lv_obj_get_width(child) == 224 && lv_obj_get_height(child) == 224) return child;
    }
    return NULL;
}

static uint32_t rendered_pixel(int32_t x, int32_t y)
{
    lv_draw_buf_t *buffer = lv_display_get_buf_active(lv_display_get_default());
    const uint32_t *row = (const uint32_t *)(buffer->data + y * buffer->header.stride);
    return row[x] & 0xffffff;
}

static uint32_t sprite_hash(lv_obj_t *sprite)
{
    lv_area_t area;
    lv_obj_get_coords(sprite, &area);
    uint32_t hash = 2166136261u;
    for (int y = area.y1; y <= area.y2; ++y)
        for (int x = area.x1; x <= area.x2; ++x)
            hash = (hash ^ rendered_pixel(x, y)) * 16777619u;
    return hash;
}

static int check_sprite(lv_obj_t *sprite, uint32_t background)
{
    lv_area_t area;
    lv_obj_get_coords(sprite, &area);
    if (area.x1 % 4 || area.y1 % 4 || area.y2 >= 600) return 0;
    unsigned lit = 0;
    for (int y = area.y1; y <= area.y2; ++y) {
        for (int x = area.x1; x <= area.x2; ++x) {
            uint32_t color = rendered_pixel(x, y);
            if ((x % 4 == 3 || y % 4 == 3) && color != background) return 0;
            lit += color == 0xffffff || color == 0xff0000 || color == 0x0000ff;
        }
    }
    return lit > 5000;
}

static lv_obj_t *find_label(lv_obj_t *parent, const char *text)
{
    if (lv_obj_check_type(parent, &lv_label_class) &&
        strcmp(lv_label_get_text(parent), text) == 0) {
        return parent;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(parent); ++i) {
        lv_obj_t *found = find_label(lv_obj_get_child(parent, i), text);
        if (found) {
            return found;
        }
    }
    return NULL;
}

static lv_obj_t *find_slider(lv_obj_t *parent)
{
    if (lv_obj_check_type(parent, &lv_slider_class)) {
        return parent;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(parent); ++i) {
        lv_obj_t *found = find_slider(lv_obj_get_child(parent, i));
        if (found) {
            return found;
        }
    }
    return NULL;
}

static lv_obj_t *find_beep_selector(lv_obj_t *parent)
{
    if (lv_obj_check_type(parent, &lv_buttonmatrix_class)) {
        return parent;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(parent); ++i) {
        lv_obj_t *found = find_beep_selector(lv_obj_get_child(parent, i));
        if (found) {
            return found;
        }
    }
    return NULL;
}

static lv_obj_t *find_button(lv_obj_t *parent, const char *text)
{
    if (lv_obj_check_type(parent, &lv_label_class) &&
        strcmp(lv_label_get_text(parent), text) == 0 &&
        lv_obj_check_type(lv_obj_get_parent(parent), &lv_button_class)) {
        return lv_obj_get_parent(parent);
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(parent); ++i) {
        lv_obj_t *found = find_button(lv_obj_get_child(parent, i), text);
        if (found) {
            return found;
        }
    }
    return NULL;
}

static lv_obj_t *find_swatch(lv_obj_t *panel, uint32_t color, unsigned row)
{
    for (uint32_t i = 0; i < lv_obj_get_child_count(panel); ++i) {
        lv_obj_t *child = lv_obj_get_child(panel, i);
        if (lv_obj_check_type(child, &lv_button_class) &&
            rgb(lv_obj_get_style_bg_color(child, 0)) == color) {
            if (row-- == 0) {
                return child;
            }
        }
    }
    return NULL;
}

int simulator_ui_smoke_test(lv_obj_t *screen)
{
    lv_obj_t *startup_dialog = lv_obj_get_parent(lv_obj_get_parent(find_label(screen, "Hour +")));
    lv_obj_t *options_title = find_label(screen, "Options");
    if (!find_label(screen, "10:20") || !find_label(screen, "AM") || !hidden(startup_dialog) ||
        !hidden(options_title) || rendered_pixel(7, 0) == 0x000000) return 139;
    lv_indev_t *startup_pointer = create_test_pointer();
    test_click(startup_pointer, screen);
    lv_indev_delete(startup_pointer);
    lv_refr_now(NULL);
    if (!hidden(options_title) || rendered_pixel(7, 0) != 0x000000) return 140;
    if (clock_hour_scene_yarn_column(0, 0) != 0 || clock_hour_scene_yarn_column(59, 59) != 190 ||
        clock_hour_scene_yarn_column(30, 0) != 95) return 69;
    if (clock_hour_scene_kiki_column(0, 0) != 0 || clock_hour_scene_kiki_column(30, 0) != 100 ||
        clock_hour_scene_kiki_column(59, 59) != 200) return 84;
    clock_hour_scene_hour(1000000, true);
    if (!clock_hour_scene_active()) return 70;
    clock_hour_scene_poll(1801000000, 30, 0, 0);
    lv_refr_now(NULL);
    if (rendered_pixel(0, 324) != 0x38566b || rendered_pixel(97 * 4, 324 + 55 * 4) != 0xffa7be ||
        rendered_pixel(229 * 4, 324 + 64 * 4) != 0x393839 ||
        rendered_pixel(228 * 4, 324 + 29 * 4) != 0x9cbeff) return 74;
    clock_hour_scene_hour(3601000000LL, false);
    clock_hour_scene_poll(3603999999LL, 0, 2, 0);
    if (!clock_hour_scene_active()) return 71;
    clock_hour_scene_poll(3604000000LL, 0, 3, 0);
    if (clock_hour_scene_active()) return 72;
    clock_hour_scene_hour(4000000000LL, true);
    clock_hour_scene_hour(7600000000LL, true);
    clock_hour_scene_poll(7603000000LL, 0, 3, 0);
    if (!clock_hour_scene_active()) return 73;
    clock_hour_scene_reset();
    clock_hour_scene_hour(8000000000LL, CLOCK_HOUR_KIKI);
    if (clock_hour_scene_current() != CLOCK_HOUR_KIKI) return 85;
    clock_hour_scene_hour(11600000000LL, CLOCK_HOUR_NONE);
    if (clock_hour_scene_active()) return 86;
    clock_hour_scene_hour(12000000000LL, CLOCK_HOUR_CAT);
    clock_hour_scene_hour(15600000000LL, CLOCK_HOUR_KIKI);
    if (clock_hour_scene_current() != CLOCK_HOUR_CAT) return 90;
    clock_hour_scene_poll(15603000000LL, 0, 3, 0);
    if (clock_hour_scene_current() != CLOCK_HOUR_KIKI) return 91;
    clock_hour_scene_reset();
    for (unsigned start = 0; start <= CLOCK_MOTION_MAX_CELL; ++start) {
        for (int direction = -1; direction <= 1; direction += 2) {
            const unsigned speeds[] = {0, CLOCK_MOTION_SLOW, CLOCK_MOTION_FAST};
            for (unsigned speed = 0; speed < 3; ++speed) {
                clock_motion_t motion = {start, direction, speeds[speed]};
                if (clock_motion_position(&motion, 0) != start) return 51;
                for (unsigned t = 0; t <= 200; ++t) {
                    unsigned x = clock_motion_position(&motion, (uint64_t)t * 100000);
                    if (x > CLOCK_MOTION_MAX_CELL || (!speeds[speed] && x != start)) return 52;
                }
            }
        }
    }
    clock_motion_t right = {20, 1, CLOCK_MOTION_FAST}, left = {60, -1, CLOCK_MOTION_SLOW};
    if (clock_motion_position(&right, 1000000) != 20 + CLOCK_MOTION_FAST ||
        clock_motion_position(&left, 1000000) != 60 - CLOCK_MOTION_SLOW) return 53;
    uint16_t row_delays[CLOCK_REVEAL_ROWS];
    for (unsigned y = 0; y < CLOCK_REVEAL_ROWS; ++y) row_delays[y] = (CLOCK_REVEAL_ROWS - 1 - y) * 12;
    for (unsigned y = 0; y + 1 < CLOCK_REVEAL_ROWS; y += 2) {
        for (unsigned x = 0; x < CLOCK_REVEAL_COLUMNS; x += 2) {
            bool expected = clock_reveal_cell(1, 300, x, y, row_delays);
            if (clock_reveal_cell(1, 300, x + 1, y, row_delays) != expected ||
                clock_reveal_cell(1, 300, x, y + 1, row_delays) != expected ||
                clock_reveal_cell(1, 300, x + 1, y + 1, row_delays) != expected) return 48;
        }
    }
    if (!clock_reveal_cell(3, 8, 0, CLOCK_REVEAL_ROWS - 1, row_delays) ||
        clock_reveal_cell(3, 8, 0, CLOCK_REVEAL_ROWS - 2, row_delays) ||
        !clock_reveal_cell(3, 100, 3, CLOCK_REVEAL_ROWS - 3, row_delays) ||
        clock_reveal_cell(3, 100, 100, CLOCK_REVEAL_ROWS - 3, row_delays)) return 49;
    for (unsigned mode = 0; mode < CLOCK_REVEAL_COUNT; ++mode)
        for (unsigned y = 0; y < CLOCK_REVEAL_ROWS; ++y)
            for (unsigned x = 0; x < CLOCK_REVEAL_COLUMNS; ++x)
                if (!clock_reveal_cell(mode, CLOCK_REVEAL_MS, x, y, row_delays)) return 50;
    lv_draw_buf_t *buffer = lv_display_get_buf_active(lv_display_get_default());
    if (!buffer) {
        return 6;
    }
    if (rendered_pixel(7, 0) != 0x000000) {
        return 7;
    }
    lv_obj_t *sprite = find_sprite(screen);
    if (!sprite || !lv_obj_has_flag(sprite, LV_OBJ_FLAG_HIDDEN)) {
        return 8;
    }
    lv_obj_t *slider = find_slider(screen);
    lv_obj_t *brightness_title = find_label(screen, "Brightness: 100%");
    if (!brightness_title) return 130;
    lv_obj_t *options_panel = lv_obj_get_parent(brightness_title);
    lv_obj_t *brightness_slider = NULL;
    for (uint32_t i = 0; i < lv_obj_get_child_count(options_panel); ++i) {
        lv_obj_t *child = lv_obj_get_child(options_panel, i);
        if (lv_obj_check_type(child, &lv_slider_class) && child != slider) brightness_slider = child;
    }
    if (!brightness_slider || lv_slider_get_value(brightness_slider) != 100 ||
        lv_slider_get_min_value(brightness_slider) != 5) return 131;
    lv_slider_set_value(brightness_slider, 35, LV_ANIM_OFF);
    lv_obj_send_event(brightness_slider, LV_EVENT_VALUE_CHANGED, NULL);
    if (!find_label(screen, "Brightness: 35%")) return 132;
    if (!slider || chime_get_volume() != 50 || !find_label(screen, "Volume: 50%")) {
        return 1;
    }
    const unsigned volumes[] = {100, 50, 0};
    for (unsigned i = 0; i < 3; ++i) {
        char label[32];
        snprintf(label, sizeof(label), "Volume: %u%%", volumes[i]);
        lv_slider_set_value(slider, (int32_t)volumes[i], LV_ANIM_OFF);
        lv_obj_send_event(slider, LV_EVENT_VALUE_CHANGED, NULL);
        if (chime_get_volume() != volumes[i] || !find_label(screen, label)) {
            return 2;
        }
    }
    lv_obj_t *hour = find_label(screen, "Hour +");
    lv_obj_t *start = find_label(screen, "Start");
    if (!hour || !start) {
        return 3;
    }
    lv_obj_send_event(screen, LV_EVENT_PRESSED, NULL);
    lv_obj_t *startup_sounds = find_button(options_panel, "Sounds");
    if (!startup_sounds) return 54;
    lv_obj_send_event(startup_sounds, LV_EVENT_CLICKED, NULL);
    lv_obj_t *sound_title = find_label(screen, "Choose sounds");
    if (!sound_title || hidden(sound_title)) return 55;
    lv_obj_t *sound_panel = lv_obj_get_parent(sound_title);
    lv_obj_t *sound_pickers[CHIME_SLOT_COUNT] = {0};
    unsigned picker_count = 0;
    for (uint32_t i = 0; i < lv_obj_get_child_count(sound_panel); ++i) {
        lv_obj_t *child = lv_obj_get_child(sound_panel, i);
        if (lv_obj_check_type(child, &lv_dropdown_class) && picker_count < CHIME_SLOT_COUNT)
            sound_pickers[picker_count++] = child;
    }
    if (picker_count != CHIME_SLOT_COUNT ||
        lv_dropdown_get_option_count(sound_pickers[CHIME_SLOT_HOUR]) != CHIME_SOUND_COUNT) return 56;
    lv_dropdown_set_selected(sound_pickers[CHIME_SLOT_HOUR], CHIME_SOUND_FIRST_CLIP);
    lv_obj_send_event(sound_pickers[CHIME_SLOT_HOUR], LV_EVENT_VALUE_CHANGED, NULL);
    lv_dropdown_set_selected(sound_pickers[CHIME_SLOT_QUARTER], CHIME_SOUND_RETRO);
    lv_obj_send_event(sound_pickers[CHIME_SLOT_QUARTER], LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_send_event(find_button(sound_panel, "Back"), LV_EVENT_CLICKED, NULL);
    if (chime_get_sound(CHIME_SLOT_HOUR) != CHIME_SOUND_FIRST_CLIP ||
        chime_get_sound(CHIME_SLOT_QUARTER) != CHIME_SOUND_RETRO || !hidden(sound_panel)) return 57;
    lv_obj_send_event(find_button(options_panel, "Set time"), LV_EVENT_CLICKED, NULL);
    lv_obj_send_event(lv_obj_get_parent(hour), LV_EVENT_CLICKED, NULL);
    if (!find_label(screen, "11 : 20 AM")) {
        return 4;
    }
    lv_obj_send_event(lv_obj_get_parent(start), LV_EVENT_CLICKED, NULL);
    if (!find_label(screen, "11:20") || !find_label(screen, "AM")) {
        return 5;
    }
    if (clock_hour_scene_active()) return 79;
    clock_hour_scene_reset();
    clock_decoration_show(clock_platform_now_us());
    lv_obj_t *done = lv_obj_get_parent(find_label(screen, "Done"));
    lv_obj_t *set_time = lv_obj_get_parent(find_label(screen, "Set time"));
    lv_obj_t *cancel = lv_obj_get_parent(find_label(screen, "Cancel"));
    if (!hidden(slider) || !hidden(done) || !hidden(start)) {
        return 15;
    }
    lv_obj_send_event(screen, LV_EVENT_PRESSED, NULL);
    if (hidden(slider) || hidden(set_time) || hidden(done)) {
        return 16;
    }
    lv_obj_t *set_timer = find_button(screen, "Set timer");
    if (!set_timer || hidden(set_timer)) return 58;
    lv_obj_update_layout(screen);
    lv_area_t timer_button_area;
    lv_obj_get_coords(set_timer, &timer_button_area);
    test_pointer_point.x = (timer_button_area.x1 + timer_button_area.x2) / 2;
    test_pointer_point.y = (timer_button_area.y1 + timer_button_area.y2) / 2;
    lv_obj_send_event(done, LV_EVENT_CLICKED, NULL);

    lv_indev_t *pointer = lv_indev_create();
    lv_indev_set_type(pointer, LV_INDEV_TYPE_POINTER);
    lv_indev_set_mode(pointer, LV_INDEV_MODE_EVENT);
    lv_indev_set_read_cb(pointer, read_test_pointer);
    test_pointer_state = LV_INDEV_STATE_PRESSED;
    lv_indev_read(pointer);
    lv_indev_read(pointer);
    lv_indev_read(pointer);
    test_pointer_state = LV_INDEV_STATE_RELEASED;
    lv_indev_read(pointer);

    lv_obj_t *timer_heading = find_label(screen, "Set timer (MM:SS)");
    if (hidden(set_timer) || !timer_heading || !hidden(timer_heading)) return 111;
    test_pointer_state = LV_INDEV_STATE_PRESSED;
    lv_indev_read(pointer);
    test_pointer_state = LV_INDEV_STATE_RELEASED;
    lv_indev_read(pointer);
    lv_indev_delete(pointer);
    if (!timer_heading || hidden(timer_heading)) return 59;
    lv_obj_t *timer_panel = lv_obj_get_parent(timer_heading);
    unsigned plus_count = 0;
    lv_obj_t *seconds_plus = NULL;
    for (uint32_t i = 0; i < lv_obj_get_child_count(timer_panel); ++i) {
        lv_obj_t *child = lv_obj_get_child(timer_panel, i);
        if (lv_obj_check_type(child, &lv_button_class)) {
            lv_obj_t *label = lv_obj_get_child(child, 0);
            if (label && lv_obj_check_type(label, &lv_label_class) && strcmp(lv_label_get_text(label), "+") == 0 && ++plus_count == 4) seconds_plus = child;
        }
    }
    if (!seconds_plus) return 60;
    lv_obj_send_event(seconds_plus, LV_EVENT_CLICKED, NULL);
    lv_obj_send_event(find_button(timer_panel, "Start timer"), LV_EVENT_CLICKED, NULL);
    if (!hidden(timer_panel)) return 61;
    Sleep(150);
    lv_timer_handler();
    lv_obj_t *countdown_label = find_label(screen, "00:01");
    lv_obj_t *ampm_label = find_label(screen, "AM");
    if (!countdown_label || hidden(countdown_label) || !ampm_label || !hidden(ampm_label)) return 65;
    Sleep(1200);
    lv_timer_handler();
    lv_obj_t *alarm_stop = find_button(screen, "Stop");
    if (!alarm_stop || hidden(alarm_stop)) return 62;
    if (!find_label(screen, "11:20") || hidden(ampm_label)) return 66;
    lv_obj_send_event(alarm_stop, LV_EVENT_CLICKED, NULL);
    if (!hidden(alarm_stop)) return 63;
    lv_obj_send_event(screen, LV_EVENT_PRESSED, NULL);
    lv_obj_send_event(set_timer, LV_EVENT_CLICKED, NULL);
    lv_obj_send_event(seconds_plus, LV_EVENT_CLICKED, NULL);
    lv_obj_send_event(seconds_plus, LV_EVENT_CLICKED, NULL);
    lv_obj_send_event(find_button(timer_panel, "Start timer"), LV_EVENT_CLICKED, NULL);
    Sleep(150);
    lv_timer_handler();
    if (!find_label(screen, "00:02") || !hidden(ampm_label)) return 67;
    lv_obj_send_event(screen, LV_EVENT_PRESSED, NULL);
    if (!find_button(screen, "Cancel timer") || hidden(set_timer)) return 80;
    lv_obj_send_event(set_timer, LV_EVENT_CLICKED, NULL);
    if (!hidden(timer_panel) || !find_button(screen, "Set timer")) return 81;
    Sleep(150);
    lv_timer_handler();
    if (!find_label(screen, "11:20") || hidden(ampm_label)) return 68;
    lv_obj_t *beep_selector = find_beep_selector(screen);
    if (!beep_selector || hidden(beep_selector) || chime_get_mode() != CHIME_MODE_ALWAYS ||
        !lv_buttonmatrix_has_button_ctrl(beep_selector, CHIME_MODE_ALWAYS, LV_BUTTONMATRIX_CTRL_CHECKED)) {
        return 35;
    }
    for (unsigned mode = CHIME_MODE_OFF; mode <= CHIME_MODE_ALWAYS; ++mode) {
        lv_buttonmatrix_set_selected_button(beep_selector, mode);
        lv_buttonmatrix_set_button_ctrl(beep_selector, mode, LV_BUTTONMATRIX_CTRL_CHECKED);
        lv_obj_send_event(beep_selector, LV_EVENT_VALUE_CHANGED, NULL);
        if (chime_get_mode() != (chime_mode_t)mode) {
            return 36;
        }
    }
    lv_obj_send_event(done, LV_EVENT_CLICKED, NULL);
    if (!hidden(slider)) {
        return 17;
    }
    lv_obj_send_event(screen, LV_EVENT_PRESSED, NULL);
    lv_obj_send_event(set_time, LV_EVENT_CLICKED, NULL);
    if (hidden(start)) {
        return 18;
    }
    lv_obj_send_event(cancel, LV_EVENT_CLICKED, NULL);
    if (!hidden(start) || hidden(slider)) {
        return 19;
    }
    lv_obj_send_event(done, LV_EVENT_CLICKED, NULL);
    lv_obj_t *corner = sprite;
    int64_t preview_start = clock_platform_now_us();
    clock_decoration_show(preview_start);
    clock_decoration_poll(preview_start + 1200000);
    lv_refr_now(NULL);
    lv_area_t decoration_area, time_area;
    lv_obj_get_coords(corner, &decoration_area);
    lv_obj_t *time = find_label(screen, "11:20");
    lv_obj_get_coords(time, &time_area);
    lv_obj_get_transformed_area(time, &time_area, 0);
    if (time_area.y2 >= decoration_area.y1 || time_area.y1 > 30 ||
        lv_area_get_height(&time_area) < 240 ||
        time_area.x1 < 0 || time_area.x2 >= 1024 || time_area.y2 >= 480) {
        return 10;
    }
    if (hidden(sprite)) return 33;
    int64_t now = preview_start + 1200000;
    int64_t duration = (int64_t)CLOCK_DECORATION_DURATION_MS * 1000;
    lv_refr_now(NULL);
    uint32_t frames[CLOCK_KITTY_FRAMES];
    frames[0] = sprite_hash(sprite);
    for (unsigned frame = 1; frame <= CLOCK_KITTY_FRAMES; ++frame) {
        clock_decoration_poll(now + (int64_t)frame * CLOCK_KITTY_FRAME_MS * 1000);
        lv_refr_now(NULL);
        uint32_t hash = sprite_hash(sprite);
        if (hidden(sprite)) return 11;
        if (frame == CLOCK_KITTY_FRAMES) {
            if (hash != frames[0]) return 11;
        } else {
            for (unsigned previous = 0; previous < frame; ++previous)
                if (frames[previous] == hash) return 11;
            frames[frame] = hash;
        }
    }
    now = preview_start;
    clock_hour_scene_hour(now, CLOCK_HOUR_KIKI);
    clock_decoration_test(now);
    if (!clock_hour_scene_test_active() || !hidden(sprite) ||
        clock_hour_scene_preview_kind() != CLOCK_HOUR_HEALTH_BAR) return 43;
    clock_hour_scene_poll(now, 42, 0, 0);
    lv_refr_now(NULL);
    if (rendered_pixel(225 * 4, 324 + 36 * 4) != 0x48d986) return 105;
    clock_hour_scene_poll(now + 13500000, 42, 13, 500);
    lv_refr_now(NULL);
    if (rendered_pixel(60 * 4, 324 + 36 * 4) != 0xffc252 ||
        rendered_pixel(225 * 4, 324 + 36 * 4) != 0x293a52) return 109;
    clock_hour_scene_poll(now + 24500000, 42, 24, 500);
    lv_refr_now(NULL);
    if (rendered_pixel(60 * 4, 324 + 36 * 4) != 0xf05267) return 110;
    clock_hour_scene_poll(now + 27000000, 42, 27, 0);
    lv_refr_now(NULL);
    if (rendered_pixel(60 * 4, 324 + 36 * 4) != 0x293a52) return 107;
    now += 30000000;
    clock_hour_scene_poll(now, 42, 30, 0);
    if (clock_hour_scene_preview_kind() != CLOCK_HOUR_DRAGON) return 108;
    lv_refr_now(NULL);
    if (rendered_pixel(177 * 4, 324 + 61 * 4) != 0x292b43 ||
        rendered_pixel(217 * 4, 324 + 57 * 4) != 0xadb6be) return 98;
    clock_hour_scene_poll(now + 15000000, 42, 15, 0);
    lv_refr_now(NULL);
    if (rendered_pixel(177 * 4, 324 + 61 * 4) != 0xffe582 ||
        rendered_pixel(181 * 4, 324 + 61 * 4) != 0xf2bb45) return 99;
    clock_hour_scene_poll(now + 27000000, 42, 27, 0);
    lv_refr_now(NULL);
    if (rendered_pixel(218 * 4, 324 + 59 * 4) != 0xffe478) return 100;
    clock_hour_scene_poll(now + 30000000, 42, 30, 0);
    if (clock_hour_scene_preview_kind() != CLOCK_HOUR_BROOM_GIRL) return 93;
    lv_refr_now(NULL);
    if (rendered_pixel(34 * 4, 324 + 14 * 4) != 0xd63439) return 94;
    clock_hour_scene_poll(now + 45000000, 42, 45, 0);
    lv_refr_now(NULL);
    if (rendered_pixel(34 * 4, 324 + 14 * 4) != 0x688eac) return 95;
    clock_hour_scene_poll(now + 60000000, 43, 0, 0);
    if (clock_hour_scene_preview_kind() != CLOCK_HOUR_KIKI) return 87;
    lv_refr_now(NULL);
    if (rendered_pixel(29 * 4, 324 + 11 * 4) != 0xff0810) return 88;
    clock_hour_scene_poll(now + 75000000, 43, 15, 0);
    lv_refr_now(NULL);
    if (rendered_pixel(29 * 4, 324 + 11 * 4) != 0x688eac ||
        rendered_pixel(129 * 4, 324 + 11 * 4) != 0xff0810) return 89;
    clock_hour_scene_poll(now + 90000000, 43, 30, 0);
    if (clock_hour_scene_preview_kind() != CLOCK_HOUR_CAT) return 97;
    lv_refr_now(NULL);
    if (rendered_pixel(2 * 4, 324 + 55 * 4) != 0xffa7be) return 44;
    clock_hour_scene_poll(now + 103500000, 43, 43, 0);
    lv_refr_now(NULL);
    if (rendered_pixel(97 * 4, 324 + 55 * 4) != 0xffa7be) return 45;
    clock_hour_scene_poll(now + 117000000, 43, 57, 0);
    lv_refr_now(NULL);
    if (rendered_pixel(192 * 4, 324 + 55 * 4) != 0xffa7be) return 46;
    clock_hour_scene_poll(now + 120000000, 44, 0, 0);
    if (clock_hour_scene_test_active() || clock_hour_scene_current() != CLOCK_HOUR_KIKI) return 101;
    clock_decoration_test(now);
    clock_hour_scene_poll(now + 150000001, 44, 0, 0);
    if (clock_hour_scene_test_active()) return 102;
    clock_hour_scene_reset();
    clock_hour_scene_hour(now, CLOCK_HOUR_DRAGON);
    clock_hour_scene_hour(now + 3600000000LL, CLOCK_HOUR_KIKI);
    if (clock_hour_scene_current() != CLOCK_HOUR_DRAGON) return 103;
    clock_hour_scene_poll(now + 3603000000LL, 0, 3, 0);
    if (clock_hour_scene_current() != CLOCK_HOUR_KIKI) return 104;
    clock_hour_scene_reset();

    // The scheduled roster excludes the walking cat and includes the health bar.
    bool health_in_rotation = false;
    for (unsigned roll = 0; roll < CLOCK_HOUR_COUNT * 2; ++roll) {
        clock_hour_scene_kind_t kind = clock_hour_scene_pick(roll);
        if (kind == CLOCK_HOUR_PET_CAT || kind == CLOCK_HOUR_NONE) return 112;
        if (kind == CLOCK_HOUR_HEALTH_BAR) health_in_rotation = true;
    }
    if (!health_in_rotation) return 113;
    clock_hour_scene_hour(now, CLOCK_HOUR_HEALTH_BAR);
    clock_hour_scene_poll(now + 1800000000LL, 30, 0, 0);
    lv_refr_now(NULL);
    if (rendered_pixel(60 * 4, 324 + 36 * 4) != 0xffc252 ||
        rendered_pixel(225 * 4, 324 + 36 * 4) != 0x293a52) return 114;
    clock_hour_scene_hour(now + 3600000000LL, CLOCK_HOUR_NONE);
    clock_hour_scene_poll(now + 3600000000LL, 0, 0, 0);
    lv_refr_now(NULL);
    if (rendered_pixel(60 * 4, 324 + 36 * 4) != 0x293a52) return 115;
    clock_hour_scene_poll(now + 3603000000LL, 0, 3, 0);
    if (clock_hour_scene_active()) return 116;
    clock_decoration_show(now);
    clock_decoration_poll(now + duration - 1);
    if (lv_obj_has_flag(corner, LV_OBJ_FLAG_HIDDEN)) {
        return 12;
    }
    clock_decoration_poll(now + duration);
    if (!lv_obj_has_flag(corner, LV_OBJ_FLAG_HIDDEN)) {
        return 13;
    }
    if (find_button(screen, "Test char") || find_button(screen, "Test animations")) return 141;
    clock_decoration_test_chars(now);
    if (!clock_decoration_char_test_active() || hidden(sprite)) return 118;
    for (unsigned i = 0; i < CLOCK_DANCE_COUNT; ++i) {
        clock_decoration_poll(now + (int64_t)i * CLOCK_DECORATION_CHAR_TEST_MS * 1000);
        lv_refr_now(NULL);
        if (rendered_pixel(0, 324) != clock_dance_styles[i].background) return 119;
    }
    // Cinnamoroll is the second character. Verify all four rendered poses
    // advance in place and loop while the test holds him on screen.
    int64_t cinnamoroll_start = now + (int64_t)CLOCK_DECORATION_CHAR_TEST_MS * 1000;
    uint32_t cinnamoroll_frames[CLOCK_KITTY_FRAMES];
    for (unsigned frame = 0; frame <= CLOCK_KITTY_FRAMES; ++frame) {
        clock_decoration_poll(cinnamoroll_start + (int64_t)frame * CLOCK_KITTY_FRAME_MS * 1000);
        lv_refr_now(NULL);
        uint32_t hash = sprite_hash(sprite);
        if (hidden(sprite) || rendered_pixel(0, 324) != clock_dance_styles[1].background) return 121;
        if (frame == CLOCK_KITTY_FRAMES) {
            if (hash != cinnamoroll_frames[0]) return 122;
        } else {
            for (unsigned prior = 0; prior < frame; ++prior)
                if (cinnamoroll_frames[prior] == hash) return 123;
            cinnamoroll_frames[frame] = hash;
        }
    }
    // Jiji's seated poses must all render and return to the initial frame.
    int64_t jiji_start = now + (int64_t)13 * CLOCK_DECORATION_CHAR_TEST_MS * 1000;
    uint32_t jiji_frames[CLOCK_KITTY_FRAMES];
    for (unsigned frame = 0; frame <= CLOCK_KITTY_FRAMES; ++frame) {
        clock_decoration_poll(jiji_start + (int64_t)frame * CLOCK_KITTY_FRAME_MS * 1000);
        lv_refr_now(NULL);
        uint32_t hash = sprite_hash(sprite);
        if (hidden(sprite) || rendered_pixel(0, 324) != clock_dance_styles[13].background) return 133;
        if (frame == CLOCK_KITTY_FRAMES) {
            if (hash != jiji_frames[0]) return 134;
        } else {
            for (unsigned prior = 0; prior < frame; ++prior)
                if (jiji_frames[prior] == hash) return 135;
            jiji_frames[frame] = hash;
        }
    }
    // The newest character must render four distinct frames and loop.
    int64_t raccoon_start = now + (int64_t)(CLOCK_DANCE_COUNT - 1) * CLOCK_DECORATION_CHAR_TEST_MS * 1000;
    uint32_t raccoon_frames[CLOCK_KITTY_FRAMES];
    for (unsigned frame = 0; frame <= CLOCK_KITTY_FRAMES; ++frame) {
        clock_decoration_poll(raccoon_start + (int64_t)frame * CLOCK_KITTY_FRAME_MS * 1000);
        lv_refr_now(NULL);
        uint32_t hash = sprite_hash(sprite);
        if (hidden(sprite) || rendered_pixel(0, 324) != clock_dance_styles[CLOCK_DANCE_COUNT - 1].background) return 136;
        if (frame == CLOCK_KITTY_FRAMES) {
            if (hash != raccoon_frames[0]) return 137;
        } else {
            for (unsigned prior = 0; prior < frame; ++prior)
                if (raccoon_frames[prior] == hash) return 138;
            raccoon_frames[frame] = hash;
        }
    }
    clock_decoration_poll(now + (int64_t)CLOCK_DANCE_COUNT * CLOCK_DECORATION_CHAR_TEST_MS * 1000);
    if (clock_decoration_char_test_active() || !hidden(sprite)) return 120;
    // Exercise non-quarter marks, repeated polls, and suppression with an hour scene.
    srand(12345);
    unsigned visits = 0;
    for (unsigned trial = 0; trial < 240; ++trial) {
        int64_t mark = now + (int64_t)trial * 300000000;
        clock_decoration_clock_tick(mark - 100000, 9, 4, true);
        clock_decoration_clock_tick(mark, 9, 5, false);
        clock_decoration_poll(mark + 1200000);
        if (!hidden(sprite)) ++visits;
        clock_decoration_poll(mark + (int64_t)CLOCK_DECORATION_DURATION_MS * 1000);
        clock_decoration_clock_tick(mark + 12000000, 9, 5, false);
        clock_decoration_poll(mark + 13200000);
        if (!hidden(sprite)) return 75;
    }
    if (visits < 8 || visits > 45) return 76;
    clock_hour_scene_hour(now, CLOCK_HOUR_KIKI);
    for (unsigned minute = 5; minute < 60; minute += 5) {
        clock_decoration_clock_tick(now, 9, minute - 1, true);
        clock_decoration_clock_tick(now, 9, minute, false);
        clock_decoration_poll(now + 1200000);
        if (clock_hour_scene_current() != CLOCK_HOUR_KIKI || !hidden(sprite)) return 77;
    }
    clock_hour_scene_reset();

    test_tick = lv_tick_get();
    lv_tick_set_cb(read_test_tick);
    lv_obj_send_event(screen, LV_EVENT_PRESSED, NULL);
    test_tick += 29900;
    lv_timer_handler();
    if (hidden(slider)) {
        return 20;
    }
    // A new touch restarts the inactivity countdown, including slider touches.
    lv_display_trigger_activity(NULL);
    test_tick += 29900;
    lv_timer_handler();
    if (hidden(slider)) {
        return 21;
    }
    test_tick += 100;
    lv_timer_handler();
    if (!hidden(slider)) {
        return 22;
    }
    lv_obj_send_event(screen, LV_EVENT_PRESSED, NULL);
    lv_obj_send_event(set_time, LV_EVENT_CLICKED, NULL);
    lv_obj_send_event(lv_obj_get_parent(hour), LV_EVENT_CLICKED, NULL);
    if (!find_label(screen, "12 : 20 PM")) {
        return 23;
    }
    test_tick += 30000;
    lv_timer_handler();
    if (!hidden(start) || !hidden(slider)) {
        return 24;
    }
    lv_obj_send_event(screen, LV_EVENT_PRESSED, NULL);
    lv_obj_send_event(set_time, LV_EVENT_CLICKED, NULL);
    if (!find_label(screen, "11 : 20 AM")) {
        return 25;
    }
    lv_obj_send_event(cancel, LV_EVENT_CLICKED, NULL);
    lv_obj_t *set_colors = find_button(screen, "Set colors");
    lv_obj_t *picker = lv_obj_get_parent(find_label(screen, "Background"));
    lv_obj_update_layout(screen);
    lv_obj_send_event(done, LV_EVENT_CLICKED, NULL);
    lv_indev_t *color_pointer = create_test_pointer();
    test_click(color_pointer, set_colors);
    if (hidden(set_colors) || !hidden(picker)) return 142;
    test_click(color_pointer, set_colors);
    lv_obj_t *sample = find_label(picker, "12:34 PM");
    if (hidden(picker) || !sample) {
        return 26;
    }
    lv_obj_t *blue = find_swatch(picker, 0x0000ff, 0);
    lv_obj_t *pink = find_swatch(picker, 0xff00ff, 1);
    if (!blue || !pink) {
        return 27;
    }
    test_click(color_pointer, blue);
    test_click(color_pointer, pink);
    lv_indev_delete(color_pointer);
    if (rgb(lv_obj_get_style_bg_color(screen, 0)) != 0x0000ff ||
        rgb(lv_obj_get_style_text_color(time, 0)) != 0xff00ff ||
        rgb(lv_obj_get_style_text_color(find_label(screen, "AM"), 0)) != 0xff00ff ||
        rgb(lv_obj_get_style_bg_color(lv_obj_get_parent(sample), 0)) != 0x0000ff ||
        rgb(lv_obj_get_style_text_color(sample, 0)) != 0xff00ff ||
        hidden(lv_obj_get_child(blue, 0)) || hidden(lv_obj_get_child(pink, 0))) {
        return 28;
    }
    lv_obj_send_event(lv_obj_get_parent(find_label(picker, "Back")), LV_EVENT_CLICKED, NULL);
    if (!hidden(picker) || hidden(slider)) {
        return 29;
    }
    lv_obj_send_event(done, LV_EVENT_CLICKED, NULL);
    clock_decoration_show(clock_platform_now_us());
    lv_refr_now(NULL);
    buffer = lv_display_get_buf_active(lv_display_get_default());
    if (rendered_pixel(7, 0) != 0x0000ff) {
        return 30;
    }
    clock_decoration_show(clock_platform_now_us());
    clock_decoration_poll(clock_platform_now_us() + 1200000);
    lv_refr_now(NULL);
    if (hidden(sprite)) return 34;
    lv_obj_send_event(screen, LV_EVENT_PRESSED, NULL);
    lv_obj_send_event(set_colors, LV_EVENT_CLICKED, NULL);
    test_tick += 30000;
    lv_timer_handler();
    if (!hidden(picker) || !hidden(slider) ||
        rgb(lv_obj_get_style_text_color(time, 0)) != 0xff00ff) {
        return 31;
    }
    // Even matching clock colors must leave the controls readable and reachable.
    lv_obj_send_event(screen, LV_EVENT_PRESSED, NULL);
    lv_obj_send_event(set_colors, LV_EVENT_CLICKED, NULL);
    lv_obj_send_event(find_swatch(picker, 0x000000, 0), LV_EVENT_CLICKED, NULL);
    lv_obj_send_event(find_swatch(picker, 0x000000, 1), LV_EVENT_CLICKED, NULL);
    if (rgb(lv_obj_get_style_text_color(find_label(screen, "Options"), 0)) != 0xffffff ||
        rgb(lv_obj_get_style_text_color(find_label(picker, "Background"), 0)) != 0xffffff) {
        return 32;
    }
    lv_obj_send_event(find_button(picker, "Back"), LV_EVENT_CLICKED, NULL);
    lv_obj_t *wifi = find_button(lv_obj_get_parent(slider), "Wi-Fi");
    lv_obj_send_event(wifi, LV_EVENT_CLICKED, NULL);
    lv_obj_t *wifi_dialog = lv_obj_get_parent(find_label(screen, "Wi-Fi and automatic time"));
    if (hidden(wifi_dialog) || !find_button(wifi_dialog, "Configure") || !find_button(wifi_dialog, "Forget Wi-Fi")) {
        return 37;
    }
    lv_obj_send_event(find_button(wifi_dialog, "Forget Wi-Fi"), LV_EVENT_CLICKED, NULL);
    lv_obj_t *confirmation = find_label(screen, "Forget saved Wi-Fi and start setup?");
    if (!confirmation || hidden(confirmation)) return 38;
    lv_obj_send_event(find_button(lv_obj_get_parent(confirmation), "Keep"), LV_EVENT_CLICKED, NULL);
    if (!hidden(confirmation)) return 39;
    test_tick += 30000;
    lv_timer_handler();
    if (!hidden(wifi_dialog)) return 40;
    clock_preferences_t saved;
    if (!clock_platform_load_preferences(&saved) ||
        saved.background != 0x000000 || saved.text != 0x000000 ||
        saved.volume != chime_get_volume() || saved.beep_mode != (uint32_t)chime_get_mode() ||
        saved.hour_sound != CHIME_SOUND_FIRST_CLIP ||
        saved.sound != (uint32_t)chime_get_sound(CHIME_SLOT_QUARTER) || saved.show_date != 1 ||
        saved.show_seconds != 0 || saved.brightness != 35) return 117;
    clock_network_simulate_utc(1772953199, clock_platform_now_us());
    test_tick += 100;
    lv_timer_handler();
    lv_obj_t *date_text = find_label(screen, "2026-03-08");
    lv_obj_t *seconds_text = find_label(screen, ":59");
    if (!find_label(screen, "01:59") || !date_text || hidden(date_text)) return 41;
    if (!seconds_text || !hidden(seconds_text)) return 124;
    lv_obj_t *date_toggle = find_button(screen, "Date: On");
    if (!date_toggle) return 118;
    lv_obj_send_event(screen, LV_EVENT_PRESSED, NULL);
    lv_obj_send_event(date_toggle, LV_EVENT_CLICKED, NULL);
    if (!find_button(screen, "Date: Off") || !hidden(date_text)) return 119;
    lv_obj_send_event(done, LV_EVENT_CLICKED, NULL);
    if (!clock_platform_load_preferences(&saved) || saved.show_date != 0) return 120;
    test_tick += 100;
    lv_timer_handler();
    if (!hidden(date_text)) return 121;
    lv_obj_send_event(screen, LV_EVENT_PRESSED, NULL);
    lv_obj_send_event(date_toggle, LV_EVENT_CLICKED, NULL);
    if (!find_button(screen, "Date: On") || hidden(date_text)) return 122;
    lv_obj_t *seconds_toggle = find_button(screen, "Seconds: Off");
    if (!seconds_toggle) return 125;
    lv_obj_send_event(seconds_toggle, LV_EVENT_CLICKED, NULL);
    if (!find_button(screen, "Seconds: On") || hidden(seconds_text)) return 126;
    lv_obj_send_event(done, LV_EVENT_CLICKED, NULL);
    if (!clock_platform_load_preferences(&saved) || saved.show_date != 1 || saved.show_seconds != 1) return 123;
    lv_obj_send_event(screen, LV_EVENT_PRESSED, NULL);
    lv_obj_send_event(seconds_toggle, LV_EVENT_CLICKED, NULL);
    if (!find_button(screen, "Seconds: Off") || !hidden(seconds_text)) return 127;
    lv_obj_send_event(done, LV_EVENT_CLICKED, NULL);
    if (!clock_platform_load_preferences(&saved) || saved.show_seconds != 0) return 128;
    clock_hour_scene_hour(clock_platform_now_us(), true);
    clock_network_simulate_utc(1772953200, clock_platform_now_us());
    test_tick += 100;
    lv_timer_handler();
    if (!find_label(screen, "03:00") || clock_hour_scene_active()) return 42;
    return 0;
}
