#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "lvgl.h"
#include "chime.h"
#include "clock_decoration.h"
#include "clock_platform.h"
#include "clock_ui.h"
#include "clock_network.h"

void clock_network_simulate_utc(int64_t utc_seconds, int64_t sampled_at_us);

static uint32_t test_tick;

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

static lv_obj_t *find_gif(lv_obj_t *parent)
{
    if (lv_obj_check_type(parent, &lv_gif_class)) {
        return parent;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(parent); ++i) {
        lv_obj_t *found = find_gif(lv_obj_get_child(parent, i));
        if (found) {
            return found;
        }
    }
    return NULL;
}

static uint32_t frame_hash(lv_obj_t *gif)
{
    const lv_image_dsc_t *frame = lv_image_get_src(gif);
    uint32_t hash = 2166136261u;
    for (uint32_t i = 0; i < frame->data_size; ++i) {
        hash = (hash ^ frame->data[i]) * 16777619u;
    }
    return hash;
}

static uint32_t rendered_pixel(int32_t x, int32_t y)
{
    lv_draw_buf_t *buffer = lv_display_get_buf_active(lv_display_get_default());
    const uint32_t *row = (const uint32_t *)(buffer->data + y * buffer->header.stride);
    return row[x] & 0xffffff;
}

static int check_frame(lv_obj_t *corner, lv_obj_t *gif, uint32_t background)
{
    lv_area_t area;
    lv_obj_get_coords(corner, &area);
    int32_t border = lv_obj_get_x(gif);
    const lv_image_dsc_t *image = lv_image_get_src(gif);
    uint32_t scale = lv_image_get_scale_x(gif);
    uint32_t width = (image->header.w * scale + 255) / 256;
    uint32_t height = (image->header.h * scale + 255) / 256;
    if (border != 15 || lv_area_get_width(&area) != width + 2 * border ||
        lv_area_get_height(&area) != height + 2 * border) {
        return 0;
    }
    int32_t middle_y = (area.y1 + area.y2) / 2;
    int32_t middle_x = (area.x1 + area.x2) / 2;
    for (int32_t i = 0; i < border; ++i) {
        uint32_t actual = rendered_pixel(area.x1 + i, middle_y);
        if (actual != rendered_pixel(area.x2 - i, middle_y) ||
            actual != rendered_pixel(middle_x, area.y1 + i) ||
            actual != rendered_pixel(middle_x, area.y2 - i)) {
            return 0;
        }
        // The sample GIF's first-frame perimeter is opaque white.
        for (unsigned shift = 0; shift <= 16; shift += 8) {
            int start = (background >> shift) & 255;
            int expected = start + (255 - start) * i / (border - 1);
            int channel = (actual >> shift) & 255;
            if (channel < expected - 2 || channel > expected + 2) {
                return 0;
            }
        }
    }
    return rendered_pixel(area.x1, middle_y) == background &&
           rendered_pixel(area.x1 + border - 1, middle_y) == 0xffffff;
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
    lv_draw_buf_t *buffer = lv_display_get_buf_active(lv_display_get_default());
    if (!buffer) {
        return 6;
    }
    if ((*(const uint32_t *)buffer->data & 0xffffff) != 0x10141c) {
        return 7;
    }
    lv_obj_t *gif = find_gif(screen);
    if (!gif || !lv_gif_is_loaded(gif) ||
        !lv_obj_has_flag(lv_obj_get_parent(gif), LV_OBJ_FLAG_HIDDEN)) {
        return 8;
    }
    lv_obj_t *slider = find_slider(screen);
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
    lv_obj_send_event(lv_obj_get_parent(hour), LV_EVENT_CLICKED, NULL);
    if (!find_label(screen, "01 : 00 AM")) {
        return 4;
    }
    lv_obj_send_event(lv_obj_get_parent(start), LV_EVENT_CLICKED, NULL);
    if (!find_label(screen, "01:00:00") || !find_label(screen, "AM")) {
        return 5;
    }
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
    lv_obj_t *corner = lv_obj_get_parent(gif);
    if (lv_obj_has_flag(corner, LV_OBJ_FLAG_HIDDEN)) {
        return 9;
    }
    lv_refr_now(NULL);
    lv_area_t decoration_area, time_area;
    lv_obj_get_coords(corner, &decoration_area);
    lv_obj_t *time = find_label(screen, "01:00:00");
    lv_obj_get_coords(time, &time_area);
    lv_obj_get_transformed_area(time, &time_area, 0);
    if (decoration_area.y2 >= time_area.y1) {
        return 10;
    }
    if (!check_frame(corner, gif, 0x10141c)) {
        return 33;
    }
    uint32_t first_frame = frame_hash(gif);
    int changed = 0;
    for (unsigned i = 0; i < 4; ++i) {
        Sleep(100);
        lv_timer_handler();
        changed |= frame_hash(gif) != first_frame;
    }
    if (!changed) {
        return 11;
    }
    int64_t now = clock_platform_now_us();
    int64_t duration = (int64_t)CLOCK_DECORATION_DURATION_MS * 1000;
    clock_decoration_show(now);
    clock_decoration_poll(now + duration - 1);
    if (lv_obj_has_flag(corner, LV_OBJ_FLAG_HIDDEN)) {
        return 12;
    }
    clock_decoration_poll(now + duration);
    if (!lv_obj_has_flag(corner, LV_OBJ_FLAG_HIDDEN)) {
        return 13;
    }
    clock_ui_hour_chime();
    if (lv_obj_has_flag(corner, LV_OBJ_FLAG_HIDDEN)) {
        return 14;
    }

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
    if (!find_label(screen, "02 : 00 AM")) {
        return 23;
    }
    test_tick += 30000;
    lv_timer_handler();
    if (!hidden(start) || !hidden(slider)) {
        return 24;
    }
    lv_obj_send_event(screen, LV_EVENT_PRESSED, NULL);
    lv_obj_send_event(set_time, LV_EVENT_CLICKED, NULL);
    if (!find_label(screen, "01 : 00 AM")) {
        return 25;
    }
    lv_obj_send_event(cancel, LV_EVENT_CLICKED, NULL);
    lv_obj_t *set_colors = find_button(screen, "Set colors");
    lv_obj_send_event(set_colors, LV_EVENT_CLICKED, NULL);
    lv_obj_t *picker = lv_obj_get_parent(find_label(screen, "Background"));
    lv_obj_t *sample = find_label(picker, "12:34:56 PM");
    if (hidden(picker) || !sample) {
        return 26;
    }
    lv_obj_t *blue = find_swatch(picker, 0x64b5f6, 0);
    lv_obj_t *pink = find_swatch(picker, 0xff80ab, 1);
    if (!blue || !pink) {
        return 27;
    }
    lv_obj_send_event(blue, LV_EVENT_CLICKED, NULL);
    lv_obj_send_event(pink, LV_EVENT_CLICKED, NULL);
    if (rgb(lv_obj_get_style_bg_color(screen, 0)) != 0x64b5f6 ||
        rgb(lv_obj_get_style_text_color(time, 0)) != 0xff80ab ||
        rgb(lv_obj_get_style_text_color(find_label(screen, "AM"), 0)) != 0xff80ab ||
        rgb(lv_obj_get_style_bg_color(lv_obj_get_parent(sample), 0)) != 0x64b5f6 ||
        rgb(lv_obj_get_style_text_color(sample, 0)) != 0xff80ab ||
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
    if ((*(const uint32_t *)buffer->data & 0xffffff) != 0x64b5f6) {
        return 30;
    }
    if (!check_frame(corner, gif, 0x64b5f6)) {
        return 34;
    }
    lv_obj_send_event(screen, LV_EVENT_PRESSED, NULL);
    lv_obj_send_event(set_colors, LV_EVENT_CLICKED, NULL);
    test_tick += 30000;
    lv_timer_handler();
    if (!hidden(picker) || !hidden(slider) ||
        rgb(lv_obj_get_style_text_color(time, 0)) != 0xff80ab) {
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
    clock_network_simulate_utc(1772953199, clock_platform_now_us());
    test_tick += 100;
    lv_timer_handler();
    if (!find_label(screen, "01:59:59") || !find_label(screen, "2026-03-08")) return 41;
    clock_network_simulate_utc(1772953200, clock_platform_now_us());
    test_tick += 100;
    lv_timer_handler();
    if (!find_label(screen, "03:00:00")) return 42;
    return 0;
}
