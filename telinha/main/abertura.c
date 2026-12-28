// Abertura: um rádio antigo a acender. A luz do dial aquece, o ponteiro corre da Europa ao Brasil
// e para no lugar da rádio escolhida; o chiado vira onda limpa e o nome acende.
// Tudo é calculado a partir do tempo passado: se faltar um quadro, a animação não se atrasa.
#include "abertura.h"
#include "comum.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#if PLACA == 28
#define M(grande, pequena) (pequena)   // medida em cada placa
#define rn_16 p_12
#define rn_20 p_14
#else
#define M(grande, pequena) (grande)
#endif
LV_FONT_DECLARE(rn_16);
LV_FONT_DECLARE(rn_20);
LV_IMG_DECLARE(ab_nome);
LV_IMG_DECLARE(ab_brilho);

#define T_CORRE  550     // o ponteiro arranca
#define T_VOLTA  1500    // chegou ao fim da escala
#define T_ACHOU  2350    // sintonizado
#define T_FIM    4300
#define ONDA_N   61

static const char *const EUROPA[] = {"Lisboa", "Madrid", "Paris", "Berlin", "Milano"};   // em pé só cabem as primeiras
static const char *const BRASIL[] = {"Belém", "Itumbiara", "São Paulo", "Goiânia"};
static int s_ne, s_nb;   // quantas cidades cabem

static lv_obj_t *s_t, *s_dial, *s_nome, *s_brilho, *s_onda, *s_radio, *s_conta, *s_depois;
static lv_timer_t *s_tm;
static lv_color_t s_cor, s_fundo;
static uint32_t s_t0;
static int s_luz, s_x, s_alvo, s_w, s_h;   // luz do dial 0-255, ponteiro, largura e altura do dial
static bool s_fechou;
static lv_coord_t s_y[ONDA_N];
static uint32_t s_r = 0x2F6E2B1;

static float limite(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float suave(float v) { v = limite(v); return v * v * (3 - 2 * v); }
static float entre(int t, int a, int b) { return limite((float)(t - a) / (b - a)); }
static int acaso(int n) { s_r = s_r * 1103515245u + 12345u; return (int)((s_r >> 16) % (unsigned)n); }
static lv_color_t mistura(lv_color_t a, lv_color_t b, int f) { return lv_color_mix(a, b, f < 0 ? 0 : f > 255 ? 255 : f); }

// Lugar de uma cidade na escala (em pixels dentro do dial)
static int lugar(int i, int n) { return s_w * (2 * i + 1) / (2 * n); }

static void escrever(lv_draw_ctx_t *c, const char *t, int x, int y, lv_color_t cor)
{
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.font = &rn_16;
    d.color = cor;
    d.align = LV_TEXT_ALIGN_CENTER;
    lv_area_t a = {x - 60, y, x + 60, y + 20};
    lv_draw_label(c, &d, &a, t, NULL);
}

static void rect(lv_draw_ctx_t *c, int x1, int y1, int x2, int y2, lv_color_t cor, int opa)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = cor;
    d.bg_opa = (lv_opa_t)opa;
    lv_area_t a = {x1, y1, x2, y2};
    lv_draw_rect(c, &d, &a);
}

static void ev_dial(lv_event_t *e)
{
    lv_draw_ctx_t *c = lv_event_get_draw_ctx(e);
    lv_area_t k;
    lv_obj_get_coords(s_dial, &k);
    const lv_color_t branco = lv_color_white(), apagado = mistura(s_cor, s_fundo, 34);
    const int meio = k.y1 + s_h / 2;
    // traços: três tamanhos, mais acesos perto do ponteiro
    rect(c, k.x1 + 10, meio, k.x2 - 10, meio, mistura(s_cor, apagado, s_luz * 170 / 255), 255);
    for (int i = 0, x = 12; x < s_w - 10; i++, x += 7) {
        int m = i % 10 == 0 ? M(11, 8) : i % 5 == 0 ? M(8, 6) : M(4, 3);
        int p = 255 - LV_ABS(x - s_x) * 7;
        lv_color_t cor = mistura(s_cor, apagado, s_luz * 190 / 255);
        if (p > 0) cor = mistura(branco, cor, p * s_luz / 255 * 3 / 4);
        rect(c, k.x1 + x, meio - m, k.x1 + x, meio + m, cor, 255);
    }
    // cidades: acendem quando o ponteiro passa
    for (int l = 0; l < 2; l++) {
        int n = l ? s_nb : s_ne;
        for (int i = 0; i < n; i++) {
            int x = lugar(i, n), p = 255 - LV_ABS(x - s_x) * 5;
            lv_color_t cor = mistura(s_cor, apagado, s_luz * 200 / 255);
            if (p > 0) cor = mistura(branco, cor, p * s_luz / 255);
            escrever(c, l ? BRASIL[i] : EUROPA[i], k.x1 + x, l ? k.y2 - M(29, 22) : k.y1 + M(9, 7), cor);
        }
    }
    // ponteiro com o seu halo
    if (s_luz > 40) {
        static const uint8_t larg[] = {22, 15, 9, 5}, op[] = {16, 22, 34, 60};
        for (int i = 0; i < 4; i++) rect(c, k.x1 + s_x - larg[i], k.y1 + 3, k.x1 + s_x + larg[i], k.y2 - 3, s_cor, op[i] * s_luz / 255);
        rect(c, k.x1 + s_x - 1, k.y1 + 3, k.x1 + s_x + 1, k.y2 - 3, mistura(branco, s_cor, 215), s_luz);
    }
}

