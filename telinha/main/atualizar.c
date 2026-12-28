// Programa novo pela internet. Um minuto e meio depois de haver Wi-Fi, e de 6 em 6 horas, lê o arquivo versoes.txt no GitHub;
// se houver versão nova, baixa-a com a rádio a tocar e ela entra quando a telinha voltar a ligar.
// O da plaquinha do Bluetooth é baixado aqui e mandado pelos fios.
#include "comum.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define TAG "atualizar"
#ifndef ATUALIZAR_DE
#define ATUALIZAR_DE "https://raw.githubusercontent.com/tecsattv-gif/radionet/main/atualizacao/"
#endif
#ifndef PRIMEIRA_S
#define PRIMEIRA_S 90
#endif
#define PLAQ_MAX 0x180000

typedef enum { A_NADA, A_VER, A_BAIXA, A_BAIXA_P, A_MANDA_P, A_EM_DIA, A_FALHOU } sit_t;
static volatile sit_t s_sit;
static volatile int s_pct;
static volatile bool s_ja, s_pronta, s_pronta_p;
static char s_nova[12], s_nova_p[12];
static char s_porque[40];          // o que falhou, para se ler em Ajustes

static int valor(const char *v)
{
    int a = 0, b = 0, c = 0;
    return sscanf(v, "%d.%d.%d", &a, &b, &c) == 3 ? a * 1000000 + b * 1000 + c : 0;
}

static esp_http_client_handle_t abrir(const char *nome, int de, int *tam)   // de > 0: continua a partir desse byte
{
    static char url[200];
    snprintf(url, sizeof url, ATUALIZAR_DE "%s", nome);
    esp_http_client_config_t c = {.url = url, .timeout_ms = 15000, .buffer_size = 4096, .user_agent = "RadioNet/" VERSAO};
    if (!strncmp(url, "https", 5)) c.crt_bundle_attach = esp_crt_bundle_attach;
    esp_http_client_handle_t h = esp_http_client_init(&c);
    if (!h) return NULL;
    if (de) {
        char r[32];
        snprintf(r, sizeof r, "bytes=%d-", de);
        esp_http_client_set_header(h, "Range", r);
    }
    if (esp_http_client_open(h, 0) == ESP_OK) {
        *tam = esp_http_client_fetch_headers(h);
        int st = esp_http_client_get_status_code(h);
        if (st == (de ? 206 : 200)) return h;
        snprintf(s_porque, sizeof s_porque, st > 0 ? "resposta %d" : "sem resposta", st);
        ESP_LOGW(TAG, "%s: resposta %d", nome, st);
    } else { ESP_LOGW(TAG, "sem ligação para %s", nome); strcpy(s_porque, "sem ligação"); }
    esp_http_client_cleanup(h);
    return NULL;
}

static bool versoes(char *tela, char *plaq)
{
    char b[200];
    int n = 0, r, t;
    tela[0] = plaq[0] = 0;
    esp_http_client_handle_t h = abrir("versoes.txt", 0, &t);
    if (!h) return false;
    while (n < (int)sizeof b - 1 && (r = esp_http_client_read(h, b + n, sizeof b - 1 - n)) > 0) n += r;
    b[n] = 0;
    esp_http_client_cleanup(h);
    char *p = strstr(b, NOME_NOVO " ");
    if (p) sscanf(p, NOME_NOVO " %11s", tela);
    p = strstr(b, "plaquinha ");
    if (p) sscanf(p, "plaquinha %11s", plaq);
    if (valor(tela) > 0) return true;
    strcpy(s_porque, n ? "versão ilegível" : "versão vazia");
    return false;
}

// a versão verdadeira está dentro do arquivo: o GitHub pode ainda entregar o anterior
static bool versao_certa(const uint8_t *d, size_t n, const char *v)
{
    esp_app_desc_t a;
    size_t p = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t);
    if (n < p + sizeof a) return false;
    memcpy(&a, d + p, sizeof a);
    return a.magic_word == ESP_APP_DESC_MAGIC_WORD && !strncmp(a.version, v, sizeof a.version);
}

