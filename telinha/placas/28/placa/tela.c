// Tela da ES3C28P: ILI9341V 240x320 por SPI, toque FT6336G e luz. O LVGL desenha por faixas na memória interna
// e a própria tela roda a imagem, por isso não há quadro inteiro nem cópias.
#include "esp_bsp.h"
#include "display.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#define TAG "tela"
#define L 240
#define A 320
#define FAIXA (320 * 16)           // pontos em cada uma das duas faixas
#define P_CS 10
#define P_DC 46
#define P_SCK 12
#define P_MOSI 11
#define P_LUZ 45
#define P_SDA 16
#define P_SCL 15
#define P_TOQUE_RST 18

static esp_lcd_panel_io_handle_t s_io;
static i2c_master_bus_handle_t s_i2c;
static i2c_master_dev_handle_t s_ft;
static SemaphoreHandle_t s_mx;
static lv_disp_drv_t s_drv;
static lv_disp_t *s_disp;
static lv_indev_t *s_dedo;
static lv_disp_rot_t s_rot;
static int s_max_ms = 30, s_passo = 5;

i2c_master_bus_handle_t placa_i2c(void)
{
    if (s_i2c) return s_i2c;
    i2c_master_bus_config_t c = {.i2c_port = I2C_NUM_0, .sda_io_num = P_SDA, .scl_io_num = P_SCL, .clk_source = I2C_CLK_SRC_DEFAULT,
                                 .glitch_ignore_cnt = 7, .flags.enable_internal_pullup = true};
    if (i2c_new_master_bus(&c, &s_i2c) != ESP_OK) s_i2c = NULL;
    return s_i2c;
}

// ------------------------------------------------------------ luz
esp_err_t bsp_display_brightness_set(int v)
{
    v = v < 0 ? 0 : v > 100 ? 100 : v;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, 1023 * v / 100);
    return ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1);
}
static void luz_iniciar(void)
{
    const ledc_timer_config_t t = {.speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = LEDC_TIMER_10_BIT, .timer_num = 1, .freq_hz = 20000, .clk_cfg = LEDC_AUTO_CLK};
    const ledc_channel_config_t c = {.gpio_num = P_LUZ, .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_1, .timer_sel = 1};
    ESP_ERROR_CHECK(ledc_timer_config(&t));
    ESP_ERROR_CHECK(ledc_channel_config(&c));
}

// ------------------------------------------------------------ imagem
static void cmd(uint8_t c, const void *d, size_t n) { esp_lcd_panel_io_tx_param(s_io, c, d, n); }
static void virar(lv_disp_rot_t r)
{
    static const uint8_t m[4] = {0x08, 0x68, 0xC8, 0xA8};   // sem o espelho (0x48) dos exemplos: nesta placa saía ao contrário; em pé, um quarto de volta, ao contrário, três quartos
    s_rot = r;
    cmd(0x36, &m[r & 3], 1);
}
static bool enviada(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *e, void *x)
{
    lv_disp_flush_ready(&s_drv);
    return false;
}
static void enviar(lv_disp_drv_t *d, const lv_area_t *a, lv_color_t *p)
{
    const uint8_t x[4] = {a->x1 >> 8, a->x1, a->x2 >> 8, a->x2}, y[4] = {a->y1 >> 8, a->y1, a->y2 >> 8, a->y2};
    cmd(0x2A, x, 4);
    cmd(0x2B, y, 4);
    if (esp_lcd_panel_io_tx_color(s_io, 0x2C, p, lv_area_get_size(a) * sizeof *p) != ESP_OK) lv_disp_flush_ready(d);
}
static void tela_iniciar(void)
{
    // valores do fabricante (ILI9341V_Init.txt): comando, quantos, dados
    static const uint8_t v[] = {
        0xCF, 3, 0x00, 0xC1, 0x30, 0xED, 4, 0x64, 0x03, 0x12, 0x81, 0xE8, 3, 0x85, 0x00, 0x78, 0xCB, 5, 0x39, 0x2C, 0x00, 0x34, 0x02,
        0xF7, 1, 0x20, 0xEA, 2, 0x00, 0x00, 0xC0, 1, 0x13, 0xC1, 1, 0x13, 0xC5, 2, 0x22, 0x35, 0xC7, 1, 0xBD, 0x21, 0,
        0xB6, 2, 0x0A, 0xA2, 0x3A, 1, 0x55, 0xF6, 2, 0x01, 0x30, 0xB1, 2, 0x00, 0x1B, 0xF2, 1, 0x00, 0x26, 1, 0x01,
        0xE0, 15, 0x0F, 0x35, 0x31, 0x0B, 0x0E, 0x06, 0x49, 0xA7, 0x33, 0x07, 0x0F, 0x03, 0x0C, 0x0A, 0x00,
        0xE1, 15, 0x00, 0x0A, 0x0F, 0x04, 0x11, 0x08, 0x36, 0x58, 0x4D, 0x07, 0x10, 0x0C, 0x32, 0x34, 0x0F};
    const spi_bus_config_t b = {.sclk_io_num = P_SCK, .mosi_io_num = P_MOSI, .miso_io_num = -1, .quadwp_io_num = -1, .quadhd_io_num = -1,
                                .max_transfer_sz = FAIXA * sizeof(lv_color_t)};
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &b, SPI_DMA_CH_AUTO));
    const esp_lcd_panel_io_spi_config_t c = {.cs_gpio_num = P_CS, .dc_gpio_num = P_DC, .pclk_hz = 40000000, .trans_queue_depth = 4,   // a 80 MHz as letras saem sujas
                                             .lcd_cmd_bits = 8, .lcd_param_bits = 8, .on_color_trans_done = enviada};
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &c, &s_io));
    cmd(0x01, NULL, 0);            // o RESET da tela é o da placa: num reinício por programa é preciso este
    vTaskDelay(pdMS_TO_TICKS(120));
    for (size_t i = 0; i < sizeof v; i += 2 + v[i + 1]) cmd(v[i], v[i + 1] ? v + i + 2 : NULL, v[i + 1]);
    virar(s_rot);
    cmd(0x11, NULL, 0);
    vTaskDelay(pdMS_TO_TICKS(120));
    cmd(0x29, NULL, 0);
}

