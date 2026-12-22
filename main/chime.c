#include "chime.h"

#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include "chime_output.h"
#include "chime_schedule.h"
#include "clock_model.h"

enum { SAMPLE_RATE = CHIME_SAMPLE_RATE, PREVIEW = 4, MANUAL_PREVIEW = 5, FRAMES = 128 };
static const unsigned frequencies[] = {1047, 523, 659, 784};
static chime_schedule_t schedule;
static atomic_uint volume_percent = 50;
static chime_mode_t mode = CHIME_MODE_ALWAYS;
static clock_model_t local_clock;
static unsigned current_hour;
static atomic_bool sound_enabled = true;
static atomic_uint selected_sound = CHIME_SOUND_ORIGINAL;
static atomic_bool manual_preview;
static atomic_uint alarm_generation;
static atomic_bool alarm_active;
static atomic_bool alarm_playing;
static atomic_uint playing_generation;

void chime_alarm_start(void) { atomic_fetch_add(&alarm_generation, 1); atomic_store(&alarm_active, true); }
void chime_alarm_stop(void) { atomic_store(&alarm_active, false); atomic_fetch_add(&alarm_generation, 1); }
void chime_alarm_ring(void)
{
    if (atomic_load(&alarm_active)) chime_output_submit(100 + (int)(atomic_load(&alarm_generation) % 1000000));
}

static const char *const sound_names[] = {
    "Original", "Classic chimes", "Arcade", "Music box", "Birdsong",
    "Cat chat", "Gentle digital", "Fairy bells", "Retro game"
};

void chime_set_sound(chime_sound_t sound)
{
    if ((unsigned)sound < CHIME_SOUND_COUNT) atomic_store(&selected_sound, sound);
}
chime_sound_t chime_get_sound(void) { return (chime_sound_t)atomic_load(&selected_sound); }
const char *chime_sound_name(chime_sound_t sound)
{
    return (unsigned)sound < CHIME_SOUND_COUNT ? sound_names[sound] : "Unknown";
}
void chime_preview_sound(void) { chime_output_submit(MANUAL_PREVIEW); }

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
    if (atomic_load(&alarm_playing))
        return atomic_load(&alarm_active) && atomic_load(&playing_generation) == atomic_load(&alarm_generation) % 1000000
               ? chime_get_volume() / 100.0f : 0;
    return (atomic_load_explicit(&sound_enabled, memory_order_relaxed) || atomic_load(&manual_preview)) ? chime_get_volume() / 100.0f : 0;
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
        if (atomic_load(&alarm_active) && !atomic_load(&alarm_playing)) break;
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

