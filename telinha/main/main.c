// RadioNet na telinha JC3248W535C: web rádio com tela de toque e alto-falante.
// As rádios vêm da mesma lista do app WebRádio (Firebase).
#include "comum.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "driver/gpio.h"
#include "esp_bsp.h"
#include "display.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

#define TAG "principal"
#define BOTAO GPIO_NUM_0   // botão BOOT

cfg_t g_cfg;
volatile bool g_wifi;

void cfg_guardar(void)
{
    nvs_handle_t h;
    if (nvs_open("radio", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "cfg", &g_cfg, sizeof g_cfg);
    nvs_commit(h);
    nvs_close(h);
}

int num_ler(const char *k, int p)
{
    nvs_handle_t h;
    int32_t v = p;
    if (nvs_open("radio", NVS_READONLY, &h) != ESP_OK) return p;
    if (nvs_get_i32(h, k, &v) != ESP_OK) v = p;
    nvs_close(h);
    return v;
}

void num_gravar(const char *k, int v)
{
    nvs_handle_t h;
    if (nvs_open("radio", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_i32(h, k, v);
    nvs_commit(h);
    nvs_close(h);
}

void pedir_config(void) { num_gravar("pedir", 1); esp_restart(); }
void ui_girar(int r) { bsp_display_rotate((lv_disp_rot_t)(r & 3)); }
void ui_brilho(int v) { bsp_display_brightness_set(v < 10 ? 10 : v); }

int wifi_sinal(void)
{
    int r = 0;
    if (!g_wifi || esp_wifi_sta_get_rssi(&r) != ESP_OK) return 0;
    return r > -62 ? 3 : r > -75 ? 2 : 1;
}

void fuso_por(int i)
{
    static const char *const f[] = {"WET0WEST,M3.5.0/1,M10.5.0", "CET-1CEST,M3.5.0,M10.5.0/3", "<-03>3"};
    setenv("TZ", f[i >= 0 && i < 3 ? i : 0], 1);
    tzset();
}

bool hora_ler(int *h, int *m, int *ds, int *d, int *me)
{
    time_t t = time(NULL);
    struct tm x;
    if (t < 1700000000) return false;
    localtime_r(&t, &x);
    *h = x.tm_hour; *m = x.tm_min; *ds = x.tm_wday; *d = x.tm_mday; *me = x.tm_mon;
    return true;
}

static void ev(void *a, esp_event_base_t b, int32_t id, void *d)
{
    if (b == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "Wi-Fi \"%s\" desligado (motivo %d)", g_cfg.ssid, ((wifi_event_sta_disconnected_t *)d)->reason);
        g_wifi = false;
    } else if (b == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ESP_LOGI(TAG, "Wi-Fi ligado a \"%s\"", g_cfg.ssid);
        g_wifi = true;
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
    lista_iniciar();
    bool config = !g_cfg.ssid[0];
    if (num_ler("pedir", 0)) { config = true; num_gravar("pedir", 0); }
    ESP_LOGI(TAG, "RadioNet telinha " VERSAO ", arranque %d, modo %s, PSRAM livre %u", esp_reset_reason(),
             config ? "configuração" : "rádio", (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    gpio_config_t g = {.pin_bit_mask = 1ULL << BOTAO, .mode = GPIO_MODE_INPUT, .pull_up_en = 1};
    gpio_config(&g);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    fuso_por(num_ler("fuso", 0));
    if (!config) { busca_iniciar(); radio_iniciar(); }   // antes da tela, que lhes pergunta o estado

    bsp_display_cfg_t c = {
        .lvgl_port_cfg = {.task_priority = 4, .task_stack = 8192, .task_affinity = 1, .task_max_sleep_ms = 30, .timer_period_ms = 5},
        .buffer_size = EXAMPLE_LCD_QSPI_H_RES * EXAMPLE_LCD_QSPI_V_RES,
        .rotate = (lv_disp_rot_t)(num_ler("girar", 0) & 3),
    };
    if (!bsp_display_start_with_config(&c)) ESP_LOGE(TAG, "a tela não respondeu");
    else {
        bsp_display_lock(0);
        if (config) ui_config(); else ui_iniciar();
        bsp_display_unlock();
        vTaskDelay(pdMS_TO_TICKS(150));   // a luz só acende com a tela já desenhada
        ui_brilho(num_ler("brilho", 80));
    }

    esp_netif_create_default_wifi_sta();
    if (config) esp_netif_create_default_wifi_ap();
    wifi_init_config_t w = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&w));
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (config) config_web_iniciar();
    else {
        esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, ev, NULL);
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, ev, NULL);
        wifi_config_t s = {0};
        memcpy(s.sta.ssid, g_cfg.ssid, strnlen(g_cfg.ssid, 32));
        memcpy(s.sta.password, g_cfg.senha, strnlen(g_cfg.senha, 64));
        s.sta.threshold.authmode = g_cfg.senha[0] ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;
        s.sta.pmf_cfg.capable = true;
        esp_wifi_set_mode(WIFI_MODE_STA);
        esp_wifi_set_config(WIFI_IF_STA, &s);
        ESP_ERROR_CHECK(esp_wifi_start());
        esp_wifi_set_ps(WIFI_PS_NONE);
        esp_wifi_connect();
        esp_sntp_config_t sn = ESP_NETIF_SNTP_DEFAULT_CONFIG_MULTIPLE(2, ESP_SNTP_SERVER_LIST("pool.ntp.org", "time.google.com"));
        esp_netif_sntp_init(&sn);   // acerta a hora quando houver internet
    }

    if (!config) atualizar_iniciar();
    int premido = 0, dec = 0, seg = 0, tent = 0, viva = 0;
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(100));
        // BOOT: toque curto = próxima rádio; 3 s = configuração
        if (!gpio_get_level(BOTAO)) { if (++premido >= 30) pedir_config(); }
        else { if (premido >= 1 && premido < 10 && !config) radio_mudar(1); premido = 0; }
        if (viva < 100 && ++viva == 100) esp_ota_mark_app_valid_cancel_rollback();   // 10 s a funcionar: este programa fica
        if (++dec < 10 || config) continue;
        dec = 0;
        if (g_wifi) tent = 0;
        else if (++tent >= 8) { tent = 0; esp_wifi_connect(); }
        if (++seg % 5 == 0) {
            radio_t r;
            radio_estado(&r);
            char l[120];
            lig_diz(l, sizeof l);
            ESP_LOGI(TAG, "plaquinha: %s", l);
            ESP_LOGI(TAG, "Wi-Fi %s | rádio %d/%d %s | estado %d %s %d Hz %d can. | reserva %d%%, %lu cortes, %lu quedas | memória %u (mín. %u), PSRAM %u",
                     g_wifi ? "ok" : "NÃO", r.n ? r.idx + 1 : 0, r.n, r.nome, r.est, r.formato, r.hz, r.canais, r.reserva,
                     (unsigned long)r.cortes, (unsigned long)r.quedas,
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
        }
    }
}
