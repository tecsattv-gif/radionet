#pragma once
// Equalizador de 5 bandas, limitador e barras do som. Sem ESP-IDF, para se poder testar no PC.
#include <stddef.h>
#include <stdint.h>
#define EQ_N 5       // 100 Hz, 300 Hz, 1 kHz, 3 kHz, 10 kHz
#define BARRAS 16
void dsp_eq(int banda, int db);              // -10 a +10 dB
void dsp_mono(const int16_t *lr, float *m, size_t fr);   // junta os canais, equaliza e limita (saída -32767..32767)
void dsp_barras(uint8_t o[BARRAS]);          // 0 a 100
