#include "clock_ui.h"

#include <stdint.h>
#include "clock_model.h"
#include "chime.h"
#include "clock_platform.h"
#include "lvgl.h"

static clock_model_t clock_state;
static lv_obj_t *time_label;
static lv_obj_t *period_label;
static lv_obj_t *dialog;
static lv_obj_t *draft_label;
static lv_obj_t *cancel_button;
static lv_obj_t *settings_button;
static lv_obj_t *volume_label;
static unsigned draft_hour;
static unsigned draft_minute;

static void volume_changed(lv_event_t *event)
{
    unsigned volume = (unsigned)lv_slider_get_value(lv_event_get_target(event));
    chime_set_volume(volume);
    lv_label_set_text_fmt(volume_label, "Volume: %u%%", volume);
}

static void update_clock(lv_timer_t *timer)
{
    (void)timer;
    static int displayed_second = -1;
    clock_time_t now;
    if (clock_model_read(&clock_state, clock_platform_now_us(), &now)) {
        int second = now.hour * 3600 + now.minute * 60 + now.second;
        if (second == displayed_second) {
            return;
        }
        displayed_second = second;
        lv_label_set_text_fmt(time_label, "%02u:%02u:%02u",
                              now.hour % 12 ? now.hour % 12 : 12, now.minute, now.second);
        lv_label_set_text(period_label, now.hour < 12 ? "AM" : "PM");
    }
}

static void update_draft(void)
{
    lv_label_set_text_fmt(draft_label, "%02u : %02u %s",
                         draft_hour % 12 ? draft_hour % 12 : 12,
                         draft_minute, draft_hour < 12 ? "AM" : "PM");
}

static void adjust(lv_event_t *event)
{
    intptr_t action = (intptr_t)lv_event_get_user_data(event);
    switch (action) {
    case 0: draft_hour = (draft_hour + 23) % 24; break;
    case 1: draft_hour = (draft_hour + 1) % 24; break;
    case 2: draft_minute = (draft_minute + 59) % 60; break;
    case 3: draft_minute = (draft_minute + 1) % 60; break;
    }
    update_draft();
}

static void open_settings(lv_event_t *event)
{
    (void)event;
    clock_time_t now;
    if (clock_model_read(&clock_state, clock_platform_now_us(), &now)) {
        draft_hour = now.hour;
        draft_minute = now.minute;
        lv_obj_remove_flag(cancel_button, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(cancel_button, LV_OBJ_FLAG_HIDDEN);
    }
    update_draft();
    lv_obj_add_flag(settings_button, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(dialog, LV_OBJ_FLAG_HIDDEN);
}

static void start_clock(lv_event_t *event)
{
    (void)event;
    int64_t now_us = clock_platform_now_us();
    clock_model_set(&clock_state, draft_hour, draft_minute, now_us);
    chime_clock_started(draft_minute, now_us);
    update_clock(NULL);
    lv_obj_add_flag(dialog, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(settings_button, LV_OBJ_FLAG_HIDDEN);
}

static void cancel_settings(lv_event_t *event)
{
    (void)event;
    lv_obj_add_flag(dialog, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(settings_button, LV_OBJ_FLAG_HIDDEN);
}

static lv_obj_t *button(lv_obj_t *parent, const char *text, int x, int y,
                        lv_event_cb_t callback, intptr_t action)
{
    lv_obj_t *object = lv_button_create(parent);
    lv_obj_set_size(object, 118, 60);
    lv_obj_align(object, LV_ALIGN_CENTER, x, y);
    lv_obj_add_event_cb(object, callback, LV_EVENT_CLICKED, (void *)action);
    lv_obj_t *label = lv_label_create(object);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    return object;
}

void clock_ui_create(void)
{
    lv_obj_t *screen = lv_screen_active();
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x10141c), 0);
    lv_obj_set_style_text_color(screen, lv_color_white(), 0);
    lv_obj_set_style_text_font(screen, &lv_font_montserrat_24, 0);

    time_label = lv_label_create(screen);
    lv_label_set_text(time_label, "--:--:--");
    lv_obj_set_style_text_font(time_label, &lv_font_montserrat_48, 0);
    lv_obj_set_style_transform_pivot_x(time_label, LV_PCT(50), 0);
    lv_obj_set_style_transform_pivot_y(time_label, LV_PCT(50), 0);
    lv_obj_set_style_transform_scale_x(time_label, 640, 0);
    lv_obj_set_style_transform_scale_y(time_label, 640, 0);
    lv_obj_align(time_label, LV_ALIGN_CENTER, 0, -30);
    period_label = lv_label_create(screen);
    lv_label_set_text(period_label, "");
    lv_obj_align(period_label, LV_ALIGN_CENTER, 0, 90);
    settings_button = button(screen, "Set time", 0, 0, open_settings, 0);
    lv_obj_set_width(settings_button, 180);
    lv_obj_align(settings_button, LV_ALIGN_BOTTOM_MID, 0, -130);

    volume_label = lv_label_create(screen);
    lv_label_set_text_fmt(volume_label, "Volume: %u%%", chime_get_volume());
    lv_obj_align(volume_label, LV_ALIGN_BOTTOM_MID, 0, -65);
    lv_obj_t *volume_slider = lv_slider_create(screen);
    lv_slider_set_range(volume_slider, 0, 100);
    lv_slider_set_value(volume_slider, (int32_t)chime_get_volume(), LV_ANIM_OFF);
    lv_obj_set_size(volume_slider, 420, 18);
    lv_obj_align(volume_slider, LV_ALIGN_BOTTOM_MID, 0, -25);
    lv_obj_set_ext_click_area(volume_slider, 16);
    lv_obj_add_event_cb(volume_slider, volume_changed, LV_EVENT_VALUE_CHANGED, NULL);

    dialog = lv_obj_create(screen);
    lv_obj_set_size(dialog, 600, 380);
    lv_obj_center(dialog);
    lv_obj_remove_flag(dialog, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(dialog, lv_color_hex(0x202b3b), 0);
    lv_obj_set_style_text_color(dialog, lv_color_white(), 0);
    lv_obj_t *title = lv_label_create(dialog);
    lv_label_set_text(title, "Set time");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 12);
    draft_label = lv_label_create(dialog);
    lv_obj_set_style_text_font(draft_label, &lv_font_montserrat_48, 0);
    lv_obj_align(draft_label, LV_ALIGN_CENTER, 0, -60);
    button(dialog, "Hour -", -201, 30, adjust, 0);
    button(dialog, "Hour +", -67, 30, adjust, 1);
    button(dialog, "Min -", 67, 30, adjust, 2);
    button(dialog, "Min +", 201, 30, adjust, 3);
    cancel_button = button(dialog, "Cancel", -90, 125, cancel_settings, 0);
    button(dialog, "Start", 90, 125, start_clock, 0);
    open_settings(NULL);
    lv_timer_create(update_clock, 100, NULL);
}
