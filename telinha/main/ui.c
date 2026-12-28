// Telas da telinha (LVGL 8.3), em medidas de 320 x 480 em pé ou 480 x 320 deitada; tela.h encolhe-as na placa pequena. Só usa funções de comum.h, para se poder simular no PC.
#include "comum.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "lvgl.h"
#include "dsp.h"
#include "fio.h"
#include "abertura.h"
#include "tela.h"
#include "pinos.h"

#define LUPA "\xEF\x80\x82"
#define CORACAO "\xEF\x80\x84"

// Cores à escolha em Ajustes > Tela e cores
static const uint32_t c_cor[8] = {0xFF9A1F, 0xFFD21F, 0x3DDC6B, 0x2FD3E6, 0x5AA2FF, 0xFF6FB1, 0xFF5A4D, 0xEDEDED};
static const char *const c_fnome[4] = {"Preto", "Cinza", "Azul", "Vinho"};
static const uint32_t c_fundo[4][3] = {   // fundo, botões, trilhos
    {0x08090B, 0x23262B, 0x45484E}, {0x24272C, 0x3A3E45, 0x5C616A}, {0x081428, 0x16294A, 0x34507E}, {0x1E080E, 0x3E1520, 0x6B3040}};
static int i_cor, i_fundo;
static bool deitada;
#define D(pe, deit) (deitada ? (deit) : (pe))   // medida em pé, medida deitada
#if PLACA == 28
#define PQ(normal, pequena) (pequena)           // onde encolher não chega: as letras encolhem menos do que o resto
#else
#define PQ(normal, pequena) (normal)
#endif
#define COR     lv_color_hex(c_cor[i_cor])
#define FUNDO   lv_color_hex(c_fundo[i_fundo][0])
#define CARTAO  lv_color_hex(c_fundo[i_fundo][1])
#define TRILHO  lv_color_hex(c_fundo[i_fundo][2])
#define TEXTO   lv_color_hex(0xFFFFFF)
#define SUAVE   lv_color_hex(0xBCBCBC)
#define ESCURO  lv_color_hex(0x140E04)
#define MAU     lv_color_hex(0xFF8A7D)
#define AMADA   lv_color_hex(0xFF3355)   // coração cheio
#define POR_AMAR lv_color_hex(0x8A8F98)

static lv_obj_t *t_tocar, *t_lista, *t_def, *t_eq, *t_cor, *t_busca, *caixa;
static lv_obj_t *l_wifi, *l_hora, *l_data, *l_num, *l_nome, *l_mus, *l_play, *l_vol, *s_vol;
static lv_obj_t *cx_lista, *l_def, *l_atual, *l_fuso, *l_saida, *l_fio, *esp;
static lv_obj_t *s_eq[EQ_N], *l_eq[EQ_N];
static uint8_t alt[BARRAS], pico[BARRAS];
static unsigned v_lista = ~0u;
static int marcada = -1, linhas;
static char aviso[110];                // mensagem que fica uns segundos no lugar da música
static uint32_t aviso_t;
static lv_obj_t *b_guardar, *b_tirar, *l_prog, *cx_busca, *teclas, *l_txt, *l_pais;
static char b_txt[40];                 // o que se escreveu na busca
static int i_pais, guardar_ant = -1;
static unsigned v_busca = ~0u;
static lv_obj_t *b_fav, *l_fav, *b_so, *b_todas;
static int fav_ant = -1, fav_idx = -2;  // estado do coração; rádio a que diz respeito
static unsigned v_fav = ~0u;
static bool e_fav;
static int era_mau = -1, wifi_ant = -1, bt_ant = 0;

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
    lv_obj_set_style_bg_color(b, forte ? lv_color_darken(COR, 60) : TRILHO, LV_STATE_PRESSED);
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
    lv_obj_set_style_bg_color(s, TRILHO, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s, COR, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s, COR, LV_PART_KNOB);
    lv_obj_set_style_pad_all(s, 7, LV_PART_KNOB);
    lv_obj_add_event_cb(s, cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(s, cb, LV_EVENT_RELEASED, NULL);
    return s;
}

static lv_obj_t *rolar(lv_obj_t *p, int y, int h)   // coluna que se arrasta com o dedo
{
    lv_obj_t *c = lv_obj_create(p);
    lv_obj_set_pos(c, 0, y);
    lv_obj_set_size(c, D(320, 480), h);
    lv_obj_set_style_bg_opa(c, 0, 0);
    lv_obj_set_style_border_width(c, 0, 0);
    lv_obj_set_style_radius(c, 0, 0);
    lv_obj_set_style_pad_all(c, 8, 0);
    lv_obj_set_style_pad_row(c, 8, 0);
    lv_obj_set_style_width(c, 6, LV_PART_SCROLLBAR);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(c, LV_DIR_VER);
    return c;
}

// Enquanto a abertura se desvanece (0,3 s), o LVGL 8.3 rebenta se se pedir outra tela: espera-se que acabe.
static bool a_trocar(void) { return lv_disp_get_default()->scr_to_load != NULL; }
static void ir(lv_obj_t *t) { if (!a_trocar()) lv_scr_load(t); }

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
    if (lv_event_get_code(e) == LV_EVENT_RELEASED) radio_volume_guardar();
}

static void c_brilho(lv_event_t *e)
{
    int v = lv_slider_get_value(lv_event_get_target(e));
    ui_brilho(v);
    if (lv_event_get_code(e) == LV_EVENT_RELEASED) num_gravar("brilho", v);
}

static void avisar(const char *t)
{
    snprintf(aviso, sizeof aviso, "%s", t);
    aviso_t = lv_tick_get();
    por(l_mus, aviso);
}

static void c_guardar(lv_event_t *e)
{
    radio_t r;
    radio_estado(&r);
    if (!r.avulsa) return;
    if (!radio_guardar()) {
        avisar(lista_total() - lista_do_app() >= MINHAS_MAX ? "A telinha já tem 30 rádios guardadas. Tire uma primeiro." : "Não deu para guardar. Tente outra vez.");
        return;
    }
    char t[80];
    radio_estado(&r);
    snprintf(t, sizeof t, "Guardada na lista: é a n.º %d", r.idx + 1);
    avisar(t);
}

static void c_nao(lv_event_t *e) { if (caixa) { lv_obj_del_async(caixa); caixa = NULL; } }
static void perguntar(lv_obj_t *t, const char *q, const char *sim, lv_event_cb_t cb)
{
    if (caixa) return;
    caixa = lv_obj_create(t);
    lv_obj_set_size(caixa, 288, 230);
    lv_obj_center(caixa);
    lv_obj_set_style_bg_color(caixa, TRILHO, 0);
    lv_obj_set_style_border_width(caixa, 0, 0);
    lv_obj_set_style_radius(caixa, 16, 0);
    lv_obj_set_style_pad_all(caixa, 16, 0);
    lv_obj_clear_flag(caixa, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *l = texto(caixa, &rn_20, TEXTO, q);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, 256);
    botao(caixa, 0, 138, 122, 60, &rn_20, "Cancelar", false, c_nao);
    botao(caixa, 134, 138, 122, 60, &rn_20, sim, true, cb);
}

// O coração da rádio que está a tocar. Uma rádio achada na busca é guardada primeiro.
static void c_fav(lv_event_t *e)
{
    radio_t r;
    radio_estado(&r);
    if (r.avulsa) { c_guardar(e); radio_estado(&r); if (r.avulsa) return; }
    if (!r.n) { avisar("Ponha primeiro a lista do app na telinha."); return; }
    int f = fav_trocar(r.idx);
    avisar(f == 1 ? "Posta nas favoritas." : f == 0 ? "Tirada das favoritas." : "Não deu. Tente outra vez.");
}

static char a_tirar[LISTA_NOME];
static void c_tirar_sim(lv_event_t *e)
{
    c_nao(e);
    radio_t r;
    radio_estado(&r);
    if (!r.minha || strcmp(r.nome, a_tirar)) return;   // entretanto mudou de rádio
    radio_tirar();
    radio_estado(&r);
    avisar(r.avulsa ? "Tirada da lista. Para voltar atrás, toque em Guardar." : "Não deu para tirar. Tente outra vez.");
}
static void c_tirar(lv_event_t *e)
{
    radio_t r;
    char t[120];
    radio_estado(&r);
    if (!r.minha) return;
    strcpy(a_tirar, r.nome);
    bool aqui = lista_so_aqui(r.idx);
    snprintf(t, sizeof t, aqui ? "Tirar da lista: %s?" : "Apagar: %s? Sai também da lista dos telefones.", r.nome);
    perguntar(t_tocar, t, aqui ? "Tirar" : "Apagar", c_tirar_sim);
}

// ------------------------------------------------------------ barras do som
// Tocar no gráfico troca as cores: luzes de aparelhagem, arco-íris ou a cor da tela.
enum { B_LUZES, B_ARCO, B_COR, B_ESTILOS };
static int i_barras;

static void c_barras(lv_event_t *e)
{
    static const char *const n[] = {"verde, amarelo e vermelho", "arco-íris", "a cor da tela"};
    char t[60];
    i_barras = (i_barras + 1) % B_ESTILOS;
    num_gravar("barras", i_barras);
    snprintf(t, sizeof t, "Gráfico: %s", n[i_barras]);
    avisar(t);
    lv_obj_invalidate(esp);
}

