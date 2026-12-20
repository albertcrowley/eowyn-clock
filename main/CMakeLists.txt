include("${CMAKE_CURRENT_LIST_DIR}/../cmake/EmbedGif.cmake")
clock_embed_gif(KITTY_SOURCE clock_kitty_gif "${CMAKE_CURRENT_LIST_DIR}/../images/kitty1.gif")
idf_component_register(
    SRCS "main.c" "board.c" "clock_model.c" "clock_calendar.c" "clock_ui.c" "clock_platform_esp32.c"
         "chime.c" "chime_schedule.c" "chime_output_esp32.c" "clock_decoration.c"
         "clock_color_picker.c" "${KITTY_SOURCE}"
    INCLUDE_DIRS "."
    REQUIRES esp_lcd esp_driver_gpio esp_driver_i2c esp_driver_i2s esp_driver_ledc
             esp_hw_support esp_timer esp_psram lvgl__lvgl espressif__esp_lcd_ek79007 clock_network
)
