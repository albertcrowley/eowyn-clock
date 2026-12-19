#include "unity.h"
#include "clock_model.h"
#include "chime_schedule.h"

#define SECOND INT64_C(1000000)
#define MINUTE (60 * SECOND)

static void clock_rolls_over_midnight(void)
{
    clock_model_t clock = {0};
    clock_time_t time;
    TEST_ASSERT_FALSE(clock_model_read(&clock, 0, &time));
    TEST_ASSERT_TRUE(clock_model_set(&clock, 23, 59, SECOND));
    TEST_ASSERT_TRUE(clock_model_read(&clock, SECOND + MINUTE - 1, &time));
    TEST_ASSERT_EQUAL_UINT(23, time.hour);
    TEST_ASSERT_EQUAL_UINT(59, time.minute);
    TEST_ASSERT_EQUAL_UINT(59, time.second);
    TEST_ASSERT_TRUE(clock_model_read(&clock, SECOND + MINUTE, &time));
    TEST_ASSERT_EQUAL_UINT(0, time.hour);
    TEST_ASSERT_EQUAL_UINT(0, time.minute);
    TEST_ASSERT_EQUAL_UINT(0, time.second);
    TEST_ASSERT_FALSE(clock_model_set(&clock, 24, 0, 0));
    TEST_ASSERT_FALSE(clock_model_set(&clock, 0, 60, 0));
}

static void quarter_chimes_fire_once_in_order(void)
{
    chime_schedule_t schedule = {0};
    TEST_ASSERT_EQUAL_INT(-1, chime_schedule_poll(&schedule, 100 * MINUTE));
    chime_schedule_start(&schedule, 0, SECOND);
    TEST_ASSERT_EQUAL_INT(-1, chime_schedule_poll(&schedule, SECOND));
    TEST_ASSERT_EQUAL_INT(-1, chime_schedule_poll(&schedule, SECOND + 15 * MINUTE - 1));
    for (unsigned quarter = 1; quarter <= 4; ++quarter) {
        int64_t now = SECOND + quarter * 15 * MINUTE;
        TEST_ASSERT_EQUAL_INT(quarter % 4, chime_schedule_poll(&schedule, now));
        TEST_ASSERT_EQUAL_INT(-1, chime_schedule_poll(&schedule, now));
    }
}

static void setting_time_on_a_quarter_waits_for_the_next(void)
{
    chime_schedule_t schedule = {0};
    for (unsigned minute = 0; minute < 60; minute += 15) {
        chime_schedule_start(&schedule, minute, 0);
        TEST_ASSERT_EQUAL_INT(-1, chime_schedule_poll(&schedule, 0));
        TEST_ASSERT_EQUAL_INT((minute / 15 + 1) % 4,
                             chime_schedule_poll(&schedule, 15 * MINUTE));
    }
}

static void time_adjustment_replaces_the_old_deadline(void)
{
    chime_schedule_t schedule = {0};
    chime_schedule_start(&schedule, 14, 0);
    chime_schedule_start(&schedule, 59, 30 * SECOND);
    TEST_ASSERT_EQUAL_INT(-1, chime_schedule_poll(&schedule, MINUTE));
    TEST_ASSERT_EQUAL_INT(0, chime_schedule_poll(&schedule, 90 * SECOND));
    TEST_ASSERT_EQUAL_INT(-1, chime_schedule_poll(&schedule, 90 * SECOND));
}

static void late_poll_skips_old_chimes_without_a_burst(void)
{
    chime_schedule_t schedule = {0};
    chime_schedule_start(&schedule, 0, 0);
    TEST_ASSERT_EQUAL_INT(0, chime_schedule_poll(&schedule, 24 * 60 * MINUTE));
    TEST_ASSERT_EQUAL_INT(-1, chime_schedule_poll(&schedule, 24 * 60 * MINUTE));
    TEST_ASSERT_EQUAL_INT(1, chime_schedule_poll(&schedule, (24 * 60 + 15) * MINUTE));
}

void app_main(void)
{
    UNITY_BEGIN();
    RUN_TEST(clock_rolls_over_midnight);
    RUN_TEST(quarter_chimes_fire_once_in_order);
    RUN_TEST(setting_time_on_a_quarter_waits_for_the_next);
    RUN_TEST(time_adjustment_replaces_the_old_deadline);
    RUN_TEST(late_poll_skips_old_chimes_without_a_burst);
    UNITY_END();
}
