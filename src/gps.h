// =====================================================================
//  gps.h - GPS im Cap LoRa-1262 (laut M5Stack: ATGM336H, 115200 Baud)
//  Nur Empfang an G15. G13 bleibt frei, falls ein anderes Cap steckt.
//  Laeuft nur, solange die GPS-Seite offen ist.
// =====================================================================
#pragma once
#include "funkwechsel.h"
#include <Arduino.h>
#include <TinyGPSPlus.h>
#include <sys/time.h>

class Gps {
public:
  TinyGPSPlus daten;

  void starten() {
    daten = TinyGPSPlus();
    cap = Leitung(); grove = Leitung();
    quelle = nullptr;
    satZahl = 0; fixNach = 0;
    Serial1.setRxBufferSize(2048);                       // 4 Satellitensysteme = viel Text je Sekunde
    Serial1.begin(115200, SERIAL_8N1, 15, -1);           // GPS im LoRa-Cap (G15)
    grovePin = 1; groveGesehen = false; groveAb = millis();
    if (!groveBelegt) groveStart();                      // externe Grove-GPS-Unit (AT6668)
    startAb = millis();
    uhrGestellt = false;
  }
  void beenden() { Serial1.end(); if (!groveBelegt) Serial2.end(); }

  void takt() {
    // Jede Leitung sammelt ganze Zeilen fuer sich. Sonst vermischen sich die
    // Zeichen beider Empfaenger (oder Stoerungen am offenen Grove-Pin).
    while (Serial1.available()) zeichen(cap, Serial1.read());
    if (!groveBelegt) while (Serial2.available()) if (zeichen(grove, Serial2.read())) groveGesehen = true;
    // Grove-Empfangspin automatisch finden: G1 probieren, sonst auf G2 wechseln.
    if (!groveBelegt && !groveGesehen && millis() - groveAb > 4000) {
      grovePin = (grovePin == 1) ? 2 : 1;
      groveStart();
      groveAb = millis();
    }
    if (!fixNach && fix()) fixNach = (millis() - startAb) | 1;
    if (!uhrGestellt && daten.date.isValid() && daten.time.isValid() &&
        daten.date.year() >= 2025 && fix()) uhrStellen();
  }
  bool capDa() const { return daten.passedChecksum() > 0; }
  bool wartet() const { return millis() - startAb < 4000; }

  // --- Satelliten (aus GSV und GSA) ---
  enum Sys : uint8_t { GPS_, GAL, GLO, BDS, SONST, SYS_N };
  struct Sat {
    uint8_t  sys;
    uint16_t nr;
    int16_t  hoehe, azimut;            // Grad, -1 = noch unbekannt
    uint8_t  snr;                      // Signal in dB-Hz, 0 = kein Empfang
    uint32_t ab, snrAb, genutztAb;     // genutztAb 0 = nie fuer den Standort benutzt
  };
  static const int SAT_MAX = 48;
  Sat sats[SAT_MAX];
  int satZahl = 0;
  uint32_t fixNach = 0;                // ms vom Oeffnen bis zum ersten Standort, 0 = noch keiner

  static bool frisch(const Sat &s)  { return millis() - s.ab < 6000; }
  static bool genutzt(const Sat &s) { return s.genutztAb && millis() - s.genutztAb < 6000; }
  // Alle am Himmel (auch ohne Empfang) / davon mit Signal ab mindestens "ab" dB-Hz.
  int sichtbar() const { int n = 0; for (int i = 0; i < satZahl; i++) n += frisch(sats[i]); return n; }
  int mitSignal(int ab = 1) const {
    int n = 0;
    for (int i = 0; i < satZahl; i++) n += frisch(sats[i]) && sats[i].snr >= ab;
    return n;
  }
  uint32_t sucheSek() const { return (millis() - startAb) / 1000; }
  bool fix() { return daten.location.isValid() && daten.location.age() < 5000; }

private:
  struct Leitung {                     // eine serielle Leitung mit eigenem Zeilenpuffer
    char     zeile[128];
    int      n = -1;                   // -1 = wartet auf '$'
    uint32_t gutAb = 0, fixAb = 0;     // letzte gueltige Zeile / letzte mit Standort
    bool     hatteFix = false;
  };
  Leitung cap, grove;
  Leitung *quelle = nullptr;           // diese Leitung wird gerade ausgewertet

  // Nimmt ein Zeichen an; true, wenn damit eine gueltige NMEA-Zeile fertig ist.
  bool zeichen(Leitung &l, char c) {
    if (c == '$') { l.n = 0; l.zeile[l.n++] = c; return false; }
    if (l.n < 0) return false;
    if (c != '\r' && c != '\n') {
      if (l.n >= (int)sizeof l.zeile - 1) l.n = -1;                       // zu lang: Datenmuell
      else l.zeile[l.n++] = c;
      return false;
    }
    l.zeile[l.n] = 0;
    l.n = -1;
    if (!pruefsummeOk(l.zeile)) return false;
    zeileFertig(l);
    return true;
  }

  static bool pruefsummeOk(const char *z) {
    const char *stern = strchr(z, '*');
    if (!stern || strlen(stern) != 3 || stern - z < 6) return false;
    uint8_t p = 0;
    for (const char *c = z + 1; c < stern; c++) p ^= (uint8_t)*c;
    return strtol(stern + 1, nullptr, 16) == p;
  }

  // Zeiger auf das n-te Feld (0 = Satzname).
  static const char *feld(const char *z, int n) {
    while (n > 0 && *z) if (*z++ == ',') n--;
    return z;
  }

