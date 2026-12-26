# Tela, toque e luz da JC3248W535C (código do exemplo do fabricante, da Espressif, Apache-2.0)
idf_component_register(SRCS "esp_bsp.c" "lv_port.c" "esp_lcd_axs15231b.c" "esp_lcd_touch.c" "toque.c"
    INCLUDE_DIRS "include" REQUIRES lvgl esp_lcd driver esp_timer)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-deprecated-declarations -Wno-cpp -Wno-format)
