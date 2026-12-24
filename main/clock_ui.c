#include "clock_ui.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "clock_model.h"
#include "clock_decoration.h"
#include "clock_color_picker.h"
#include "chime.h"
#include "clock_platform.h"
#include "clock_network.h"
#include "clock_pixel_ui.h"
#include "clock_timer.h"
#include "clock_hour_scene.h"
#include "clock_sunrise_kitty.h"
#include "lvgl.h"

static clock_model_t clock_state;
static lv_obj_t *time_label;
static lv_obj_t *period_label;
static lv_obj_t *date_label;
static lv_obj_t *seconds_label;
static lv_obj_t *dialog;
static lv_obj_t *draft_label;
static lv_obj_t *cancel_button;
static lv_obj_t *options;
static lv_obj_t *colors_dialog;
static lv_obj_t *wifi_dialog;
static lv_obj_t *wifi_status_label;
static lv_obj_t *wifi_reset_confirm;
static lv_obj_t *sunrise;
static uint32_t sunrise_started_at;
enum { SUNRISE_MS = 15000, SUNRISE_PIXEL = 8 };
static lv_obj_t *sounds_dialog;
static lv_obj_t *sound_pickers[CHIME_SLOT_COUNT];
static lv_obj_t *volume_label;
static lv_obj_t *brightness_label;
static lv_obj_t *timer_dialog, *timer_status, *timer_stop_panel;
static lv_obj_t *timer_button_label;
static lv_obj_t *date_toggle_label;
static lv_obj_t *seconds_toggle_label;
static lv_obj_t *timer_digits[4];
static unsigned timer_draft[4];
static clock_timer_t countdown;
static unsigned draft_hour;
static unsigned draft_minute;
static clock_preferences_t preferences, committed_preferences;
static bool save_pending;
static uint32_t preferences_changed_at;

static void preferences_changed(void)
{
    save_pending = memcmp(&preferences, &committed_preferences, sizeof(preferences)) != 0;
    preferences_changed_at = lv_tick_get();
}

static void save_preferences(void)
{
    if (!save_pending) return;
    save_pending = false;
    if (clock_platform_save_preferences(&preferences)) committed_preferences = preferences;
}

static void load_preferences(void)
{
    preferences = (clock_preferences_t){
        .background = CLOCK_PIXEL_BACKGROUND,
        .text = CLOCK_PIXEL_TEXT,
        .volume = chime_get_volume(),
        .beep_mode = chime_get_mode(),
        .sound = chime_get_sound(CHIME_SLOT_QUARTER),
        .hour_sound = chime_get_sound(CHIME_SLOT_HOUR),
        .show_date = 1,
        .show_seconds = 0,
        .brightness = 100,
    };
    clock_preferences_t saved;
    if (clock_platform_load_preferences(&saved)) {
        if (saved.background <= 0xffffff) preferences.background = saved.background;
        if (saved.text <= 0xffffff) preferences.text = saved.text;
        if (saved.volume <= 100) preferences.volume = saved.volume;
        if (saved.beep_mode <= CHIME_MODE_ALWAYS) preferences.beep_mode = saved.beep_mode;
        if (saved.sound < CHIME_SOUND_COUNT) preferences.sound = saved.sound;
        preferences.hour_sound = saved.hour_sound < CHIME_SOUND_COUNT ? saved.hour_sound : preferences.sound;
        if (saved.show_date <= 1) preferences.show_date = saved.show_date;
        if (saved.show_seconds <= 1) preferences.show_seconds = saved.show_seconds;
        if (saved.brightness >= 5 && saved.brightness <= 100) preferences.brightness = saved.brightness;
    }
    chime_set_volume(preferences.volume);
    chime_set_mode((chime_mode_t)preferences.beep_mode);
    chime_set_sound(CHIME_SLOT_QUARTER, (chime_sound_t)preferences.sound);
    chime_set_sound(CHIME_SLOT_HOUR, (chime_sound_t)preferences.hour_sound);
    clock_platform_set_brightness(preferences.brightness);
    committed_preferences = preferences;
}


static void open_wifi(lv_event_t *event)
{
    (void)event;
    lv_display_trigger_activity(NULL);
    lv_obj_move_foreground(wifi_dialog);
    lv_obj_remove_flag(wifi_dialog, LV_OBJ_FLAG_HIDDEN);
}

static void wifi_action(lv_event_t *event)
{
    intptr_t action = (intptr_t)lv_event_get_user_data(event);
    switch (action) {
    case 0: clock_network_configure(); break;
    case 1:
        lv_obj_move_foreground(wifi_reset_confirm);
        lv_obj_remove_flag(wifi_reset_confirm, LV_OBJ_FLAG_HIDDEN);
        break;
    case 2: clock_network_stop_setup(); break;
    case 3: lv_obj_add_flag(wifi_dialog, LV_OBJ_FLAG_HIDDEN); break;
    case 4:
        clock_network_reset();
        lv_obj_add_flag(wifi_reset_confirm, LV_OBJ_FLAG_HIDDEN);
        break;
    case 5: lv_obj_add_flag(wifi_reset_confirm, LV_OBJ_FLAG_HIDDEN); break;
    }
}

static void colors_changed(uint32_t background, uint32_t text)
{
    preferences.background = background;
    preferences.text = text;
    preferences_changed();
    lv_obj_set_style_bg_color(lv_screen_active(), lv_color_hex(background), 0);
    lv_obj_set_style_text_color(time_label, lv_color_hex(text), 0);
    lv_obj_set_style_text_color(period_label, lv_color_hex(text), 0);
    lv_obj_set_style_text_color(date_label, lv_color_hex(text), 0);
    lv_obj_set_style_text_color(seconds_label, lv_color_hex(text), 0);
}

