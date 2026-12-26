// Página de configuração na rede "RadioNet-Tela": http://192.168.4.1
#include "comum.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char PAG[] =
"<!doctype html><html lang=pt><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
"<title>RadioNet</title><style>body{font:17px sans-serif;background:#10141a;color:#f2f4f7;max-width:460px;margin:auto;padding:18px}"
"label{display:block;margin:20px 0 6px;font-weight:bold}input,button{width:100%;box-sizing:border-box;padding:14px;font-size:17px;border-radius:10px;border:1px solid #566;background:#1d242e;color:#f2f4f7}"
"button{border:0;margin-top:10px}.g{background:#ffa63d;color:#1a1206;font-weight:bold;margin-top:26px}.r{text-align:left}small{color:#a9b3c0;line-height:1.4;display:block;margin-top:6px}</style>"
"<h2>RadioNet telinha</h2><form method=post action=/guardar>"
"<label for=s>Wi-Fi (hotspot do celular)</label><input id=s name=s maxlength=32 required autocapitalize=off autocomplete=off>"
"<button type=button id=b>Buscar redes Wi-Fi</button><small id=m></small><div id=l></div>"
"<small>Só aparecem redes de 2,4 GHz. Se o hotspot é deste mesmo celular, escreva o nome dele.</small>"
"<label for=p>Senha do Wi-Fi</label><input id=p name=p maxlength=64 autocapitalize=off autocomplete=off><small>Vazio mantém a senha já guardada, se a rede for a mesma. Se mudar de rede, escreva a senha.</small>"
"<label style='font-weight:normal'><input type=checkbox name=a value=1 style='width:auto'> A rede não tem senha</label>"
"<label for=c>Código da lista do app WebRádio</label><input id=c name=c maxlength=24 autocapitalize=characters autocomplete=off>"
"<small>No app: Configurações &gt; Geral &gt; Sincronizar celulares. Sem código, toca só uma rádio de teste.</small>"
"<label for=k>Chave do dono (opcional)</label><input id=k name=k maxlength=40 autocapitalize=characters autocomplete=off>"
"<small id=kd>Só para quem criou a lista: no app, na mesma tela do código. Com ela pode apagar qualquer rádio aqui.</small>"
"<button class=g>Guardar e ligar</button></form><script>"
"const q=i=>document.getElementById(i);"
"fetch('/dados').then(r=>r.json()).then(d=>{q('s').value=d.s;q('c').value=d.c;if(d.k)q('k').placeholder='Já há uma chave guardada'});"
"q('b').onclick=()=>{q('b').disabled=1;q('m').textContent='Procurando...';fetch('/redes').then(r=>r.json()).then(v=>{q('l').textContent='';"
"v.forEach(n=>{let b=document.createElement('button');b.type='button';b.className='r';b.textContent=n;b.onclick=()=>{q('s').value=n};q('l').append(b)});"
"q('m').textContent=v.length?'Toque na sua rede.':'Não encontrei redes.'}).catch(()=>q('m').textContent='Não deu. Tente outra vez.').finally(()=>q('b').disabled=0)}"
"</script></html>";
#define CAB "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'><style>body{font:18px sans-serif;background:#10141a;color:#f2f4f7;padding:18px}a{color:#ffa63d}</style>"

