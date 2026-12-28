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

void reiniciar_sem_dedo(void) { bsp_display_brightness_set(0); vTaskDelay(pdMS_TO_TICKS(1500)); esp_restart(); }
void pedir_config(void) { num_gravar("pedir", 1); reiniciar_sem_dedo(); }
void ui_girar(int r) { bsp_display_rotate((lv_disp_rot_t)(r & 3)); }
void ui_prender(bool sim) { if (sim) bsp_display_lock(0); else bsp_display_unlock(); }
void ui_brilho(int v) { bsp_display_brightness_set(v < 10 ? 10 : v); }

int wifi_sinal(void)
{
    int r = 0;
    if (!g_wifi || esp_wifi_sta_get_rssi(&r) != ESP_OK) return 0;
    return r > -62 ? 3 : r > -75 ? 2 : 1;
}

static volatile int s_motivo, s_redes = -1;   // motivo da última falha; redes à vista
static volatile int s_sinal, s_canal;         // do hotspot, na última procura; sinal 0 = não visto
static volatile bool s_a_ligar;               // à espera da resposta do hotspot
static volatile int s_falhas;
int wifi_falhas(void) { return s_falhas; }

int wifi_motivo(void) { return s_motivo; }

static unsigned livre_kb(void) { return heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA) / 1024; }

// Cabe em duas linhas da tela (cerca de 50 letras). O número vai sempre, para se saber o caso exato.
bool wifi_diz(char *o, size_t n)
{
    int m = s_motivo;
    if (!g_cfg.ssid[0]) { snprintf(o, n, "Escolha a rede em Ajustes > Wi-Fi."); return true; }
    switch (m) {
    case 0:
        snprintf(o, n, "Ligando ao Wi-Fi \"%s\"...", g_cfg.ssid);
        return false;
    case -1:
        snprintf(o, n, "Ligou, mas o hotspot não deu endereço (IP).");
        break;
    case WIFI_REASON_NO_AP_FOUND:
        if (s_redes < 0) snprintf(o, n, "[201] Não acho \"%s\".", g_cfg.ssid);
        else snprintf(o, n, "[201] Vejo %d rede%s, mas não \"%s\".", s_redes, s_redes == 1 ? "" : "s", g_cfg.ssid);
        break;
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT: case WIFI_REASON_MIC_FAILURE:
    case WIFI_REASON_AUTH_FAIL: case WIFI_REASON_HANDSHAKE_TIMEOUT:
        snprintf(o, n, "[%d] O hotspot não aceitou a senha (%d letras).", m, (int)strlen(g_cfg.senha));
        break;
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY: case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
        if (!g_cfg.senha[0]) snprintf(o, n, "[%d] Falta a senha do Wi-Fi.", m);
        else snprintf(o, n, "[%d] Ponha o hotspot em WPA2.", m);
        break;
    case WIFI_REASON_AUTH_EXPIRE:
        goto fraco;
    case WIFI_REASON_ASSOC_TOOMANY:
        snprintf(o, n, "[5] O hotspot está cheio de aparelhos.");
        break;
    default:
    fraco:
        if (!s_sinal) snprintf(o, n, "[%d] O hotspot foi visto, mas não respondeu.", m);
        else snprintf(o, n, "[%d] Não responde. Sinal %d, canal %d, memória %u kB.", m, s_sinal, s_canal, livre_kb());
    }
    return true;
}

// Vê que redes há e com que força chega a nossa.
static void procurar(void)
{
    uint16_t n = 0, k = 20;
    if (esp_wifi_scan_start(NULL, true) != ESP_OK) return;
    esp_wifi_scan_get_ap_num(&n);
    wifi_ap_record_t *v = heap_caps_calloc(k, sizeof *v, MALLOC_CAP_SPIRAM);
    int sinal = 0, canal = 0;
    if (v && esp_wifi_scan_get_ap_records(&k, v) == ESP_OK) {
        for (int i = 0; i < k; i++)
            if (!strcmp((char *)v[i].ssid, g_cfg.ssid) && (!sinal || v[i].rssi > sinal)) { sinal = v[i].rssi; canal = v[i].primary; }
    } else esp_wifi_clear_ap_list();
    free(v);
    s_redes = n; s_sinal = sinal; s_canal = canal;
    ESP_LOGI(TAG, "procura: %d redes; \"%s\" sinal %d canal %d", n, g_cfg.ssid, sinal, canal);
}

