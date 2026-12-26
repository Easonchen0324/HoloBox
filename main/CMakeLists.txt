idf_component_register(SRCS "main.c" "lvgl_port.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES BSP esp_timer nvs_flash)
