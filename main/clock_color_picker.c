#include "clock_color_picker.h"
#include "clock_pixel_ui.h"

static const uint32_t palette[] = {
    0x000000, 0xffffff, 0xff0000, 0x0000ff,
    0x00ff00, 0xffff00, 0x00ffff, 0xff00ff,
};

static uint32_t colors[2];
static lv_obj_t *swatches[2][8];
static lv_obj_t *preview;
static lv_obj_t *preview_text;
static clock_colors_changed_cb_t on_changed;

static void refresh(void)
{
    lv_obj_set_style_bg_color(preview, lv_color_hex(colors[0]), 0);
    lv_obj_set_style_text_color(preview_text, lv_color_hex(colors[1]), 0);
    for (unsigned row = 0; row < 2; ++row) {
        for (unsigned i = 0; i < 8; ++i) {
            lv_obj_t *mark = lv_obj_get_child(swatches[row][i], 0);
            if (colors[row] == palette[i]) {
                lv_obj_remove_flag(mark, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(mark, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}

static void choose_color(lv_event_t *event)
{
    uintptr_t choice = (uintptr_t)lv_event_get_user_data(event);
    colors[choice / 8] = palette[choice % 8];
    refresh();
    on_changed(colors[0], colors[1]);
}

static void back(lv_event_t *event)
{
    lv_obj_add_flag(lv_event_get_user_data(event), LV_OBJ_FLAG_HIDDEN);
}

lv_obj_t *clock_color_picker_create(lv_obj_t *parent, uint32_t background,
                                    uint32_t text, clock_colors_changed_cb_t changed)
{
    colors[0] = background;
    colors[1] = text;
    on_changed = changed;
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_size(panel, 720, 510);
    lv_obj_center(panel);
    lv_obj_remove_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x202b3b), 0);
    lv_obj_set_style_text_color(panel, lv_color_white(), 0);
    lv_obj_t *title = lv_label_create(panel);
    lv_label_set_text(title, "Set colors");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 0);
    for (unsigned row = 0; row < 2; ++row) {
        lv_obj_t *label = lv_label_create(panel);
        lv_label_set_text(label, row ? "Text" : "Background");
        lv_obj_set_pos(label, 24, 45 + row * 120);
        for (unsigned i = 0; i < 8; ++i) {
            lv_obj_t *swatch = lv_button_create(panel);
            swatches[row][i] = swatch;
            lv_obj_set_size(swatch, 64, 54);
            lv_obj_set_pos(swatch, 24 + i * 76, 82 + row * 120);
            lv_obj_set_style_bg_color(swatch, lv_color_hex(palette[i]), LV_PART_MAIN);
            lv_obj_set_style_border_width(swatch, 2, 0);
            lv_obj_set_style_border_color(swatch, lv_color_hex(0x808080), 0);
            lv_obj_add_event_cb(swatch, choose_color, LV_EVENT_CLICKED,
                                (void *)(uintptr_t)(row * 8 + i));
            lv_obj_t *mark = lv_label_create(swatch);
            lv_label_set_text(mark, LV_SYMBOL_OK);
            unsigned luminance = ((palette[i] >> 16) & 255) * 299 +
                                 ((palette[i] >> 8) & 255) * 587 + (palette[i] & 255) * 114;
            lv_obj_set_style_text_color(mark, luminance < 100000 ? lv_color_white() : lv_color_black(), 0);
            lv_obj_center(mark);
        }
    }
    preview = lv_obj_create(panel);
    lv_obj_set_size(preview, 620, 90);
    lv_obj_align(preview, LV_ALIGN_TOP_MID, 0, 285);
    lv_obj_remove_flag(preview, LV_OBJ_FLAG_SCROLLABLE);
    preview_text = lv_label_create(preview);
    lv_label_set_text(preview_text, "12:34 PM");
    lv_obj_set_style_text_font(preview_text, &clock_pixel_title, 0);
    lv_obj_center(preview_text);
    lv_obj_t *button = lv_button_create(panel);
    lv_obj_set_size(button, 150, 56);
    lv_obj_align(button, LV_ALIGN_BOTTOM_MID, 0, -5);
    lv_obj_add_event_cb(button, back, LV_EVENT_CLICKED, panel);
    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, "Back");
    lv_obj_center(label);
    refresh();
    lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
    return panel;
}