static void ev_onda(lv_event_t *e)
{
    lv_draw_ctx_t *c = lv_event_get_draw_ctx(e);
    lv_area_t k;
    lv_obj_get_coords(s_onda, &k);
    int w = lv_area_get_width(&k), meio = (k.y1 + k.y2) / 2;
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.width = 3;
    d.round_start = d.round_end = 1;
    for (int i = 0; i + 1 < ONDA_N; i++) {
        lv_point_t a = {k.x1 + i * (w - 1) / (ONDA_N - 1), meio + s_y[i]}, b = {k.x1 + (i + 1) * (w - 1) / (ONDA_N - 1), meio + s_y[i + 1]};
        int borda = LV_MIN(i, ONDA_N - 2 - i) * 24;      // some nas pontas
        d.color = mistura(s_cor, s_fundo, LV_MIN(borda, 255) * s_luz / 255);
        lv_draw_line(c, &d, &a, &b);
    }
}

static void fechar(void)
{
    if (s_fechou) return;
    s_fechou = true;
    lv_timer_del(s_tm);
    lv_scr_load_anim(s_depois, LV_SCR_LOAD_ANIM_FADE_ON, 280, 0, true);
}

static void ev_toque(lv_event_t *e) { fechar(); }

static void passo(lv_timer_t *tm)
{
    int t = (int)lv_tick_elaps(s_t0);
    if (t >= T_FIM) { fechar(); return; }
    // a luz aquece como uma lâmpada antiga: duas falhas e depois firme
    float luz = suave(entre(t, 60, 620));
    if (t > 150 && t < 200) luz *= .35f;
    if (t > 270 && t < 310) luz *= .55f;
    s_luz = (int)(luz * 255);
    lv_color_t vidro = mistura(s_cor, s_fundo, 6 + s_luz * 30 / 255), vidro2 = mistura(s_cor, s_fundo, 6 + s_luz * 74 / 255);
    lv_obj_set_style_bg_color(s_dial, vidro, 0);
    lv_obj_set_style_bg_grad_color(s_dial, vidro2, 0);
    lv_obj_set_style_border_color(s_dial, mistura(s_cor, s_fundo, 40 + s_luz * 90 / 255), 0);

    static radio_t r;
    radio_estado(&r);
    if (t < T_VOLTA && r.n > 0) s_alvo = 18 + (s_w - 36) * r.idx / LV_MAX(r.n - 1, 1);   // o lugar desta rádio na lista
    // ponteiro: corre até ao fim, volta e acerta com um balanço que morre
    if (t < T_VOLTA) s_x = 14 + (int)((s_w - 28) * suave(entre(t, T_CORRE, T_VOLTA)));
    else {
        float q = (float)(t - T_VOLTA) / 1000;
        s_x = s_alvo + (int)((s_w - 14 - s_alvo) * expf(-5.2f * q) * cosf(7.5f * q));
        s_x = LV_CLAMP(12, s_x, s_w - 12);
    }
    lv_obj_invalidate(s_dial);

    // onda: chiado enquanto procura, seno limpo quando acha
    float limpo = suave(entre(t, T_ACHOU - 450, T_ACHOU + 150)), sobe = suave(entre(t, 400, 800));
    float pulso = 1 + .55f * expf(-(float)LV_ABS(t - T_ACHOU - 80) / 220);
    float amp = lv_obj_get_height(s_onda) * .36f;
    for (int i = 0; i < ONDA_N; i++) {
        float u = (float)i / (ONDA_N - 1), env = sinf(3.14159f * u);
        float ruido = (acaso(201) - 100) / 100.f * amp * (.55f + .45f * sinf(t * .011f + u * 9));
        float seno = sinf(u * 6.2832f * 3 - t * .0075f) * (.72f + .28f * sinf(u * 6.2832f * 1.5f + t * .003f)) * amp * pulso;
        s_y[i] = (lv_coord_t)(sobe * env * (ruido * (1 - limpo) + seno * limpo));
    }
    lv_obj_invalidate(s_onda);

    // o nome: letras apagadas que acendem com um clarão
    float ac = suave(entre(t, T_ACHOU, T_ACHOU + 260)), clarao = t < T_ACHOU ? 0 : expf(-(float)(t - T_ACHOU) / 320);
    lv_obj_set_style_img_recolor(s_nome, mistura(lv_color_white(), mistura(s_cor, s_fundo, 28 + s_luz * 34 / 255), (int)(ac * 255)), 0);
    lv_obj_set_style_img_opa(s_brilho, (lv_opa_t)(ac * (150 + 105 * clarao)), 0);

    if (t >= T_ACHOU + 150) {
        char b[24] = "";
        if (r.n > 0) snprintf(b, sizeof b, "%d de %d", r.idx + 1, r.n);
        if (strcmp(lv_label_get_text(s_radio), r.nome)) lv_label_set_text(s_radio, r.nome);
        if (strcmp(lv_label_get_text(s_conta), b)) lv_label_set_text(s_conta, b);
        int f = (int)(suave(entre(t, T_ACHOU + 150, T_ACHOU + 550)) * 255);
        lv_obj_set_style_text_color(s_radio, mistura(lv_color_white(), s_fundo, f), 0);
        lv_obj_set_style_text_color(s_conta, mistura(s_cor, s_fundo, f), 0);
    }
}

