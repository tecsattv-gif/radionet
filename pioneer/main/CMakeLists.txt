idf_component_register(SRCS "main.c" "../../main/bt.c" "../../main/util.c" "../../fio/fio.c"
    INCLUDE_DIRS "." "../../main" "../../fio"
    REQUIRES bt nvs_flash esp_timer app_update esp_driver_gpio esp_driver_uart)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-format-truncation)
