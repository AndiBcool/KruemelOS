// =====================================================================
//  text.h - Text mit deutschen Umlauten
//  Die DejaVu-Schriften von M5GFX enthalten nur ASCII. Darum werden bei
//  ae/oe/ue der Grundbuchstabe und zwei Punkte gezeichnet, ss fuer Eszett.
// =====================================================================
#pragma once
#include <M5GFX.h>

struct Schrift {
  const lgfx::IFont *font;
  int gross;   // Hoehe eines Grossbuchstabens in Pixeln
  int klein;   // Hoehe eines kleinen x in Pixeln
  int punkt;   // Groesse eines Umlaut-Punkts
};

static const Schrift SCHRIFT_KLEIN  = { &fonts::DejaVu12, 9, 7, 2 };
static const Schrift SCHRIFT_MITTEL = { &fonts::DejaVu18, 13, 10, 2 };
static const Schrift SCHRIFT_GROSS  = { &fonts::DejaVu24, 18, 13, 3 };

// Liest gezeichnete Texte mit (Zweitbildschirm, siehe mitschnitt.h); sonst leer.
inline void (*textMitleser)(M5Canvas &c, const char *t, int x, int y, uint16_t farbe) = nullptr;

// Zeichnet den Text (oder misst ihn nur) und gibt seine Breite zurueck.
// y ist die Grundlinie, auf der die Buchstaben stehen.
inline int textAusgabe(M5Canvas &c, const Schrift &s, const char *t,
                       int x, int y, uint16_t farbe, bool zeichnen) {
  if (zeichnen && textMitleser) textMitleser(c, t, x, y, farbe);
  c.setFont(s.font);
  c.setTextSize(1);
  c.setTextDatum(textdatum_t::baseline_left);
  c.setTextColor(farbe);
  const int start = x;
  while (*t) {
    if ((uint8_t)t[0] == 0xC2 && (uint8_t)t[1] == 0xB0) {   // Gradzeichen: fehlt in der Schrift
      const int rad = max(2, s.gross / 5);
      if (zeichnen) c.drawCircle(x + rad + 1, y - s.gross + rad, rad, farbe);
      x += 2 * rad + 3;
      t += 2;
      continue;
    }
    char b[3] = { *t, 0, 0 };
    bool umlaut = false;
    if ((uint8_t)*t == 0xC3 && t[1]) {          // UTF-8-Umlaut
      umlaut = true;
      switch ((uint8_t)t[1]) {
        case 0xA4: b[0] = 'a'; break;
        case 0xB6: b[0] = 'o'; break;
        case 0xBC: b[0] = 'u'; break;
        case 0x84: b[0] = 'A'; break;
        case 0x96: b[0] = 'O'; break;
        case 0x9C: b[0] = 'U'; break;
        case 0x9F: b[0] = 's'; b[1] = 's'; umlaut = false; break;
        default:   b[0] = '?'; umlaut = false; break;
      }
      t++;
    }
    t++;
    const int breite = c.textWidth(b);
    if (zeichnen) {
      c.drawString(b, x, y);
      if (umlaut) {
        const int h = (b[0] >= 'a') ? s.klein : s.gross;
        const int py = y - h - s.punkt - 2;
        const int mitte = x + breite / 2;
        c.fillRect(mitte - s.punkt - 1, py, s.punkt, s.punkt, farbe);
        c.fillRect(mitte + 1,           py, s.punkt, s.punkt, farbe);
      }
    }
    x += breite;
  }
  return x - start;
}

inline int textBreite(M5Canvas &c, const Schrift &s, const char *t) {
  return textAusgabe(c, s, t, 0, 0, 0, false);
}
inline void textLinks(M5Canvas &c, const Schrift &s, const char *t, int x, int y, uint16_t f) {
  textAusgabe(c, s, t, x, y, f, true);
}
inline void textRechts(M5Canvas &c, const Schrift &s, const char *t, int x, int y, uint16_t f) {
  textAusgabe(c, s, t, x - textBreite(c, s, t), y, f, true);
}
