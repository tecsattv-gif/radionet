// Manda para a lista do app (Firestore, listas/{código}) as rádios guardadas na telinha.
//
// O app troca a lista inteira pela mais recente. Por isso:
//  - lê-se o documento inteiro e só se acrescenta no fim: o texto que lá estava não muda (logos, géneros, rádios HLS);
//  - antes de escrever fica uma cópia em listas/{código}COPIA (no app: "Tenho um código", com COPIA no fim);
//  - só escreve se ninguém mexeu na lista entretanto (currentDocument.updateTime);
//  - a hora da lista sobe só 1 ms: se um telefone tiver mudanças por enviar, ganha ele, e a telinha torna a mandar a dela.
#include "comum.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "nvs.h"

#define TAG "nuvem"
#define RESP_MAX (2600 * 1024)
#define DADOS_MAX 1000000          // o Firestore não aceita documentos acima de 1 MB
#define ENV_MAX 10
#ifndef NUVEM_REPETE_S
#define NUVEM_REPETE_S 600
#endif

typedef struct { char nome[LISTA_NOME], url[LISTA_URL]; int64_t t; } env_t;   // enviadas há pouco, até se saber que um telefone as viu

static volatile int64_t s_quando = -1;
static volatile int s_foram;
static volatile int s_mal;         // 0 bem, 1 não deu, 2 lista cheia
static const cJSON *s_lista;       // a da nuvem, durante o envio

static void *mem(size_t n) { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM); }

void nuvem_pedir(int daqui_s) { s_quando = esp_timer_get_time() + daqui_s * 1000000LL; }
bool nuvem_na_hora(void) { return s_quando >= 0 && esp_timer_get_time() >= s_quando; }
int nuvem_enviadas(void) { int n = s_foram; s_foram = 0; return n; }

bool nuvem_diz(char *o, size_t n)
{
    char c[24];
    int k = lista_total() - lista_do_app();
    if (!k) return false;
    lista_codigo(c, sizeof c);
    if (!c[0]) return false;
    if (s_mal == 2) snprintf(o, n, "A lista do telefone está cheia");
    else snprintf(o, n, k == 1 ? "1 rádio por enviar ao telefone" : "%d rádios por enviar ao telefone", k);
    return true;
}

static int ler_env(env_t *v)
{
    nvs_handle_t h;
    size_t n = ENV_MAX * sizeof *v;
    if (nvs_open("enviadas", NVS_READONLY, &h) != ESP_OK) return 0;
    if (nvs_get_blob(h, "v", v, &n) != ESP_OK || n % sizeof *v) n = 0;
    nvs_close(h);
    return n / sizeof *v;
}
static void gravar_env(const env_t *v, int n)
{
    nvs_handle_t h;
    if (nvs_open("enviadas", NVS_READWRITE, &h) != ESP_OK) return;
    if (n) nvs_set_blob(h, "v", v, n * sizeof *v); else nvs_erase_key(h, "v");
    nvs_commit(h);
    nvs_close(h);
}

// devolve o código da resposta, ou -1. A resposta fica em *r (para libertar)
static int pedir(const char *url, const char *corpo, size_t tam, char **r)
{
    *r = NULL;
    esp_http_client_config_t c = {.url = url, .timeout_ms = 20000, .buffer_size = 2048, .buffer_size_tx = 1024, .method = corpo ? HTTP_METHOD_PATCH : HTTP_METHOD_GET};
    if (!strncmp(url, "https", 5)) c.crt_bundle_attach = esp_crt_bundle_attach;
    esp_http_client_handle_t h = esp_http_client_init(&c);
    if (!h) return -1;
    if (corpo) esp_http_client_set_header(h, "Content-Type", "application/json");
    int st = -1;
    if (esp_http_client_open(h, tam) == ESP_OK) {
        size_t f = 0;
        while (f < tam) {
            int k = esp_http_client_write(h, corpo + f, tam - f > 4096 ? 4096 : tam - f);
            if (k <= 0) break;
            f += k;
        }
        if (f == tam && esp_http_client_fetch_headers(h) >= 0) {
            size_t cap = 128 * 1024, n = 0;
            char *b = mem(cap);
            int k = 0;
            while (b) {
                if (n + 1 == cap) {
                    char *m = cap >= RESP_MAX ? NULL : heap_caps_realloc(b, cap * 2, MALLOC_CAP_SPIRAM);
                    if (!m) { free(b); b = NULL; break; }
                    b = m;
                    cap *= 2;
                }
                if ((k = esp_http_client_read(h, b + n, cap - 1 - n)) <= 0) break;
                n += k;
            }
            if (b && k == 0 && esp_http_client_is_complete_data_received(h)) { b[n] = 0; *r = b; st = esp_http_client_get_status_code(h); }
            else free(b);
        }
    }
    esp_http_client_cleanup(h);
    return st;
}

static const char *campo(const cJSON *doc, const char *nome, const char *tipo)
{
    const cJSON *f = cJSON_GetObjectItemCaseSensitive(doc, "fields");
    f = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(f, nome), tipo);
    return cJSON_IsString(f) ? f->valuestring : NULL;
}