static bool baixar_tela(const char *v)
{
    int tam = 0, feito = 0;
    const esp_partition_t *p = esp_ota_get_next_update_partition(NULL);
    esp_http_client_handle_t h = p ? abrir(NOME_NOVO ".bin", 0, &tam) : NULL;
    if (!h) return false;
    uint8_t *b = heap_caps_malloc(4096, MALLOC_CAP_SPIRAM);
    esp_ota_handle_t o = 0;
    bool ok = b && tam > 100000 && tam <= (int)p->size, aberta = false;
    int quedas = 0;
    if (!ok) strcpy(s_porque, "tamanho errado");
    while (ok && feito < tam) {
        int n = 0, r;
        while (h && n < 4096 && (r = esp_http_client_read(h, (char *)b + n, 4096 - n)) > 0) n += r;
        if (n < 4096 && feito + n != tam) {   // caiu: continua no byte onde ia
            snprintf(s_porque, sizeof s_porque, "caiu nos %d%%", s_pct);
            esp_http_client_cleanup(h);
            h = NULL;
            if (++quedas > 8 || busca_pendente()) { ok = false; break; }
            vTaskDelay(pdMS_TO_TICKS(3000));
            int resto;
            h = abrir(NOME_NOVO ".bin", feito, &resto);
            if (h && resto != tam - feito) { esp_http_client_cleanup(h); h = NULL; }
            ESP_LOGW(TAG, "caiu aos %d bytes, %s", feito, h ? "continua" : "ainda não deu");
            continue;
        }
        if (!feito) {
            ok = versao_certa(b, n, v) && !strcmp(((const esp_app_desc_t *)(b + sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t)))->project_name, esp_app_get_description()->project_name);
            if (!ok) strcpy(s_porque, "ainda o arquivo antigo");
            else if (esp_ota_begin(p, OTA_WITH_SEQUENTIAL_WRITES, &o) != ESP_OK) { ok = false; strcpy(s_porque, "erro ao gravar"); }
            aberta = ok;
            if (!ok) break;
        }
        ok = esp_ota_write(o, b, n) == ESP_OK;
        if (!ok) strcpy(s_porque, "erro ao gravar");
        else if (busca_pendente()) { ok = false; strcpy(s_porque, "parou para a busca"); }
        feito += n;
        s_pct = (int64_t)feito * 100 / tam;
        vTaskDelay(pdMS_TO_TICKS(40));   // gravar a flash trava tudo por instantes: dá tempo ao som
    }
    free(b);
    if (h) esp_http_client_cleanup(h);
    if (aberta && !ok) esp_ota_abort(o);
    if (ok && !(ok = esp_ota_end(o) == ESP_OK && esp_ota_set_boot_partition(p) == ESP_OK)) strcpy(s_porque, "arquivo estragado");   // confere o SHA-256
    ESP_LOGI(TAG, "telinha %s: %s (%d de %d bytes)", v, ok ? "pronta" : "não deu", feito, tam);
    return ok;
}

static bool baixar_plaq(const char *v)
{
    int tam = 0, n = 0, r;
    esp_http_client_handle_t h = abrir("plaquinha.bin", 0, &tam);
    if (!h) return false;
    uint8_t *b = tam > 100000 && tam <= PLAQ_MAX ? heap_caps_malloc(tam, MALLOC_CAP_SPIRAM) : NULL;
    while (b && n < tam && !busca_pendente() && (r = esp_http_client_read(h, (char *)b + n, tam - n > 8192 ? 8192 : tam - n)) > 0) { n += r; s_pct = (int64_t)n * 100 / tam; }
    esp_http_client_cleanup(h);
    bool ok = b && n == tam && versao_certa(b, n, v);
    strcpy(s_porque, ok ? "fios da plaquinha" : "plaquinha não baixou");
    if (ok) { s_pct = 0; s_sit = A_MANDA_P; ok = lig_atualizar(b, n, &s_pct); }
    free(b);
    ESP_LOGI(TAG, "plaquinha %s: %s", v, ok ? "pronta" : "não deu");
    return ok;
}

