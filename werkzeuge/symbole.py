"""Zeichnet die Menue-Symbole und schreibt sie als kleine Graustufen-Masken nach src/symbole.h.

Jedes Symbol wird stark vergroessert gezeichnet und verkleinert, dadurch hat es glatte Kanten.
Gespeichert wird nur die Deckung (4 Bit je Pixel), die Farben kommen aus src/stil.h.
Zwei Groessen: klein (Listen) und gross (Hauptmenue). Aufruf: python werkzeuge/symbole.py [vorschau.png]
Benoetigt: Pillow
"""
import math
import sys
from pathlib import Path
from PIL import Image, ImageChops, ImageDraw

SS = 16                                   # Vergroesserung beim Zeichnen
KLEIN, GROSS = (0.76, 22), (1.55, 44)     # Skala, Kantenlaenge in Pixeln
# Reihenfolge wie enum Icon in src/main.cpp (IC_NONE fehlt)
NAMEN = ["WLAN", "BT", "GPS", "UHR", "LORA", "NFC", "SUBGHZ", "IR", "MP3", "BUDDY", "NOTIZ", "SD", "EINST",
         "SEARCH", "NODES", "RADAR", "BULB", "SPEAKER", "FOLDER", "FILE", "TV", "AKKU", "MIC", "SAT", "KOMPASS",
         "WAAGE", "FARBEN", "KACHELN", "SCHRIFT", "AUTO", "SPRACHE", "UPDATE", "CHIP", "KANAL", "SCHILD", "USB", "HAUS", "GURKE"]
AUCH_GROSS = {"WLAN", "BT", "GPS", "UHR", "LORA", "NODES", "NFC", "SUBGHZ", "IR", "MP3", "MIC", "WAAGE", "BUDDY", "NOTIZ", "SD", "EINST"}


class Stift:
    """Zeichnet in Einheiten von etwa -11..11 um die Mitte."""
    def __init__(self, skala, n):
        self.bild = Image.new("L", (n * SS, n * SS)); self.d = ImageDraw.Draw(self.bild); self.k = skala * SS; self.c = n * SS / 2
    def P(self, x, y): return self.c + x * self.k, self.c + y * self.k
    def ellipse(self, x, y, rx, ry, f=255): self.d.ellipse((*self.P(x - rx, y - ry), *self.P(x + rx, y + ry)), fill=f)
    def kreis(self, x, y, r, f=255): self.ellipse(x, y, r, r, f)
    def linie(self, pts, b, f=255):
        self.d.line([self.P(*p) for p in pts], fill=f, width=max(1, round(b * self.k)), joint="curve")
        for p in pts: self.kreis(*p, b / 2, f)
    def bogen(self, x, y, r, a0, a1, b, f=255):
        self.linie([(x + r * math.cos(math.radians(a0 + (a1 - a0) * i / 40)), y + r * math.sin(math.radians(a0 + (a1 - a0) * i / 40))) for i in range(41)], b, f)
    def rr(self, x0, y0, x1, y1, r, f=255): self.d.rounded_rectangle((*self.P(x0, y0), *self.P(x1, y1)), r * self.k, fill=f)
    def poly(self, pts, f=255): self.d.polygon([self.P(*p) for p in pts], fill=f)


def glatt(p, n=8):                        # weiche geschlossene Kurve durch die Punkte
    o = []
    for i in range(len(p)):
        a, b, c, d = p[i - 1], p[i], p[(i + 1) % len(p)], p[(i + 2) % len(p)]
        for k in range(n):
            t = k / n
            o.append(tuple(.5 * (2 * b[j] + (c[j] - a[j]) * t + (2 * a[j] - 5 * b[j] + 4 * c[j] - d[j]) * t * t + (3 * b[j] - a[j] - 3 * c[j] + d[j]) * t ** 3) for j in (0, 1)))
    return o