static void synth_note(unsigned frequency, unsigned duration_ms, unsigned kind)
{
    int16_t samples[FRAMES * 2];
    unsigned total = SAMPLE_RATE * duration_ms / 1000;
    float phase = 0, gain = playback_gain();
    for (unsigned offset = 0; offset < total; offset += FRAMES) {
        if (atomic_load(&alarm_active) && !atomic_load(&alarm_playing)) break;
        unsigned frames = total - offset < FRAMES ? total - offset : FRAMES;
        float target = playback_gain(), gain_step = (target - gain) / frames;
        for (unsigned i = 0; i < frames; ++i) {
            unsigned position = offset + i;
            float t = (float)position / SAMPLE_RATE, fraction = (float)position / total;
            float envelope = fminf(1.0f, position / (SAMPLE_RATE * 0.008f));
            envelope *= fminf(1.0f, (total - position - 1) / (SAMPLE_RATE * 0.012f));
            if (kind == CHIME_SOUND_BELLS || kind == CHIME_SOUND_MUSIC_BOX || kind == CHIME_SOUND_FAIRY)
                envelope *= expf(-fraction * (kind == CHIME_SOUND_MUSIC_BOX ? 4.0f : 2.5f));
            float pitch = (float)frequency;
            if (kind == CHIME_SOUND_BIRDS) pitch *= 1.0f + 0.22f * sinf(6.2831853f * 6 * t) + 0.28f * fraction;
            if (kind == CHIME_SOUND_CAT) pitch *= 0.72f + 0.55f * sinf(3.1415926f * fraction);
            phase += 6.2831853f * pitch / SAMPLE_RATE;
            if (phase >= 6.2831853f) phase -= 6.2831853f;
            float wave = sinf(phase);
            if (kind == CHIME_SOUND_ARCADE || kind == CHIME_SOUND_RETRO)
                wave = kind == CHIME_SOUND_ARCADE ? (wave >= 0 ? 0.65f : -0.65f) : (2.0f * phase / 6.2831853f - 1.0f) * 0.65f;
            else if (kind == CHIME_SOUND_BELLS || kind == CHIME_SOUND_FAIRY)
                wave = 0.68f * wave + 0.22f * sinf(phase * 2.0f) + 0.1f * sinf(phase * 3.0f);
            else if (kind == CHIME_SOUND_MUSIC_BOX)
                wave = 0.7f * wave + 0.3f * sinf(phase * 2.0f);
            else if (kind == CHIME_SOUND_CAT)
                wave = 0.65f * wave + 0.25f * sinf(phase * 2.0f) + 0.1f * sinf(phase * 3.0f);
            gain += gain_step;
            int16_t sample = (int16_t)(32767.0f * gain * envelope * wave);
            samples[2 * i] = samples[2 * i + 1] = sample;
        }
        gain = target;
        chime_output_write(samples, frames);
    }
}

static void play_quarter(unsigned quarter)
{
    unsigned sound = atomic_load(&selected_sound);
    unsigned beeps = quarter == 0 ? 2 : 1;
    printf("Chime :%02u: %u beep(s), %u Hz\n", quarter * 15, beeps, frequencies[quarter]);
    for (unsigned i = 0; i < beeps; ++i) {
        if (i) {
            audio(0, 140);
        }
        if (sound == CHIME_SOUND_ORIGINAL) audio(frequencies[quarter], 200);
        else {
            static const unsigned tones[8][4] = {
                {784, 523, 659, 698}, {1047, 659, 784, 880}, {880, 587, 698, 784},
                {1568, 1175, 1319, 1397}, {650, 480, 550, 610}, {784, 440, 523, 659},
                {1175, 784, 988, 1047}, {880, 523, 659, 784}
            };
            unsigned duration = sound == CHIME_SOUND_BIRDS ? 150 : sound == CHIME_SOUND_CAT ? 260 : 220;
            synth_note(tones[sound - 1][quarter], duration, sound);
        }
    }
}

static void play_request(int request)
{
    bool alarm = request >= 100;
    unsigned ticket = alarm ? (unsigned)(request - 100) : 0;
    if (alarm && (!atomic_load(&alarm_active) || ticket != atomic_load(&alarm_generation) % 1000000)) return;
    if (!alarm && atomic_load(&alarm_active)) return;
    if (!alarm && request != MANUAL_PREVIEW && !atomic_load_explicit(&sound_enabled, memory_order_relaxed)) {
        return;
    }
    atomic_store(&playing_generation, ticket);
    atomic_store(&alarm_playing, alarm);
    atomic_store(&manual_preview, request == MANUAL_PREVIEW);
    audio(0, 80);
    chime_output_begin();
    audio(0, 10);
    if (request == PREVIEW || request == MANUAL_PREVIEW) {
        printf("Chime preview: hour, :15, :30, :45\n");
        for (unsigned quarter = 0; quarter < 4; ++quarter) {
            if (atomic_load(&alarm_active) && !alarm) break;
            if (quarter) {
                audio(0, 650);
            }
            play_quarter(quarter);
        }
    } else {
        play_quarter(alarm ? 1 : (unsigned)request);
    }
    audio(0, 80);
    chime_output_end();
    atomic_store(&manual_preview, false);
    atomic_store(&alarm_playing, false);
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