#if PLACA == 28
#define GR_P D(13, 6)              // de barra a barra
#define GR_L D(9, 4)               // largura
#define GR_Q 5                     // altura de cada quadradinho com o intervalo
#else
#define GR_P D(18, 9)
#define GR_L D(13, 6)
#define GR_Q 6
#endif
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
        lv_area_t a = {.x1 = c.x1 + i * GR_P, .x2 = c.x1 + i * GR_P + GR_L};
        d.bg_color = COR;
        a.y2 = c.y2;
        a.y1 = c.y2 - 2 - alt[i] * (h - 6) / 100;
        if (i_barras == B_LUZES) {   // quadradinhos: verde em baixo, amarelo e vermelho no alto
            const int topo = a.y1;
            // a música anda quase sempre a meia altura: as cores quentes começam cedo
            static const uint32_t cs[] = {0x22D45A, 0x7FDD2E, 0xC8E020, 0xFFD21F, 0xFFB01F, 0xFF8A1F, 0xFF5F26, 0xFF3B30};
            d.radius = 0;
            for (int y = c.y2; y >= topo + 1 || y == c.y2; y -= GR_Q) {
                int f = (c.y2 - y) * 100 / h;
                d.bg_color = lv_color_hex(cs[f < 12 ? 0 : LV_MIN((f - 12) / 6 + 1, 7)]);
                a.y2 = y;
                a.y1 = LV_MAX(y - GR_Q + 2, topo);
                lv_draw_rect(dc, &d, &a);
            }
        } else {
            if (i_barras == B_ARCO) d.bg_color = lv_color_hsv_to_rgb(i * 300 / (BARRAS - 1), 82, 100);
            lv_draw_rect(dc, &d, &a);
        }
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
static int8_t eq_v[EQ_N];
static void eq_por(int i, int v, bool guardar)
{
    eq_v[i] = v;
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

void ui_eq_ler(int8_t v[EQ_N]) { memcpy(v, eq_v, EQ_N); }
void ui_eq(int i, int v, bool guardar)
{
    if (i < 0 || i >= EQ_N) return;
    v = LV_CLAMP(-10, v, 10);
    ui_prender(true);
    if (!lv_slider_is_dragged(s_eq[i])) lv_slider_set_value(s_eq[i], v, LV_ANIM_OFF);
    eq_por(i, v, guardar);
    ui_prender(false);
}

static void pronto(int n)
{
    static const int8_t g[6][EQ_N] = {{0, 0, 0, 0, 0}, {3, 1, 2, 4, 3}, {-6, -1, 4, 5, 0}, {8, 5, 0, 0, 1}, {0, 0, 0, 4, 8}, {4, 1, -2, -5, -8}};
    if (n < 0 || n > 5) return;
    for (int i = 0; i < EQ_N; i++) { lv_slider_set_value(s_eq[i], g[n][i], LV_ANIM_OFF); eq_por(i, g[n][i], true); }
}
void ui_eq_pronto(int n) { ui_prender(true); pronto(n); ui_prender(false); }
static void c_pronto(lv_event_t *e) { pronto((int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e))); }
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
        int x = 34 + i * D(63, 52), v = num_ler(k, 0);
        l_eq[i] = texto(t_eq, &rn_20, COR, "");
        lv_obj_set_width(l_eq[i], 60);
        lv_obj_set_style_text_align(l_eq[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(l_eq[i], x - 30, D(66, 58));
        lv_obj_t *b = s_eq[i] = barra(t_eq, x - 8, D(110, 98), 16, -10, 10, v, c_voltar);
        lv_obj_remove_event_cb(b, c_voltar);
        lv_obj_remove_event_cb(b, c_voltar);
        lv_obj_set_size(b, 16, D(184, 176));
        lv_bar_set_mode(b, LV_BAR_MODE_SYMMETRICAL);
        lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLL_CHAIN);
        lv_obj_add_event_cb(b, c_eq, LV_EVENT_VALUE_CHANGED, (void *)(intptr_t)i);
        lv_obj_add_event_cb(b, c_eq, LV_EVENT_RELEASED, (void *)(intptr_t)i);
        l = texto(t_eq, &rn_16, SUAVE, f[i]);
        lv_obj_set_width(l, 60);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(l, x - 30, D(312, 292));
        eq_por(i, v, false);
    }
    for (int i = 0; i < 6; i++) {
        lv_obj_t *b = deitada ? botao(t_eq, 280 + i % 2 * 98, 62 + i / 2 * 84, 90, 76, &rn_20, n[i], false, c_pronto)
                              : botao(t_eq, 12 + i % 3 * 101, 348 + i / 3 * 64, 94, 56, &rn_20, n[i], false, c_pronto);
        lv_obj_set_user_data(b, (void *)(intptr_t)i);
    }
}

