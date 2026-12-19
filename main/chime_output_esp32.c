#include "chime_output.h"

#include <assert.h>
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

enum { AMP_ENABLE = 30 };
static i2s_chan_handle_t output;
static QueueHandle_t requests;
static void (*play)(int);

static void audio_task(void *argument)
{
    (void)argument;
    int request;
    while (true) {
        if (xQueueReceive(requests, &request, portMAX_DELAY) == pdTRUE) {
            play(request);
        }
    }
}

void chime_output_init(void (*play_request)(int))
{
    play = play_request;
    ESP_ERROR_CHECK(gpio_set_level(AMP_ENABLE, 1));
    ESP_ERROR_CHECK(gpio_set_direction(AMP_ENABLE, GPIO_MODE_OUTPUT));
    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    channel.dma_frame_num = 128;
    channel.auto_clear_after_cb = true;
    ESP_ERROR_CHECK(i2s_new_channel(&channel, &output, NULL));
    const i2s_std_config_t config = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(CHIME_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED, .bclk = 22, .ws = 21,
            .dout = 23, .din = I2S_GPIO_UNUSED,
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(output, &config));
    ESP_ERROR_CHECK(i2s_channel_enable(output));
    requests = xQueueCreate(1, sizeof(int));
    assert(requests);
    BaseType_t created = xTaskCreate(audio_task, "clock_chime", 4096, NULL, 2, NULL);
    ESP_ERROR_CHECK(created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}

void chime_output_submit(int request)
{
    xQueueOverwrite(requests, &request);
}

void chime_output_begin(void)
{
    ESP_ERROR_CHECK(gpio_set_level(AMP_ENABLE, 0));
}

void chime_output_write(const int16_t *samples, size_t frames)
{
    size_t size = frames * 2 * sizeof(int16_t);
    size_t written;
    ESP_ERROR_CHECK(i2s_channel_write(output, samples, size, &written, 1000));
    ESP_ERROR_CHECK(written == size ? ESP_OK : ESP_FAIL);
}

void chime_output_end(void)
{
    vTaskDelay(pdMS_TO_TICKS(60));
    ESP_ERROR_CHECK(gpio_set_level(AMP_ENABLE, 1));
}
