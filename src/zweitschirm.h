// =====================================================================
//  zweitschirm.h - kabelloser Zweitbildschirm (KrümelOS-Display) per ESP-NOW
//  Hier werden nur Werte verschickt, gezeichnet wird auf dem Display.
//  Zwei Wege: per Funk (ESP-NOW) oder per Kabel am Grove-Anschluss (kabel.h). Mit Kabel
//  bleibt das Funkteil unberuehrt, es gibt weder Kopplung noch Stromspar-Pausen.
//  Kopplung und Verschluesselung: krdp.h/krdp.c (dieselben Dateien wie im
//  Display-Projekt, dort beschrieben).
//
//  Laeuft im Hintergrund weiter, wenn man die Seite verlaesst. Braucht ein
//  anderer Teil das Funkteil (WLAN-Suche, Bluetooth, ESP-NOW-Chat, Hotspot,
//  Deauth-Waechter), pausiert er (funkwechsel.h) und verbindet sich danach neu.
//
//  Je Durchlauf geht hoechstens ein Paket raus, das naechste erst nach der
//  Empfangsbestaetigung. Verlorene Pakete werden unveraendert wiederholt; die
//  Zaehlernummer im Paket sorgt dafuer, dass nichts doppelt gilt.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include <esp_random.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <string.h>
#include "krdp.h"
#include "kabel.h"
#include "funkwechsel.h"

class ZweitSchirm {
public:
  enum Lage : uint8_t { AUS, PAUSE, KEIN_RAM, SUCHT, GEFUNDEN, KOPPELT, CODE, WARTET, DA, SPART };
  static const uint32_t RUHE_MS = 15000;     // so lange nichts Neues: Funk schlafen legen
  static const uint8_t  KANAL   = 1;         // ohne WLAN-Verbindung; sonst gilt der Kanal des Routers
  // WLAN + eigene Tabellen brauchen rund 50 KB, danach soll noch Luft fuer die anderen Teile bleiben.
  static const uint32_t RAM_MIN = 72000;     // so viel muss vor dem Einschalten des WLANs frei sein
  static const uint32_t RAM_NOT = 14000;     // darunter schaltet sich der Zweitbildschirm von selbst ab
  static const int      ZEILEN  = K_AUSSCHNITT;      // laengere Listen: Ausschnitt um die Auswahl
  static const int      CHAT_N  = 20;

  bool     an = false;                       // vom Nutzer eingeschaltet
  bool     kabel = false;                    // Verbindung per Kabel statt Funk; nur aendern, waehrend an == false
  bool     displayBelegt() const { return belegtAb && millis() - belegtAb < 15000; }   // Display ist noch mit etwas anderem gekoppelt
  bool     displayNeu = false;               // gekoppelt, aber das Display meldet sich als ungekoppelt
  bool     wach = false;                     // nicht schlafen (Seite "Zweitbildschirm" ist offen)
  bool     gpsSchnell = false;               // Kompass/Ziel: 5x statt 1x je Sekunde
  uint8_t  seite = KS_LISTE;                 // Seite, die der Cardputer zeigt (KS_...)
  // Liefert Absender und Text einer Chatzeile; Rest fuellt der Zweitbildschirm.
  bool   (*chatHolen)(uint32_t nr, k_chat_t *c) = nullptr;

  Lage lage() const {
    if (!an) return AUS;
    if (schlaeft) return k.verbunden ? SPART : k.gekoppelt ? WARTET : SUCHT;
    if (!laeuft) return ramFehlt ? KEIN_RAM : PAUSE;
    if (k.verbunden) return DA;
    if (kabel) return WARTET;
    if (k.code_da) return CODE;
    if (koppelAb) return KOPPELT;
    if (k.gekoppelt) return WARTET;
    return gefundenAb && millis() - gefundenAb < 15000 ? GEFUNDEN : SUCHT;
  }
  static uint32_t ramNoetig(bool kabel) { return kabel ? RAM_NOT + 10000 : RAM_MIN; }
  bool     verbunden() const { return an && k.verbunden; }
  uint32_t code() const { return k.code; }
  const char *partner() const { return k.partner_name; }
  // Seite, die das Display gerade zeigt
  uint8_t  gezeigt() const { return wunsch == 255 ? seite : wunsch; }

  bool einschalten() {
    if (an) return true;
    uint8_t s[32];
    Preferences p;                           // eigener Bereich: der Schluessel kommt nie in die SD-Sicherung
    p.begin("krdp", false);
    const bool da = p.getBytesLength("schluessel") == 32 && p.getBytes("schluessel", s, 32) == 32;
    p.end();
    krdp_start(&k, KRDP_CARDPUTER, "Cardputer", da ? s : nullptr, zufall);
    memset(s, 0, sizeof s);
    koppelAb = gefundenAb = belegtAb = 0; koppelWunsch = displayNeu = ramFehlt = false;
    warVerbunden = false; wunsch = 255; pn = 0;
    tippDa = tippFertig = tippOkNeu = false;
    versuchAb = millis() - 1000;
    ohneAb = aktivAb = millis(); zyklus = 0;
    an = true;
    groveBelegt = kabel;
    return true;
  }
  void ausschalten() {
    if (!an) return;
    pauseMelden(KW_AUS);
    stoppen(true);
    krdp_trennen(&k);
    an = ramFehlt = groveBelegt = false;
  }