static void wifi_ligar(void) { if (!g_cfg.ssid[0]) return; s_a_ligar = true; if (esp_wifi_connect() != ESP_OK) s_a_ligar = false; }

static void por_rede(void)
{
    wifi_config_t s = {0};
    memcpy(s.sta.ssid, g_cfg.ssid, strnlen(g_cfg.ssid, 32));
    memcpy(s.sta.password, g_cfg.senha, strnlen(g_cfg.senha, 64));
    s.sta.threshold.authmode = g_cfg.senha[0] ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;
    s.sta.pmf_cfg.capable = true;
    s.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;          // o sinal mais forte, não o primeiro que aparece
    s.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    esp_wifi_set_config(WIFI_IF_STA, &s);
}
void wifi_parar(void)
{
    esp_wifi_disconnect();
    vTaskDelay(pdMS_TO_TICKS(400));   // o aviso de que desligou chega entretanto
    s_a_ligar = false;
}
void wifi_aplicar(void)
{
    wifi_parar();
    g_wifi = false;
    s_motivo = 0;
    s_falhas = 0;
    por_rede();
    wifi_ligar();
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
        int m = ((wifi_event_sta_disconnected_t *)d)->reason;
        ESP_LOGW(TAG, "Wi-Fi \"%s\" desligado (motivo %d)", g_cfg.ssid, m);
        if (m != WIFI_REASON_ASSOC_LEAVE) { s_motivo = m; s_falhas++; }   // 8: fomos nós que desistimos
        s_a_ligar = false;
        g_wifi = false;
    } else if (b == WIFI_EVENT && id == WIFI_EVENT_STA_CONNECTED) {
        ESP_LOGI(TAG, "Wi-Fi aceite, canal %d; à espera do endereço", ((wifi_event_sta_connected_t *)d)->channel);
        s_motivo = -1;
    } else if (b == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ESP_LOGI(TAG, "Wi-Fi ligado a \"%s\"", g_cfg.ssid);
        s_a_ligar = false;
        s_motivo = 0;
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
    bool config = false;                  // sem Wi-Fi guardado, a tela abre logo na escolha da rede
    if (num_ler("pedir", 0)) { config = true; num_gravar("pedir", 0); }
    ESP_LOGI(TAG, "RadioNet telinha " VERSAO ", arranque %d, modo %s, PSRAM livre %u", esp_reset_reason(),
             config ? "configuração" : "rádio", (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    gpio_config_t g = {.pin_bit_mask = 1ULL << BOTAO, .mode = GPIO_MODE_INPUT, .pull_up_en = 1};
    gpio_config(&g);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    fuso_por(num_ler("fuso", 0));
    if (!config) { busca_iniciar(); radio_iniciar(); controle_iniciar(); }   // antes da tela, que lhes pergunta o estado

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

    ESP_LOGI(TAG, "memória interna antes do Wi-Fi: %u (maior bloco %u)", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA));
    esp_netif_create_default_wifi_sta();
    if (config) esp_netif_create_default_wifi_ap();
    wifi_init_config_t w = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&w));
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    esp_wifi_set_country_code("PT", true);   // Europa: procura a sério também nos canais 12 e 13
    if (config) config_web_iniciar();
    else {
        esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, ev, NULL);
        esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, ev, NULL);
        esp_wifi_set_mode(WIFI_MODE_STA);
        por_rede();
        ESP_ERROR_CHECK(esp_wifi_start());
        esp_wifi_set_ps(WIFI_PS_NONE);
        wifi_ligar();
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
        if (!config) { redes_passo(); controle_passo(); }
        if (viva < 100 && ++viva == 100) esp_ota_mark_app_valid_cancel_rollback();   // 10 s a funcionar: este programa fica
        if (++dec < 10 || config) continue;
        dec = 0;
        if (g_wifi || !g_cfg.ssid[0]) tent = 0;
        else if (s_a_ligar) {                                 // não interromper uma ligação a meio
            if (++tent >= 25) { tent = 0; s_a_ligar = false; esp_wifi_disconnect(); }
        } else if (++tent >= 3) {
            tent = 0;
            procurar();
            wifi_ligar();
        }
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
