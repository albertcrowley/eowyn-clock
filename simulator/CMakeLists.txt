cmake_minimum_required(VERSION 3.20)
project(eowyn_clock_simulator LANGUAGES C CXX)

if(NOT WIN32)
    message(FATAL_ERROR "The simulator currently uses the native Windows display and audio drivers.")
endif()
set(CMAKE_C_STANDARD 11)
set(LVGL_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../managed_components/lvgl__lvgl" CACHE PATH "LVGL 9.2.2 source")
if(NOT EXISTS "${LVGL_SOURCE_DIR}/lvgl.h")
    message(FATAL_ERROR "LVGL is missing. Run scripts/simulator.ps1 to prepare dependencies.")
endif()
set(LV_CONF_PATH "${CMAKE_CURRENT_LIST_DIR}/lv_conf.h" CACHE STRING "" FORCE)
set(LV_CONF_BUILD_DISABLE_EXAMPLES ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_DEMOS ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_THORVG_INTERNAL ON CACHE BOOL "" FORCE)
add_subdirectory("${LVGL_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/lvgl")
target_link_libraries(lvgl PUBLIC user32 gdi32 imm32)

set(CLOCK_DIR "${CMAKE_CURRENT_LIST_DIR}/../main")
add_executable(eowyn-clock-simulator WIN32
    main_windows.c clock_platform_windows.c clock_network_windows.c chime_output_windows.c ui_smoke_test.c
    "${CLOCK_DIR}/clock_ui.c" "${CLOCK_DIR}/clock_model.c" "${CLOCK_DIR}/clock_calendar.c" "${CLOCK_DIR}/clock_timer.c"
    "${CLOCK_DIR}/chime.c" "${CLOCK_DIR}/chime_clips.c" "${CLOCK_DIR}/chime_schedule.c"
    "${CLOCK_DIR}/clock_decoration.c" "${CLOCK_DIR}/clock_color_picker.c"
    "${CLOCK_DIR}/clock_pixel_ui.c" "${CLOCK_DIR}/clock_pixel_fonts.c" "${CLOCK_DIR}/clock_kitty_sprite.c" "${CLOCK_DIR}/clock_dance_sprites.c" "${CLOCK_DIR}/clock_reveal.c" "${CLOCK_DIR}/clock_motion.c" "${CLOCK_DIR}/clock_hour_cat.c" "${CLOCK_DIR}/clock_hour_kiki.c" "${CLOCK_DIR}/clock_hour_broom_girl.c" "${CLOCK_DIR}/clock_hour_dragon.c" "${CLOCK_DIR}/clock_hour_pet_cat.c" "${CLOCK_DIR}/clock_hour_scene.c")
target_include_directories(eowyn-clock-simulator PRIVATE "${CLOCK_DIR}" "../components/clock_network/include")
target_link_libraries(eowyn-clock-simulator PRIVATE lvgl winmm)
if(CLOCK_SIM_OUTPUT_NAME)
    set_target_properties(eowyn-clock-simulator PROPERTIES OUTPUT_NAME "${CLOCK_SIM_OUTPUT_NAME}")
endif()
if(MINGW)
    target_link_options(eowyn-clock-simulator PRIVATE -municode -static -static-libgcc)
endif()

enable_testing()
add_executable(clock-logic-tests
    "../tests/desktop_test.c" "${CLOCK_DIR}/clock_model.c" "${CLOCK_DIR}/clock_calendar.c" "${CLOCK_DIR}/clock_timer.c"
    "${CLOCK_DIR}/chime.c" "${CLOCK_DIR}/chime_clips.c" "${CLOCK_DIR}/chime_schedule.c")
target_include_directories(clock-logic-tests PRIVATE "${CLOCK_DIR}")
if(MINGW)
    target_link_options(clock-logic-tests PRIVATE -static -static-libgcc)
endif()
add_test(NAME clock-logic COMMAND clock-logic-tests)
add_executable(network-protocol-tests "../tests/network_protocol_test.c" "../components/clock_network/network_protocol.c")
if(MINGW)
    target_link_options(network-protocol-tests PRIVATE -static -static-libgcc)
endif()
add_test(NAME network-protocol COMMAND network-protocol-tests)
add_test(NAME simulator-ui COMMAND eowyn-clock-simulator --smoke-test)
set_tests_properties(simulator-ui PROPERTIES TIMEOUT 20)
