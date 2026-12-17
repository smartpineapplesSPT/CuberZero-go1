#!/usr/bin/env python3
"""Иконка CuberZ go1 (icon.ico): тёмно-бирюзовый скруглённый квадрат с надписью CZ."""
from PIL import Image, ImageDraw, ImageFont

FONT_BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"

def make(size):
    s = size * 4
    im = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    r = int(s * 0.22)
    # тень
    d.rounded_rectangle([int(s*0.05), int(s*0.08), int(s*0.97), int(s*0.99)], radius=r, fill=(0, 0, 0, 110))
    # корпус
    d.rounded_rectangle([int(s*0.03), int(s*0.03), int(s*0.95), int(s*0.95)], radius=r, fill=(0, 88, 88, 255))
    # верхняя подсветка
    d.rounded_rectangle([int(s*0.09), int(s*0.09), int(s*0.89), int(s*0.42)], radius=int(r*0.6), fill=(0, 138, 138, 255))
    # рамка
    d.rounded_rectangle([int(s*0.03), int(s*0.03), int(s*0.95), int(s*0.95)], radius=r, outline=(190, 235, 235, 255), width=max(2, int(s*0.02)))
    # надпись CZ
    f = ImageFont.truetype(FONT_BOLD, int(s * 0.46))
    text = "CZ"
    bb = d.textbbox((0, 0), text, font=f)
    w, h = bb[2] - bb[0], bb[3] - bb[1]
    x = (s - w) / 2 - bb[0]
    y = (s - h) / 2 - bb[1] + int(s * 0.02)
    d.text((x + int(s*0.012), y + int(s*0.02)), text, font=f, fill=(0, 60, 60, 200))
    d.text((x, y), text, font=f, fill=(255, 255, 255, 255))
    return im.resize((size, size), Image.LANCZOS)

sizes = [256, 128, 64, 48, 32, 24, 16]
imgs = [make(x) for x in sizes]
imgs[0].save("/home/user/build/icon.ico", format="ICO", sizes=[(x, x) for x in sizes])
print("icon.ico written")
