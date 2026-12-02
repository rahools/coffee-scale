idf_component_register(SRCS "main.c" "app.c" "stream.c"
                       REQUIRES scale_core drivers esp_timer driver esp_hw_support esp_system)