static const char *const saidas[3] = {"Som: Pioneer, se houver", "Som: só alto-falante", "Som: só Pioneer"};
static void c_saida(lv_event_t *e)
{
    int i = (num_ler("saida", 0) + 1) % 3;
    num_gravar("saida", i);
    lig_saida(i);
    por(l_saida, saidas[i]);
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
static void c_programa(lv_event_t *e) { if (atualizar_pronta()) atualizar_reiniciar(); else atualizar_ja(); }

static void c_sim(lv_event_t *e) { pedir_config(); }
static lv_obj_t *t_cod;
static void c_wifi(lv_event_t *e)
{
    perguntar(t_cod, "A rádio para e a tela reinicia para configurar pela página do telefone.", "Continuar", c_sim);
}

// ------------------------------------------------------------ tela e cores
static void montar(bool nas_cores);
static void refazer(void *x) { montar(true); }
static void c_por_cor(lv_event_t *e)
{
    i_cor = (int)(intptr_t)lv_event_get_user_data(e);
    num_gravar("cor", i_cor);
    lv_async_call(refazer, NULL);
}
static void c_por_fundo(lv_event_t *e)
{
    i_fundo = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
    num_gravar("fundo", i_fundo);
    lv_async_call(refazer, NULL);
}
static void girar(void *x)
{
    ui_girar(num_ler("girar", 0));
    montar(true);
}
static void c_girar(lv_event_t *e)   // cada toque, um quarto de volta
{
    num_gravar("girar", (num_ler("girar", 0) + 1) & 3);
    lv_async_call(girar, NULL);
}
static void c_tela_cor(lv_event_t *e) { ir(t_cor); }

static void tela_cor(void)
{
    t_cor = tela();
    botao(t_cor, 8, 4, 120, 46, &rn_20, LV_SYMBOL_LEFT " Voltar", false, c_def);
    botao(t_cor, D(136, 296), 4, 176, 46, &rn_20, LV_SYMBOL_REFRESH "  Girar a tela", true, c_girar);
    lv_obj_t *l = texto(t_cor, &rn_20, TEXTO, "Brilho");
    lv_obj_set_pos(l, 16, D(68, 64));
    barra(t_cor, D(28, 108), D(106, 69), D(264, 344), 10, 100, num_ler("brilho", 80), c_brilho);
    l = texto(t_cor, &rn_20, TEXTO, "Cor");
    lv_obj_set_pos(l, 16, D(142, 100));
    for (int i = 0; i < 8; i++) {
        lv_obj_t *b = lv_btn_create(t_cor);
        if (deitada) lv_obj_set_pos(b, 16 + i * 57, 130);
        else lv_obj_set_pos(b, 16 + i % 4 * 74, 172 + i / 4 * 68);
        lv_obj_set_size(b, D(66, 49), 60);
        lv_obj_set_style_radius(b, 14, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(c_cor[i]), 0);
        lv_obj_add_event_cb(b, c_por_cor, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        if (i == i_cor) lv_obj_center(texto(b, &rn_28, ESCURO, LV_SYMBOL_OK));
    }
    l = texto(t_cor, &rn_20, TEXTO, "Fundo");
    lv_obj_set_pos(l, 16, D(318, 206));
    for (int i = 0; i < 4; i++) {
        lv_obj_t *b = botao(t_cor, D(16 + i % 2 * 148, 16 + i * 114), D(348 + i / 2 * 64, 238), D(140, 106), D(56, 62), &rn_20, c_fnome[i], i == i_fundo, c_por_fundo);
        lv_obj_set_user_data(b, (void *)(intptr_t)i);
        if (i != i_fundo) lv_obj_set_style_bg_color(b, lv_color_hex(c_fundo[i][1]), 0);
        lv_obj_set_style_border_width(b, 2, 0);
        lv_obj_set_style_border_color(b, TRILHO, 0);
    }
}

// ------------------------------------------------------------ lista
static void c_linha(lv_event_t *e)
{
    radio_ir((int)(intptr_t)lv_event_get_user_data(e));
    ir(t_tocar);
}

static lv_obj_t *linha_de(int i)   // com só as favoritas à vista, a linha não é o número da rádio
{
    for (int k = 0; k < linhas; k++) {
        lv_obj_t *b = lv_obj_get_child(cx_lista, k);
        if (b && (int)(intptr_t)lv_obj_get_user_data(b) == i) return b;
    }
    return NULL;
}

static void por_coracao(lv_obj_t *l, bool f) { lv_obj_set_style_text_color(l, f ? AMADA : POR_AMAR, 0); }

static void c_fav_linha(lv_event_t *e)   // muda só este coração, sem perder o lugar na lista
{
    lv_obj_t *c = lv_event_get_target(e);
    int f = fav_trocar((int)(intptr_t)lv_obj_get_user_data(lv_obj_get_parent(c)));
    if (f >= 0) por_coracao(lv_obj_get_child(c, 0), f);
    if (f >= 0 && !fav_so()) v_fav = fav_versao(), fav_idx = -2;
}

static void por_so(void)
{
    for (int k = 0; k < 2; k++) {   // o botão aceso diz o que se está a ver
        lv_obj_t *b = k ? b_so : b_todas;
        bool s = fav_so() == (k == 1);
        lv_obj_set_style_bg_color(b, s ? COR : CARTAO, 0);
        lv_obj_set_style_text_color(lv_obj_get_child(b, 0), s ? ESCURO : TEXTO, 0);
    }
}

static void pintar(int i, bool sim)
{
    lv_obj_t *b = i >= 0 ? linha_de(i) : NULL;
    if (!b) return;
    lv_obj_set_style_bg_color(b, sim ? COR : CARTAO, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(b, 0), sim ? ESCURO : TEXTO, 0);
}

static void encher_lista(int n, int atual)
{
    static char url[LISTA_URL];
    const bool so = fav_so();
    lv_obj_clean(cx_lista);
    linhas = 0;
    for (int i = 0; i < n; i++) {
        char nome[LISTA_NOME], t[LISTA_NOME + 8];
        if (!lista_ler(i, nome, sizeof nome, url, sizeof url)) { snprintf(nome, sizeof nome, "?"); url[0] = 0; }
        bool f = fav_url(url);
        if (so && !f) continue;
        snprintf(t, sizeof t, "%d. %s", i + 1, nome);
        lv_obj_t *b = lv_btn_create(cx_lista);
        lv_obj_set_user_data(b, (void *)(intptr_t)i);
        lv_obj_set_style_pad_all(b, 0, 0);
        lv_obj_set_size(b, D(292, 452), 54);
        lv_obj_set_style_radius(b, 12, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_bg_color(b, CARTAO, 0);
        lv_obj_add_event_cb(b, c_linha, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        lv_obj_t *l = texto(b, &rn_20, TEXTO, t);
        lv_label_set_long_mode(l, LV_LABEL_LONG_CLIP);   // numa linha só, até onde couber
        lv_obj_set_size(l, D(218, 378), 26);
        lv_obj_align(l, LV_ALIGN_LEFT_MID, 14, 0);
        lv_obj_t *c = lv_obj_create(b);   // o coração tem uma zona larga, para o dedo
        lv_obj_remove_style_all(c);
        lv_obj_set_size(c, 56, 54);
        lv_obj_align(c, LV_ALIGN_RIGHT_MID, 0, 0);
        lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(c, c_fav_linha, LV_EVENT_CLICKED, NULL);
        l = texto(c, &rn_28, POR_AMAR, CORACAO);
        lv_obj_center(l);
        por_coracao(l, f);
        linhas++;
    }
    if (!linhas) {
        lv_obj_t *l = texto(cx_lista, &rn_20, SUAVE, n ? "Ainda não há favoritas. Toque no coração de uma rádio para a pôr aqui." : "Ainda não há lista. Ponha o código do app WebRádio em Ajustes > Código da lista.");
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(l, D(284, 444));
    }
    marcada = n ? atual : -1;
    pintar(marcada, true);
}

static void mostrar_marcada(void)
{
    lv_obj_t *b = marcada >= 0 ? linha_de(marcada) : NULL;
    if (b) { lv_obj_update_layout(cx_lista); lv_obj_scroll_to_view(b, LV_ANIM_OFF); }
}
static void c_lista(lv_event_t *e)
{
    ir(t_lista);
    mostrar_marcada();
}
static void c_so(lv_event_t *e)   // todas ou só as favoritas
{
    if (fav_so() == (lv_event_get_target(e) == b_so)) return;
    fav_so_por(!fav_so());
    por_so();
    v_fav = fav_versao();
    fav_idx = -2;
    radio_t r;
    radio_estado(&r);
    encher_lista(r.n, r.idx);
    mostrar_marcada();
}

// ------------------------------------------------------------ busca na internet
static const char *const p_nome[] = {"País: todos", "Brasil", "Portugal", "Espanha", "França", "Itália", "Alemanha"};
static const char *const p_cod[] = {"", "BR", "PT", "ES", "FR", "IT", "DE"};

static void por_txt(void)
{
    char t[48];
    snprintf(t, sizeof t, b_txt[0] ? "%s|" : "%s", b_txt[0] ? b_txt : "Nome ou estilo");
    por(l_txt, t);
    lv_obj_update_layout(l_txt);   // texto comprido: vê-se o fim
    lv_obj_align(l_txt, lv_obj_get_width(l_txt) > lv_obj_get_content_width(lv_obj_get_parent(l_txt)) ? LV_ALIGN_RIGHT_MID : LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_text_color(l_txt, b_txt[0] ? TEXTO : SUAVE, 0);
}

static void teclado(bool sim)
{
    if (sim) { lv_obj_clear_flag(teclas, LV_OBJ_FLAG_HIDDEN); lv_obj_set_height(cx_busca, D(86, 68)); }
    else { lv_obj_add_flag(teclas, LV_OBJ_FLAG_HIDDEN); lv_obj_set_height(cx_busca, D(368, 264)); }
}

static void procurar(void)
{
    while (b_txt[0] && b_txt[strlen(b_txt) - 1] == ' ') b_txt[strlen(b_txt) - 1] = 0;
    por_txt();
    if (strlen(b_txt) < 2) return;
    teclado(false);
    busca_pedir(b_txt, p_cod[i_pais]);
}

static void c_tecla(lv_event_t *e)
{
    uint16_t i = lv_btnmatrix_get_selected_btn(teclas);
    const char *k = i == LV_BTNMATRIX_BTN_NONE ? NULL : lv_btnmatrix_get_btn_text(teclas, i);
    if (!k) return;
    size_t n = strlen(b_txt);
    if (!strcmp(k, "Buscar")) { procurar(); return; }
    if (!strcmp(k, "Limpar")) b_txt[0] = 0;
    else if (!strcmp(k, LV_SYMBOL_BACKSPACE)) { if (n) b_txt[n - 1] = 0; }
    else if (n + 1 < 28) {
        char c = !strcmp(k, "espaço") ? ' ' : k[0];
        if (c != ' ' || n) { b_txt[n] = c; b_txt[n + 1] = 0; }
    }
    por_txt();
}
static void c_escrever(lv_event_t *e) { teclado(true); }
static void c_pais(lv_event_t *e)
{
    i_pais = (i_pais + 1) % (int)(sizeof p_cod / sizeof *p_cod);
    num_gravar("pais", i_pais);
    por(l_pais, p_nome[i_pais]);
    if (lv_obj_has_flag(teclas, LV_OBJ_FLAG_HIDDEN)) procurar();   // já havia resultados: refaz com o país novo
}

static void c_achada(lv_event_t *e)
{
    static achada_t a;
    if (!busca_ler((int)(intptr_t)lv_event_get_user_data(e), &a)) return;
    radio_avulsa(a.nome, a.url);
    ir(t_tocar);
}

static void c_busca(lv_event_t *e) { ir(t_busca); }

static void encher_busca(bsit_t sit, int n)
{
    static achada_t a;
    lv_obj_clean(cx_busca);
    lv_obj_scroll_to_y(cx_busca, 0, LV_ANIM_OFF);
    for (int i = 0; i < n && busca_ler(i, &a); i++) {
        lv_obj_t *b = lv_btn_create(cx_busca);
        lv_obj_set_size(b, D(292, 452), 62);
        lv_obj_set_style_radius(b, 12, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_pad_ver(b, 6, 0);
        lv_obj_set_style_bg_color(b, CARTAO, 0);
        lv_obj_set_style_bg_color(b, TRILHO, LV_STATE_PRESSED);
        lv_obj_add_event_cb(b, c_achada, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        lv_obj_t *l = texto(b, &rn_20, TEXTO, a.nome);
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_set_size(l, D(264, 424), 26);
        lv_obj_align(l, LV_ALIGN_TOP_LEFT, 0, 0);
        l = texto(b, &rn_16, SUAVE, a.info);
        lv_obj_align(l, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    }
    if (n) return;
    lv_obj_t *l = texto(cx_busca, &rn_20, sit == B_FALHOU ? MAU : SUAVE,
        sit == B_PROCURA ? "Procurando..." : sit == B_FALHOU ? "A busca não respondeu. Veja a internet e tente de novo." :
        sit == B_FEITA ? "Não achei nenhuma. Tente só uma palavra ou outro país." : "Escreva o nome da rádio ou um estilo, como sertanejo.");
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, D(288, 456));
}

static void teclado_pintar(lv_obj_t *t);
static void tela_busca(void)
{
    static const char *const mapa[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
        "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n", "a", "s", "d", "f", "g", "h", "j", "k", "l", "\n",
        "z", "x", "c", "v", "b", "n", "m", ".", LV_SYMBOL_BACKSPACE, "\n", "Limpar", "espaço", "Buscar", ""};
    t_busca = tela();
    botao(t_busca, 8, 4, D(120, 56), 46, &rn_20, D(LV_SYMBOL_LEFT " Voltar", LV_SYMBOL_LEFT), false, c_lista);
    i_pais = num_ler("pais", 0);
    if (i_pais < 0 || i_pais >= (int)(sizeof p_cod / sizeof *p_cod)) i_pais = 0;
    l_pais = lv_obj_get_child(botao(t_busca, D(176, 336), 4, 136, 46, &rn_20, p_nome[i_pais], false, c_pais), 0);
    lv_obj_t *b = botao(t_busca, D(8, 72), D(58, 4), D(304, 256), 46, &rn_20, "", false, c_escrever);
    l_txt = lv_obj_get_child(b, 0);
    por_txt();
    cx_busca = rolar(t_busca, D(112, 56), D(368, 264));
    teclas = lv_btnmatrix_create(t_busca);
    lv_btnmatrix_set_map(teclas, (const char **)mapa);
    lv_btnmatrix_set_btn_width(teclas, 39, 2);
    lv_btnmatrix_set_btn_width(teclas, 40, 2);
    lv_btnmatrix_set_btn_width(teclas, 38, 2);
    lv_btnmatrix_set_btn_ctrl(teclas, 40, LV_BTNMATRIX_CTRL_CHECKED);
    lv_btnmatrix_set_btn_ctrl_all(teclas, LV_BTNMATRIX_CTRL_CLICK_TRIG | LV_BTNMATRIX_CTRL_NO_REPEAT);
    lv_obj_set_pos(teclas, 0, D(200, 124));
    lv_obj_set_size(teclas, D(320, 480), D(280, 196));
    teclado_pintar(teclas);
    lv_obj_add_event_cb(teclas, c_tecla, LV_EVENT_VALUE_CHANGED, NULL);
    int n;
    unsigned v;
    teclado(busca_estado(&n, &v) == B_NADA);
    v_busca = ~0u;
}

// ------------------------------------------------------------ Wi-Fi e Bluetooth (a mesma tela para os dois)
static lv_obj_t *t_redes, *t_senha, *cx_redes, *l_red_t, *l_red_s, *l_senha_t, *l_senha, *tc_senha;
static bool de_bt;                     // a tela mostra o Bluetooth
static unsigned v_redes = ~0u;
static char senha[65], a_rede[33];
static aparelho_t o_ap;

static void teclado_pintar(lv_obj_t *t)
{
    lv_obj_set_style_bg_opa(t, 0, 0);
    lv_obj_set_style_border_width(t, 0, 0);
    lv_obj_set_style_pad_all(t, 4, 0);
    lv_obj_set_style_pad_gap(t, 4, 0);
    lv_obj_set_style_text_font(t, &rn_20, 0);
    lv_obj_set_style_radius(t, 8, LV_PART_ITEMS);
    lv_obj_set_style_shadow_width(t, 0, LV_PART_ITEMS);
    lv_obj_set_style_text_color(t, TEXTO, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(t, CARTAO, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(t, TRILHO, LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(t, COR, LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(t, ESCURO, LV_PART_ITEMS | LV_STATE_CHECKED);
}

static const char *const m_min[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n", "a", "s", "d", "f", "g", "h", "j", "k", "l", "\n",
    "ABC", "z", "x", "c", "v", "b", "n", "m", LV_SYMBOL_BACKSPACE, "\n", "#+=", "espaço", "Ligar", ""};
static const char *const m_mai[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n", "A", "S", "D", "F", "G", "H", "J", "K", "L", "\n",
    "abc", "Z", "X", "C", "V", "B", "N", "M", LV_SYMBOL_BACKSPACE, "\n", "#+=", "espaço", "Ligar", ""};
static const char *const m_sim[] = {"!", "@", "#", "$", "%", "^", "&", "*", "(", ")", "\n",
    "[", "]", "{", "}", "<", ">", "-", "_", "=", "+", "\n", "/", "\\", "|", "~", "`", ";", ":", "\"", "'", "\n",
    "abc", ".", ",", "?", LV_SYMBOL_BACKSPACE, "\n", "123", "espaço", "Ligar", ""};
static const char *const m_cod[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n", "A", "S", "D", "F", "G", "H", "J", "K", "L", "\n",
    "Z", "X", "C", "V", "B", "N", "M", LV_SYMBOL_BACKSPACE, "\n", "Limpar", "Guardar", ""};
// o mesmo teclado serve para a senha do Wi-Fi, o código da lista e a chave do dono
static enum { T_SENHA, T_CODIGO, T_CHAVE } t_que;
static void por_mapa(void *m)
{
    lv_btnmatrix_set_map(tc_senha, (const char **)m);
    lv_btnmatrix_clear_btn_ctrl_all(tc_senha, LV_BTNMATRIX_CTRL_CHECKED);
    lv_btnmatrix_set_btn_ctrl_all(tc_senha, LV_BTNMATRIX_CTRL_CLICK_TRIG | LV_BTNMATRIX_CTRL_NO_REPEAT);
    const char *k;
    for (int i = 0; i < 48 && (k = lv_btnmatrix_get_btn_text(tc_senha, i)) != NULL && k[0]; i++) {
        lv_btnmatrix_set_btn_width(tc_senha, i, !strcmp(k, "espaço") || !strcmp(k, "Ligar") || !strcmp(k, "Guardar") || !strcasecmp(k, "abc") ? 4 : strlen(k) > 1 ? 3 : 2);
        if (!strcmp(k, "Ligar") || !strcmp(k, "Guardar")) lv_btnmatrix_set_btn_ctrl(tc_senha, i, LV_BTNMATRIX_CTRL_CHECKED);
    }
}

static void por_senha(void)
{
    char t[96];
    if (!senha[0]) snprintf(t, sizeof t, "%s", t_que == T_SENHA ? "Escreva a senha" : t_que == T_CODIGO ? "Escreva o código" : "Escreva a chave");
    else if (t_que == T_SENHA) snprintf(t, sizeof t, "%s|", senha);
    else {                             // de 4 em 4, como no app
        int k = 0;
        for (int i = 0; senha[i]; i++) { if (i && i % 4 == 0) t[k++] = '-'; t[k++] = senha[i]; }
        strcpy(t + k, "|");
    }
    por(l_senha, t);
    lv_obj_update_layout(l_senha);
    lv_obj_align(l_senha, lv_obj_get_width(l_senha) > lv_obj_get_content_width(lv_obj_get_parent(l_senha)) ? LV_ALIGN_RIGHT_MID : LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_text_color(l_senha, senha[0] ? TEXTO : SUAVE, 0);
}

static void titulo_teclado(const char *mau)
{
    char t[60];
    snprintf(t, sizeof t, "Senha de %s", a_rede);
    por(l_senha_t, mau ? mau : t_que == T_SENHA ? t : t_que == T_CODIGO ? "Código da lista" : "Chave do dono");
    lv_obj_set_style_text_color(l_senha_t, mau ? MAU : TEXTO, 0);
}
static void guardar_texto(void)       // o código da lista ou a chave do dono
{
    char ant[24];
    size_t n = strlen(senha);
    if (t_que == T_CODIGO) {
        if (n < 12) { titulo_teclado("Faltam letras no código"); return; }
        lista_codigo(ant, sizeof ant);
        if (!lista_guardar_codigo(senha)) { titulo_teclado("Não deu para guardar"); return; }
        if (strcmp(ant, senha)) { chave_guardar(""); dono_mudou(); }   // a chave é de um código: muda com ele
        radio_atualizar_lista();
    } else {
        if (n && n < 8) { titulo_teclado("Faltam letras na chave"); return; }
        if (!chave_guardar(senha)) { titulo_teclado("Não deu para guardar"); return; }
        dono_mudou();
    }
    ir(t_cod);
}

static void c_tecla_senha(lv_event_t *e)
{
    uint16_t i = lv_btnmatrix_get_selected_btn(tc_senha);
    const char *k = i == LV_BTNMATRIX_BTN_NONE ? NULL : lv_btnmatrix_get_btn_text(tc_senha, i);
    if (!k) return;
    size_t n = strlen(senha);
    if (!strcmp(k, "Ligar")) {
        if (n < 8) { titulo_teclado("Mínimo de 8 letras"); return; }
        redes_ligar(a_rede, senha);
        ir(t_redes);
        return;
    }
    if (!strcmp(k, "Guardar")) { guardar_texto(); return; }
    titulo_teclado(NULL);
    if (!strcmp(k, "Limpar")) senha[0] = 0;
    else if (!strcmp(k, "ABC")) lv_async_call(por_mapa, (void *)m_mai);
    else if (!strcmp(k, "abc") || !strcmp(k, "123")) lv_async_call(por_mapa, (void *)m_min);
    else if (!strcmp(k, "#+=")) lv_async_call(por_mapa, (void *)m_sim);
    else if (!strcmp(k, LV_SYMBOL_BACKSPACE)) { if (n) senha[n - 1] = 0; }
    else if (n < (t_que == T_SENHA ? 63 : t_que == T_CODIGO ? 22 : 27)) { senha[n] = !strcmp(k, "espaço") ? ' ' : k[0]; senha[n + 1] = 0; }
    por_senha();
}

static void pedir_senha(const char *ssid)
{
    snprintf(a_rede, sizeof a_rede, "%s", ssid);
    t_que = T_SENHA;
    senha[0] = 0;
    por_senha();
    titulo_teclado(NULL);
    por_mapa((void *)m_min);
    ir(t_senha);
}
static void pedir_texto(bool chave)
{
    t_que = chave ? T_CHAVE : T_CODIGO;
    senha[0] = 0;
    if (!chave) lista_codigo(senha, 24);   // o que lá está, para corrigir uma letra
    por_senha();
    titulo_teclado(NULL);
    por_mapa((void *)m_cod);
    ir(t_senha);
}

// ------------------------------------------------------------ lista do app: código, chave do dono
static lv_obj_t *l_cod, *l_cod_s;
static bool primeira;                  // ainda sem Wi-Fi: escolhe-se a rede, depois o código, e fica a tocar
static void ver_cod(void)
{
    char c[24], t[120];
    int k = 0;
    bool mau = false;
    radio_t r;
    lista_codigo(c, sizeof c);
    for (int i = 0; c[i]; i++) { if (i && i % 4 == 0) t[k++] = '-'; t[k++] = c[i]; }
    t[k] = 0;
    por(l_cod, k ? t : "Ainda sem código");
    radio_estado(&r);
    lsit_t s = lista_situacao();
    if (!k) snprintf(t, sizeof t, "Está no app WebRádio: Configurações > Geral > Sincronizar celulares.");
    else if (!g_wifi) { snprintf(t, sizeof t, "Sem Wi-Fi. A lista chega quando ligar."); mau = true; }
    else if (r.est == R_LISTA || s == LS_BAIXA || s == LS_NADA) snprintf(t, sizeof t, "Baixando a lista...");
    else if (s == LS_NAO_HA) { snprintf(t, sizeof t, "Não existe lista com este código. Confira as letras."); mau = true; }
    else if (s == LS_FALHOU) { snprintf(t, sizeof t, "A lista não chegou. Tente em Ajustes > Lista."); mau = true; }
    else {
        int d = dono_estado();
        snprintf(t, sizeof t, "Pronto: %d rádios.%s", r.n, d == 2 ? " É o dono da lista." : d == 3 ? " A chave do dono está errada." : d == 1 ? " A confirmar a chave do dono..." : "");
        mau = d == 3;
    }
    por(l_cod_s, t);
    lv_obj_set_style_text_color(l_cod_s, mau ? MAU : SUAVE, 0);
}
static void c_ver_cod(lv_event_t *e) { ver_cod(); ir(t_cod); }
static void c_sair_cod(lv_event_t *e) { c_nao(e); ir(primeira ? t_tocar : t_def); primeira = false; }
static void c_codigo(lv_event_t *e) { c_nao(e); pedir_texto(false); }
static void c_chave(lv_event_t *e) { c_nao(e); pedir_texto(true); }
static void tela_cod(void)
{
    t_cod = tela();
    botao(t_cod, 8, 4, 120, 46, &rn_20, LV_SYMBOL_LEFT " Voltar", false, c_sair_cod);
    lv_obj_t *l = texto(t_cod, &rn_20, TEXTO, "Lista do app");
    lv_obj_align(l, LV_ALIGN_TOP_RIGHT, -16, 15);
    l_cod = texto(t_cod, &rn_20, COR, "");
    lv_obj_set_pos(l_cod, 16, D(66, 64));
    l_cod_s = texto(t_cod, &rn_16, SUAVE, "");
    lv_obj_set_width(l_cod_s, D(288, 448));
    lv_obj_set_pos(l_cod_s, 16, D(100, 96));
    botao(t_cod, 16, D(190, 150), D(288, 448), D(54, 46), &rn_20, "Escrever o código", true, c_codigo);
    botao(t_cod, 16, D(256, 206), D(288, 448), D(54, 46), &rn_20, "Chave do dono", false, c_chave);
    botao(t_cod, 16, D(322, 262), D(288, 448), D(54, 46), &rn_20, "Configurar pelo telefone", false, c_wifi);
    if (!deitada) {
        l = texto(t_cod, &rn_16, SUAVE, "A chave do dono é só para quem criou a lista: deixa apagar qualquer rádio.");
        lv_obj_set_width(l, 288);
        lv_obj_set_pos(l, 16, 392);
    }
    ver_cod();
}

static void c_bt_sim(lv_event_t *e) { c_nao(e); bts_ligar(&o_ap); }
static void c_rede(lv_event_t *e)
{
    int i = (int)(intptr_t)lv_event_get_user_data(e), sit;
    unsigned v;
    if (de_bt) {
        char t[110];
        bts_estado(&v, &sit);
        if (sit == BTS_LIGAR || !bts_ler(i, &o_ap) || (o_ap.flags & BTA_ATUAL)) return;
        snprintf(t, sizeof t, "Passar o som para %s?", o_ap.nome[0] ? o_ap.nome : "este aparelho");
        perguntar(t_redes, t, "Ligar", c_bt_sim);
        return;
    }
    rede_t r;
    redes_estado(&v, &sit);
    if (sit == RD_LIGAR || sit == RD_PROCURA || !redes_ler(i, &r) || (r.flags & REDE_ATUAL)) return;
    // a de agora, se não liga, deixa corrigir a senha
    if (r.flags & REDE_ABERTA) redes_ligar(r.ssid, "");
    else if ((r.flags & REDE_GUARDADA) && strcmp(r.ssid, g_cfg.ssid)) redes_ligar(r.ssid, NULL);
    else pedir_senha(r.ssid);
}

static void c_procurar(lv_event_t *e)
{
    int sit;
    unsigned v;
    if (de_bt) { bts_estado(&v, &sit); if (bts_sabe() && sit != BTS_LIGAR) bts_procurar(); }
    else { redes_estado(&v, &sit); if (sit != RD_LIGAR) redes_procurar(); }
}
static void abrir_redes(bool bt)
{
    de_bt = bt;
    v_redes = ~0u;
    lv_obj_clean(cx_redes);
    por(l_red_t, bt ? "Bluetooth" : "Wi-Fi");
    c_procurar(NULL);
    ir(t_redes);
}
static void c_ver_wifi(lv_event_t *e) { abrir_redes(false); }
static void c_ver_bt(lv_event_t *e) { abrir_redes(true); }
static void c_sair_redes(lv_event_t *e) { c_nao(e); primeira = false; ir(t_def); }
static void c_sair_senha(lv_event_t *e) { ir(t_que == T_SENHA ? t_redes : t_cod); }

static void linha_rede(int i, const char *nome, const char *info, bool atual)
{
    lv_obj_t *b = lv_btn_create(cx_redes);
    lv_obj_set_size(b, D(292, 452), 62);
    lv_obj_set_style_radius(b, 12, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_pad_ver(b, 6, 0);
    lv_obj_set_style_bg_color(b, atual ? COR : CARTAO, 0);
    lv_obj_set_style_bg_color(b, TRILHO, LV_STATE_PRESSED);
    lv_obj_add_event_cb(b, c_rede, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    lv_obj_t *l = texto(b, &rn_20, atual ? ESCURO : TEXTO, nome);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_size(l, D(264, 424), 26);
    lv_obj_align(l, LV_ALIGN_TOP_LEFT, 0, 0);
    l = texto(b, &rn_16, atual ? ESCURO : SUAVE, info);
    lv_obj_align(l, LV_ALIGN_BOTTOM_LEFT, 0, 0);
}

static const char *forca(int s) { return s > -62 ? "sinal forte" : s > -75 ? "sinal médio" : "sinal fraco"; }

static void ver_redes(void)            // de 300 em 300 ms, com a tela aberta
{
    char t[150], x[110];
    unsigned v;
    int sit, n;
    bool mau = false;
    if (de_bt) {
        n = bts_estado(&v, &sit);
        const char *no = lig_nome();
        if (!lig_ha()) { snprintf(t, sizeof t, "A plaquinha não responde. Veja os fios."); mau = true; }
        else if (!bts_sabe()) { snprintf(t, sizeof t, "Falta atualizar a plaquinha: Ajustes > Programa."); mau = true; }
        else if (sit == BTS_NADA) { bts_procurar(); return; }   // a plaquinha acabou de aparecer
        else if (sit == BTS_PROCURA) snprintf(t, sizeof t, "Procurando... O som pode falhar um pouco.");
        else if (sit == BTS_LIGAR) snprintf(t, sizeof t, "Ligando a %s...", o_ap.nome[0] ? o_ap.nome : "esse aparelho");
        else if (sit == BTS_FALHOU) { snprintf(t, sizeof t, "Não deu. Ponha-o em modo de emparelhar."); mau = true; }
        else if (lig_bluetooth()) snprintf(t, sizeof t, "Ligado a %s", no[0] ? no : "um aparelho");
        else snprintf(t, sizeof t, n ? "Toque num aparelho para ligar." : "Não achei nenhum aparelho.");
    } else {
        n = redes_estado(&v, &sit);
        redes_diz(x, sizeof x);
        if (sit == RD_PROCURA) snprintf(t, sizeof t, "Procurando...");
        else if (sit == RD_LIGAR) snprintf(t, sizeof t, "Ligando a %s...", x);
        else if (sit == RD_FALHOU) { snprintf(t, sizeof t, "%s", x); mau = true; }
        else if (g_wifi) snprintf(t, sizeof t, "Ligado a %s", x);
        else snprintf(t, sizeof t, n ? "Toque numa rede para ligar." : "Não achei nenhuma rede de 2,4 GHz.");
    }
    if (strcmp(lv_label_get_text(l_red_s), t)) {
        lv_label_set_text(l_red_s, t);
        lv_obj_set_style_text_color(l_red_s, mau ? MAU : SUAVE, 0);
    }
    v = v * 4 + (de_bt ? lig_bluetooth() : g_wifi);   // também refaz quando liga ou desliga
    if (v == v_redes) return;
    v_redes = v;
    lv_coord_t y = lv_obj_get_scroll_y(cx_redes);
    lv_obj_clean(cx_redes);
    if (de_bt) {
        for (int som = 1; som >= 0; som--)   // primeiro os aparelhos de som
            for (int i = 0; i < n; i++) {
                aparelho_t a;
                if (!bts_ler(i, &a) || ((a.flags & BTA_SOM) != 0) != som) continue;
                if (!a.nome[0]) {
                    if (!som) continue;      // um que não é de som nem diz o nome só atrapalha
                    snprintf(a.nome, sizeof a.nome, "Aparelho %02X:%02X:%02X", a.bda[3], a.bda[4], a.bda[5]);
                }
                snprintf(x, sizeof x, "%s%s%s", a.flags & BTA_ATUAL ? "Ligado agora" : a.flags & BTA_CONHECIDO ? "Já emparelhado" : som ? "Aparelho de som" : "Outro aparelho",
                         a.sinal > -127 ? ", " : "", a.sinal > -127 ? forca(a.sinal) : "");
                linha_rede(i, a.nome, x, a.flags & BTA_ATUAL);
            }
    } else for (int i = 0; i < n; i++) {
        rede_t r;
        if (!redes_ler(i, &r)) break;
        snprintf(x, sizeof x, "%s%s", r.flags & REDE_ATUAL ? "Ligada agora, " : r.flags & REDE_ABERTA ? "Sem senha, " : r.flags & REDE_GUARDADA ? "Senha guardada, " : "", forca(r.sinal));
        linha_rede(i, r.ssid, x, r.flags & REDE_ATUAL);
    }
    lv_obj_update_layout(cx_redes);
    lv_obj_scroll_to_y(cx_redes, y, LV_ANIM_OFF);
}

static void tela_redes(void)
{
    t_redes = tela();
    botao(t_redes, 8, 4, 120, 46, &rn_20, LV_SYMBOL_LEFT " Voltar", false, c_sair_redes);
    botao(t_redes, D(164, 324), 4, 148, 46, &rn_20, LV_SYMBOL_REFRESH "  Procurar", true, c_procurar);
    l_red_t = texto(t_redes, &rn_20, TEXTO, "Wi-Fi");
    lv_obj_set_pos(l_red_t, D(16, 144), D(60, 15));
    l_red_s = texto(t_redes, &rn_16, SUAVE, "");
    lv_label_set_long_mode(l_red_s, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(l_red_s, 16, D(86, 56));
    lv_obj_set_size(l_red_s, D(288, 448), D(44, 22));
    cx_redes = rolar(t_redes, D(132, 80), D(348, 240));
    v_redes = ~0u;

    t_senha = tela();
    botao(t_senha, 8, 4, D(120, 56), 46, &rn_20, D(LV_SYMBOL_LEFT " Voltar", LV_SYMBOL_LEFT), false, c_sair_senha);
    l_senha_t = texto(t_senha, &rn_20, TEXTO, "");
    lv_label_set_long_mode(l_senha_t, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(l_senha_t, D(16, 76), D(68, 15));
    lv_obj_set_size(l_senha_t, D(288, 392), D(50, 26));
    lv_obj_t *b = lv_obj_create(t_senha);
    lv_obj_set_pos(b, 8, D(124, 56));
    lv_obj_set_size(b, D(304, 464), 50);
    lv_obj_set_style_bg_color(b, CARTAO, 0);
    lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_set_style_radius(b, 14, 0);
    lv_obj_set_style_pad_all(b, 12, 0);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    l_senha = texto(b, &rn_20, SUAVE, "");
    tc_senha = lv_btnmatrix_create(t_senha);
    lv_obj_set_pos(tc_senha, 0, D(200, 112));
    lv_obj_set_size(tc_senha, D(320, 480), D(280, 208));
    teclado_pintar(tc_senha);
    por_mapa((void *)m_min);
    lv_obj_add_event_cb(tc_senha, c_tecla_senha, LV_EVENT_VALUE_CHANGED, NULL);
    por_senha();
}

// ------------------------------------------------------------ controle pelo telefone
static lv_obj_t *t_ctl, *qr_ctl, *l_ctl, *l_ctl_ip, *l_ctl_cod, *l_ctl_b;
static char qr_txt[48];
static void ver_ctl(void)
{
    char ip[20] = "", c[7], t[48] = "";
    bool sim = controle_ligado(), ha = sim && controle_ip(ip, sizeof ip);
    controle_codigo(c);
    if (ha) snprintf(t, sizeof t, "http://%s/#%s", ip, c);
    if (strcmp(t, qr_txt)) {
        strcpy(qr_txt, t);
        if (ha) lv_qrcode_update(qr_ctl, t, strlen(t));
    }
    if (ha) lv_obj_clear_flag(qr_ctl, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(qr_ctl, LV_OBJ_FLAG_HIDDEN);
    por(l_ctl, !sim ? "Desligado. Ligue para comandar a rádio pelo telefone." : !ha ? "À espera do Wi-Fi..." : "Com o telefone na mesma rede, aponte a câmera ao código.");
    snprintf(t, sizeof t, ha ? "http://%s" : "", ip);
    por(l_ctl_ip, t);
    snprintf(t, sizeof t, ha ? "Código: %s" : "", c);
    por(l_ctl_cod, t);
    por(l_ctl_b, sim ? "Desligar" : "Ligar");
}
static void c_ctl(lv_event_t *e) { controle_ligar(!controle_ligado()); ver_ctl(); }
static void c_ctl_novo_sim(lv_event_t *e) { c_nao(e); controle_novo_codigo(); ver_ctl(); }
static void c_ctl_novo(lv_event_t *e) { perguntar(t_ctl, "Trocar o código? Os telefones que já entraram têm de ler o novo.", "Mudar", c_ctl_novo_sim); }
static void c_ver_ctl(lv_event_t *e)
{
    if (controle_novo()) controle_ligar(true);   // da primeira vez que se abre
    ver_ctl();
    ir(t_ctl);
}
static void c_sair_ctl(lv_event_t *e) { c_nao(e); ir(t_def); }

static void tela_ctl(void)
{
    t_ctl = tela();
    botao(t_ctl, 8, 4, 120, 46, &rn_20, LV_SYMBOL_LEFT " Voltar", false, c_sair_ctl);
    lv_obj_t *l = texto(t_ctl, &rn_20, TEXTO, "Telefone");
    lv_obj_align(l, LV_ALIGN_TOP_RIGHT, -16, 15);
    l_ctl = texto(t_ctl, &rn_16, SUAVE, "");
    lv_label_set_long_mode(l_ctl, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l_ctl, D(288, 232));
    lv_obj_set_pos(l_ctl, 16, D(62, 66));
    qr_txt[0] = 0;
    qr_ctl = lv_qrcode_create(t_ctl, EM(D(200, 190)), lv_color_black(), lv_color_white());
    lv_obj_set_style_border_color(qr_ctl, lv_color_white(), 0);
    lv_obj_set_style_border_width(qr_ctl, EM(12), 0);
    lv_obj_align(qr_ctl, D(LV_ALIGN_TOP_MID, LV_ALIGN_TOP_RIGHT), D(0, -8), D(PQ(110, 115), 58));
    lv_obj_add_flag(qr_ctl, LV_OBJ_FLAG_HIDDEN);
    l_ctl_ip = texto(t_ctl, &rn_20, TEXTO, "");
    lv_obj_set_pos(l_ctl_ip, 16, D(PQ(344, 347), 150));
    l_ctl_cod = texto(t_ctl, &rn_20, COR, "");
    lv_obj_set_pos(l_ctl_cod, 16, D(PQ(374, 375), 182));
    lv_obj_t *b = botao(t_ctl, 16, D(414, 266), D(140, 112), 50, &rn_20, "", false, c_ctl);
    l_ctl_b = lv_obj_get_child(b, 0);
    botao(t_ctl, D(164, 136), D(414, 266), D(140, PQ(112, 124)), 50, &rn_16, "Novo código", false, c_ctl_novo);
}

// ------------------------------------------------------------ de 300 em 300 ms
static void atualizar(lv_timer_t *x)
{
    radio_t r;
    char t[260];
    radio_estado(&r);
    if (r.versao_lista != v_lista || (fav_versao() != v_fav && r.n)) {
        lv_coord_t y = lv_obj_get_scroll_y(cx_lista);
        v_lista = r.versao_lista;
        v_fav = fav_versao();
        fav_idx = -2;
        por_so();   // o filtro também muda pelo telefone
        encher_lista(r.n, r.idx);
        lv_obj_update_layout(cx_lista);
        lv_obj_scroll_to_y(cx_lista, y, LV_ANIM_OFF);
    }
    int fi = r.avulsa || !r.n ? -1 : r.idx;
    if (fi != fav_idx) { fav_idx = fi; e_fav = fav_e(fi); }
    if (e_fav != fav_ant) { fav_ant = e_fav; por_coracao(l_fav, e_fav); }
    if (r.n && marcada != r.idx) { pintar(marcada, false); marcada = r.idx; pintar(marcada, true); }

    por(l_nome, r.nome);
    int k = r.avulsa ? snprintf(t, sizeof t, "Achada") : r.n ? snprintf(t, sizeof t, "%s%d de %d", fav_so() ? CORACAO " " : "", r.idx + 1, r.n) : snprintf(t, sizeof t, "Rádio de teste");
    if (r.est == R_TOCAR && r.hz) {
        k += snprintf(t + k, sizeof t - k, "   %s", r.formato);
        if (r.kbps) k += snprintf(t + k, sizeof t - k, " %d kbps", r.kbps);
        if (!r.minha && deitada) snprintf(t + k, sizeof t - k, " %s", r.canais == 2 ? "estéreo" : "mono");   // aí há um botão ao lado
    }
    por(l_num, t);

    int gu = r.avulsa ? 1 : r.minha ? 2 : 0;
    if (gu != guardar_ant) {
        guardar_ant = gu;
        if (gu == 1) lv_obj_clear_flag(b_guardar, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(b_guardar, LV_OBJ_FLAG_HIDDEN);
        if (gu == 2) lv_obj_clear_flag(b_tirar, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(b_tirar, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_width(l_nome, D(234, gu == 2 ? 234 : 288));
    }
    int bn;
    unsigned bv;
    bsit_t bs = busca_estado(&bn, &bv);
    if (bv != v_busca) { v_busca = bv; encher_busca(bs, bn); }

    if (lv_scr_act() == t_redes) ver_redes();
    if (lv_scr_act() == t_ctl) ver_ctl();
    if (lv_scr_act() == t_cod) ver_cod();
    if (primeira && g_wifi && lv_scr_act() == t_redes && !a_trocar()) {   // a rede deu: falta o código
        lista_codigo(t, sizeof t);
        if (t[0]) { primeira = false; ir(t_tocar); } else c_ver_cod(NULL);
    }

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
    case R_SEM_WIFI: mau = wifi_diz(t, sizeof t); break;
    case R_LISTA:    snprintf(t, sizeof t, "Baixando a lista do app..."); break;
    case R_LIGAR:    snprintf(t, sizeof t, "Ligando à rádio..."); break;
    case R_CARREGAR: snprintf(t, sizeof t, "Carregando o som..."); break;
    case R_ERRO:     snprintf(t, sizeof t, "Esta rádio não abriu. Tentando de novo..."); mau = true; break;
    case R_FORMATO:  snprintf(t, sizeof t, "Esta rádio usa um formato de som que a telinha não toca."); mau = true; break;
    case R_PARADA:   snprintf(t, sizeof t, "Parada"); break;
    default:         if (lig_espera()) { snprintf(t, sizeof t, "Sem som: à espera do Pioneer"); mau = true; break; }
                     snprintf(t, sizeof t, "%s", r.musica[0] ? r.musica : "No ar");
    }
    int foram = nuvem_enviadas();
    if (foram) avisar(foram == 1 ? "A rádio guardada já está na lista do telefone." : "As rádios guardadas já estão na lista do telefone.");
    if (aviso[0] && lv_tick_elaps(aviso_t) > 5000) aviso[0] = 0;
    if (aviso[0]) mau = false;
    por(l_mus, aviso[0] ? aviso : t);
    if (era_mau != mau) { era_mau = mau; lv_obj_set_style_text_color(l_mus, mau ? MAU : COR, 0); }

    por(l_play, radio_a_tocar() ? LV_SYMBOL_STOP : LV_SYMBOL_PLAY);

    int s = wifi_sinal() + (lig_bluetooth() ? 10 : 0);
    if (lig_ativa() != bt_ant || (!lv_slider_is_dragged(s_vol) && lv_slider_get_value(s_vol) != radio_volume_atual())) {   // cada saída tem o seu volume; e muda pelo telefone
        bt_ant = lig_ativa();
        lv_slider_set_value(s_vol, radio_volume_atual(), LV_ANIM_OFF);
        por_vol(radio_volume_atual());
    }
    if (s != wifi_ant) {
        wifi_ant = s;
        bool bt = s >= 10;
        s %= 10;
        por(l_wifi, s == 0 ? LV_SYMBOL_WIFI " sem Wi-Fi" : s == 1 ? LV_SYMBOL_WIFI " fraco" : bt ? LV_SYMBOL_WIFI "  " LV_SYMBOL_BLUETOOTH : LV_SYMBOL_WIFI " ligado");
        lv_obj_set_style_text_color(l_wifi, s == 0 ? MAU : s == 1 ? COR : SUAVE, 0);
    }
    const char *no = lig_nome();
    snprintf(t, sizeof t, "Wi-Fi: %s%s\nPlaquinha: %s%s\n%d rádios. Programa " VERSAO, g_cfg.ssid[0] ? g_cfg.ssid : "por escolher", g_wifi || !g_cfg.ssid[0] ? "" : " (desligado)",
             !lig_ha() ? "não ligada" : lig_bluetooth() ? "ligada a " : "à procura de ", !lig_ha() ? "" : no[0] ? no : lig_bluetooth() ? "um rádio" : "um Pioneer", r.n);
    size_t z = strlen(t);
    if (lig_ha()) z += snprintf(t + z, sizeof t - z, " / %s", lig_versao()[0] ? lig_versao() : "antigo");
    char q[48];
    if (!atualizar_diz(q, sizeof q)) { char w[48]; if (nuvem_diz(w, sizeof w)) strcpy(q, w); }
    if (q[0]) z += snprintf(t + z, sizeof t - z, "\n%s", q);
    int dn = dono_estado();
    if (dn > 1 && z < sizeof t) snprintf(t + z, sizeof t - z, "\n%s", dn == 2 ? "Dono da lista" : "Chave do dono errada");
    int vz, tv = placa_travou(&vz);
    if (tv >= 0 && strlen(t) + 30 < sizeof t) snprintf(t + strlen(t), sizeof t - strlen(t), "\nReiniciei %dx: travou [%d]", vz, tv);
    por(l_prog, atualizar_pronta() ? "Reiniciar" : LV_SYMBOL_REFRESH "  Programa");
    por(l_def, t);
    int g = lig_gnd();   // ajuda para descobrir os fios sem multímetro
    if (g) { snprintf(t, sizeof t, g == 18 ? "Este fio é o IO18.\nO GND é o fio da OUTRA ponta." : "Este fio é o IO17."); por(l_fio, t); lv_obj_clear_flag(l_fio, LV_OBJ_FLAG_HIDDEN); }
    else lv_obj_add_flag(l_fio, LV_OBJ_FLAG_HIDDEN);
    por(l_atual, r.est == R_LISTA ? "Baixando..." : LV_SYMBOL_REFRESH "  Lista");
}

static void montar(bool nas_cores)   // também refaz tudo quando se muda de cor
{
    deitada = lv_disp_get_hor_res(NULL) > lv_disp_get_ver_res(NULL);
    lv_obj_t *velhas[] = {t_tocar, t_lista, t_def, t_eq, t_cor, t_busca, t_redes, t_senha, t_ctl, t_cod};
    v_lista = ~0u;
    marcada = era_mau = wifi_ant = guardar_ant = fav_ant = -1;
    fav_idx = -2;
    bt_ant = 0;
    caixa = NULL;
    // A TOCAR
    t_tocar = tela();
    lv_obj_t *l;
    l_hora = texto(t_tocar, &rn_44, TEXTO, "--:--");
    lv_obj_set_pos(l_hora, 14, D(13, 9));
    l_data = texto(t_tocar, &rn_16, TEXTO, "RadioNet");
    lv_obj_set_pos(l_data, PQ(150, D(150, 162)), D(12, 8));
    l_wifi = texto(t_tocar, &rn_16, SUAVE, "");
    lv_obj_set_pos(l_wifi, PQ(150, D(150, 162)), D(34, 30));
    botao(t_tocar, D(262, 422), D(8, 6), 50, 48, &rn_20, LV_SYMBOL_SETTINGS, false, c_def);

    b_fav = botao(t_tocar, D(258, 364), D(64, 6), D(54, 50), 48, &rn_28, CORACAO, false, c_fav);
    l_fav = lv_obj_get_child(b_fav, 0);

    l_num = texto(t_tocar, &rn_16, SUAVE, "");
    lv_obj_set_pos(l_num, 16, D(68, 58));
    l_nome = texto(t_tocar, &rn_28, TEXTO, "");
    lv_label_set_long_mode(l_nome, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(l_nome, 16, D(88, 78));
    lv_obj_set_size(l_nome, 288, PQ(76, D(82, 76)));
    b_tirar = botao(t_tocar, D(258, 254), D(116, 60), 54, D(44, 50), &rn_20, LV_SYMBOL_TRASH, false, c_tirar);
    lv_obj_add_flag(b_tirar, LV_OBJ_FLAG_HIDDEN);
    l_mus = texto(t_tocar, &rn_20, COR, "");
    lv_label_set_long_mode(l_mus, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(l_mus, 16, D(PQ(164, 172), 154));
    lv_obj_set_size(l_mus, 288, PQ(54, D(58, 54)));

    esp = lv_obj_create(t_tocar);
    lv_obj_remove_style_all(esp);
    lv_obj_set_pos(esp, D(18, 324), D(PQ(226, 236), 66));
    lv_obj_set_size(esp, D(284, 142), D(PQ(70, 62), 136));
    lv_obj_clear_flag(esp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(esp, c_barras, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(esp, c_desenhar, LV_EVENT_DRAW_MAIN, NULL);

    botao(t_tocar, 16, D(308, 212), D(88, 92), D(64, 50), &rn_28, LV_SYMBOL_PREV, false, c_ant);
    lv_obj_t *b = botao(t_tocar, 116, D(308, 212), D(88, 92), D(64, 50), &rn_28, LV_SYMBOL_STOP, true, c_play);
    l_play = lv_obj_get_child(b, 0);
    botao(t_tocar, 216, D(308, 212), D(88, 92), D(64, 50), &rn_28, LV_SYMBOL_NEXT, false, c_prox);

    l_vol = texto(t_tocar, &rn_16, SUAVE, "");
    lv_obj_set_pos(l_vol, D(16, 326), D(384, 210));
    s_vol = barra(t_tocar, D(96, 334), D(387, 241), D(196, 122), 0, 100, radio_volume_atual(), c_vol);
    por_vol(radio_volume_atual());
    botao(t_tocar, 16, D(416, 268), D(126, 218), D(54, 46), &rn_20, LV_SYMBOL_LIST "  Rádios", false, c_lista);
    botao(t_tocar, D(152, 246), D(416, 268), D(152, 218), D(54, 46), &rn_20, "Equalizador", false, c_tela_eq);
    // com uma rádio achada na busca, o botão grande tapa o do equalizador
    b_guardar = botao(t_tocar, D(152, 246), D(416, 268), D(152, 218), D(54, 46), &rn_20, LV_SYMBOL_PLUS "  Guardar", true, c_guardar);
    lv_obj_add_flag(b_guardar, LV_OBJ_FLAG_HIDDEN);
    tela_eq();

    // LISTA
    t_lista = tela();
    botao(t_lista, 8, 4, D(120, 104), 46, &rn_20, LV_SYMBOL_LEFT " Voltar", false, c_voltar);
    botao(t_lista, D(136, 364), 4, D(176, 108), 46, &rn_20, D(LUPA " Buscar na net", LUPA " Buscar"), false, c_busca);
    b_todas = botao(t_lista, D(8, 118), D(56, 4), D(148, 88), 46, &rn_20, "Todas", false, c_so);
    b_so = botao(t_lista, D(164, 212), D(56, 4), D(148, 146), 46, &rn_20, CORACAO " Favoritas", false, c_so);
    por_so();
    cx_lista = rolar(t_lista, D(106, 56), D(374, 264));
    tela_busca();

    // AJUSTES
    t_def = tela();
    botao(t_def, 8, 4, 120, 46, &rn_20, LV_SYMBOL_LEFT " Voltar", false, c_voltar);
    l = texto(t_def, &rn_20, TEXTO, "Ajustes");
    lv_obj_align(l, LV_ALIGN_TOP_RIGHT, -16, 15);
    botao(t_def, 16, D(58, 54), D(288, PQ(264, 282)), D(44, 40), &rn_20, "Tela e cores", false, c_tela_cor);
    int fu = num_ler("fuso", 0);
    b = botao(t_def, 16, D(108, 98), D(288, PQ(264, 282)), D(44, 40), &rn_20, saidas[LV_CLAMP(0, num_ler("saida", 0), 2)], false, c_saida);
    l_saida = lv_obj_get_child(b, 0);
    b = botao(t_def, 16, D(158, 142), D(288, PQ(264, 282)), D(44, 40), &rn_20, fusos[fu >= 0 && fu < 3 ? fu : 0], false, c_fuso);
    l_fuso = lv_obj_get_child(b, 0);
    b = botao(t_def, 16, D(208, 186), D(110, PQ(100, 108)), D(44, 40), &rn_20, LV_SYMBOL_REFRESH "  Lista", false, c_atualizar);
    l_atual = lv_obj_get_child(b, 0);
    b = botao(t_def, D(134, PQ(124, 132)), D(208, 186), D(170, PQ(156, 166)), D(44, 40), &rn_20, LV_SYMBOL_REFRESH "  Programa", false, c_programa);
    l_prog = lv_obj_get_child(b, 0);
    botao(t_def, 16, D(258, 230), D(110, PQ(100, 108)), D(44, 40), &rn_20, LV_SYMBOL_WIFI "  Wi-Fi", false, c_ver_wifi);
    botao(t_def, D(134, PQ(124, 132)), D(258, 230), D(170, PQ(156, 166)), D(44, 40), &rn_20, LV_SYMBOL_BLUETOOTH "  Bluetooth", false, c_ver_bt);
    botao(t_def, 16, D(308, 274), D(110, PQ(100, 108)), D(44, 40), &rn_20, "Telefone", false, c_ver_ctl);
    botao(t_def, D(134, PQ(124, 132)), D(308, 274), D(170, PQ(156, 166)), D(44, 40), &rn_20, D("Código da lista", "Cód. da lista"), false, c_ver_cod);
    l_def = texto(t_def, &rn_16, SUAVE, "");
    lv_obj_set_width(l_def, D(288, PQ(176, 168)));
    lv_obj_set_pos(l_def, D(16, PQ(292, 308)), D(358, 58));
    l_fio = texto(t_def, &rn_20, ESCURO, "");
    lv_obj_set_style_bg_color(l_fio, COR, 0);
    lv_obj_set_style_bg_opa(l_fio, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(l_fio, 14, 0);
    lv_obj_set_style_radius(l_fio, 12, 0);
    lv_obj_set_width(l_fio, 304);
    lv_label_set_long_mode(l_fio, LV_LABEL_LONG_WRAP);
    lv_obj_align(l_fio, LV_ALIGN_BOTTOM_MID, 0, -6);
    lv_obj_add_flag(l_fio, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_text_line_space(l_def, PQ(5, 0), 0);

    tela_cor();
    tela_redes();
    tela_ctl();
    tela_cod();
    atualizar(NULL);
    lv_scr_load(nas_cores ? t_cor : t_tocar);
    for (int i = 0; i < 10; i++) if (velhas[i]) lv_obj_del(velhas[i]);
}

static void ler_cores(void)
{
    i_cor = num_ler("cor", 0);
    i_fundo = num_ler("fundo", 0);
    if (i_cor < 0 || i_cor > 7) i_cor = 0;
    if (i_fundo < 0 || i_fundo > 3) i_fundo = 0;
    i_barras = num_ler("barras", B_LUZES);
    if (i_barras < 0 || i_barras >= B_ESTILOS) i_barras = B_LUZES;
}

void ui_iniciar(void)
{
    ler_cores();
    montar(false);
    primeira = !g_cfg.ssid[0];
    if (primeira) abrir_redes(false);
    abertura(COR, FUNDO, primeira ? t_redes : t_tocar);
    lv_timer_create(atualizar, 300, NULL);
    lv_timer_create(barras, 60, NULL);
}

void ui_config(void)
{
    ler_cores();
    deitada = lv_disp_get_hor_res(NULL) > lv_disp_get_ver_res(NULL);
    lv_obj_t *t = tela();
    lv_obj_t *l = texto(t, &rn_28, TEXTO, "Configurar");
    lv_obj_set_pos(l, 16, D(14, 12));
    l = texto(t, &rn_20, TEXTO, "1. No celular, ligue ao Wi-Fi:");
    lv_obj_set_pos(l, 16, D(60, 56));
    l = texto(t, &rn_28, COR, AP_NOME);
    lv_obj_set_pos(l, 16, D(88, 84));
    l = texto(t, &rn_20, TEXTO, "Senha:  " AP_SENHA);
    lv_obj_set_pos(l, 16, D(124, 122));
    static const char q[] = "WIFI:T:WPA;S:" AP_NOME ";P:" AP_SENHA ";;";
    lv_obj_t *c = lv_qrcode_create(t, EM(150), lv_color_black(), lv_color_white());
    lv_qrcode_update(c, q, sizeof q - 1);
    lv_obj_set_style_border_color(c, lv_color_white(), 0);
    lv_obj_set_style_border_width(c, 8, 0);
    lv_obj_align(c, D(LV_ALIGN_TOP_MID, LV_ALIGN_TOP_RIGHT), D(0, -14), D(164, 88));
    l = texto(t, &rn_16, SUAVE, "ou aponte a câmera ao código");
    if (deitada) { lv_obj_set_width(l, 176); lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0); }
    lv_obj_align(l, D(LV_ALIGN_TOP_MID, LV_ALIGN_TOP_RIGHT), D(0, -14), D(338, 262));
    l = texto(t, &rn_20, TEXTO, "2. Abra no navegador:");
    lv_obj_set_pos(l, 16, D(374, 178));
    l = texto(t, &rn_28, COR, "192.168.4.1");
    lv_obj_set_pos(l, 16, D(402, 206));
    l = texto(t, &rn_16, SUAVE, "RadioNet telinha " VERSAO);
    lv_obj_set_pos(l, 16, D(450, 286));
    lv_scr_load(t);
}