static esp_err_t h_pag(httpd_req_t *r)
{
    httpd_resp_set_type(r, "text/html; charset=utf-8");
    return httpd_resp_send(r, PAG, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t h_dados(httpd_req_t *r)
{
    char o[160], s[70], c[24];
    json_txt(g_cfg.ssid, s, sizeof s);
    lista_codigo(c, sizeof c);
    snprintf(o, sizeof o, "{\"s\":\"%s\",\"c\":\"%s\",\"k\":%d}", s, c, dono_estado() != 0);
    httpd_resp_set_type(r, "application/json");
    return httpd_resp_sendstr(r, o);
}

static esp_err_t h_redes(httpd_req_t *r)
{
    const size_t M = 1600;
    uint16_t n = 16;
    char *o = malloc(M);
    wifi_ap_record_t *v = calloc(n, sizeof *v);
    if (!o || !v || esp_wifi_scan_start(NULL, true) != ESP_OK || esp_wifi_scan_get_ap_records(&n, v) != ESP_OK) {
        free(o); free(v);
        return httpd_resp_send_500(r);
    }
    size_t k = 0;
    o[k++] = '[';
    for (int i = 0; i < n; i++) {
        char t[70];
        bool rep = false;
        for (int j = 0; j < i; j++) if (!strcmp((char *)v[i].ssid, (char *)v[j].ssid)) rep = true;
        if (rep || !json_txt((char *)v[i].ssid, t, sizeof t) || k + strlen(t) + 5 > M) continue;
        k += snprintf(o + k, M - k, "%s\"%s\"", k > 1 ? "," : "", t);
    }
    snprintf(o + k, M - k, "]");
    httpd_resp_set_type(r, "application/json");
    esp_err_t e = httpd_resp_sendstr(r, o);
    free(o); free(v);
    return e;
}

static void reiniciar(void *x) { vTaskDelay(pdMS_TO_TICKS(1500)); esp_restart(); }

static esp_err_t h_guardar(httpd_req_t *r)
{
    static char c[1000];
    int n = 0;
    if (r->content_len >= sizeof c) return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, "grande demais");
    while (n < (int)r->content_len) {
        int k = httpd_req_recv(r, c + n, r->content_len - n);
        if (k <= 0) return ESP_FAIL;
        n += k;
    }
    c[n] = 0;
    cfg_t g = g_cfg;
    char senha[65], cod[40], aberta[4], chave[44], c1[24], c2[24];
    form_campo(c, "s", g.ssid, sizeof g.ssid);
    form_campo(c, "p", senha, sizeof senha);
    form_campo(c, "c", cod, sizeof cod);
    form_campo(c, "a", aberta, sizeof aberta);
    form_campo(c, "k", chave, sizeof chave);
    lista_codigo(c1, sizeof c1);
    httpd_resp_set_type(r, "text/html; charset=utf-8");
    if (!aberta[0] && !senha[0] && (strcmp(g.ssid, g_cfg.ssid) || !g_cfg.senha[0]))   // antes a senha apagava-se sem avisar
        return httpd_resp_sendstr(r, CAB "<h2>Falta a senha</h2><p>Escreva a senha do Wi-Fi, ou marque que a rede não tem senha.</p><a href=/>Voltar</a>");
    if (!g.ssid[0] || (senha[0] && strlen(senha) < 8) || !lista_guardar_codigo(cod))
        return httpd_resp_sendstr(r, CAB "<h2>Falta corrigir</h2><p>Confira o nome do Wi-Fi, a senha (8 letras ou mais) e o código do app (16 letras e números).</p><a href=/>Voltar</a>");
    lista_codigo(c2, sizeof c2);
    if (chave[0] ? !chave_guardar(chave) : strcmp(c1, c2) && !chave_guardar(""))   // a chave é de um código: muda com ele
        return httpd_resp_sendstr(r, CAB "<h2>Falta corrigir</h2><p>Confira a chave do dono (8 letras ou mais), ou deixe-a vazia.</p><a href=/>Voltar</a>");
    if (aberta[0]) g.senha[0] = 0;
    else if (senha[0]) strcpy(g.senha, senha);
    g_cfg = g;
    cfg_guardar();
    httpd_resp_sendstr(r, CAB "<h2>Guardado</h2><p>A telinha vai reiniciar. Ligue agora o hotspot do celular, em 2,4 GHz.</p>");
    xTaskCreate(reiniciar, "rst", 2048, NULL, 3, NULL);
    return ESP_OK;
}

void config_web_iniciar(void)
{
    esp_wifi_set_mode(WIFI_MODE_APSTA);
    wifi_config_t a = {.ap = {.ssid = AP_NOME, .password = AP_SENHA, .channel = 6, .max_connection = 3, .authmode = WIFI_AUTH_WPA2_PSK}};
    esp_wifi_set_config(WIFI_IF_AP, &a);
    ESP_ERROR_CHECK(esp_wifi_start());
    httpd_handle_t h = NULL;
    httpd_config_t c = HTTPD_DEFAULT_CONFIG();
    c.stack_size = 8192;
    c.lru_purge_enable = true;
    ESP_ERROR_CHECK(httpd_start(&h, &c));
    const httpd_uri_t us[] = {
        {.uri = "/", .method = HTTP_GET, .handler = h_pag},
        {.uri = "/dados", .method = HTTP_GET, .handler = h_dados},
        {.uri = "/redes", .method = HTTP_GET, .handler = h_redes},
        {.uri = "/guardar", .method = HTTP_POST, .handler = h_guardar},
    };
    for (int i = 0; i < 4; i++) httpd_register_uri_handler(h, &us[i]);
    ESP_LOGI("config", "CONFIGURAR: Wi-Fi \"%s\" (senha %s), página http://192.168.4.1", AP_NOME, AP_SENHA);
}
