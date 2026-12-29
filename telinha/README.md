# RadioNet telinha (JC3248W535C e ES3C28P)

Web rádio que toca sozinha na tela de 3,5" JC3248W535C (ESP32-S3, 16 MB de flash, 8 MB de PSRAM, tela AXS15231B 320x480 com toque). O som sai no alto-falante ligado à própria tela. A ESP32-S3 não tem o Bluetooth clássico de que o rádio do caminhão precisa: para isso liga-se por fios à [plaquinha do Pioneer](../pioneer/README.md).

**Duas placas, um programa:** a de 3,5" JC3248W535C e a de 2,8" ES3C28P da LCDWIKI (ver [abaixo](#placa-de-28-es3c28p)). As funções são as mesmas. O que é de cada placa está em `placas/35` e `placas/28` (tela, toque, som e `pinos.h`). **Os arquivos não se trocam:** o de uma placa não funciona na outra.

- **Gravar:** `radionet-telinha-0.11.2.bin` (a de 3,5") no endereço `0x0` (ESP Launchpad, DIY). Apaga o programa de fábrica. Gravar de novo não apaga o Wi-Fi nem a lista (ficam em `0x800000`).
- **Configurar:** tudo na própria tela, sem telefone. Na primeira vez abre a escolha do Wi-Fi; escolhe-se a rede, escreve-se a senha e a seguir o código da lista do app WebRádio (`primeira` em `ui.c`). Depois, em Ajustes > Código da lista: código, chave do dono e se a lista chegou. Quem preferir o telefone: Ajustes > Código da lista > Configurar pelo telefone, ou BOOT durante 3 s, e então Wi-Fi `RadioNet-Tela`, senha `radionet1`, página `http://192.168.4.1`.
- **Controle pelo telefone:** Ajustes > Telefone mostra um QR code; com o telefone na mesma rede (hotspot ou Wi-Fi), abre no navegador uma página para trocar de rádio, tocar e parar, volume, equalizador e favoritas (`controle.c`, `controle.html`). Só entra quem tem o código de 6 letras; "Novo código" tira o acesso a quem já entrou. Só liga depois de se abrir essa tela a primeira vez, e pode desligar-se lá. É http na rede local, não funciona de fora dela nem em redes que isolam os aparelhos (alguns Wi-Fi públicos). Ordens: `GET /e` (estado), `GET /l` (lista), `POST /o?x=ordem&v=valor&b=banda&l=lista`, com o cabeçalho `X-Codigo`.
- **Wi-Fi na tela:** Ajustes > Wi-Fi procura as redes de 2,4 GHz; toca-se numa e escreve-se a senha ali mesmo (`redes.c`). A rede nova só fica guardada se der endereço; com a senha errada ou sem resposta (3 falhas ou 40 s) volta sozinha à anterior e diz porquê. Guarda as senhas das últimas 5 redes. Redes WEP e de empresa não aparecem.
- **Bluetooth na tela:** Ajustes > Bluetooth pede à plaquinha (0.5.0 ou mais nova) que procure aparelhos; toca-se num para passar o som para ele. Se não aceitar (3 tentativas ou 45 s), volta ao anterior. Os já emparelhados aparecem sempre. Durante a procura o som pode falhar.
- **Rádios:** a lista do app WebRádio (até 100), por http e https, em MP3, AAC e AAC+. HLS (`.m3u8`) fica de fora. Sem código toca uma rádio de teste.
- **Busca na internet:** Rádios > Buscar na net. Escreve-se o nome ou o estilo, escolhe-se o país, e as rádios vêm do catálogo aberto [Radio Browser](https://www.radio-browser.info). Tocar numa põe-na a tocar; o botão **+ Guardar** põe-na na telinha (até 30, depois das do app) e o caixote do lixo tira-a, depois de perguntar. Se houver código da lista, as guardadas vão 20 s depois para a lista do app (`nuvem.c`) e aparecem no telefone quando ele sincronizar. O caixote do lixo continua a servir depois disso (ver "Quem pode apagar").
- **Segurança da lista do app:** a telinha só acrescenta no fim ou tira as que pode apagar, sem mexer nas outras; antes guarda uma cópia em `listas/{código}COPIA` (no app: "Tenho um código", o código com COPIA no fim); e não escreve se alguém mexeu na lista entretanto.
- **Atualização automática:** 90 s depois de ter Wi-Fi, e de 6 em 6 horas, procura versão nova em [`atualizacao`](../atualizacao/README.md); baixa-a com a rádio a tocar e ela entra quando a telinha voltar a ligar (ou em Ajustes > Reiniciar). Também atualiza a plaquinha, pelos fios. Se um programa novo não aguentar 10 s a funcionar, a placa volta ao anterior. Ajustes > Programa procura logo.
- **Hora:** acerta-se pela internet; o país escolhe-se em Ajustes (Portugal, Espanha/França, Brasil), com horário de verão.
- **Equalizador:** 5 bandas (100 Hz a 10 kHz, -10 a +10 dB) e 6 ajustes prontos, guardados. Um limitador evita a distorção ao reforçar.
- **Cores:** Ajustes > Tela e cores: 8 cores, 4 fundos e o brilho.
- **Abertura:** animação de 4 s ao ligar (`abertura.c`): um dial antigo que acende, o ponteiro corre e para no lugar da rádio escolhida na lista, o chiado vira onda e o nome acende. Usa a cor e o fundo escolhidos e a posição da tela (em pé, deitada e ao contrário). Um toque salta-a. O Wi-Fi e a rádio arrancam ao mesmo tempo, por isso não atrasa nada. `abertura.py` refaz as letras do nome (Yellowtail, Apache 2.0).
- **Quem pode apagar:** cada um só apaga as rádios que pôs. As postas por uma telinha levam no id a marca dela (`tel-XXXXXXXX-...`, um resumo do endereço da placa) e só essa telinha tem o caixote do lixo para elas, também depois de irem para o app. O dono da lista (quem criou o código) apaga qualquer uma: na página de configuração escreve a chave do dono, dada pelo app; em `listas/{código}DONO` está só o SHA-256 de `radionet:CÓDIGO:CHAVE`. Apagar tira a rádio daqui na hora e 20 s depois da lista do app (`nuvem.c`), com cópia antes, sem mexer nas outras e só se ninguém mudou a lista entretanto. A regra é cumprida pela telinha e pelo app; as regras do Firestore não a obrigam.
- **Favoritas:** o coração na tela principal, ou ao lado de cada rádio na lista, põe-na e tira-a das favoritas. Rádios > Favoritas mostra só essas (Todas volta à lista inteira), e então anterior/próxima (na tela, no Pioneer e no BOOT) andam só por elas. Guardam-se na telinha pelo endereço da rádio (até 130), por isso não se perdem quando a lista muda de ordem; não vão para o app.
- **Gráfico do som (analisador de espectro):** tocar nele troca as cores: verde, amarelo e vermelho (de origem), arco-íris, ou a cor da tela. Fica guardado.
- **Girar a tela:** Ajustes > Tela e cores > Girar a tela. Cada toque dá um quarto de volta: em pé, deitada, em pé ao contrário, deitada ao contrário. Fica guardado. As telas têm uma arrumação própria para 480x320 (em `ui.c`, `D(em pé, deitada)`); a imagem é girada ao enviar (`lv_port.c`) e o toque em `esp_bsp.c`.
- **Saída do som:** com a plaquinha ligada ao Pioneer o som vai para lá, em estéreo; senão sai no alto-falante. Cada saída tem o seu volume. Em Ajustes > Som escolhe-se: "Pioneer, se houver", "só alto-falante" ou "só Pioneer" (sem ele, a telinha fica calada).
- **Alto-falante:** conector de 2 pinos do lado do conector de 8 pinos, o mais perto do USB. O outro conector de 2 pinos, ao lado do furinho, é da **bateria**: não ligar lá o alto-falante.
- **Pinos:** tela CS 45, CLK 47, D0-D3 21/48/40/39, TE 38, luz 1; toque SDA 4, SCL 8; som BCLK 42, LRCLK 2, DATA 41; BOOT 0.
- **Compilar:** ESP-IDF 5.5.4, `idf.py build` nesta pasta (3,5") ou `idf.py -B build28 -D PLACA=28 build` (2,8") (sem acesso ao registo de componentes: copiar `lvgl` 8.3.11 e `esp_audio_codec` 2.7.0 para `components/` e usar `IDF_COMPONENT_MANAGER=0`), depois `esptool merge-bin -o radionet-telinha.bin @flash_args` em `build`. `fontes.sh` refaz as letras.
- **Toque fantasma:** o sensor às vezes sente um dedo que não está lá, sempre no mesmo ponto, e os botões deixam de responder. Desde a 0.7.2, um toque parado 3 s no mesmo ponto é ignorado (`placas/35/placa/toque.c`) e o resto da tela continua a funcionar. Se mesmo assim ficar preso: tirar da energia 10 s e ligar sem encostar na tela.
- **Tela e toque:** `placas/35/placa` vem do exemplo do fabricante (Espressif, Apache-2.0), pelo repositório NorthernMan54/JC3248W535EN.

## Placa de 2,8" (ES3C28P)

ESP32-S3R8, 16 MB de flash, 8 MB de PSRAM, tela ILI9341V 240x320 com toque FT6336G, conversor de som ES8311, encaixes para alto-falante e bateria.

- **Gravar:** `radionet-telinha28.bin` em `0x0`. Se o PC não vir a placa: segurar BOOT, carregar e largar RESET, largar BOOT. Na atualização automática chama-se `telinha28`.
- **Alto-falante:** encaixe **SPEAKER** (até 1,5 W em 8 Ω ou 2 W em 4 Ω). O **BAT** é o da bateria (3,7 V): nunca ligar lá o alto-falante.
- **Pioneer:** por fios à [plaquinha](../pioneer/README.md), no encaixe **UART**: `5V` ao pino `5V`, `GND` a `GND`, `TXD` e `RXD` aos GPIO `16` e `17` (a ordem destes dois não importa). Nunca pôr o USB na plaquinha com o fio de 5 V ligado. Só com a bateria esse fio dá menos de 4,2 V, e a plaquinha pode não aguentar: com o Pioneer, usar o USB.
- **Pinos:** tela CS 10, DC 46, SCK 12, MOSI 11, luz 45 (reset comum com a placa); I2C SDA 16, SCL 15 (toque 0x38, som 0x18); reset do toque 18; som MCLK 4, BCLK 5, LRCLK 7, DATA 8; amplificador 1 (liga com 0); UART 43 e 44.
- **Tela:** a própria ILI9341V gira a imagem (`placas/28/placa/tela.c`). As telas são as mesmas da de 3,5", encolhidas por `main/tela.h`; onde isso não chega usa-se `PQ(normal, pequena)`. Letras `p_12` a `p_32`.
- **Fontes dos pinos:** esquema do fabricante em lcdwiki.com/2.8inch_ESP32-S3_Display e os repositórios ngttai/esp32_s3_es3c28p e jvduuren/esphome-es3c28p-light-panel.

**0.13.3:** (publicada só para a placa de 2,8") o vigia das faixas da 0.13.2 contava o tempo desde a primeira espera, não desde o envio: dava "faixa perdida" de 0,5 em 0,5 s sem nada se perder e podia sujar a imagem. Visto na consola da placa (28 dez 2026), onde a rádio seguia sem cortes. Confirmado na placa (29 dez 2026): imagem, toque e a plaquinha ligada pelo encaixe UART, com o Bluetooth do Pioneer ligado. Por confirmar em uso longo: que já não trava.

**0.13.2:** (publicada só para a placa de 2,8") a tela travava, vista duas vezes na placa logo a seguir a trocar de rádio. Causa provável, não provada: o `i2c_master` do ESP-IDF 5.5, que lia o toque dentro da tarefa da tela, perde-se quando a flash está a ser gravada. Agora o I2C é feito à mão, sem interrupções (`placas/28/placa/fios.c`), numa tarefa própria. Se mesmo assim a tela parar 12 s, a placa reinicia sozinha e Ajustes mostra `travou [n]`: 2 e 3 a enviar a imagem, 4 à espera de uma faixa, 5 à espera de outra tarefa, 1 a desenhar. Testado no PC com um FT6336 fingido fio a fio, e em simulação com 24 trocas de rádio seguidas, o toque mudo e faixas perdidas. Por confirmar na placa.

**0.13.1:** (publicada só para a placa de 2,8") alto-falante mais alto: +10 dB, sem os graves abaixo de 150 Hz e com os picos seguros (`dsp_forte`, `REFORCO` em `pinos.h`). Confirmado na placa com a 0.13.0 (28 dez 2026): imagem direita, toque, Wi-Fi, lista de 65 rádios e som, mas baixo. Por confirmar: o som reforçado e os fios.

**0.13.0:** (publicada só para a placa de 2,8") configuração toda na tela: Wi-Fi, código da lista e chave do dono, com o aviso de código errado. Testado no PC nas duas telas, em pé e deitadas, e o arranque em simulação, que apanhou uma falha antiga: um toque nos 0,3 s em que a abertura se desvanece reiniciava a placa (`a_trocar` em `ui.c`). Por confirmar na placa.

**0.12.1:** (só para a placa de 2,8") imagem direita: na 0.12.0 saía espelhada. Confirmado na placa (28 dez 2026), com a 0.12.0: arranca, a tela e as cores funcionam. Por confirmar: a imagem direita, o toque, o som e os fios.

**0.12.0:** (só para a placa de 2,8") primeira versão nesta placa. Testado: todas as telas no PC nas quatro posições; o envio da imagem e o toque contra uma ILI9341 e um FT6336 de mentira; o programa inteiro em simulação (QEMU) com 57 voltas da tela, rádio e página do telefone. A de 3,5" fica na 0.11.2: as telas dela, comparadas ponto a ponto, não mudaram.

**0.11.2:** saída de som "só Pioneer". Alto-falante confirmado na placa.

**0.11.1:** o atalho da página na tela inicial do telefone tem o ícone do app WebRádio (`icone.png`, feito a partir de `assets/icon.png` do app).

**0.11.0:** controle pelo telefone, no navegador, com QR code e código de acesso. Testado com o programa em simulação (QEMU) comandado por um navegador Chrome, com a rádio a tocar: sem cortes nem perda de memória. Na placa, a página abre no telefone que dá o hotspot.

**0.10.0:** procurar e escolher o Wi-Fi e o Bluetooth em Ajustes. Telas testadas no PC, em pé e deitadas; troca de rede testada com um Wi-Fi de mentira; Bluetooth testado com as duas placas em simulação e um Bluetooth de mentira. Confirmado nas placas (27 dez 2026): liga bem ao Wi-Fi e ao Bluetooth e não trava.

**0.9.1:** no gráfico, as cores quentes começam ainda mais em baixo (amarelo a 24% da altura, laranja a 36%, vermelho a 48%). Testado no PC. Por confirmar na placa.

**0.9.0:** apagar rádios que já estão no app, cada um só as suas e o dono qualquer uma; botões Todas e Favoritas. Testado no PC com um Firestore de mentira (lista de outra pessoa, mudança a meio, arrependimento, chave certa e errada). Por confirmar com o verdadeiro.

**0.8.0:** favoritas. Testado no PC, em pé e deitado, com toques simulados. Mais memória para o arranque (sobravam 472 bytes); 37 arranques seguidos em simulação sem falhas. Por confirmar na placa.

**0.7.3:** no gráfico, o amarelo, o laranja e o vermelho começam mais em baixo, com mais tons (a música anda quase sempre a meia altura). Confirmado na placa.

**0.7.2:** proteção contra o toque fantasma, lê dois toques ao mesmo tempo (antes, com o fantasma e o dedo juntos, não lia nenhum), e ao reiniciar espera que o dedo saia da tela. Filtro testado no PC. Por confirmar na placa.

**0.7.1:** gráfico do som colorido, com três estilos. Testado no PC em pé e deitado. Confirmado na placa.

**0.7.0:** abertura animada. Testada no PC em pé e deitada, com e sem lista, e o arranque em simulação. Confirmado na placa: a atualização pelo Wi-Fi e a abertura ao ligar.

**0.6.4:** corrige a telinha que não ligava ao Wi-Fi com o hotspot ao lado (`[2]`, `[4]`, `[205]`; na consola `wifi:m f auth`, "m f" = sem memória). A tela e o índice da lista de rádios ocupavam quase toda a memória interna: na placa sobravam 8 kB e o Wi-Fi não conseguia enviar. Agora as peças da tela (LVGL) e o índice das definições ficam na PSRAM e o envio da imagem usa metade. Em simulação, com 65 rádios e a tela deitada, a memória livre antes de ligar o Wi-Fi passou de 94 para 180 kB. A mensagem de falha mostra o sinal, o canal e a memória livre. Confirmado na placa: liga ao hotspot, acerta a hora e toca (MP3 128 kbps, tela deitada), sem a plaquinha. Com a plaquinha, o Wi-Fi e o Pioneer ficam ligados ao mesmo tempo; falta confirmar o som sem cortes.

**0.6.3:** (só teste, não publicada) mostrava o sinal e experimentava várias forças de transmissão; não era essa a causa.

**0.6.2:** quando não liga ao Wi-Fi, a tela diz por que motivo, com o número do ESP-IDF: `[201]` não acha a rede (e quantas redes vê), `[15]`, `[202]` e `[204]` senha, `[210]` e `[211]` segurança, `[5]` hotspot cheio, `[2]` não respondeu. Antes dizia sempre "Ligue o hotspot", mesmo com a senha errada. Já não interrompe uma ligação a meio, procura em todos os canais (12 e 13 também) e liga ao sinal mais forte. Na página de configuração, mudar o nome da rede sem escrever a senha apagava a senha sem avisar: agora pede-a (há uma opção para redes sem senha). Mensagens testadas no PC e arranque em simulação; o Wi-Fi está por confirmar na placa.

**0.6.1:** a atualização continua de onde parou se a internet cair (até 8 vezes) e Ajustes diz por que motivo não deu ("resposta 429", "sem ligação", "caiu nos 40%"...). Testado em simulação com um servidor que corta a ligação.

**0.6.0:** girar a tela nas quatro posições; na busca, um texto comprido mostra o fim. Testado no PC com o envio da imagem e o toque verdadeiros, e em simulação (QEMU, com tela e toque de mentira): 20 voltas seguidas sem reiniciar nem gastar memória, e a posição guardada ao desligar. Confirmado na placa: a tela deitada sai direita, com a rádio a tocar no Pioneer.

**0.5.0:** (confirmado na placa: a rádio guardada aparece no telefone) as rádios guardadas na telinha passam para a lista do app. Testado em simulação com um servidor que imita o Firestore: erro 500, lista mudada ao mesmo tempo, resposta cortada, telefone a mandar por cima uma lista antiga, rádios tiradas no telefone. Por confirmar com o Firestore verdadeiro.

**0.4.2:** botão "+ Guardar" grande e colorido, aviso com o número da rádio guardada, pergunta antes de tirar. Chega às placas pela atualização automática.

**0.4.1:** confirmado na placa: a busca no Radio Browser verdadeiro e guardar. A 0.4.0 ficava com a tela preta (a tela consultava a busca antes de ela estar criada, e a placa reiniciava sem parar). Quem tem a 0.4.0 grava esta pelo cabo, em `0x0`. Agora o programa completo, com as telas e o toque, também é testado em simulação.

**0.4.0 (não usar):** busca de rádios na internet; atualização automática das duas placas; o texto "Now Playing info goes here" já não aparece. Testado em simulação (QEMU, as duas placas ligadas, com servidores locais): busca, guardar e tirar, passar as duas de 0.4.0 a 0.4.1 com a rádio a tocar, sem cortes. Por confirmar nas placas verdadeiras: a atualização por https. As partições mudaram: esta versão grava-se pelo cabo, em `0x0`, nas duas placas.

**0.3.0:** menu de cores; ligação por fios à plaquinha do Pioneer (`main/ligacao.c`); equalizador em estéreo; ajuda na tela para descobrir o fio do GND. Cores e ligação por fios confirmadas nas placas.

**0.2.0:** relógio e data, barras que mexem com a música e equalizador (`main/dsp.c`). Cores mais neutras. O formato do som vê-se nos próprios dados, porque há rádios que anunciam MP3 e mandam AAC (caso provável da Radio Retroativa); se não for MP3 nem AAC, a tela avisa. Kbps medidos (o descodificador não os diz em MP3). A tela só redesenha o que mudou. Mais memória interna livre (na 0.1.0 sobravam ~30 kB). Confirmado na placa: hora, barras e a Radio Retroativa (AAC).

**0.1.0:** primeira versão. Testados em simulação (QEMU) a lista, o MP3, o AAC, redirecionamentos, listas .pls, saltar rádios que não abrem e trocas rápidas; telas testadas no PC. Confirmado na placa: tela, toque, Wi-Fi, lista, http, https, MP3 e AAC.