  void koppeln() { if (!k.gekoppelt && !k.code_da) { koppelWunsch = true; koppelAb = millis(); koppelN = 0; } }
  void codeOk() {
    if (!k.code_da) return;
    krdp_bestaetigen(&k);
    Preferences p; p.begin("krdp", false); p.putBytes("schluessel", k.schluessel, 32); p.end();
    koppelAb = 0; gefundenAb = 0; displayNeu = false;
  }
  void codeNein() { krdp_abbrechen(&k); koppelAb = 0; koppelWunsch = false; gefundenAb = 0; }
  void vergessen() {
    krdp_vergessen(&k);
    Preferences p; p.begin("krdp", false); p.remove("schluessel"); p.end();
    displayNeu = false; gefundenAb = 0; pn = 0;
  }

  // Dem Display noch schnell sagen, warum gleich Ruhe ist. Wartet hoechstens rund 40 ms.
  bool pauseMelden(uint8_t grund) {
    if (!laeuft || !k.verbunden) return false;
    uint8_t p[KRDP_MAX];
    const int n = packen(KP_PAUSE, &grund, 1, p);
    pn = 0;                                  // Offenes verfaellt, nach der Pause kommt alles neu
    for (int v = 0; v < 2 && n; v++) {
      if (!funken(k.partner, p, n)) break;
      for (int i = 0; i < 20 && cbStand == CB_OFFEN; i++) { delay(1); if (kabel) kabelEmpfangen(); }
      if (cbStand == CB_OK) return true;
    }
    return false;
  }

  // Taste gedrueckt oder neuer Inhalt: Funk (wieder) anlassen.
  void aktivitaet() { aktivAb = millis(); geweckt = true; }

  // Funkteil abgeben (siehe funkwechsel.h). Die Verbindung selbst bleibt gueltig.
  // wlanAus = true gibt auch allen Speicher zurueck; danach wird alles neu gesendet.
  void stoppen(bool wlanAus) {
    if (kabel) {
      if (laeuft) { Serial2.end(); laeuft = false; cbStand = CB_FEHLER; versuchAb = millis(); }
      free(w); w = nullptr; pn = 0; warVerbunden = false;
      krdp_trennen(&k);
      return;
    }
    if (laeuft) { abmelden(); versuchAb = millis(); }
    if (schlaeft) { esp_wifi_start(); schlaeft = false; }                // die anderen erwarten ein laufendes WLAN
    if (wlanAus && wlanVonUns) WiFi.mode(WIFI_OFF);
    wlanVonUns = false;
    if (wlanAus) {
      free(w); w = nullptr; pn = 0; warVerbunden = false;
      if (s_q) { vQueueDelete(s_q); s_q = nullptr; }
    }
  }

  // Andere Teile gehen vor: Speicher abgeben, das Display erfaehrt den Grund. Neuer Versuch nach
  // 10 s, sobald genug frei ist. false = der Funk hatte nichts belegt.
  bool ramAbgeben() {
    if (kabel || (!laeuft && !schlaeft)) return false;
    if (schlaeft) starten(false);                                        // sonst hoert das Display es nicht
    ramPause();
    return true;
  }

  // ---------- Bedienung vom Display (Antippen) ----------
  // true: ein neuer Befehl liegt vor. Danach genau einmal tippAntwort() aufrufen.
  bool tippHolen(k_tipp_t &t) {
    if (!tippDa) return false;
    tippDa = false; t = tipp;
    return true;
  }
  void tippAntwort(uint8_t ergebnis) {
    tippErg = ergebnis; tippFertig = tippOkNeu = true;
    if (ergebnis != KTE_OK && w) w->listeNeu = true;                     // Auswahl am Display wieder richtigstellen
  }
  uint8_t listenStand() const { return w ? w->liste.stand : 0; }

  // Im Hauptablauf aufrufen. frei = kein anderer Teil braucht gerade das Funkteil.
  // Rueckgabe true: neu zeichnen (Zustand geaendert oder frisch verbunden).
  bool takt(bool frei, bool wlanVerbunden) {
    if (!an) return false;
    if (kabel) frei = true;
    if (!frei) { if (laeuft || schlaeft) { pauseMelden(KW_FUNK); stoppen(false); } }
    else if (schlaeft) { if (wlanVerbunden || weckGrund()) starten(wlanVerbunden); }
    else if (!laeuft && (int32_t)(millis() - versuchAb) >= 1000) starten(wlanVerbunden);
    if (laeuft && ESP.getFreeHeap() < RAM_NOT) {           // andere Teile gehen vor
      Serial.printf("[ZWEIT] RAM knapp (%u), Pause\n", (unsigned)ESP.getFreeHeap());
      ramPause();
    }
    if (laeuft) {
      if (kabel) kabelTakt(); else empfangen();
      if (k.code_da && millis() - codeAb > 60000) codeNein();            // niemand hat bestaetigt
      if (koppelAb && !k.code_da) koppelTakt();
    }
    if (k.verbunden) ohneAb = millis();
    if (k.verbunden && !schlaeft && millis() - gehoertAb > KRDP_STILLE_MS) { krdp_trennen(&k); pn = 0; }
    const bool frisch = w && k.verbunden && !warVerbunden;
    warVerbunden = w && k.verbunden;
    if (frisch) allesNeu();
    if (laeuft) senden();
    if (laeuft && !kabel && !wach && !wlanVerbunden && schlafReif()) schlafen();
    const Lage l = lage();
    const bool neu = frisch || l != lageVorher || displayNeu != neuVorher;
    lageVorher = l; neuVorher = displayNeu;
    return neu;
  }