static void open_colors(lv_event_t *event)
{
    (void)event;
    lv_display_trigger_activity(NULL);
    lv_obj_move_foreground(colors_dialog);
    lv_obj_remove_flag(colors_dialog, LV_OBJ_FLAG_HIDDEN);
}

static void close_options(lv_event_t *event)
{
    (void)event;
    save_preferences();
    lv_obj_add_flag(dialog, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(options, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(colors_dialog, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(wifi_dialog, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(wifi_reset_confirm, LV_OBJ_FLAG_HIDDEN);
    for (unsigned slot = 0; slot < CHIME_SLOT_COUNT; ++slot) lv_dropdown_close(sound_pickers[slot]);
    lv_obj_add_flag(sounds_dialog, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(timer_dialog, LV_OBJ_FLAG_HIDDEN);
}

static void show_timer_digits(void)
{
    for (unsigned i = 0; i < 4; ++i) lv_label_set_text_fmt(timer_digits[i], "%u", timer_draft[i]);
}

static void open_timer(lv_event_t *event)
{
    (void)event;
    if (countdown.running) {
        clock_timer_stop(&countdown);
        chime_alarm_stop();
        lv_label_set_text(timer_button_label, "Set timer");
        lv_display_trigger_activity(NULL);
        return;
    }
    unsigned seconds = clock_timer_remaining(&countdown, clock_platform_now_us());
    timer_draft[0] = seconds / 600;
    timer_draft[1] = seconds / 60 % 10;
    timer_draft[2] = seconds / 10 % 6;
    timer_draft[3] = seconds % 10;
    show_timer_digits();
    lv_display_trigger_activity(NULL);
    lv_obj_move_foreground(timer_dialog);
    lv_obj_remove_flag(timer_dialog, LV_OBJ_FLAG_HIDDEN);
}

static void timer_adjust(lv_event_t *event)
{
    intptr_t action = (intptr_t)lv_event_get_user_data(event);
    unsigned digit = (unsigned)action / 2;
    unsigned limit = digit == 2 ? 6 : 10;
    timer_draft[digit] = (timer_draft[digit] + (action % 2 ? 1 : limit - 1)) % limit;
    show_timer_digits();
    lv_display_trigger_activity(NULL);
}

static void timer_action(lv_event_t *event)
{
    intptr_t action = (intptr_t)lv_event_get_user_data(event);
    if (action == 0) {
        unsigned seconds = timer_draft[0] * 600 + timer_draft[1] * 60 + timer_draft[2] * 10 + timer_draft[3];
        if (!clock_timer_start(&countdown, seconds, clock_platform_now_us())) return;
        lv_label_set_text(timer_button_label, "Cancel timer");
        chime_alarm_stop();
        lv_obj_add_flag(timer_stop_panel, LV_OBJ_FLAG_HIDDEN);
        close_options(NULL);
    } else if (action == 1) {
        lv_obj_add_flag(timer_dialog, LV_OBJ_FLAG_HIDDEN);
    } else if (action == 2) {
        clock_timer_stop(&countdown);
        chime_alarm_stop();
        lv_obj_add_flag(timer_stop_panel, LV_OBJ_FLAG_HIDDEN);
    } else {
        clock_timer_stop(&countdown);
        chime_alarm_stop();
        lv_label_set_text(timer_button_label, "Set timer");
        lv_obj_add_flag(timer_dialog, LV_OBJ_FLAG_HIDDEN);
    }
    lv_display_trigger_activity(NULL);
}

static void open_sounds(lv_event_t *event)
{
    (void)event;
    for (unsigned slot = 0; slot < CHIME_SLOT_COUNT; ++slot)
        lv_dropdown_set_selected(sound_pickers[slot], chime_get_sound((chime_slot_t)slot));
    lv_display_trigger_activity(NULL);
    lv_obj_move_foreground(sounds_dialog);
    lv_obj_remove_flag(sounds_dialog, LV_OBJ_FLAG_HIDDEN);
}

static void sound_selection_changed(lv_event_t *event)
{
    chime_slot_t slot = (chime_slot_t)(uintptr_t)lv_event_get_user_data(event);
    chime_sound_t sound = (chime_sound_t)lv_dropdown_get_selected(lv_event_get_target(event));
    chime_set_sound(slot, sound);
    if (slot == CHIME_SLOT_HOUR) preferences.hour_sound = sound;
    else preferences.sound = sound;
    preferences_changed();
    chime_preview_slot(slot);
    lv_display_trigger_activity(NULL);
}

static void sound_action(lv_event_t *event)
{
    if ((intptr_t)lv_event_get_user_data(event) == 0) chime_preview_sound();
    else {
        save_preferences();
        lv_obj_add_flag(sounds_dialog, LV_OBJ_FLAG_HIDDEN);
    }
    lv_display_trigger_activity(NULL);
}

static void update_date_visibility(void)
{
    if (date_toggle_label) {
        lv_label_set_text(date_toggle_label, preferences.show_date ? "Date: On" : "Date: Off");
    }
    if (!date_label) return;
    if (clock_state.is_set && preferences.show_date) {
        lv_obj_remove_flag(date_label, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(date_label, LV_OBJ_FLAG_HIDDEN);
    }
}

static void toggle_date(lv_event_t *event)
{
    (void)event;
    preferences.show_date = preferences.show_date ? 0 : 1;
    preferences_changed();
    update_date_visibility();
    lv_display_trigger_activity(NULL);
}

static void update_seconds_visibility(void)
{
    if (seconds_toggle_label) {
        lv_label_set_text(seconds_toggle_label, preferences.show_seconds ? "Seconds: On" : "Seconds: Off");
    }
    if (!seconds_label) return;
    if (clock_state.is_set && !countdown.running && preferences.show_seconds) {
        lv_obj_remove_flag(seconds_label, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(seconds_label, LV_OBJ_FLAG_HIDDEN);
    }
}

static void toggle_seconds(lv_event_t *event)
{
    (void)event;
    preferences.show_seconds = preferences.show_seconds ? 0 : 1;
    preferences_changed();
    update_seconds_visibility();
    lv_display_trigger_activity(NULL);
}

static void open_options(lv_event_t *event)
{
    if (!clock_state.is_set || countdown.alarming) {
        return;
    }
    // Consume the opening press so it cannot reach the controls underneath it.
    lv_indev_wait_release(lv_event_get_indev(event));
    lv_display_trigger_activity(NULL);
    lv_obj_move_foreground(options);
    lv_obj_remove_flag(options, LV_OBJ_FLAG_HIDDEN);
}

static void volume_changed(lv_event_t *event)
{
    unsigned volume = (unsigned)lv_slider_get_value(lv_event_get_target(event));
    chime_set_volume(volume);
    preferences.volume = volume;
    preferences_changed();
    lv_label_set_text_fmt(volume_label, "Volume: %u%%", volume);
}

static void brightness_changed(lv_event_t *event)
{
    unsigned brightness = (unsigned)lv_slider_get_value(lv_event_get_target(event));
    preferences.brightness = brightness;
    clock_platform_set_brightness(brightness);
    preferences_changed();
    lv_label_set_text_fmt(brightness_label, "Brightness: %u%%", brightness);
}

static void beep_mode_changed(lv_event_t *event)
{
    uint32_t selected = lv_buttonmatrix_get_selected_button(lv_event_get_target(event));
    if (selected <= CHIME_MODE_ALWAYS) {
        chime_set_mode((chime_mode_t)selected);
        preferences.beep_mode = selected;
        preferences_changed();
    }
}

static void draw_sunrise_kitty(lv_layer_t *layer, lv_draw_rect_dsc_t *rect,
                               const lv_area_t *bounds, unsigned elapsed)
{
    enum {
        PIXEL = 4, WAVE_FRAME_MS = 450, SPIN_FRAME_MS = 180, WAVE_FRAMES = 4,
        START_MS = 1800, PAUSE_MS = 1000,
        WAVE_MS = WAVE_FRAMES * WAVE_FRAME_MS,
        LOOP_MS = WAVE_MS + (SUNRISE_KITTY_FRAMES - WAVE_FRAMES) * SPIN_FRAME_MS + PAUSE_MS,
    };
    unsigned animation_ms = elapsed > START_MS ? (elapsed - START_MS) % LOOP_MS : 0;
    unsigned frame = animation_ms < WAVE_MS ? animation_ms / WAVE_FRAME_MS :
                     WAVE_FRAMES + (animation_ms - WAVE_MS) / SPIN_FRAME_MS;
    frame = LV_MIN(frame, SUNRISE_KITTY_FRAMES - 1);
    int x_origin = bounds->x2 + 1 - SUNRISE_KITTY_SIZE * PIXEL - 70;
    int y_origin = bounds->y2 + 1 - SUNRISE_KITTY_SIZE * PIXEL - 36;
    for (int y = 0; y < SUNRISE_KITTY_SIZE; ++y) {
        for (int x = 0; x < SUNRISE_KITTY_SIZE;) {
            unsigned ink = sunrise_kitty_pixels[frame][y * SUNRISE_KITTY_SIZE + x];
            if (!ink) { ++x; continue; }
            int end = x + 1;
            while (end < SUNRISE_KITTY_SIZE &&
                   sunrise_kitty_pixels[frame][y * SUNRISE_KITTY_SIZE + end] == ink) ++end;
            rect->bg_color = lv_color_hex(sunrise_kitty_palette[ink]);
            lv_area_t run = {x_origin + x * PIXEL, y_origin + y * PIXEL,
                             x_origin + end * PIXEL - 1, y_origin + (y + 1) * PIXEL - 1};
            lv_draw_rect(layer, rect, &run);
            x = end;
        }
    }
}

static void draw_sunrise(lv_event_t *event)
{
    lv_obj_t *splash = lv_event_get_target(event);
    lv_layer_t *layer = lv_event_get_layer(event);
    lv_area_t bounds;
    lv_obj_get_coords(splash, &bounds);
    int width = lv_area_get_width(&bounds);
    int height = lv_area_get_height(&bounds);
    unsigned elapsed = LV_MIN(lv_tick_elaps(sunrise_started_at), SUNRISE_MS);
    int horizon = height * 3 / 4 / SUNRISE_PIXEL;
    int center = width / (2 * SUNRISE_PIXEL);
    int sun_y = horizon + 12 - (int)(elapsed * 29 / SUNRISE_MS);
    static const uint32_t night[] = {0x12162e, 0x2b2049, 0x4d2b58, 0x78415c};
    static const uint32_t dawn[] = {0x293569, 0x61508b, 0xb16082, 0xf9a070};
    lv_draw_rect_dsc_t rect;
    lv_draw_rect_dsc_init(&rect);
    rect.bg_opa = LV_OPA_COVER;
    rect.bg_color = lv_color_hex(0x191c32);
    lv_draw_rect(layer, &rect, &bounds);
    lv_opa_t blend = (lv_opa_t)(elapsed * LV_OPA_COVER / SUNRISE_MS);
    for (int band = 0; band < 4; ++band) {
        lv_area_t strip = {bounds.x1, bounds.y1 + horizon * band / 4 * SUNRISE_PIXEL,
                           bounds.x2, bounds.y1 + horizon * (band + 1) / 4 * SUNRISE_PIXEL - 1};
        rect.bg_color = lv_color_mix(lv_color_hex(dawn[band]), lv_color_hex(night[band]), blend);
        lv_draw_rect(layer, &rect, &strip);
    }
    for (int row = -12; row <= 12; ++row) {
        int y = sun_y + row;
        if (y < 0 || y >= horizon) continue;
        int half_width = 12;
        while (half_width * half_width + row * row > 144) --half_width;
        lv_area_t ray = {bounds.x1 + (center - half_width) * SUNRISE_PIXEL, bounds.y1 + y * SUNRISE_PIXEL,
                         bounds.x1 + (center + half_width + 1) * SUNRISE_PIXEL - 1,
                         bounds.y1 + (y + 1) * SUNRISE_PIXEL - 1};
        rect.bg_color = lv_color_hex(row < -4 ? 0xfff2ac : row < 5 ? 0xffce63 : 0xff914f);
        lv_draw_rect(layer, &rect, &ray);
    }
    rect.bg_color = lv_color_hex(0x2a2943);
    lv_area_t ridge = {bounds.x1, bounds.y1 + horizon * SUNRISE_PIXEL,
                       bounds.x2, bounds.y1 + (horizon + 1) * SUNRISE_PIXEL - 1};
    lv_draw_rect(layer, &rect, &ridge);
    draw_sunrise_kitty(layer, &rect, &bounds, elapsed);
}

static void skip_sunrise(lv_event_t *event)
{
    lv_indev_wait_release(lv_event_get_indev(event));
    lv_obj_add_flag(sunrise, LV_OBJ_FLAG_HIDDEN);
}

static void update_clock(lv_timer_t *timer)
{
    (void)timer;
    if (!lv_obj_has_flag(sunrise, LV_OBJ_FLAG_HIDDEN)) {
        if (lv_tick_elaps(sunrise_started_at) >= SUNRISE_MS) lv_obj_add_flag(sunrise, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_invalidate(sunrise);
    }
    // Coalesce slider drags and rapid selections into a single flash write.
    if (save_pending && lv_tick_elaps(preferences_changed_at) >= 750) save_preferences();
    int64_t monotonic = clock_platform_now_us();
    bool was_alarming = countdown.alarming;
    clock_timer_event_t timer_event = clock_timer_poll(&countdown, monotonic);
    if (timer_event == CLOCK_TIMER_RING) {
        if (!was_alarming) {
            close_options(NULL);
            chime_alarm_start();
            lv_obj_move_foreground(timer_stop_panel);
            lv_obj_remove_flag(timer_stop_panel, LV_OBJ_FLAG_HIDDEN);
        }
        chime_alarm_ring();
    } else if (timer_event == CLOCK_TIMER_FINISHED) {
        chime_alarm_stop();
        lv_obj_add_flag(timer_stop_panel, LV_OBJ_FLAG_HIDDEN);
    }
    unsigned remaining = clock_timer_remaining(&countdown, monotonic);
    const char *timer_button_text = countdown.running ? "Cancel timer" : "Set timer";
    if (strcmp(lv_label_get_text(timer_button_label), timer_button_text) != 0)
        lv_label_set_text(timer_button_label, timer_button_text);
    if (countdown.running) lv_label_set_text_fmt(timer_status, "Timer %02u:%02u", remaining / 60, remaining % 60);
    else lv_label_set_text(timer_status, "");
    clock_network_status_t network;
    clock_network_get_status(&network);
    static uint32_t time_generation;
    bool corrected = network.time_valid && network.time_generation != time_generation;
    if (corrected) {
        clock_time_t previous_time;
        bool had_previous = clock_model_read(&clock_state, monotonic, &previous_time);
        corrected = clock_model_sync_utc(&clock_state, network.utc_seconds, network.sampled_at_us);
        time_generation = network.time_generation;
        if (corrected) {
            clock_time_t corrected_time;
            if (had_previous && clock_model_read(&clock_state, monotonic, &corrected_time) &&
                (previous_time.hour != corrected_time.hour ||
                 (previous_time.date_valid && corrected_time.date_valid &&
                  (previous_time.year != corrected_time.year || previous_time.month != corrected_time.month ||
                   previous_time.day != corrected_time.day)))) clock_hour_scene_reset();
            chime_clock_sync_utc(network.utc_seconds, network.sampled_at_us);
        }
    }
    if (!lv_obj_has_flag(wifi_dialog, LV_OBJ_FLAG_HIDDEN)) {
        char text[512];
        snprintf(text, sizeof(text), "%s\n\n%s%s\nTime: %s\n%s%s%s%s%s",
            network.message, network.connected ? "Connected: " : "Offline", network.ip,
            clock_state.utc_set ? "synchronized to Eastern Time" : "manual time; waiting for NTP",
            network.provisioning ? "Setup Wi-Fi: " : "", network.provisioning ? network.setup_ssid : "",
            network.provisioning ? "\nPassword: " : "", network.provisioning ? network.setup_password : "",
            network.provisioning ? "\nOpen http://192.168.4.1 on your phone" : "");
        lv_label_set_text(wifi_status_label, text);
    }
    clock_decoration_poll(clock_platform_now_us());
    if (clock_state.is_set &&
        (!lv_obj_has_flag(options, LV_OBJ_FLAG_HIDDEN) ||
         !lv_obj_has_flag(dialog, LV_OBJ_FLAG_HIDDEN) ||
         !lv_obj_has_flag(colors_dialog, LV_OBJ_FLAG_HIDDEN) ||
         !lv_obj_has_flag(wifi_dialog, LV_OBJ_FLAG_HIDDEN) ||
         !lv_obj_has_flag(sounds_dialog, LV_OBJ_FLAG_HIDDEN) ||
         !lv_obj_has_flag(timer_dialog, LV_OBJ_FLAG_HIDDEN) ||
         !lv_obj_has_flag(wifi_reset_confirm, LV_OBJ_FLAG_HIDDEN)) &&
        lv_display_get_inactive_time(NULL) >= 30000) {
        close_options(NULL);
    }
    static int displayed_second = -1;
    static int displayed_remaining = -1;
    clock_time_t now;
    if (clock_model_read(&clock_state, monotonic, &now)) {
        unsigned millisecond = (unsigned)((monotonic - clock_state.set_at_us) / 1000 % 1000);
        clock_decoration_clock_tick(monotonic, now.hour, now.minute, corrected);
        clock_hour_scene_poll(monotonic, now.minute, now.second, millisecond);
        lv_obj_remove_flag(time_label, LV_OBJ_FLAG_HIDDEN);
        if (preferences.show_date) lv_obj_remove_flag(date_label, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(date_label, LV_OBJ_FLAG_HIDDEN);
        if (countdown.running) {
            char date[16];
            if (now.date_valid) snprintf(date, sizeof(date), "%04u-%02u-%02u", now.year, now.month, now.day);
            else date[0] = '\0';
            if (strcmp(lv_label_get_text(date_label), date) != 0) lv_label_set_text(date_label, date);
            lv_obj_add_flag(period_label, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(seconds_label, LV_OBJ_FLAG_HIDDEN);
            if (displayed_remaining != (int)remaining) {
                lv_label_set_text_fmt(time_label, "%02u:%02u", remaining / 60, remaining % 60);
                displayed_remaining = (int)remaining;
            }
            displayed_second = -1;
            return;
        }
        displayed_remaining = -1;
        lv_obj_remove_flag(period_label, LV_OBJ_FLAG_HIDDEN);
        if (preferences.show_seconds) lv_obj_remove_flag(seconds_label, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(seconds_label, LV_OBJ_FLAG_HIDDEN);
        int second = now.hour * 3600 + now.minute * 60 + now.second;
        if (second == displayed_second && !corrected) {
            return;
        }
        displayed_second = second;
        lv_label_set_text_fmt(time_label, "%02u:%02u",
                              now.hour % 12 ? now.hour % 12 : 12, now.minute);
        lv_label_set_text(period_label, now.hour < 12 ? "AM" : "PM");
        lv_label_set_text_fmt(seconds_label, ":%02u", now.second);
        if (now.date_valid) {
            lv_label_set_text_fmt(date_label, "%04u-%02u-%02u", now.year, now.month, now.day);
        } else lv_label_set_text(date_label, "");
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
    }
    update_draft();
    lv_display_trigger_activity(NULL);
    lv_obj_move_foreground(dialog);
    lv_obj_remove_flag(dialog, LV_OBJ_FLAG_HIDDEN);
}

static void start_clock(lv_event_t *event)
{
    (void)event;
    int64_t now_us = clock_platform_now_us();
    clock_hour_scene_reset();
    clock_model_set(&clock_state, draft_hour, draft_minute, now_us);
    clock_decoration_clock_tick(now_us, draft_hour, draft_minute, true);
    chime_clock_started(draft_hour, draft_minute, now_us);
    update_clock(NULL);
    close_options(NULL);
}

static void cancel_settings(lv_event_t *event)
{
    (void)event;
    lv_obj_add_flag(dialog, LV_OBJ_FLAG_HIDDEN);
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
    load_preferences();
    lv_obj_t *screen = lv_screen_active();
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(screen, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(screen, open_options, LV_EVENT_PRESSED, NULL);
    lv_obj_set_style_bg_color(screen, lv_color_hex(preferences.background), 0);
    lv_obj_set_style_text_color(screen, lv_color_white(), 0);
    lv_obj_set_style_text_font(screen, &clock_pixel_small, 0);
    clock_pixel_grid_create(screen);

    time_label = lv_label_create(screen);
    lv_label_set_text(time_label, "--:--");
    lv_obj_set_style_text_font(time_label, &clock_pixel_time, 0);
    lv_obj_set_style_text_color(time_label, lv_color_hex(preferences.text), 0);
    lv_obj_align(time_label, LV_ALIGN_TOP_MID, 0, 18);
    lv_obj_add_flag(time_label, LV_OBJ_FLAG_HIDDEN);
    period_label = lv_label_create(screen);
    lv_label_set_text(period_label, "");
    lv_obj_set_style_text_font(period_label, &clock_pixel_title, 0);
    lv_obj_set_style_text_color(period_label, lv_color_hex(preferences.text), 0);
    lv_obj_align(period_label, LV_ALIGN_TOP_RIGHT, -63, 279);
    lv_obj_add_flag(period_label, LV_OBJ_FLAG_HIDDEN);
    date_label = lv_label_create(screen);
    lv_label_set_text(date_label, "");
    lv_obj_set_style_text_color(date_label, lv_color_hex(preferences.text), 0);
    lv_obj_align(date_label, LV_ALIGN_TOP_LEFT, 63, 288);
    lv_obj_add_flag(date_label, LV_OBJ_FLAG_HIDDEN);
    seconds_label = lv_label_create(screen);
    lv_label_set_text(seconds_label, "");
    lv_obj_set_style_text_color(seconds_label, lv_color_hex(preferences.text), 0);
    lv_obj_align(seconds_label, LV_ALIGN_TOP_MID, 0, 288);
    lv_obj_add_flag(seconds_label, LV_OBJ_FLAG_HIDDEN);
    clock_decoration_create(screen);

    options = lv_obj_create(screen);
    lv_obj_remove_style_all(options);
    lv_obj_set_size(options, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(options, lv_color_hex(0x10141c), 0);
    lv_obj_set_style_bg_opa(options, LV_OPA_COVER, 0);
    lv_obj_remove_flag(options, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(options, LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *options_title = lv_label_create(options);
    lv_label_set_text(options_title, "Options");
    lv_obj_align(options_title, LV_ALIGN_TOP_MID, 0, 40);
    lv_obj_t *settings_button = button(options, "Set time", -390, -145, open_settings, 0);
    lv_obj_set_width(settings_button, 175);
    lv_obj_t *timer_button = button(options, "Set timer", -185, -145, open_timer, 0);
    lv_obj_set_width(timer_button, 210);
    timer_button_label = lv_obj_get_child(timer_button, 0);
    lv_obj_t *colors_button = button(options, "Set colors", 16, -145, open_colors, 0);
    lv_obj_set_width(colors_button, 180);
    lv_obj_t *sounds_button = button(options, "Sounds", 210, -145, open_sounds, 0);
    lv_obj_set_width(sounds_button, 180);
    lv_obj_t *wifi_button = button(options, "Wi-Fi", 395, -145, open_wifi, 0);
    lv_obj_set_width(wifi_button, 180);
    timer_status = lv_label_create(options);
    lv_obj_align(timer_status, LV_ALIGN_TOP_RIGHT, -30, 40);

    volume_label = lv_label_create(options);
    lv_label_set_text_fmt(volume_label, "Volume: %u%%", chime_get_volume());
    lv_obj_align(volume_label, LV_ALIGN_CENTER, -220, -65);
    lv_obj_t *volume_slider = lv_slider_create(options);
    lv_slider_set_range(volume_slider, 0, 100);
    lv_slider_set_value(volume_slider, (int32_t)chime_get_volume(), LV_ANIM_OFF);
    lv_obj_set_size(volume_slider, 310, 18);
    lv_obj_align(volume_slider, LV_ALIGN_CENTER, -220, -10);
    lv_obj_set_ext_click_area(volume_slider, 16);
    lv_obj_add_event_cb(volume_slider, volume_changed, LV_EVENT_VALUE_CHANGED, NULL);
    brightness_label = lv_label_create(options);
    lv_label_set_text_fmt(brightness_label, "Brightness: %u%%", (unsigned)preferences.brightness);
    lv_obj_align(brightness_label, LV_ALIGN_CENTER, 220, -65);
    lv_obj_t *brightness_slider = lv_slider_create(options);
    lv_slider_set_range(brightness_slider, 5, 100);
    lv_slider_set_value(brightness_slider, (int32_t)preferences.brightness, LV_ANIM_OFF);
    lv_obj_set_size(brightness_slider, 310, 18);
    lv_obj_align(brightness_slider, LV_ALIGN_CENTER, 220, -10);
    lv_obj_set_ext_click_area(brightness_slider, 16);
    lv_obj_add_event_cb(brightness_slider, brightness_changed, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_t *beeps_label = lv_label_create(options);
    lv_label_set_text(beeps_label, "Beeps");
    lv_obj_align(beeps_label, LV_ALIGN_CENTER, 0, 45);
    static const char *beep_modes[] = {"Off", "9 AM - midnight", "All the time", ""};
    lv_obj_t *beep_selector = lv_buttonmatrix_create(options);
    lv_buttonmatrix_set_map(beep_selector, beep_modes);
    lv_buttonmatrix_set_button_ctrl_all(beep_selector, LV_BUTTONMATRIX_CTRL_CHECKABLE);
    lv_buttonmatrix_set_one_checked(beep_selector, true);
    lv_buttonmatrix_set_button_ctrl(beep_selector, chime_get_mode(), LV_BUTTONMATRIX_CTRL_CHECKED);
    lv_obj_set_size(beep_selector, 780, 70);
    lv_obj_set_style_pad_all(beep_selector, 6, 0);
    lv_obj_set_style_pad_column(beep_selector, 6, 0);
    lv_obj_align(beep_selector, LV_ALIGN_CENTER, 0, 110);
    lv_obj_add_event_cb(beep_selector, beep_mode_changed, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_t *date_button = button(options, preferences.show_date ? "Date: On" : "Date: Off", -402, 220, toggle_date, 0);
    lv_obj_set_width(date_button, 170);
    date_toggle_label = lv_obj_get_child(date_button, 0);
    lv_obj_t *seconds_button = button(options, preferences.show_seconds ? "Seconds: On" : "Seconds: Off", -197, 220, toggle_seconds, 0);
    lv_obj_set_width(seconds_button, 210);
    seconds_toggle_label = lv_obj_get_child(seconds_button, 0);
    lv_obj_t *done_button = button(options, "Done", 385, 220, close_options, 0);
    lv_obj_set_width(done_button, 115);

    dialog = lv_obj_create(screen);
    lv_obj_set_size(dialog, 760, 380);
    lv_obj_center(dialog);
    lv_obj_remove_flag(dialog, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(dialog, lv_color_hex(0x202b3b), 0);
    lv_obj_set_style_radius(dialog, 2, 0);
    lv_obj_set_style_border_color(dialog, lv_color_hex(0x4b7771), 0);
    lv_obj_set_style_text_color(dialog, lv_color_white(), 0);
    lv_obj_t *title = lv_label_create(dialog);
    lv_label_set_text(title, "Set time");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 12);
    draft_label = lv_label_create(dialog);
    lv_obj_set_style_text_font(draft_label, &clock_pixel_title, 0);
    lv_obj_align(draft_label, LV_ALIGN_CENTER, 0, -60);
    button(dialog, "Hour -", -201, 30, adjust, 0);
    button(dialog, "Hour +", -67, 30, adjust, 1);
    button(dialog, "Min -", 67, 30, adjust, 2);
    button(dialog, "Min +", 201, 30, adjust, 3);
    cancel_button = button(dialog, "Cancel", -180, 125, cancel_settings, 0);
    button(dialog, "Sounds", 0, 125, open_sounds, 0);
    button(dialog, "Start", 180, 125, start_clock, 0);
    colors_dialog = clock_color_picker_create(screen, preferences.background, preferences.text, colors_changed);
    lv_obj_set_style_radius(colors_dialog, 2, 0);
    lv_obj_set_style_border_color(colors_dialog, lv_color_hex(0x4b7771), 0);
    wifi_dialog = lv_obj_create(screen);
    lv_obj_set_size(wifi_dialog, 860, 560);
    lv_obj_center(wifi_dialog);
    lv_obj_remove_flag(wifi_dialog, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(wifi_dialog, lv_color_hex(0x202b3b), 0);
    lv_obj_set_style_radius(wifi_dialog, 2, 0);
    lv_obj_set_style_border_color(wifi_dialog, lv_color_hex(0x4b7771), 0);
    lv_obj_set_style_text_color(wifi_dialog, lv_color_white(), 0);
    lv_obj_t *wifi_title = lv_label_create(wifi_dialog);
    lv_label_set_text(wifi_title, "Wi-Fi and automatic time");
    lv_obj_align(wifi_title, LV_ALIGN_TOP_MID, 0, 0);
    wifi_status_label = lv_label_create(wifi_dialog);
    lv_obj_set_width(wifi_status_label, 800);
    lv_label_set_long_mode(wifi_status_label, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(wifi_status_label, 8, 45);
    lv_obj_t *configure = button(wifi_dialog, "Configure", -260, 160, wifi_action, 0);
    lv_obj_set_width(configure, 210);
    lv_obj_t *forget = button(wifi_dialog, "Forget Wi-Fi", 0, 160, wifi_action, 1);
    lv_obj_set_width(forget, 230);
    lv_obj_t *stop = button(wifi_dialog, "Stop setup", 260, 160, wifi_action, 2);
    lv_obj_set_width(stop, 210);
    button(wifi_dialog, "Back", 0, 225, wifi_action, 3);
    lv_obj_add_flag(wifi_dialog, LV_OBJ_FLAG_HIDDEN);
    wifi_reset_confirm = lv_obj_create(screen);
    lv_obj_set_size(wifi_reset_confirm, 620, 220);
    lv_obj_center(wifi_reset_confirm);
    lv_obj_remove_flag(wifi_reset_confirm, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(wifi_reset_confirm, lv_color_hex(0x202b3b), 0);
    lv_obj_set_style_radius(wifi_reset_confirm, 2, 0);
    lv_obj_set_style_border_color(wifi_reset_confirm, lv_color_hex(0x4b7771), 0);
    lv_obj_set_style_text_color(wifi_reset_confirm, lv_color_white(), 0);
    lv_obj_t *reset_label = lv_label_create(wifi_reset_confirm);
    lv_label_set_text(reset_label, "Forget saved Wi-Fi and start setup?");
    lv_obj_align(reset_label, LV_ALIGN_TOP_MID, 0, 20);
    button(wifi_reset_confirm, "Forget", -95, 45, wifi_action, 4);
    button(wifi_reset_confirm, "Keep", 95, 45, wifi_action, 5);
    lv_obj_add_flag(wifi_reset_confirm, LV_OBJ_FLAG_HIDDEN);
    sounds_dialog = lv_obj_create(screen);
    lv_obj_set_size(sounds_dialog, 760, 350);
    lv_obj_center(sounds_dialog);
    lv_obj_remove_flag(sounds_dialog, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(sounds_dialog, lv_color_hex(0x202b3b), 0);
    lv_obj_set_style_radius(sounds_dialog, 2, 0);
    lv_obj_set_style_border_color(sounds_dialog, lv_color_hex(0x4b7771), 0);
    lv_obj_set_style_text_color(sounds_dialog, lv_color_white(), 0);
    lv_obj_t *sound_title = lv_label_create(sounds_dialog);
    lv_label_set_text(sound_title, "Choose sounds");
    lv_obj_align(sound_title, LV_ALIGN_TOP_MID, 0, 10);
    const char *const sound_slots[] = {"On the hour", "Quarter hours (:15, :30, :45)"};
    for (unsigned slot = 0; slot < CHIME_SLOT_COUNT; ++slot) {
        lv_obj_t *label = lv_label_create(sounds_dialog);
        lv_label_set_text(label, sound_slots[slot]);
        lv_obj_align(label, LV_ALIGN_TOP_LEFT, 36, 53 + (int)slot * 100);
        lv_obj_t *picker = lv_dropdown_create(sounds_dialog);
        sound_pickers[slot] = picker;
        lv_obj_set_width(picker, 640);
        lv_obj_align(picker, LV_ALIGN_TOP_LEFT, 36, 79 + (int)slot * 100);
        lv_dropdown_clear_options(picker);
        for (unsigned sound = 0; sound < CHIME_SOUND_COUNT; ++sound)
            lv_dropdown_add_option(picker, chime_sound_name((chime_sound_t)sound), LV_DROPDOWN_POS_LAST);
        lv_dropdown_set_selected(picker, chime_get_sound((chime_slot_t)slot));
        lv_obj_add_event_cb(picker, sound_selection_changed, LV_EVENT_VALUE_CHANGED, (void *)(uintptr_t)slot);
    }
    lv_obj_t *preview_sound = button(sounds_dialog, "Preview", -110, 112, sound_action, 0);
    lv_obj_set_width(preview_sound, 160);
    button(sounds_dialog, "Back", 110, 112, sound_action, 1);
    lv_obj_add_flag(sounds_dialog, LV_OBJ_FLAG_HIDDEN);
    timer_dialog = lv_obj_create(screen);
    lv_obj_set_size(timer_dialog, 760, 460);
    lv_obj_center(timer_dialog);
    lv_obj_remove_flag(timer_dialog, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(timer_dialog, lv_color_hex(0x202b3b), 0);
    lv_obj_set_style_radius(timer_dialog, 2, 0);
    lv_obj_set_style_border_color(timer_dialog, lv_color_hex(0x4b7771), 0);
    lv_obj_set_style_text_color(timer_dialog, lv_color_white(), 0);
    lv_obj_t *timer_title = lv_label_create(timer_dialog);
    lv_label_set_text(timer_title, "Set timer (MM:SS)");
    lv_obj_align(timer_title, LV_ALIGN_TOP_MID, 0, 8);
    for (unsigned i = 0; i < 4; ++i) {
        int x = ((int)i * 2 - 3) * 65;
        lv_obj_t *up = button(timer_dialog, "+", x, -100, timer_adjust, i * 2 + 1);
        lv_obj_set_width(up, 80);
        timer_digits[i] = lv_label_create(timer_dialog);
        lv_obj_set_style_text_font(timer_digits[i], &clock_pixel_title, 0);
        lv_label_set_text(timer_digits[i], "0");
        lv_obj_align(timer_digits[i], LV_ALIGN_CENTER, x, -20);
        lv_obj_t *down = button(timer_dialog, "-", x, 60, timer_adjust, i * 2);
        lv_obj_set_width(down, 80);
    }
    lv_obj_t *colon = lv_label_create(timer_dialog);
    lv_label_set_text(colon, ":");
    lv_obj_set_style_text_font(colon, &clock_pixel_title, 0);
    lv_obj_align(colon, LV_ALIGN_CENTER, 0, -20);
    lv_obj_t *clear_timer = button(timer_dialog, "Clear timer", -220, 165, timer_action, 3);
    lv_obj_set_width(clear_timer, 190);
    button(timer_dialog, "Back", 0, 165, timer_action, 1);
    lv_obj_t *start_timer = button(timer_dialog, "Start timer", 220, 165, timer_action, 0);
    lv_obj_set_width(start_timer, 190);
    lv_obj_add_flag(timer_dialog, LV_OBJ_FLAG_HIDDEN);
    timer_stop_panel = lv_obj_create(screen);
    lv_obj_set_size(timer_stop_panel, 420, 200);
    lv_obj_center(timer_stop_panel);
    lv_obj_remove_flag(timer_stop_panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(timer_stop_panel, lv_color_hex(0x202b3b), 0);
    lv_obj_set_style_radius(timer_stop_panel, 2, 0);
    lv_obj_set_style_border_color(timer_stop_panel, lv_color_hex(0x4b7771), 0);
    lv_obj_set_style_text_color(timer_stop_panel, lv_color_white(), 0);
    lv_obj_t *alarm_title = lv_label_create(timer_stop_panel);
    lv_label_set_text(alarm_title, "Timer finished!");
    lv_obj_align(alarm_title, LV_ALIGN_TOP_MID, 0, 10);
    button(timer_stop_panel, "Stop", 0, 35, timer_action, 2);
    lv_obj_add_flag(timer_stop_panel, LV_OBJ_FLAG_HIDDEN);
    clock_pixel_style_controls(screen);
    lv_obj_add_flag(dialog, LV_OBJ_FLAG_HIDDEN);

    sunrise = lv_obj_create(screen);
    lv_obj_remove_style_all(sunrise);
    lv_obj_set_size(sunrise, LV_PCT(100), LV_PCT(100));
    lv_obj_remove_flag(sunrise, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(sunrise, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(sunrise, draw_sunrise, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(sunrise, skip_sunrise, LV_EVENT_PRESSED, NULL);
    sunrise_started_at = lv_tick_get();

    int64_t now_us = clock_platform_now_us();
    clock_model_set(&clock_state, 10, 20, now_us);
    chime_clock_started(10, 20, now_us);
    update_clock(NULL);
    lv_timer_create(update_clock, 100, NULL);
}
