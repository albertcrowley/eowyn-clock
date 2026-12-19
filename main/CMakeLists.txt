idf_component_register(
    SRCS "main.c" "board.c" "clock_model.c" "clock_ui.c" "clock_platform_esp32.c"
         "chime.c" "chime_schedule.c" "chime_output_esp32.c"
    INCLUDE_DIRS "."
    REQUIRES esp_lcd esp_driver_gpio esp_driver_i2c esp_driver_i2s esp_driver_ledc
             esp_hw_support esp_timer esp_psram lvgl__lvgl espressif__esp_lcd_ek79007
)