  void zeileFertig(Leitung &l) {
    const uint32_t jetzt = millis();
    const char *art = l.zeile + 3;
    l.gutAb = jetzt;
    bool mitFix = false;
    if (!strncmp(art, "RMC,", 4)) mitFix = *feld(l.zeile, 2) == 'A';
    if (!strncmp(art, "GGA,", 4)) mitFix = *feld(l.zeile, 6) > '0';
    if (mitFix) { l.fixAb = jetzt; l.hatteFix = true; }
    // Zwei Empfaenger: beim aktuellen bleiben, solange er einen Standort hat.
    if (quelle != &l) {
      const bool stumm   = !quelle || jetzt - quelle->gutAb > 3000;
      const bool ohneFix = !quelle || !quelle->hatteFix || jetzt - quelle->fixAb > 3000;
      if (!stumm && !(mitFix && ohneFix)) return;
      quelle = &l;
      satZahl = 0;
    }
    if (!strncmp(art, "GSV,", 4)) gsvMerken(l.zeile);
    if (!strncmp(art, "GSA,", 4)) gsaMerken(l.zeile);
    for (const char *c = l.zeile; *c; c++) daten.encode(*c);
    daten.encode('\r'); daten.encode('\n');
  }

  static Sys sysVon(const char *z, int nr) {
    if (z[1] == 'G' && z[2] == 'P') return nr <= 32 ? GPS_ : SONST;       // darueber: SBAS/QZSS
    if (z[1] == 'G' && z[2] == 'A') return GAL;
    if (z[1] == 'G' && z[2] == 'L') return GLO;
    if ((z[1] == 'B' && z[2] == 'D') || (z[1] == 'G' && z[2] == 'B')) return BDS;
    return SONST;
  }

  // "$GPGSV,Saetze,Satz,Anzahl,{Nr,Hoehe,Azimut,Signal} x 1-4[,Frequenz]*xx"
  void gsvMerken(const char *z) {
    const uint32_t jetzt = millis();
    for (int i = 4; i + 2 < 20 && *feld(z, i + 2); i += 4) {
      const int nr = atoi(feld(z, i));
      if (nr <= 0) continue;
      Sat *s = satFinden(sysVon(z, nr), nr);
      if (!s) return;
      const char *h = feld(z, i + 1), *a = feld(z, i + 2), *p = feld(z, i + 3);
      s->hoehe  = isdigit(*h) ? atoi(h) : -1;
      s->azimut = isdigit(*a) ? atoi(a) : -1;
      const int snr = isdigit(*p) ? constrain(atoi(p), 0, 99) : 0;
      // Auf zwei Frequenzen gemeldet? Dann zaehlt das staerkere Signal.
      if (snr >= s->snr || jetzt - s->snrAb > 1500) { s->snr = snr; s->snrAb = jetzt; }
      s->ab = jetzt;
    }
  }

  // "$GNGSA,A,3,{12 Nummern},PDOP,HDOP,VDOP[,System]*xx" - fuer den Standort benutzt.
  void gsaMerken(const char *z) {
    Sys sys = sysVon(z, 1);
    const int id = atoi(feld(z, 18));  // 1 GPS, 2 GLONASS, 3 Galileo, 4 BeiDou
    if (id >= 1 && id <= 4) { static const Sys S[] = { GPS_, GLO, GAL, BDS }; sys = S[id - 1]; }
    if (sys == SONST) return;          // System unklar: lieber nichts markieren
    for (int i = 3; i < 15; i++) {
      const int nr = atoi(feld(z, i));
      for (int k = 0; nr > 0 && k < satZahl; k++)
        if (sats[k].sys == sys && sats[k].nr == nr) sats[k].genutztAb = millis();
    }
  }

  Sat *satFinden(Sys sys, int nr) {    // vorhandenen suchen, sonst freien oder veralteten Platz
    Sat *frei = nullptr;
    for (int i = 0; i < satZahl; i++) {
      if (sats[i].sys == sys && sats[i].nr == nr) return &sats[i];
      if (!frisch(sats[i])) frei = &sats[i];
    }
    if (!frei && satZahl < SAT_MAX) frei = &sats[satZahl++];
    if (frei) { *frei = Sat(); frei->sys = sys; frei->nr = nr; }
    return frei;
  }

  uint32_t startAb = 0;
  bool uhrGestellt = false;
  int grovePin = 1;                    // aktuell getesteter Grove-Datenpin (G1/G2)
  bool groveGesehen = false;           // schon Daten von der Grove-Unit empfangen?
  uint32_t groveAb = 0;                // seit wann auf diesem Pin ohne Daten

  void groveStart() {
    Serial2.end();
    Serial2.setRxBufferSize(2048);
    Serial2.begin(115200, SERIAL_8N1, grovePin, -1);
  }

  // Stellt die Systemuhr (UTC). Tage seit 1970 nach der ueblichen Formel.
  void uhrStellen() {
    int y = daten.date.year();
    const int m = daten.date.month(), d = daten.date.day();
    y -= m <= 2;
    const int aera = y / 400;
    const int jahr = y - aera * 400;
    const int tag = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const long tage = aera * 146097L + jahr * 365 + jahr / 4 - jahr / 100 + tag - 719468L;
    timeval t = { (time_t)(tage * 86400L + daten.time.hour() * 3600L +
                           daten.time.minute() * 60L + daten.time.second()), 0 };
    settimeofday(&t, nullptr);
    uhrGestellt = true;
  }
};
