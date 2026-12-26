#pragma once
#include "lvgl.h"
// Abertura animada. Mostra-se por cima da tela atual e, no fim (ou com um toque), passa para "depois".
// O rádio e o Wi-Fi arrancam ao mesmo tempo: a abertura não atrasa nada.
void abertura(lv_color_t cor, lv_color_t fundo, lv_obj_t *depois);
