#pragma once
// JC3248W535C: ligações que o resto do programa usa
#include <stdbool.h>
#define PINO_MCLK  I2S_GPIO_UNUSED
#define PINO_BCLK  42              // amplificador NS4168
#define PINO_LRC   2
#define PINO_DADOS 41
#define FIO_A 17                   // encaixe de 4 pinos, até à plaquinha
#define FIO_B 18
#define FIO_ACHA_GND 1             // esse encaixe não diz qual é o GND
#define REFORCO 1.0f               // alto-falante: sem reforço
static inline void placa_som_iniciar(void) {}
static inline int placa_travou(int *n) { return -1; }
static inline void placa_amp(bool sim) {}