def zeichnen(ic, s):
    k, l, r, p, b = s.kreis, s.linie, s.rr, s.poly, s.bogen
    if ic == "WLAN": k(0, 6.5, 2.3); b(0, 6.5, 7.2, 222, 318, 2.3); b(0, 6.5, 12.8, 222, 318, 2.3)
    elif ic == "BT": l([(-5, -4.8), (5, 4.8), (0, 9.8), (0, -9.8), (5, -4.8), (-5, 4.8)], 2.1)
    elif ic == "GPS": k(0, -3, 7.6); p([(-6.9, .2), (6.9, .2), (0, 10.5)]); k(0, -3, 3.1, 0)
    elif ic == "UHR": k(0, 0, 10); k(0, 0, 7.8, 0); l([(0, -5), (0, 0), (3.8, 2.2)], 2)
    elif ic == "LORA":
        k(0, -2, 2.4); l([(0, 0), (0, 10)], 2.2); l([(-3.6, 10), (3.6, 10)], 2)
        for q in (180, 0): b(0, -2, 6.6, q - 42, q + 42, 2.3); b(0, -2, 11, q - 42, q + 42, 2.3)
    elif ic == "NODES":
        l([(0, -7), (-7.5, 6), (7.5, 6), (0, -7)], 1.7)
        for q in ((0, -7), (-7.5, 6), (7.5, 6)): k(*q, 3.5)
    elif ic == "NFC":
        r(-10.5, -9, 1, 9, 2.4); r(-8.4, -6.9, -1.1, 6.9, 1, 0); r(-6.8, -5, -2.8, -1.4, .7)
        b(-2, 0, 7.4, -44, 44, 2.1); b(-2, 0, 12, -44, 44, 2.1)
    elif ic == "SUBGHZ":
        p([(-.9, -3), (.9, -3), (5, 10.5), (2.6, 10.5), (0, 1.5), (-2.6, 10.5), (-5, 10.5)]); l([(-2.6, 6), (2.6, 6)], 1.6); k(0, -5, 2.5)
        for q in (180, 0): b(0, -5, 6.2, q - 40, q + 40, 2); b(0, -5, 10.4, q - 40, q + 40, 2)
    elif ic == "IR":
        r(-6, -11, 6, 11, 3); k(0, -6.4, 2.2, 0)
        for y in (-.8, 3, 6.8):
            for x in (-2.5, 2.5): k(x, y, 1.3, 0)
    elif ic == "MP3":
        l([(-3, 6.6), (-3, -7.2)], 2); l([(7.6, 4.2), (7.6, -9.6)], 2); p([(-4, -8), (8.6, -11), (8.6, -6.6), (-4, -3.6)]); k(-5.7, 6.8, 3.6); k(4.9, 4.4, 3.6)
    elif ic == "NOTIZ" or ic == "FILE":
        r(-8, -10.5, 8, 10.5, 2.2); p([(2.6, -11), (8.6, -11), (8.6, -5)], 0); p([(2.6, -10.2), (2.6, -5), (7.8, -5)])
        for y, e in ((-2, 4.4), (2, 4.4), (6, 1)):
            if ic == "NOTIZ": l([(-4.4, y), (e, y)], 1.6, 0)
        if ic == "FILE": r(-5.6, -8.2, .6, -3, .8, 0); r(-5.6, -3, 5.6, 8.2, .8, 0)
    elif ic == "SD":
        r(-8, -10.5, 8, 10.5, 2.2); p([(3.6, -11), (8.6, -11), (8.6, -6)], 0)
        for x in (-4.6, -1.2, 2.2): l([(x, -7.6), (x, -4.4)], 1.7, 0)
        r(-4.8, 1.6, 4.8, 7, 1, 0)
    elif ic == "EINST":
        for a in range(0, 360, 45):
            w = math.radians(a); u = (math.cos(w), math.sin(w)); v = (-u[1], u[0])
            p([(u[0] * q + v[0] * z, u[1] * q + v[1] * z) for q, z in ((6, -2.9), (10.8, -1.9), (10.8, 1.9), (6, 2.9))])
        k(0, 0, 7.8); k(0, 0, 3.4, 0)
    elif ic == "SEARCH": k(-2, -2, 8); k(-2, -2, 5.6, 0); l([(4.4, 4.4), (9, 9)], 3)
    elif ic == "RADAR":
        k(0, 0, 10.4); k(0, 0, 8.4, 0); b(0, 0, 4.6, 0, 360, 1.5); p([(0, 0), (3.2, -9), (8.6, -4.6)]); k(0, 0, 1.9); k(-4.4, 3.4, 1.7)
    elif ic == "BULB": k(0, -3, 7.2); p([(-4.6, 1), (4.6, 1), (3.2, 5.6), (-3.2, 5.6)]); l([(-2.6, 7.8), (2.6, 7.8)], 1.7); l([(-1.2, 10.4), (1.2, 10.4)], 1.7)
    elif ic == "SPEAKER": r(-10, -3.8, -4, 3.8, 1); p([(-6, -3.4), (.8, -9), (.8, 9), (-6, 3.4)]); b(.5, 0, 5.2, -45, 45, 2); b(.5, 0, 9.4, -45, 45, 2)
    elif ic == "FOLDER": r(-10.5, -8, -1, 2, 1.8); r(-10.5, -5.4, 10.5, 8.6, 2); l([(-7.4, -1.6), (7.4, -1.6)], 1.3, 0)
    elif ic == "TV": r(-11, -8.6, 11, 6, 2.2); r(-8.8, -6.4, 8.8, 3.8, .9, 0); l([(-4.4, 9), (4.4, 9)], 2); l([(0, 6), (0, 9)], 2.4)
    elif ic == "AKKU": r(-10.5, -5.8, 8.4, 5.8, 2); r(8, -2.6, 11, 2.6, .9); r(-8.4, -3.7, 6.3, 3.7, .8, 0); r(-7, -2.4, 1.4, 2.4, .5)
    elif ic == "MIC": r(-3.9, -11, 3.9, 3.4, 3.9); b(0, -.8, 7.2, 5, 175, 2); l([(0, 7), (0, 10)], 2); l([(-4, 10.2), (4, 10.2)], 2)
    elif ic == "SAT":
        for q in (-1, 1): p([(q * 3.4 + x, q * 3.4 + y) for x, y in ((q * .4 - 2.6, q * .4 + 2.6), (q * .4 + 2.6, q * .4 - 2.6), (q * 6 + 2.6, q * 6 - 2.6), (q * 6 - 2.6, q * 6 + 2.6))])
        p([(-3.2, 0), (0, -3.2), (3.2, 0), (0, 3.2)]); l([(-4, -4), (4, 4)], 1.4)
        b(-3, 3, 4.6, 95, 175, 1.8); b(-3, 3, 8, 95, 175, 1.8)
    elif ic == "KOMPASS": k(0, 0, 10.4); k(0, 0, 8.3, 0); p([(5, -5.6), (-2.6, -2), (2.2, 2.4)]); p([(-5, 5.6), (-2.6, -2), (2.2, 2.4)]); k(0, 0, 1.4, 0)
    elif ic == "WAAGE":
        r(-11.5, -5.5, 11.5, 5.5, 2.6); r(-8, -2.9, 8, 2.9, 2.9, 0); k(0, 0, 2.2)
        for x in (-4, 4): l([(x, -2.6), (x, 2.6)], 1.1)
    elif ic == "FARBEN":
        k(0, 0, 10.4); k(5.4, 6, 4, 0)
        for q in ((-5.4, -.6), (-2.2, -5.8), (3.6, -5.4)): k(*q, 1.8, 0)
    elif ic == "KACHELN":
        for x in (-9.5, .9):
            for y in (-9.5, .9): r(x, y, x + 8.6, y + 8.6, 2)
    elif ic == "SCHRIFT": l([(-10, 8), (-5, -8), (0, 8)], 2.3); l([(-8, 3), (-2, 3)], 2); k(6, 4, 4.8); k(6, 4, 2.6, 0); l([(9.8, 0), (9.8, 8.2)], 2.2)
    elif ic == "AUTO":
        p([(-6.6, -1), (-4.4, -7), (4.4, -7), (6.6, -1)]); p([(-4.4, -1.6), (-3, -5), (3, -5), (4.4, -1.6)], 0); r(-10.5, -1.6, 10.5, 6, 2.2)
        for x in (-6, 6): r(x - 2.2, 4, x + 2.2, 8.6, 1.2); k(x, 1.9, 1.5, 0)
    elif ic == "SPRACHE":
        r(-10.5, -9, 10.5, 5.4, 3); p([(-6, 4), (0, 4), (-6.4, 10.6)])
        for x in (-5, 0, 5): k(x, -1.8, 1.6, 0)
    elif ic == "UPDATE": p([(0, 5.4), (-7.4, -2.4), (7.4, -2.4)]); r(-2.6, -10.6, 2.6, -1, 1); l([(-8.6, 9), (8.6, 9)], 2.6)
    elif ic == "CHIP":
        for q in (-4.6, 0, 4.6): l([(q, -10), (q, 10)], 1.9); l([(-10, q), (10, q)], 1.9)
        r(-7.6, -7.6, 7.6, 7.6, 1.8); r(-3.8, -3.8, 3.8, 3.8, 1, 0)
    elif ic == "KANAL":
        for x, h in ((-8.6, 5), (-2.9, 10), (2.9, 15), (8.6, 20)): r(x - 2, 10 - h, x + 2, 10, 1)
    elif ic == "SCHILD": p(glatt([(0, -10.8), (4.4, -8.4), (9, -7.4), (8.6, 1), (5.4, 7), (0, 10.8), (-5.4, 7), (-8.6, 1), (-9, -7.4), (-4.4, -8.4)])); l([(-4, .4), (-1, 3.6), (4.4, -3.4)], 2.2, 0)
    elif ic == "USB":
        l([(0, 7), (0, -6)], 2); p([(-3.4, -5), (3.4, -5), (0, -11)]); k(0, 8.2, 2.7); l([(0, 4.6), (-5.6, 1.2), (-5.6, -2)], 1.8); l([(0, 2), (5.6, -1.2), (5.6, -3.6)], 1.8); k(-5.6, -2.6, 2.1); r(3.7, -6, 7.5, -2.4, .4)
    elif ic == "HAUS": p([(0, -10.4), (-11, -.4), (11, -.4)]); r(-7.8, -2, 7.8, 9.6, 1.4); r(-2.3, 2.6, 2.3, 10, .6, 0)
    elif ic == "GURKE":
        s.poly(glatt([(-9.6, 5.8), (-9.4, 1.4), (-3, -1.8), (3.4, -6.4), (7.4, -8.8), (10, -6), (8.8, -1), (3.4, 4.6), (-3, 8.4), (-7.4, 8.8)]))
        for q in ((-5.4, 4.4), (-1.4, 1.8), (2.4, -1.2), (5.8, -4.6)): k(*q, 1.1, 0)


