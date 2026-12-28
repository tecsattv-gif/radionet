#pragma once
// ES3C28P: ligações que o resto do programa usa
#include <stdbool.h>
#define PINO_MCLK  4               // conversor de som ES8311
#define PINO_BCLK  5
#define PINO_LRC   7
#define PINO_DADOS 8
#define FIO_A 43                   // encaixe UART (5V GND TXD RXD), até à plaquinha
#define FIO_B 44
#define FIO_ACHA_GND 0             // os nomes estão escritos na placa
#define REFORCO 3.2f               // alto-falante: +10 dB, com os picos seguros (dsp_forte)
void placa_som_iniciar(void);      // com o relógio do I2S já a andar
int placa_travou(int *n);          // -1, ou o que a tela fazia quando o vigia reiniciou (e quantas vezes)
void placa_amp(bool sim);          // liga o amplificador do alto-falante
