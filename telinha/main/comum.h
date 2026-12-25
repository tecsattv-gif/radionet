#pragma once
// RadioNet na telinha JC3248W535C (ESP32-S3, tela de 3,5" e alto-falante).
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VERSAO     "0.3.0"
#define URL_PADRAO "http://centova5.transmissaodigital.com:8110/"   // Studio Souto Sertanejo Raiz
#define AP_NOME    "RadioNet-Tela"
#define AP_SENHA   "radionet1"

typedef struct { char ssid[33], senha[65]; } cfg_t;
extern cfg_t g_cfg;
void cfg_guardar(void);
int  num_ler(const char *chave, int padrao);
void num_gravar(const char *chave, int v);
void pedir_config(void);          // reinicia no modo de configuração
extern volatile bool g_wifi;      // com IP
int  wifi_sinal(void);            // 0 a 3
void fuso_por(int i);              // 0 Portugal, 1 Europa central, 2 Brasil
bool hora_ler(int *h, int *m, int *dia_sem, int *dia, int *mes);   // false = ainda não acertada

// lista.c: lista de rádios do app WebRádio (Firebase)
#define LISTA_MAX  100
#define LISTA_NOME 48
#define LISTA_URL  400
int  lista_baixar(void);                 // número de rádios guardadas, ou -1 se não deu
int  lista_total(void);
bool lista_ler(int i, char *nome, size_t nmax, char *url, size_t umax);
void lista_codigo(char *out, size_t max);
bool lista_guardar_codigo(const char *c); // "" apaga

// radio.c
typedef enum { R_SEM_WIFI, R_LISTA, R_LIGAR, R_CARREGAR, R_TOCAR, R_ERRO, R_PARADA, R_FORMATO } rest_t;
typedef struct {
    rest_t est;
    int idx, n;                    // posição na lista (0 = primeira); n = 0 sem lista
    char nome[LISTA_NOME], musica[128];
    char formato[8];               // "MP3", "AAC"
    int hz, canais, kbps, reserva; // reserva em %
    uint32_t cortes, quedas;
    unsigned versao_lista;         // muda quando chega uma lista nova
} radio_t;
void radio_iniciar(void);
void radio_estado(radio_t *o);
void radio_mudar(int passo);       // +1 próxima, -1 anterior
void radio_ir(int i);              // rádio i da lista (0 = primeira)
void radio_tocar(bool sim);
bool radio_a_tocar(void);
void radio_atualizar_lista(void);
void radio_volume(int v);          // 0 a 100
int  radio_volume_atual(void);
void radio_volume_guardar(void);

// ligacao.c: fios até à plaquinha do Bluetooth
void lig_iniciar(void);
bool lig_ha(void);                 // a plaquinha responde
bool lig_bluetooth(void);          // e está ligada ao Pioneer
bool lig_ativa(void);              // e o som vai para lá
bool lig_bloco(const int16_t *pcm);
const char *lig_nome(void);
int  lig_gnd(void);                // 17 ou 18: esse fio está encostado ao GND
void lig_so_falante(bool sim);
void lig_diz(char *o, size_t n);

// config_web.c
void config_web_iniciar(void);
// ui.c
void ui_iniciar(void);             // com o LVGL preso
void ui_config(void);              // tela do modo de configuração
void ui_brilho(int v);             // em main.c: luz da tela, 10 a 100
