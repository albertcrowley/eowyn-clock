#include <stdio.h>
#include <string.h>
#include "lvgl.h"
#include "chime.h"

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

int simulator_ui_smoke_test(lv_obj_t *screen)
{
    lv_draw_buf_t *buffer = lv_display_get_buf_active(lv_display_get_default());
    if (!buffer) {
        return 6;
    }
    if ((*(const uint32_t *)buffer->data & 0xffffff) != 0x10141c) {
        return 7;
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
    lv_refr_now(NULL);
    return 0;
}
