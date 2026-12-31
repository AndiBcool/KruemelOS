// =====================================================================
//  szenen.h - Bilder, die ueber der fertigen Seite liegen
//  Die Seite selbst entsteht wie immer im 8-Bit-Bild (Kopf, Texte, Fusszeile,
//  auch fuer den Zweitbildschirm). Beim Ausgeben laeuft sie streifenweise
//  durch Kruemels 16-Bit-Puffer, und hier kommt das Bild in vollen Farben
//  dazu. So braucht keine Szene eigenen Bildspeicher und nichts flackert.
//  Eine Seite setzt "art" (und die Werte darunter), der Rest passiert in
//  zeichnen(). Alle Koordinaten sind Displaypixel, y0 ist der Streifenanfang.
// =====================================================================
#pragma once
#include "buddy.h"
#include "szenen_bilder.h"
#include "mini_kruemel.h"

namespace szene {

enum Art : uint8_t { KEINE, RADAR, OHNE_SD, OHNE_GPS, HIMMEL, UHR, GURKE, WECKER, PLAYER };
enum Tageszeit : uint8_t { MORGEN, TAG, ABEND, NACHT };

inline Art art = KEINE;
inline int wert = 0;                 // HIMMEL: gute Satelliten, GURKE: Promille, WECKER: Weckzeit in Minuten
inline Tageszeit tageszeit = TAG;
inline bool wackelt = false;         // WECKER: klingelt gerade
inline bool blau = false;            // RADAR: Bluetooth statt WLAN
inline char gross[8] = "", text[32] = "", klein[48] = "";
// RADAR: Funde mit Signalstaerke. Die Richtung ist nicht bekannt, sie kommt nur aus der Kennung.
struct Treffer { uint32_t kennung; int8_t dbm; };
inline Treffer treffer[24];
inline int trefferN = 0;

typedef Buddy K;
inline uint16_t hx(uint32_t f) { return K::hex(f); }
inline uint32_t signalFarbe(int dbm) { return dbm >= -65 ? 0x6FDC82 : dbm >= -78 ? 0xFFD95A : 0xFF8A78; }

// Sonnenauf- und -untergang in Deutschland, Ortszeit in Minuten, je Monat (Mitte, grob).
inline Tageszeit zeitVon(int monat, int minute) {
  static const uint16_t AUF[12] = { 500, 455, 395, 385, 330, 305, 320, 365, 415, 465, 455, 495 };
  static const uint16_t UNTER[12] = { 1000, 1050, 1100, 1210, 1260, 1295, 1285, 1235, 1165, 1095, 1005, 975 };
  const int a = AUF[constrain(monat, 0, 11)], u = UNTER[constrain(monat, 0, 11)];
  return minute < a - 75 || minute >= u + 45 ? NACHT : minute < a + 75 ? MORGEN : minute < u - 75 ? TAG : ABEND;
}

inline void schatten(M5Canvas &c, const Schrift &s, const char *t, int x, int y, uint32_t f) {
  textLinks(c, s, t, x + 1, y + 1, 0x0000); textLinks(c, s, t, x, y, hx(f));
}
inline void mittig(M5Canvas &c, const Schrift &s, const char *t, int y, uint32_t f) { schatten(c, s, t, 120 - textBreite(c, s, t) / 2, y, f); }

// Himmel, Huegel und Wiese bis zur Zeile horiz.
inline void landschaft(M5Canvas &c, int y0, Tageszeit z, int horiz, bool wolken = true, int mx = 210, int my = 18) {
  static const uint32_t OBEN[4] = { 0x3E5C9C, 0x2F7FD0, 0x3A3A78, 0x070D24 }, UNTEN[4] = { 0xFFB878, 0xA8DCF4, 0xF08A58, 0x26407A },
                        FERN[4] = { 0x6C7A8C, 0x6FA8A0, 0x4A4468, 0x16264A }, NAH[4] = { 0x4C8A54, 0x5DB04C, 0x3A5C48, 0x123048 },
                        GRAS[4] = { 0x3F9A48, 0x4AA83C, 0x2F6A3C, 0x0E2A34 };
  K::verlauf(c, y0, 0, 0, 240, horiz, OBEN[z], UNTEN[z]);
  if (z == MORGEN) { K::licht(c, y0, 130, horiz - 8, 100, 60, 90, 60, 10, 0, 240, 0, horiz); c.fillCircle(130, horiz - 8 - y0, 13, hx(0xFFF0B0)); }
  if (z == TAG)    { K::licht(c, y0, 206, 20, 50, 40, 60, 50, 20); c.fillCircle(206, 18 - y0, 12, hx(0xFFF2A0)); }
  if (z == ABEND)  { K::licht(c, y0, 130, horiz - 6, 90, 50, 90, 40, 0, 0, 240, 0, horiz); c.fillCircle(130, horiz - 5 - y0, 13, hx(0xFFC060)); }
  if (z == NACHT) {
    for (int i = 0; i < 46; i++) {
      const int x = (i * 97) % 240, y = (i * 53) % (horiz - 24) - y0;
      c.drawPixel(x, y, hx(i % 4 ? 0x8FA4D8 : 0xFFFFFF));
      if (i % 11 == 0) { const uint16_t s = hx(0x6A7CB0); c.drawPixel(x + 1, y, s); c.drawPixel(x - 1, y, s); c.drawPixel(x, y + 1, s); c.drawPixel(x, y - 1, s); }
    }
    K::licht(c, y0, mx, my, 40, 34, 40, 40, 34);
    c.fillCircle(mx, my - y0, 11, hx(0xF6EBC4));
    c.fillCircle(mx - 4, my - 3 - y0, 2, hx(0xD8CBA0)); c.fillCircle(mx + 3, my + 4 - y0, 2, hx(0xD8CBA0)); c.fillCircle(mx + 2, my - 5 - y0, 1, hx(0xD8CBA0));
  } else if (wolken) {
    const uint16_t w = hx(z == MORGEN ? 0xFFE0C8 : z == TAG ? 0xFFFFFF : 0xE8A0A0);
    const int wx[2] = { z == MORGEN ? 206 : 196, 18 }, wy[2] = { (z == MORGEN ? 22 : 44) - y0, 88 - y0 };
    for (int k = 0; k < 2; k++) { c.fillEllipse(wx[k], wy[k], 14, 4, w); c.fillEllipse(wx[k] - 4, wy[k] - 3, 7, 5, w); c.fillEllipse(wx[k] + 5, wy[k] - 2, 6, 4, w); }
  }
  c.fillEllipse(60, horiz + 14 - y0, 100, 26, hx(FERN[z])); c.fillEllipse(200, horiz + 16 - y0, 90, 30, hx(FERN[z]));
  c.fillEllipse(120, horiz + 20 - y0, 150, 24, hx(NAH[z]));
  K::verlauf(c, y0, 0, horiz, 240, 135 - horiz, NAH[z], GRAS[z]);
  for (int i = 0; i < 40; i++) {
    const int x = (i * 61) % 240, y = horiz + 4 + (i * 17) % (130 - horiz) - y0;
    c.drawLine(x, y, x - 1, y - 3, hx(GRAS[z])); c.drawLine(x, y, x + 1, y - 4, hx(FERN[z]));
  }
}
// Kruemels Haeuschen, abends mit Licht.
inline void haus(M5Canvas &c, int y0, int x, int y, bool licht) {
  if (licht) K::licht(c, y0, x + 29, y + 36, 46, 32, 70, 46, 6);
  K::bildMalen(c, SZ_HAUS, x, y - y0);
  if (licht) K::licht(c, y0, x + 29, y + 40, 11, 13, 200, 130, 20);
}

// Menuesymbol mit Verlauf und Schatten im 16-Bit-Streifen.
inline void symbol(M5Canvas &c, int y0, int ic, int cx, int cy, uint32_t oben, uint32_t unten) {
  const int n = SYM_KLEIN, xl = cx - n / 2, yl = cy - n / 2;
  const uint8_t *d = SYM_DATEN_K + SYM_START_K[ic - 1];
  for (int l = 1; l >= 0; l--)
    for (int j = 0; j < n; j++) {
      const int y = yl + j + l - y0;
      if (y < 0 || y >= c.height()) continue;
      uint16_t *z = (uint16_t *)c.getBuffer() + y * c.width();
      const uint32_t f = l ? 0x04060C : stil::zwischen(oben, unten, constrain(j - n / 8, 0, n * 3 / 4), n * 3 / 4 + 1);
      for (int i = 0; i < n; i++) {
        const int q = d[(j * n + i) >> 1], a = ((i + j * n) & 1) ? q & 15 : q >> 4;
        if (!a) continue;
        const uint16_t u = K::dreh(z[xl + i + l]);
        const int r = (u >> 11) << 3, g = (u >> 5 & 63) << 2, b = (u & 31) << 3;
        const int fr = f >> 16, fg = f >> 8 & 255, fb = f & 255;
        z[xl + i + l] = K::dreh(M5Canvas::color565(r + (fr - r) * a / 15, g + (fg - g) * a / 15, b + (fb - b) * a / 15));
      }
    }
}

// Suchscheibe: starke Signale liegen nah an der Mitte, die Farbe zeigt die Staerke.
inline void radar(M5Canvas &c, int y0) {
  const int cx = 52, cy = 72, r = 42;
  if (y0 > cy + r + 14 || y0 + c.height() < cy - r - 14) return;
  const uint32_t strahl = blau ? 0x5AA0FF : 0xF5C33C;
  K::licht(c, y0, cx, cy, r + 14, r + 14, 8, 14, 34, 0, 240, 27, 118);
  K::verlauf(c, y0, cx - r, cy - r, 2 * r + 1, 2 * r + 1, 0x9A8B5E, 0x4A3F20, r);
  K::verlauf(c, y0, cx - r + 2, cy - r + 2, 2 * r - 3, 2 * r - 3, 0x1C2B52, 0x0A1124, r - 2);
  for (int k = 1; k <= 3; k++) c.drawCircle(cx, cy - y0, (r - 3) * k / 3, hx(0x35487A));
  static uint32_t bildAb = 0;                                  // Winkel fuer alle Streifen eines Bilds gleich
  if (y0 == 0 || !bildAb) bildAb = millis();
  const int winkel = bildAb / 8 % 360;                          // eine Runde in rund 3 s
  const uint16_t sf = hx(strahl);
  for (int a = 0; a < 56; a++) {
    const float w = (winkel - a) * (float)PI / 180, co = cosf(w), si = sinf(w);
    for (int s = 2; s < r - 3; s++)
      if ((a * 3 + s) % 7 < (56 - a) / 9) c.drawPixel(cx + lroundf(co * s), cy + lroundf(si * s) - y0, sf);
  }
  const float w = winkel * (float)PI / 180;
  c.drawLine(cx, cy - y0, cx + cosf(w) * (r - 4), cy + sinf(w) * (r - 4) - y0, 0xFFFF);
  symbol(c, y0, blau ? 2 : 1, cx, cy, blau ? 0xD8ECFF : 0xFFE79A, blau ? 0x4A90F0 : 0xE39F0A);
  for (int i = 0; i < trefferN; i++) {
    const float g = (treffer[i].kennung % 360) * (float)PI / 180;
    const int weit = 15 + constrain(-40 - treffer[i].dbm, 0, 55) * 21 / 55;   // -40 dBm innen, -95 am Rand
    const int x = cx + lroundf(cosf(g) * weit), y = cy + lroundf(sinf(g) * weit);
    K::licht(c, y0, x, y, 8, 8, 60, 60, 60);
    c.fillCircle(x, y - y0, 2, hx(signalFarbe(treffer[i].dbm)));
    c.drawPixel(x, y - 1 - y0, 0xFFFF);
  }
}

// Vier Satelliten ueber dem Horizont; so viele leuchten, wie gut empfangen werden.
inline void himmel(M5Canvas &c, int y0) {
  if (y0 + c.height() <= 26) return;
  c.setClipRect(0, 26 - y0, 240, 135);
  K::verlauf(c, y0, 0, 26, 240, 109, 0x081028, 0x1E3664);
  for (int i = 0; i < 30; i++) c.drawPixel((i * 97) % 240, 28 + (i * 31) % 50 - y0, hx(i % 3 ? 0x7F92C4 : 0xFFFFFF));
  c.fillEllipse(120, 132 - y0, 190, 24, hx(0x16305A)); c.fillEllipse(120, 136 - y0, 190, 24, hx(0x0F2342));
  static const uint8_t SX[4] = { 17, 75, 133, 191 }, SY[4] = { 44, 34, 36, 46 };
  for (int i = 0; i < 4; i++) {
    const bool an = i < wert;
    const int mx = SX[i] + 15, my = SY[i] + 28;
    if (an) for (int q = 0; q < 10; q++) c.drawPixel(mx + (120 - mx) * q / 10, my + (88 - my) * q / 10 - y0, hx(0xFFD95A));
    K::bildMalen(c, an ? SZ_SATAN : SZ_SATAUS, SX[i], SY[i] - y0);
    if (an) K::licht(c, y0, mx, SY[i] + 12, 22, 18, 40, 32, 6);
  }
  c.fillCircle(120, 88 - y0, 3, hx(0xE8402C)); c.drawCircle(120, 88 - y0, 6, hx(0xFF9A88));
  mittig(c, SCHRIFT_MITTEL, text, 112 - y0, 0xFFFFFF);
  textLinks(c, SCHRIFT_KLEIN, klein, 120 - textBreite(c, SCHRIFT_KLEIN, klein) / 2, 130 - y0, hx(0xC3CDE0));
  c.clearClipRect();
}

// Gurke, die mit dem Fortschritt waechst (200 x 30).
inline void gurke(M5Canvas &c, int y0, int x, int y) {
  if (y0 > y + 30 || y0 + c.height() <= y) return;
  const int voll = 200 * constrain(wert, 0, 1000) / 1000;
  const Kleinbild &b = SZ_GURKE;
  for (int j = max(0, y0 - y); j < b.h && y + j - y0 < c.height(); j++)
    for (int i = 0; i < b.w; i++) {
      const uint16_t f = b.px[j * b.w + i];
      if (f != 0xF81F) c.drawPixel(x + i, y + j - y0, i < voll ? f : hx((i + j) & 1 ? 0x141D36 : 0x18233F));
    }
  if (voll < 6 || wert >= 960) return;
  const int vx = x + voll, my = y + 15 - y0;                     // Schnittflaeche
  c.fillEllipse(vx, my, 6, 12, hx(0x1C5426)); c.fillEllipse(vx, my, 5, 11, hx(0x5AA84C)); c.fillEllipse(vx, my, 4, 9, hx(0xDDF2AE));
  for (int k = -2; k < 3; k++) c.fillEllipse(vx + (k & 1), my + k * 3, 1, 1, hx(0xFFFDE0));
}

inline void riesig(M5Canvas &c, int y0, int x, int y, uint32_t rand) {
  static const Schrift RIESE = { &fonts::DejaVu56, 41, 31, 4 };
  textLinks(c, RIESE, gross, x + 2, y + 2 - y0, hx(rand)); textLinks(c, RIESE, gross, x + 1, y + 1 - y0, hx(rand));
  textLinks(c, RIESE, gross, x, y - y0, 0xFFFF);
}
inline void uhr(M5Canvas &c, int y0) {
  landschaft(c, y0, tageszeit, 106);
  haus(c, y0, 178, 67, tageszeit >= ABEND);
  riesig(c, y0, 8, 54, 0x0A1428);
  schatten(c, SCHRIFT_MITTEL, text, 8, 76 - y0, 0xFFFFFF);
  K::fuss(c, y0, klein, 0x080D1A, 0xFFE58C);
}
inline void zeiger(M5Canvas &c, int cx, int cy, float grad, int l, int dick, uint16_t f) {
  const float w = grad * (float)PI / 180;
  for (int i = 0; i <= l; i++) c.fillCircle(cx + lroundf(sinf(w) * i), cy - lroundf(cosf(w) * i), dick, f);
}
inline void wecker(M5Canvas &c, int y0) {
  landschaft(c, y0, tageszeit, 104, false);
  K::licht(c, y0, 40, 72, 70, 60, 60, 40, 0);
  const int x = 1 + (wackelt ? (millis() / 90 & 1 ? 1 : -1) : 0);
  K::bildMalen(c, SZ_WECKER, x, 42 - y0);
  zeiger(c, x + 37, 82 - y0, (wert % 720) / 2.0f, 11, 1, hx(0x2A2A38));
  zeiger(c, x + 37, 82 - y0, (wert % 60) * 6.0f, 16, 1, hx(0x2A2A38));
  c.fillCircle(x + 37, 82 - y0, 2, hx(0xE0A020));
  mittig(c, SCHRIFT_GROSS, text, 24 - y0, 0xFFFFFF);
  riesig(c, y0, 74, 84, 0x3A2A30);
  K::fuss(c, y0, klein, 0x080D1A, 0xC3CDE0);
}

// Kleiner Kruemel: laeuft unten durchs Hauptmenue und huepft im Musikplayer.
inline int miniX = -1, miniSchritt = 0;          // miniX < 0: nicht da (auch wenn der grosse Kruemel kommt)
inline bool miniRechts = true;
inline void mini(M5Canvas &c, int x, int y, int schritt, bool rechts) {
  if (y >= c.height() || y + 17 <= 0) return;
  for (int j = 0; j < 17; j++)
    for (int i = 0; i < 24; i++) {
      const uint8_t v = MINI_BILD[schritt & 3][j][i / 2];
      const int f = i & 1 ? v & 15 : v >> 4;
      if (f) c.drawPixel(rechts ? x + i : x + 23 - i, y + j, MINI_FARBEN[f]);
    }
}

// Musikplayer: Equalizer (nur Schmuck, misst die Musik nicht), darauf huepft der kleine Kruemel.
constexpr int EQ_N = 13, EQ_X = 133, EQ_UNTEN = 114, EQ_HOCH = 24;
struct Player {
  uint8_t  wert[EQ_N] = {}, spitze[EQ_N] = {};   // 0..8
  bool     spielt = false, hell = false;
  int      x = 40, schritt = 0;                  // Kruemel: Abstand vom linken Balken
  float    oben = 4;                             // geglaettete Hoehe unter seinen Pfoten
  bool     rechts = true;
};
inline Player player;
inline void playerTakt(bool spielt, bool hell) {
  Player &p = player;
  p.spielt = spielt; p.hell = hell;
  static uint32_t ab = 0;
  if (!spielt || millis() - ab < 70) return;     // Tasten zeichnen auch zwischendurch neu
  ab = millis();
  for (int i = 0; i < EQ_N; i++) {
    p.wert[i] = constrain((p.wert[i] + random(1, 9) + 1) / 2, 1, 8);
    p.spitze[i] = p.wert[i] >= p.spitze[i] ? p.wert[i] : p.spitze[i] - (p.schritt & 1);
  }
  p.schritt++;
  const int k = p.schritt / 8 % 10, s = p.schritt % 8;    // fuenf Huepfer hin, fuenf zurueck
  p.rechts = k < 5;
  p.x = (p.rechts ? k * 16 + s * 2 : 80 - (k - 5) * 16 - s * 2);
  int h = 0;
  for (int i = p.x / 8; i <= min(EQ_N - 1, (p.x + 20) / 8); i++) h = max(h, (int)p.wert[i]);
  p.oben += (h * EQ_HOCH / 8 - p.oben) * 0.45f;
}
inline void note(M5Canvas &c, int x, int y, uint16_t f) {
  c.fillCircle(x, y + 7, 2, f); c.fillRect(x + 2, y, 1, 7, f); c.drawLine(x + 3, y, x + 5, y + 3, f);
}
inline void equalizer(M5Canvas &c, int y0) {
  if (y0 + c.height() < 60) return;
  const Player &p = player;
  const uint32_t o = p.hell ? 0x7FA6D0 : 0xFFE58C, u = p.hell ? 0x21405F : 0xE39F0A;
  for (int i = 0; i < EQ_N; i++) {
    const int x = EQ_X + i * 8, l = p.spielt ? max(3, p.wert[i] * EQ_HOCH / 8) : 3;
    for (int k = 0; k < l; k += 4) c.fillRect(x, EQ_UNTEN - k - 3 - y0, 6, 3, hx(stil::zwischen(u, o, k, EQ_HOCH + 1)));
    if (p.spielt) c.drawFastHLine(x, EQ_UNTEN - min(EQ_HOCH, p.spitze[i] * EQ_HOCH / 8 / 4 * 4 + 4) - 2 - y0, 6, hx(p.hell ? 0x1A3450 : 0xFFF6D0));
  }
  const int s = p.schritt % 8, sprung = p.spielt ? (s < 4 ? s : 8 - s) * 3 / 2 : 0;
  const int x = EQ_X + p.x, y = EQ_UNTEN - (p.spielt ? max(4, (int)lroundf(p.oben) + 2) : 4) - 17 - sprung;
  mini(c, x, y - y0, p.spielt ? p.schritt / 2 : 1, p.rechts);
  if (!p.spielt) return;
  const uint16_t f = hx(p.hell ? 0x47688C : 0xFFD95A);
  const int w = p.schritt / 3 & 1;
  if (x + 33 < 238) note(c, x + 28, y + w * 2 - y0, f);
  if (x - 11 > EQ_X) note(c, x - 9, y + 5 - w * 2 - y0, f);
}

// Wird fuer jeden Streifen der Seite aufgerufen.
inline void malen(M5Canvas &c, int y0) {
  switch (art) {
    case KEINE: break;
    case RADAR: radar(c, y0); break;
    case OHNE_SD:
      K::licht(c, y0, 46, 74, 46, 40, 16, 26, 52, 0, 240, 28, 117);
      K::bildMalen(c, SZ_SD, 13, 44 - y0);
      c.fillRect(81, 48 - y0, 3, 16, hx(0xFFD95A));             // Pfeil nach unten: in den Schlitz
      for (int d = 0; d < 3; d++) { c.drawLine(76, 59 + d - y0, 82, 65 + d - y0, hx(0xFFD95A)); c.drawLine(88, 59 + d - y0, 82, 65 + d - y0, hx(0xFFD95A)); }
      break;
    case OHNE_GPS:
      K::licht(c, y0, 46, 74, 46, 40, 16, 26, 52, 0, 240, 28, 117);
      K::bildMalen(c, SZ_GPS, 13, 42 - y0);
      break;
    case HIMMEL: himmel(c, y0); break;
    case UHR:    uhr(c, y0); break;
    case GURKE:  gurke(c, y0, 20, 62); break;
    case WECKER: wecker(c, y0); break;
    case PLAYER: equalizer(c, y0); break;
  }
  if (miniX >= 0) mini(c, miniX, 118 - y0, miniSchritt, miniRechts);
}

// Startbild. teile: je Bauteil 0 = noch nicht, 1 = bereit. Danach reicht der unterste Streifen.
inline void startLeiste(M5Canvas &c, int y0, const char *const *namen, const bool *bereit, int n) {
  K::verlauf(c, y0, 0, 119, 240, 16, 0x060A16, 0x0A1124);
  int x = 8;
  for (int i = 0; i < n; i++) {
    const bool ok = bereit[i];
    c.fillCircle(x + 4, 127 - y0, 4, hx(ok ? 0x1E5A30 : 0x2A3450)); c.fillCircle(x + 4, 126 - y0, 3, hx(ok ? 0x6FDC82 : 0x59657F));
    textLinks(c, SCHRIFT_KLEIN, namen[i], x + 12, 131 - y0, hx(ok ? 0xFFFFFF : 0x7F8AA4));
    x += 22 + textBreite(c, SCHRIFT_KLEIN, namen[i]);
  }
}
inline void startHimmel(M5Canvas &c, int y0, const char *name, const char *version) {
  landschaft(c, y0, NACHT, 104, false, 104, 13);
  haus(c, y0, 176, 68, true);
  schatten(c, SCHRIFT_GROSS, name, 110, 47 - y0, 0xFFE58C); textLinks(c, SCHRIFT_GROSS, name, 111, 47 - y0, hx(0xFFE58C));
  schatten(c, SCHRIFT_KLEIN, version, 130, 63 - y0, 0xC3CDE0);
  K::licht(c, y0, 66, 122, 70, 10, -40, -40, -30);
}

}  // namespace szene