# Kruemel von der Seite, nach dem echten Kruemel: Koerper, helles Fell, Ohr
KOERPER = [(-12, 2), (-11.6, -2), (-9.4, -5.4), (-5.5, -7), (-1, -7), (3, -7.2), (6.6, -6.6), (9.6, -4.2), (11.6, -1), (12.2, 1.4), (10.8, 3.4), (8, 4.6), (6.4, 6.4), (2, 7), (-6, 7), (-10.4, 5.8)]
SATTEL = [(-2.6, -9), (1.2, -9), (1.6, -4), (2.4, 1), (4.6, 2.8), (7.4, 1.4), (8.8, -1.4), (8.2, -4.4), (6.6, -8), (10, -7), (14, -1), (13, 4), (9, 6), (6, 9), (-1.6, 9), (-4, 5), (-4.6, 0), (-3.6, -4)]


def kruemel(skala, n):
    a, h, o = Stift(skala, n), Stift(skala, n), Stift(skala, n)
    a.poly(glatt([(4.4, -6), (4.6, -9), (6.6, -9.4), (7.6, -7.4), (7, -5)])); a.poly(glatt(KOERPER))
    for x in (-7.4, 3.6): a.rr(x - 2, 5, x + 2.6, 8.6, 1.5)
    h.poly(glatt(SATTEL)); h.bild = ImageChops.multiply(h.bild, a.bild); h.d = ImageDraw.Draw(h.bild)
    o.poly(glatt([(3.6, -7.2), (1.2, -6.8), (-.4, -4.6), (0, -2.2), (1.8, -2), (3.4, -4)]))
    for q in (a, h): q.ellipse(6.8, -1.9, *((1.15, 1.3) if skala > 1.2 else (1.35, 1.4)), 0)
    return [a.bild, h.bild, o.bild]


