#pragma once
#include "esp_err.h"
#define EXAMPLE_LCD_QSPI_H_RES 240
#define EXAMPLE_LCD_QSPI_V_RES 320
esp_err_t bsp_display_brightness_set(int pct);
