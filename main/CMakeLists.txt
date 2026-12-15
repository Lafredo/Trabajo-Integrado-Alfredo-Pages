idf_component_register(SRCS "main.c" "mylib.c"
                       INCLUDE_DIRS "."
                       REQUIRES esp_driver_gpio esp_adc esp_timer spiffs)
