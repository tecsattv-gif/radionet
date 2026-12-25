# Atualização automática

A telinha lê `versoes.txt` neste diretório (ramo `main`) e, se houver versão mais nova, baixa `telinha.bin` e `plaquinha.bin`. **O que for posto aqui chega às placas sozinho.**

Para publicar uma versão: mudar `VERSAO` (`telinha/main/comum.h`) ou `VERSAO_P` (`pioneer/main/main.c`) **e** `PROJECT_VER` no `CMakeLists.txt` da mesma pasta; compilar; copiar `telinha/build/radionet-telinha.bin` e `pioneer/build/radionet-pioneer.bin` (só o programa, não o arquivo completo de 0x0); mudar `versoes.txt`; enviar tudo no mesmo commit. A versão dentro do `.bin` tem de ser igual à de `versoes.txt`, senão a placa recusa-o.
