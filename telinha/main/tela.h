#pragma once
// As telas são escritas em medidas da de 320 x 480 (ou 480 x 320, deitada). Na de 240 x 320 estas funções encolhem tudo,
// e as letras trocam pelas mais pequenas. "deitada" é de quem inclui este arquivo.
#include "comum.h"
#include "lvgl.h"
#if PLACA == 28
#define rn_16 p_12
#define rn_20 p_14
#define rn_28 p_20
#define rn_44 p_32
#define EX(v) ((v) * (deitada ? 32 : 36) / 48)
#define EY(v) ((v) * (deitada ? 36 : 32) / 48)
#define EM(v) ((v) * 2 / 3)
#define lv_obj_set_pos(o, x, y)            lv_obj_set_pos(o, EX(x), EY(y))
#define lv_obj_set_size(o, w, h)           lv_obj_set_size(o, EX(w), EY(h))
#define lv_obj_set_width(o, w)             lv_obj_set_width(o, EX(w))
#define lv_obj_set_height(o, h)            lv_obj_set_height(o, EY(h))
#define lv_obj_align(o, a, x, y)           lv_obj_align(o, a, EX(x), EY(y))
#define lv_obj_set_style_radius(o, v, s)   lv_obj_set_style_radius(o, EM(v), s)
#define lv_obj_set_style_pad_all(o, v, s)  lv_obj_set_style_pad_all(o, EM(v), s)
#define lv_obj_set_style_pad_row(o, v, s)  lv_obj_set_style_pad_row(o, EM(v), s)
#define lv_obj_set_style_pad_gap(o, v, s)  lv_obj_set_style_pad_gap(o, EM(v), s)
#define lv_obj_set_style_pad_ver(o, v, s)  lv_obj_set_style_pad_ver(o, EM(v), s)
#else
#define EM(v) (v)
#endif
LV_FONT_DECLARE(rn_16);
LV_FONT_DECLARE(rn_20);
LV_FONT_DECLARE(rn_28);
LV_FONT_DECLARE(rn_44);