  // ---------- Werte (vom Hauptprogramm) ----------
  void akkuZeit(int akku, bool uhr, uint32_t ortszeit, bool englisch) {
    if (!w) return;
    w->lebt = { (int8_t)akku, (uint8_t)((uhr ? KL_UHR : 0) | KL_TIPPEN), (uint8_t)englisch, seite, ortszeit };
  }
  // spruchNr aendert sich mit jedem neuen Spruch
  void kruemel(int level, int exp, int satt, int laune, bool schlaeft, const char *spruch, uint32_t spruchNr) {
    if (!w) return;
    k_kruemel_t n = {};
    n.level = level; n.exp = exp; n.satt = satt; n.laune = laune; n.schlaeft = schlaeft;
    if (memcmp(&n, &w->kruemel, KRUEMEL_FEST)) { memcpy(&w->kruemel, &n, KRUEMEL_FEST); w->kruemelNeu = true; }
    if (spruchNr != w->spruchNr) {
      w->spruchNr = spruchNr;
      if (spruch && *spruch) { kopie(w->kruemel.spruch, sizeof w->kruemel.spruch, spruch); w->kruemelNeu = true; }
    }
  }
  bool willGps()   const { return w && k.verbunden && gezeigt() == KS_GPS   && millis() - gpsAb >= (gpsSchnell ? 200 : 1000); }
  bool willSats()  const { return millis() - satsAb >= 1000; }
  bool willPegel() const { return w && k.verbunden && gezeigt() == KS_PEGEL && millis() - pegelAb >= 150; }
  k_sat_t *satPlatz() { return w->sat; }     // K_SATS_MAX Eintraege, vor gps() fuellen
  void gps(const k_gps_t &g, int sats) {     // sats < 0: Satelliten unveraendert
    w->gps = g; w->gpsNeu = true; gpsAb = millis();
    if (g.merker & KG_EMPFAENGER) aktivitaet();
    if (sats >= 0) { w->satN = sats; w->satAb = 0; w->satNeu = true; satsAb = millis(); }
  }
  // Titel und Tastenhilfe fuer Seiten, die das Display selbst gestaltet
  void hinweis(const char *titel, const char *fuss) {
    if (!w) return;
    k_hinweis_t h;
    kopie(h.titel, sizeof h.titel, titel); kopie(h.fuss, sizeof h.fuss, fuss);
    if (memcmp(&h, &w->hinweis, sizeof h)) { w->hinweis = h; w->hinweisNeu = true; }
  }
  // Hauptmenue: Aussehen zur aktuellen Liste (nach listeBeginn)
  void menue(k_menue_t &m) {
    if (!w) return;
    m.stand = w->liste.stand;
    if (!memcmp(&m, &w->menue, sizeof m)) return;
    if (m.stand != w->menue.stand) w->figurNeu = true;
    w->menue = m; w->menueNeu = true; listeAktiv();
  }
  // Musikplayer zur Titelliste (nach listeBeginn). Die Zeit laeuft am Display von selbst weiter,
  // gesendet wird nur bei Aenderungen - so kann der Funk waehrend der Musik schlafen.
  void musik(k_musik_t &m) {
    if (!w) return;
    m.stand = w->liste.stand;
    const k_musik_t &a = w->musik;
    const uint32_t soll = musikPos();
    const auto fern = [](uint32_t x, uint32_t y, uint32_t max) { return (x > y ? x - y : y - x) > max; };
    if (m.stand != a.stand || m.zustand != a.zustand || m.laut != a.laut || m.zeile != a.zeile || strcmp(m.titel, a.titel)
        || fern(m.pos_ms, soll, 1500) || !m.dauer_ms != !a.dauer_ms || fern(m.dauer_ms, a.dauer_ms, 2000 + a.dauer_ms / 25)) {
      w->musik = m; musikStand = millis(); w->musikNeu = true; listeAktiv();
    }
  }
  // Kruemel im Hauptmenue. Gesendet wird nur, wenn er etwas Neues tut (dafuer wacht der Funk
  // auch kurz auf), waehrend des Laufens ausserdem jede Sekunde sein Ort.
  void figur(const k_figur_t &f) {
    if (!w) return;
    const k_figur_t &a = w->figur;
    const bool neu = f.da != a.da || strcmp(f.spruch, a.spruch)
                  || (f.da && (f.art != a.art || f.rechts != a.rechts || (f.art != 5 && f.x != a.x)));
    w->figur = f; figurStand = millis();
    if (neu) w->figurNeu = figurWeck = true;
  }
  // Grafik zur aktuellen Liste (nach listeBeginn)
  void grafik(k_grafik_t &g) {
    if (!w) return;
    g.stand = w->liste.stand;
    if (memcmp(&g, &w->grafik, sizeof g)) { w->grafik = g; w->grafikNeu = true; listeAktiv(); }
  }
  void pegel(const k_pegel_t &p) { w->pegel = p; w->pegelNeu = true; pegelAb = millis(); aktivitaet(); }

