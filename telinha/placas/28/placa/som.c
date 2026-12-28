// Som da ES3C28P: conversor ES8311 (I2C 0x18) e amplificador FM8002E/SC8002B (IO1, liga com 0).
// Os valores são os da tabela da Espressif para 44100 Hz com MCLK de 256 x (11,2896 MHz), 16 bits, só saída.
#include "pinos.h"
#include "esp_bsp.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#define TAG "som-chip"
#define AMP GPIO_NUM_1
static bool s_pronto;

void placa_amp(bool sim)
{
    static int era = -1;
    if (!s_pronto || era == sim) return;
    era = sim;
    gpio_set_level(AMP, !sim);
}

void placa_som_iniciar(void)
{
    static const uint8_t r[][2] = {
        {0x00, 0x1F}, {0, 0}, {0x00, 0x00}, {0x00, 0x80},          // recomeça e liga
        {0x01, 0x3F}, {0x02, 0x00}, {0x03, 0x10}, {0x04, 0x10}, {0x05, 0x00}, {0x06, 0x03}, {0x07, 0x00}, {0x08, 0xFF},   // relógios
        {0x09, 0x0C}, {0x0A, 0x0C},                                // I2S, 16 bits
        {0x0D, 0x01}, {0x0E, 0x02}, {0x12, 0x00}, {0x13, 0x10}, {0x1C, 0x6A}, {0x37, 0x08},   // liga a saída
        {0x32, 0xBF},                                              // 0 dB: o volume faz-se no programa
    };
    gpio_set_level(AMP, 1);                                        // calado até estar tudo pronto: não estala
    gpio_config_t g = {.pin_bit_mask = 1ULL << AMP, .mode = GPIO_MODE_OUTPUT};
    gpio_config(&g);
    gpio_set_level(AMP, 1);
    i2c_master_dev_handle_t d;
    i2c_device_config_t c = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = 0x18, .scl_speed_hz = 100000};
    if (!placa_i2c() || i2c_master_bus_add_device(placa_i2c(), &c, &d) != ESP_OK) return;
    for (size_t i = 0; i < sizeof r / sizeof *r; i++) {
        if (i == 1) { vTaskDelay(pdMS_TO_TICKS(20)); continue; }
        esp_err_t e = i2c_master_transmit(d, r[i], 2, 100);
        if (e != ESP_OK) e = i2c_master_transmit(d, r[i], 2, 100);
        if (e != ESP_OK) { ESP_LOGE(TAG, "o ES8311 não respondeu (registo %02x: %s)", r[i][0], esp_err_to_name(e)); return; }
    }
    vTaskDelay(pdMS_TO_TICKS(50));
    s_pronto = true;
    placa_amp(true);
    ESP_LOGI(TAG, "ES8311 pronto");
}
