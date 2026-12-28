#pragma once
// As mesmas funções da outra placa (placas/35), para o resto do programa ser igual nas duas
#include <stdbool.h>
#include <stdint.h>
#include "driver/i2c_master.h"
#include "lvgl.h"
typedef struct { int task_priority, task_stack, task_affinity, task_max_sleep_ms, timer_period_ms; } lvgl_port_cfg_t;
typedef struct {
    lvgl_port_cfg_t lvgl_port_cfg;
    uint32_t buffer_size;          // não se usa: aqui desenha-se por faixas
    lv_disp_rot_t rotate;
} bsp_display_cfg_t;
lv_disp_t *bsp_display_start_with_config(const bsp_display_cfg_t *c);
bool bsp_display_lock(uint32_t ms);   // 0 = espera sempre
void bsp_display_unlock(void);
void bsp_display_rotate(lv_disp_rot_t r);
i2c_master_bus_handle_t placa_i2c(void);   // o toque e o chip de som estão nos mesmos dois fios
