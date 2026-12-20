#include "chime.h"

#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include "chime_output.h"
#include "chime_schedule.h"
#include "clock_model.h"

enum { SAMPLE_RATE = CHIME_SAMPLE_RATE, PREVIEW = 4, FRAMES = 128 };
static const unsigned frequencies[] = {1047, 523, 659, 784};
static chime_schedule_t schedule;
static atomic_uint volume_percent = 50;
static chime_mode_t mode = CHIME_MODE_ALWAYS;
static clock_model_t local_clock;
static unsigned current_hour;
static atomic_bool sound_enabled = true;

static void update_sound_enabled(void)
{
    bool enabled = mode == CHIME_MODE_ALWAYS || (mode == CHIME_MODE_DAYTIME && current_hour >= 9);
    atomic_store_explicit(&sound_enabled, enabled, memory_order_relaxed);
}

void chime_set_mode(chime_mode_t value)
{
    if (value < CHIME_MODE_OFF || value > CHIME_MODE_ALWAYS) {
        return;
    }
    mode = value;
    update_sound_enabled();
}

chime_mode_t chime_get_mode(void)
{
    return mode;
}

static float playback_gain(void)
{
    return atomic_load_explicit(&sound_enabled, memory_order_relaxed) ? chime_get_volume() / 100.0f : 0;
}

void chime_set_volume(unsigned percent)
{
    atomic_store_explicit(&volume_percent, percent > 100 ? 100 : percent, memory_order_relaxed);
}

unsigned chime_get_volume(void)
{
    return atomic_load_explicit(&volume_percent, memory_order_relaxed);
}

static void audio(unsigned frequency, unsigned duration_ms)
{
    int16_t samples[FRAMES * 2];
    const unsigned total = SAMPLE_RATE * duration_ms / 1000;
    const unsigned ramp = SAMPLE_RATE / 100;
    const float step = 6.28318530718f * frequency / SAMPLE_RATE;
    float phase = 0;
    float gain = playback_gain();
    for (unsigned offset = 0; offset < total; offset += FRAMES) {
        unsigned frames = total - offset < FRAMES ? total - offset : FRAMES;
        float target_gain = playback_gain();
        float gain_step = (target_gain - gain) / frames;
        for (unsigned i = 0; i < frames; ++i) {
            gain += gain_step;
            unsigned position = offset + i;
            unsigned edge = position < total - position - 1 ? position : total - position - 1;
            float envelope = edge < ramp ? (float)edge / ramp : 1.0f;
            int16_t sample = frequency ? (int16_t)(32767.0f * gain * envelope * sinf(phase)) : 0;
            samples[2 * i] = sample;
            samples[2 * i + 1] = sample;
            phase += step;
            if (phase >= 6.28318530718f) {
                phase -= 6.28318530718f;
            }
        }
        gain = target_gain;
        chime_output_write(samples, frames);
    }
}

static void play_quarter(unsigned quarter)
{
    unsigned beeps = quarter == 0 ? 2 : 1;
    printf("Chime :%02u: %u beep(s), %u Hz\n", quarter * 15, beeps, frequencies[quarter]);
    for (unsigned i = 0; i < beeps; ++i) {
        if (i) {
            audio(0, 140);
        }
        audio(frequencies[quarter], 200);
    }
}

static void play_request(int request)
{
    if (!atomic_load_explicit(&sound_enabled, memory_order_relaxed)) {
        return;
    }
    audio(0, 80);
    chime_output_begin();
    audio(0, 10);
    if (request == PREVIEW) {
        printf("Chime preview: hour, :15, :30, :45\n");
        for (unsigned quarter = 0; quarter < 4; ++quarter) {
            if (quarter) {
                audio(0, 650);
            }
            play_quarter(quarter);
        }
    } else {
        play_quarter((unsigned)request);
    }
    audio(0, 80);
    chime_output_end();
}

void chime_init(void)
{
    chime_output_init(play_request);
    printf("Stereo chimes ready (volume %u%%)\n", chime_get_volume());
}

void chime_clock_started(unsigned hour, unsigned minute, int64_t now_us)
{
    clock_model_set(&local_clock, hour, minute, now_us);
    current_hour = hour;
    update_sound_enabled();
    chime_schedule_start(&schedule, minute, now_us);
    const int preview = PREVIEW;
    if (atomic_load_explicit(&sound_enabled, memory_order_relaxed)) {
        chime_output_submit(preview);
    }
}

int chime_poll(int64_t now_us)
{
    clock_time_t now;
    if (clock_model_read(&local_clock, now_us, &now)) {
        current_hour = now.hour;
        update_sound_enabled();
    }
    int quarter = chime_schedule_poll(&schedule, now_us);
    if (quarter >= 0 && atomic_load_explicit(&sound_enabled, memory_order_relaxed)) {
        chime_output_submit(quarter);
    }
    return quarter;
}

void chime_clock_sync_utc(int64_t utc_seconds, int64_t now_us)
{
    clock_time_t now;
    if (clock_model_sync_utc(&local_clock, utc_seconds, now_us) &&
        clock_model_read(&local_clock, now_us, &now)) {
        current_hour = now.hour;
        update_sound_enabled();
        chime_schedule_start(&schedule, now.minute, now_us - now.second * INT64_C(1000000));
    }
}
