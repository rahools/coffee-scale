idf_component_register(SRCS "src/hx711.c" "src/ssd1306.c" "src/board_io.c" "src/store.c"
                       INCLUDE_DIRS "include"
                       REQUIRES driver esp_driver_i2c esp_adc esp_timer esp_rom freertos nvs_flash scale_core)
