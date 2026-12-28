// I2C feito à mão, sem interrupções. O motor do ESP-IDF 5.5 (i2c_master) perde-se quando a flash está a ser gravada
// (leitura fora de tempo e depois interrupções sem parar), e com ele parava a tela. Aqui nada espera sem limite.
#include "esp_bsp.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h"
#define SDA GPIO_NUM_16
#define SCL GPIO_NUM_15
#define MEIO() esp_rom_delay_us(3)

static void sda(int v) { gpio_set_level(SDA, v); }
static bool scl(int v)
{
    gpio_set_level(SCL, v);
    if (v) for (int i = 0; !gpio_get_level(SCL); i++) { if (i > 100) return false; esp_rom_delay_us(2); }   // o outro lado pode segurar, mas pouco
    MEIO();
    return true;
}
static void parar(void) { sda(0); MEIO(); scl(1); sda(1); MEIO(); }
static bool comecar(void)
{
    sda(1);
    scl(1);
    for (int i = 0; !gpio_get_level(SDA); i++) {   // alguém ficou a meio de um byte: dá-lhe relógio até largar
        if (i == 9) return false;
        scl(0);
        scl(1);
    }
    sda(0);
    MEIO();
    return scl(0);
}
static bool dar(uint8_t b)
{
    for (int i = 7; i >= 0; i--) { sda(b >> i & 1); MEIO(); if (!scl(1)) return false; scl(0); }
    sda(1);
    MEIO();
    if (!scl(1)) return false;
    bool ok = !gpio_get_level(SDA);
    scl(0);
    return ok;
}
static uint8_t receber(bool mais)
{
    uint8_t b = 0;
    sda(1);
    for (int i = 0; i < 8; i++) { MEIO(); scl(1); b = b << 1 | gpio_get_level(SDA); scl(0); }
    sda(!mais);
    MEIO();
    scl(1);
    scl(0);
    sda(1);
    return b;
}
void fios_iniciar(void)
{
    static bool ja;
    if (ja) return;
    ja = true;
    gpio_set_level(SDA, 1);
    gpio_set_level(SCL, 1);
    gpio_config_t g = {.pin_bit_mask = 1ULL << SDA | 1ULL << SCL, .mode = GPIO_MODE_INPUT_OUTPUT_OD, .pull_up_en = 1};
    gpio_config(&g);
}
bool fios_escrever(uint8_t quem, uint8_t reg, uint8_t v)
{
    bool ok = comecar() && dar(quem << 1) && dar(reg) && dar(v);
    parar();
    return ok;
}
bool fios_ler(uint8_t quem, uint8_t reg, uint8_t *o, int n)
{
    bool ok = comecar() && dar(quem << 1) && dar(reg) && comecar() && dar(quem << 1 | 1);
    if (ok) for (int i = 0; i < n; i++) o[i] = receber(i < n - 1);
    parar();
    return ok;
}
