// =====================================================================
//  mitschnitt.h - macht aus der gezeichneten Seite eine Liste fuer den
//  Zweitbildschirm
//  Menues uebergeben ihre Zeilen direkt (liste()/kachelListe()), auf allen
//  anderen Seiten werden die Textausgaben (text.h) mitgelesen und nach ihrer
//  Hoehe zu Zeilen geordnet. So braucht keine Seite eigenen Code.
//  Geheimes (Kennwoerter, Schluessel, Card Check) wird nie mitgelesen:
//  main.cpp ruft dafuer geheim() statt mitlesen auf.
// =====================================================================
#pragma once
#include <M5GFX.h>
#include "text.h"
#include "zweitschirm.h"

class Mitschnitt {
public:
  static const uint32_t TAKT = 150;          // ms, haeufiger wird nicht mitgelesen
  bool nachholen = false;                    // eine Zeichnung wurde uebersprungen
  uint32_t zuletzt = 0;

  // Zuletzt gezeichnetes Menue, auch wenn es nicht mitgelesen wurde (fuer das Antippen am Display).
  int  menueN = 0, menueWahl = -1;           // menueN 0 = die Seite hat kein Menue
  int  ausschnittAb = 0;                     // erste Zeile, die das Display hat
  uint16_t menuePruef = 0;                   // k_pruef() vom Text der gewaehlten Zeile

  // Vor dem Zeichnen der Seite.
  void beginn(ZweitSchirm &ziel, M5Canvas *bild, int kopf, int hoehe, uint16_t wahlFarbe, bool jetzt) {
    selbst = this;
    z = &ziel; c = bild; kopfH = kopf; H = hoehe; gewaehlt = wahlFarbe;
    menueN = 0; menueWahl = -1;
    n = 0; hatListe = nurGrafik = false; titel_[0] = fuss[0] = 0;
    laeuft = jetzt && millis() - zuletzt >= TAKT;
    if (jetzt && !laeuft) nachholen = true;
    if (!laeuft) return;
    if (!teil) teil = (Teil *)malloc(sizeof(Teil) * TEILE);
    if (!teil) { laeuft = false; return; }
    memset(&g, 0, sizeof g); g.betont = 255;
    nachholen = false;
    zuletzt = millis();
    textMitleser = mitlesen;
  }
  bool aktiv() const { return laeuft && !hatListe; }
  bool listeDa() const { return laeuft && hatListe; }     // Menue wurde gerade uebernommen
  void titel(const char *t) { if (laeuft) ZweitSchirm::kopie(titel_, sizeof titel_, t); }

  // Grafik der Seite in Werten (KB_... in krdp.h). Rueckgabe nullptr: gerade nicht noetig.
  // ohneText = die Beschriftung gehoert zur Grafik und wird nicht als Text gelesen.
  k_grafik_t *grafik(uint8_t art, bool ohneText = false) {
    if (!laeuft) return nullptr;
    g.art = art; nurGrafik = ohneText;
    return &g;
  }

  void wahlFarbe(uint16_t f) { gewaehlt = f; }      // Schriftfarbe der gewaehlten Zeile auf dieser Seite
  // Ein Menue uebergibt seine Zeilen. Mehr als ZEILEN: Ausschnitt um die Auswahl.
  void liste(int anzahl, int wahl, const char *(*name)(int), String (*wert)(int), int (*status)(int)) {
    if (selbst && z && wahl >= 0 && wahl < anzahl) {
      char t[sizeof(k_zeile_t::text)];
      ZweitSchirm::kopie(t, sizeof t, name(wahl));
      menueN = anzahl; menueWahl = wahl; menuePruef = k_pruef(t);
    }
    if (!aktiv()) return;
    hatListe = true;
    int ab = 0;
    if (anzahl > ZweitSchirm::ZEILEN) {
      ab = constrain(wahl / 16 * 16 - 8, 0, anzahl - ZweitSchirm::ZEILEN);
      const size_t l = strlen(titel_);
      char t[sizeof titel_];
      snprintf(t, sizeof t, "%.*s (%d)", (int)min(l, (size_t)28), titel_, anzahl);
      ZweitSchirm::kopie(titel_, sizeof titel_, t);
    }
    z->listeBeginn(titel_);
    ausschnittAb = ab;
    listeN = min(anzahl, ZweitSchirm::ZEILEN + 0); listeWahl = wahl - ab;
    for (int i = 0; i < listeN; i++) {
      const String v = wert ? wert(ab + i) : String();
      const int st = status ? status(ab + i) : (v == "An" || v == "On") ? 1 : (v == "Aus" || v == "Off") ? 0 : -1;
      z->zeile(i, (st == 1 ? 1 : st == 0 ? 2 : 0) | (wahl >= 0 ? KZ_TIPPBAR : 0), v.c_str(), name(ab + i));
    }
  }

