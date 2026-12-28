#!/bin/sh
# Refaz as letras com acentos e os ícones. Uso: sh fontes.sh PASTA_LVGL/scripts/built_in_font (precisa de npx lv_font_conv)
for s in 16 20 28; do
  ${CONV:-npx lv_font_conv} --bpp 4 --size $s --no-compress --font "$1/Montserrat-Medium.ttf" -r 0x20-0x7E,0xA0-0x17F,0x2013,0x2014,0x2018,0x2019,0x201C,0x201D,0x2026 \
    --font "$1/FontAwesome5-Solid+Brands+Regular.woff" -r 0xF002,0xF004,0xF00B,0xF00C,0xF013,0xF021,0xF026,0xF028,0xF048,0xF04B,0xF04D,0xF051,0xF053,0xF067,0xF1EB,0xF293,0xF2ED,0xF55A --format lvgl --lv-include lvgl.h -o main/rn_$s.c
done
# algarismos do relógio
${CONV:-npx lv_font_conv} --bpp 4 --size 44 --no-compress --font "$1/Montserrat-Medium.ttf" -r 0x20,0x2D,0x30-0x3A --format lvgl --lv-include lvgl.h -o main/rn_44.c
# as mesmas, mais pequenas, para a placa de 2,8"
for s in 12 14 20; do
  ${CONV:-npx lv_font_conv} --bpp 4 --size $s --no-compress --font "$1/Montserrat-Medium.ttf" -r 0x20-0x7E,0xA0-0x17F,0x2013,0x2014,0x2018,0x2019,0x201C,0x201D,0x2026 \
    --font "$1/FontAwesome5-Solid+Brands+Regular.woff" -r 0xF002,0xF004,0xF00B,0xF00C,0xF013,0xF021,0xF026,0xF028,0xF048,0xF04B,0xF04D,0xF051,0xF053,0xF067,0xF1EB,0xF293,0xF2ED,0xF55A --format lvgl --lv-include lvgl.h -o main/p_$s.c
done
${CONV:-npx lv_font_conv} --bpp 4 --size 32 --no-compress --font "$1/Montserrat-Medium.ttf" -r 0x20,0x2D,0x30-0x3A --format lvgl --lv-include lvgl.h -o main/p_32.c
