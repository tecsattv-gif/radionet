// Plaquinha do Bluetooth: recebe da telinha, por fios, o som já pronto e manda-o ao rádio do caminhão (A2DP).
// Não usa Wi-Fi. O Bluetooth é o mesmo do programa da rádio (../../main/bt.c).
#include "comum.h"
#include "fio.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

#define TAG "fio"
#define VERSAO_P "0.5.0"
#define PINO_RX 16
#define PINO_TX 17
#define BOTAO   GPIO_NUM_0
#define PORTA   UART_NUM_2
#define BLOCOS  32                       // 186 ms de som
#define N       (BLOCOS * FIO_FR)

cfg_t g_cfg;
volatile int g_sit = SIT_SEM_WIFI;       // 1 bipe: sem telinha ou sem Wi-Fi
volatile bool g_wifi, g_tocando;
static volatile uint32_t *s_pcm;
static _Atomic uint32_t s_e, s_l;
static volatile bool s_encher = true;
static volatile uint8_t s_prox, s_ant;
static volatile uint32_t s_perdidos, s_vazios, s_blocos;
static fio_t s_f;

// ---- definições: as mesmas chaves do programa da rádio, para o Pioneer continuar emparelhado
void cfg_guardar(void)
{
    nvs_handle_t h;
    if (nvs_open("radio", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "cfg", &g_cfg, sizeof g_cfg);
    nvs_commit(h);
    nvs_close(h);
}
void nvs_txt_ler(const char *k, char *o, size_t max)
{
    nvs_handle_t h;
    o[0] = 0;
    if (nvs_open("radio", NVS_READONLY, &h) != ESP_OK) return;
    size_t n = max;
    if (nvs_get_str(h, k, o, &n) != ESP_OK) o[0] = 0;
    nvs_close(h);
}
void nvs_txt_gravar(const char *k, const char *t)
{
    nvs_handle_t h;
    if (nvs_open("radio", NVS_READWRITE, &h) != ESP_OK) return;
    if (t && t[0]) nvs_set_str(h, k, t);
    else nvs_erase_key(h, k);
    nvs_commit(h);
    nvs_close(h);
}
void bt_mudar_aparelho(const char *nome)
{
    g_cfg.tem_bda = false;
    cfg_guardar();
    nvs_txt_gravar("bt_nome", nome);
    nvs_txt_gravar("bt_atual", "");
}

// ---- o que o bt.c pede à "rádio"
void radio_mudar(int passo) { if (passo > 0) s_prox++; else s_ant++; }
size_t radio_ler_pcm(uint8_t *d, size_t n)
{
    size_t fr = n / 4, ha = s_e - s_l;
    if (s_encher) {
        if (ha < N / 2) return 0;
        s_encher = false;
    }
    if (fr > ha) { fr = ha; s_encher = true; s_vazios++; }
    for (size_t i = 0; i < fr; i++) {
        uint32_t w = s_pcm[s_l % N];
        s_l++;
        memcpy(d + i * 4, &w, 4);
    }
    return fr * 4;
}

static void enviar(uint8_t tipo, const void *d, size_t n)
{
    static uint8_t o[80];
    if (n > sizeof o - 7) n = sizeof o - 7;
    uart_write_bytes(PORTA, o, fio_montar(o, tipo, d, n, NULL, 0));
}

// ---- programa novo, mandado pela telinha: fica pronto e entra quando voltar a ligar
static esp_ota_handle_t s_ota;
static const esp_partition_t *s_part;
static uint32_t s_tam, s_pos;
static volatile int s_osit;            // 0 a receber, 1 pronta, 2 falhou, 3 tudo recebido e por conferir
static bool s_aberta;

static void novo(void)
{
    uint8_t r[5];
    if (s_f.tipo == FIO_NOVO && s_f.tam == 4 && s_osit != 3) {
        if (s_aberta) esp_ota_abort(s_ota);
        s_aberta = false;
        memcpy(&s_tam, s_f.d, 4);
        s_pos = 0;
        s_part = esp_ota_get_next_update_partition(NULL);
        s_aberta = s_part && s_tam && s_tam <= s_part->size && esp_ota_begin(s_part, OTA_WITH_SEQUENTIAL_WRITES, &s_ota) == ESP_OK;
        s_osit = s_aberta ? 0 : 2;
        ESP_LOGI(TAG, "programa novo: %lu bytes%s", (unsigned long)s_tam, s_aberta ? "" : " (não dá)");
    } else if (s_f.tipo == FIO_PARTE && s_f.tam > 4 && s_osit == 0 && s_aberta) {
        uint32_t p, n = s_f.tam - 4;
        memcpy(&p, s_f.d, 4);
        if (p == s_pos && n <= s_tam - s_pos) {
            if (esp_ota_write(s_ota, s_f.d + 4, n) != ESP_OK) { esp_ota_abort(s_ota); s_aberta = false; s_osit = 2; }
            else if ((s_pos += n) == s_tam) s_osit = 3;
        }
    } else if (s_f.tipo == FIO_PARTE && !s_aberta && s_osit == 0) s_osit = 2;   // reiniciou a meio
    memcpy(r, &s_pos, 4);
    r[4] = s_osit == 3 ? 0 : s_osit;
    enviar(FIO_FEITO, r, 5);
}

static void conferir(void)             // na tarefa principal, para o som não parar
{
    if (s_osit != 3) return;
    s_aberta = false;
    int e = esp_ota_end(s_ota);        // confere o programa todo (SHA-256)
    if (e == ESP_OK) e = esp_ota_set_boot_partition(s_part);
    ESP_LOGI(TAG, "programa novo: %s", e == ESP_OK ? "pronto, entra quando voltar a ligar" : esp_err_to_name(e));
    s_osit = e == ESP_OK ? 1 : 2;
}

// ---- procura de aparelhos Bluetooth, mandada pela telinha
static int s_pedido = -1;
static int64_t s_bt_ate;
static void bt_ordem(int64_t a)
{
    if (s_f.tam < 2) return;
    s_bt_ate = a + 90000000;
    if (s_f.d[0] == s_pedido) return;   // repetido
    s_pedido = s_f.d[0];
    if (s_f.d[1] == 1) bt_viva_procurar();
    else if (s_f.d[1] == 2 && s_f.tam > 8) { s_f.d[s_f.tam - 1] = 0; bt_viva_ligar(s_f.d + 2, (char *)s_f.d + 8); }
}
static void bt_mostrar(void)           // um aparelho de cada vez, às voltas
{
    static int i;
    struct __attribute__((packed)) { fio_ap_t a; char nome[40]; } q = {0};
    int n = bt_viva_total(), rssi = 0, fl = 0;
    if (++i >= n) i = 0;
    q.a.pedido = s_pedido;
    q.a.sit = bt_viva_sit();
    if (bt_viva_ler(i, q.a.bda, q.nome, sizeof q.nome, &rssi, &fl)) { q.a.total = n; q.a.i = i; q.a.rssi = rssi; q.a.flags = fl; }
    enviar(FIO_BTAP, &q, sizeof q.a + strlen(q.nome) + 1);
}

static void tarefa(void *x)
{
    const uart_config_t c = {.baud_rate = FIO_BAUD, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE,
                             .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, .source_clk = UART_SCLK_APB};
    ESP_ERROR_CHECK(uart_driver_install(PORTA, 8192, 1024, 0, NULL, ESP_INTR_FLAG_IRAM));
    ESP_ERROR_CHECK(uart_param_config(PORTA, &c));
    ESP_ERROR_CHECK(uart_set_pin(PORTA, PINO_TX, PINO_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    gpio_pullup_en(PINO_RX);
    uart_set_rx_full_threshold(PORTA, 60);
    uart_set_rx_timeout(PORTA, 2);
    static uint8_t b[512];
    static char radio[48], musica[96];
    int64_t t_est = 0, t_nome = 0, t_viu = 0, t_bt = 0;
    uint16_t ultimo = 0;
    bool vale = false;
    while (true) {
        size_t ha = 0;
        uart_get_buffered_data_len(PORTA, &ha);
        int n = uart_read_bytes(PORTA, b, ha > sizeof b ? sizeof b : ha ? ha : 1, pdMS_TO_TICKS(2));
        int64_t a = esp_timer_get_time();
        for (int i = 0; i < n; i++) {
            if (!fio_byte(&s_f, b[i])) continue;
            t_viu = a;
            if (s_f.tipo == FIO_SOM && s_f.tam == FIO_MAX) {
                uint16_t q = s_f.d[0] | s_f.d[1] << 8;
                if (vale && (uint16_t)(q - ultimo) != 1) s_perdidos++;
                ultimo = q;
                vale = true;
                s_blocos++;
                if (s_e - s_l + FIO_FR <= N) {
                    uint32_t e = s_e;
                    for (int k = 0; k < FIO_FR; k++) {
                        uint32_t w;
                        memcpy(&w, s_f.d + 2 + k * 4, 4);
                        s_pcm[(e + k) % N] = w;
                    }
                    s_e = e + FIO_FR;
                }
            } else if (s_f.tipo == FIO_TEXTO && s_f.tam > 2) {
                s_f.d[s_f.tam - 1] = 0;
                const char *r = (char *)s_f.d + 1, *m = r + strlen(r) + 1;
                if (m >= (char *)s_f.d + s_f.tam) m = "";
                g_sit = s_f.d[0];
                if (strncmp(r, radio, sizeof radio - 1) || strncmp(m, musica, sizeof musica - 1)) {
                    snprintf(radio, sizeof radio, "%s", r);
                    snprintf(musica, sizeof musica, "%s", m);
                    ESP_LOGI(TAG, "%s | %s", radio, musica);
                    bt_titulos(radio, musica);
                }
            } else if (s_f.tipo == FIO_BT) bt_ordem(a);
            else if (s_f.tipo == FIO_NOVO || s_f.tipo == FIO_PARTE) novo();
            else if (s_f.tipo == FIO_REINICIAR && s_osit == 1) esp_restart();
        }
        if (a - t_viu > 3000000) { g_sit = SIT_SEM_WIFI; vale = false; }
        g_wifi = t_viu && a - t_viu < 3000000;   // aqui quer dizer: a telinha está ligada
        if (a - t_est > 4000) {
            t_est = a;
            fio_estado_t s = {.versao = 1, .flags = (bt_ligado() ? 1 : 0) | (g_tocando ? 2 : 0) | (vale ? 4 : 0), .ultimo = ultimo,
                              .livres = (N - (s_e - s_l)) / FIO_FR, .prox = s_prox, .ant = s_ant, .erros = s_f.erros};
            enviar(FIO_ESTADO, &s, sizeof s);
        }
        if (a < s_bt_ate && a - t_bt > 60000) { t_bt = a; bt_mostrar(); }
        if (a - t_nome > 1000000) {
            t_nome = a;
            char nome[40];
            nvs_txt_ler("bt_atual", nome, sizeof nome);
            enviar(FIO_NOME, nome, strlen(nome) + 1);
            enviar(FIO_VERSAO, VERSAO_P, sizeof VERSAO_P);
        }
    }
}

// ---- consola pelo cabo USB (115200): aparelho NOME | bt NÚMERO | esquecer | avrcp
static void linha(char *l)
{
    char *v = strchr(l, ' ');
    if (v) *v++ = 0; else v = l + strlen(l);
    if (!strcasecmp(l, "aparelho")) {
        bt_mudar_aparelho(v);
        printf("OK: a reiniciar para procurar %s\n", *v ? v : "o radio Pioneer");
        vTaskDelay(pdMS_TO_TICKS(500));
        esp_restart();
    } else if (!strcasecmp(l, "bt")) printf(bt_escolher(atoi(v)) ? "OK\n" : "ERRO: use o numero que aparece em \"visto\"\n");
    else if (!strcasecmp(l, "esquecer")) { bt_esquecer(); g_cfg.tem_bda = false; cfg_guardar(); nvs_txt_gravar("bt_atual", ""); printf("OK: esquecido\n"); }
    else if (!strcasecmp(l, "avrcp")) printf("[%s]\n", bt_pedidos());
    else printf("Comandos: aparelho NOME (vazio = Pioneer) | bt NUMERO | esquecer | avrcp\n");
}
static void consola(void *x)
{
    static char b[100];
    size_t n = 0;
    uint8_t c;
    uart_driver_install(UART_NUM_0, 256, 0, 0, NULL, 0);
    while (true) {
        if (uart_read_bytes(UART_NUM_0, &c, 1, pdMS_TO_TICKS(1500)) == 1 && c != '\r' && c != '\n') { if (c >= 32 && n < sizeof b - 1) b[n++] = c; }
        else if (n) { b[n] = 0; n = 0; linha(b); }
    }
}

void app_main(void)
{
    if (nvs_flash_init() != ESP_OK) { nvs_flash_erase(); nvs_flash_init(); }
    nvs_handle_t h;
    if (nvs_open("radio", NVS_READONLY, &h) == ESP_OK) {
        size_t n = sizeof g_cfg;
        if (nvs_get_blob(h, "cfg", &g_cfg, &n) != ESP_OK || n != sizeof g_cfg) memset(&g_cfg, 0, sizeof g_cfg);
        nvs_close(h);
    }
    ESP_LOGI(TAG, "plaquinha do Pioneer " VERSAO_P ": fios nos pinos %d (entra) e %d (sai)", PINO_RX, PINO_TX);
    gpio_config_t g = {.pin_bit_mask = 1ULL << BOTAO, .mode = GPIO_MODE_INPUT, .pull_up_en = 1};
    gpio_config(&g);
    s_pcm = malloc(N * 4);
    if (!s_pcm) abort();
    xTaskCreatePinnedToCore(tarefa, "fio", 5120, NULL, 20, NULL, 1);
    xTaskCreate(consola, "consola", 3072, NULL, 3, NULL);
    bt_iniciar();
    int premido = 0, k = 0;
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(100));
        if (!gpio_get_level(BOTAO)) { if (++premido == 30) { ESP_LOGW(TAG, "a esquecer o aparelho Bluetooth"); bt_mudar_aparelho(""); esp_restart(); } }
        else { if (premido >= 1 && premido < 10) radio_mudar(1); premido = 0; }
        conferir();
        if (k == 100) esp_ota_mark_app_valid_cancel_rollback();   // 10 s a funcionar: este programa fica
        if (++k % 50) continue;
        ESP_LOGI(TAG, "telinha %s | rádio do caminhão %s%s | reserva %u%%, blocos %lu, perdidos %lu, estragados %lu, falhas de som %lu | memória %u (mín. %u)",
                 g_wifi ? "ok" : "NÃO", bt_ligado() ? "ligado" : "NÃO", g_tocando ? ", som a sair" : "", (unsigned)((s_e - s_l) * 100 / N),
                 (unsigned long)s_blocos, (unsigned long)s_perdidos, (unsigned long)s_f.erros, (unsigned long)s_vazios,
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
    }
}