  // Chatverlauf: Zeilen erste .. erste+n-1 (laufende Nummern ab 1)
  void chat(const char *titel, uint32_t erste, int n, const uint8_t *status, int minute, int dbm) {
    if (!w) return;
    if (n > CHAT_N) { erste += n - CHAT_N; status += n - CHAT_N; n = CHAT_N; }
    if (!n && w->chatN) { memset(w->chat, 0, sizeof w->chat); w->chatLeeren = true; }
    w->chatN = n; w->chatErste = erste;
    for (int i = 0; i < n; i++) {
      ChatPlatz &c = w->chat[(erste + i) % CHAT_N];
      if (c.nr != erste + i) {
        c = { erste + i, (int16_t)(w->chatGesehen ? minute : -1), (int16_t)(w->chatGesehen && i == n - 1 ? dbm : 0), status[i], true };
        aktivitaet();
      } else if (c.status != status[i]) { c.status = status[i]; c.offen = true; aktivitaet(); }
    }
    w->chatGesehen = true;                   // was vorher schon da war, hat keine Uhrzeit
    k_chatkopf_t h = {};
    h.an = 1; kopie(h.titel, sizeof h.titel, titel);
    if (memcmp(&h, &w->chatkopf, sizeof h)) { w->chatkopf = h; w->chatkopfNeu = true; }
  }

  // Liste oder Textseite: erst listeBeginn, dann jede Zeile, dann listeEnde.
  void listeBeginn(const char *titel) {
    if (!w) return;
    char t[sizeof w->liste.titel];
    kopie(t, sizeof t, titel);
    if (strcmp(t, w->liste.titel) || !w->liste.stand) {                  // neue Seite: Display leert die Zeilen
      strcpy(w->liste.titel, t);
      if (!++stand) stand = 1;                                           // laeuft auch nach einer Pause weiter
      w->liste.stand = stand;
      memset(w->zeile, 0, sizeof w->zeile);
      memset(w->zeileNeu, 0, sizeof w->zeileNeu);
      w->listeNeu = true; listeAktiv();
    }
  }
  void zeile(int nr, uint8_t art, const char *wert, const char *text) {
    if (!w || nr < 0 || nr >= ZEILEN) return;
    Zeile z = {};
    z.art = art; kopie(z.wert, sizeof z.wert, wert); kopie(z.text, sizeof z.text, text);
    if (memcmp(&z, &w->zeile[nr], sizeof z)) { w->zeile[nr] = z; w->zeileNeu[nr] = true; listeAktiv(); }
  }
  void listeEnde(int anzahl, int wahl, const char *fuss) {
    if (!w) return;
    char f[sizeof w->liste.fuss] = "";
    kopie(f, sizeof f, fuss);
    anzahl = constrain(anzahl, 0, ZEILEN);
    const uint8_t wa = wahl >= 0 && wahl < anzahl ? wahl : 255;
    if (anzahl != w->liste.anzahl || wa != w->liste.wahl || strcmp(f, w->liste.fuss)) {
      w->liste.anzahl = anzahl; w->liste.wahl = wa; strcpy(w->liste.fuss, f);
      w->listeNeu = true; listeAktiv();
    }
  }

  // Kopiert UTF-8-Text und schneidet nie mitten in einem Umlaut ab.
  static void kopie(char *ziel, size_t platz, const char *s) {
    size_t n = s ? strlen(s) : 0;
    if (n >= platz) { n = platz - 1; while (n && ((uint8_t)s[n] & 0xC0) == 0x80) n--; }
    if (n) memcpy(ziel, s, n);
    memset(ziel + n, 0, platz - n);
  }

private:
  static const size_t KRUEMEL_FEST = offsetof(k_kruemel_t, spruch);
  struct ChatPlatz { uint32_t nr; int16_t minute, dbm; uint8_t status; bool offen; };
  struct Zeile { uint8_t art; char wert[32]; char text[100]; };
  struct Werte {                             // nur belegt, solange eingeschaltet (rund 6 KB)
    k_lebt_t     lebt;
    k_kruemel_t  kruemel;   bool kruemelNeu; uint32_t spruchNr;
    k_gps_t      gps;       bool gpsNeu;
    k_sat_t      sat[K_SATS_MAX]; int satN, satAb; bool satNeu;
    k_pegel_t    pegel;     bool pegelNeu;
    k_chatkopf_t chatkopf;  bool chatkopfNeu;
    ChatPlatz    chat[CHAT_N]; uint32_t chatErste; int chatN; bool chatLeeren, chatGesehen;
    k_hinweis_t  hinweis;   bool hinweisNeu;
    k_grafik_t   grafik;    bool grafikNeu;
    k_menue_t    menue;     bool menueNeu;
    k_figur_t    figur;     bool figurNeu;
    k_musik_t    musik;     bool musikNeu;
    k_liste_t    liste;     bool listeNeu;
    Zeile        zeile[ZEILEN];
    bool         zeileNeu[ZEILEN];
  };
  struct Paket { uint8_t mac[6]; uint8_t n; uint8_t d[KRDP_MAX]; };
  enum : uint8_t { CB_OFFEN, CB_OK, CB_FEHLER };