// ------------------------------------------------------------ toque
static void toque_iniciar(void)
{
    gpio_config_t g = {.pin_bit_mask = 1ULL << P_TOQUE_RST, .mode = GPIO_MODE_OUTPUT};
    gpio_config(&g);
    gpio_set_level(P_TOQUE_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(P_TOQUE_RST, 1);   // demora uns 300 ms a acordar; até lá não responde e conta como sem dedo
    const i2c_device_config_t c = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = 0x38, .scl_speed_hz = 400000};
    if (!placa_i2c() || i2c_master_bus_add_device(placa_i2c(), &c, &s_ft) != ESP_OK) ESP_LOGE(TAG, "sem toque");
}
static void ler_dedo(lv_indev_drv_t *d, lv_indev_data_t *o)
{
    static lv_point_t ult;
    static uint8_t mau;
    const uint8_t reg = 0x02;
    uint8_t b[5] = {0};
    o->state = LV_INDEV_STATE_RELEASED;
    o->point = ult;
    if (!s_ft) return;
    if (i2c_master_transmit_receive(s_ft, &reg, 1, b, 5, 20) != ESP_OK) {
        if (++mau == 100) ESP_LOGW(TAG, "o toque não responde");
        return;
    }
    mau = 0;
    int n = b[0] & 15, x = (b[1] & 15) << 8 | b[2], y = (b[3] & 15) << 8 | b[4];
    if (n < 1 || n > 2) return;
    x = LV_CLAMP(0, x, L - 1);
    y = LV_CLAMP(0, y, A - 1);
    switch (s_rot) {
    case LV_DISP_ROT_90:  ult.x = y;         ult.y = L - 1 - x; break;
    case LV_DISP_ROT_180: ult.x = L - 1 - x; ult.y = A - 1 - y; break;
    case LV_DISP_ROT_270: ult.x = A - 1 - y; ult.y = x;         break;
    default:              ult.x = x;         ult.y = y;
    }
    o->point = ult;
    o->state = LV_INDEV_STATE_PRESSED;
}

// ------------------------------------------------------------ LVGL
bool bsp_display_lock(uint32_t ms) { return xSemaphoreTakeRecursive(s_mx, ms ? pdMS_TO_TICKS(ms) : portMAX_DELAY) == pdTRUE; }
void bsp_display_unlock(void) { xSemaphoreGiveRecursive(s_mx); }
static void tique(void *x) { lv_tick_inc(s_passo); }
static void tarefa(void *x)
{
    while (true) {
        bsp_display_lock(0);
        uint32_t t = lv_timer_handler();
        bsp_display_unlock();
        vTaskDelay(pdMS_TO_TICKS(t < 1 ? 1 : t > s_max_ms ? s_max_ms : t));
    }
}
static void medidas(void)
{
    s_drv.hor_res = s_rot & 1 ? A : L;
    s_drv.ver_res = s_rot & 1 ? L : A;
}
void bsp_display_rotate(lv_disp_rot_t r)   // na tarefa do LVGL ou com ele preso
{
    while (s_drv.draw_buf->flushing) vTaskDelay(1);
    virar(r);
    medidas();
    lv_disp_drv_update(s_disp, &s_drv);
    lv_indev_wait_release(s_dedo);   // o dedo ainda está na tela, noutra posição
}
lv_disp_t *bsp_display_start_with_config(const bsp_display_cfg_t *c)
{
    static lv_disp_draw_buf_t db;
    static lv_indev_drv_t in;
    lv_color_t *f1 = heap_caps_malloc(FAIXA * sizeof *f1, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    lv_color_t *f2 = heap_caps_malloc(FAIXA * sizeof *f2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    s_mx = xSemaphoreCreateRecursiveMutex();
    if (!f1 || !f2 || !s_mx) return NULL;
    s_rot = c->rotate;
    s_max_ms = c->lvgl_port_cfg.task_max_sleep_ms;
    s_passo = c->lvgl_port_cfg.timer_period_ms;
    luz_iniciar();
    tela_iniciar();
    toque_iniciar();
    lv_init();
    lv_disp_draw_buf_init(&db, f1, f2, FAIXA);
    lv_disp_drv_init(&s_drv);
    medidas();
    s_drv.flush_cb = enviar;
    s_drv.draw_buf = &db;
    s_disp = lv_disp_drv_register(&s_drv);
    lv_indev_drv_init(&in);
    in.type = LV_INDEV_TYPE_POINTER;
    in.read_cb = ler_dedo;
    s_dedo = lv_indev_drv_register(&in);
    esp_timer_handle_t t;
    const esp_timer_create_args_t ta = {.callback = tique, .name = "lvgl"};
    ESP_ERROR_CHECK(esp_timer_create(&ta, &t));
    ESP_ERROR_CHECK(esp_timer_start_periodic(t, s_passo * 1000));
    if (xTaskCreatePinnedToCore(tarefa, "LVGL", c->lvgl_port_cfg.task_stack, NULL, c->lvgl_port_cfg.task_priority, NULL, c->lvgl_port_cfg.task_affinity) != pdPASS) return NULL;
    return s_disp;
}
