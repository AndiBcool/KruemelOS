// =====================================================================
//  stil.h - einheitlicher Look fuer Menues, Unterseiten und Dialoge
//  Das Seitenbild bleibt ein 8-Bit-Bild (32 KB). Bei der Ausgabe wird jeder
//  der 256 Werte ueber eine eigene Farbtabelle in volle Displayfarben
//  uebersetzt: exakte Farben, weiche Verlaeufe und glatte Kanten ohne
//  zusaetzlichen Bildspeicher. Seiten ohne rahmen() (Kruemels Raeume, Spiel,
//  Wecker) behalten die normale Tabelle, Kruemel selbst wird nie veraendert.
// =====================================================================
#pragma once
#include <M5GFX.h>
#include <vector>
#include "text.h"
#include "symbole.h"

namespace stil {

// --- Eigene Farbtoene: belegen nur Werte, die sonst keine Seite benutzt ---
enum Ton : uint8_t {
  FL = 0,            // Kachelflaeche, 8 Stufen von oben nach unten
  GF = FL + 8,       // Flaeche der grossen Menuekachel (8)
  AN = GF + 8,       // Flaeche ausgewaehlt (8)
  RN = AN + 8,       // Rand normal (6)
  RE = RN + 6,       // Rand "An" (6)
  RA = RE + 6,       // Rand "Aus" (6)
  AR = RA + 6,       // Rand ausgewaehlt (6)
  KO = AR + 6,       // Kopfzeile (8)
  GL = KO + 8,       // Zierlinie unter dem Kopf, laeuft nach rechts aus (16)
  SY = GL + 16,       // Symbole (6)
  MU = SY + 6,       // versenktes Feld (4)
  LICHT = MU + 4, GLICHT, ANLICHT, KLICHT,   // Lichtkanten: Kachel, grosse Kachel, ausgewaehlt, Kopf
  SCHATTEN, HG1, HG2,                        // Schlagschatten, Schatten unter dem Kopf
  KSCHATTEN, STILL,                          // Titelschatten, ruhiges Weiss im Kopf
  MDUNKEL, MHELL, MADUNKEL, MAHELL,          // Kanten des versenkten Felds (normal / ausgewaehlt)
  FELL, OHR,                                 // Kruemel-Symbol: helles Fell, Ohr
  DIMM, GLUT,                                // unwichtig, Schein der Leuchte
  GRUEN, ROT, WARN, BLAU, SCHWARZ,           // Meldefarben; echtes Schwarz (Musik)
  TON_N
};
static_assert(TON_N <= 200, "Farbtoene passen nicht in die Tabelle");

struct Toene {                               // je Farbschema, 0xRRGGBB
  uint32_t flO, flU, gfO, gfU, anO, anU, rnO, rnU, reO, reU, raO, raU, arO, arU, koO, koU, glO, glU, syO, syU, muO, muU;
  uint32_t einzeln[TON_N - LICHT];
};
static const Toene TOENE[2] = {
  { 0x222F4E, 0x121A2F, 0x26345A, 0x0F172A, 0xFFD04A, 0xEDB016, 0x9A8B5E, 0x514522, 0xF6CE4F, 0x9F7D14, 0x6F7789, 0x2E3546, 0xFFE58C, 0xB87C06,
    0x2C5191, 0x162B52, 0xF4C01E, 0x1B3563, 0xFFE58C, 0xE39F0A, 0x080D1A, 0x111A2E,
    { 0x40527A, 0x4A5E8C, 0xFFEDB0, 0x5C82C4, 0x04060C, 0x04070D, 0x080C16, 0x0E1D3A, 0xC3CDE0, 0x0A1020, 0x34436A, 0x9A6A08, 0xFFE9A0,
      0xFFF3CF, 0xB8780F, 0x56617C, 0x6A5312, 0x4FD07A, 0xFF5A4C, 0xFF9F2E, 0x6CC0FF, 0x000000 } },
  { 0xF7F9FC, 0xE2E8F0, 0xF7F9FC, 0xDFE6EF, 0x47688C, 0x21405F, 0x8C9CB2, 0x5F7088, 0x4C6C90, 0x21405F, 0xB4BDCA, 0x98A3B4, 0x5F81A6, 0x1A3450,
    0x3A5A7C, 0x203B58, 0x7F9CBC, 0x2A4764, 0x47688C, 0x21405F, 0xC3CDDB, 0xDCE3EC,
    { 0xFFFFFF, 0xFFFFFF, 0x86A3C2, 0x6A8AAC, 0x8E99AA, 0xA9B3C1, 0xBBC4D0, 0x12253A, 0xDCE5F0, 0x9FACBF, 0xFFFFFF, 0x152A40, 0x6E8DAE,
      0xD9E4F0, 0x152A40, 0x7F8A9A, 0xB5C8DC, 0x0B7A3A, 0xC8261A, 0xB85A00, 0x1D5FB8, 0x000000 } },
};

// RGB332-Werte, die Seiten direkt als Farbe benutzen: die bleiben, wie sie sind.
constexpr uint8_t BELEGT[] = { 0, 2, 3, 4, 5, 16, 20, 28, 36, 37, 44, 68, 73, 78, 81, 87, 89, 110, 128, 136, 140, 145, 146, 150,
                               172, 176, 177, 182, 192, 219, 224, 232, 237, 244, 248, 252, 255 };
struct Werte { uint8_t w[256 - sizeof BELEGT]; };
constexpr Werte freieWerte() {
  Werte e{};
  int n = 0, b = 0;
  for (int c = 0; c < 256; c++)
    if (b < (int)sizeof BELEGT && BELEGT[b] == c) b++; else e.w[n++] = (uint8_t)c;
  return e;
}
constexpr Werte FREI = freieWerte();
constexpr uint8_t wert8(int ton) { return FREI.w[ton]; }
constexpr uint8_t wert8von565(uint16_t c) { return (uint8_t)((c >> 13) << 5 | ((c >> 8) & 7) << 2 | ((c >> 3) & 3)); }
// Farbton als normale Zeichenfarbe: M5GFX macht daraus wieder genau diesen Tabellenwert.
constexpr uint16_t farbton(int ton) { const uint8_t w = FREI.w[ton]; return (uint16_t)((w >> 5) << 13 | ((w >> 2) & 7) << 8 | (w & 3) << 3); }
static_assert(wert8von565(farbton(AN)) == wert8(AN), "Farbton nicht umkehrbar");

// --- Farbtabelle ---
inline uint16_t tabelle[256];                // Farbschema: Displayfarben, Bytes schon gedreht
inline uint16_t normaleTabelle[256];         // so uebersetzt M5GFX selbst (Seiten ohne rahmen())
inline const uint16_t *gueltig = normaleTabelle;
inline uint8_t  rot8[256], gruen8[256], blau8[256];
inline uint32_t gemischt[256];               // Merker fuer mischen()
inline int8_t   geladen = -1;                // Farbschema in tabelle
inline M5Canvas *b = nullptr;                // Seitenbild
inline uint8_t  *px = nullptr;
inline int       B = 0, H8 = 0;

inline uint32_t zwischen(uint32_t a, uint32_t e, int i, int n) {
  uint32_t r = 0;
  for (int s = 16; s >= 0; s -= 8) {
    const int x = (a >> s) & 255, y = (e >> s) & 255;
    r |= (uint32_t)(n > 1 ? x + (y - x) * i / (n - 1) : x) << s;
  }
  return r;
}
inline void eintrag(uint8_t w, uint16_t c) { // c = RGB565
  tabelle[w] = (uint16_t)(c << 8 | c >> 8);
  const int r = c >> 11, g = (c >> 5) & 63, bl = c & 31;
  rot8[w] = r << 3 | r >> 2; gruen8[w] = g << 2 | g >> 4; blau8[w] = bl << 3 | bl >> 2;
}
inline void eintrag24(uint8_t w, uint32_t c) { eintrag(w, (uint16_t)((c >> 19 & 31) << 11 | (c >> 10 & 63) << 5 | (c >> 3 & 31))); }
inline void normal() { gueltig = normaleTabelle; }
// So erscheint eine Farbe auf Seiten mit der normalen Tabelle.
inline uint16_t wieBisher(uint16_t farbe) { const uint16_t v = normaleTabelle[wert8von565(farbe)]; return v << 8 | v >> 8; }
inline void beginnen(M5Canvas &bild) {
  b = &bild; px = (uint8_t *)bild.getBuffer(); B = bild.width(); H8 = bild.height();
  for (int c = 0; c < 256; c++) normaleTabelle[c] = (uint16_t)lgfx::color_convert<lgfx::swap565_t, lgfx::rgb332_t>(c);
  normal();
}
// Tabelle fuer ein Farbschema. rollen: Grundfarben des Schemas (RGB565), werden exakt gezeigt.
inline void laden(int schema, const uint16_t *rollen, int n) {
  gueltig = tabelle;
  if (geladen == schema) return;
  for (int c = 0; c < 256; c++) eintrag(c, (uint16_t)(normaleTabelle[c] << 8 | normaleTabelle[c] >> 8));
  const Toene &t = TOENE[schema % 2];              // 2, 3: gleiche Toene, andere Rollenfarben
  auto lauf = [](int ab, int stufen, uint32_t o, uint32_t u) { for (int i = 0; i < stufen; i++) eintrag24(wert8(ab + i), zwischen(o, u, i, stufen)); };
  lauf(FL, 8, t.flO, t.flU); lauf(GF, 8, t.gfO, t.gfU); lauf(AN, 8, t.anO, t.anU);
  lauf(RN, 6, t.rnO, t.rnU); lauf(RE, 6, t.reO, t.reU); lauf(RA, 6, t.raO, t.raU); lauf(AR, 6, t.arO, t.arU);
  lauf(KO, 8, t.koO, t.koU); lauf(GL, 16, t.glO, t.glU); lauf(SY, 6, t.syO, t.syU); lauf(MU, 4, t.muO, t.muU);
  for (int i = LICHT; i < TON_N; i++) eintrag24(wert8(i), t.einzeln[i - LICHT]);
  for (int i = 0; i < n; i++) eintrag(wert8von565(rollen[i]), rollen[i]);
  // Uebrige Werte: Zwischentoene fuer glatte Kanten
  const uint32_t hg = (uint32_t)rot8[wert8von565(rollen[0])] << 16 | gruen8[wert8von565(rollen[0])] << 8 | blau8[wert8von565(rollen[0])];
  const uint32_t paare[][2] = {
    { t.syO, t.muU }, { t.syU, t.muU }, { zwischen(t.syO, t.syU, 1, 3), t.muU }, { t.rnO, hg }, { t.rnU, t.einzeln[SCHATTEN - LICHT] },
    { t.arO, hg }, { t.arU, t.einzeln[SCHATTEN - LICHT] }, { t.arU, hg }, { t.reO, hg }, { t.raO, hg },
    { t.einzeln[FELL - LICHT], t.syU }, { t.einzeln[OHR - LICHT], t.syU }, { t.anO, t.muO }, { t.anU, t.muU }, { t.rnO, t.flO }, { t.rnU, t.flU } };
  int w = TON_N;
  for (const auto &p : paare)
    for (int i = 1; i <= 3 && w < (int)sizeof FREI.w; i++) eintrag24(wert8(w++), zwischen(p[0], p[1], i, 5));
  memset(gemischt, 0xFF, sizeof gemischt);
  geladen = schema;
}

// Seitenbild aufs Display bzw. in einen 16-Bit-Streifen (Kruemels Auftritte).
inline void ausgeben(M5GFX &d) {
  uint16_t z[2 * 240];
  d.startWrite();
  for (int y = 0; y < H8; y += 2) {
    const int n = min(2, H8 - y) * B;
    const uint8_t *q = px + y * B;
    for (int i = 0; i < n; i++) z[i] = gueltig[q[i]];
    d.pushImage(0, y, B, n / B, (const lgfx::swap565_t *)z);
  }
  d.endWrite();
}
inline void inStreifen(M5Canvas &c, int y0) {
  uint16_t *z = (uint16_t *)c.getBuffer();
  const int n = min((int)c.height(), H8 - y0) * B;
  const uint8_t *q = px + y0 * B;
  for (int i = 0; i < n; i++) z[i] = gueltig[q[i]];
}

// --- Zeichnen direkt ins Seitenbild ---
// Farbe v (Tabellenwert) mit Deckung a (0..15) ueber u: naechster vorhandener Ton.
inline uint8_t mischen(uint8_t v, uint8_t u, int a) {
  if (a >= 15 || v == u) return v;
  if (a <= 0) return u;
  const uint32_t k = (uint32_t)v << 12 | (uint32_t)u << 4 | a;
  uint32_t &m = gemischt[(v * 31 + u * 7 + a * 53) & 255];
  if (m >> 8 == k) return (uint8_t)m;
  const int r = (rot8[v] * a + rot8[u] * (15 - a)) / 15, g = (gruen8[v] * a + gruen8[u] * (15 - a)) / 15, bl = (blau8[v] * a + blau8[u] * (15 - a)) / 15;
  int best = 0x7FFFFFFF, w = u;
  for (int c = 0; c < 256 && best; c++) {
    const int dr = rot8[c] - r, dg = gruen8[c] - g, db = blau8[c] - bl;
    const int d = dr * dr * 3 + dg * dg * 6 + db * db * 2;
    if (d < best) { best = d; w = c; }
  }
  m = k << 8 | w;
  return (uint8_t)w;
}
inline void punkt(int x, int y, uint8_t v, int a) {
  if (x < 0 || y < 0 || x >= B || y >= H8) return;
  uint8_t &p = px[y * B + x];
  p = mischen(v, p, a);
}
inline void zeile(int x, int y, int w, int ton) {
  if (y < 0 || y >= H8) return;
  if (x < 0) { w += x; x = 0; }
  if (x + w > B) w = B - x;
  if (w > 0) memset(px + y * B + x, wert8(ton), w);
}
// Gefuelltes Rechteck mit glatten runden Ecken und senkrechtem Verlauf ueber n Toene.
inline void flaeche(int x, int y, int w, int h, int r, int ton, int n = 1) {
  if (w <= 0 || h <= 0) return;
  r = min(r, min(w, h) / 2);
  for (int i = 0; i < h; i++) {
    const int t = ton + min(n - 1, i * n / h);
    const int e = i < r ? i : i >= h - r ? h - 1 - i : r;       // Zeile innerhalb der Ecke
    if (e >= r) { zeile(x, y + i, w, t); continue; }
    const float dy = r - e - 0.5f;
    int voll = r;                                              // ab hier ganz gedeckt
    for (int k = r - 1; k >= 0; k--) {
      const float dx = r - k - 0.5f;
      const float d = r + 0.5f - sqrtf(dx * dx + dy * dy);
      const int a = d >= 1 ? 15 : (int)(d * 15);
      if (a >= 15) { voll = k; continue; }
      if (a <= 0) break;
      punkt(x + k, y + i, wert8(t), a); punkt(x + w - 1 - k, y + i, wert8(t), a);
    }
    zeile(x + voll, y + i, w - 2 * voll, t);
  }
}
inline void scheibe(int cx, int cy, int r, int ton, int n = 1) { flaeche(cx - r, cy - r, 2 * r + 1, 2 * r + 1, r + 1, ton, n); }

// Rundes Instrument (Kompass, Waage, Radar): Ring mit Verlauf, Lichtkante und Schatten.
inline void rund(int cx, int cy, int r) {
  scheibe(cx, cy + 2, r, SCHATTEN);
  scheibe(cx, cy, r, RN, 6);
  scheibe(cx, cy, r - 2, SCHATTEN);
  scheibe(cx, cy, r - 3, GF, 8);
}

enum KachelArt : uint8_t { NORMAL, GEWAEHLT, EIN, AUS };
// Kachel mit Schlagschatten (2 px unter der Kachel), Rand und Lichtkante.
inline void kachel(int x, int y, int w, int h, int r, KachelArt art) {
  const bool an = art == GEWAEHLT;
  flaeche(x, y + 2, w, h, r, SCHATTEN);
  flaeche(x, y, w, h, r, an ? AR : art == EIN ? RE : art == AUS ? RA : RN, 6);
  flaeche(x + 1, y + 1, w - 2, h - 2, r - 1, an ? AN : FL, 8);
  zeile(x + r, y + 1, w - 2 * r, an ? ANLICHT : LICHT);
}
// Versenktes Feld: hinter Symbolen, als Eingabefeld und als Balkenbahn.
inline void mulde(int x, int y, int w, int h, int r, bool an = false) {
  flaeche(x, y, w, h, r, an ? MADUNKEL : MDUNKEL);
  flaeche(x, y + 1, w, h - 1, r, an ? MAHELL : MHELL);
  flaeche(x, y, w, h - 1, r, MU, 4);
}
// Eingabefeld: versenkt, das aktive mit goldenem Rand.
inline void feld(int x, int y, int w, int h, bool aktiv = true) {
  flaeche(x, y, w, h, 6, aktiv ? RE : RA, 6);
  flaeche(x + 1, y + 1, w - 2, h - 2, 5, MU, 4);
}
// Fuellstand 0..1000 in einer versenkten Bahn. ton: erster von 6 Tonstufen (SY, RA) oder Einzelton (n = 1).
inline void balken(int x, int y, int w, int h, int promille, int ton = SY, int n = 6) {
  mulde(x, y, w, h + 1, h / 2);
  const int f = constrain(promille, 0, 1000) * (w - 4) / 1000;
  if (f > 0) flaeche(x + 2, y + 2, max(f, 2), h - 4, (h - 4) / 2, ton, n);
}
// Rollbalken am rechten Rand.
inline void rollbalken(int oben, int hoehe, int erste, int sichtbar, int anzahl) {
  if (anzahl <= sichtbar) return;
  const int l = max(12, hoehe * sichtbar / anzahl);
  flaeche(B - 6, oben, 3, hoehe, 1, FL + 1);
  flaeche(B - 6, oben + (hoehe - l) * min(erste, anzahl - sichtbar) / (anzahl - sichtbar), 3, l, 1, SY + 1);
}
// Leuchte: an = hell mit Schein, aus = dunkel.
inline void leuchte(int cx, int cy, bool an) {
  if (an) { scheibe(cx, cy, 4, GLUT); scheibe(cx, cy, 2, SY); }
  else    { scheibe(cx, cy, 3, SCHATTEN); scheibe(cx, cy, 2, DIMM); }
}

constexpr int KRUEMEL = 10;                  // enum Icon: IC_BUDDY
inline void maske(const uint8_t *d, int n, int x, int y, int ton, int stufen, int von = 0, int hoehe = 1) {
  for (int j = 0; j < n; j++) {
    const uint8_t v = wert8(ton + (stufen > 1 ? constrain((j - von) * stufen / hoehe, 0, stufen - 1) : 0));
    for (int i = 0; i < n; i++) {
      const int q = d[(j * n + i) >> 1], a = ((i + j * n) & 1) ? q & 15 : q >> 4;
      if (a) punkt(x + i, y + j, v, a);
    }
  }
}
// Symbol um (cx, cy), ic = Kennung aus enum Icon. Mit Schatten, Verlauf und eigenem Fell fuer Kruemel.
inline void symbol(int ic, int cx, int cy, bool gross = false) {
  if (ic < 1 || ic > SYM_N) return;
  gross = gross && SYM_START_G[ic - 1] >= 0;
  const int n = gross ? SYM_GROSS : SYM_KLEIN, bytes = n * n / 2;
  const uint8_t *d = gross ? SYM_DATEN_G + SYM_START_G[ic - 1] : SYM_DATEN_K + SYM_START_K[ic - 1];
  const int x = cx - n / 2, y = cy - n / 2, h = n * 3 / 4;
  maske(d, n, x + 1, y + 1, SCHATTEN, 1);
  maske(d, n, x, y, SY, 6, (n - h) / 2, h);
  if (ic != KRUEMEL) return;
  maske(d + bytes, n, x, y, FELL, 1);
  maske(d + 2 * bytes, n, x, y, OHR, 1);
}

// --- Text ---
// Zweitbildschirm soll jeden Text nur einmal mitlesen: Schatten und Fettdruck laufen stumm.
struct Stumm {
  void (*alt)(M5Canvas &, const char *, int, int, uint16_t) = textMitleser;
  Stumm() { textMitleser = nullptr; }
  ~Stumm() { textMitleser = alt; }
};
// Fett (1 px breiter als normal), auf Wunsch mit 1 px Schatten.
inline void fett(const Schrift &s, const char *t, int x, int y, uint16_t farbe, int schatten = -1) {
  { Stumm still;
    if (schatten >= 0) { textLinks(*b, s, t, x, y + 1, farbton(schatten)); textLinks(*b, s, t, x + 1, y + 1, farbton(schatten)); }
    textLinks(*b, s, t, x + 1, y, farbe); }
  textLinks(*b, s, t, x, y, farbe);
}

// --- Fusszeile: Tasten als kleine Tastenkappen ---
// Die Hilfetexte bleiben, wie sie sind ("; . waehlen  Enter  ESC zurueck"). Gruppen sind
// durch zwei Leerzeichen getrennt, die Tasten stehen am Anfang der Gruppe.
inline bool istTaste(const String &w) {
  static const char *const NAMEN[] = { "Enter", "ESC", "Tab", "Del", "Back", "Leer", "Space" };
  for (const char *n : NAMEN) if (w == n) return true;
  if (w.startsWith("Fn+") && w.length() >= 4) return true;
  if (w.length() != 1) return false;
  const char c = w[0];
  return (c >= 'A' && c <= 'Z') || c == ';' || c == '.' || c == ',' || c == '/' || c == '=' || c == '-' || c == '[' || c == ']';
}
struct FussTeil { bool taste; String text; };
inline std::vector<FussTeil> fussTeile(const char *hilfe) {     // leer = keine Tasten erkannt
  std::vector<FussTeil> t;
  bool gefunden = false, anfang = true;
  int luecke = 2;
  String wort;
  auto fertig = [&]() {
    if (!wort.length()) return;
    if (luecke >= 2) anfang = true;                             // neue Gruppe
    String w = wort;
    wort = "";
    if (w == "=" && luecke < 2) { anfang = false; return; }     // "J = ja"
    if (anfang) {
      std::vector<String> tasten;                               // "Back/ESC", ",/", "Back:"
      if (w.length() == 2 && w[0] == ',' && w[1] == '/') tasten = { ",", "/" };
      else {
        if (w.endsWith(":") && w.length() > 2) w.remove(w.length() - 1);
        const int p = w.length() > 2 ? w.indexOf('/') : -1;
        if (p > 0) tasten = { w.substring(0, p), w.substring(p + 1) }; else tasten = { w };
      }
      bool alle = true;
      for (const String &k : tasten) alle &= istTaste(k);
      if (alle) { for (const String &k : tasten) t.push_back({ true, k }); gefunden = true; return; }
    }
    anfang = false;
    if (luecke < 2 && !t.empty() && !t.back().taste) t.back().text += " " + w;
    else t.push_back({ false, w });
  };
  for (const char *p = hilfe; ; p++) {
    if (*p && *p != ' ') { wort += *p; continue; }
    if (wort.length()) { fertig(); luecke = 0; }
    if (!*p) break;
    luecke++;
  }
  if (!gefunden) t.clear();
  return t;
}
// enge 0..2: Innenrand der Kappen und Abstaende werden kleiner, wenn es knapp wird.
inline int fussBreite(const std::vector<FussTeil> &t, int enge) {
  const int rand = enge == 0 ? 4 : enge == 1 ? 3 : 2, ab = enge == 0 ? 8 : enge == 1 ? 6 : 4;
  int w = 0;
  for (size_t i = 0; i < t.size(); i++) {
    w += textBreite(*b, SCHRIFT_KLEIN, t[i].text.c_str()) + (t[i].taste ? 2 * rand : 0);
    if (i + 1 < t.size()) w += t[i].taste ? (enge == 0 ? 4 : 3 - (enge > 1)) : ab;
  }
  return w;
}
inline int kappe(const char *t, int x, int rand, uint16_t farbe) { // eine Tastenkappe, Rueckgabe: Breite
  const int w = textBreite(*b, SCHRIFT_KLEIN, t) + 2 * rand, y = H8 - 16;
  flaeche(x, y + 1, w, 14, 3, SCHATTEN);
  flaeche(x, y, w, 14, 3, RA + 1, 5);
  flaeche(x + 1, y + 1, w - 2, 11, 2, FL, 5);
  zeile(x + 3, y, w - 6, LICHT);
  textLinks(*b, SCHRIFT_KLEIN, t, x + rand, y + 11, farbe);
  return w;
}
inline String   letzteHilfe;                 // fuer fussStatus()
// rechts = true: rechtsbuendig (Hauptmenue, links ist Platz fuer Kruemel).
// bis = rechte Grenze. Ist es zu lang, fallen Beschriftungen von hinten weg, die Tasten bleiben.
inline void fusszeile(const char *hilfe, uint16_t text, uint16_t info, bool rechts = false, int bis = 0) {
  letzteHilfe = hilfe ? hilfe : "";
  if (!letzteHilfe.length()) return;
  if (textMitleser) textMitleser(*b, hilfe, 8, H8 - 5, info);
  Stumm still;
  std::vector<FussTeil> t = fussTeile(hilfe);
  int enge = 0;
  while (enge < 3 && fussBreite(t, enge) > (bis ? bis - 8 : B - (enge < 2 ? 16 : 10))) enge++;
  if (enge == 3) {                                              // letzte Beschriftungen ("zurueck") weglassen
    enge = 1;
    for (int i = (int)t.size() - 1; i >= 0 && fussBreite(t, enge) > (bis ? bis : B - 8) - 8; i--)
      if (!t[i].taste) t.erase(t.begin() + i);
    while (t.size() > 1 && fussBreite(t, enge) > (bis ? bis : B - 8) - 8) t.erase(t.begin());
  }
  if (t.empty()) {                                              // Meldung ohne Tasten: als Text
    if (rechts) textRechts(*b, SCHRIFT_KLEIN, hilfe, B - 8, H8 - 5, info);
    else        textLinks(*b, SCHRIFT_KLEIN, hilfe, 8, H8 - 5, info);
    return;
  }
  const int rand = enge == 0 ? 4 : enge == 1 ? 3 : 2, ab = enge == 0 ? 8 : enge == 1 ? 6 : 4;
  int x = rechts ? B - 8 - fussBreite(t, enge) : enge < 2 ? 8 : 5;
  for (const FussTeil &e : t) {
    if (e.taste) x += kappe(e.text.c_str(), x, rand, text) + (enge == 0 ? 4 : 3 - (enge > 1));
    else { textLinks(*b, SCHRIFT_KLEIN, e.text.c_str(), x, H8 - 5, info); x += textBreite(*b, SCHRIFT_KLEIN, e.text.c_str()) + ab; }
  }
}
// Statuswort rechts in der Fusszeile ("verbunden"): die Hilfe links rueckt dafuer zusammen.
inline void fussStatus(const char *status, uint16_t farbe, uint16_t text, uint16_t info, uint16_t hg) {
  const int x = B - 8 - textBreite(*b, SCHRIFT_KLEIN, status);
  b->fillRect(0, H8 - 17, B, 17, hg);
  textLinks(*b, SCHRIFT_KLEIN, status, x, H8 - 5, farbe);
  Stumm still;
  const String h = letzteHilfe;
  fusszeile(h.c_str(), text, info, false, x - 8);
}
}  // namespace stil