  krdp_t   k = {};
  Werte   *w = nullptr;
  bool     schlaeft = false, geweckt = false, kurzWach = false, gehoert = false, leer = false, figurWeck = false;
  uint32_t musikStand = 0;
  uint32_t musikPos() const { return w->musik.pos_ms + (w->musik.zustand == MZ_SPIELT ? millis() - musikStand : 0); }
  uint32_t figurAb = 0, figurStand = 0, aktivAb = 0, ohneAb = 0, wachAb = 0, schlafAb = 0;
  uint8_t  zyklus = 0;
  k_tipp_t tipp = {};                        // letzter Befehl vom Display
  bool     tippDa = false, tippFertig = false, tippOkNeu = false;
  uint8_t  tippErg = 0;
  bool     laeuft = false, wlanVonUns = false, ramFehlt = false, warVerbunden = false;
  bool     koppelWunsch = false, peerDa = false, neuVorher = false;
  Lage     lageVorher = AUS;
  uint8_t  wunsch = 255, peer[6] = {0};
  uint32_t belegtAb = 0, versuchAb = 0, gehoertAb = 0, gefundenAb = 0, codeAb = 0;
  uint32_t koppelAb = 0, koppelSend = 0;
  uint32_t lebtAb = 0, gpsAb = 0, satsAb = 0, pegelAb = 0, listeAb = 0;
  uint8_t  seiteGesendet = 255, stand = 0;
  uint8_t  koppelPaket[KRDP_KOPF + 48], koppelMac[6];
  int      koppelN = 0;
  uint8_t  paket[KRDP_MAX];                  // unbestaetigtes Paket
  int      pn = 0;
  uint32_t sendAb = 0;

  static QueueHandle_t s_q;
  static volatile uint8_t cbStand;

  static void zufall(void *p, size_t n) { esp_fill_random(p, n); }

  // --- laufen im WLAN-Ablauf: nur kopieren ---
  static void cbEmpfang(const uint8_t *mac, const uint8_t *d, int n) {
    if (n < KRDP_KOPF || n > KRDP_MAX || memcmp(d, "KRDP", 4)) return;
    Paket p;
    memcpy(p.mac, mac, 6); p.n = n; memcpy(p.d, d, n);
    xQueueSend(s_q, &p, 0);
  }
  static void cbGesendet(const uint8_t *, esp_now_send_status_t s) { cbStand = s == ESP_NOW_SEND_SUCCESS ? CB_OK : CB_FEHLER; }

  void ramPause() { pauseMelden(KW_RAM); stoppen(true); ramFehlt = true; versuchAb = millis() + 9000; }

  // --- Stromsparen ---
  // Verbunden, aber nichts Neues: WLAN aus, anfangs alle KRDP_NICKERCHEN_MS, spaeter alle KRDP_SCHLAF_MS kurz melden. Das Display weiss
  // Bescheid und wartet. Ohne Display: nach einer Minute nur noch ab und zu kurz suchen.
  void listeAktiv() { if (gezeigt() == KS_LISTE) aktivitaet(); }
  bool schlafReif() const {
    const uint32_t t = millis();
    if (k.code_da || koppelAb) return false;
    if (k.verbunden)
      return leer && !pn && t - aktivAb >= RUHE_MS && (kurzWach ? gehoert && t - wachAb >= 150 : t - wachAb >= 3000);
    if (!k.gekoppelt) return true;                                       // gekoppelt wird nur auf der eigenen Seite
    return t - ohneAb >= 60000 && t - wachAb >= (zyklus % 4 == 3 ? 12000 : 3000);
  }
  bool weckGrund() const {
    const uint32_t t = millis();
    if (wach) return true;
    if (k.verbunden) return geweckt || (figurWeck && gezeigt() == KS_LISTE) || t - schlafAb >= (t - aktivAb < 600000 ? KRDP_NICKERCHEN_MS : KRDP_SCHLAF_MS);
    return k.gekoppelt && t - schlafAb >= (t - ohneAb >= 600000 ? 30000 : 12000);
  }
  void schlafen() {
    if (k.verbunden && !pauseMelden(KW_SPAREN)) { wachAb = millis(); return; }   // nicht angekommen: spaeter
    abmelden();
    esp_wifi_stop();                         // Treiber bleibt geladen, das Aufwachen geht dadurch schnell
    schlaeft = true; geweckt = figurWeck = false; schlafAb = millis();
  }
  void abmelden() {
    esp_now_unregister_recv_cb();
    esp_now_unregister_send_cb();
    esp_now_deinit();
    laeuft = peerDa = false;
    cbStand = CB_FEHLER;                     // ein offenes Paket spaeter noch einmal senden
  }

