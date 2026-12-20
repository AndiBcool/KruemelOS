"""Erzeugt Bildschirmfotos von KrümelOS am PC (fuer README/GitHub).

Die Zeichenroutinen der Firmware (main.cpp, buddy.h) sind hier 1:1 nachgebaut,
mit denselben Grundfunktionen wie M5GFX/LovyanGFX (Kreise, Rundrechtecke,
Linien, Dreiecke), den echten DejaVu-Schriften aus M5GFX und Kruemels echten
Sprites aus src/kruemel_bilder.h. Das Hauptmenue-Bild ("bild") ist wie am
Geraet ein 8-Bit-Canvas (RGB332), die Kruemel-Seiten sind 16 Bit (RGB565).

Ausgabe: docs/bilder/*.png, 3-fach vergroessert (Pixel bleiben scharf).
Aufruf (im Projektordner):  python werkzeuge/bildschirme.py
Benoetigt: Pillow, qrcode   (pip install pillow qrcode)
"""
import math
import random
import re
from pathlib import Path

import qrcode
from PIL import Image

PROJEKT = Path(__file__).resolve().parent.parent
SRC = PROJEKT / "src"
FONTS = PROJEKT / ".pio/libdeps/cardputer-adv/M5GFX/src/lgfx/Fonts/Custom"
AUS = PROJEKT / "docs/bilder"
W, H, KOPF, FUSS = 240, 135, 26, 18
ZOOM = 3


def c565(r, g, b):
    return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3


def q332(c):
    """RGB565 -> RGB332 -> wieder RGB565, genau wie LovyanGFX (8-Bit-Canvas)."""
    r3, g3, b2 = (c >> 13) & 7, (c >> 8) & 7, (c >> 3) & 3
    r8 = ((r3 << 3) + r3 << 2) + (r3 >> 1)
    g8 = ((g3 << 3) + g3 << 2) + (g3 >> 1)
    return c565(r8 & 255, g8 & 255, b2 * 0x55)


# --------------------------------------------------------------------------
# Schriften (Adafruit-GFX-Format aus M5GFX)
class Font:
    def __init__(self, datei):
        t = (FONTS / datei).read_text("utf-8")
        bm = t[t.index("Bitmaps[] PROGMEM = {") :]
        bm = bm[: bm.index("};")]
        self.bits = bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{2})", bm))
        gl = t[t.index("Glyphs[] PROGMEM = {") :]
        gl = gl[: gl.index("};")]
        self.g = [tuple(int(v) for v in m) for m in
                  re.findall(r"\{\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),\s*(-?\d+)\s*\}", gl)]

    def glyph(self, ch):
        i = ord(ch) - 0x20
        return self.g[i] if 0 <= i < len(self.g) else self.g[0]

    def breite(self, s):                       # LovyanGFX text_width()
        links = rechts = 0
        for ch in s:
            off, w, h, adv, xo, yo = self.glyph(ch)
            if links == 0 and rechts == 0 and xo < 0:
                links = rechts = -xo
            rechts = links + max(adv, w + xo)
            links += adv
        return rechts


class Schrift:
    def __init__(self, font, gross, klein, punkt):
        self.font, self.gross, self.klein, self.punkt = font, gross, klein, punkt


KLEIN = Schrift(Font("DejaVu12.h"), 9, 7, 2)
MITTEL = Schrift(Font("DejaVu18.h"), 13, 10, 2)
GROSS = Schrift(Font("DejaVu24.h"), 18, 13, 3)
UML = {"ä": "a", "ö": "o", "ü": "u", "Ä": "A", "Ö": "O", "Ü": "U"}


