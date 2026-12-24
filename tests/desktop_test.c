#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "clock_model.h"
#include "clock_timer.h"
#include "chime.h"
#include "chime_output.h"
#include "chime_schedule.h"

#define SECOND INT64_C(1000000)
#define MINUTE (60 * SECOND)
static void (*play)(int);
static int16_t pcm[80000 * 2];
static size_t captured;

void chime_output_init(void (*callback)(int)) { play = callback; }
void chime_output_submit(int request) { play(request); }
void chime_output_begin(void) {}
void chime_output_end(void) {}
void chime_output_write(const int16_t *samples, size_t frames)
{
    assert(captured + frames <= 80000);
    memcpy(&pcm[captured * 2], samples, frames * 2 * sizeof(int16_t));
    captured += frames;
}

static unsigned peak(void)
{
    unsigned result = 0;
    for (size_t i = 0; i < captured; ++i) {
        assert(pcm[i * 2] == pcm[i * 2 + 1]);
        unsigned sample = (unsigned)abs(pcm[i * 2]);
        if (sample > result) result = sample;
    }
    return result;
}

static void check_preview_tones(void)
{
    const unsigned expected[] = {1047, 1047, 523, 659, 784};
    size_t first = 0, last = 0, zeros = 0;
    unsigned tones = 0, crossings = 0;
    int active = 0, previous = 0;
    for (size_t i = 0; i < captured; ++i) {
        int sample = pcm[i * 2];
        if (sample) {
            if (!active) {
                active = 1;
                first = i;
                crossings = 0;
            }
            if (sample > 0 && previous <= 0) ++crossings;
            last = i;
            zeros = 0;
        } else if (active && ++zeros >= CHIME_SAMPLE_RATE / 20) {
            unsigned measured = crossings * CHIME_SAMPLE_RATE / (unsigned)(last - first + 1);
            assert(tones < 5);
            assert(abs((int)measured - (int)expected[tones]) <= 8);
            assert(last - first > CHIME_SAMPLE_RATE * 19 / 100);
            assert(last - first < CHIME_SAMPLE_RATE * 21 / 100);
            ++tones;
            active = 0;
        }
        previous = sample;
    }
    assert(tones == 5);
}