  // --- Kabel ---
  kabel_t  kab = {};
  uint8_t  kabNr = 0, displayId = 0;
  uint32_t halloAb = 0;
  void kabelStarten() {
    if (ESP.getFreeHeap() < ramNoetig(true)) { ramFehlt = true; return; }
    if (!w) w = (Werte *)calloc(1, sizeof(Werte));
    if (!w) { ramFehlt = true; return; }
    Serial2.end();
    Serial2.setRxBufferSize(512);
    Serial2.setTxBufferSize(512);                                        // sonst wartet der Hauptablauf aufs Senden
    Serial2.begin(KABEL_BAUD, SERIAL_8N1, 1, 2);                         // G1 empfaengt, G2 sendet
    kab.schritt = 0; displayId = 0;
    pn = 0; cbStand = CB_FEHLER;
    kurzWach = false; laeuft = true;
    halloAb = millis() - 1000;
  }
  void kabelTakt() {
    kabelEmpfangen();
    if (k.verbunden || millis() - halloAb < 500) return;
    halloAb = millis();
    uint8_t p[KABEL_MAX];
    Serial2.write(p, kabel_packen(KK_HALLO, 0, nullptr, 0, p));
  }
  void kabelEmpfangen() {
    for (int i = Serial2.available(); i > 0; i--) {
      if (!kabel_byte(&kab, Serial2.read())) continue;
      if (kab.typ == KK_OK) { if (kab.nr == kabNr) cbStand = CB_OK; }
      else if (kab.typ == KP_LEBT && kab.n >= 2) {
        gehoertAb = millis();
        if (kab.nutz[1] != displayId) { displayId = kab.nutz[1]; warVerbunden = false; }   // neu gestartet: alles noch einmal
        k.verbunden = true;
        wunschSetzen(kab.nutz[0]);
      }
      else if (kab.typ == KP_TIPP && k.verbunden) tippEmpfangen(kab.nutz, kab.n);
    }
  }
  void tippEmpfangen(const uint8_t *d, int n) {
    k_tipp_t t;
    if (n < (int)sizeof t) return;
    memcpy(&t, d, sizeof t);
    aktivitaet(); kurzWach = false;
    if (tippGesehen && t.nr == tipp.nr) { if (tippFertig) tippOkNeu = true; return; }    // Wiederholung: nur noch einmal antworten
    tipp = t; tippGesehen = tippDa = true; tippFertig = tippOkNeu = false;
  }
  bool     tippGesehen = false;
  int packen(uint8_t typ, const void *d, int n, uint8_t *aus) {
    return kabel ? kabel_packen(typ, ++kabNr, d, n, aus) : krdp_packen(&k, typ, d, n, aus);
  }
  void wunschSetzen(uint8_t s) {
    const uint8_t neu = s < KS_ANZAHL ? s : 255;
    if (neu != wunsch) { wunsch = neu; gpsAb = satsAb = pegelAb = millis() - 1000; }   // neue Seite gleich bedienen
  }

  void starten(bool wlanVerbunden) {
    versuchAb = millis();
    ramFehlt = false;
    if (kabel) { kabelStarten(); return; }
    const bool ausSchlaf = schlaeft;
    if (ausSchlaf) {
      if (esp_wifi_start() != ESP_OK) { geweckt = false; schlafAb = millis(); return; }
      schlaeft = false;
    } else if (!vorbereiten()) return;
    if (!wlanVerbunden) wlanVonUns = true;
    WiFi.setSleep(false);
    if (!wlanVerbunden) esp_wifi_set_channel(KANAL, WIFI_SECOND_CHAN_NONE);
    if (!s_q) s_q = xQueueCreate(8, sizeof(Paket));
    if (!s_q || esp_now_init() != ESP_OK) { ramFehlt = !s_q; return; }
    xQueueReset(s_q);
    esp_now_register_recv_cb(cbEmpfang);
    esp_now_register_send_cb(cbGesendet);
    peerDa = false;
    cbStand = CB_FEHLER;
    laeuft = true;
    kurzWach = ausSchlaf && k.verbunden && !geweckt && !wach;
    gehoert = leer = false;
    wachAb = millis();
    if (ausSchlaf) { gehoertAb = millis(); lebtAb = millis() - 10000; if (!k.verbunden) zyklus++; }
    else {
      if (k.verbunden && warVerbunden) allesNeu();                       // kurze Pause: Offenes war verfallen
      Serial.printf("[ZWEIT] an, RAM jetzt %u\n", (unsigned)ESP.getFreeHeap());
    }
  }
  bool vorbereiten() {
    const uint32_t vorher = ESP.getFreeHeap();
    if (WiFi.getMode() == WIFI_MODE_NULL ? vorher < RAM_MIN : vorher < RAM_NOT + 10000) { ramFehlt = true; return false; }
    if (!w) w = (Werte *)calloc(1, sizeof(Werte));
    if (!w) { ramFehlt = true; return false; }
    if (WiFi.getMode() == WIFI_MODE_NULL) {
      if (!WiFi.mode(WIFI_STA)) { ramFehlt = true; return false; }
      WiFi.disconnect();
      wlanVonUns = true;
    }
    return true;
  }

  bool funken(const uint8_t *mac, const uint8_t *d, int n) {
    if (kabel) { cbStand = CB_OFFEN; Serial2.write(d, n); return true; }
    if (!peerDa || memcmp(peer, mac, 6)) {                               // immer nur ein Gegenueber
      if (peerDa) esp_now_del_peer(peer);
      esp_now_peer_info_t p = {};
      memcpy(p.peer_addr, mac, 6);
      p.channel = 0; p.ifidx = WIFI_IF_STA; p.encrypt = false;           // verschluesselt wird in krdp.c
      memcpy(peer, mac, 6);
      peerDa = esp_now_add_peer(&p) == ESP_OK;
      if (!peerDa) return false;
    }
    cbStand = CB_OFFEN;
    if (esp_now_send(mac, d, n) == ESP_OK) return true;
    cbStand = CB_FEHLER;
    return false;
  }

