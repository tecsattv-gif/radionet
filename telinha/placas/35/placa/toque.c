#include "toque.h"
#include <stdlib.h>
#define PARADO 8      // mexe-se menos do que isto: está parado
#define ZONA   22     // à volta do fantasma, em pontos da tela
#define TEMPO  3000

static bool perto(ponto_t a, ponto_t b, int d) { return abs(a.x - b.x) <= d && abs(a.y - b.y) <= d; }

bool toque_filtrar(toque_t *t, const ponto_t *p, int n, uint32_t agora, ponto_t *o, bool *descobriu)
{
    *descobriu = false;
    if (n <= 0) {
        if (!t->livre) { t->livre = true; t->sem = agora; }
        else if (agora - t->sem >= 1000) t->fantasma = false;
        t->seguia = false;
        return false;
    }
    t->livre = false;
    const ponto_t *d = NULL;
    for (int i = 0; i < n && !d; i++) if (!t->fantasma || !perto(p[i], t->f, ZONA)) d = &p[i];
    if (!d) { t->seguia = false; return false; }
    if (!t->seguia || !perto(*d, t->anc, PARADO)) { t->seguia = true; t->anc = *d; t->desde = agora; }
    else if (agora - t->desde >= TEMPO) {
        t->fantasma = true;
        t->f = *d;
        t->seguia = false;
        *descobriu = true;
        *o = *d;
        return true;      // este ainda conta: quem chama manda largar sem dar clique
    }
    *o = *d;
    return true;
}