int main(void)
{
    clock_timer_t countdown = {0};
    assert(!clock_timer_start(&countdown, 0, 0));
    assert(clock_timer_start(&countdown, 61, SECOND));
    assert(clock_timer_remaining(&countdown, SECOND) == 61);
    assert(clock_timer_remaining(&countdown, SECOND + 500000) == 61);
    assert(clock_timer_poll(&countdown, 62 * SECOND - 1) == CLOCK_TIMER_NONE);
    assert(clock_timer_poll(&countdown, 62 * SECOND) == CLOCK_TIMER_RING);
    assert(clock_timer_poll(&countdown, 63 * SECOND) == CLOCK_TIMER_NONE);
    assert(clock_timer_poll(&countdown, 64 * SECOND) == CLOCK_TIMER_RING);
    assert(clock_timer_poll(&countdown, 119 * SECOND) == CLOCK_TIMER_RING);
    assert(clock_timer_poll(&countdown, 122 * SECOND) == CLOCK_TIMER_FINISHED);
    assert(clock_timer_poll(&countdown, 123 * SECOND) == CLOCK_TIMER_NONE);
    assert(clock_timer_start(&countdown, 1, 0));
    assert(clock_timer_poll(&countdown, 62 * SECOND) == CLOCK_TIMER_FINISHED);
    assert(clock_timer_start(&countdown, 1, 0));
    assert(clock_timer_poll(&countdown, SECOND) == CLOCK_TIMER_RING);
    clock_timer_stop(&countdown);
    assert(clock_timer_poll(&countdown, 3 * SECOND) == CLOCK_TIMER_NONE);
    clock_model_t clock = {0};
    clock_time_t now;
    assert(!clock_model_read(&clock, 0, &now));
    assert(clock_model_set(&clock, 23, 59, SECOND));
    assert(clock_model_read(&clock, SECOND + MINUTE - 1, &now));
    assert(now.hour == 23 && now.minute == 59 && now.second == 59);
    assert(clock_model_read(&clock, SECOND + MINUTE, &now));
    assert(now.hour == 0 && now.minute == 0 && now.second == 0);
    assert(!clock_model_set(&clock, 24, 0, 0));
    assert(!clock_model_set(&clock, 0, 60, 0));
    assert(!clock_model_sync_utc(&clock, 0, 0));
    assert(clock_model_sync_utc(&clock, 1772953199, 0));
    assert(clock_model_read(&clock, 0, &now));
    assert(now.year == 2026 && now.month == 3 && now.day == 8 && now.date_valid);
    assert(now.hour == 1 && now.minute == 59 && now.second == 59);
    assert(clock_model_read(&clock, SECOND, &now));
    assert(now.hour == 3 && now.minute == 0 && now.second == 0);
    assert(clock_model_sync_utc(&clock, 1793512799, 0));
    assert(clock_model_read(&clock, 0, &now));
    assert(now.hour == 1 && now.minute == 59 && now.second == 59);
    assert(clock_model_read(&clock, SECOND, &now));
    assert(now.hour == 1 && now.minute == 0 && now.second == 0);
    assert(clock_model_sync_utc(&clock, 1798779599, 0));
    assert(clock_model_read(&clock, SECOND, &now));
    assert(now.year == 2027 && now.month == 1 && now.day == 1 && now.hour == 0);
    assert(clock_model_set(&clock, 4, 30, SECOND));
    assert(clock_model_read(&clock, SECOND, &now) && now.hour == 4 && !now.date_valid);

    chime_schedule_t schedule = {0};
    assert(chime_schedule_poll(&schedule, 0) == -1);
    for (unsigned minute = 0; minute < 60; ++minute) {
        chime_schedule_start(&schedule, minute, SECOND);
        int64_t due = SECOND + (15 - minute % 15) * MINUTE;
        assert(chime_schedule_poll(&schedule, due - 1) == -1);
        assert(chime_schedule_poll(&schedule, due) == (int)((minute / 15 + 1) % 4));
        assert(chime_schedule_poll(&schedule, due) == -1);
    }
    chime_schedule_start(&schedule, 14, 0);
    chime_schedule_start(&schedule, 59, 30 * SECOND);
    assert(chime_schedule_poll(&schedule, MINUTE) == -1);
    assert(chime_schedule_poll(&schedule, 90 * SECOND) == 0);
    chime_schedule_start(&schedule, 0, 0);
    assert(chime_schedule_poll(&schedule, 24 * 60 * MINUTE) == 0);
    assert(chime_schedule_poll(&schedule, 24 * 60 * MINUTE) == -1);
    assert(chime_schedule_poll(&schedule, (24 * 60 + 15) * MINUTE) == 1);

    chime_init();
    assert(chime_get_volume() == 50);
    assert(chime_get_sound(CHIME_SLOT_QUARTER) == CHIME_SOUND_FAIRY);
    chime_set_sound(CHIME_SLOT_QUARTER, CHIME_SOUND_ORIGINAL);
    chime_set_sound(CHIME_SLOT_HOUR, CHIME_SOUND_ORIGINAL);
    chime_set_volume(0);
    chime_clock_started(10, 20, 0);
    assert(captured == 0);
    chime_preview_sound();
    assert(captured > 0 && peak() == 0);
    captured = 0;
    chime_set_volume(200);
    assert(chime_get_volume() == 100);
    chime_clock_started(0, 0, 0);
    assert(captured == 0);
    chime_preview_sound();
    assert(peak() >= 32700);
    check_preview_tones();
    captured = 0;
    chime_set_volume(50);
    chime_clock_started(0, 14, 0);
    assert(captured == 0);
    chime_preview_sound();
    assert(peak() >= 16300 && peak() <= 16384);
    captured = 0;
    assert(chime_poll(MINUTE - 1) == -1);
    assert(captured == 0);
    assert(chime_poll(MINUTE) == 1);
    assert(captured > 0);
    size_t previous = captured;
    assert(chime_poll(MINUTE) == -1);
    assert(captured == previous);
    captured = 0;
    chime_clock_started(0, 59, 0);
    captured = 0;
    assert(chime_poll(MINUTE) == 0);
    assert(captured > 0);
    assert(chime_poll(MINUTE) == -1);
    assert(chime_get_mode() == CHIME_MODE_ALWAYS);
    captured = 0;
    chime_set_mode(CHIME_MODE_OFF);
    chime_clock_started(12, 0, 0);
    assert(captured == 0);
    for (unsigned quarter = 1; quarter <= 4; ++quarter) {
        assert(chime_poll(quarter * 15 * MINUTE) == (int)(quarter % 4));
        assert(captured == 0);
    }
    // A request queued before switching off must also stay silent.
    play(0);
    assert(captured == 0);
    chime_set_mode(CHIME_MODE_ALWAYS);
    assert(chime_poll(60 * MINUTE) == -1);
    assert(captured == 0);
    assert(chime_poll(75 * MINUTE) == 1);
    assert(captured > 0);

    captured = 0;
    chime_set_mode(CHIME_MODE_DAYTIME);
    chime_clock_started(8, 44, 0);
    assert(captured == 0);
    assert(chime_poll(MINUTE) == 3);
    assert(captured == 0);
    assert(chime_poll(16 * MINUTE) == 0);
    assert(captured > 0);
    captured = 0;
    chime_clock_started(23, 44, 0);
    assert(captured == 0);
    captured = 0;
    assert(chime_poll(MINUTE) == 3);
    assert(captured > 0);
    captured = 0;
    assert(chime_poll(16 * MINUTE) == 0);
    assert(captured == 0);
    assert(chime_poll((8 * 60 + 16) * MINUTE) == 0);
    assert(captured == 0);
    assert(chime_poll((9 * 60 + 16) * MINUTE) == 0);
    assert(captured > 0);

    captured = 0;
    chime_clock_started(0, 0, 0);
    assert(captured == 0);
    chime_set_mode(CHIME_MODE_ALWAYS);
    assert(chime_poll(15 * MINUTE) == 1);
    assert(captured > 0);
    captured = 0;
    chime_set_mode(CHIME_MODE_DAYTIME);
    play(1);
    assert(captured == 0);
    chime_set_mode(CHIME_MODE_ALWAYS);
    captured = 0;
    chime_clock_sync_utc(1772953199, 0);
    assert(captured == 0);
    assert(chime_poll(SECOND - 1) == -1);
    assert(chime_poll(SECOND) == 0);
    assert(captured > 0);
    captured = 0;
    chime_clock_sync_utc(1793512800, 2 * SECOND);
    assert(captured == 0 && chime_poll(2 * SECOND) == -1);
    assert(chime_poll(2 * SECOND + 15 * MINUTE) == 1 && captured > 0);
    uint32_t hashes[CHIME_SOUND_COUNT] = {0};
    chime_set_mode(CHIME_MODE_ALWAYS);
    for (unsigned sound = 0; sound < CHIME_SOUND_COUNT; ++sound) {
        chime_set_sound(CHIME_SLOT_QUARTER, (chime_sound_t)sound);
        assert(chime_get_sound(CHIME_SLOT_QUARTER) == (chime_sound_t)sound && *chime_sound_name((chime_sound_t)sound));
        captured = 0;
        play(1);
        assert(captured > 0 && peak() > 1000);
        uint32_t hash = 2166136261u;
        for (size_t i = 0; i < captured; ++i) hash = (hash ^ (uint16_t)pcm[i * 2]) * 16777619u;
        for (unsigned earlier = 0; earlier < sound; ++earlier) assert(hashes[earlier] != hash);
        hashes[sound] = hash;
    }
    chime_set_sound(CHIME_SLOT_HOUR, CHIME_SOUND_FIRST_CLIP);
    for (int mark = 0; mark < 4; ++mark) {
        uint32_t hash = 2166136261u;
        captured = 0;
        play(mark);
        for (size_t i = 0; i < captured; ++i) hash = (hash ^ (uint16_t)pcm[i * 2]) * 16777619u;
        assert(hash == hashes[mark == 0 ? CHIME_SOUND_FIRST_CLIP : CHIME_SOUND_COUNT - 1]);
    }
    chime_set_mode(CHIME_MODE_OFF);
    for (unsigned slot = 0; slot < CHIME_SLOT_COUNT; ++slot) {
        uint32_t hash = 2166136261u;
        captured = 0;
        chime_preview_slot((chime_slot_t)slot);
        for (size_t i = 0; i < captured; ++i) hash = (hash ^ (uint16_t)pcm[i * 2]) * 16777619u;
        assert(hash == hashes[slot == CHIME_SLOT_HOUR ? CHIME_SOUND_FIRST_CLIP : CHIME_SOUND_COUNT - 1]);
    }

    chime_set_sound(CHIME_SLOT_HOUR, CHIME_SOUND_ORIGINAL);
    chime_set_sound(CHIME_SLOT_QUARTER, CHIME_SOUND_CAT);
    chime_set_mode(CHIME_MODE_OFF);
    captured = 0;
    chime_preview_sound();
    assert(captured > 0 && peak() > 1000);
    captured = 0;
    play(1);
    assert(captured == 0);
    chime_alarm_start();
    chime_alarm_ring();
    assert(captured > 0 && peak() > 1000);
    chime_alarm_stop();
    captured = 0;
    chime_alarm_ring();
    assert(captured == 0);
    puts("PASS: timekeeping, scheduling, stereo PCM, volume, preview tones, and beep modes including 9 AM/midnight boundaries");
    return 0;
}