  void empfangen() {
    static Paket p;
    static uint8_t antwort[KRDP_MAX];
    for (int i = 0; i < 8 && xQueueReceive(s_q, &p, 0) == pdTRUE; i++) {
      const bool hallo = p.d[5] == KP_HALLO;
      if (hallo && !k.gekoppelt && p.n > KRDP_KOPF && p.d[KRDP_KOPF]) belegtAb = millis() | 1;
      if (hallo && koppelN) continue;                                    // Antwort auf KOPPELN steht noch aus
      int an_ = 0;
      const krdp_ereignis_t e = krdp_empfangen(&k, p.mac, p.d, p.n, antwort, &an_);
      if (an_ > 0) { pn = 0; funken(p.mac, antwort, an_); }
      switch (e) {
        case KE_DISPLAY_DA:
          if (k.gekoppelt) { displayNeu = true; break; }
          gefundenAb = millis() | 1;
          if (koppelWunsch) {                                            // sofort antworten: noch ist es auf unserem Kanal
            koppelN = krdp_koppeln(&k, p.mac, koppelPaket);
            memcpy(koppelMac, p.mac, 6);
            koppelWunsch = false;
            koppelSend = koppelAb = millis() | 1;
            if (koppelN) funken(koppelMac, koppelPaket, koppelN);
          }
          break;
        case KE_CODE: koppelN = 0; koppelAb = 0; codeAb = millis(); break;
        case KE_DATEN:
          gehoertAb = millis(); gehoert = true;
          displayNeu = false;
          if (k.nutz_typ == KP_LEBT && k.nutz_n >= 1) wunschSetzen(k.nutz[0]);
          else if (k.nutz_typ == KP_TIPP) tippEmpfangen(k.nutz, k.nutz_n);
          break;
        default: break;
      }
    }
  }

  void koppelTakt() {
    if (millis() - koppelAb > 12000) { koppelAb = 0; koppelN = 0; koppelWunsch = false; return; }   // keine Antwort
    if (koppelN && millis() - koppelSend >= 400) { koppelSend = millis(); funken(koppelMac, koppelPaket, koppelN); }
  }

  void allesNeu() {
    gehoertAb = millis();
    pn = 0; lebtAb = millis() - 10000; seiteGesendet = 255;
    gpsAb = pegelAb = millis() - 1000;
    satsAb = millis() - 1000;
    w->hinweisNeu = w->grafikNeu = w->menueNeu = w->figurNeu = w->musikNeu = true;
    w->kruemelNeu = w->chatLeeren = w->chatkopfNeu = true;
    for (ChatPlatz &c : w->chat) c.offen = c.nr != 0;
    w->listeNeu = true;
    for (bool &b : w->zeileNeu) b = true;
  }

  void senden() {
    if (pn) {
      if (cbStand == CB_OFFEN && millis() - sendAb < (kabel ? 60 : 200)) return;
      if (cbStand == CB_OK) pn = 0;
      else {
        if (millis() - sendAb >= 15) { sendAb = millis(); funken(k.partner, paket, pn); }
        return;
      }
    }
    if (!k.verbunden) return;
    static uint8_t roh[KRDP_NUTZ];
    uint8_t typ = 0;
    const int n = naechstes(roh, typ);
    leer = n <= 0;
    if (leer) return;
    pn = packen(typ, roh, n, paket);
    if (pn) { sendAb = millis(); funken(k.partner, paket, pn); }
  }

