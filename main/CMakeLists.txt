idf_component_register(SRCS "main.c" "mylib.c"
                       INCLUDE_DIRS "."
                       REQUIRES driver esp_adc esp_timer spiffs)
