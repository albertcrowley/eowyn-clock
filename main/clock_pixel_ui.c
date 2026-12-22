#include "clock_pixel_ui.h"
#include <string.h>

static void draw_grid(lv_event_t *event)
{
    lv_obj_t *screen = lv_event_get_target(event);
    lv_area_t area;
    lv_obj_get_coords(screen, &area);
    lv_color_t background = lv_obj_get_style_bg_color(screen, 0);
    bool light = (unsigned)background.red + background.green + background.blue > 384;
    lv_color_t cell = lv_color_mix(light ? lv_color_black() : lv_color_white(), background, 10);
    lv_draw_rect_dsc_t rectangle;
    lv_draw_rect_dsc_init(&rectangle);
    rectangle.bg_color = cell;
    rectangle.bg_opa = LV_OPA_COVER;
    lv_draw_rect(lv_event_get_layer(event), &rectangle, &area);
    rectangle.bg_color = background;
    for (int32_t x = area.x1 + 7; x <= area.x2; x += 9) {
        lv_area_t gap = {.x1 = x, .x2 = LV_MIN(x + 1, area.x2), .y1 = area.y1, .y2 = area.y2};
        lv_draw_rect(lv_event_get_layer(event), &rectangle, &gap);
    }
    for (int32_t y = area.y1 + 7; y <= area.y2; y += 9) {
        lv_area_t gap = {.x1 = area.x1, .x2 = area.x2, .y1 = y, .y2 = LV_MIN(y + 1, area.y2)};
        lv_draw_rect(lv_event_get_layer(event), &rectangle, &gap);
    }
}

void clock_pixel_grid_create(lv_obj_t *screen)
{
    lv_obj_add_event_cb(screen, draw_grid, LV_EVENT_DRAW_MAIN, NULL);
}

void clock_pixel_style_controls(lv_obj_t *parent)
{
    for (uint32_t i = 0; i < lv_obj_get_child_count(parent); ++i) {
        lv_obj_t *object = lv_obj_get_child(parent, i);
        lv_obj_t *child = lv_obj_get_child(object, 0);
        bool swatch = child && lv_obj_check_type(child, &lv_label_class) &&
                      strcmp(lv_label_get_text(child), LV_SYMBOL_OK) == 0;
        if (lv_obj_check_type(object, &lv_button_class) && !swatch) {
            lv_obj_set_style_radius(object, 2, 0);
            lv_obj_set_style_bg_color(object, lv_color_hex(0x17252c), 0);
            lv_obj_set_style_bg_color(object, lv_color_hex(0x31504c), LV_STATE_PRESSED);
            lv_obj_set_style_border_width(object, 2, 0);
            lv_obj_set_style_border_color(object, lv_color_hex(0x4b7771), 0);
            lv_obj_set_style_text_color(object, lv_color_hex(0xd8e4da), 0);
            lv_obj_set_style_shadow_width(object, 0, 0);
            lv_obj_set_style_pad_all(object, 6, 0);
        }
        if (lv_obj_check_type(object, &lv_slider_class)) {
            lv_obj_set_style_radius(object, 0, LV_PART_MAIN);
            lv_obj_set_style_radius(object, 0, LV_PART_INDICATOR);
            lv_obj_set_style_radius(object, 0, LV_PART_KNOB);
            lv_obj_set_style_bg_color(object, lv_color_hex(0x233537), LV_PART_MAIN);
            lv_obj_set_style_bg_color(object, lv_color_hex(0x79bba4), LV_PART_INDICATOR);
            lv_obj_set_style_bg_color(object, lv_color_hex(0xd1dec5), LV_PART_KNOB);
        }
        if (lv_obj_check_type(object, &lv_buttonmatrix_class)) {
            lv_obj_set_style_radius(object, 0, LV_PART_MAIN);
            lv_obj_set_style_bg_color(object, lv_color_hex(0x10141c), LV_PART_MAIN);
            lv_obj_set_style_border_width(object, 0, LV_PART_MAIN);
            lv_obj_set_style_shadow_width(object, 0, LV_PART_MAIN);
            lv_obj_set_style_radius(object, 1, LV_PART_ITEMS);
            lv_obj_set_style_border_width(object, 1, LV_PART_ITEMS);
            lv_obj_set_style_border_color(object, lv_color_hex(0x4b7771), LV_PART_ITEMS);
            lv_obj_set_style_bg_color(object, lv_color_hex(0x17252c), LV_PART_ITEMS);
            lv_obj_set_style_text_color(object, lv_color_hex(0xd8e4da), LV_PART_ITEMS);
            lv_obj_set_style_bg_color(object, lv_color_hex(0x456e5e), LV_PART_ITEMS | LV_STATE_CHECKED);
        }
        clock_pixel_style_controls(object);
    }
}