static bool na_nuvem(const char *url)
{
    const cJSON *o;
    cJSON_ArrayForEach(o, s_lista) {
        const cJSON *u = cJSON_GetObjectItemCaseSensitive(o, "url");
        if (cJSON_IsString(u) && !strcmp(u->valuestring, url)) return true;
    }
    return false;
}

// {"fields":{"dados":{"stringValue":"..."},"atualizado":{"integerValue":"..."}}}
static char *corpo(const char *dados, int64_t t, size_t *tam)
{
    size_t n = 160;
    for (const char *p = dados; *p; p++) n += *p == '"' || *p == '\\' ? 2 : (unsigned char)*p < ' ' ? 6 : 1;
    char *o = mem(n), *w = o;
    if (!o) return NULL;
    w += sprintf(w, "{\"fields\":{\"dados\":{\"stringValue\":\"");
    for (const char *p = dados; *p; p++) {
        if (*p == '"' || *p == '\\') { *w++ = '\\'; *w++ = *p; }
        else if ((unsigned char)*p < ' ') w += sprintf(w, "\\u%04x", *p);
        else *w++ = *p;
    }
    w += sprintf(w, "\"},\"atualizado\":{\"integerValue\":\"%lld\"}}}", (long long)t);
    *tam = w - o;
    return o;
}

typedef enum { N_BEM, N_NADA, N_REPETE, N_MAL, N_CHEIA } fim_t;

static bool juntar(cJSON *mais, const char *nm, const char *u)
{
    char n8[LISTA_NOME * 2], id[24];
    static char u8[LISTA_URL * 2];
    const cJSON *j;
    cJSON_ArrayForEach(j, mais) if (!strcmp(cJSON_GetObjectItem(j, "url")->valuestring, u)) return true;
    para_utf8(nm, n8, sizeof n8);            // uma letra estragada faria o Firestore recusar tudo
    para_utf8(u, u8, sizeof u8);
    if (strcmp(u, u8)) return true;
    cJSON *o = cJSON_CreateObject();
    snprintf(id, sizeof id, "tel%08lx%08lx", (unsigned long)esp_random(), (unsigned long)esp_random());
    return cJSON_AddStringToObject(o, "id", id) && cJSON_AddStringToObject(o, "name", n8) && cJSON_AddStringToObject(o, "url", u) && cJSON_AddItemToArray(mais, o);
}

