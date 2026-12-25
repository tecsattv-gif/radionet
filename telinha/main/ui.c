// Telas da telinha (LVGL 8.3, 320 x 480). Só usa funções de comum.h, para se poder simular no PC.
#include "comum.h"
#include <stdio.h>
#include <string.h>
#include "lvgl.h"
#include "dsp.h"

LV_FONT_DECLARE(rn_16);
LV_FONT_DECLARE(rn_20);
LV_FONT_DECLARE(rn_28);
LV_FONT_DECLARE(rn_44);

#define FUNDO   lv_color_hex(0x08090B)
#define CARTAO  lv_color_hex(0x23262B)
#define TEXTO   lv_color_hex(0xFFFFFF)
#define SUAVE   lv_color_hex(0xB4B4B4)
#define COR     lv_color_hex(0xFF9A1F)
#define ESCURO  lv_color_hex(0x1A1206)
#define MAU     lv_color_hex(0xFF7A6B)

static lv_obj_t *t_tocar, *t_lista, *t_def, *t_eq, *caixa;
static lv_obj_t *l_wifi, *l_hora, *l_data, *l_num, *l_nome, *l_mus, *l_play, *l_vol, *s_vol;
static lv_obj_t *cx_lista, *l_def, *l_atual, *l_fuso, *esp;
static lv_obj_t *s_eq[EQ_N], *l_eq[EQ_N];
static uint8_t alt[BARRAS], pico[BARRAS];
static unsigned v_lista = ~0u;
static int marcada = -1, linhas;

static void por(lv_obj_t *l, const char *t)   // só redesenha se mudou
{
    if (strcmp(lv_label_get_text(l), t)) lv_label_set_text(l, t);
}

static lv_obj_t *texto(lv_obj_t *p, const lv_font_t *f, lv_color_t c, const char *t)
{
    lv_obj_t *l = lv_label_create(p);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, c, 0);
    lv_label_set_text(l, t);
    return l;
}

