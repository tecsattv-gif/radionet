// Procurar redes Wi-Fi e mudar de rede sem sair da rádio. O trabalho é feito na tarefa principal (redes_passo).
#include "comum.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "nvs.h"

#define TAG "redes"
#define N_REDES 20
#define N_GUARD 5
static EXT_RAM_BSS_ATTR rede_t s_r[2][N_REDES];   // enche-se uma enquanto a tela lê a outra
static int s_n[2];
static volatile int s_q;
static volatile unsigned s_v = 1;
static volatile int s_sit;
static volatile bool s_pede, s_muda, s_teste;
static cfg_t s_nova, s_antiga;
static int s_passos;
static char s_porque[110];

// redes que já deram internet, da mais recente para a mais antiga
typedef struct { cfg_t r[N_GUARD]; } guard_t;
static EXT_RAM_BSS_ATTR guard_t s_g;
static bool s_lidas;
static void ler(void)
{
    if (s_lidas) return;
    s_lidas = true;
    nvs_handle_t h;
    size_t n = sizeof s_g;
    if (nvs_open("radio", NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_blob(h, "redes", &s_g, &n) != ESP_OK || n != sizeof s_g) memset(&s_g, 0, sizeof s_g);
    nvs_close(h);
}
static int qual(const char *ssid)
{
    ler();
    for (int i = 0; i < N_GUARD; i++) if (s_g.r[i].ssid[0] && !strcmp(s_g.r[i].ssid, ssid)) return i;
    return -1;
}
static void mexer(const cfg_t *c, bool fica)   // põe à cabeça, ou tira
{
    int i = qual(c->ssid);
    if (fica && i == 0 && !strcmp(s_g.r[0].senha, c->senha)) return;
    if (!fica && i < 0) return;
    if (fica) {
        if (i < 0) i = N_GUARD - 1;
        memmove(s_g.r + 1, s_g.r, i * sizeof s_g.r[0]);
        s_g.r[0] = *c;
    } else {
        memmove(s_g.r + i, s_g.r + i + 1, (N_GUARD - 1 - i) * sizeof s_g.r[0]);
        memset(s_g.r + N_GUARD - 1, 0, sizeof s_g.r[0]);
    }
    nvs_handle_t h;
    if (nvs_open("radio", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "redes", &s_g, sizeof s_g);
    nvs_commit(h);
    nvs_close(h);
}

int redes_estado(unsigned *v, int *sit) { *v = s_v; *sit = s_sit; return s_n[s_q]; }
bool redes_ler(int i, rede_t *r)
{
    int q = s_q;
    if (i < 0 || i >= s_n[q]) return false;
    *r = s_r[q][i];
    if (g_wifi && !s_teste && !strcmp(r->ssid, g_cfg.ssid)) r->flags |= REDE_ATUAL;
    return true;
}
void redes_diz(char *o, size_t n)
{
    if (s_sit == RD_FALHOU) snprintf(o, n, "%s", s_porque);
    else snprintf(o, n, "%s", s_sit == RD_LIGAR ? s_nova.ssid : g_cfg.ssid);
}
void redes_procurar(void)
{
    if (s_muda || s_teste) return;
    s_sit = RD_PROCURA;
    s_pede = true;
    s_v++;
}
void redes_ligar(const char *ssid, const char *senha)
{
    if (s_muda || s_teste) return;
    memset(&s_nova, 0, sizeof s_nova);
    snprintf(s_nova.ssid, sizeof s_nova.ssid, "%s", ssid);
    int i = senha ? -1 : qual(ssid);
    snprintf(s_nova.senha, sizeof s_nova.senha, "%s", senha ? senha : i >= 0 ? s_g.r[i].senha : "");
    s_sit = RD_LIGAR;
    s_muda = true;
    s_v++;
}

static void procurar(void)
{
    if (!g_wifi) wifi_parar();   // a meio de uma ligação o ESP-IDF recusa a procura
    // com a rádio a tocar, volta ao canal do hotspot entre cada canal
    wifi_scan_config_t c = {.scan_type = WIFI_SCAN_TYPE_ACTIVE, .scan_time.active = {.min = 60, .max = 110}, .home_chan_dwell_time = 120};
    uint16_t k = 30;
    int q = !s_q, n = 0;
    wifi_ap_record_t *v = heap_caps_calloc(k, sizeof *v, MALLOC_CAP_SPIRAM);
    esp_err_t e = v ? esp_wifi_scan_start(&c, true) : ESP_ERR_NO_MEM;
    if (e == ESP_OK) e = esp_wifi_scan_get_ap_records(&k, v);
    if (e == ESP_OK)
        for (int i = 0; i < k && n < N_REDES; i++) {   // já vêm da mais forte para a mais fraca
            const char *s = (char *)v[i].ssid;
            int a = v[i].authmode;
            bool ja = !s[0] || a == WIFI_AUTH_WEP || a == WIFI_AUTH_ENTERPRISE || a == WIFI_AUTH_WPA3_ENTERPRISE || a == WIFI_AUTH_WPA2_WPA3_ENTERPRISE || a == WIFI_AUTH_WPA3_ENT_192;
            for (int j = 0; j < n && !ja; j++) ja = !strcmp(s_r[q][j].ssid, s);
            if (ja) continue;
            rede_t *r = &s_r[q][n++];
            memset(r, 0, sizeof *r);
            snprintf(r->ssid, sizeof r->ssid, "%s", s);
            r->sinal = v[i].rssi;
            r->flags = (a == WIFI_AUTH_OPEN ? REDE_ABERTA : 0) | (qual(s) >= 0 ? REDE_GUARDADA : 0);
        }
    else esp_wifi_clear_ap_list();
    free(v);
    ESP_LOGI(TAG, "procura: %s, %d redes", esp_err_to_name(e), n);
    s_n[q] = n;
    s_q = q;
    if (e == ESP_OK) s_sit = RD_FEITA;
    else { s_sit = RD_FALHOU; snprintf(s_porque, sizeof s_porque, "A procura não deu. Tente outra vez."); }
    s_v++;
}

bool redes_passo(void)
{
    static bool havia;
    if (g_wifi && !s_teste && !havia) mexer(&g_cfg, true);   // a rede posta na página de configuração também conta
    havia = g_wifi;
    if (s_muda) {
        s_antiga = g_cfg;
        g_cfg = s_nova;
        s_passos = 0;
        s_teste = true;
        s_muda = false;
        ESP_LOGI(TAG, "a experimentar \"%s\"", g_cfg.ssid);
        wifi_aplicar();
        return true;
    }
    if (s_teste) {
        if (g_wifi) {
            cfg_guardar();
            mexer(&g_cfg, true);
            s_teste = false;
            s_sit = RD_LIGADA;
            s_v++;
        } else if (wifi_falhas() >= 3 || ++s_passos >= 400) {   // 40 s
            int m = wifi_motivo();
            bool senha = m == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || m == WIFI_REASON_AUTH_FAIL || m == WIFI_REASON_HANDSHAKE_TIMEOUT || m == WIFI_REASON_MIC_FAILURE;
            snprintf(s_porque, sizeof s_porque, s_antiga.ssid[0] ? "[%d] %s. Voltei a %.32s." : "[%d] %s. Tente outra vez.", m, senha ? "Senha errada" : m == -1 ? "Não deu endereço (IP)" : "Não respondeu", s_antiga.ssid);
            if (senha) mexer(&g_cfg, false);   // para a pedir de novo
            g_cfg = s_antiga;
            s_teste = false;
            ESP_LOGW(TAG, "%s", s_porque);
            wifi_aplicar();
            s_sit = RD_FALHOU;
            s_v++;
        }
        return s_teste;
    }
    if (s_pede) { s_pede = false; procurar(); }
    return false;
}
