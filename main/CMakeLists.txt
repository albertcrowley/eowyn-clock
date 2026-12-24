idf_component_register(
    SRCS "main.c" "board.c" "clock_model.c" "clock_calendar.c" "clock_timer.c" "clock_ui.c" "clock_platform_esp32.c"
         "chime.c" "chime_clips.c" "chime_schedule.c" "chime_output_esp32.c" "clock_decoration.c"
         "clock_color_picker.c" "clock_pixel_ui.c" "clock_pixel_fonts.c" "clock_kitty_sprite.c" "clock_dance_sprites.c" "clock_reveal.c" "clock_motion.c" "clock_hour_cat.c" "clock_hour_kiki.c" "clock_hour_broom_girl.c" "clock_hour_dragon.c" "clock_hour_pet_cat.c" "clock_hour_scene.c"
    INCLUDE_DIRS "."
    REQUIRES esp_lcd esp_driver_gpio esp_driver_i2c esp_driver_i2s esp_driver_ledc
             esp_hw_support esp_timer esp_psram nvs_flash lvgl__lvgl espressif__esp_lcd_ek79007 clock_network
)
