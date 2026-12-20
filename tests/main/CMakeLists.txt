idf_component_register(
    SRCS "test_clock.c" "../../main/clock_model.c" "../../main/clock_calendar.c" "../../main/chime_schedule.c"
    INCLUDE_DIRS "../../main"
    REQUIRES unity
)