  // Nach dem Zeichnen der Seite.
  void ende() {
    textMitleser = nullptr;
    if (!laeuft) return;
    laeuft = false;
    if (hatListe) { z->grafik(g); z->listeEnde(listeN, listeWahl, fuss); return; }
    // nach Hoehe, dann von links nach rechts ordnen
    for (int i = 1; i < n; i++) {
      const Teil t = teil[i];
      int k = i;
      while (k > 0 && (teil[k - 1].y > t.y + 3 || (abs(teil[k - 1].y - t.y) <= 3 && teil[k - 1].x > t.x))) { teil[k] = teil[k - 1]; k--; }
      teil[k] = t;
    }
    bool wahlDa = false;
    for (int i = 0; i < n; i++) wahlDa |= teil[i].wahl;
    z->listeBeginn(titel_);
    int nr = 0, wahl = -1;
    for (int i = 0; i < n;) {
      char zeile[100] = "";
      bool w = false;
      const int y = teil[i].y;
      for (; i < n && abs(teil[i].y - y) <= 3; i++) {
        if (zeile[0]) anhaengen(zeile, sizeof zeile, "  ");
        anhaengen(zeile, sizeof zeile, teil[i].s);
        w |= teil[i].wahl;
      }
      if (strlen(zeile) < 2) continue;                       // einzelne Buchstaben (Achsen, N/O/S/W)
      if (w) wahl = nr;
      z->zeile(nr++, wahlDa ? 0 : 3, "", zeile);             // 3 = Text ohne Kachel
    }
    z->grafik(g);
    z->listeEnde(nr, wahl, fuss);
  }

  // Seite mit geheimem Inhalt: nur ein Hinweis geht raus.
  void geheim(ZweitSchirm &ziel, const char *titel, const char *text) {
    ziel.listeBeginn(titel);
    ziel.zeile(0, 3, "", text);
    k_grafik_t leer = {};
    ziel.grafik(leer);
    ziel.listeEnde(1, -1, "");
  }
  void aufraeumen() { free(teil); teil = nullptr; laeuft = false; nachholen = false; textMitleser = nullptr; }

private:
  static const int TEILE = 20;
  struct Teil { int16_t x, y; bool wahl; char s[100]; };
  Teil *teil = nullptr;
  ZweitSchirm *z = nullptr;
  M5Canvas *c = nullptr;
  int n = 0, kopfH = 26, H = 135, listeN = 0, listeWahl = 0;
  uint16_t gewaehlt = 0;
  k_grafik_t g = {};
  bool laeuft = false, hatListe = false, nurGrafik = false;
  char titel_[40] = "", fuss[100] = "";
  static Mitschnitt *selbst;

  static void anhaengen(char *ziel, size_t platz, const char *s) {
    const size_t l = strlen(ziel);
    ZweitSchirm::kopie(ziel + l, platz - l, s);
  }
  static void mitlesen(M5Canvas &wo, const char *s, int x, int y, uint16_t farbe) { selbst->text(wo, s, x, y, farbe); }
  void text(M5Canvas &wo, const char *s, int x, int y, uint16_t farbe) {
    if (!laeuft || &wo != c || y <= kopfH || !s) return;
    while (*s == ' ') s++;
    if (!*s) return;
    if (y >= H - 7) {                                        // Fusszeile
      if (fuss[0]) anhaengen(fuss, sizeof fuss, "   ");
      anhaengen(fuss, sizeof fuss, s);
      return;
    }
    if (hatListe || nurGrafik || n >= TEILE) return;
    for (int i = 0; i < n; i++)                              // Lauftext und Fettdruck geben dasselbe mehrfach aus
      if (abs(teil[i].y - y) <= 2 && !strncmp(teil[i].s, s, sizeof teil[i].s - 1)) return;
    Teil &t = teil[n++];
    t.x = x; t.y = y; t.wahl = farbe == gewaehlt;
    ZweitSchirm::kopie(t.s, sizeof t.s, s);
  }
};
Mitschnitt *Mitschnitt::selbst = nullptr;
