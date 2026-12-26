#pragma once
// RadioNet: filtro do toque fantasma. Sem ESP-IDF, para se testar no PC.
// O sensor às vezes fica a sentir um dedo que não está lá, sempre no mesmo ponto, e os botões deixam de responder.
// Um toque parado 3 s no mesmo ponto passa a ser ignorado; o resto da tela continua a funcionar.
// O ponto volta a valer quando o sensor deixa de sentir toques durante 1 s.
#include <stdbool.h>
#include <stdint.h>
typedef struct { int16_t x, y; } ponto_t;
typedef struct {
    bool fantasma, seguia, livre;
    ponto_t f, anc;             // onde está o fantasma; onde o toque atual parou
    uint32_t desde, sem;        // ms
} toque_t;
// p: pontos lidos (n = 0, 1 ou 2). Devolve true e o ponto em *o se há um dedo verdadeiro.
// *descobriu fica true na leitura em que um toque passou a fantasma.
bool toque_filtrar(toque_t *t, const ponto_t *p, int n, uint32_t agora, ponto_t *o, bool *descobriu);
