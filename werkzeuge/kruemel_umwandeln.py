"""Wandelt fuenf Kruemel-Animationen 1:1 in src/kruemel_bilder.h um.
Liest die Originale nur. Keine Skalierung, RGB565, Transparenz als Luecken.

Format je Bildzeile: Anzahl Stuecke (1 Byte), dann je Stueck
  Luecke (1 Byte), Laenge (1 Byte), Pixel (2 Byte, hohes Byte zuerst).
Aufruf: D:\\Claude-Projekte\\ki_venv\\Scripts\\python.exe werkzeuge\\kruemel_umwandeln.py
"""
import json
from pathlib import Path
from PIL import Image

PROJEKT = Path(__file__).resolve().parent.parent
GUINEA = PROJEKT.parent / "Guinea buddy"
WAHL = [("IDLE", "01"), ("KAUEN", "21"), ("SCHLAFEN", "72"), ("FREUEN", "16"), ("PIEPSEN", "24"),
        ("LAUFEN", "05")]


def rgb565(p):
    v = ((p[0] >> 3) << 11) | ((p[1] >> 2) << 5) | (p[2] >> 3)
    return bytes((v >> 8, v & 255))


def packen(bild):
    aus = bytearray()
    w, h = bild.size
    px = bild.load()
    for y in range(h):
        stuecke, x, ende = [], 0, 0
        while x < w:
            if px[x, y][3] < 128:
                x += 1
                continue
            a = x
            while x < w and px[x, y][3] >= 128:
                x += 1
            stuecke.append((a - ende, b"".join(rgb565(px[i, y]) for i in range(a, x))))
            ende = x
        aus.append(len(stuecke))
        for luecke, daten in stuecke:
            aus += bytes((luecke, len(daten) // 2)) + daten
    return bytes(aus)


def entpacken(d, w, h):
    """Gegenprobe: liefert {(x, y): 2 Byte}."""
    aus, i = {}, 0
    for y in range(h):
        n = d[i]; i += 1
        x = 0
        for _ in range(n):
            x += d[i]; laenge = d[i + 1]; i += 2
            for _ in range(laenge):
                aus[(x, y)] = d[i:i + 2]; i += 2; x += 1
    assert i == len(d)
    return aus


def main():
    meta = json.loads((GUINEA / "sprites/atlas/atlas_meta.json").read_text("utf-8"))
    daten, offsets, anims, halb = bytearray(), [], [], 0
    for name, nr in WAHL:
        m = meta[nr]
        sheet = Image.open(GUINEA / m["datei"]).convert("RGBA")
        assert sheet.size == (m["n"] * m["cw"], m["ch"]), (name, sheet.size)
        anims.append((name, m, len(offsets)))
        for k in range(m["n"]):
            b = sheet.crop((k * m["cw"], 0, (k + 1) * m["cw"], m["ch"]))
            p = packen(b)
            soll = {}
            for y in range(b.height):
                for x in range(b.width):
                    q = b.getpixel((x, y))
                    halb += 0 < q[3] < 255
                    if q[3] >= 128:
                        soll[(x, y)] = rgb565(q)
            assert entpacken(p, *b.size) == soll, (name, k)
            offsets.append(len(daten))
            daten += p
    z = ["// Erzeugt von werkzeuge/kruemel_umwandeln.py - nicht von Hand aendern.", "#pragma once",
         "#include <stdint.h>",
         "struct KruemelAnim { uint8_t bilder, w, h, ox; uint16_t ms; uint16_t erstes; };",
         "enum : uint8_t { " + ", ".join("KA_" + a[0] for a in anims) + " };",
         "static const KruemelAnim KRUEMEL_ANIM[] = {"]
    for name, m, erstes in anims:
        ms = round(m["dauer_s"] * 1000 / m["n"])
        z.append(f"  {{ {m['n']}, {m['cw']}, {m['ch']}, {m['ox']}, {ms}, {erstes} }},  // {name}")
    z += ["};", "static const uint32_t KRUEMEL_START[] = {" + ",".join(map(str, offsets)) + "};",
          "static const uint8_t KRUEMEL_DATEN[] = {"]
    z += [",".join(map(str, daten[i:i + 40])) + "," for i in range(0, len(daten), 40)]
    z.append("};")
    (PROJEKT / "src/kruemel_bilder.h").write_text("\n".join(z) + "\n", "ascii")
    print(f"{len(offsets)} Bilder, {len(daten) / 1024:.0f} KB, Gegenprobe ok, halbtransparente Pixel: {halb}")


main()
