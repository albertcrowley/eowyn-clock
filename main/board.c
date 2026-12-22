#include "board.h"

#include <assert.h>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/ledc.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_lcd_ek79007.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_ops.h"
#include "esp_ldo_regulator.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

enum { WIDTH = 1024, HEIGHT = 600, BACKLIGHT = 31, TOUCH_RESET = 40, TOUCH_INT = 42 };

static esp_lcd_panel_handle_t panel;
static i2c_master_dev_handle_t touch;
static esp_ldo_channel_handle_t power[2];

static uint32_t ticks_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static esp_err_t touch_register(uint16_t address, void *data, size_t size)
{
    const uint8_t bytes[] = {address >> 8, address & 0xff};
    return i2c_master_transmit_receive(touch, bytes, sizeof(bytes), data, size, 20);
}

static void read_touch(lv_indev_t *input, lv_indev_data_t *data)
{
    (void)input;
    static lv_point_t point;
    static lv_indev_state_t state = LV_INDEV_STATE_RELEASED;
    uint8_t status;
    if (touch_register(0x814e, &status, 1) != ESP_OK) {
        state = LV_INDEV_STATE_RELEASED;
    } else if (status & 0x80) {
        state = LV_INDEV_STATE_RELEASED;
        if ((status & 0x0f) > 0) {
            uint8_t xy[4];
            if (touch_register(0x8150, xy, sizeof(xy)) == ESP_OK) {
                unsigned x = xy[0] | (xy[1] << 8);
                unsigned y = xy[2] | (xy[3] << 8);
                if (x < WIDTH && y < HEIGHT) {
                    point = (lv_point_t){x, y};
                    state = LV_INDEV_STATE_PRESSED;
                }
            }
        }
        const uint8_t acknowledge[] = {0x81, 0x4e, 0};
        if (i2c_master_transmit(touch, acknowledge, sizeof(acknowledge), 20) != ESP_OK) {
            state = LV_INDEV_STATE_RELEASED;
        }
    }
    data->point = point;
    data->state = state;
}

static void init_touch(void)
{
    ESP_ERROR_CHECK(gpio_set_direction(TOUCH_RESET, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_direction(TOUCH_INT, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(TOUCH_RESET, 0));
    ESP_ERROR_CHECK(gpio_set_level(TOUCH_INT, 0));
    vTaskDelay(pdMS_TO_TICKS(10));
    ESP_ERROR_CHECK(gpio_set_level(TOUCH_RESET, 1));
    vTaskDelay(pdMS_TO_TICKS(60));
    ESP_ERROR_CHECK(gpio_set_direction(TOUCH_INT, GPIO_MODE_INPUT));

    i2c_master_bus_handle_t bus;
    const i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = 45,
        .scl_io_num = 46,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &bus));
    uint16_t address = 0x5d;
    if (i2c_master_probe(bus, address, 100) != ESP_OK) {
        address = 0x14;
        ESP_ERROR_CHECK(i2c_master_probe(bus, address, 100));
    }
    const i2c_device_config_t device_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = address,
        .scl_speed_hz = 400000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &device_config, &touch));
}

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel, area->x1, area->y1,
                                           area->x2 + 1, area->y2 + 1, pixels));
    lv_display_flush_ready(display);
}

void board_init(void)
{
    const ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = LEDC_TIMER_11_BIT,
        .timer_num = LEDC_TIMER_0, .freq_hz = 30000, .clk_cfg = LEDC_AUTO_CLK,
    };
    const ledc_channel_config_t backlight = {
        .gpio_num = BACKLIGHT, .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0, .timer_sel = LEDC_TIMER_0, .duty = 0,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    ESP_ERROR_CHECK(ledc_channel_config(&backlight));
    const int voltages[] = {2500, 3300};
    for (int i = 0; i < 2; ++i) {
        const esp_ldo_channel_config_t supply = {.chan_id = i + 3, .voltage_mv = voltages[i]};
        ESP_ERROR_CHECK(esp_ldo_acquire_channel(&supply, &power[i]));
    }
    init_touch();

    esp_lcd_dsi_bus_handle_t dsi;
    const esp_lcd_dsi_bus_config_t bus = {
        .bus_id = 0, .num_data_lanes = 2,
        .phy_clk_src = MIPI_DSI_PHY_CLK_SRC_DEFAULT, .lane_bit_rate_mbps = 900,
    };
    ESP_ERROR_CHECK(esp_lcd_new_dsi_bus(&bus, &dsi));
    esp_lcd_panel_io_handle_t io;
    const esp_lcd_dbi_io_config_t commands = {
        .virtual_channel = 0, .lcd_cmd_bits = 8, .lcd_param_bits = 8,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_dbi(dsi, &commands, &io));
    const esp_lcd_dpi_panel_config_t video = {
        .virtual_channel = 0, .dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT,
        .dpi_clock_freq_mhz = 51, .pixel_format = LCD_COLOR_PIXEL_FORMAT_RGB565,
        .num_fbs = 1,
        .video_timing = {
            .h_size = WIDTH, .v_size = HEIGHT,
            .hsync_pulse_width = 70, .hsync_back_porch = 160, .hsync_front_porch = 160,
            .vsync_pulse_width = 10, .vsync_back_porch = 23, .vsync_front_porch = 12,
        },
        .flags.use_dma2d = false,
    };
    ek79007_vendor_config_t controller = {.mipi_config = {.dsi_bus = dsi, .dpi_config = &video}};
    const esp_lcd_panel_dev_config_t screen = {
        .reset_gpio_num = -1, .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16, .vendor_config = &controller,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_ek79007(io, &screen, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));

    lv_init();
    lv_tick_set_cb(ticks_ms);
    lv_display_t *display = lv_display_create(WIDTH, HEIGHT);
    assert(display);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    size_t size = WIDTH * 40 * sizeof(uint16_t);
    void *buffer = heap_caps_malloc(size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    assert(buffer);
    lv_display_set_buffers(display, buffer, NULL, size, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    lv_indev_t *input = lv_indev_create();
    assert(input);
    lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(input, read_touch);
}

static unsigned backlight_percent = 100;
static bool backlight_enabled;

void board_set_brightness(unsigned percent)
{
    backlight_percent = percent > 100 ? 100 : percent;
    if (!backlight_enabled) return;
    uint32_t duty = (2047 * backlight_percent + 50) / 100;
    ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty));
    ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0));
}

void board_backlight_on(void)
{
    backlight_enabled = true;
    board_set_brightness(backlight_percent);
}
