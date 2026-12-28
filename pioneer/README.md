# Plaquinha do Pioneer

Programa para uma **ESP32 comum** (a do CP2102), que recebe da [telinha](../telinha/README.md), por três fios, o som já pronto e o manda por Bluetooth (A2DP) ao rádio do caminhão. Não usa Wi-Fi. Os botões ▶| e |◀ do Pioneer mudam a rádio na telinha, e o visor mostra a rádio e a música.

- **Com a tela de 2,8" (ES3C28P):** os fios são outros, ver [telinha](../telinha/README.md#placa-de-28-es3c28p).
- **Fios (tela de 3,5"):** GND com GND; GPIO 16 e GPIO 17 com o IO17 e o IO18 da telinha (encaixe de 4 pinos de 1,25 mm abaixo do de 8). A ordem destes dois não importa: a telinha só escuta até descobrir qual é qual. **Alimentação, uma de duas:** (1) um só USB, o da telinha, com o fio de 3,3 V no pino `3V3` da ESP32 (funcionou no primeiro teste; falta confirmar em uso longo); (2) um USB em cada placa, com o fio de 3,3 V isolado. **Com o fio de 3,3 V ligado, nunca pôr o USB na ESP32**: para regravar, tirar primeiro esse fio. Com o cabo MX1.25 usado no primeiro teste, o GND era o fio verde e o de 3,3 V o amarelo; noutro cabo, medir antes.
- **Saber qual fio é o GND sem multímetro:** com as duas placas no mesmo PC e a telinha em Ajustes, encostar um dos fios das pontas ao GND da ESP32. Se a telinha disser "Este fio é o IO18", o GND é o da outra ponta. Nunca encostar os dois do meio: um deles é o de 3,3 V.
- **Gravar:** `plaquinha-pioneer-0.5.0.bin` em `0x0`. Substitui o programa da rádio só com a ESP32 (que se pode gravar de novo).
- **Atualização:** a partir da 0.4.0 recebe os programas novos pelos fios, da telinha, e já não precisa do USB. Entram quando voltar a ligar.
- **Escolher o aparelho:** na telinha, Ajustes > Bluetooth (`bt_viva_*` em `../main/bt.c`, quadros `B` e `A` em `../fio/fio.h`).
- **BOOT:** toque curto = próxima rádio; 3 s = esquecer o aparelho Bluetooth e procurar o Pioneer.
- **Consola (115200):** `aparelho NOME` (vazio = Pioneer), `bt NÚMERO`, `esquecer`, `avrcp`. De 5 em 5 s mostra blocos perdidos e estragados.
- **Sem som:** 1 bipe = sem telinha ou sem Wi-Fi, 2 = a rádio não abre.
- **Ligação:** série a 3 Mbit/s, blocos de 256 quadros com verificação (`../fio`). É a plaquinha que pede os blocos, ao ritmo do Bluetooth.
- **Compilar:** como o programa principal (precisa dos dois patches do ESP-IDF), nesta pasta.

**0.5.0:** procura de aparelhos Bluetooth e escolha pela telinha, com volta ao anterior se o novo não aceitar. Testada em simulação, ligada à telinha, com um Bluetooth de mentira. Confirmada na placa (27 dez 2026).

**0.4.1:** igual à 0.4.0; serve para confirmar nas placas a atualização pelos fios.

**0.4.0:** atualização pelos fios. Esta grava-se ainda pelo cabo, em `0x0`, porque as partições mudaram; o emparelhamento com o Pioneer fica.

**0.3.0:** primeira versão. Ligação à telinha a funcionar nas placas verdadeiras (NodeMCU ESP-32S: P16, P17 e GND). Falta um teste longo, em viagem.
