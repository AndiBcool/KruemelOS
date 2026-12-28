"""Erzeugt die Bilder des Web-Flashers: Kruemel-Animationen (1:1 aus src/kruemel_bilder.h) als PNG-Streifen
und zwei Ausschnitte aus dem Entwurfsbild. Aufruf: python werkzeuge/webflasher_bilder.py ENTWURF.jpg"""
import re, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageChops
P = Path(__file__).resolve().parent.parent
Z = P / "webflasher/bilder"
q = (P / "src/kruemel_bilder.h").read_text("utf-8")
anims = [(n, *map(int, z)) for *z, n in re.findall(r"\{\s*(\d+), (\d+), (\d+), (\d+), (\d+), (\d+) \},\s*// (\w+)", q)]
start = list(map(int, re.search(r"KRUEMEL_START\[\] = \{([^}]*)", q)[1].split(",")))
d = bytes(map(int, re.findall(r"\d+", q[q.index("KRUEMEL_DATEN[] = {") + 19:].split("}")[0])))
for name, bilder, w, h, ox, ms, erstes in anims:
    s = Image.new("RGBA", (w * bilder, h))
    for b in range(bilder):
        i = start[erstes + b]
        for y in range(h):
            n = d[i]; i += 1; x = 0
            for _ in range(n):
                x += d[i]; l = d[i + 1]; i += 2
                for _ in range(l):
                    v = d[i] << 8 | d[i + 1]; i += 2
                    s.putpixel((b * w + x, y), ((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31, 255)); x += 1
    s.save(Z / f"{name.lower()}.png", optimize=True)
    print(name, bilder, w, h, ms)
if len(sys.argv) > 1:
    e = Image.open(sys.argv[1]).convert("RGB")
    k = e.crop((5, 0, 485, 294)); m = Image.new("L", k.size, 0)
    ImageDraw.Draw(m).ellipse((12, -58, 468, 400), fill=255)
    k.putalpha(m.filter(ImageFilter.GaussianBlur(5))); k.save(Z / "kruemel_held.webp", quality=90)
    c = e.crop((1035, 262, 1335, 480)); m = Image.new("L", c.size, 0)
    ImageDraw.Draw(m).polygon([(8, 74), (14, 68), (208, 8), (220, 10), (290, 122), (292, 138), (286, 146), (74, 211), (62, 209), (8, 88)], fill=255)
    c.putalpha(m.filter(ImageFilter.GaussianBlur(.8))); c.save(Z / "cardputer.webp", quality=90)
