// Lista de rádios do app WebRádio (Firebase, projeto WebRadio001), guardada na placa.
// A lista é a da sincronização do app: documento listas/{código}.
// Baixa quando o Wi-Fi liga e quando se toca em "Atualizar lista".
#include "comum.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#define TAG "lista"

typedef struct { char nome[LISTA_NOME], url[LISTA_URL]; } est_t;
typedef struct { est_t *v; int n, fora; } junta_t;

static SemaphoreHandle_t s_mx;   // a tela, a rádio e o envio para a nuvem mexem todos na lista
static uint32_t s_fav[FAV_MAX];
static int s_nfav;
static bool s_favso;
static volatile unsigned s_favv;
void lista_iniciar(void)
{
    s_mx = xSemaphoreCreateRecursiveMutex();
    nvs_handle_t h;
    size_t n = sizeof s_fav;
    if (nvs_open("fav", NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_blob(h, "f", s_fav, &n) == ESP_OK) s_nfav = n / sizeof s_fav[0];
    nvs_close(h);
    s_favso = num_ler("favso", 0);
}
static void fechar(void) { xSemaphoreTakeRecursive(s_mx, portMAX_DELAY); }
static void abrir(void) { xSemaphoreGiveRecursive(s_mx); }

static void junta(void *ctx, const char *nome, const char *url)
{
    junta_t *j = ctx;
    char u[LISTA_URL];
    if (!url_tocavel(url, u, sizeof u)) { j->fora++; ESP_LOGW(TAG, "fica de fora (HLS ou endereço grande demais): %s", nome); return; }
    if (j->n >= LISTA_MAX) { j->fora++; return; }
    snprintf(j->v[j->n].nome, LISTA_NOME, "%s", nome[0] ? nome : "Rádio");
    snprintf(j->v[j->n].url, LISTA_URL, "%s", url);   // guarda o original (https incluído)
    j->n++;
}

// ------------------------------------------------------------ favoritas
static uint32_t resumo(const char *u) { uint32_t h = 2166136261u; while (*u) h = (h ^ (uint8_t)*u++) * 16777619u; return h; }
static int fav_onde(uint32_t r) { for (int i = 0; i < s_nfav; i++) if (s_fav[i] == r) return i; return -1; }

bool fav_url(const char *url) { fechar(); bool r = url[0] && fav_onde(resumo(url)) >= 0; abrir(); return r; }
bool fav_e(int i)
{
    char u[LISTA_URL];
    return i >= 0 && lista_ler(i, NULL, 0, u, sizeof u) && fav_url(u);
}
int fav_trocar(int i)
{
    char u[LISTA_URL];
    if (i < 0 || !lista_ler(i, NULL, 0, u, sizeof u)) return -1;
    fechar();
    uint32_t r = resumo(u);
    int o = fav_onde(r), res = -1;
    if (o >= 0) { s_fav[o] = s_fav[--s_nfav]; res = 0; }
    else if (s_nfav < FAV_MAX) { s_fav[s_nfav++] = r; res = 1; }
    if (res >= 0) {
        nvs_handle_t h;
        bool ok = nvs_open("fav", NVS_READWRITE, &h) == ESP_OK;
        if (ok) {
            if (s_nfav) ok = nvs_set_blob(h, "f", s_fav, s_nfav * sizeof s_fav[0]) == ESP_OK;
            else nvs_erase_key(h, "f");
            ok = nvs_commit(h) == ESP_OK && ok;
            nvs_close(h);
        }
        if (!ok) ESP_LOGW(TAG, "as favoritas não ficaram gravadas");
        s_favv++;
    }
    abrir();
    return res;
}
unsigned fav_versao(void) { return s_favv; }
bool fav_so(void) { return s_favso; }
void fav_so_por(bool sim) { if (sim != s_favso) { s_favso = sim; num_gravar("favso", sim); s_favv++; } }
int fav_seguinte(int i, int sentido, int n)
{
    if (n < 1) return 0;
    if (s_favso) for (int k = 1; k <= n; k++) {
        int j = (((i + sentido * k) % n) + n) % n;
        if (fav_e(j)) return j;
    }
    return i + sentido;   // nenhuma favorita na lista: anda por todas
}

void lista_codigo(char *out, size_t max)
{
    out[0] = 0;
    nvs_handle_t h;
    if (nvs_open("radio", NVS_READONLY, &h) != ESP_OK) return;
    size_t n = max;
    if (nvs_get_str(h, "codigo", out, &n) != ESP_OK) out[0] = 0;
    nvs_close(h);
}

bool lista_guardar_codigo(const char *c)
{
    char k[24];
    size_t n = 0;
    for (; *c && n < sizeof k - 1; c++) {   // como o app: só letras e números, em maiúsculas
        char x = *c;
        if (x >= 'a' && x <= 'z') x -= 32;
        if ((x >= 'A' && x <= 'Z') || (x >= '0' && x <= '9')) k[n++] = x;
    }
    k[n] = 0;
    if (n && n < 12) return false;
    nvs_handle_t h;
    if (nvs_open("radio", NVS_READWRITE, &h) != ESP_OK) return false;
    if (n) nvs_set_str(h, "codigo", k);
    else nvs_erase_key(h, "codigo");
    nvs_commit(h);
    nvs_close(h);
    return true;
}

static int quantas(const char *esp)
{
    nvs_handle_t h;
    uint8_t n = 0;
    if (nvs_open(esp, NVS_READONLY, &h) != ESP_OK) return 0;
    nvs_get_u8(h, "n", &n);
    nvs_close(h);
    return n;
}

// primeiro as do app ("lista"); depois as guardadas pela busca na telinha ("minhas")
int lista_do_app(void) { return quantas("lista"); }
int lista_total(void)
{
    fechar();
    int n = quantas("lista") + quantas("minhas");
    abrir();
    return n;
}

static int juntar_(const char *nome, const char *url)
{
    char u[LISTA_URL], k[12];
    int t = lista_total(), a = lista_do_app();
    for (int i = 0; i < t; i++) if (lista_ler(i, NULL, 0, u, sizeof u) && !strcmp(u, url)) return i;   // já cá está
    int g = t - a;
    if (g >= MINHAS_MAX) return -1;
    nvs_handle_t h;
    if (nvs_open("minhas", NVS_READWRITE, &h) != ESP_OK) return -1;
    snprintf(k, sizeof k, "u%d", g);
    bool ok = nvs_set_str(h, k, url) == ESP_OK;
    snprintf(k, sizeof k, "t%d", g);
    ok = ok && nvs_set_str(h, k, nome) == ESP_OK && nvs_set_u8(h, "n", g + 1) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok ? t : -1;
}

static bool tirar_(int i)
{
    char u[LISTA_URL], nm[LISTA_NOME], k[12];
    int a = lista_do_app(), t = lista_total();
    if (i < a || i >= t) return false;
    nvs_handle_t h;
    for (int j = i; j + 1 < t; j++) {   // as seguintes descem um lugar
        if (!lista_ler(j + 1, nm, sizeof nm, u, sizeof u) || nvs_open("minhas", NVS_READWRITE, &h) != ESP_OK) return false;
        snprintf(k, sizeof k, "u%d", j - a);
        nvs_set_str(h, k, u);
        snprintf(k, sizeof k, "t%d", j - a);
        nvs_set_str(h, k, nm);
        nvs_commit(h);
        nvs_close(h);
    }
    if (nvs_open("minhas", NVS_READWRITE, &h) != ESP_OK) return false;
    int g = t - a - 1;
    nvs_set_u8(h, "n", g);
    snprintf(k, sizeof k, "u%d", g);
    nvs_erase_key(h, k);
    snprintf(k, sizeof k, "t%d", g);
    nvs_erase_key(h, k);
    bool ok = nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

int lista_juntar(const char *nome, const char *url) { fechar(); int r = juntar_(nome, url); abrir(); return r; }
bool lista_tirar(int i) { fechar(); bool r = tirar_(i); abrir(); return r; }

static bool por_no_app(const char *nome, const char *url)
{
    nvs_handle_t h;
    char u[LISTA_URL], k[12];
    int a = quantas("lista");
    for (int i = 0; i < a; i++) if (lista_ler(i, NULL, 0, u, sizeof u) && !strcmp(u, url)) return true;
    if (a >= LISTA_MAX || nvs_open("lista", NVS_READWRITE, &h) != ESP_OK) return false;
    snprintf(k, sizeof k, "u%d", a);
    bool ok = nvs_set_str(h, k, url) == ESP_OK;
    snprintf(k, sizeof k, "t%d", a);
    ok = ok && nvs_set_str(h, k, nome) == ESP_OK && nvs_set_u8(h, "n", a + 1) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

void lista_passar(bool (*ja)(const char *url))
{
    char nm[LISTA_NOME], u[LISTA_URL];
    fechar();
    for (int i = quantas("lista"), falta = quantas("minhas"); falta > 0; falta--) {
        if (!lista_ler(i, nm, sizeof nm, u, sizeof u) || !ja(u)) { i++; continue; }
        int a = quantas("lista");
        if (!por_no_app(nm, u)) { i++; continue; }
        i += quantas("lista") - a;
        if (!tirar_(i)) break;
    }
    abrir();
}

static bool ler_(int i, char *nome, size_t nmax, char *url, size_t umax);
bool lista_ler(int i, char *nome, size_t nmax, char *url, size_t umax) { fechar(); bool r = ler_(i, nome, nmax, url, umax); abrir(); return r; }
static bool ler_(int i, char *nome, size_t nmax, char *url, size_t umax)
{
    int a = quantas("lista"), nr = i;
    const char *esp = "lista";
    if (i >= a) { i -= a; esp = "minhas"; }
    nvs_handle_t h;
    char k[12];
    bool ok = false;
    if (nvs_open(esp, NVS_READONLY, &h) != ESP_OK) return false;
    snprintf(k, sizeof k, "u%d", i);
    size_t n = umax;
    if (nvs_get_str(h, k, url, &n) == ESP_OK) {
        ok = true;
        snprintf(k, sizeof k, "t%d", i);
        n = nmax;
        if (!nome || nvs_get_str(h, k, nome, &n) != ESP_OK) { if (nome) snprintf(nome, nmax, "Rádio %d", nr + 1); }
    }
    nvs_close(h);
    return ok;
}

int lista_baixar(void)
{
    char cod[24];
    lista_codigo(cod, sizeof cod);
    if (!cod[0]) { ESP_LOGI(TAG, "sem código da lista do app (consola: codigo CODIGO-DO-APP)"); return -1; }
    junta_t j = {.v = calloc(LISTA_MAX, sizeof(est_t))};
    lparse_t *p = malloc(sizeof *p);
    char *b = malloc(1024);
    int r = -1;
    if (!j.v || !p || !b) { ESP_LOGE(TAG, "sem memória para baixar a lista"); goto fim; }
    lparse_ini(p, junta, &j);
    char url[220];
    snprintf(url, sizeof url, FB_LISTAS "%s?key=" FB_CHAVE "&mask.fieldPaths=dados", cod);
    esp_http_client_config_t c = {.url = url, .crt_bundle_attach = esp_crt_bundle_attach, .timeout_ms = 15000, .buffer_size = 1024};
    esp_http_client_handle_t h = esp_http_client_init(&c);
    if (!h) goto fim;
    ESP_LOGI(TAG, "a baixar a lista do app (código %.4s...), memória livre %u", cod, (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));
    if (esp_http_client_open(h, 0) == ESP_OK) {
        esp_http_client_fetch_headers(h);
        int st = esp_http_client_get_status_code(h);
        if (st == 200) {
            int k, total = 0;
            while ((k = esp_http_client_read(h, b, 1024)) > 0) { lparse_dar(p, b, k); total += k; }
            ESP_LOGI(TAG, "recebidos %d kB, %d rádios (%d ficaram de fora)", total / 1024, j.n, j.fora);
            if (k == 0 && p->fase == 4) r = j.n;
            else ESP_LOGW(TAG, "a lista chegou incompleta; fica a que estava guardada");
        } else if (st == 404) ESP_LOGW(TAG, "não existe lista com o código %s (confira no app: Configurações > Geral > Sincronizar celulares)", cod);
        else ESP_LOGW(TAG, "o Firebase respondeu %d", st);
    } else ESP_LOGW(TAG, "não consegui ligar ao Firebase");
    esp_http_client_cleanup(h);

    if (r > 0 && r == lista_do_app()) {   // igual à guardada: não gasta a memória flash
        char nm[LISTA_NOME], *ur = malloc(LISTA_URL);
        bool igual = ur != NULL;
        for (int i = 0; i < r && igual; i++)
            igual = lista_ler(i, nm, sizeof nm, ur, LISTA_URL) && !strcmp(nm, j.v[i].nome) && !strcmp(ur, j.v[i].url);
        free(ur);
        if (igual) goto fim;
    }
    fechar();
    if (r > 0) {   // troca a lista guardada pela nova
        nvs_handle_t n;
        if (nvs_open("lista", NVS_READWRITE, &n) == ESP_OK) {
            nvs_erase_all(n);
            char k[12];
            int g = 0;
            for (int i = 0; i < j.n; i++) {
                snprintf(k, sizeof k, "u%d", g);
                if (nvs_set_str(n, k, j.v[i].url) != ESP_OK) { ESP_LOGW(TAG, "memória das definições cheia: guardadas %d rádios", g); break; }
                snprintf(k, sizeof k, "t%d", g);
                nvs_set_str(n, k, j.v[i].nome);
                g++;
            }
            nvs_set_u8(n, "n", g);
            nvs_commit(n);
            nvs_close(n);
            r = g;
        }
    }
    abrir();
fim:
    free(b);
    free(p);
    free(j.v);
    return r;
}