def ebenen(ic, groesse):                  # 1 Maske, bei Kruemel 3
    skala, n = groesse
    if ic == "BUDDY": m = kruemel(skala * (1.08 if skala < 1 else 1.12), n)
    else: s = Stift(skala, n); zeichnen(ic, s); m = [s.bild]
    return [q.resize((n, n), Image.BOX) for q in m]


def packen(m):
    v = [(p * 15 + 127) // 255 for p in m.tobytes()]
    return [v[i] << 4 | v[i + 1] for i in range(0, len(v), 2)]


def main():
    aus = ["// Erzeugt von werkzeuge/symbole.py - nicht von Hand aendern.", "// Menue-Symbole als Deckungsmasken (4 Bit je Pixel), Reihenfolge wie enum Icon.", "#pragma once", "#include <stdint.h>", "",
           f"static const int SYM_KLEIN = {KLEIN[1]}, SYM_GROSS = {GROSS[1]}, SYM_N = {len(NAMEN)};"]
    summe = 0
    for art, g in (("K", KLEIN), ("G", GROSS)):
        daten, start = [], []
        for ic in NAMEN:
            if art == "G" and ic not in AUCH_GROSS: start.append(-1); continue
            start.append(len(daten))
            for m in ebenen(ic, g): daten += packen(m)
        summe += len(daten)
        aus.append(f"static const uint8_t SYM_DATEN_{art}[] = {{")
        aus += ["  " + ",".join(map(str, daten[i:i + 32])) + "," for i in range(0, len(daten), 32)]
        aus += ["};", f"static const int32_t SYM_START_{art}[SYM_N] = {{ " + ", ".join(map(str, start)) + " };"]
    ziel = Path(__file__).resolve().parent.parent / "src/symbole.h"
    ziel.write_text("\n".join(aus) + "\n", "utf-8", newline="\n")
    print(len(NAMEN), "Symbole,", summe, "Bytes")
    if len(sys.argv) > 1:
        im = Image.new("RGB", (13 * 72, 3 * 72 + 2 * 140), (17, 26, 46))
        for i, ic in enumerate(NAMEN):
            m = ebenen(ic, KLEIN)[0].resize((66, 66), Image.NEAREST); im.paste((244, 192, 30), (i % 13 * 72 + 3, i // 13 * 72 + 3), m)
        for i, ic in enumerate(sorted(AUCH_GROSS)):
            m = ebenen(ic, GROSS)[0].resize((132, 132), Image.BOX); im.paste((244, 192, 30), (i % 8 * 117, 220 + i // 8 * 138), m)
        im.save(sys.argv[1])


if __name__ == "__main__":
    main()
