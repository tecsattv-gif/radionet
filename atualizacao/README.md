# Atualização automática

A telinha lê `versoes.txt` neste diretório (ramo `main`) e, se houver versão mais nova, baixa `telinha.bin` (placa de 3,5") ou `telinha28.bin` (placa de 2,8") e `plaquinha.bin`. **O que for posto aqui chega às placas sozinho.**

Para publicar uma versão: mudar `VERSAO` (`telinha/main/comum.h`) ou `VERSAO_P` (`pioneer/main/main.c`) **e** `PROJECT_VER` no `CMakeLists.txt` da mesma pasta; compilar; copiar `telinha/build/radionet-telinha.bin`, `telinha/build28/radionet-telinha28.bin` (para `telinha28.bin`) e `pioneer/build/radionet-pioneer.bin` (só o programa, não o arquivo completo de 0x0); mudar `versoes.txt`; enviar tudo no mesmo commit. A versão dentro do `.bin` tem de ser igual à de `versoes.txt`, senão a placa recusa-o. Depois de enviar, abrir o `versoes.txt` publicado e confirmar que tem as três linhas: vazio, as placas dizem "não deu, tento depois" (aconteceu na primeira publicação da 0.6.0).