static lv_obj_t *botao(lv_obj_t *p, int x, int y, int w, int h, const lv_font_t *f, const char *t, bool forte, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_btn_create(p);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_radius(b, 14, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_bg_color(b, forte ? COR : CARTAO, 0);
    lv_obj_set_style_bg_color(b, forte ? lv_color_hex(0xD98622) : lv_color_hex(0x45484E), LV_STATE_PRESSED);
    lv_obj_t *l = texto(b, f, forte ? ESCURO : TEXTO, t);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
    return b;
}

static lv_obj_t *tela(void)
{
    lv_obj_t *t = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(t, FUNDO, 0);
    lv_obj_clear_flag(t, LV_OBJ_FLAG_SCROLLABLE);
    return t;
}

static lv_obj_t *barra(lv_obj_t *p, int x, int y, int w, int de, int ate, int v, lv_event_cb_t cb)
{
    lv_obj_t *s = lv_slider_create(p);
    lv_obj_set_pos(s, x, y);
    lv_obj_set_size(s, w, 14);
    lv_slider_set_range(s, de, ate);
    lv_slider_set_value(s, v, LV_ANIM_OFF);
    lv_obj_set_ext_click_area(s, 16);
    lv_obj_set_style_bg_color(s, lv_color_hex(0x45484E), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s, COR, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s, COR, LV_PART_KNOB);
    lv_obj_set_style_pad_all(s, 7, LV_PART_KNOB);
    lv_obj_add_event_cb(s, cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(s, cb, LV_EVENT_RELEASED, NULL);
    return s;
}

static void ir(lv_obj_t *t) { lv_scr_load(t); }

// ------------------------------------------------------------ ações
static void c_ant(lv_event_t *e) { radio_mudar(-1); }
static void c_prox(lv_event_t *e) { radio_mudar(1); }
static void c_play(lv_event_t *e) { radio_tocar(!radio_a_tocar()); }
static void c_def(lv_event_t *e) { ir(t_def); }
static void c_voltar(lv_event_t *e) { ir(t_tocar); }

static void por_vol(int v)
{
    char t[40];
    snprintf(t, sizeof t, "%s  %d", v ? LV_SYMBOL_VOLUME_MAX : LV_SYMBOL_MUTE, v);
    por(l_vol, t);
}

static void c_vol(lv_event_t *e)
{
    int v = lv_slider_get_value(lv_event_get_target(e));
    radio_volume(v);
    por_vol(v);
    if (lv_event_get_code(e) == LV_EVENT_RELEASED) num_gravar("vol", v);
}

static void c_brilho(lv_event_t *e)
{
    int v = lv_slider_get_value(lv_event_get_target(e));
    ui_brilho(v);
    if (lv_event_get_code(e) == LV_EVENT_RELEASED) num_gravar("brilho", v);
}

// ------------------------------------------------------------ barras do som
static void c_desenhar(lv_event_t *e)
{
    lv_draw_ctx_t *dc = lv_event_get_draw_ctx(e);
    lv_area_t c;
    lv_obj_get_coords(lv_event_get_target(e), &c);
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = 2;
    int h = lv_area_get_height(&c);
    for (int i = 0; i < BARRAS; i++) {
        lv_area_t a = {.x1 = c.x1 + i * 18, .x2 = c.x1 + i * 18 + 13};
        d.bg_color = COR;
        a.y2 = c.y2;
        a.y1 = c.y2 - 2 - alt[i] * (h - 6) / 100;
        lv_draw_rect(dc, &d, &a);
        if (pico[i] > 3) {   // tracinho que cai devagar
            d.bg_color = TEXTO;
            a.y1 = c.y2 - 5 - pico[i] * (h - 6) / 100;
            a.y2 = a.y1 + 1;
            lv_draw_rect(dc, &d, &a);
        }
    }
}

static void barras(lv_timer_t *x)
{
    if (lv_scr_act() != t_tocar) return;
    radio_t r;
    uint8_t v[BARRAS] = {0};
    radio_estado(&r);
    if (r.est == R_TOCAR) dsp_barras(v);
    bool mudou = false;
    for (int i = 0; i < BARRAS; i++) {
        int n = v[i] > alt[i] ? v[i] : alt[i] > 9 ? LV_MAX(alt[i] - 9, v[i]) : v[i];
        int p = n >= pico[i] ? n : pico[i] > 2 ? pico[i] - 2 : 0;
        if (n != alt[i] || p != pico[i]) mudou = true;
        alt[i] = n;
        pico[i] = p;
    }
    if (mudou) lv_obj_invalidate(esp);
}

// ------------------------------------------------------------ equalizador
static void eq_por(int i, int v, bool guardar)
{
    char t[8], k[5] = {'e', 'q', (char)('0' + i)};
    dsp_eq(i, v);
    snprintf(t, sizeof t, v > 0 ? "+%d" : "%d", v);
    por(l_eq[i], t);
    if (guardar) num_gravar(k, v);
}

static void c_eq(lv_event_t *e)
{
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    eq_por(i, lv_slider_get_value(s_eq[i]), lv_event_get_code(e) == LV_EVENT_RELEASED);
}

static void c_pronto(lv_event_t *e)
{
    static const int8_t g[6][EQ_N] = {{0, 0, 0, 0, 0}, {3, 1, 2, 4, 3}, {-6, -1, 4, 5, 0}, {8, 5, 0, 0, 1}, {0, 0, 0, 4, 8}, {4, 1, -2, -5, -8}};
    int n = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
    for (int i = 0; i < EQ_N; i++) { lv_slider_set_value(s_eq[i], g[n][i], LV_ANIM_OFF); eq_por(i, g[n][i], true); }
}
static void c_tela_eq(lv_event_t *e) { ir(t_eq); }

static void tela_eq(void)
{
    static const char *const f[EQ_N] = {"100", "300", "1k", "3k", "10k"};
    static const char *const n[6] = {"Normal", "Viola", "Voz", "Graves", "Agudos", "Noite"};
    t_eq = tela();
    botao(t_eq, 8, 4, 120, 46, &rn_20, LV_SYMBOL_LEFT " Voltar", false, c_voltar);
    lv_obj_t *l = texto(t_eq, &rn_20, TEXTO, "Equalizador");
    lv_obj_align(l, LV_ALIGN_TOP_RIGHT, -16, 15);
    for (int i = 0; i < EQ_N; i++) {
        char k[5] = {'e', 'q', (char)('0' + i)};
        int x = 34 + i * 63, v = num_ler(k, 0);
        l_eq[i] = texto(t_eq, &rn_20, COR, "");
        lv_obj_set_width(l_eq[i], 60);
        lv_obj_set_style_text_align(l_eq[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(l_eq[i], x - 30, 66);
        lv_obj_t *b = s_eq[i] = barra(t_eq, x - 8, 110, 16, -10, 10, v, c_voltar);
        lv_obj_remove_event_cb(b, c_voltar);
        lv_obj_remove_event_cb(b, c_voltar);
        lv_obj_set_size(b, 16, 184);
        lv_bar_set_mode(b, LV_BAR_MODE_SYMMETRICAL);
        lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLL_CHAIN);
        lv_obj_add_event_cb(b, c_eq, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)i);
        lv_obj_add_event_cb(b, c_eq, LV_EVENT_RELEASED, (void *)(intptr_t)i);
        l = texto(t_eq, &rn_16, SUAVE, f[i]);
        lv_obj_set_width(l, 60);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(l, x - 30, 312);
        eq_por(i, v, false);
    }
    for (int i = 0; i < 6; i++) {
        lv_obj_t *b = botao(t_eq, 12 + i % 3 * 101, 348 + i / 3 * 64, 94, 56, &rn_20, n[i], false, c_pronto);
        lv_obj_set_user_data(b, (void *)(intptr_t)i);
    }
}

static const char *const fusos[3] = {"Hora: Portugal", "Hora: Espanha/França", "Hora: Brasil"};
static void c_fuso(lv_event_t *e)
{
    int i = (num_ler("fuso", 0) + 1) % 3;
    num_gravar("fuso", i);
    fuso_por(i);
    por(l_fuso, fusos[i]);
}

static void c_atualizar(lv_event_t *e) { radio_atualizar_lista(); }

static void c_sim(lv_event_t *e) { pedir_config(); }
static void c_nao(lv_event_t *e) { if (caixa) { lv_obj_del_async(caixa); caixa = NULL; } }
static void c_wifi(lv_event_t *e)
{
    if (caixa) return;
    caixa = lv_obj_create(t_def);
    lv_obj_set_size(caixa, 288, 230);
    lv_obj_center(caixa);
    lv_obj_set_style_bg_color(caixa, lv_color_hex(0x30333A), 0);
    lv_obj_set_style_border_width(caixa, 0, 0);
    lv_obj_set_style_radius(caixa, 16, 0);
    lv_obj_set_style_pad_all(caixa, 16, 0);
    lv_obj_clear_flag(caixa, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *l = texto(caixa, &rn_20, TEXTO, "A rádio para e a tela reinicia para mudar o Wi-Fi e o código pelo celular.");
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, 256);
    botao(caixa, 0, 138, 122, 60, &rn_20, "Cancelar", false, c_nao);
    botao(caixa, 134, 138, 122, 60, &rn_20, "Continuar", true, c_sim);
}

// ------------------------------------------------------------ lista
static void c_linha(lv_event_t *e)
{
    radio_ir((int)(intptr_t)lv_event_get_user_data(e));
    ir(t_tocar);
}

static void pintar(int i, bool sim)
{
    lv_obj_t *b = i >= 0 && i < linhas ? lv_obj_get_child(cx_lista, i) : NULL;
    if (!b) return;
    lv_obj_set_style_bg_color(b, sim ? COR : CARTAO, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(b, 0), sim ? ESCURO : TEXTO, 0);
}

static void encher_lista(int n, int atual)
{
    static char url[LISTA_URL];
    lv_obj_clean(cx_lista);
    linhas = 0;
    for (int i = 0; i < n; i++) {
        char nome[LISTA_NOME], t[LISTA_NOME + 8];
        if (!lista_ler(i, nome, sizeof nome, url, sizeof url)) snprintf(nome, sizeof nome, "?");
        snprintf(t, sizeof t, "%d. %s", i + 1, nome);
        lv_obj_t *b = lv_btn_create(cx_lista);
        lv_obj_set_size(b, 292, 54);
        lv_obj_set_style_radius(b, 12, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_bg_color(b, CARTAO, 0);
        lv_obj_add_event_cb(b, c_linha, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        lv_obj_t *l = texto(b, &rn_20, TEXTO, t);
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_set_size(l, 264, 26);
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);
        linhas++;
    }
    if (!n) {
        lv_obj_t *l = texto(cx_lista, &rn_20, SUAVE, "Ainda não há lista. Ponha o código do app WebRádio em Ajustes > Wi-Fi e código da lista.");
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(l, 284);
    }
    marcada = n ? atual : -1;
    pintar(marcada, true);
}

static void c_lista(lv_event_t *e)
{
    ir(t_lista);
    if (marcada >= 0 && marcada < linhas) lv_obj_scroll_to_view(lv_obj_get_child(cx_lista, marcada), LV_ANIM_OFF);
}

// ------------------------------------------------------------ de 300 em 300 ms
static void atualizar(lv_timer_t *x)
{
    radio_t r;
    char t[180];
    radio_estado(&r);
    if (r.versao_lista != v_lista) { v_lista = r.versao_lista; encher_lista(r.n, r.idx); }
    if (r.n && marcada != r.idx) { pintar(marcada, false); marcada = r.idx; pintar(marcada, true); }

    por(l_nome, r.nome);
    int k = r.n ? snprintf(t, sizeof t, "%d de %d", r.idx + 1, r.n) : snprintf(t, sizeof t, "Rádio de teste");
    if (r.est == R_TOCAR && r.hz) {
        k += snprintf(t + k, sizeof t - k, "   %s", r.formato);
        if (r.kbps) k += snprintf(t + k, sizeof t - k, " %d kbps", r.kbps);
        snprintf(t + k, sizeof t - k, " %s", r.canais == 2 ? "estéreo" : "mono");
    }
    por(l_num, t);

    int h, m, ds, d, me;
    if (hora_ler(&h, &m, &ds, &d, &me)) {
        static const char *const S[] = {"dom", "seg", "ter", "qua", "qui", "sex", "sáb"};
        static const char *const M[] = {"jan", "fev", "mar", "abr", "mai", "jun", "jul", "ago", "set", "out", "nov", "dez"};
        snprintf(t, sizeof t, "%02d:%02d", h, m);
        por(l_hora, t);
        snprintf(t, sizeof t, "%s, %d %s", S[ds], d, M[me]);
        por(l_data, t);
    }

    bool mau = false;
    switch (r.est) {
    case R_SEM_WIFI: snprintf(t, sizeof t, "Procurando o Wi-Fi \"%s\". Ligue o hotspot do celular em 2,4 GHz.", g_cfg.ssid); mau = true; break;
    case R_LISTA:    snprintf(t, sizeof t, "Baixando a lista do app..."); break;
    case R_LIGAR:    snprintf(t, sizeof t, "Ligando à rádio..."); break;
    case R_CARREGAR: snprintf(t, sizeof t, "Carregando o som..."); break;
    case R_ERRO:     snprintf(t, sizeof t, "Esta rádio não abriu. Tentando de novo..."); mau = true; break;
    case R_FORMATO:  snprintf(t, sizeof t, "Esta rádio usa um formato de som que a telinha não toca."); mau = true; break;
    case R_PARADA:   snprintf(t, sizeof t, "Parada"); break;
    default:         snprintf(t, sizeof t, "%s", r.musica[0] ? r.musica : "No ar");
    }
    por(l_mus, t);
    static int era_mau = -1;
    if (era_mau != mau) { era_mau = mau; lv_obj_set_style_text_color(l_mus, mau ? MAU : COR, 0); }

    por(l_play, radio_a_tocar() ? LV_SYMBOL_STOP : LV_SYMBOL_PLAY);

    int s = wifi_sinal();
    static int s_ant = -1;
    if (s != s_ant) {
        s_ant = s;
        por(l_wifi, s == 0 ? LV_SYMBOL_WIFI " sem Wi-Fi" : s == 1 ? LV_SYMBOL_WIFI " fraco" : LV_SYMBOL_WIFI " ligado");
        lv_obj_set_style_text_color(l_wifi, s == 0 ? MAU : s == 1 ? COR : SUAVE, 0);
    }
    snprintf(t, sizeof t, "Wi-Fi: %s%s\nLista: %d rádios\nRadioNet telinha " VERSAO, g_cfg.ssid, g_wifi ? "" : " (desligado)", r.n);
    por(l_def, t);
    por(l_atual, r.est == R_LISTA ? "Baixando..." : LV_SYMBOL_REFRESH "  Atualizar lista");
}

void ui_iniciar(void)
{
    // A TOCAR
    t_tocar = tela();
    lv_obj_t *l;
    l_hora = texto(t_tocar, &rn_44, TEXTO, "--:--");
    lv_obj_set_pos(l_hora, 14, 13);
    l_data = texto(t_tocar, &rn_16, TEXTO, "RadioNet");
    lv_obj_set_pos(l_data, 150, 12);
    l_wifi = texto(t_tocar, &rn_16, SUAVE, "");
    lv_obj_set_pos(l_wifi, 150, 34);
    botao(t_tocar, 262, 8, 50, 48, &rn_20, LV_SYMBOL_SETTINGS, false, c_def);

    l_num = texto(t_tocar, &rn_16, SUAVE, "");
    lv_obj_set_pos(l_num, 16, 68);
    l_nome = texto(t_tocar, &rn_28, TEXTO, "");
    lv_label_set_long_mode(l_nome, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(l_nome, 16, 88);
    lv_obj_set_size(l_nome, 288, 76);
    l_mus = texto(t_tocar, &rn_20, COR, "");
    lv_label_set_long_mode(l_mus, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(l_mus, 16, 164);
    lv_obj_set_size(l_mus, 288, 54);

    esp = lv_obj_create(t_tocar);
    lv_obj_remove_style_all(esp);
    lv_obj_set_pos(esp, 18, 226);
    lv_obj_set_size(esp, 284, 70);
    lv_obj_clear_flag(esp, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(esp, c_desenhar, LV_EVENT_DRAW_MAIN, NULL);

    botao(t_tocar, 16, 308, 88, 64, &rn_28, LV_SYMBOL_PREV, false, c_ant);
    lv_obj_t *b = botao(t_tocar, 116, 308, 88, 64, &rn_28, LV_SYMBOL_STOP, true, c_play);
    l_play = lv_obj_get_child(b, 0);
    botao(t_tocar, 216, 308, 88, 64, &rn_28, LV_SYMBOL_NEXT, false, c_prox);

    l_vol = texto(t_tocar, &rn_16, SUAVE, "");
    lv_obj_set_pos(l_vol, 16, 384);
    s_vol = barra(t_tocar, 96, 387, 196, 0, 100, radio_volume_atual(), c_vol);
    por_vol(radio_volume_atual());
    botao(t_tocar, 16, 416, 126, 54, &rn_20, LV_SYMBOL_LIST "  Rádios", false, c_lista);
    botao(t_tocar, 152, 416, 152, 54, &rn_20, "Equalizador", false, c_tela_eq);
    tela_eq();

    // LISTA
    t_lista = tela();
    botao(t_lista, 8, 4, 120, 46, &rn_20, LV_SYMBOL_LEFT " Voltar", false, c_voltar);
    l = texto(t_lista, &rn_20, TEXTO, "Rádios");
    lv_obj_align(l, LV_ALIGN_TOP_RIGHT, -16, 15);
    cx_lista = lv_obj_create(t_lista);
    lv_obj_set_pos(cx_lista, 0, 56);
    lv_obj_set_size(cx_lista, 320, 424);
    lv_obj_set_style_bg_opa(cx_lista, 0, 0);
    lv_obj_set_style_border_width(cx_lista, 0, 0);
    lv_obj_set_style_radius(cx_lista, 0, 0);
    lv_obj_set_style_pad_all(cx_lista, 8, 0);
    lv_obj_set_style_pad_row(cx_lista, 8, 0);
    lv_obj_set_style_width(cx_lista, 6, LV_PART_SCROLLBAR);
    lv_obj_set_flex_flow(cx_lista, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(cx_lista, LV_DIR_VER);

    // AJUSTES
    t_def = tela();
    botao(t_def, 8, 4, 120, 46, &rn_20, LV_SYMBOL_LEFT " Voltar", false, c_voltar);
    l = texto(t_def, &rn_20, TEXTO, "Ajustes");
    lv_obj_align(l, LV_ALIGN_TOP_RIGHT, -16, 15);
    l = texto(t_def, &rn_20, TEXTO, "Brilho da tela");
    lv_obj_set_pos(l, 16, 76);
    barra(t_def, 28, 118, 264, 10, 100, num_ler("brilho", 80), c_brilho);
    int fu = num_ler("fuso", 0);
    b = botao(t_def, 16, 156, 288, 56, &rn_20, fusos[fu >= 0 && fu < 3 ? fu : 0], false, c_fuso);
    l_fuso = lv_obj_get_child(b, 0);
    b = botao(t_def, 16, 224, 288, 56, &rn_20, LV_SYMBOL_REFRESH "  Atualizar lista", false, c_atualizar);
    l_atual = lv_obj_get_child(b, 0);
    botao(t_def, 16, 292, 288, 56, &rn_20, LV_SYMBOL_WIFI "  Wi-Fi e código da lista", false, c_wifi);
    l_def = texto(t_def, &rn_16, SUAVE, "");
    lv_obj_set_width(l_def, 288);
    lv_obj_set_pos(l_def, 16, 368);
    lv_obj_set_style_text_line_space(l_def, 8, 0);

    lv_timer_create(atualizar, 300, NULL);
    lv_timer_create(barras, 60, NULL);
    atualizar(NULL);
    lv_scr_load(t_tocar);
}

void ui_config(void)
{
    lv_obj_t *t = tela();
    lv_obj_t *l = texto(t, &rn_28, TEXTO, "Configurar");
    lv_obj_set_pos(l, 16, 14);
    l = texto(t, &rn_20, TEXTO, "1. No celular, ligue ao Wi-Fi:");
    lv_obj_set_pos(l, 16, 60);
    l = texto(t, &rn_28, COR, AP_NOME);
    lv_obj_set_pos(l, 16, 88);
    l = texto(t, &rn_20, TEXTO, "Senha:  " AP_SENHA);
    lv_obj_set_pos(l, 16, 124);
    static const char q[] = "WIFI:T:WPA;S:" AP_NOME ";P:" AP_SENHA ";;";
    lv_obj_t *c = lv_qrcode_create(t, 150, lv_color_black(), lv_color_white());
    lv_qrcode_update(c, q, sizeof q - 1);
    lv_obj_set_style_border_color(c, lv_color_white(), 0);
    lv_obj_set_style_border_width(c, 8, 0);
    lv_obj_align(c, LV_ALIGN_TOP_MID, 0, 164);
    l = texto(t, &rn_16, SUAVE, "ou aponte a câmera ao código");
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, 338);
    l = texto(t, &rn_20, TEXTO, "2. Abra no navegador:");
    lv_obj_set_pos(l, 16, 374);
    l = texto(t, &rn_28, COR, "192.168.4.1");
    lv_obj_set_pos(l, 16, 402);
    l = texto(t, &rn_16, SUAVE, "RadioNet telinha " VERSAO);
    lv_obj_set_pos(l, 16, 450);
    lv_scr_load(t);
}