  // Waehlt den wichtigsten offenen Inhalt. Rueckgabe Laenge, 0 = nichts zu tun.
  int naechstes(uint8_t *roh, uint8_t &typ) {
    const uint32_t jetzt = millis();
    const uint8_t s = gezeigt();
    if (tippOkNeu) {
      tippOkNeu = false; typ = KP_TIPPOK;
      const k_tippok_t a = { tipp.nr, tippErg };
      memcpy(roh, &a, sizeof a); return sizeof a;
    }
    if (jetzt - lebtAb >= 1500 || seite != seiteGesendet) {
      lebtAb = jetzt; seiteGesendet = seite; w->lebt.seite = seite;
      typ = KP_LEBT; memcpy(roh, &w->lebt, sizeof w->lebt); return sizeof w->lebt;
    }
    if (w->pegelNeu && s == KS_PEGEL) {
      w->pegelNeu = false; typ = KP_PEGEL; memcpy(roh, &w->pegel, sizeof w->pegel); return sizeof w->pegel;
    }
    if (s == KS_LISTE) {
      if (jetzt - listeAb >= 10000 && !kurzWach) {                                    // selten alles auffrischen
        listeAb = jetzt; w->listeNeu = w->grafikNeu = w->menueNeu = w->musikNeu = true;
        for (int i = 0; i < w->liste.anzahl; i++) w->zeileNeu[i] = true;
      }
      const bool istMenue = w->liste.stand && w->menue.stand == w->liste.stand;
      if (w->menueNeu && istMenue) {                                     // vor der Liste: dann stimmt gleich das erste Bild
        w->menueNeu = false; typ = KP_MENUE; memcpy(roh, &w->menue, sizeof w->menue); return sizeof w->menue;
      }
      if (w->musikNeu && w->liste.stand && w->musik.stand == w->liste.stand) {
        w->musikNeu = false; typ = KP_MUSIK;
        k_musik_t m = w->musik;
        m.pos_ms = musikPos();
        return kurz(roh, &m, offsetof(k_musik_t, titel), m.titel);
      }
      if (w->listeNeu && w->liste.stand) {
        w->listeNeu = false; typ = KP_LISTE;
        return kurz(roh, &w->liste, offsetof(k_liste_t, fuss), w->liste.fuss);
      }
      if (w->grafikNeu && w->grafik.stand == w->liste.stand) {
        w->grafikNeu = false; typ = KP_GRAFIK;
        const int m = max((int)w->grafik.anzahl, 2);                     // nur benutzte Werte senden
        memcpy(roh, &w->grafik, sizeof w->grafik); return offsetof(k_grafik_t, w) + m;
      }
      if (istMenue && (w->figurNeu || (w->figur.da && w->figur.art == 5 && !kurzWach && jetzt - figurAb >= 1000))) {
        w->figurNeu = figurWeck = false; figurAb = jetzt; typ = KP_FIGUR;
        k_figur_t f = w->figur;
        f.alter += jetzt - figurStand;
        return kurz(roh, &f, offsetof(k_figur_t, spruch), f.spruch);
      }
      const int mitte = w->liste.wahl < w->liste.anzahl ? w->liste.wahl : 0;
      for (int i = 0; i < w->liste.anzahl; i++) {                        // sichtbare Zeilen zuerst
        const int nr = (mitte + w->liste.anzahl - min(4, (int)w->liste.anzahl - 1) + i) % w->liste.anzahl;
        if (!w->zeileNeu[nr]) continue;
        w->zeileNeu[nr] = false;
        k_zeile_t z;
        z.stand = w->liste.stand; z.nr = nr; z.art = w->zeile[nr].art;
        memcpy(z.wert, w->zeile[nr].wert, sizeof z.wert);
        memcpy(z.text, w->zeile[nr].text, sizeof z.text);
        typ = KP_ZEILE;
        return kurz(roh, &z, offsetof(k_zeile_t, text), z.text);
      }
    }
    if (w->hinweisNeu && s != KS_LISTE && w->hinweis.titel[0]) {
      w->hinweisNeu = false; typ = KP_HINWEIS;
      return kurz(roh, &w->hinweis, offsetof(k_hinweis_t, fuss), w->hinweis.fuss);
    }
    if (w->gpsNeu && s == KS_GPS) {
      w->gpsNeu = false; typ = KP_GPS; memcpy(roh, &w->gps, sizeof w->gps); return sizeof w->gps;
    }
    if (w->satNeu && s == KS_GPS) {
      const int m = min(w->satN - w->satAb, (int)K_SATS_JE_PAKET);
      roh[0] = w->satAb; roh[1] = w->satN; roh[2] = m;
      memcpy(roh + 3, &w->sat[w->satAb], m * sizeof(k_sat_t));
      w->satAb += m;
      if (w->satAb >= w->satN) w->satNeu = false;
      typ = KP_SATS; return 3 + m * sizeof(k_sat_t);
    }
    if (w->kruemelNeu) {
      w->kruemelNeu = false; typ = KP_KRUEMEL;
      const int n = kurz(roh, &w->kruemel, KRUEMEL_FEST, w->kruemel.spruch);
      memset(w->kruemel.spruch, 0, sizeof w->kruemel.spruch);            // jeder Spruch nur einmal
      return n;
    }
    if (w->chatLeeren) { w->chatLeeren = false; memset(roh, 0, 5); typ = KP_CHAT; return 5; }
    if (w->chatkopfNeu && w->chatkopf.an) {
      w->chatkopfNeu = false; typ = KP_CHATKOPF;
      return kurz(roh, &w->chatkopf, offsetof(k_chatkopf_t, titel), w->chatkopf.titel);
    }
    for (int i = 0; i < w->chatN; i++) {
      ChatPlatz &c = w->chat[(w->chatErste + i) % CHAT_N];
      if (!c.offen) continue;
      c.offen = false;
      k_chat_t z = {};
      if (!chatHolen || !chatHolen(c.nr, &z)) continue;
      z.nr = c.nr; z.minute = c.minute; z.status = c.status; z.dbm = z.eigen ? 0 : c.dbm;
      typ = KP_CHAT;
      return kurz(roh, &z, offsetof(k_chat_t, text), z.text);
    }
    return 0;
  }
  // Struktur mit Text am Ende: nur so weit senden, wie der Text reicht
  static int kurz(uint8_t *roh, const void *d, size_t fest, const char *text) {
    const int n = fest + strlen(text) + 1;
    memcpy(roh, d, n);
    return n;
  }
};
QueueHandle_t    ZweitSchirm::s_q = nullptr;
volatile uint8_t ZweitSchirm::cbStand = 0;
