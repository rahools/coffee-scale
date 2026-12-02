idf_component_register(SRCS "src/ble.c"
                       INCLUDE_DIRS "include"
                       REQUIRES scale_core
                       PRIV_REQUIRES bt nvs_flash freertos esp_timer log)
