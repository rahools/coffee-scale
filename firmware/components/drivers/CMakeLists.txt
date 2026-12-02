idf_component_register(SRCS "src/hx711.c"
                       INCLUDE_DIRS "include"
                       REQUIRES driver esp_timer esp_rom freertos scale_core)