static bool recusada(const char *v)   // esta versão já arrancou mal uma vez
{
    const esp_partition_t *p = esp_ota_get_last_invalid_partition();
    esp_app_desc_t a;
    return p && esp_ota_get_partition_description(p, &a) == ESP_OK && !strncmp(a.version, v, sizeof a.version);
}

static bool verificar(bool a_mao)
{
    char t[12], p[12];
    s_pct = 0;
    s_sit = A_VER;
    if (!versoes(t, p)) { s_sit = A_FALHOU; return false; }
    ESP_LOGI(TAG, "no GitHub: telinha %s, plaquinha %s. Aqui: %s e %s", t, p, VERSAO, lig_versao()[0] ? lig_versao() : "?");
    bool ok = true;
    // a plaquinha primeiro: se a telinha reiniciar, ela já está pronta
    if (lig_versao()[0] && valor(p) > valor(lig_versao()) && !(s_pronta_p && !strcmp(p, s_nova_p))) {
        s_sit = A_BAIXA_P;
        strcpy(s_nova_p, p);
        if (baixar_plaq(p)) s_pronta_p = true; else ok = false;
    }
    if (ok && valor(t) > valor(VERSAO) && !(s_pronta && !strcmp(t, s_nova)) && (a_mao || !recusada(t))) {
        s_pct = 0;
        s_sit = A_BAIXA;
        strcpy(s_nova, t);
        if (baixar_tela(t)) s_pronta = true; else ok = false;
    }
    s_sit = ok ? A_EM_DIA : A_FALHOU;
    return ok;
}

static void tarefa(void *x)
{
    int falta = PRIMEIRA_S * 10;
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(100));
        if (busca_pendente()) { busca_fazer(); continue; }
        if (!g_wifi) { if (s_ja) { s_ja = false; s_sit = A_FALHOU; strcpy(s_porque, "sem Wi-Fi"); } continue; }
        falta--;
        if (nuvem_na_hora()) { nuvem_fazer(); continue; }
        if (falta > 0 && !s_ja) continue;
        bool m = s_ja;
        s_ja = false;
        falta = (verificar(m) ? 6 * 3600 : 600) * 10;
        ESP_LOGI(TAG, "pilha livre: %u", (unsigned)uxTaskGetStackHighWaterMark(NULL));
    }
}

void atualizar_iniciar(void) { nuvem_pedir(30); xTaskCreatePinnedToCore(tarefa, "servico", 8192, NULL, 3, NULL, 0); }
void atualizar_ja(void) { s_ja = true; }
bool atualizar_pronta(void) { return (s_pronta || s_pronta_p) && s_sit != A_BAIXA && s_sit != A_BAIXA_P && s_sit != A_MANDA_P; }
void atualizar_reiniciar(void) { if (s_pronta_p) lig_reiniciar(); reiniciar_sem_dedo(); }

bool atualizar_diz(char *o, size_t n)
{
    if (s_sit == A_VER) snprintf(o, n, "Procurando versão nova...");
    else if (s_sit == A_BAIXA) snprintf(o, n, "Baixando a %s: %d%%", s_nova, s_pct);
    else if (s_sit == A_BAIXA_P) snprintf(o, n, "Baixando para a ESP32: %d%%", s_pct);
    else if (s_sit == A_MANDA_P) snprintf(o, n, "Passando à ESP32: %d%%", s_pct);
    else if (atualizar_pronta()) snprintf(o, n, "Nova %s pronta: reinicie", s_pronta ? s_nova : s_nova_p);
    else if (s_sit == A_EM_DIA) snprintf(o, n, "Atualização: em dia");
    else if (s_sit == A_FALHOU) snprintf(o, n, "Não atualizou: %s", s_porque);
    else o[0] = 0;
    return s_sit == A_VER || s_sit == A_BAIXA || s_sit == A_BAIXA_P || s_sit == A_MANDA_P || atualizar_pronta();
}