# --------------------------------------------------------------------------
# Canvas mit den LovyanGFX-Grundfunktionen
class Canvas:
    def __init__(self, w=W, h=H, bit8=False):
        self.w, self.h, self.bit8 = w, h, bit8
        self.px = [0] * (w * h)
        self.clip = None

    def farbe(self, c):
        return q332(c) if self.bit8 else c

    def color565(self, r, g, b):
        return c565(r, g, b)

    # --- Grundlagen
    def rect(self, x, y, w, h, c):
        if w <= 0 or h <= 0:
            return
        x0, y0, x1, y1 = max(x, 0), max(y, 0), min(x + w, self.w), min(y + h, self.h)
        if self.clip:
            cx, cy, cw, ch = self.clip
            x0, y0, x1, y1 = max(x0, cx), max(y0, cy), min(x1, cx + cw), min(y1, cy + ch)
        c = self.farbe(c)
        for yy in range(y0, y1):
            b = yy * self.w
            for xx in range(x0, x1):
                self.px[b + xx] = c

    fillRect = rect

    def hl(self, x, y, w, c): self.rect(x, y, w, 1, c)
    def vl(self, x, y, h, c): self.rect(x, y, 1, h, c)
    drawFastHLine = hl
    drawFastVLine = vl

    def drawPixel(self, x, y, c): self.rect(x, y, 1, 1, c)
    def fillScreen(self, c): self.rect(0, 0, self.w, self.h, c)

    def drawRect(self, x, y, w, h, c):
        self.hl(x, y, w, c); self.hl(x, y + h - 1, w, c)
        self.vl(x, y + 1, h - 2, c); self.vl(x + w - 1, y + 1, h - 2, c)

    def fillCircleHelper(self, x, y, r, corners, delta, c):
        if r <= 0:
            return
        delta += 1
        f, ddy, ddx, i = 1 - r, -(r << 1), 1, 0
        while True:
            ln = 0
            while f < 0:
                ddx += 2; f += ddx; ln += 1
            i += ln
            ddy += 2; f += ddy
            if corners & 1:
                if ln: self.rect(x - r, y + i - ln + 1, (r << 1) + delta, ln, c)
                self.hl(x - i, y + r, (i << 1) + delta, c)
            if corners & 2:
                self.hl(x - i, y - r, (i << 1) + delta, c)
                if ln: self.rect(x - r, y - i, (r << 1) + delta, ln, c)
            r -= 1
            if not i < r:
                break

    def fillCircle(self, x, y, r, c):
        x, y, r = int(x), int(y), int(r)
        self.hl(x - r, y, (r << 1) + 1, c)
        self.fillCircleHelper(x, y, r, 3, 0, c)

    def drawCircle(self, x, y, r, c):
        if r <= 0:
            self.drawPixel(x, y, c); return
        f, ddy, ddx, i, j = 1 - r, -(r << 1), 1, 0, -1
        while True:
            while f < 0:
                i += 1; ddx += 2; f += ddx
            ddy += 2; f += ddy
            for (a, b, l) in ((x - i, y + r, i - j), (x - i, y - r, i - j), (x + j + 1, y - r, i - j), (x + j + 1, y + r, i - j)):
                self.hl(a, b, l, c)
            for (a, b, l) in ((x + r, y + j + 1, i - j), (x + r, y - i, i - j), (x - r, y - i, i - j), (x - r, y + j + 1, i - j)):
                self.vl(a, b, l, c)
            j = i
            r -= 1
            if not i < r:
                break

    def fillEllipse(self, x, y, rx, ry, c):
        x, y, rx, ry = int(x), int(y), int(rx), int(ry)
        if ry == 0: self.hl(x - rx, y, (rx << 1) + 1, c); return
        if rx == 0: self.vl(x, y - ry, (ry << 1) + 1, c); return
        if rx < 0 or ry < 0: return
        rx2, ry2 = rx * rx, ry * ry
        self.hl(x - rx, y, (rx << 1) + 1, c)
        i, yt, xt = 0, 0, rx
        s = (rx2 << 1) + ry2 * (1 - (rx << 1))
        while True:
            while s < 0:
                yt += 1; s += rx2 * ((yt << 2) + 2)
            self.rect(x - xt, y - yt, (xt << 1) + 1, yt - i, c)
            self.rect(x - xt, y + i + 1, (xt << 1) + 1, yt - i, c)
            i = yt
            xt -= 1; s -= xt * ry2 << 2
            if not rx2 * yt <= ry2 * xt:
                break
        xt, yt = 0, ry
        s = (ry2 << 1) + rx2 * (1 - (ry << 1))
        while True:
            while s < 0:
                xt += 1; s += ry2 * ((xt << 2) + 2)
            self.hl(x - xt, y - yt, (xt << 1) + 1, c)
            self.hl(x - xt, y + yt, (xt << 1) + 1, c)
            yt -= 1; s -= yt * rx2 << 2
            if not ry2 * xt <= rx2 * yt:
                break

    def drawEllipse(self, x, y, rx, ry, c):
        rx2, ry2 = rx * rx, ry * ry
        i, xt, yt = -1, 0, ry
        s = (ry2 << 1) + rx2 * (1 - (ry << 1))
        while True:
            while s < 0:
                xt += 1; s += ry2 * ((xt << 2) + 2)
            self.hl(x - xt, y - yt, xt - i, c); self.hl(x + i + 1, y - yt, xt - i, c)
            self.hl(x + i + 1, y + yt, xt - i, c); self.hl(x - xt, y + yt, xt - i, c)
            i = xt
            yt -= 1; s -= yt * rx2 << 2
            if not ry2 * xt <= rx2 * yt:
                break
        i, yt, xt = -1, 0, rx
        s = (rx2 << 1) + ry2 * (1 - (rx << 1))
        while True:
            while s < 0:
                yt += 1; s += rx2 * ((yt << 2) + 2)
            self.vl(x - xt, y - yt, yt - i, c); self.vl(x - xt, y + i + 1, yt - i, c)
            self.vl(x + xt, y + i + 1, yt - i, c); self.vl(x + xt, y - yt, yt - i, c)
            i = yt
            xt -= 1; s -= xt * ry2 << 2
            if not rx2 * yt <= ry2 * xt:
                break

    def drawRoundRect(self, x, y, w, h, r, c):
        w -= 1; h -= 1
        ln = (r << 1) + 1
        y1, y0 = y + h - r, y + r
        self.vl(x, y0 + 1, h - ln, c); self.vl(x + w, y0 + 1, h - ln, c)
        x1, x0 = x + w - r, x + r
        self.hl(x0 + 1, y, w - ln, c); self.hl(x0 + 1, y + h, w - ln, c)
        f, ddy, ddx, ln = 1 - r, -(r << 1), 1, 0
        i = 0
        while i <= r:
            ln += 1
            if f >= 0:
                self.hl(x0 - i, y0 - r, ln, c); self.hl(x0 - i, y1 + r, ln, c)
                self.hl(x1 + i - ln + 1, y1 + r, ln, c); self.hl(x1 + i - ln + 1, y0 - r, ln, c)
                self.vl(x1 + r, y1 + i - ln + 1, ln, c); self.vl(x0 - r, y1 + i - ln + 1, ln, c)
                self.vl(x1 + r, y0 - i, ln, c); self.vl(x0 - r, y0 - i, ln, c)
                ln = 0; r -= 1; ddy += 2; f += ddy
            ddx += 2; f += ddx
            i += 1

    def fillRoundRect(self, x, y, w, h, r, c):
        y2, y1 = y + r, y + h - r - 1
        ddy = -(r << 1)
        delta = w + ddy
        self.rect(x, y2, w, h + ddy, c)
        x0, f, ddx, ln = x + r, 1 - r, 1, 0
        i = 0
        while i <= r:
            ln += 1
            if f >= 0:
                self.rect(x0 - r, y2 - i, (r << 1) + delta, ln, c)
                self.rect(x0 - r, y1 + i - ln + 1, (r << 1) + delta, ln, c)
                if i == r:
                    break
                ln = 0
                self.hl(x0 - i, y1 + r, (i << 1) + delta, c)
                ddy += 2; f += ddy
                self.hl(x0 - i, y2 - r, (i << 1) + delta, c)
                r -= 1
            ddx += 2; f += ddx
            i += 1

    def drawLine(self, x0, y0, x1, y1, c):
        steep = abs(y1 - y0) > abs(x1 - x0)
        if steep:
            x0, y0, x1, y1 = y0, x0, y1, x1
        if x0 > x1:
            x0, x1, y0, y1 = x1, x0, y1, y0
        dy, ystep, dx = abs(y1 - y0), (1 if y1 > y0 else -1), x1 - x0
        err = dx >> 1
        xs, dlen = x0, 0
        while True:
            dlen += 1
            err -= dy
            if err < 0:
                if steep: self.rect(y0, xs, 1, dlen, c)
                else: self.rect(xs, y0, dlen, 1, c)
                err += dx; xs = x0 + 1; dlen = 0; y0 += ystep
            x0 += 1
            if x0 > x1:
                break
        if dlen:
            if steep: self.rect(y0, xs, 1, dlen, c)
            else: self.rect(xs, y0, dlen, 1, c)

    def fillTriangle(self, x0, y0, x1, y1, x2, y2, c):
        x0, y0, x1, y1, x2, y2 = (int(v) for v in (x0, y0, x1, y1, x2, y2))
        if y0 > y1: x0, y0, x1, y1 = x1, y1, x0, y0
        if y1 > y2: x1, y1, x2, y2 = x2, y2, x1, y1
        if y0 > y1: x0, y0, x1, y1 = x1, y1, x0, y0
        if y0 == y2:
            a, b = min(x0, x1, x2), max(x0, x1, x2)
            self.hl(a, y0, b - a + 1, c); return
        if (x1 - x0) * (y2 - y0) == (x2 - x0) * (y1 - y0):
            self.drawLine(x0, y0, x2, y2, c); return
        dy1, dy2 = y1 - y0, y2 - y0
        change = (x1 - x0) * dy2 > (x2 - x0) * dy1
        dx1, dx2 = abs(x1 - x0), abs(x2 - x0)
        xs1, xs2 = (-1 if x1 < x0 else 1), (-1 if x2 < x0 else 1)
        a = b = x0
        if change:
            dx1, dx2, dy1, dy2, xs1, xs2 = dx2, dx1, dy2, dy1, xs2, xs1
        e1 = (max(dx1, dy1) >> 1) + (min(dx1, dy1) if xs1 < 0 else dx1)
        e2 = (max(dx2, dy2) >> 1) + (min(dx2, dy2) if xs2 > 0 else dx2)
        if y0 != y1:
            while True:
                e1 -= dx1
                while e1 < 0: e1 += dy1; a += xs1
                e2 -= dx2
                while e2 < 0: e2 += dy2; b += xs2
                self.hl(a, y0, b - a + 1, c)
                y0 += 1
                if not y0 < y1: break
        if change:
            b = x1; xs2 = -1 if x2 < x1 else 1; dx2 = abs(x2 - x1); dy2 = y2 - y1
            e2 = (max(dx2, dy2) >> 1) + (min(dx2, dy2) if xs2 > 0 else dx2)
        else:
            a = x1; dx1 = abs(x2 - x1); dy1 = y2 - y1; xs1 = -1 if x2 < x1 else 1
            e1 = (max(dx1, dy1) >> 1) + (min(dx1, dy1) if xs1 < 0 else dx1)
        while True:
            e1 -= dx1
            while e1 < 0:
                e1 += dy1; a += xs1
                if a == x2: break
            e2 -= dx2
            while e2 < 0:
                e2 += dy2; b += xs2
                if b == x2: break
            self.hl(a, y0, b - a + 1, c)
            y0 += 1
            if not y0 <= y2: break

    # --- Text (wie src/text.h: Umlaute = Grundbuchstabe + zwei Punkte)
    def zeichen(self, font, ch, x, y, c):
        off, w, h, adv, xo, yo = font.glyph(ch)
        bit = 0
        for yy in range(h):
            for xx in range(w):
                if font.bits[off + (bit >> 3)] & (0x80 >> (bit & 7)):
                    self.drawPixel(x + xo + xx, y + yo + yy, c)
                bit += 1

    def text(self, s, t, x, y, c, zeichnen=True):
        start = x
        i = 0
        while i < len(t):
            ch = t[i]; i += 1
            if ch == "°":
                rad = max(2, s.gross // 5)
                if zeichnen: self.drawCircle(x + rad + 1, y - s.gross + rad, rad, c)
                x += 2 * rad + 3; continue
            umlaut = ch in UML
            b = "ss" if ch == "ß" else UML.get(ch, ch)
            if ord(b[0]) > 0x7E: b = "?"
            br = s.font.breite(b)
            if zeichnen:
                xo = s.font.glyph(b[0])[4]
                xx = x - xo if xo < 0 else x      # LovyanGFX schiebt bei negativem Versatz
                for z in b:
                    self.zeichen(s.font, z, xx, y, c); xx += s.font.glyph(z)[3]
                if umlaut:
                    hh = s.klein if b >= "a" else s.gross
                    py = y - hh - s.punkt - 2
                    m = x + br // 2
                    self.rect(m - s.punkt - 1, py, s.punkt, s.punkt, c)
                    self.rect(m + 1, py, s.punkt, s.punkt, c)
            x += br
        return x - start

    def breite(self, s, t): return self.text(s, t, 0, 0, 0, False)
    def links(self, s, t, x, y, c): self.text(s, t, x, y, c)
    def rechts(self, s, t, x, y, c): self.text(s, t, x - self.breite(s, t), y, c)

    def qrcode(self, text, x, y, w):
        q = qrcode.QRCode(version=None, error_correction=qrcode.constants.ERROR_CORRECT_L, border=0)
        q.add_data(text); q.make(fit=True)
        m = q.get_matrix(); n = len(m)
        d = w // n; off = (w - n * d) >> 1
        self.rect(x, y, w, w, 0xFFFF)
        for iy in range(n):
            for ix in range(n):
                if m[iy][ix]: self.rect(x + off + ix * d, y + off + iy * d, d, d, 0)

    # --- Kruemel-Sprite (Lauflaengen-Daten aus src/kruemel_bilder.h)
    def kruemel(self, nr, x0, oben, spiegel=False):
        a = ANIM[nr]
        d = DATEN[START[a[5] + KRBILD.get(nr, 0)]:]
        i = 0
        for y in range(a[2]):
            n = d[i]; i += 1
            x = x0
            for _ in range(n):
                x += d[i]; l = d[i + 1]; i += 2
                for k in range(l):
                    col = d[i + 2 * k] << 8 | d[i + 2 * k + 1]
                    px = x0 + (a[1] - 1 - (x - x0) - k) if spiegel else x + k
                    if 0 <= px < self.w and 0 <= oben + y < self.h:
                        self.px[(oben + y) * self.w + px] = col
                i += 2 * l; x += l

    def kopie(self, bit8=False):
        n = Canvas(self.w, self.h, bit8); n.px = list(self.px); return n

    def png(self, name):
        img = Image.new("RGB", (self.w, self.h))
        img.putdata([(((p >> 11) & 31) * 255 // 31, ((p >> 5) & 63) * 255 // 63, (p & 31) * 255 // 31) for p in self.px])
        img = img.resize((self.w * ZOOM, self.h * ZOOM), Image.NEAREST)
        AUS.mkdir(parents=True, exist_ok=True)
        img.save(AUS / name, optimize=True)
        print("  ", name)


# Sprite-Daten einlesen
_kb = (SRC / "kruemel_bilder.h").read_text("utf-8")
ANIM = [tuple(int(v) for v in m) for m in re.findall(r"\{ (\d+), (\d+), (\d+), (\d+), (\d+), (\d+) \}", _kb)]
START = [int(v) for v in re.search(r"KRUEMEL_START\[\] = \{([^}]*)\}", _kb).group(1).split(",")]
DATEN = bytes(int(v, 0) for v in re.search(r"KRUEMEL_DATEN\[\] = \{([^}]*)\}", _kb, re.S).group(1).replace("\n", "").split(",") if v.strip())
KA_IDLE, KA_KAUEN, KA_SCHLAFEN, KA_FREUEN, KA_PIEPSEN, KA_LAUFEN = range(6)
KRBILD = {}                 # Animation -> Bildnummer

# --------------------------------------------------------------------------
# Firmware-Zustand fuer die Fotos
EN = False
def T(de, en): return en if EN else de

DUNKEL = dict(hg=0x0884, text=0xFFFF, info=0x9D16, kopf=0x19CD, kopfText=0xFFFF, wahl=0xF603, wahlText=0x6B90)
F = DUNKEL
AKKU = 87

MENUE = [("WLAN", "Wi-Fi", "WLAN"), ("Bluetooth", "Bluetooth", "BT"), ("GPS", "GPS", "GPS"),
         ("Uhr", "Clock", "UHR"), ("LoRa", "LoRa", "LORA"), ("ESP-NOW", "ESP-NOW", "NODES"),
         ("NFC", "NFC", "NFC"), ("Sub-GHz (CC1101)", "Sub-GHz (CC1101)", "SUBGHZ"),
         ("Infrarot", "Infrared", "IR"), ("Musik", "Music", "MP3"), ("Audio Lab", "Audio Lab", "MIC"),
         ("Wasserwaage", "Level", "RADAR"), ("Buddy", "Buddy", "BUDDY"), ("Notizen", "Notes", "NOTIZ"),
         ("SD-Karte", "SD Card", "SD"), ("Einstellungen", "Settings", "EINST")]


def menueName(i): return T(MENUE[i][0], MENUE[i][1])


def rahmen(b, titel, rechts, hilfe):
    b.fillScreen(F["hg"])
    b.fillRect(0, 0, W, KOPF, F["kopf"])
    a = f"{AKKU}%"
    b.rechts(MITTEL, a, W - 6, 20, F["kopfText"])
    grenze = W - 6 - b.breite(MITTEL, a) - 9
    if rechts:
        b.rechts(MITTEL, rechts, grenze, 20, F["kopfText"])
        grenze -= b.breite(MITTEL, rechts) + 8
    b.links(MITTEL, titel, 8, 20, F["kopfText"])
    b.links(KLEIN, hilfe, 8, H - 5, F["info"])


def lround(v):                                 # wie C lroundf (halb weg von 0)
    return int(math.floor(abs(v) + 0.5)) * (1 if v >= 0 else -1)


def menuIcon(b, ic, cx, cy, c, bg, s=1.0):
    X = lambda d: cx + lround(d * s)
    Y = lambda d: cy + lround(d * s)
    L = lambda d: max(1, lround(d * s))
    def bogen(ux, uy, r, a0, a1, th, col):
        n = max(3, int(abs(a1 - a0) * r * s / 60.0))
        for i in range(n + 1):
            a = (a0 + (a1 - a0) * i / n) * 0.0174533
            b.fillCircle(X(ux + r * math.cos(a)), Y(uy + r * math.sin(a)), L(th), col)
    def strich(x0, y0, x1, y1, th, col):
        n = max(2, int(math.hypot(x1 - x0, y1 - y0) * s / 1.4))
        for i in range(n + 1):
            t = i / n
            b.fillCircle(X(x0 + (x1 - x0) * t), Y(y0 + (y1 - y0) * t), L(th), col)
    if ic == "WLAN":
        b.fillCircle(X(0), Y(5), L(2.1), c); bogen(0, 5, 6.5, 218, 322, 1.2, c); bogen(0, 5, 11, 214, 326, 1.2, c)
    elif ic == "BT":
        strich(0, -9, 0, 9, 1.2, c); strich(0, -9, 5.5, -4, 1.2, c); strich(5.5, -4, -5.5, 4, 1.2, c)
        strich(-5.5, -4, 5.5, 4, 1.2, c); strich(5.5, 4, 0, 9, 1.2, c)
    elif ic == "GPS":
        b.fillCircle(X(0), Y(-2), L(7.5), c); b.fillTriangle(X(-6), Y(2), X(6), Y(2), X(0), Y(11), c)
        b.fillCircle(X(0), Y(-2.4), L(3), bg)
    elif ic == "UHR":
        b.fillCircle(X(0), Y(0), L(9.4), c); b.fillCircle(X(0), Y(0), L(7.2), bg)
        strich(0, 0, 0, -5.5, 1.1, c); strich(0, 0, 4, 1.8, 1.1, c)
    elif ic == "LORA":
        b.fillCircle(X(0), Y(0), L(2.2), c)
        bogen(0, 0, 6.5, 135, 225, 1.1, c); bogen(0, 0, 12, 130, 230, 1.1, c)
        bogen(0, 0, 6.5, -45, 45, 1.1, c); bogen(0, 0, 12, -50, 50, 1.1, c)
    elif ic == "NFC":
        b.drawRoundRect(X(-9.5), Y(-8.5), L(11), L(17), L(2), c)
        b.drawRoundRect(X(-9.5) + 1, Y(-8.5) + 1, L(11) - 2, L(17) - 2, max(1, L(2) - 1), c)
        bogen(-1, 0, 7.5, -48, 48, 1.1, c); bogen(-1, 0, 11, -52, 52, 1.1, c)
    elif ic == "SUBGHZ":
        strich(0, 10, 0, -3, 1.0, c); b.fillCircle(X(0), Y(-5), L(2.4), c)
        bogen(0, -5, 8.5, 235, 305, 1.1, c); bogen(0, -5, 12.5, 232, 308, 1.1, c)
    elif ic == "IR":
        b.fillRoundRect(X(-5.5), Y(-10), L(11), L(20), L(3), c)
        b.fillCircle(X(0), Y(-6), L(1.7), bg)
        for px, py in ((-2.4, -1), (2.4, -1), (-2.4, 3.2), (2.4, 3.2)): b.fillCircle(X(px), Y(py), L(1.2), bg)
    elif ic == "MP3":
        strich(-2, 6, -2, -8, 1.1, c); strich(8, 4, 8, -10.5, 1.1, c); strich(-2, -8, 8, -10.5, 1.1, c)
        b.fillEllipse(X(-4.6), Y(6.4), L(3.6), L(2.9), c); b.fillEllipse(X(5.6), Y(4), L(3.6), L(2.9), c)
    elif ic == "BUDDY":
        b.fillEllipse(X(0), Y(2), L(9.5), L(7.5), c)
        b.fillEllipse(X(-6), Y(-4.5), L(2.4), L(3), c); b.fillEllipse(X(6), Y(-4.5), L(2.4), L(3), c)
        b.fillCircle(X(-3.4), Y(0.5), L(1.3), bg); b.fillCircle(X(3.4), Y(0.5), L(1.3), bg)
        b.fillTriangle(X(-1.6), Y(4), X(1.6), Y(4), X(0), Y(6), bg)
    elif ic == "NOTIZ":
        b.drawRect(X(-8), Y(-9.5), L(16), L(19), c)
        strich(-4, -4.5, 4, -4.5, 0.7, c); strich(-4, 0, 4, 0, 0.7, c); strich(-4, 4.5, 1.5, 4.5, 0.7, c)
    elif ic == "SD":
        for a in ((-7, -10, 4, -10), (4, -10, 7.5, -6.5), (7.5, -6.5, 7.5, 10), (7.5, 10, -7, 10), (-7, 10, -7, -10)):
            strich(*a, 0.8, c)
        strich(-3, -10, -3, -6, 0.7, c); strich(0, -10, 0, -6, 0.7, c); strich(3, -9.5, 3, -6.5, 0.7, c)
    elif ic == "EINST":
        b.fillCircle(X(0), Y(0), L(7), c)
        for a in range(0, 360, 45):
            r = a * 0.0174533
            b.fillCircle(X(9.2 * math.cos(r)), Y(9.2 * math.sin(r)), L(2.1), c)
        b.fillCircle(X(0), Y(0), L(2.8), bg)
    elif ic == "NODES":
        strich(0, -6, -6, 5, 0.9, c); strich(0, -6, 6, 5, 0.9, c); strich(-6, 5, 6, 5, 0.9, c)
        for px, py in ((0, -6), (-6, 5), (6, 5)): b.fillCircle(X(px), Y(py), L(2.6), c)
    elif ic == "RADAR":
        bogen(0, 6, 7, 200, 340, 1.1, c); bogen(0, 6, 11, 200, 340, 1.1, c)
        strich(0, 6, 6.5, -3.5, 1.1, c); b.fillCircle(X(0), Y(6), L(1.9), c)
    elif ic == "BULB":
        b.drawCircle(X(0), Y(-3), L(6.2), c); b.drawCircle(X(0), Y(-3), max(1, L(6.2) - 1), c)
        strich(-2.6, 5, 2.6, 5, 0.9, c); strich(-2, 8, 2, 8, 0.9, c)
    elif ic == "SPEAKER":
        b.fillRect(X(-8), Y(-3.5), L(4.5), L(7), c)
        b.fillTriangle(X(-3.5), Y(-3.5), X(-3.5), Y(3.5), X(2), Y(8.5), c)
        b.fillTriangle(X(-3.5), Y(-3.5), X(2), Y(8.5), X(2), Y(-8.5), c)
        bogen(0.5, 0, 6, -45, 45, 1.0, c); bogen(0.5, 0, 10, -50, 50, 1.0, c)
    elif ic == "AKKU":
        b.drawRoundRect(X(-9), Y(-5), L(16), L(10), L(1), c)
        b.fillRect(X(7), Y(-2), L(2), L(4), c); b.fillRect(X(-7), Y(-3), L(7), L(6), c)
    elif ic == "MIC":
        b.fillRoundRect(X(-3.5), Y(-10), L(7), L(13), L(3), c)
        bogen(0, -1, 6, 25, 155, 1.0, c); strich(0, 5, 0, 10, 1.1, c); strich(-3.5, 10, 3.5, 10, 1.1, c)


def passtEin(b, s, name, maxB):
    if b.breite(s, name) <= maxB: return name
    while len(name) > 1 and b.breite(s, name + "..") > maxB: name = name[:-1]
    return name + ".."


def kruemelMini(b, x, y, rechts, schritt):
    koerper, creme, dunkel = 0xAB67, 0xF759, 0x4142
    s = schritt & 1
    b.fillRect(x + 3, y + 8, 2, 2 + s, dunkel); b.fillRect(x + 10, y + 8, 2, 2 + (1 - s), dunkel)
    b.fillRoundRect(x, y, 16, 9, 4, koerper)
    b.fillRect(x + 6, y + 2, 5, 3, creme)
    kx = x + 12 if rechts else x - 1
    b.fillRoundRect(kx, y + 1, 5, 7, 2, koerper)
    b.fillRect(x + 10 if rechts else x + 5, y - 1, 2, 2, dunkel)
    b.fillRect(kx + 3 if rechts else kx + 1, y + 3, 1, 1, dunkel)


# --------------------------------------------------------------------------
# Seiten
def hauptmenue_einzeln(wahl, wandX=70):
    b = Canvas(bit8=True)
    rahmen(b, T("Menü", "Menu"), "14:32", "")
    x, y, w, h = 24, KOPF + 4, W - 48, (H - FUSS) - (KOPF + 4) - 8
    b.fillRoundRect(x, y, w, h, 10, F["hg"])
    b.drawRoundRect(x, y, w, h, 10, F["wahl"]); b.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 9, F["wahl"])
    my = y + h // 2
    for d in range(2):
        b.drawLine(x - 4, my - 8 + d, x - 10, my + d, F["info"]); b.drawLine(x - 10, my + d, x - 4, my + 8 + d, F["info"])
        b.drawLine(x + w + 4, my - 8 + d, x + w + 10, my + d, F["info"]); b.drawLine(x + w + 10, my + d, x + w + 4, my + 8 + d, F["info"])
    menuIcon(b, MENUE[wahl][2], W // 2, y + 30, F["wahl"], F["hg"], 1.8)
    maxB = w - 24
    ns = GROSS if b.breite(GROSS, menueName(wahl)) <= maxB else MITTEL
    nm = passtEin(b, ns, menueName(wahl), maxB)
    b.links(ns, nm, (W - b.breite(ns, nm)) // 2, y + h - 12, F["text"])
    n = len(MENUE); sp = min(10, (W - 40) // n); dx0 = W // 2 - (n * sp) // 2 + sp // 2
    for i in range(n): b.fillCircle(dx0 + i * sp, y + h + 4, 2, F["wahl"] if i == wahl else F["info"])
    b.rechts(KLEIN, T("Enter öffnen", "Enter open"), W - 8, H - 5, F["info"])
    kruemelMini(b, wandX, H - 13, True, 0)
    return b


def menue_mit_kruemel(wahl, spruch, posX):
    b = hauptmenue_einzeln(wahl, wandX=20)
    c = b.kopie()                                    # 8-Bit-Menue in den 16-Bit-Streifen
    KRBILD[KA_LAUFEN] = 3
    a = ANIM[KA_LAUFEN]
    c.kruemel(KA_LAUFEN, posX - a[3], H - a[2])
    bw = min(c.breite(MITTEL, spruch) + 16, W - 8); bx = (W - bw) // 2; by = 26
    c.fillRoundRect(bx, by, bw, 22, 5, 0xFFFF)
    c.drawRoundRect(bx, by, bw, 22, 5, c565(43, 47, 56))
    c.links(MITTEL, spruch, bx + 8, by + 16, F["wahlText"])
    return c


def hauptmenue_kacheln(wahl):
    b = Canvas(bit8=True)
    rahmen(b, T("Menü", "Menu"), "14:32", "")
    n = len(MENUE); s = MITTEL; sichtbar = 3; x = 6; w = W - 16
    zeile = (H - KOPF - FUSS) // sichtbar; th = zeile - 3
    erste = max(0, min(wahl - sichtbar // 2, n - sichtbar))
    for i in range(sichtbar):
        idx = erste + i; y = KOPF + 2 + i * zeile; akt = idx == wahl
        bg = F["wahl"] if akt else F["hg"]; fg = F["wahlText"] if akt else F["text"]
        ic = F["wahlText"] if akt else F["wahl"]; rand = F["info"] if akt else F["wahl"]
        if akt: b.fillRoundRect(x, y, w, th, 7, bg)
        b.drawRoundRect(x, y, w, th, 7, rand)
        menuIcon(b, MENUE[idx][2], x + 19, y + th // 2, ic, bg, 0.9)
        b.links(s, passtEin(b, s, menueName(idx), w - 44), x + 38, y + (th + s.gross) // 2, fg)
    hoehe = H - KOPF - FUSS; bb = max(12, hoehe * sichtbar // n)
    b.fillRect(W - 4, KOPF + (hoehe - bb) * erste // (n - sichtbar), 3, bb, F["info"])
    b.rechts(KLEIN, T("Enter öffnen", "Enter open"), W - 8, H - 5, F["info"])
    kruemelMini(b, 96, H - 13, False, 1)
    return b


def einstellungen(wahl):
    b = Canvas(bit8=True)
    rahmen(b, T("Einstellungen", "Settings"), "", T("; . wählen  , / ändern  ESC zurück", "; . select  , / change  ESC back"))
    namen = [T("Licht", "Light"), T("Schrift", "Font"), T("Farben", "Colors"), T("Menü-Stil", "Menu style"),
             T("Ton", "Sound"), T("Krümeltöne", "Buddy sfx"), T("Akku", "Battery"), T("Punkte", "Dots"),
             "System", T("LoRa-Name", "LoRa name"), T("Sprache", "Language")]
    werte = ["80%", T("Gross", "Large"), T("Dunkel", "Dark"), T("Einzeln", "Single"), T("Leise", "Quiet"),
             T("An", "On"), "%", T("An", "On"), ">", "Krümel", "Deutsch" if not EN else "English"]
    status = {4: 1, 5: 1, 7: 1}
    icons = ["BULB", "NOTIZ", "EINST", "EINST", "SPEAKER", "BUDDY", "AKKU", "NODES", "EINST", "LORA", "NOTIZ"]
    n = len(namen); s = MITTEL; sichtbar = 3; x = 6; w = W - 16
    zeile = (H - KOPF - FUSS) // sichtbar; th = zeile - 3
    erste = max(0, min(wahl - sichtbar // 2, n - sichtbar))
    for i in range(sichtbar):
        idx = erste + i; y = KOPF + 2 + i * zeile; akt = idx == wahl
        bg = F["wahl"] if akt else F["hg"]; fg = F["wahlText"] if akt else F["text"]
        ic = F["wahlText"] if akt else F["wahl"]; rand = F["info"] if akt else F["wahl"]
        grund = y + (th + s.gross) // 2
        v = werte[idx]; statusB = w // 3; labelB = w - statusB - 3
        if akt: b.fillRoundRect(x, y, labelB, th, 7, bg)
        b.drawRoundRect(x, y, labelB, th, 7, rand)
        menuIcon(b, icons[idx], x + 16, y + th // 2, ic, bg, 0.78); tx = x + 32
        b.links(s, passtEin(b, s, namen[idx], labelB - (tx - x) - 6), tx, grund, fg)
        sx = x + labelB + 3; st = status.get(idx, -1); an, aus = st == 1, st == 0
        b.fillRoundRect(sx, y, statusB, th, 7, F["wahl"] if an else F["hg"])
        b.drawRoundRect(sx, y, statusB, th, 7, F["info"] if aus else F["wahl"])
        vw = b.breite(s, v)
        b.links(s, v, sx + (statusB - vw) // 2, grund, F["wahlText"] if an else (F["info"] if aus else F["text"]))
    hoehe = H - KOPF - FUSS; bb = max(10, hoehe * sichtbar // n)
    b.fillRect(W - 4, KOPF + (hoehe - bb) * erste // (n - sichtbar), 3, bb, F["info"])
    return b


def balken(c, name, wert, x, y, f, voll):
    c.links(MITTEL, name, x, y + 4, f)
    c.drawRect(x, y + 8, 66, 9, f)
    c.fillRect(x + 1, y + 9, 64 * wert // 100, 7, voll)


def fensterHintergrund(c):
    c.fillScreen(c565(11, 17, 32))
    c.fillRect(0, 112, W, 23, c565(46, 33, 20)); c.fillRect(0, 110, W, 2, c565(74, 54, 38))
    fuge = c565(36, 26, 16)
    for xx in (40, 110, 185): c.vl(xx, 112, 23, fuge)
    c.fillEllipse(78, 126, 60, 7, c565(36, 48, 73))
    rahmenF = c565(55, 69, 106)
    c.fillRoundRect(10, 42, 52, 44, 2, c565(22, 40, 74))
    c.drawRoundRect(10, 42, 52, 44, 2, rahmenF); c.drawRoundRect(11, 43, 50, 42, 1, rahmenF)
    c.vl(36, 42, 44, rahmenF); c.hl(10, 64, 52, rahmenF)
    c.fillCircle(52, 52, 5, c565(244, 192, 30))
    st = c565(174, 184, 208); c.fillCircle(20, 50, 1, st); c.fillCircle(27, 56, 1, st)
    c.fillRoundRect(98, 40, 30, 22, 1, c565(22, 40, 74)); c.drawRoundRect(98, 40, 30, 22, 1, rahmenF)
    herz = c565(244, 192, 30)
    c.fillCircle(110, 51, 3, herz); c.fillCircle(116, 51, 3, herz); c.fillTriangle(107, 52, 119, 52, 113, 59, herz)
    c.fillRect(8, 118, 14, 12, c565(107, 74, 40))
    blatt = c565(46, 107, 58)
    c.fillEllipse(11, 112, 4, 7, blatt); c.fillEllipse(18, 110, 4, 8, blatt); c.fillEllipse(24, 113, 4, 7, blatt)
    c.fillEllipse(152, 123, 80, 19, c565(168, 140, 66)); c.fillEllipse(128, 113, 36, 12, c565(184, 154, 70))
    c.fillEllipse(120, 106, 19, 9, c565(201, 169, 74))
    dunkel = c565(122, 94, 34)
    for l in ((88, 122, 110, 117), (118, 127, 146, 122), (150, 118, 178, 121), (184, 125, 212, 122), (198, 118, 224, 120), (112, 124, 90, 127)):
        c.drawLine(*l, dunkel)
    hell = c565(216, 190, 106)
    for l in ((115, 101, 111, 94), (122, 100, 124, 92), (130, 102, 136, 95), (140, 105, 147, 99)):
        c.drawLine(*l, hell)


def buddy_seite(spruch, level, satt, laune, exp, anim=KA_IDLE, bildnr=0, posX=25):
    c = Canvas()
    fensterHintergrund(c)
    KRBILD[anim] = bildnr
    a = ANIM[anim]
    c.kruemel(anim, posX - a[3], H - a[2])
    text, info = 0xFFFF, 0x9D16
    if a[2] <= 105:
        if spruch: c.links(MITTEL, spruch, 6, 20, text)
        else: c.links(KLEIN, T("F füttern  S streicheln  Ent Raum", "F feed  S pet  Ent room"), 6, 16, info)
        c.links(KLEIN, "exp", 6, 32, info)
        c.drawRect(26, 26, 94, 7, info)
        c.fillRect(27, 27, 92 * exp // 100, 5, c565(240, 200, 40))
    x = W - 70
    c.links(MITTEL, "Krümel", x, 44, text)
    c.links(MITTEL, f"Lv {level}", x, 64, text)
    balken(c, T("Satt", "Food"), satt, x, 82, text, 0xF800 if satt < 30 else 0x05E0)
    balken(c, T("Laune", "Mood"), laune, x, 112, text, 0xF800 if laune < 30 else 0x05E0)
    return c


def fundZeichnen(c, i, cx, cy):
    gruen, dgruen = c565(70, 170, 60), c565(30, 110, 40)
    if i == 0:
        c.fillEllipse(cx, cy, 12, 5, gruen)
        for k in range(-8, 9, 4): c.fillCircle(cx + k, cy - 1 + int(math.fmod(int(k / 4), 2)), 1, dgruen)
    elif i == 1:
        c.drawLine(cx, cy + 12, cx, cy, gruen)
        for a in range(0, 360, 45):
            c.fillCircle(int(cx + 6 * math.cos(a * math.pi / 180)), int(cy - 4 + 6 * math.sin(a * math.pi / 180)), 3, c565(250, 210, 40))
        c.fillCircle(cx, cy - 4, 3, c565(230, 150, 20))
    elif i == 2:
        c.fillTriangle(cx - 5, cy - 6, cx + 5, cy - 6, cx, cy + 12, c565(240, 130, 30))
        c.fillTriangle(cx - 4, cy - 6, cx - 1, cy - 6, cx - 6, cy - 13, gruen)
        c.fillTriangle(cx + 1, cy - 6, cx + 4, cy - 6, cx + 6, cy - 13, gruen)


def pfote(c, cx, cy, col):
    c.fillEllipse(cx, cy + 2, 4, 3, col)
    for dx, dy in ((-5, -2), (-2, -5), (2, -5), (5, -2)): c.fillCircle(cx + dx, cy + dy, 2, col)


def geheimraum(wahl):
    c = Canvas()
    STATION = [T("Gurkenfangen", "Cucumber catch"), T("Fundstücke", "Treasures"), T("Tagebuch", "Diary")]
    wand, fuge, stein = c565(112, 74, 46), c565(82, 52, 32), c565(128, 88, 56)
    boden, planke = c565(146, 100, 60), c565(118, 78, 46)
    holz, holzHell = c565(96, 60, 34), c565(156, 106, 60)
    schild, dunkel = c565(232, 192, 128), c565(50, 32, 20)
    gelb, weiss = c565(250, 204, 21), c565(244, 244, 248)
    BODEN, FUSSY = 96, 121
    titel = T("Krümels Geheimraum", "Krümel's secret room")
    sw = c.breite(KLEIN, titel) + 26
    fuss = f"< {STATION[wahl % 3]} >   Enter   ESC"
    fw = c.breite(KLEIN, fuss)
    c.fillRect(0, 0, W, H, wand)
    r = 0
    while r * 12 < BODEN:
        y = r * 12
        c.hl(0, y, W, fuge)
        for x in range((r % 2) * 14, W, 28):
            c.vl(x, y, 12, fuge)
            if (x // 28 + r) % 3 == 0: c.fillRect(x + 3, y + 3, 11, 3, stein)
        r += 1
    c.fillRect(0, BODEN, W, H - BODEN, boden)
    for y in range(BODEN + 8, H, 8): c.hl(0, y, W, planke)
    c.hl(0, BODEN, W, dunkel)
    c.vl(156, 0, 7, dunkel); c.fillCircle(156, 17, 11, c565(150, 104, 52))
    c.fillRoundRect(151, 7, 11, 17, 2, dunkel); c.fillRect(153, 10, 7, 11, c565(255, 216, 112))
    c.fillRect(160, 50, 76, 5, holz); c.hl(160, 50, 76, holzHell)
    c.fillTriangle(166, 55, 172, 55, 166, 62, holz); c.fillTriangle(224, 55, 230, 55, 230, 62, holz)
    for k in range(3): fundZeichnen(c, k, 174 + k * 25, 37)
    schatten, weiss2 = c565(100, 66, 40), c565(236, 238, 242)
    gold, goldD, goldH = c565(232, 178, 40), c565(170, 120, 20), c565(255, 226, 120)
    c.fillEllipse(150, 111, 16, 4, schatten); c.fillEllipse(150, 108, 16, 5, weiss2)
    c.fillEllipse(150, 108, 12, 3, c565(210, 214, 224))
    c.fillEllipse(146, 104, 11, 4, c565(40, 118, 40)); c.fillEllipse(146, 103, 10, 3, c565(66, 158, 54))
    c.hl(139, 102, 12, c565(140, 212, 110))
    for i in range(-9, 4, 4): c.drawPixel(146 + i, 104, c565(170, 232, 140))
    c.fillEllipse(136, 104, 2, 2, c565(90, 70, 30))
    for sx, sy in ((158, 105), (161, 102)):
        c.fillCircle(sx, sy, 4, c565(40, 120, 40)); c.fillCircle(sx, sy, 3, c565(176, 224, 128))
        k = c565(240, 240, 200); c.drawPixel(sx - 1, sy, k); c.drawPixel(sx + 1, sy, k); c.drawPixel(sx, sy - 1, k)
    c.fillEllipse(184, 113, 19, 3, schatten)
    c.fillRect(168, 93, 33, 19, c565(126, 76, 38))
    c.hl(168, 99, 33, c565(98, 58, 28)); c.hl(168, 105, 33, c565(98, 58, 28))
    c.fillRoundRect(168, 82, 33, 14, 6, c565(152, 94, 48)); c.fillRect(168, 89, 33, 5, c565(152, 94, 48))
    c.hl(172, 84, 25, c565(190, 128, 72)); c.fillRect(168, 93, 33, 2, dunkel)
    for bx in (172, 194):
        c.fillRect(bx, 82, 3, 30, gold); c.vl(bx, 82, 30, goldH); c.vl(bx + 2, 82, 30, goldD)
    c.fillRoundRect(180, 90, 9, 10, 2, gold); c.drawRoundRect(180, 90, 9, 10, 2, goldD)
    c.fillCircle(184, 94, 1, dunkel); c.fillRect(184, 95, 1, 3, dunkel)
    c.fillEllipse(205, 111, 3, 2, gold); c.fillEllipse(208, 112, 3, 2, goldD)
    c.drawLine(199, 79, 199, 85, weiss); c.drawLine(196, 82, 202, 82, weiss)
    c.fillRect(204, 101, 34, 4, c565(110, 70, 40)); c.hl(204, 101, 34, c565(164, 112, 66))
    c.fillRect(207, 105, 3, 10, holz); c.fillRect(232, 105, 3, 10, holz)
    c.fillRoundRect(205, 95, 31, 7, 2, c565(150, 40, 40))
    c.fillRoundRect(206, 91, 14, 9, 2, c565(250, 240, 220)); c.fillRoundRect(220, 91, 14, 9, 2, c565(250, 240, 220))
    c.vl(220, 91, 10, c565(190, 170, 140))
    for zx, zy, zl in ((208, 93, 9), (208, 95, 10), (208, 97, 7), (222, 93, 9), (222, 95, 8), (222, 97, 10)):
        c.hl(zx, zy, zl, c565(176, 156, 126))
    c.fillRect(227, 99, 2, 6, c565(210, 50, 50))
    c.fillTriangle(233, 76, 229, 86, 235, 84, weiss); c.drawLine(233, 77, 228, 93, c565(200, 200, 210))
    sx, sb = (132, 165, 202)[wahl % 3], (36, 38, 37)[wahl % 3]
    c.drawRoundRect(sx, 74, sb, 42, 5, gelb); c.drawRoundRect(sx + 1, 75, sb - 2, 40, 4, gelb)
    c.fillEllipse(62, 114, 60, 7, c565(84, 152, 72)); c.drawEllipse(62, 114, 60, 7, c565(56, 116, 48))
    KRBILD[KA_IDLE] = 0
    a = ANIM[KA_IDLE]
    c.kruemel(KA_IDLE, 4 - a[3], 118 - a[2])
    c.fillRoundRect(4, 4, sw, 20, 3, schild); c.drawRoundRect(4, 4, sw, 20, 3, dunkel)
    c.links(KLEIN, titel, 10, 18, dunkel); pfote(c, 4 + sw - 11, 13, dunkel)
    c.fillRect(0, FUSSY, W, H - FUSSY, dunkel)
    c.links(KLEIN, fuss, (W - fw) // 2, 131, schild)
    return c


def systemseite():
    b = Canvas(bit8=True)
    rahmen(b, "System", "v1.0", T("U Update von SD  ESC zurück", "U update from SD  ESC back"))
    f, inf = F["text"], F["info"]
    b.qrcode("youtube.com/@Denoflittletreasures", W - 4 - 91, KOPF + 2, 91)
    ns = GROSS if b.breite(GROSS, "KrümelOS") <= 128 else MITTEL
    b.links(ns, "KrümelOS", 8, 50, F["wahl"])
    b.links(KLEIN, T("Firmware für", "Firmware for"), 8, 70, inf)
    b.links(KLEIN, "Cardputer ADV", 8, 82, inf)
    b.links(KLEIN, T("Läuft: 42:07 min", "Uptime: 42:07 min"), 8, 96, f)
    b.links(KLEIN, T("RAM frei: 96 KB", "RAM free: 96 KB"), 8, 107, f)
    b.links(KLEIN, T("Akku: 4012 mV", "Battery: 4012 mV"), 8, 118, f)
    return b


def musik():
    b = Canvas(bit8=True)
    PAN, GRUEN, GELB, ORANGE, WEISS = 0x0000, 0x07E0, 0xFFE0, 0xFD20, 0xFFFF
    GRAU, GRAUD = c565(150, 150, 190), c565(40, 40, 78)
    rahmen(b, T("Musik", "Music"), "14:32", "")
    dateien = ["Abendrunde.mp3", "Gurkensong.flac", "Heu & Sterne.mp3", "Krümel Theme.mp3",
               "Lo-Fi Nacht.mp3", "Morgenrunde.wav", "Popcorn.mp3", "Wheek Wheek.flac"]
    wahl = aktuell = 1
    kw = 18
    tListe, tTitel, tEnter, tLeer = T("Liste", "List"), T("Titel", "Track"), "Enter", T("Leer", "Space")
    bLinks = max(b.breite(KLEIN, tListe), b.breite(KLEIN, tTitel))
    bRechts = max(b.breite(KLEIN, tEnter), b.breite(KLEIN, tLeer))
    rwSoll = 4 + kw + 2 + bLinks + 4 + kw + 2 + bRechts + 3
    LX, LY, LW = 2, KOPF + 2, min(126, W - 6 - rwSoll); LH = H - LY - 2
    b.fillRect(LX, LY, LW, LH, PAN); b.drawRect(LX, LY, LW, LH, ORANGE)
    innenX, innenW = LX + 4, LW - 12
    zh = 16; zeilen = (LH - 6) // zh
    erste = max(0, min(wahl - zeilen // 2, len(dateien) - zeilen))
    for i in range(zeilen):
        nr = erste + i
        if nr >= len(dateien): break
        ry = LY + 3 + i * zh; gew = nr == wahl
        if gew: b.fillRect(LX + 2, ry, LW - 4, zh - 1, GRAUD)
        voll = (">" if nr == aktuell else " ") + dateien[nr]
        b.links(MITTEL, passtEin(b, MITTEL, voll, innenW), innenX, ry + zh - 4, WEISS if gew else GRUEN)
    b.fillRect(LX + LW - 5, LY + 2, 3, LH - 4, GRAUD)
    th = max(10, (LH - 4) * zeilen // len(dateien))
    b.fillRect(LX + LW - 5, LY + 2 + (LH - 4 - th) * erste // max(1, len(dateien) - zeilen), 3, th, GRAU)
    RX = LX + LW + 2; RW = W - RX - 2; EY, EH = KOPF + 2, 48
    b.fillRect(RX, EY, RW, EH, PAN); b.drawRect(RX, EY, RW, EH, GRUEN)
    b.links(GROSS, "1:23", RX + 5, EY + 20, GRUEN)
    b.rechts(KLEIN, "PLAY", RX + RW - 4, EY + 12, GELB)
    rnd = random.Random(7)
    for i in range(min((RW - 10) // 6, 16)):
        for j in range(rnd.randint(1, 5)):
            b.fillRect(RX + 5 + i * 6, EY + EH - 4 - j * 4, 4, 3, ORANGE if j >= 4 else GRUEN)
    CY = EY + EH + 2; CH = H - CY - 2
    b.fillRect(RX, CY, RW, CH, PAN); b.drawRect(RX, CY, RW, CH, GELB)
    khh, rh = 14, CH // 3
    sp0 = RX + 4; sp1 = sp0 + kw + 2 + bLinks + 4
    def kappe(x, y, taste):
        b.fillRoundRect(x, y, kw, khh, 3, GRAU); b.links(KLEIN, taste, x + kw + 2, y + khh - 3, WEISS)
    def listeSym(x, y):
        b.fillTriangle(x + kw // 2, y + 2, x + kw // 2 - 3, y + 6, x + kw // 2 + 3, y + 6, PAN)
        b.fillTriangle(x + kw // 2, y + khh - 2, x + kw // 2 - 3, y + khh - 6, x + kw // 2 + 3, y + khh - 6, PAN)
    def titelSym(x, y):
        b.fillTriangle(x + 2, y + khh // 2, x + 6, y + khh // 2 - 4, x + 6, y + khh // 2 + 4, PAN)
        b.fillTriangle(x + kw - 3, y + khh // 2, x + kw - 7, y + khh // 2 - 4, x + kw - 7, y + khh // 2 + 4, PAN)
    def playSym(x, y):
        b.fillTriangle(x + 3, y + 3, x + 3, y + khh - 4, x + 8, y + khh // 2, PAN)
        b.fillRect(x + 10, y + 3, 2, khh - 6, PAN); b.fillRect(x + 13, y + 3, 2, khh - 6, PAN)
    def stopSym(x, y): b.fillRect(x + kw // 2 - 3, y + khh // 2 - 3, 6, 6, PAN)
    def minusSym(x, y): b.fillRect(x + kw // 2 - 4, y + khh // 2 - 1, 8, 3, PAN)
    def plusSym(x, y): minusSym(x, y); b.fillRect(x + kw // 2 - 1, y + khh // 2 - 4, 3, 9, PAN)
    ry = CY + 3
    kappe(sp0, ry, tListe); listeSym(sp0, ry); kappe(sp1, ry, tEnter); playSym(sp1, ry)
    ry += rh
    kappe(sp0, ry, tTitel); titelSym(sp0, ry); kappe(sp1, ry, tLeer); stopSym(sp1, ry)
    ry += rh
    kappe(sp0, ry, "]"); minusSym(sp0, ry); kappe(sp1, ry, "\\"); plusSym(sp1, ry)
    return b


def alle():
    print("Deutsch:" if not EN else "English:")
    e = "_en" if EN else ""
    hauptmenue_einzeln(12).png(f"menue{e}.png")
    menue_mit_kruemel(0, "Hallo! Spielen wir?", 150).png(f"menue_kruemel{e}.png")
    hauptmenue_kacheln(2).png(f"menue_kacheln{e}.png")
    einstellungen(4).png(f"einstellungen{e}.png")
    buddy_seite("Hallo! Spielen wir?", 7, 80, 65, 40).png(f"buddy{e}.png")
    geheimraum(1).png(f"geheimraum{e}.png")
    musik().png(f"musik{e}.png")
    systemseite().png(f"system{e}.png")


if __name__ == "__main__":
    alle()
    EN = True
    alle()
