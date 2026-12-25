// Fios até à plaquinha do Bluetooth: IO17 e IO18 do encaixe de 4 pinos. Descobre sozinha qual dos dois é qual:
// só escuta (não manda nada) até ouvir a plaquinha num deles; aí usa o outro para falar.
#include "comum.h"
#include "fio.h"
#include <stdio.h>
#include <string.h>
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define TAG "fios"
#define PORTA UART_NUM_1
static const int s_pino[2] = {17, 18};
static volatile int64_t s_viu;
static volatile fio_estado_t s_est;
static volatile bool s_so_falante;
static volatile int s_gnd;             // fio encostado ao GND (17 ou 18), só enquanto procura
static char s_nome[40];
static uint16_t s_num = 1;
static uint32_t s_esperas;
static EXT_RAM_BSS_ATTR fio_t s_f;

bool lig_ha(void) { return s_viu && esp_timer_get_time() - s_viu < 500000; }
bool lig_ativa(void) { return lig_ha() && (s_est.flags & 3) == 3 && !s_so_falante; }
bool lig_bluetooth(void) { return lig_ha() && (s_est.flags & 1); }
const char *lig_nome(void) { return s_nome; }
int lig_gnd(void) { return s_gnd; }
void lig_so_falante(bool sim) { s_so_falante = sim; }

// espera por lugar na plaquinha: é ela que marca o ritmo, por isso os relógios nunca se afastam
bool lig_bloco(const int16_t *pcm)
{
    static uint8_t o[FIO_MAX + 7];
    static int64_t ult;
    int64_t t0 = esp_timer_get_time();
    while (true) {
        if (!lig_ativa()) return false;
        int64_t a = esp_timer_get_time();
        uint16_t voo = s_num - 1 - s_est.ultimo;
        if (!(s_est.flags & 4)) { if (a - ult > 15000) break; }
        else if (voo > 64) { s_num = s_est.ultimo + 1; continue; }   // uma das placas reiniciou
        else if (voo < s_est.livres) break;
        if (a - t0 > 400000) { s_esperas++; return false; }
        vTaskDelay(1);
    }
    uint8_t n[2] = {s_num, s_num >> 8};
    s_num++;
    ult = esp_timer_get_time();
    uart_write_bytes(PORTA, o, fio_montar(o, FIO_SOM, n, 2, pcm, FIO_BLOCO));
    return true;
}

static void textos(void)
{
    static uint8_t o[200], d[190];
    radio_t r;
    radio_estado(&r);
    d[0] = r.est == R_SEM_WIFI ? 1 : r.est == R_ERRO || r.est == R_FORMATO ? 2 : 0;
    int k = 1 + snprintf((char *)d + 1, 48, "%s", r.nome) + 1;
    int m = snprintf((char *)d + k, 96, "%s", r.musica);
    if (m > 95) m = 95;
    k += m + 1;
    uart_write_bytes(PORTA, o, fio_montar(o, FIO_TEXTO, d, k, NULL, 0));
}

static void escutar(int i)   // ouve no fio i, sem mandar nada
{
    for (int k = 0; k < 2; k++) {
        gpio_reset_pin(s_pino[k]);
        gpio_set_direction(s_pino[k], GPIO_MODE_INPUT);
        gpio_set_pull_mode(s_pino[k], GPIO_PULLUP_ONLY);
    }
    uart_set_pin(PORTA, UART_PIN_NO_CHANGE, s_pino[i], UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    gpio_set_pull_mode(s_pino[i], GPIO_PULLUP_ONLY);
    uart_flush_input(PORTA);
    s_f.fase = 0;
}

static void tarefa(void *x)
{
    const uart_config_t c = {.baud_rate = FIO_BAUD, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE,
                             .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, .source_clk = UART_SCLK_DEFAULT};
    ESP_ERROR_CHECK(uart_driver_install(PORTA, 1024, 4096, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(PORTA, &c));
    uart_set_rx_timeout(PORTA, 2);
    static uint8_t b[128];
    int i = 0, baixo[2] = {0};
    int64_t mudou = 0, texto = 0;
    bool ligada = false;
    uint8_t prox = 0, ant = 0;
    bool sei = false;
    escutar(0);
    while (true) {
        int n = uart_read_bytes(PORTA, b, 1, pdMS_TO_TICKS(10));
        size_t ha = 0;
        if (n == 1) { uart_get_buffered_data_len(PORTA, &ha); if (ha) n += uart_read_bytes(PORTA, b + 1, ha < sizeof b - 1 ? ha : sizeof b - 1, 0); }
        int64_t a = esp_timer_get_time();
        for (int k = 0; k < n; k++) {
            if (!fio_byte(&s_f, b[k])) continue;
            if (s_f.tipo == FIO_ESTADO && s_f.tam >= sizeof(fio_estado_t)) {
                fio_estado_t e;
                memcpy(&e, s_f.d, sizeof e);
                memcpy((void *)&s_est, &e, sizeof e);
                s_viu = a;
                s_gnd = 0;
                if (!ligada) {
                    ligada = true;
                    uart_set_pin(PORTA, s_pino[!i], UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
                    ESP_LOGI(TAG, "plaquinha encontrada: ouço no IO%d, falo no IO%d", s_pino[i], s_pino[!i]);
                }
                if (sei) {   // botões ▶| e |◀ do rádio do caminhão
                    int p = (int8_t)(e.prox - prox) - (int8_t)(e.ant - ant);
                    if (p) radio_mudar(p);
                }
                prox = e.prox; ant = e.ant; sei = true;
            } else if (s_f.tipo == FIO_NOME && s_f.tam) {
                s_f.d[s_f.tam - 1] = 0;
                snprintf(s_nome, sizeof s_nome, "%s", (char *)s_f.d);
            }
        }
        if (ligada) {
            if (a - s_viu > 2000000) {
                ESP_LOGW(TAG, "a plaquinha deixou de responder");
                ligada = sei = false;
                escutar(i);
                mudou = a;
                baixo[0] = baixo[1] = 0;
            } else if (a - texto > 500000) { texto = a; textos(); }
        } else {
            // teste dos fios: um fio encostado ao GND lê sempre 0
            for (int k = 0; k < 2; k++) baixo[k] = gpio_get_level(s_pino[k]) ? 0 : baixo[k] + 1;
            s_gnd = baixo[0] > 12 && baixo[1] <= 12 ? 17 : baixo[1] > 12 && baixo[0] <= 12 ? 18 : 0;
            if (a - mudou > 300000) { mudou = a; i = !i; escutar(i); }
        }
    }
}

void lig_iniciar(void)
{
    s_so_falante = num_ler("saida", 0);
    xTaskCreatePinnedToCore(tarefa, "fios", 4096, NULL, 8, NULL, 0);
}

void lig_diz(char *o, size_t n)
{
    snprintf(o, n, "%s%s, estragados %u/%lu, esperas %lu", lig_ha() ? "ligada" : "não há", lig_ativa() ? ", som a sair" : "",
             s_est.erros, (unsigned long)s_f.erros, (unsigned long)s_esperas);
}