static fim_t enviar(const char *cod)
{
    static char url[520];
    char *r = NULL, *novo = NULL, *c = NULL;
    cJSON *doc = NULL, *lista = NULL, *mais = NULL, *res = NULL;
    env_t *env = heap_caps_calloc(ENV_MAX, sizeof *env, MALLOC_CAP_SPIRAM);
    fim_t f = N_MAL;
    if (!env) return f;

    snprintf(url, sizeof url, FB_LISTAS "%s?key=" FB_CHAVE, cod);
    int st = pedir(url, NULL, 0, &r);
    if (st != 200) { ESP_LOGW(TAG, "ler a lista: resposta %d", st); goto fim; }
    doc = cJSON_Parse(r);
    free(r);
    r = NULL;
    const char *dados = campo(doc, "dados", "stringValue"), *sat = campo(doc, "atualizado", "integerValue");
    const cJSON *ut = cJSON_GetObjectItemCaseSensitive(doc, "updateTime");
    int64_t at = sat ? atoll(sat) : 0;
    if (!dados || at <= 0 || !cJSON_IsString(ut) || strlen(ut->valuestring) > 40) { ESP_LOGW(TAG, "a lista veio num formato que não conheço: não mexo"); goto fim; }
    lista = cJSON_Parse(dados);
    if (!cJSON_IsArray(lista)) { ESP_LOGW(TAG, "a lista não se percebe: não mexo"); goto fim; }
    s_lista = lista;
    int tinha = cJSON_GetArraySize(lista);

    // as enviadas há pouco: se um telefone mandou por cima a lista antiga dele, tornam a ir
    mais = cJSON_CreateArray();
    int ne = ler_env(env), fica = 0;
    for (int i = 0; i < ne; i++) {
        if (at > env[i].t) continue;             // mexeram na lista depois do envio: se não está, foi tirada de propósito
        if (!na_nuvem(env[i].url)) {
            ESP_LOGI(TAG, "perdeu-se, torna a ir: %s", env[i].nome);
            if (!juntar(mais, env[i].nome, env[i].url)) goto fim;
        }
        env[fica++] = env[i];
    }
    if (fica != ne) gravar_env(env, fica);

    char nm[LISTA_NOME];
    static char u[LISTA_URL];
    for (int i = lista_do_app(), t = lista_total(); i < t; i++)
        if (lista_ler(i, nm, sizeof nm, u, sizeof u) && !na_nuvem(u) && !juntar(mais, nm, u)) goto fim;
    int k = cJSON_GetArraySize(mais);
    if (!k) { lista_passar(na_nuvem); f = N_NADA; goto fim; }

    // junta no fim, sem tocar no que lá está
    char *m = cJSON_PrintUnformatted(mais);
    size_t nd = strlen(dados);
    while (nd && strchr(" \r\n\t", dados[nd - 1])) nd--;
    if (!m || !nd || dados[nd - 1] != ']') { free(m); goto fim; }
    size_t nm2 = strlen(m);
    if (nd + nm2 > DADOS_MAX) { free(m); f = N_CHEIA; goto fim; }
    novo = mem(nd + nm2 + 2);
    if (!novo) { free(m); goto fim; }
    memcpy(novo, dados, nd - 1);
    sprintf(novo + nd - 1, "%s%s", tinha ? "," : "", m + 1);
    free(m);
    s_lista = NULL;
    cJSON_Delete(lista);
    lista = cJSON_Parse(novo);
    if (cJSON_GetArraySize(lista) != tinha + k) { ESP_LOGE(TAG, "a lista nova não bate certo: não mexo"); goto fim; }
    s_lista = lista;

    // 1.º a cópia
    size_t tam;
    c = corpo(dados, at, &tam);
    if (!c) goto fim;
    snprintf(url, sizeof url, FB_LISTAS "%sCOPIA?key=" FB_CHAVE, cod);
    st = pedir(url, c, tam, &r);
    free(r);
    r = NULL;
    free(c);
    c = NULL;
    if (st != 200) { ESP_LOGW(TAG, "guardar a cópia: resposta %d; não mexo na lista", st); goto fim; }

    // 2.º a lista, se ninguém lhe mexeu
    c = corpo(novo, at + 1, &tam);
    if (!c) goto fim;
    char q[130];
    size_t w = 0;
    for (const char *p = ut->valuestring; *p && w < sizeof q - 4; p++) w += snprintf(q + w, sizeof q - w, *p == ':' ? "%%3A" : *p == '+' ? "%%2B" : "%c", *p);
    snprintf(url, sizeof url, FB_LISTAS "%s?key=" FB_CHAVE "&updateMask.fieldPaths=dados&updateMask.fieldPaths=atualizado&currentDocument.updateTime=%s", cod, q);
    cJSON_Delete(doc);
    doc = NULL;
    time_t antes = time(NULL);
    st = pedir(url, c, tam, &r);
    free(c);
    c = NULL;
    if (st != 200) {   // 400 ou 409: alguém mexeu na lista entretanto; -1: não se sabe se chegou, e a próxima leitura diz
        ESP_LOGW(TAG, "mandar a lista: resposta %d", st);
        f = st == 400 || st == 409 || st == 412 || st == -1 ? N_REPETE : N_MAL;
        goto fim;
    }
    res = cJSON_Parse(r);
    const char *ficou = campo(res, "dados", "stringValue");
    ESP_LOGI(TAG, "enviadas %d rádios: a lista tinha %d e ficou com %d%s", k, tinha, tinha + k, ficou && !strcmp(ficou, novo) ? ", conferida" : "; A RESPOSTA É DIFERENTE");
    if (antes > 1700000000) {
        const cJSON *o;
        cJSON_ArrayForEach(o, mais) {
            const char *ou = cJSON_GetObjectItem(o, "url")->valuestring;
            int e = 0;
            while (e < fica && strcmp(env[e].url, ou)) e++;
            if (e == ENV_MAX) { memmove(env, env + 1, (ENV_MAX - 1) * sizeof *env); e--; }
            else if (e == fica) fica++;
            memset(&env[e], 0, sizeof *env);
            snprintf(env[e].nome, LISTA_NOME, "%s", cJSON_GetObjectItem(o, "name")->valuestring);
            snprintf(env[e].url, LISTA_URL, "%s", ou);
            env[e].t = (int64_t)antes * 1000;
        }
        gravar_env(env, fica);
    }
    lista_passar(na_nuvem);
    f = N_BEM;
fim:
    s_lista = NULL;
    cJSON_Delete(doc);
    cJSON_Delete(lista);
    cJSON_Delete(mais);
    cJSON_Delete(res);
    free(novo);
    free(c);
    free(r);
    free(env);
    return f;
}

void nuvem_fazer(void)
{
    static int seguidas;
    char cod[24];
    s_quando = -1;
    lista_codigo(cod, sizeof cod);
    int antes = lista_total() - lista_do_app();
    if (!cod[0]) return;
    if (!antes) {   // nada guardado: só interessa se há enviadas por confirmar
        env_t *v = heap_caps_calloc(ENV_MAX, sizeof *v, MALLOC_CAP_SPIRAM);
        int n = v ? ler_env(v) : 0;
        free(v);
        if (!n) return;
    }
    fim_t f = enviar(cod);
    s_mal = f == N_CHEIA ? 2 : f == N_MAL || f == N_REPETE;
    if (f == N_BEM || (f == N_NADA && antes)) {
        int foram = antes - (lista_total() - lista_do_app());
        if (foram > 0) s_foram += foram;
        radio_lista_mudou();
    }
    if (f == N_REPETE && ++seguidas < 5) nuvem_pedir(15);
    else if (s_mal) { seguidas = 0; nuvem_pedir(NUVEM_REPETE_S); }
    else seguidas = 0;
}