static lv_obj_t *caixa(int x, int y, int w, int h)
{
    lv_obj_t *o = lv_obj_create(s_t);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static lv_obj_t *linha(const lv_font_t *f, int y, int w)
{
    lv_obj_t *l = lv_label_create(s_t);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_size(l, w, lv_font_get_line_height(f));
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    lv_label_set_text(l, "");
    return l;
}

void abertura(lv_color_t cor, lv_color_t fundo, lv_obj_t *depois)
{
    const int W = lv_disp_get_hor_res(NULL), H = lv_disp_get_ver_res(NULL);
    const bool deit = W > H;
    s_cor = cor;
    s_fundo = lv_color_darken(fundo, 90);
    s_depois = depois;
    s_fechou = false;
    s_luz = 0;
    s_t = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s_t, s_fundo, 0);
    lv_obj_clear_flag(s_t, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(s_t, ev_toque, LV_EVENT_CLICKED, NULL);

    const int yn = deit ? 2 : M(48, 26), yd = deit ? M(124, 94) : M(186, 122), yo = deit ? M(232, 174) : M(316, 208), yr = deit ? M(286, 215) : M(398, 266);
    s_brilho = lv_img_create(s_t);
    lv_img_set_src(s_brilho, &ab_brilho);
    lv_obj_set_style_img_recolor(s_brilho, cor, 0);
    lv_obj_set_style_img_recolor_opa(s_brilho, LV_OPA_COVER, 0);
    lv_obj_set_style_img_opa(s_brilho, 0, 0);
    lv_obj_align(s_brilho, LV_ALIGN_TOP_MID, 0, yn);
    s_nome = lv_img_create(s_t);
    lv_img_set_src(s_nome, &ab_nome);
    lv_obj_set_style_img_recolor_opa(s_nome, LV_OPA_COVER, 0);
    lv_obj_align(s_nome, LV_ALIGN_TOP_MID, 0, yn);

    s_w = W - (deit ? 40 : 16);
    s_h = M(100, 76);
    s_ne = deit ? 5 : 4;
    s_nb = deit ? 4 : 3;
    s_x = 14;
    s_alvo = s_w / 2;
    s_dial = caixa((W - s_w) / 2, yd, s_w, s_h);
    lv_obj_set_style_bg_opa(s_dial, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_grad_dir(s_dial, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_radius(s_dial, 10, 0);
    lv_obj_set_style_border_width(s_dial, 2, 0);
    lv_obj_add_event_cb(s_dial, ev_dial, LV_EVENT_DRAW_MAIN_END, NULL);
    s_onda = caixa((W - s_w) / 2, yo, s_w, deit ? M(48, 36) : M(70, 48));
    lv_obj_add_event_cb(s_onda, ev_onda, LV_EVENT_DRAW_MAIN, NULL);
    s_conta = linha(&rn_16, deit ? yr + 2 : yr, W - 24);
    s_radio = linha(&rn_20, deit ? yr : yr + M(24, 18), deit ? W - M(200, 150) : W - 24);
    if (deit) {   // a contagem fica ao lado, à direita
        lv_obj_set_width(s_conta, 80);
        lv_obj_align(s_conta, LV_ALIGN_TOP_RIGHT, -14, yr + 2);
        lv_obj_set_style_text_align(s_conta, LV_TEXT_ALIGN_RIGHT, 0);
    }
    s_t0 = lv_tick_get();
    s_tm = lv_timer_create(passo, 33, NULL);
    passo(s_tm);
    lv_scr_load(s_t);
}
