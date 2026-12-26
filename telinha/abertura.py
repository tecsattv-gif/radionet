#!/usr/bin/env python3
# Refaz main/abertura_img.c (o nome RadioNet e o seu brilho, só transparências: a cor é posta na placa).
# Uso: python3 abertura.py Yellowtail.ttf   (letra Yellowtail, licença Apache 2.0; precisa de pillow)
import sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter
W, H, E = 304, 124, 4
f = ImageFont.truetype(sys.argv[1], 84 * E)
g = Image.new('L', (W * E, H * E))
d = ImageDraw.Draw(g)
b = d.textbbox((0, 0), 'RadioNet', font=f)
x, y = (W * E - (b[2] - b[0])) // 2 - b[0], (H * E - (b[3] - b[1])) // 2 - b[1] - 4 * E
d.text((x, y), 'RadioNet', font=f, fill=255)
# risco por baixo, como nos emblemas dos rádios antigos
yb = y + b[3] + 7 * E
d.polygon([(x + b[0] + 26 * E, yb + 3 * E), (x + b[2] - 8 * E, yb - 3 * E), (x + b[2] - 44 * E, yb + 3 * E), (x + b[0] + 30 * E, yb + 5 * E)], fill=255)
nome = g.resize((W, H), Image.LANCZOS)
a = nome.filter(ImageFilter.GaussianBlur(4)).point(lambda v: int(v * .75))
c = nome.filter(ImageFilter.GaussianBlur(12)).point(lambda v: min(255, int(v * 1.1)))
brilho = Image.new('L', (W, H))
brilho.putdata([min(255, p + q) for p, q in zip(a.getdata(), c.getdata())])
m = Image.new('L', (W, H), 0)                       # o brilho morre antes da borda da imagem
ImageDraw.Draw(m).rectangle([10, 10, W - 11, H - 11], fill=255)
m = m.filter(ImageFilter.GaussianBlur(5))
brilho.putdata([p * q // 255 for p, q in zip(brilho.getdata(), m.getdata())])
with open('main/abertura_img.c', 'w') as o:
    o.write('// Feito por abertura.py\n#include "lvgl.h"\n')
    for n, im in (('nome', nome), ('brilho', brilho)):
        p = im.tobytes()
        o.write(f'static const uint8_t d_{n}[] = {{\n' + '\n'.join(','.join(map(str, p[i:i + 32])) + ',' for i in range(0, len(p), 32)) + '\n};\n')
        o.write(f'const lv_img_dsc_t ab_{n} = {{.header = {{.cf = LV_IMG_CF_ALPHA_8BIT, .w = {W}, .h = {H}}}, .data_size = sizeof d_{n}, .data = d_{n}}};\n')
