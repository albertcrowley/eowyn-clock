#include "clock_decoration.h"

LV_IMAGE_DECLARE(clock_kitty_gif);

static lv_obj_t *corner;
static lv_obj_t *kitty;
static int64_t hide_at_us;
static int32_t frame_width;
static lv_color_t edge_color;
static lv_opa_t edge_opacity;

static void sample_first_frame(void)
{
    const lv_image_dsc_t *image = lv_image_get_src(kitty);
    uint32_t red = 0, green = 0, blue = 0, alpha = 0;
    for (unsigned side = 0; side < 4; ++side) {
        for (unsigned i = 1; i <= 5; ++i) {
            uint32_t x = side < 2 ? (image->header.w - 1) * i / 6 :
                         (side == 2 ? 0 : image->header.w - 1);
            uint32_t y = side >= 2 ? (image->header.h - 1) * i / 6 :
                         (side == 0 ? 0 : image->header.h - 1);
            const uint8_t *pixel = image->data + y * image->header.stride + x * 4;
            blue += pixel[0] * pixel[3];
            green += pixel[1] * pixel[3];
            red += pixel[2] * pixel[3];
            alpha += pixel[3];
        }
    }
    edge_color = alpha ? lv_color_make(red / alpha, green / alpha, blue / alpha) : lv_color_black();
    edge_opacity = alpha / 20;
}

static void draw_frame(lv_event_t *event)
{
    lv_obj_t *object = lv_event_get_target(event);
    lv_color_t background = lv_obj_get_style_bg_color(lv_obj_get_parent(object), 0);
    lv_color_t inner = lv_color_mix(edge_color, background, edge_opacity);
    lv_area_t area;
    lv_obj_get_coords(object, &area);
    lv_draw_rect_dsc_t rectangle;
    lv_draw_rect_dsc_init(&rectangle);
    rectangle.bg_opa = LV_OPA_TRANSP;
    rectangle.border_opa = LV_OPA_COVER;
    rectangle.border_width = 1;
    rectangle.border_side = LV_BORDER_SIDE_FULL;
    for (int32_t i = 0; i < frame_width; ++i) {
        rectangle.border_color = lv_color_mix(inner, background, i * 255 / (frame_width - 1));
        lv_draw_rect(lv_event_get_layer(event), &rectangle, &area);
        ++area.x1;
        ++area.y1;
        --area.x2;
        --area.y2;
    }
}

void clock_decoration_create(lv_obj_t *screen)
{
    corner = lv_obj_create(screen);
    lv_obj_remove_style_all(corner);
    lv_obj_align(corner, LV_ALIGN_TOP_RIGHT, -20, 20);
    lv_obj_remove_flag(corner, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(corner, LV_OBJ_FLAG_HIDDEN);

    kitty = lv_gif_create(corner);
    lv_obj_remove_flag(kitty, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_gif_set_src(kitty, &clock_kitty_gif);
    if (!lv_gif_is_loaded(kitty)) {
        LV_LOG_WARN("Could not load the kitty decoration");
        lv_obj_delete(kitty);
        kitty = NULL;
        return;
    }
    uint32_t longest = clock_kitty_gif.header.w > clock_kitty_gif.header.h
                       ? clock_kitty_gif.header.w : clock_kitty_gif.header.h;
    uint32_t scale = longest > 150 ? 150 * 256 / longest : 256;
    uint32_t width = (clock_kitty_gif.header.w * scale + 255) / 256;
    uint32_t height = (clock_kitty_gif.header.h * scale + 255) / 256;
    frame_width = ((width > height ? width : height) + 5) / 10;
    if (frame_width < 2) {
        frame_width = 2;
    }
    lv_obj_set_size(corner, width + frame_width * 2, height + frame_width * 2);
    lv_image_set_pivot(kitty, 0, 0);
    lv_image_set_scale(kitty, scale);
    lv_obj_set_pos(kitty, frame_width, frame_width);
    sample_first_frame();
    lv_obj_add_event_cb(corner, draw_frame, LV_EVENT_DRAW_MAIN, NULL);
    lv_gif_pause(kitty);
}

void clock_decoration_show(int64_t now_us)
{
    if (!kitty) {
        return;
    }
    hide_at_us = now_us + (int64_t)CLOCK_DECORATION_DURATION_MS * 1000;
    lv_gif_restart(kitty);
    lv_obj_remove_flag(corner, LV_OBJ_FLAG_HIDDEN);
}

void clock_decoration_poll(int64_t now_us)
{
    if (kitty && hide_at_us && now_us >= hide_at_us) {
        lv_gif_pause(kitty);
        lv_obj_add_flag(corner, LV_OBJ_FLAG_HIDDEN);
        hide_at_us = 0;
    }
}
