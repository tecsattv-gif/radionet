# Tela, toque, luz e som da ES3C28P (LCDWIKI, 2,8")
idf_component_register(SRCS "tela.c" "som.c" INCLUDE_DIRS "include" REQUIRES lvgl esp_lcd driver esp_driver_i2c esp_timer)
