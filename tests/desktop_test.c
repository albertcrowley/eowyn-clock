#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "clock_model.h"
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
    chime_set_volume(0);
    chime_clock_started(0, 0);
    assert(captured > 0 && peak() == 0);
    captured = 0;
    chime_set_volume(200);
    assert(chime_get_volume() == 100);
    chime_clock_started(0, 0);
    assert(peak() >= 32700);
    check_preview_tones();
    captured = 0;
    chime_set_volume(50);
    chime_clock_started(14, 0);
    assert(peak() >= 16300 && peak() <= 16384);
    captured = 0;
    chime_poll(MINUTE - 1);
    assert(captured == 0);
    chime_poll(MINUTE);
    assert(captured > 0);
    size_t previous = captured;
    chime_poll(MINUTE);
    assert(captured == previous);
    puts("PASS: timekeeping, all starting minutes, rescheduling, stereo PCM, silence, volume, and preview tones");
    return 0;
}
