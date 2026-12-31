// =====================================================================
//  buddy.h - Kruemel: Zustand, Verhalten und Anzeige
//  Wird in Streifen gezeichnet: volle Farben, aber nur rund 13 KB RAM.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <M5GFX.h>
#include <Preferences.h>
#include <esp_random.h>
#include <math.h>
#include "text.h"
#include "stil.h"
#include "kruemel_bilder.h"
#include "fund_bilder.h"
#include "sprache.h"
#include <vector>
#include <time.h>
#include <esp_heap_caps.h>

// Bereiche, in denen Kruemel getrennt XP sammelt (fuer Trophaeen + Tipps).
enum Bereich : uint8_t { B_WLAN, B_GPS, B_LORA, B_ESPNOW, B_BT, B_IR, B_NFC, B_SUBGHZ, B_ANZ };
static const char *BEREICH_NAME_DE[B_ANZ] = { "WLAN", "GPS", "LoRa", "Node", "BT", "IR", "NFC", "SubG" };
static const char *BEREICH_NAME_EN[B_ANZ] = {"Wi-Fi", "GPS", "LoRa", "Node", "BT", "IR", "NFC", "SubG"};
#define BEREICH_NAME (sprache ? BEREICH_NAME_EN : BEREICH_NAME_DE)

// Tipps je Bereich, 3 Stufen - werden mit steigendem Bereichs-Level freigeschaltet.
// Inhalte stammen aus den echten Menues/Hinweisen der Firmware (nicht geraten),
// Texte 1:1 aus ui/kruemel_tipps.md. Reihenfolge: WLAN, GPS, LoRa, Node, BT, IR, NFC, SubG.
// Stufe 1 (Bronze): grob wofuer + Zubehoer + Bedientasten.
static const char *BEREICH_TIPP_DE[B_ANZ] = {
  "WLAN suchen & verbinden. Tasten: ;/. (Pfeile) Netz wählen, R neu, Enter verbinden/Details, ESC zurück.",
  "Position, Satelliten, Kompass, Nach Hause. Braucht LoRa-Cap (GNSS) oder GPS-Unit am Grove. Tasten: ;/. (Pfeile) wählen, Enter öffnen, S Wegpunkt, A Track, ESC zurück.",
  "Funk-Chat ohne WLAN/Handynetz. Braucht LoRa-Cap + Antenne. Protokoll wählen, J = Antenne dran. Menü: Chat, Nodes, Rolle bzw. Kanal. Enter sendet, ESC zurück.",
  "ESP-Geräte direkt finden & chatten, ohne Router. Tasten: S Suche, A alle, Enter Chat, ESC zurück.",
  "Bluetooth scannen & orten. Tasten: R neu, ;/. (Pfeile) wählen, Enter Details, ESC zurück.",
  "TV & Co. per Infrarot steuern. Tasten: ;/. (Pfeile) Marke wählen, Enter senden, ESC zurück.",
  "NFC-Tags lesen, klonen, emulieren. Braucht NFC-Cap (PN532). Tasten: Enter liest/schreibt, ESC stop.",
  "Funk 315/433/868 MHz. Braucht CC1101-Cap + passende Antenne. Tasten: Enter wählen/senden, ;/. (Pfeile) wählen, R Peak, ESC Band.",
};
static const char *BEREICH_TIPP_EN[B_ANZ] = {
  "Scan & connect Wi-Fi. Keys: ;/. (arrows) pick network, R rescan, Enter connect/details, ESC back.",
  "Position, satellites, compass, go home. Needs LoRa cap (GNSS) or GPS unit on Grove. Keys: ;/. (arrows) select, Enter open, S waypoint, A track, ESC back.",
  "Radio chat without Wi-Fi/mobile network. Needs LoRa cap + antenna. Pick protocol, Y = antenna on. Menu: chat, nodes, role or channel. Enter sends, ESC back.",
  "Find & chat with ESP devices directly, no router. Keys: S search, A all, Enter chat, ESC back.",
  "Scan & locate Bluetooth. Keys: R rescan, ;/. (arrows) select, Enter details, ESC back.",
  "Control TVs & co. via infrared. Keys: ;/. (arrows) pick brand, Enter send, ESC back.",
  "Read, clone, emulate NFC tags. Needs NFC cap (PN532). Keys: Enter reads/writes, ESC stop.",
  "Radio 315/433/868 MHz. Needs CC1101 cap + matching antenna. Keys: Enter select/send, ;/. (arrows) select, R peak, ESC band.",
};
#define BEREICH_TIPP (sprache ? BEREICH_TIPP_EN : BEREICH_TIPP_DE)
// Stufe 2 (Silber): Untermenues + Bedienung.
static const char *BEREICH_INFO_DE[B_ANZ] = {
  "Untermenüs: Netze suchen (Liste, verbinden), Netzwerk-Tools (eigenes Netz: Geräte per Ping-Sweep /24 finden, Ports prüfen), Wardriving (Netze mit Ort loggen). Kennwort: Tab zeigen, Enter ok.",
  "Nach Hause: am Ziel S drücken, später zeigt ein Pfeil den Weg zurück (3 Ziele, Tab wechselt). Wegpunkte und Track (.gpx in /tracks) unter Standort.",
  "MeshCore: Nodes, Gerät wählen, Enter = Details, nochmal Enter = privat schreiben. Kanal: #name = offener Kanal, Name = private Gruppe. Visitenkarte senden, damit andere dich finden.",
  "Zeigt andere Cardputer/ESP32 in Funkreichweite. Untermenü: Geräte suchen, alle anzeigen, dann Enter zum Chatten.",
  "Untermenüs: Geräte suchen (Details, GATT auslesen mit C), Bluetooth Wardriving (mit Ort loggen), Beacon senden, BLE-Tastatur (tippt am gekoppelten Gerät), Tracker-Finder (AirTag & Co. orten).",
  "Fernbedienung: + Neue, Namen tippen, dann Tasten lernen. Senden: Pfeile, Enter = OK, P Power, M Stumm, = und - Lautstärke. Tab = Lernen an/aus.",
  "Tag auflegen, Enter liest. Auf leeren NTAG klonen (erst Original mit D auslesen, dann schreiben). Als Datei emulieren. Dumps auf SD unter /nfc.",
  "Erst Band wählen. Untermenüs: Signalstärke (Peak messen), Frequenz-Scanner (aktive Frequenz suchen), Aufnehmen & Senden, SD: .sub abspielen.",
};
static const char *BEREICH_INFO_EN[B_ANZ] = {
  "Submenus: scan networks (list, connect), network tools (own network: find devices via ping sweep /24, check ports), wardriving (log networks with position). Password: Tab shows, Enter ok.",
  "Go home: press S at the place, later an arrow shows the way back (3 targets, Tab switches). Waypoints and track (.gpx in /tracks) under Position.",
  "MeshCore: nodes, pick device, Enter = details, Enter again = private message. Channel: #name = public channel, name = private group. Send advert so others find you.",
  "Shows other Cardputers/ESP32 in radio range. Submenu: search devices, show all, then Enter to chat.",
  "Submenus: scan devices (details, read GATT with C), Bluetooth wardriving (log with position), send beacon, BLE keyboard (types on paired device), tracker finder (locate AirTag & co.).",
  "Remote: + New, type a name, then learn keys. Send: arrows, Enter = OK, P power, M mute, = and - volume. Tab = learn on/off.",
  "Place tag, Enter reads. Clone to blank NTAG (dump original with D first, then write). Emulate from file. Dumps on SD under /nfc.",
  "Pick band first. Submenus: signal strength (measure peak), frequency scanner (find active frequency), record & send, SD: play .sub.",
};
#define BEREICH_INFO (sprache ? BEREICH_INFO_EN : BEREICH_INFO_DE)
// Stufe 3 (Gold): Profi-Tipps + Feinheiten.
static const char *BEREICH_PROFI_DE[B_ANZ] = {
  "Verbundenes Netz: T trennen, L vergessen. Wardriving nur mit GPS sinnvoll. Netzwerk-Tools nur im eigenen Netz.",
  "Erster Fix (Kaltstart) dauert am längsten - freier Himmel, still halten, danach schneller.",
  "Haken: grau = gesendet, grün = angekommen/weitergefunkt, rot ! = keine Bestätigung. Details zeigen Entfernung, Richtung und den Weg über Repeater. Größere Antenne = mehr Reichweite.",
  "Nur ESP-Geräte in Reichweite, keine Handys/Router. Kurze Distanz, dafür ganz ohne Infrastruktur.",
  "Tracker-Finder: Enter orten, Signal = Nähe. GATT zeigt Dienste/Werte. BLE-Tastatur braucht Kopplung.",
  "Fertige Flipper-.ir-Dateien: SD: .ir abspielen, Datei öffnen, Tab = als Fernbedienung zeigen. IR-Unit an den Cardputer-Grove, nicht an die Cap.",
  "Nur eigene Tags. Verschlüsselte/gesicherte Karten lassen sich nicht einfach klonen.",
  "Antenne passend zum Band wählen, sonst schwache Reichweite. Aufnehmen & Senden gibt ein Signal wieder. Nur eigene Geräte.",
};
static const char *BEREICH_PROFI_EN[B_ANZ] = {
  "Connected network: T disconnect, L forget. Wardriving only makes sense with GPS. Network tools only on your own network.",
  "First fix (cold start) takes longest - open sky, hold still, faster afterwards.",
  "Ticks: grey = sent, green = arrived/relayed, red ! = no confirmation. Details show distance, direction and the path via repeaters. Bigger antenna = more range.",
  "Only ESP devices in range, no phones/routers. Short distance, but no infrastructure at all.",
  "Tracker finder: Enter locates, signal = closeness. GATT shows services/values. BLE keyboard needs pairing.",
  "Ready-made Flipper .ir files: SD: play .ir, open file, Tab = show as remote. IR unit on the Cardputer Grove, not on the cap.",
  "Own tags only. Encrypted/protected cards can't simply be cloned.",
  "Pick an antenna matching the band, otherwise weak range. Record & send replays a signal. Own devices only.",
};
#define BEREICH_PROFI (sprache ? BEREICH_PROFI_EN : BEREICH_PROFI_DE)
static const char *STUFE_NAME_DE[4] = { "gesperrt", "Bronze", "Silber", "Gold" };
static const char *STUFE_NAME_EN[4] = {"locked", "Bronze", "Silver", "Gold"};
#define STUFE_NAME (sprache ? STUFE_NAME_EN : STUFE_NAME_DE)

// ---------- Schatzkammer: Fundstuecke ----------
// Krümel findet sie bei der Nutzung. Name + kurzer Tipp (passt in die Fusszeile).
static const int FUND_N = 14;
static const char *const FUND_NAME_DE[FUND_N] = {
  "Gurke", "Löwenzahn", "Möhre", "Antenne", "Kompass", "Heuballen", "Kuschelkissen",
  "Fernbedienung", "Schlüssel", "Notenblatt", "Funkturm", "Goldgurke", "Stern", "Krone" };
static const char *const FUND_NAME_EN[FUND_N] = {
  "Cucumber", "Dandelion", "Carrot", "Antenna", "Compass", "Hay bale", "Cuddle pillow",
  "Remote", "Key", "Sheet music", "Radio tower", "Gold cucumber", "Star", "Crown" };
#define FUND_NAME (sprache ? FUND_NAME_EN : FUND_NAME_DE)
static const char *const FUND_TIPP_DE[FUND_N] = {
  "Erster GPS-Fix", "Neuen LoRa-Node finden", "Nachricht zugestellt", "Repeater funkt weiter",
  "Nach Hause ankommen", "20x füttern", "50x streicheln", "IR-Taste lernen", "NFC-Karte lesen",
  "Musik hören", "Neue WLANs finden", "30 Gurken fangen", "Alle 8 Pokale", "Level 10" };
static const char *const FUND_TIPP_EN[FUND_N] = {
  "First GPS fix", "Find a new LoRa node", "Message delivered", "Repeater relays",
  "Arrive home", "Feed 20x", "Pet 50x", "Learn an IR key", "Read an NFC card",
  "Listen to music", "Find new Wi-Fis", "Catch 30 cucumbers", "All 8 trophies", "Level 10" };
#define FUND_TIPP (sprache ? FUND_TIPP_EN : FUND_TIPP_DE)

class Buddy {
public:
  bool beginnen(M5GFX &d, Preferences &p) {
    sp = &p;
    streifen = new M5Canvas(&d);
    streifen->setColorDepth(16);
    breite = d.width();
    bereit = streifen->createSprite(d.width(), STREIFEN_H) != nullptr;
    satt  = constrain(p.getInt("b_satt", 70), 0, 100);
    laune = constrain(p.getInt("b_laune", 70), 0, 100);
    xp    = p.getUInt("b_xp", 0);
    // Persoenlichkeit: einmal fest gewuerfelt, danach aus NVS.
    charakter = p.getUChar("b_char", 0xFF);
    if (charakter > 3) { charakter = (uint8_t)(esp_random() % 4); p.putUChar("b_char", charakter); }
    besuche        = p.getUShort("b_bes", 0);
    malGefuettert  = p.getUShort("b_fut", 0);
    malGestreichelt = p.getUShort("b_str", 0);
    p.getBytes("b_areas", bereichXp, sizeof bereichXp);   // 0, falls noch nicht vorhanden
    funde  = p.getUShort("b_fund", 0);
    rekord = p.getUShort("b_rek", 0);
    const size_t tl = p.getBytesLength("b_tage");
    if (tl && tl % sizeof(Eintrag) == 0 && tl / sizeof(Eintrag) <= TAGEBUCH_MAX) {
      tagebuch.resize(tl / sizeof(Eintrag));
      p.getBytes("b_tage", tagebuch.data(), tl);
    }
    letzteTaste = naechsterEinfall = tSatt = tLaune = millis();
    naechsterEinfall += 15000;
    if (tagebuch.empty()) notiz(T_EINZUG, 0);   // erster Tagebuch-Eintrag
    return bereit;
  }

  void (*piepst)() = nullptr;          // wird gerufen, wenn Kruemel piepst

  // ---------- Schatzkammer (Geheimraum ab Level 4) ----------
  static const int KAMMER_LEVEL = 4;
  bool kammerOffen() const { return level() >= KAMMER_LEVEL; }
  enum TagArt : uint8_t { T_EINZUG, T_LEVEL, T_FUND, T_POKAL, T_REKORD };
  struct Eintrag { uint32_t zeit; uint8_t art, wert; uint16_t rest; };   // 8 Byte, fest
  static const int TAGEBUCH_MAX = 40;
  std::vector<Eintrag> tagebuch;       // aelteste zuerst
  uint16_t funde = 0, rekord = 0;      // Bitmaske Fundstuecke, Gurkenfangen-Rekord

  int  fundAnzahl() const { int n = 0; for (int i = 0; i < FUND_N; i++) if (funde & (1u << i)) n++; return n; }
  bool gefunden(int id) const { return id >= 0 && id < FUND_N && (funde & (1u << id)); }
  // Fundstueck einsammeln (nur beim ersten Mal): Freude + Tagebuch.
  bool finden(int id) {
    if (id < 0 || id >= FUND_N || gefunden(id)) return false;
    funde |= (1u << id);
    sp->putUShort("b_fund", funde);
    notiz(T_FUND, id);
    spielen(KA_FREUEN, 2);
    sagen("Ich hab was gefunden!");
    return true;
  }
  void notiz(uint8_t art, uint8_t wert) {
    const time_t t = time(nullptr);
    Eintrag e = { (uint32_t)(t > 1735689600 ? t : 0), art, wert, 0 };
    if ((int)tagebuch.size() >= TAGEBUCH_MAX) tagebuch.erase(tagebuch.begin());
    tagebuch.push_back(e);
    sp->putBytes("b_tage", tagebuch.data(), tagebuch.size() * sizeof(Eintrag));
  }
  // Text einer Tagebuch-Zeile (ohne Datum).
  String eintragText(const Eintrag &e) const {
    switch (e.art) {
      case T_EINZUG: return T("Krümel zieht ein", "Krümel moves in");
      case T_LEVEL:  return sprache ? "Reached level " + String(e.wert) : "Level " + String(e.wert) + " erreicht";
      case T_FUND:   return String(T("Fund: ", "Found: ")) + (e.wert < FUND_N ? FUND_NAME[e.wert] : "?");
      case T_POKAL:  return String(BEREICH_NAME[(e.wert >> 2) % B_ANZ]) + T("-Pokal ", " trophy ") + STUFE_NAME[e.wert & 3];
      case T_REKORD: return sprache ? "Record: " + String(e.wert) + " cucumbers" : "Rekord: " + String(e.wert) + " Gurken";
    }
    return "";
  }
  // Ende einer Runde Gurkenfangen: Rekord, Fundstueck, ein bisschen XP.
  void spielEnde(int punkte) {
    if (punkte > rekord) {
      rekord = punkte; sp->putUShort("b_rek", rekord);
      notiz(T_REKORD, punkte > 255 ? 255 : punkte);
    }
    if (punkte >= 30) finden(11);
    xp += punkte / 5; geaendertAm(millis());
  }
  // --- Fundstueck-Bildchen (einfache Formen, ca. 26x26 um cx/cy) ---
  // Kleinbild setzen; farbe >= 0: nur die Umrissform einfarbig (fuer die Auswahl).
  static void bildMalen(M5Canvas &c, const Kleinbild &b, int x, int y, int32_t farbe = -1) {
    if (y >= c.height() || y + b.h <= 0) return;
    for (int j = max(0, -y); j < b.h && y + j < c.height(); j++)
      for (int i = 0; i < b.w; i++) { const uint16_t f = b.px[j * b.w + i]; if (f != 0xF81F) c.drawPixel(x + i, y + j, farbe < 0 ? f : (uint16_t)farbe); }
  }
  static void fundZeichnen(M5Canvas &c, int id, int cx, int cy) { if (id >= 0 && id < FUND_N) bildMalen(c, FUND_BILD[id], cx - 12, cy - 12); }

  // Essbare Fundstuecke kann man Kruemel in der Schatzkammer geben (hoechstens alle 5 min).
  static bool essbar(int id) { return id == 0 || id == 1 || id == 2 || id == 5 || id == 11; }
  uint32_t letztesLeckerli = 0;
  const char *leckerli(int id) {
    if (!gefunden(id) || !essbar(id)) return nullptr;
    if (letztesLeckerli && millis() - letztesLeckerli < 300000) return T("Noch satt von vorhin", "Still full from before");
    letztesLeckerli = millis();
    satt = min(100, satt + 10); laune = min(100, laune + 5);
    spielen(KA_KAUEN, 3); sagen("Lecker!");
    geaendertAm(millis());
    return T("Lecker!", "Yummy!");
  }

  // Der Geheimraum: Ziegelwand, Laterne, Regal mit den ersten Fundstuecken,
  // Kruemel auf seinem Teppich und drei Stationen (Korb = Gurkenfangen,
  // Truhe = Fundstuecke, Pult = Tagebuch). wahl = ausgewaehlte Station.
  void kammerZeichnen(int wahl) {
    if (!bereit) return;
    const char *const STATION[3] = { T("Gurkenfangen", "Cucumber catch"), T("Fundstücke", "Treasures"), T("Tagebuch", "Diary") };
    M5Canvas &c = *streifen;
    const int W = c.width();
    const uint16_t holz = c.color565(96, 60, 34), holzHell = c.color565(156, 106, 60);
    const uint16_t schild = c.color565(232, 192, 128), dunkel = c.color565(50, 32, 20);
    const uint16_t gelb = c.color565(250, 204, 21), weiss = c.color565(244, 244, 248);
    const int BODEN = 96, FUSS = 121;
    // Im Raum nur die kleinen Animationen (die grossen passen nicht neben die Moebel).
    const uint8_t aAlt = anim, bAlt = bild;
    if (anim != KA_IDLE && anim != KA_KAUEN) { anim = KA_IDLE; bild = bild % KRUEMEL_ANIM[KA_IDLE].bilder; }
    const KruemelAnim &ka = KRUEMEL_ANIM[anim];
    int zeig[3], nz = 0;                                  // die ersten drei Funde aufs Regal
    for (int i = 0; i < FUND_N && nz < 3; i++) if (gefunden(i)) zeig[nz++] = i;
    const char *titel = T("Krümels Geheimraum", "Krümel's secret room");
    const int sw = textBreite(c, SCHRIFT_KLEIN, titel) + 26;
    char fuss[48]; snprintf(fuss, sizeof fuss, ", / %s  Enter  ESC", STATION[wahl % 3]);
    const int fw = textBreite(c, SCHRIFT_KLEIN, fuss);
    for (int y0 = 0; y0 < HOEHE; y0 += STREIFEN_H) {
      c.fillRect(0, 0, W, STREIFEN_H, hex(0x3A2415));     // Fugen
      for (int r = 0; r * 12 < BODEN; r++) {             // Ziegel, jeder etwas anders
        const int y = r * 12;
        if (y + 12 <= y0 || y >= y0 + STREIFEN_H) continue;
        for (int x = (r % 2) * 14 - 28; x < W; x += 28) {
          const int n = ((x + 28) * 7 + r * 31) % 5;
          static const uint32_t ZO[5] = { 0x7E5233, 0x744A2D, 0x865A39, 0x6C4429, 0x7A4C30 }, ZU[5] = { 0x5E3B23, 0x553420, 0x64422A, 0x4F301C, 0x583521 };
          verlauf(c, y0, x + 1, y + 1, 27, 11, ZO[n], ZU[n], 1);
          c.drawFastHLine(x + 2, y + 1 - y0, 25, hex(0x94663F));
        }
      }
      verlauf(c, y0, 0, BODEN, W, HOEHE - BODEN, 0x8A5C36, 0x5A3A20);       // Holzboden, perspektivisch
      for (int i = -4; i <= 13; i++) c.drawLine(i * 26, BODEN - y0, (i * 26 - 120) * 3 / 2 + 120, HOEHE - y0, hex(0x4A2E18));
      c.drawFastHLine(0, BODEN + 1 - y0, W, hex(0xA87548));
      c.fillRect(0, BODEN - 2 - y0, W, 3, dunkel);
      licht(c, y0, 156, 18, 118, 104, 78, 50, 10);                        // Laternenlicht
      licht(c, y0, 156, 112, 110, 24, 34, 22, 4, 0, 240, BODEN + 1, 121);
      licht(c, y0, 0, 60, 90, 100, -34, -28, -18); licht(c, y0, 240, 100, 60, 90, -14, -12, -8);
      // Laterne an der Wand
      c.drawFastVLine(156, -y0, 7, dunkel);
      licht(c, y0, 156, 16, 22, 22, 120, 92, 30);
      c.fillRoundRect(151, 7 - y0, 11, 18, 2, dunkel); c.fillRect(149, 7 - y0, 15, 2, hex(0x7A5A34)); c.fillRect(149, 23 - y0, 15, 2, hex(0x7A5A34));
      verlauf(c, y0, 153, 10, 7, 12, 0xFFF2B8, 0xFFB23C);
      c.fillEllipse(156, 17 - y0, 2, 4, hex(0xFFFFF0));
      // Regal oben rechts mit Fundstuecken
      licht(c, y0, 198, 60, 44, 10, -40, -30, -20, 160, 240, 55, 72);
      verlauf(c, y0, 160, 50, 76, 6, 0xB87C48, 0x5E3A1E, 1);
      c.drawFastHLine(160, 50 - y0, 76, hex(0xE0A66C));
      c.fillTriangle(166, 55 - y0, 172, 55 - y0, 166, 62 - y0, holz);
      c.fillTriangle(224, 55 - y0, 230, 55 - y0, 230, 62 - y0, holz);
      for (int k = 0; k < nz; k++) fundZeichnen(c, zeig[k], 173 + k * 25, 38 - y0);
      const uint16_t schatten = c.color565(100, 66, 40), weiss2 = c.color565(236, 238, 242);
      const uint16_t gold = c.color565(232, 178, 40), goldD = c.color565(170, 120, 20), goldH = c.color565(255, 226, 120);
      // Stationen: Teller, offene Truhe, Pult mit Tagebuch. Die gewaehlte leuchtet golden.
      static const Kleinbild *const SB[3] = { &BILD_TELLER, &BILD_TRUHE, &BILD_PULT };
      static const int SX[3] = { 128, 162, 201 }, SY[3] = { 94, 77, 77 };
      for (int k = 0; k < 3; k++) licht(c, y0, SX[k] + SB[k]->w / 2, SY[k] + SB[k]->h - 2, SB[k]->w / 2 + 6, 7, -80, -64, -50);
      licht(c, y0, 181, 92, 26, 22, 60, 44, 8);                            // Gold glaenzt aus der Truhe
      for (int k = 0; k < 3; k++) {
        if (k == wahl % 3) {
          licht(c, y0, SX[k] + SB[k]->w / 2, SY[k] + SB[k]->h / 2, SB[k]->w / 2 + 14, SB[k]->h / 2 + 14, 70, 52, 8);
          for (int r = 2; r > 0; r--)
            for (int d = 0; d < 8; d++) { static const int8_t DX[8] = { 1,-1,0,0,1,1,-1,-1 }, DY[8] = { 0,0,1,-1,1,-1,1,-1 };
              bildMalen(c, *SB[k], SX[k] + DX[d] * (d > 3 ? r - 1 : r), SY[k] + DY[d] * (d > 3 ? r - 1 : r) - y0, hex(r == 2 ? 0xE8A81A : 0xFFE27A)); }
          const int px = SX[k] + SB[k]->w / 2, py = SY[k] - 11 - y0;       // Pfeil darueber
          c.fillTriangle(px - 6, py - 1, px + 6, py - 1, px, py + 6, dunkel); c.fillTriangle(px - 4, py, px + 4, py, px, py + 4, hex(0xFFDB66));
        }
        bildMalen(c, *SB[k], SX[k], SY[k] - y0);
      }
      // Teppich + Kruemel (unten buendig)
      licht(c, y0, 64, 115, 72, 9, -40, -32, -24);
      c.fillEllipse(62, 113 - y0, 61, 7, hex(0x2F6B34)); c.fillEllipse(62, 112 - y0, 60, 6, hex(0x5AA24E)); c.fillEllipse(62, 112 - y0, 53, 5, hex(0xDDB85A)); c.fillEllipse(62, 112 - y0, 50, 4, hex(0x4E9444));
      kruemel(c, 4 - ka.ox, 118 - ka.h, y0);
      // Schild bzw. Sprechblase oben links
      if (spruch) {
        const int bw = min(W - 8, textBreite(c, SCHRIFT_MITTEL, spruch) + 16);
        licht(c, y0, 6 + bw / 2, 20, bw / 2 + 8, 14, -40, -34, -26);
        c.fillRoundRect(4, 4 - y0, bw, 22, 5, weiss);
        c.drawRoundRect(4, 4 - y0, bw, 22, 5, dunkel);
        textLinks(c, SCHRIFT_MITTEL, spruch, 12, 20 - y0, dunkel);
      } else {
        licht(c, y0, 6 + sw / 2, 20, sw / 2 + 8, 12, -46, -38, -30);
        verlauf(c, y0, 4, 4, sw, 20, 0x5E3A1E, 0x3A2212, 3);
        verlauf(c, y0, 5, 5, sw - 2, 18, 0xF4D49A, 0xC99A56, 2);
        c.drawFastHLine(7, 5 - y0, sw - 6, hex(0xFFF0CC));
        textLinks(c, SCHRIFT_KLEIN, titel, 10, 18 - y0, dunkel);
        pfote(c, 4 + sw - 11, 13 - y0, dunkel);
      }
      // Fusszeile
      Buddy::fuss(c, y0, fuss, 0x24160B, 0xF0CE94);
      c.pushSprite(0, y0);
    }
    anim = aAlt; bild = bAlt;
  }

  // Zu lange Eintraege laufen durch (offen = seit wann die Seite so steht).
  // Rueckgabe: true = Lauftext aktiv, also weiter neu zeichnen.
  bool tagebuchZeichnen(int oben, uint32_t offen) {
    if (!bereit) return false;
    bool laeuft = false;
    M5Canvas &c = *streifen; const int W = c.width(), n = tagebuch.size();
    char pos[12]; snprintf(pos, sizeof pos, "%d", n);
    for (int y0 = 0; y0 < HOEHE; y0 += STREIFEN_H) {
      Buddy::kopf(c, y0);
      schattenText(c, SCHRIFT_MITTEL, T("Tagebuch", "Diary"), 8, 19 - y0, 0xFFFF);
      textRechts(c, SCHRIFT_MITTEL, pos, W - 8, 19 - y0, hex(0xFFE58C));
      // Buch: Ledereinband, zwei Seitenlagen, Papier mit Linien
      verlauf(c, y0, 3, 29, 234, 89, 0xA4432F, 0x5A1D14, 5);
      verlauf(c, y0, 6, 31, 228, 85, 0xC9B48C, 0xA68F66, 3);
      verlauf(c, y0, 7, 31, 224, 84, 0xFBF1D8, 0xE8D7B0, 3);
      licht(c, y0, 7, 72, 16, 60, -46, -44, -36, 7, 231, 31, 115);
      c.drawFastVLine(51, 31 - y0, 84, hex(0xE0A090));
      for (int i = 0; i < 4 && oben + i < n; i++) {
        const Eintrag &e = tagebuch[n - 1 - (oben + i)];
        const int y = 47 + i * 21;
        char d[8] = "--.--";
        if (e.zeit) { time_t t = e.zeit; tm z; localtime_r(&t, &z); snprintf(d, sizeof d, "%02d.%02d", z.tm_mday, z.tm_mon + 1); }
        textLinks(c, SCHRIFT_KLEIN, d, 11, y - y0, hex(0x9A5A30));
        const String t = eintragText(e);
        const int maxB = 174, tw = textBreite(c, SCHRIFT_MITTEL, t.c_str()), periode = tw + 28;
        int weg = 0;
        if (tw > maxB) {
          laeuft = true;
          const uint32_t ms = (millis() - offen) % (uint32_t)(1000 + periode * 25);
          weg = ms < 1000 ? 0 : (int)((ms - 1000) / 25);             // 1 s stehen, dann ~40 px/s
        }
        c.setClipRect(55, 0, maxB, STREIFEN_H);
        textLinks(c, SCHRIFT_MITTEL, t.c_str(), 55 - weg, y + 1 - y0, hex(0x3A2616));
        if (weg) textLinks(c, SCHRIFT_MITTEL, t.c_str(), 55 - weg + periode, y + 1 - y0, hex(0x3A2616));
        c.clearClipRect();
        if (i < 3) c.drawFastHLine(10, y + 5 - y0, 218, hex(0xCFC4A8));
      }
      Buddy::fuss(c, y0, T("; . blättern   ESC zurück", "; . scroll   ESC back"), 0x080D1A, 0x9DA6BA);
      c.pushSprite(0, y0);
    }
    return laeuft;
  }
  void fundeZeichnen(int wahl, const char *hilfe) {
    if (!bereit) return;
    M5Canvas &c = *streifen; const int W = c.width();
    char pos[12]; snprintf(pos, sizeof pos, "%d/%d", fundAnzahl(), FUND_N);
    const char *nm = gefunden(wahl) ? FUND_NAME[wahl] : "???";
    for (int y0 = 0; y0 < HOEHE; y0 += STREIFEN_H) {
      Buddy::kopf(c, y0);
      schattenText(c, SCHRIFT_MITTEL, T("Fundstücke", "Treasures"), 8, 19 - y0, 0xFFFF);
      textRechts(c, SCHRIFT_MITTEL, pos, W - 8, 19 - y0, hex(0xFFE58C));
      for (int i = 0; i < FUND_N; i++) {
        const int cx = 23 + (i % 7) * 32, cy = 43 + (i / 7) * 32;
        const bool da = gefunden(i);
        verlauf(c, y0, cx - 14, cy - 12, 29, 29, 0x04060C, 0x04060C, 5);
        verlauf(c, y0, cx - 15, cy - 14, 29, 29, da ? 0x9A8B5E : 0x4A5472, da ? 0x514522 : 0x262E42, 5);
        verlauf(c, y0, cx - 14, cy - 13, 27, 27, da ? 0x2B3B66 : 0x151D30, da ? 0x121A2F : 0x0E1424, 4);
        if (da) { licht(c, y0, cx, cy, 15, 15, 40, 44, 60, cx - 14, cx + 13, cy - 13, cy + 14); fundZeichnen(c, i, cx, cy - y0); }
        else textLinks(c, SCHRIFT_MITTEL, "?", cx - 5, cy + 6 - y0, hex(0x56617C));
      }
      { const int cx = 23 + (wahl % 7) * 32, cy = 43 + (wahl / 7) * 32;
        c.drawRoundRect(cx - 16, cy - 15 - y0, 31, 31, 6, hex(0xFFDB66)); c.drawRoundRect(cx - 15, cy - 14 - y0, 29, 29, 5, hex(0xE8A81A)); }
      const int nw = textBreite(c, SCHRIFT_MITTEL, nm) + 24;
      tafel(c, y0, (W - nw) / 2, 94, nw, 21, 6);
      textLinks(c, SCHRIFT_MITTEL, nm, (W - nw) / 2 + 12, 110 - y0, 0xFFFF);
      if (stil::fussTeile(hilfe).empty()) { if (y0 + STREIFEN_H > 117) textLinks(c, SCHRIFT_KLEIN, hilfe, 8, 130 - y0, hex(0xC3CDE0)); }
      else Buddy::fuss(c, y0, hilfe, 0x080D1A, 0x9DA6BA);
      c.pushSprite(0, y0);
    }
  }

  // Oeffentlicher Zugang zum Stern (fuer die Fundstuecke).
  static void sternMalen(M5Canvas &c, int cx, int cy, int r, uint16_t col) { stern(c, cx, cy, r, col); }
  int  (*stunde)() = nullptr;          // aktuelle Stunde 0..23, -1 = Uhr nicht gestellt

  // Level-Stufen der Persoenlichkeit:
  //  1-2 schuechtern, ab 3 begruesst er mit Tageszeit, ab 5 macht er Unsinn,
  //  ab 10 kommentiert er, was man am Cardputer gemacht hat (kommentar()).
  bool kommentar(const char *t) {
    if (level() < 10 || !t) return false;
    sagen(t);
    return true;
  }

  void jetztSpeichern() { if (offen) speichern(); }   // nicht erst nach 10 s
  int level() const { return 1 + (int)sqrtf(xp / 20.0f); }

  // Fortschritt im aktuellen Level in Prozent (fuer die schmale EXP-Leiste).
  int expProzent() const {
    const int l = level();
    const uint32_t basis = 20u * (l - 1) * (l - 1);   // XP-Schwelle des aktuellen Levels
    const uint32_t ziel  = 20u * l * l;               // Schwelle des naechsten Levels
    if (ziel <= basis) return 0;
    uint32_t imLevel = xp > basis ? xp - basis : 0;
    return (int)(imLevel * 100 / (ziel - basis));
  }

  // Fuer spaeter (WLAN gefunden, GPS-Fix, LoRa ...): XP und Freude.
  void ereignis(uint32_t mehrXp, const char *text) {
    const int vorher = level();
    xp += mehrXp;
    geaendertAm(millis());
    if (level() > vorher) {             // bei neuen Persoenlichkeits-Stufen verraet er es
      spielen(KA_FREUEN, 2);
      const int l = level();
      notiz(T_LEVEL, l > 255 ? 255 : l);
      sagen(l == 3 ? "Ich kenn dich jetzt!" : l == KAMMER_LEVEL ? "Ich hab ein Geheimnis!"
          : l == 5 ? "Jetzt wird's lustig!" : l == 10 ? "Ich pass jetzt auf!" : "Level geschafft!");
      if (l >= 10) { funde |= (1u << 13); sp->putUShort("b_fund", funde); if (l == 10) notiz(T_FUND, 13); }
    }
    else sagen(text);
  }

  // Kruemel schaut beim Leerlauf-Vorbeilauf auf einer Unterseite kurz vorbei:
  // ein bisschen XP, still (keine Blase/Animation, da auf der Seite nicht sichtbar).
  void vorbeiGeschaut(int bereich = -1) { xp += 2; imBereich(bereich, 2); geaendertAm(millis()); }

  // --- Bereichs-XP: Trophaeen + Tipps haengen daran ---
  void imBereich(int b, uint16_t mehr) {              // b = Bereich oder -1 (keiner)
    if (b < 0 || b >= B_ANZ) return;
    const int vorher = bereichLevel(b);
    uint32_t v = (uint32_t)bereichXp[b] + mehr;
    bereichXp[b] = v > 60000 ? 60000 : (uint16_t)v;
    geaendertAm(millis());
    const int nachher = bereichLevel(b);
    if (nachher > vorher) {
      notiz(T_POKAL, (uint8_t)((b << 2) | nachher));
      if (trophaeen() == B_ANZ) finden(12);   // alle 8 Pokale
    }
  }
  uint16_t bereichPunkte(int b) const { return (b >= 0 && b < B_ANZ) ? bereichXp[b] : 0; }
  int bereichLevel(int b) const {                     // 0 = gesperrt, 1..3 = Troph.-Stufe
    if (b < 0 || b >= B_ANZ) return 0;
    const uint16_t x = bereichXp[b];
    return x >= 100 ? 3 : x >= 40 ? 2 : x >= 10 ? 1 : 0;
  }
  int trophaeen() const { int n = 0; for (int b = 0; b < B_ANZ; b++) if (bereichLevel(b) >= 1) n++; return n; }

  void fuettern() {
    taste();
    if (satt >= 95) { spielen(KA_PIEPSEN, 1); sagen("Ich bin satt!"); return; }
    if (charakter == 3 && random(100) < 15) {   // Frech: verweigert selten
      spielen(KA_PIEPSEN, 1); sagen("Nee, später!"); return;
    }
    satt = min(100, satt + 15);
    malGefuettert++;
    spielen(KA_KAUEN, 3);
    ereignis(5, charakter == 2 ? "Mjam, lecker!" : "Mampf!");
    if (malGefuettert >= 20) finden(5);
  }

  void streicheln() {
    const uint32_t jetzt = millis();
    taste();
    laune = min(100, laune + (charakter == 2 ? 8 : 5));   // Verspielt mag es mehr
    malGestreichelt++;
    spielen(KA_FREUEN, 1);
    // XP hoechstens alle 30 Sekunden:
    const bool gibtXp = !gestreichelt || jetzt - letztesStreicheln >= 30000;
    if (gibtXp) { gestreichelt = true; letztesStreicheln = jetzt; }
    ereignis(gibtXp ? 2 : 0, charakter == 3 ? "Hihi!" : "Das mag ich!");
    if (malGestreichelt >= 50) finden(6);
  }

  // Weckt Kruemel (beim Oeffnen der Seite und bei jeder Taste).
  // Nach laengerer Pause (>60 s) zaehlt es als Besuch -> kurze Begruessung.
  void taste() {
    const uint32_t jetzt = millis();
    const bool besuch = (jetzt - letzteTaste > 60000);
    letzteTaste = jetzt;
    if (anim == KA_SCHLAFEN) ruhe();
    if (besuch) begruessung();
  }

  // Immer aufrufen, auch wenn die Seite nicht offen ist.
  // Rueckgabe true: Seite neu zeichnen.
  bool takt() {
    const uint32_t jetzt = millis();
    if (jetzt - tSatt >= 180000) { tSatt = jetzt; if (satt) { satt--; geaendertAm(jetzt); neu = true; } }
    if (jetzt - tLaune >= (satt < 20 ? 120000UL : 240000UL)) {
      tLaune = jetzt; if (laune) { laune--; geaendertAm(jetzt); neu = true; }
    }
    if (offen && jetzt - geaendert >= 10000) speichern();   // schont den Flash

    if (spruch && jetzt - spruchAb >= 7000) { spruch = nullptr; neu = true; }

    // Ganz aus dem Bild gelaufen: kurz "weg", dann von einem Rand wieder rein.
    if (weg) {
      if (wegRichtung < 0) raumTakt(jetzt);          // Besuch im Trophaeenraum animieren
      if (jetzt >= wegBis) {
        const KruemelAnim &la = KRUEMEL_ANIM[KA_LAUFEN];
        // kommt auf der Seite zurueck, auf der er gegangen ist
        const bool vonLinks = wegRichtung < 0;
        richtung = vonLinks ? 1 : -1;
        posX = vonLinks ? -la.w : breite;
        weg = false; wandern = true; menueHinweis = false;
        spielen(KA_LAUFEN, (int)random(4, 8));
      } else {
        if (menueHinweis && jetzt - wegAb >= 2500) { menueHinweis = false; neu = true; }
        const bool r = neu; neu = false; return r;   // bleibt weg, nichts zu animieren
      }
    }

    // Autonom aufwachen: aufstehen, kurz etwas sagen, dann los(/raus)laufen.
    if (anim == KA_SCHLAFEN && schlafBis && (int32_t)(jetzt - schlafBis) >= 0) {
      schlafBis = 0;
      sagen("Hab geschlafen");
      losWandern();
    }

    if (anim == KA_IDLE) {
      if (jetzt - letzteTaste >= schlafNach()) {           // charakterabh. Einschlafzeit
        einschlafen("Ich bin müde.");
      } else if ((int32_t)(jetzt - naechsterEinfall) >= 0) {
        einfall();
      }
    }
    if (jetzt - bildAb >= KRUEMEL_ANIM[anim].ms) {
      bildAb = jetzt;
      neu = true;
      if (wandern && anim == KA_LAUFEN) {           // beim Laufen Position verschieben (langsam)
        posX += richtung * 5;
        const KruemelAnim &la = KRUEMEL_ANIM[KA_LAUFEN];
        if (posX < -la.w || posX > breite) {        // ganz raus -> kurz "weg", kommt wieder
          weg = true; wandern = false;
          wegRichtung = richtung; wegAb = jetzt;
          menueHinweis = richtung > 0;              // rechts raus -> "schaut sich das Menue an"
          wegBis = jetzt + random(3000, 7000);
          if (richtung < 0) { raumPhase = 0; wegBis = jetzt + 60000; }   // links raus: Raumbesuch bestimmt das Ende
        }
      }
      if (++bild >= KRUEMEL_ANIM[anim].bilder) {
        bild = 0;
        if (anim != KA_IDLE && anim != KA_SCHLAFEN && --runden <= 0) ruhe();
      }
    }
    const bool r = neu;
    neu = false;
    return r;
  }

  // --- Lauf-Gag: grosser Kruemel laeuft als Overlay durchs Bild ---------
  int     laufBreite() const { return KRUEMEL_ANIM[KA_LAUFEN].w; }
  int     laufHoehe()  const { return KRUEMEL_ANIM[KA_LAUFEN].h; }
  uint8_t laufBilder() const { return KRUEMEL_ANIM[KA_LAUFEN].bilder; }

  // Blendet EIN Lauf-Frame flackerfrei als Overlay ein: in Streifen wie menuEinblenden(),
  // jede Bildschirmregion wird nur EINMAL beschrieben. Ein eigenes Band dafuer kostete
  // dauerhaft 44 KB RAM - die fehlten Musik und Zweitbildschirm zusammen.
  void (*ueber)(M5Canvas &c, int y0) = nullptr;   // malt ueber die fertige Seite (szenen.h)
  // Ganze Seite streifenweise ausgeben, f(c, y0) fuellt jeden Streifen.
  template <class F> void streifenweise(M5GFX &disp, int ab, F f) {
    if (!bereit) return;
    for (int y0 = ab; y0 < HOEHE; y0 += STREIFEN_H) { f(*streifen, y0); streifen->pushSprite(&disp, 0, y0); }
  }
  void seiteZeigen(M5GFX &disp) {
    if (!bereit || !ueber) { stil::ausgeben(disp); return; }
    streifenweise(disp, 0, [this](M5Canvas &c, int y0) { stil::inStreifen(c, y0); ueber(c, y0); });
  }
  static const int LETZTER_STREIFEN = 108;
  static void sitzend(M5Canvas &c, int x, int oben, int y0) { figurMalen(c, KA_IDLE, 0, x, oben, y0); }
  void laufEinblenden(M5Canvas &hintergrund, M5GFX &disp, int x, uint8_t frame) {
    const KruemelAnim &a = KRUEMEL_ANIM[KA_LAUFEN];
    if (!bereit || frame >= a.bilder) { stil::ausgeben(disp); return; }
    M5Canvas &c = *streifen;
    for (int y0 = 0; y0 < HOEHE; y0 += STREIFEN_H) {
      stil::inStreifen(c, y0);
      if (ueber) ueber(c, y0);
      figurMalen(c, KA_LAUFEN, frame, x, HOEHE - a.h, y0);
      c.pushSprite(&disp, 0, y0);
    }
  }

  // --- Hauptmenue-Modus: Kruemel als Overlay direkt ins Menue-Bild zeichnen ---
  void menuBetreten() {                 // laeuft von einem Rand ins Bild
    const KruemelAnim &la = KRUEMEL_ANIM[KA_LAUFEN];
    const bool vonLinks = random(2);
    richtung = vonLinks ? 1 : -1;
    posX = vonLinks ? -la.w : breite;
    weg = false; wandern = true; schlafBis = 0;
    spielen(KA_LAUFEN, (int)random(5, 9));
    letzteTaste = millis();             // nicht sofort wieder einschlafen
  }
  bool        istWeg()     const { return weg; }
  bool        wegNachLinks() const { return weg && wegRichtung < 0; }   // -> Trophaeenraum
  const char *spruchText() const { return spruch; }
  // fuer den Zweitbildschirm
  uint32_t    spruchNummer() const { return spruch ? spruchAb : 0; }
  int         sattWert()   const { return satt; }
  int         launeWert()  const { return laune; }
  bool        schlaeft()   const { return anim == KA_SCHLAFEN; }
  uint8_t     figurArt()   const { return anim; }
  int         figurX()     const { return posX; }
  bool        figurRechts() const { return anim != KA_LAUFEN || richtung > 0; }
  uint32_t    figurAlter() const { return (uint32_t)bild * KRUEMEL_ANIM[anim].ms + (millis() - bildAb); }

  // Setzt die Menueseite + Kruemel + Sprechblase in EINEM 16-Bit-Canvas zusammen
  // und schiebt sie aufs Display (flackerfrei; die Menueseite ist 8-Bit, daher
  // nicht direkt beschreibbar). hintergrund = fertig gezeichnete Menueseite.
  // Der Menue-Canvas ist bildschirmgross (~65 KB): ausserhalb des Menues freigeben.
  void menuFreigeben() {}               // nichts mehr freizugeben (Streifen ist fest reserviert)
  // Menue + Kruemel + Sprechblase, in 5 Streifen wie die Buddy-Seite: jeder Streifen
  // wird im fest reservierten 13-KB-Puffer fertig zusammengesetzt und dann EINMAL
  // aufs Display geschickt -> kein Flackern, volle Farben, kein 65-KB-Block noetig
  // (der fehlte bei zerstueckeltem Speicher, dann lief Kruemel nicht mehr durchs Menue).
  void menuEinblenden(M5Canvas &hintergrund, M5GFX &disp, const char *text,
                      uint16_t blaseBg, uint16_t blaseFg) {
    if (!bereit) { stil::ausgeben(disp); return; }
    M5Canvas &c = *streifen;
    const int W = c.width();
    const KruemelAnim &a = KRUEMEL_ANIM[anim];
    int bw = 0, bx = 0;
    if (text && *text) {
      const int tw = textBreite(c, SCHRIFT_MITTEL, text) + 16;
      bw = tw < W - 8 ? tw : W - 8; bx = (W - bw) / 2;
    }
    const int by = 26;
    for (int y0 = 0; y0 < HOEHE; y0 += STREIFEN_H) {
      stil::inStreifen(c, y0);              // 1) Menue-Ausschnitt (8 -> 16 Bit)
      if (!weg) kruemel(c, posX - a.ox, HOEHE - a.h, y0, (anim == KA_LAUFEN && richtung < 0));   // 2) Kruemel
      if (bw) {                                        // 3) Sprechblase oben
        c.fillRoundRect(bx, by - y0, bw, 22, 5, blaseBg);
        c.drawRoundRect(bx, by - y0, bw, 22, 5, c.color565(43, 47, 56));
        textLinks(c, SCHRIFT_MITTEL, text, bx + 8, by + 16 - y0, blaseFg);
      }
      c.pushSprite(&disp, 0, y0);                      // 4) Streifen einmal aufs Display
    }
  }

  void zeichnen(uint16_t hg, uint16_t text, uint16_t info) {
    if (!bereit) return;
    M5Canvas &c = *streifen;
    const int W = c.width();
    const KruemelAnim &a = KRUEMEL_ANIM[anim];
    for (int y0 = 0; y0 < HOEHE; y0 += STREIFEN_H) {
      fensterHintergrund(c, y0, W);                 // gemuetliches Zimmer VOR allem
      // Oben ist nur bei den niedrigen Animationen Platz:
      if (a.h <= 105) {
        if (spruch) schattenText(c, SCHRIFT_MITTEL, spruch, 6, 20 - y0, text);
        else schattenText(c, SCHRIFT_KLEIN, T("F füttern  S streicheln  Ent Raum", "F feed  S pet  Ent room"), max(1, min(6, W - 1 - textBreite(c, SCHRIFT_KLEIN, T("F füttern  S streicheln  Ent Raum", "F feed  S pet  Ent room")))), 16 - y0, hex(0xC3CDE0));
        // schmale EXP-Leiste direkt unter dem Text, ganz links
        schattenText(c, SCHRIFT_KLEIN, "exp", 6, 33 - y0, hex(0xC3CDE0));
        leiste(c, y0, 32, 25, 90, 8, expProzent() * 10, 0xFFE58C, 0xD9960A);
      }
      char t[16];
      const int x = W - 75;
      schattenText(c, SCHRIFT_MITTEL, "Krümel", x, 46 - y0, hex(0xFFE58C));
      snprintf(t, sizeof t, "Lv %d", level());
      schattenText(c, SCHRIFT_MITTEL, t, x, 65 - y0, text);
      balken(c, y0, T("Satt", "Food"), satt, x, 84, text);
      balken(c, y0, T("Laune", "Mood"), laune, x, 113, text);
      // Kruemel steht immer vorn, die Werte liegen dahinter:
      if (!weg) kruemel(c, posX - a.ox, HOEHE - a.h, y0, (anim == KA_LAUFEN && richtung < 0));
      if (weg && menueHinweis) {                    // rechts rausgelaufen: kurze Einblendung
        const char *z1 = T("Krümel möchte sich", "Krümel wants to"), *z2 = T("das Menü ansehen.", "see the menu.");
        const int w1 = textBreite(c, SCHRIFT_MITTEL, z1), w2 = textBreite(c, SCHRIFT_MITTEL, z2);
        const int bw = max(w1, w2) + 24, bx = (W - bw) / 2, by = 44;
        tafel(c, y0, bx, by, bw, 46, 6, true);
        textLinks(c, SCHRIFT_MITTEL, z1, (W - w1) / 2, by + 19 - y0, text);
        textLinks(c, SCHRIFT_MITTEL, z2, (W - w2) / 2, by + 38 - y0, text);
      }
      c.pushSprite(0, y0);
    }
  }

  // Trophaeenraum: Regale mit einer Trophaee je Bereich, die mit dem
  // Bereichs-Level waechst (gesperrt = blasser Umriss). Gleicher Streifen-Puffer.
  void raumZeichnen(uint16_t hg, uint16_t text, uint16_t info, int wahl) {
    if (!bereit) return;
    M5Canvas &c = *streifen;
    const int W = c.width();
    const uint16_t gelb  = c.color565(250, 204, 21);
    const uint16_t weiss = c.color565(240, 242, 246);
    const uint16_t blau  = c.color565(78, 118, 176);           // Sterne + Pfoten
    const uint16_t hinweis = c.color565(128, 150, 190);
    char kopf[22];
    snprintf(kopf, sizeof kopf, T("Trophäen %d/%d", "Trophies %d/%d"), trophaeen(), (int)B_ANZ);
    static const int SPALTE[4] = { 42, 94, 146, 198 };          // Pokal-Mitten
    static const int OBEN[2]   = { 33, 70 };                    // Pokal-Oberkante je Regal
    const int tw = textBreite(c, SCHRIFT_GROSS, kopf);
    const char *fuss = kammerOffen() ? T("Pfeile Ent fragen  Tab Kammer", "Arrows Ent ask  Tab vault") : T("Pfeile Enter fragt Krümel ESC", "Arrows Enter asks Krümel ESC");
    const int fw = textBreite(c, SCHRIFT_KLEIN, fuss);
    for (int y0 = 0; y0 < HOEHE; y0 += STREIFEN_H) {
      raumHintergrund(c, y0, W);                               // Holzregal
      // Kopf: Titel mittig, links/rechts je ein Stern
      schattenText(c, SCHRIFT_GROSS, kopf, (W - tw) / 2, 19 - y0, weiss);
      for (int s = -1; s <= 1; s += 2) { stern(c, W / 2 + s * (tw / 2 + 16) + 1, 12 - y0, 8, hex(0x0A1124)); stern(c, W / 2 + s * (tw / 2 + 16), 11 - y0, 8, hex(0xE8A81A)); stern(c, W / 2 + s * (tw / 2 + 16), 10 - y0, 5, hex(0xFFE58C)); }
      for (int r = 0; r < 2; r++) {
        for (int ci = 0; ci < 4; ci++) {
          const int b = r * 4 + ci, cx = SPALTE[ci], top = OBEN[r];
          const int st = bereichLevel(b);
          if (st >= 1) {                                       // Strahler und Schatten
            licht(c, y0, cx, top + 8, 27, 20, 58, 44, 18, 17, 223, r ? 64 : 30, r ? 95 : 58);
            c.fillEllipse(cx, top + 22 - y0, 10, 2, hex(0x2A170A));
            pokal(c, cx, top - y0, st);
          }
          // Namensschild (dunkle Pille) unten am Pokal, liegt auf dem Regalbrett
          const int nw = textBreite(c, SCHRIFT_KLEIN, BEREICH_NAME[b]);
          const int pw = max(30, nw + 12), py = top + 22;
          verlauf(c, y0, cx - pw / 2, py, pw, 12, st >= 1 ? 0xE3A61A : 0x59657F, st >= 1 ? 0x7A5306 : 0x2E3546, 4);
          verlauf(c, y0, cx - pw / 2 + 1, py + 1, pw - 2, 10, 0x26345A, 0x0F172A, 3);
          textLinks(c, SCHRIFT_KLEIN, BEREICH_NAME[b], cx - nw / 2, py + 9 - y0,
                    st >= 1 ? weiss : c.color565(170, 176, 188));
          if (b == wahl) {                                     // Auswahl: gelber Rahmen + Funkeln
            c.drawRoundRect(cx - 26, top - 5 - y0, 52, 41, 6, hex(0x7A5306));
            c.drawRoundRect(cx - 25, top - 4 - y0, 50, 39, 5, hex(0xFFDB66));
            c.drawRoundRect(cx - 24, top - 3 - y0, 48, 37, 4, hex(0xE8A81A));
            c.drawLine(cx - 18, top - y0,     cx - 16, top + 2 - y0, weiss);
            c.drawLine(cx - 14, top - 2 - y0, cx - 14, top + 1 - y0, weiss);
            c.drawLine(cx - 20, top + 4 - y0, cx - 17, top + 4 - y0, weiss);
          }
        }
      }
      // Fuss: Hinweis mittig, links/rechts je eine Pfote
      Buddy::fuss(c, y0, kammerOffen() ? T(", /  Enter fragen  Tab Kammer", ", /  Enter ask  Tab vault") : T(", / wählen  Enter fragen  ESC", ", / select  Enter ask  ESC"), 0x0A1124, 0x9DB0D6);
      // Kruemel schaut von rechts herein (vor dem Regal, unten buendig)
      if (weg && wegRichtung < 0 && raumPhase >= 1 && raumPhase <= 3) {
        const KruemelAnim &la = KRUEMEL_ANIM[KA_LAUFEN];
        kruemel(c, raumX - la.ox, HOEHE - la.h, y0, raumPhase < 3);
      }
      c.pushSprite(0, y0);
    }
  }

  // "Krümel fragen": scrollbare, wortumgebrochene Hilfe zu einem Bereich.
  // Stufe waechst den Text: Bronze = BEREICH_TIPP, +Silber = BEREICH_INFO,
  // +Gold = BEREICH_PROFI (je mit Leerzeile getrennt). Zubehoer-Satz ("Braucht
  // ...") gelb, Tasten-Satz grau. Siehe ui/kruemel_hilfe_vorschau.html.
  void fragenReset() { fragenScroll = 0; }
  void fragenBlaettern(int d) {
    fragenScroll += d;
    if (fragenScroll < 0) fragenScroll = 0;
    if (fragenScroll > fragenMaxScroll) fragenScroll = fragenMaxScroll;
  }
  void fragenZeichnen(uint16_t hg, uint16_t text, uint16_t info, int b) {
    if (!bereit) return;
    M5Canvas &c = *streifen;
    const int W = c.width();
    const int st = bereichLevel(b);
    const uint16_t gelb  = c.color565(240, 200, 40);
    const uint16_t stCol = st >= 3 ? c.color565(244, 192, 30)     // Gold
                         : st >= 2 ? c.color565(200, 205, 214)    // Silber
                         :           c.color565(201, 138, 58);    // Bronze

    // Hilfetext je Stufe zu umgebrochenen, farbigen Zeilen aufbauen (einmal).
    const int maxW = W - 22, MAXN = 48;
    String  zeilen[MAXN];
    uint16_t farben[MAXN];
    int n = 0;
    if (st >= 1) umbruchAnfuegen(c, BEREICH_TIPP[b], text, gelb, info, maxW, zeilen, farben, n, MAXN);
    if (st >= 2) { if (n < MAXN) { zeilen[n] = ""; farben[n] = info; n++; }
                   umbruchAnfuegen(c, BEREICH_INFO[b], text, gelb, info, maxW, zeilen, farben, n, MAXN); }
    if (st >= 3) { if (n < MAXN) { zeilen[n] = ""; farben[n] = info; n++; }
                   umbruchAnfuegen(c, BEREICH_PROFI[b], text, gelb, info, maxW, zeilen, farben, n, MAXN); }

    const int sichtbar = 6, lineH = 14, startY = 42;
    fragenMaxScroll = (n > sichtbar) ? n - sichtbar : 0;
    if (fragenScroll > fragenMaxScroll) fragenScroll = fragenMaxScroll;
    if (fragenScroll < 0) fragenScroll = 0;

    const int hw = textBreite(c, SCHRIFT_MITTEL, BEREICH_NAME[b]);
    const int dw = textBreite(c, SCHRIFT_MITTEL, " - ");
    for (int y0 = 0; y0 < HOEHE; y0 += STREIFEN_H) {
      Buddy::kopf(c, y0);
      tafel(c, y0, 3, 28, W - 6, 89, 6);
      // Kopf: Pokal + "Bereich - Stufe" (Stufe in Stufen-Farbe)
      miniPokal(c, 15, 6 - y0, st >= 1 ? stCol : info);
      textLinks(c, SCHRIFT_MITTEL, BEREICH_NAME[b], 30, 18 - y0, 0xFFFF);
      textLinks(c, SCHRIFT_MITTEL, " - ", 30 + hw, 18 - y0, hex(0xC3CDE0));
      textLinks(c, SCHRIFT_MITTEL, STUFE_NAME[st], 30 + hw + dw, 18 - y0, st >= 1 ? stCol : info);

      if (st <= 0) {
        textLinks(c, SCHRIFT_KLEIN, T("Krümel war hier noch nicht.", "Krümel hasn't been here yet."), 8, 44 - y0, info);
        textLinks(c, SCHRIFT_KLEIN, T("Schau mal vorbei - dann", "Visit it - then"), 8, 60 - y0, info);
        textLinks(c, SCHRIFT_KLEIN, T("erzählt er dir mehr!", "he tells you more!"), 8, 76 - y0, info);
      } else {
        for (int i = 0; i < sichtbar; i++) {                       // Scroll-Fenster
          const int li = fragenScroll + i;
          if (li >= n) break;
          if (zeilen[li].length())
            textLinks(c, SCHRIFT_KLEIN, zeilen[li].c_str(), 8, startY + i * lineH - y0, farben[li]);
        }
        if (n > sichtbar) {                                        // Scrollbalken rechts
          const int trackX = W - 9, trackY = 34, trackH = 76;
          c.fillRect(trackX, trackY - y0, 3, trackH, hex(0x0A1020));
          int thumbH = trackH * sichtbar / n; if (thumbH < 8) thumbH = 8;
          const int tY = trackY + (trackH - thumbH) * fragenScroll
                         / (fragenMaxScroll > 0 ? fragenMaxScroll : 1);
          verlauf(c, y0, trackX, tY, 3, thumbH, 0xFFE58C, 0xE39F0A);
        }
      }
      Buddy::fuss(c, y0, T("; . scrollen   ESC zurück", "; . scroll   ESC back"), 0x080D1A, 0x9DA6BA);
      c.pushSprite(0, y0);
    }
  }

  // ---------- Licht, Schatten und Verlaeufe (direkt im 16-Bit-Streifen) ----------
  static int raster4(int x, int y) { static const uint8_t R[16] = { 0,8,2,10, 12,4,14,6, 3,11,1,9, 15,7,13,5 }; return R[(y & 3) << 2 | (x & 3)]; }
  static uint16_t dreh(uint16_t v) { return (uint16_t)(v << 8 | v >> 8); }
  static uint8_t teil(uint32_t f, int s) { return (uint8_t)(f >> s); }
  // Flaeche mit Verlauf von oben nach unten (Farben 0xRRGGBB), feines Raster gegen Streifen, r = runde Ecken.
  static void verlauf(M5Canvas &c, int y0, int x, int y, int w, int h, uint32_t oben, uint32_t unten, int r = 0) {
    uint16_t *px = (uint16_t *)c.getBuffer(); const int B = c.width(), HS = c.height();
    for (int j = max(0, y0 - y); j < h && y + j - y0 < HS; j++) {
      const int t = h > 1 ? j * 256 / (h - 1) : 0;
      int v[3]; for (int k = 0; k < 3; k++) { const int a = teil(oben, 16 - 8 * k), e = teil(unten, 16 - 8 * k); v[k] = a * 16 + (e - a) * t / 16; }
      int ein = 0;
      const int rand = min(j, h - 1 - j);
      if (rand < r) { const int d = r - rand; while (ein < r && (r - ein) * (r - ein) + d * d > r * r + r) ein++; }
      uint16_t *z = px + (y + j - y0) * B;
      for (int i = max(ein, -x); i < w - ein && x + i < B; i++) {
        const int d = raster4(x + i, y + j);
        z[x + i] = dreh(min(31, (v[0] + d * 8) >> 7) << 11 | min(63, (v[1] + d * 4) >> 6) << 5 | min(31, (v[2] + d * 8) >> 7));
      }
    }
  }
  // Weiches Licht (positive Werte) oder weicher Schatten (negative), Ellipse um cx/cy.
  static void licht(M5Canvas &c, int y0, int cx, int cy, int rx, int ry, int r, int g, int b, int xVon = 0, int xBis = 240, int yVon = 0, int yBis = 135) {
    uint16_t *px = (uint16_t *)c.getBuffer(); const int B = c.width(), HS = c.height();
    for (int y = max(max(yVon, cy - ry), y0); y < min(min(yBis, cy + ry + 1), y0 + HS); y++) {
      const int dy = (y - cy) * 256 / ry, dy2 = dy * dy >> 8;
      uint16_t *z = px + (y - y0) * B;
      for (int x = max(xVon, cx - rx); x < min(xBis, cx + rx + 1); x++) {
        const int dx = (x - cx) * 256 / rx, d = (dx * dx >> 8) + dy2;
        if (d >= 256) continue;
        const int f = (256 - d) * (256 - d) >> 8, t = raster4(x, y);
        const uint16_t v = dreh(z[x]);
        const int R = constrain((v >> 11) + ((r * f / 32 + t * 4) >> 6), 0, 31), G = constrain((v >> 5 & 63) + ((g * f / 32 + t * 2) >> 5), 0, 63), Bl = constrain((v & 31) + ((b * f / 32 + t * 4) >> 6), 0, 31);
        z[x] = dreh(R << 11 | G << 5 | Bl);
      }
    }
  }
  static uint16_t hex(uint32_t f) { return M5Canvas::color565(teil(f, 16), teil(f, 8), teil(f, 0)); }
  // Tafel im Look der Menues: Schatten, Rand mit Verlauf, dunkelblaue Flaeche, Lichtkante.
  static void tafel(M5Canvas &c, int y0, int x, int y, int w, int h, int r, bool gold = false) {
    verlauf(c, y0, x + 1, y + 2, w, h, 0x04060C, 0x04060C, r);
    verlauf(c, y0, x, y, w, h, gold ? 0xFFE58C : 0x9A8B5E, gold ? 0xB87C06 : 0x514522, r);
    verlauf(c, y0, x + 1, y + 1, w - 2, h - 2, 0x26345A, 0x0F172A, r - 1);
    c.drawFastHLine(x + r, y + 1 - y0, w - 2 * r, hex(0x4A5E8C));
  }
  static void goldrahmen(M5Canvas &c, int y0, int x, int y, int w, int h, int r) {
    licht(c, y0, x + w / 2, y + h / 2, w, h, 46, 34, 4);
    c.drawRoundRect(x - 1, y - 1 - y0, w + 2, h + 2, r + 1, hex(0x7A5306));
    c.drawRoundRect(x, y - y0, w, h, r, hex(0xFFDB66));
    c.drawRoundRect(x + 1, y + 1 - y0, w - 2, h - 2, r - 1, hex(0xE8A81A));
  }
  static void schattenText(M5Canvas &c, const Schrift &s, const char *t, int x, int y, uint16_t f) {
    textLinks(c, s, t, x + 1, y + 1, 0x0000); textLinks(c, s, t, x, y, f);
  }
  // Leiste mit Verlauf, voll in Promille.
  static void leiste(M5Canvas &c, int y0, int x, int y, int w, int h, int voll, uint32_t o, uint32_t u) {
    verlauf(c, y0, x, y, w, h, 0x060A14, 0x1C2742, h / 2);
    const int b = (w - 2) * constrain(voll, 0, 1000) / 1000;
    if (b > 3) { verlauf(c, y0, x + 1, y + 1, b, h - 2, o, u, (h - 2) / 2); }
  }
  // Fusszeile mit Tastenkappen, mittig.
  static void fuss(M5Canvas &c, int y0, const char *hilfe, uint32_t grund, uint32_t text) {
    if (y0 + c.height() < 117) return;
    verlauf(c, y0, 0, 118, 240, 17, grund, grund);
    std::vector<stil::FussTeil> t = stil::fussTeile(hilfe);
    int eng = 0; auto breit = [&]() { int w = 0; for (auto &p : t) w += textBreite(c, SCHRIFT_KLEIN, p.text.c_str()) + (p.taste ? 8 - 2 * eng : 0) + (p.taste ? 3 : 7) - eng; return w; };
    if (breit() > 232) eng = 1;
    int x = max(4, (240 - breit()) / 2);
    for (auto &p : t) {
      const int w = textBreite(c, SCHRIFT_KLEIN, p.text.c_str());
      if (p.taste) {
        const int r = 4 - eng;
        verlauf(c, y0, x, 119, w + 2 * r, 14, 0x6F7789, 0x2E3546, 3); verlauf(c, y0, x + 1, 120, w + 2 * r - 2, 11, 0x222F4E, 0x121A2F, 2);
        textLinks(c, SCHRIFT_KLEIN, p.text.c_str(), x + r, 130 - y0, 0xFFFF); x += w + 2 * r + 3 - eng;
      } else { textLinks(c, SCHRIFT_KLEIN, p.text.c_str(), x, 130 - y0, hex(text)); x += w + 7 - eng; }
    }
  }
  // Kopf wie auf den Menueseiten.
  static void kopf(M5Canvas &c, int y0) {
    verlauf(c, y0, 0, 0, 240, 135, 0x0D1528, 0x080D1A);
    verlauf(c, y0, 0, 0, 240, 24, 0x2C5191, 0x162B52);
    c.drawFastHLine(0, -y0, 240, hex(0x5C82C4));
    c.fillRect(0, 24 - y0, 240, 2, hex(0xE3A61A));
  }

private:
  // Haengt den wortumgebrochenen Absatz als farbige Zeilen an. Farbe je Wort:
  // Standard = basis, ab "Braucht" gelb (Zubehoer), ab "Tasten:" grau; bei
  // Farbwechsel beginnt eine neue Zeile, damit jede Zeile einfarbig bleibt.
  void umbruchAnfuegen(M5Canvas &c, const char *p, uint16_t basis, uint16_t gelb,
                       uint16_t grau, int maxW, String zeilen[], uint16_t farben[],
                       int &n, int maxN) {
    String p2 = String(p), zeile = "";
    uint16_t col = basis, zcol = basis;
    const int len = p2.length();
    int i = 0;
    while (i < len) {
      while (i < len && p2[i] == ' ') i++;
      const int start = i;
      while (i < len && p2[i] != ' ') i++;
      if (i <= start) break;
      const String w = p2.substring(start, i);
      if (w == "Braucht" || w == "Needs") col = gelb;
      else if (w.startsWith("Tasten:") || w.startsWith("Keys:")) col = grau;
      if (zeile.length() && col != zcol) {                         // Farbwechsel -> Umbruch
        if (n < maxN) { zeilen[n] = zeile; farben[n] = zcol; n++; }
        zeile = "";
      }
      if (zeile.length() == 0) zcol = col;
      const String test = zeile.length() ? zeile + " " + w : w;
      if (textBreite(c, SCHRIFT_KLEIN, test.c_str()) <= maxW) {
        zeile = test;
      } else {
        if (zeile.length() && n < maxN) { zeilen[n] = zeile; farben[n] = zcol; n++; }
        zeile = w; zcol = col;
      }
    }
    if (zeile.length() && n < maxN) { zeilen[n] = zeile; farben[n] = zcol; n++; }
  }

  // Kleiner Pokal fuer die Kopfzeile (topY = obere Kante, schon mit - y0).
  void miniPokal(M5Canvas &c, int cx, int topY, uint16_t col) {
    c.fillRect(cx - 5, topY, 10, 5, col);                              // Schale oben
    c.fillTriangle(cx - 5, topY + 5, cx + 5, topY + 5, cx, topY + 9, col); // Schale unten
    c.drawCircle(cx - 6, topY + 2, 2, col);                            // Henkel links
    c.drawCircle(cx + 6, topY + 2, 2, col);                            // Henkel rechts
    c.fillRect(cx - 1, topY + 9, 2, 3, col);                           // Stiel
    c.fillRect(cx - 4, topY + 12, 8, 2, col);                          // Fuss
  }

  static const int STREIFEN_H = 27, HOEHE = 135;   // 5 Streifen
  M5Canvas *streifen = nullptr;
  Preferences *sp = nullptr;
  bool bereit = false, neu = true, offen = false, gestreichelt = false;
  int satt = 70, laune = 70, runden = 0;
  uint32_t xp = 0;
  uint16_t bereichXp[B_ANZ] = {0};     // getrennte XP je Bereich (Trophaeen + Tipps)
  uint8_t  charakter = 0;              // 0 Neugierig, 1 Gemütlich, 2 Verspielt, 3 Frech (fest)
  uint16_t besuche = 0, malGefuettert = 0, malGestreichelt = 0;
  int      fragenScroll = 0, fragenMaxScroll = 0;   // Scroll-Stand der Hilfeseite
  int      breite = 240, posX = 25;   // Wandern auf der Buddy-Seite
  int8_t   richtung = 1;              // 1 = nach rechts, -1 = nach links (dann gespiegelt)
  bool     wandern = false;
  bool     weg = false;              // ganz aus dem Bild gelaufen (kommt gleich wieder)
  int8_t   wegRichtung = 1;          // in welche Richtung er rausgelaufen ist
  uint32_t wegAb = 0;                // seit wann weg
  bool     menueHinweis = false;     // Einblendung "Kruemel sieht sich das Menue an"
  // Raumbesuch: Kruemel ist links aus dem Zimmer gegangen = kommt im Trophaeenraum
  // von RECHTS herein (raeumlich stimmig), schaut sich um, geht wieder rechts raus
  // und taucht dann im Zimmer links wieder auf.
  // Phase 0 warten, 1 reinlaufen, 2 stehen/schauen, 3 rauslaufen, 4 fertig.
  uint8_t  raumPhase = 4;
  int      raumX = 240;              // linke Sprite-Kante im Raum
  uint32_t raumAb = 0, raumStand = 0;

  void raumTakt(uint32_t jetzt) {
    if (raumPhase >= 4) return;
    const KruemelAnim &la = KRUEMEL_ANIM[KA_LAUFEN];
    if (jetzt - raumAb < la.ms) return;
    raumAb = jetzt;
    switch (raumPhase) {
      case 0:
        if (jetzt - wegAb >= 700) { raumPhase = 1; raumX = breite; anim = KA_LAUFEN; bild = 0; }
        return;
      case 1:                                         // reinlaufen bis Kopf + Vorderkoerper drin
        raumX -= 5; bild = (bild + 1) % la.bilder;
        if (raumX <= breite - 95) { raumX = breite - 95; raumPhase = 2; raumStand = jetzt; bild = 0; }
        break;
      case 2:                                         // stehen und die Pokale anschauen
        if (jetzt - raumStand >= 3000) raumPhase = 3;
        else return;
        break;
      case 3:                                         // umdrehen und wieder raus
        raumX += 5; bild = (bild + 1) % la.bilder;
        if (raumX >= breite) { raumPhase = 4; wegBis = jetzt + 400; }
        break;
    }
    neu = true;
  }

  uint32_t wegBis = 0;
  uint32_t schlafBis = 0;            // autonomes Aufwachen ("Hab geschlafen") - 0 = nicht autonom
  uint8_t anim = KA_IDLE, bild = 0;
  const char *spruch = nullptr;
  uint32_t bildAb = 0, spruchAb = 0, letzteTaste = 0, naechsterEinfall = 0;
  uint32_t tSatt = 0, tLaune = 0, geaendert = 0, letztesStreicheln = 0;

  void sagen(const char *t) { spruch = t; spruchAb = millis(); neu = true; }
  void spielen(uint8_t welche, int wieOft) {
    if (welche == KA_PIEPSEN && piepst) piepst();
    anim = welche; runden = wieOft; bild = 0; bildAb = millis(); neu = true;
  }
  void ruhe() {
    anim = KA_IDLE; bild = 0; bildAb = millis(); neu = true;
    wandern = false; schlafBis = 0;
    naechsterEinfall = millis() + random(15000, 40000);
  }

  // Einschlafen mit Spruch und autonomer Weckzeit (dann "Hab geschlafen" + weglaufen).
  void einschlafen(const char *t) {
    anim = KA_SCHLAFEN; bild = 0; bildAb = millis(); neu = true;
    wandern = false;
    schlafBis = millis() + random(8000, 16000);
    if (t) sagen(t);
  }

  // Startet einen kleinen Spaziergang (gespiegelt in die gewaehlte Richtung).
  void losWandern() {
    richtung = (random(2) ? 1 : -1);
    wandern = true;
    spielen(KA_LAUFEN, (int)random(3, 7));   // mehrere Runden laufen
  }
  void geaendertAm(uint32_t t) { if (!offen) { offen = true; geaendert = t; } }
  void speichern() {
    offen = false;
    sp->putInt("b_satt", satt);
    sp->putInt("b_laune", laune);
    sp->putUInt("b_xp", xp);
    sp->putUShort("b_bes", besuche);        // charakter wird nur einmal beim Start gespeichert
    sp->putUShort("b_fut", malGefuettert);
    sp->putUShort("b_str", malGestreichelt);
    sp->putBytes("b_areas", bereichXp, sizeof bereichXp);
  }

  // Charakterabhaengige Einschlafzeit (Gemuetlich schlaeft am fruehesten).
  uint32_t schlafNach() const {
    static const uint32_t s[4] = { 150000UL, 90000UL, 170000UL, 140000UL };
    return s[charakter];
  }

  // Kurze Begruessung bei einem Besuch (nach >60 s Pause).
  void begruessung() {
    besuche++;
    geaendertAm(millis());
    const int l = level();
    if (l < 3 && random(100) < 50) {      // noch schuechtern (gleichberechtigt mit den bisherigen Gruessen)
      static const char *s[4] = { "Ähm... hallo.", "Oh! Du bist's.", "*versteckt sich*", "H-hallo?" };
      sagen(s[random(4)]);
      return;
    }
    spielen(KA_FREUEN, 1);
    const int h = stunde ? stunde() : -1;
    if (l >= 3 && h >= 0 && random(100) < 50) {   // ab Level 3: oft passend zur Tageszeit
      sagen(h >= 5 && h < 11 ? "Guten Morgen!" : h < 14 && h >= 11 ? "Mahlzeit!"
          : h >= 14 && h < 18 ? "Schön, du bist da!" : h >= 18 && h < 22 ? "Guten Abend!" : "Noch wach?");
      return;
    }
    if (besuche <= 1 || random(100) < 40) {
      static const char *g[4] = { "Hallo! Neugierig?", "Hallo, gemütlich hier.",
                                  "Hallo! Spielen wir?", "Na endlich, hallo!" };
      sagen(g[charakter]);
    } else sagen("Hallo!");
  }

  // Gelegentlicher Einfall: zustands- UND charakterabhaengig, nur vorhandene Anims.
  void einfall() {
    static const uint32_t bereich[4][2] = {           // min/max ms bis zum naechsten Einfall
      { 14000, 34000 }, { 25000, 55000 }, { 12000, 30000 }, { 13000, 32000 } };
    naechsterEinfall = millis() + random(bereich[charakter][0], bereich[charakter][1]);
    if (satt < 30)  { spielen(KA_PIEPSEN, 2); sagen("Ich habe Hunger!"); return; }
    if (laune < 35) { spielen(KA_PIEPSEN, 1); sagen(charakter == 3 ? "Mir ist langweilig!" : "Streichelst du mich?"); return; }
    if (random(100) < 15) { einschlafen(charakter == 1 ? "Ich döse etwas." : "Kurzes Nickerchen."); return; }
    const int l = level();
    if (l < 3 && random(100) < 35) {      // schuechtern, im Wechsel mit den bisherigen Einfaellen
      static const char *s[4] = { "Psst...", "*lugt hervor*", "Ich trau mich nicht.", "Bin ganz leise." };
      sagen(s[random(4)]); neu = true;
      return;
    }
    if (l >= 5 && random(100) < 40) {     // ab Level 5: Unsinn, gleichberechtigt mit den bisherigen
      switch (random(8)) {
        case 0: spielen(KA_FREUEN, 3);  sagen("Popcorn-Sprung!"); break;
        case 1: sagen("*rennt im Kreis*"); losWandern(); break;
        case 2: spielen(KA_KAUEN, 2);   sagen("Kabelsalat? Lecker!"); break;
        case 3: sagen("Ich bin ein Router!"); neu = true; break;
        case 4: spielen(KA_PIEPSEN, 1); sagen("Piep! Funkspruch!"); break;
        case 5: sagen("Ich zähl Pixel..."); neu = true; break;
        case 6: sagen("Wo ist meine Gurke?"); neu = true; break;
        default: spielen(KA_FREUEN, 1); sagen("Ich drück Tasten!"); break;
      }
      return;
    }
    const int r = random(100);
    switch (charakter) {
      case 0:                                          // Neugierig: schauen / umherlaufen
        if (r < 45)      { sagen("Was machst du?"); neu = true; }
        else if (r < 80) { sagen("Ich schau mich um."); losWandern(); }
        else             { spielen(KA_FREUEN, 1); sagen("Oh, was ist das?"); }
        break;
      case 1:                                          // Gemuetlich: doest, selten freuen
        if (r < 35)      { einschlafen("Ich döse etwas."); }
        else if (r < 70) { sagen("Alles ruhig."); neu = true; }
        else             { spielen(KA_FREUEN, 1); }
        break;
      case 2:                                          // Verspielt: huepfen / herumlaufen
        if (r < 60)      { spielen(KA_FREUEN, 1); sagen("Nochmal spielen?"); }
        else             { sagen("Hui!"); losWandern(); }
        break;
      default:                                         // Frech: kleiner Unsinn (dezent)
        if (r < 45)      { spielen(KA_PIEPSEN, 1); sagen("Hihi!"); }
        else if (r < 80) { sagen("Fang mich!"); losWandern(); }
        else             { spielen(KA_FREUEN, 1); sagen("Überraschung!"); }
    }
  }

  static void balken(M5Canvas &c, int y0, const char *name, int wert, int x, int y, uint16_t f) {
    schattenText(c, SCHRIFT_MITTEL, name, x, y - y0, f);
    leiste(c, y0, x, y + 4, 62, 9, wert * 10, wert < 30 ? 0xFF8A78 : 0x8BE58F, wert < 30 ? 0xB0241A : 0x23934A);
  }

  // Ein Pokal, der auf dem Regal (baseY) steht; stufe 0 = gesperrt, 1..3 waechst.
  // Flaechiger Hintergrund fuer das Buddy-Fenster (gemuetliches Zimmer).
  // Absolute y, im Streifen-Renderer mit "- y0" (Canvas clippt selbst).
  // Siehe ui/buddy_vorschau.html + UI-SPEC "Kruemel-Hintergruende".
  void fensterHintergrund(M5Canvas &c, int y0, int W) {
    verlauf(c, y0, 0, 0, W, 106, 0x1D2A4E, 0x111A33);                     // Wand
    for (int x = 12; x < W; x += 24) c.drawFastVLine(x, -y0, 106, hex(0x1B2745));   // Tapete
    verlauf(c, y0, 0, 104, W, 7, 0x6B4E33, 0x3E2B1B);                     // Fussleiste
    c.drawFastHLine(0, 104 - y0, W, hex(0x8F6C48));
    verlauf(c, y0, 0, 111, W, 24, 0x6A4A2C, 0x35230F);                    // Dielen, perspektivisch
    static const int16_t FUGE[7][2] = { {-6,-50}, {38,14}, {80,72}, {122,128}, {164,186}, {206,244}, {246,300} };
    for (auto &f : FUGE) c.drawLine(f[0], 111 - y0, f[1], 135 - y0, hex(0x2C1D0F));
    c.drawFastHLine(0, 111 - y0, W, hex(0x241709));
    // Fenster: Nachthimmel, Mond, Sterne, Holzrahmen, Sims
    licht(c, y0, 36, 64, 74, 62, 10, 20, 46);
    verlauf(c, y0, 7, 39, 58, 50, 0x8A6844, 0x4B3420, 3);
    verlauf(c, y0, 11, 43, 50, 42, 0x0C1B45, 0x3B5C96);
    licht(c, y0, 50, 53, 24, 20, 60, 56, 40, 11, 61, 43, 85);
    c.fillCircle(50, 53 - y0, 6, hex(0xF6E7B4)); c.fillCircle(48, 51 - y0, 1, hex(0xDCC98C)); c.fillCircle(52, 55 - y0, 1, hex(0xDCC98C));
    static const uint8_t ST[7][2] = { {16,48}, {23,55}, {30,47}, {18,69}, {28,74}, {44,71}, {55,76} };
    for (int i = 0; i < 7; i++) c.drawPixel(ST[i][0], ST[i][1] - y0, hex(i & 1 ? 0xB9C8EA : 0xFFFFFF));
    c.fillEllipse(24, 88 - y0, 16, 8, hex(0x1A2C4E)); c.fillEllipse(50, 88 - y0, 14, 6, hex(0x16264A));   // Huegel
    c.fillRect(35, 43 - y0, 3, 42, hex(0x6E5033)); c.drawFastVLine(35, 43 - y0, 42, hex(0x97744E));
    c.fillRect(11, 63 - y0, 50, 3, hex(0x6E5033)); c.drawFastHLine(11, 63 - y0, 50, hex(0x97744E));
    c.drawFastHLine(9, 39 - y0, 54, hex(0xB08A5E));
    verlauf(c, y0, 3, 86, 66, 6, 0xA27C52, 0x5A3F27, 2);
    // Wandbild mit Herz
    licht(c, y0, 114, 58, 28, 22, -22, -22, -22);
    verlauf(c, y0, 96, 38, 34, 27, 0xE8BE58, 0x8A6014, 2);
    verlauf(c, y0, 99, 41, 28, 21, 0x2B4474, 0x14233F);
    const uint16_t herz = hex(0xF0605C);
    c.fillCircle(110, 49 - y0, 4, herz); c.fillCircle(116, 49 - y0, 4, herz); c.fillTriangle(106, 51 - y0, 120, 51 - y0, 113, 59 - y0, herz);
    c.fillCircle(109, 48 - y0, 1, hex(0xFFC4BC));
    // Teppich mit Ringen
    licht(c, y0, 80, 128, 72, 11, -26, -22, -16);
    c.fillEllipse(78, 125 - y0, 64, 8, hex(0x8D3540)); c.fillEllipse(78, 125 - y0, 58, 6, hex(0xD9A54A)); c.fillEllipse(78, 125 - y0, 54, 5, hex(0x9E3E48)); c.fillEllipse(78, 125 - y0, 34, 3, hex(0xB9545A));
    // Heuhaufen
    licht(c, y0, 156, 131, 92, 12, -34, -28, -20);
    static const int16_t HEU[5][4] = { {152,125,80,17}, {128,115,38,13}, {182,117,34,11}, {120,107,20,9}, {146,112,24,10} };
    static const uint32_t HF[5] = { 0xA88C42, 0xB89A46, 0xB29444, 0xC9A94A, 0xC2A248 };
    for (int i = 0; i < 5; i++) c.fillEllipse(HEU[i][0], HEU[i][1] - y0, HEU[i][2], HEU[i][3], hex(HF[i]));
    for (int i = 0; i < 74; i++) {                                        // Halme
      const int k = i % 5, wx = (i * 37 % 100 - 50) * HEU[k][2] / 60, wy = (i * 53 % 100 - 50) * HEU[k][3] / 75;
      const int x = HEU[k][0] + wx, y = HEU[k][1] + wy - y0, l = 7 + i % 8, st = i * 7 % 9 - 4;
      c.drawLine(x - l / 2, y + st / 2, x + l / 2, y - st / 2, hex(i % 3 == 0 ? 0x7E6424 : i % 3 == 1 ? 0xE6CB7C : 0xD4B45C));
    }
    for (int i = 0; i < 9; i++) c.drawLine(106 + i * 6, 101 + (i * 5 % 7) - y0, 101 + i * 7, 91 + (i * 3 % 8) - y0, hex(0xD9BC68));
    licht(c, y0, 128, 100, 60, 20, 26, 22, 8, 0, 240, 92, 135); licht(c, y0, 176, 136, 70, 14, -24, -20, -10);
    // Topfpflanze
    c.fillEllipse(15, 131 - y0, 10, 2, hex(0x2A1B0D));
    static const int16_t BL[5][4] = { {7,110,4,8}, {15,105,4,10}, {23,109,4,8}, {11,113,3,7}, {19,113,3,7} };
    for (int i = 0; i < 5; i++) { c.fillEllipse(BL[i][0], BL[i][1] - y0, BL[i][2], BL[i][3], hex(i < 3 ? 0x2F7A44 : 0x3F9857)); c.drawFastVLine(BL[i][0], BL[i][1] - BL[i][3] + 2 - y0, BL[i][3], hex(0x7CC98A)); }
    verlauf(c, y0, 8, 119, 15, 12, 0xC8794A, 0x7E4326, 2); verlauf(c, y0, 6, 117, 19, 4, 0xDE9462, 0xA25C36, 1);
    // Mondlicht faellt auf den Boden
    licht(c, y0, 60, 120, 66, 14, 12, 18, 34, 0, 240, 111, 135);
    // Tafel fuer Name und Werte (hinter Kruemel)
    tafel(c, y0, W - 80, 28, 78, 102, 7);
  }

  // Flaechiger Hintergrund fuer den Trophaeenraum (Vitrine/Schrank).
  // Zeichnet auch die beiden Regalbretter (statt der alten 3px-Linie).
  // Trophaeenraum-Hintergrund nach ui-Vorlage (Holzregal mit 2 Faechern).
  // Absolute y, im Streifen-Renderer mit "- y0" (Canvas clippt selbst).
  void raumHintergrund(M5Canvas &c, int y0, int W) {
    verlauf(c, y0, 0, 0, W, 135, 0x1F3260, 0x0A1124);
    licht(c, y0, 120, 0, 150, 40, 14, 22, 44);
    licht(c, y0, 120, 113, 128, 9, -20, -24, -30);
    verlauf(c, y0, 13, 106, 7, 6, 0x5A3517, 0x2E1909); verlauf(c, y0, 220, 106, 7, 6, 0x5A3517, 0x2E1909);
    verlauf(c, y0, 9, 23, 222, 86, 0x6B3E1A, 0x3C210C, 6);
    verlauf(c, y0, 10, 24, 220, 83, 0xD9975A, 0x8A5426, 5);
    c.drawFastHLine(16, 24 - y0, 208, hex(0xF5C48C));
    for (int i = 0; i < 9; i++) c.drawFastHLine(18 + i * 53 % 170, 26 + i % 3 - y0, 24 + i * 7 % 20, hex(0xB87840));   // Maserung
    for (int r = 0; r < 2; r++) {
      const int fy = r == 0 ? 30 : 64, fh = r == 0 ? 28 : 31;
      verlauf(c, y0, 17, fy, 206, fh, 0x1E130A, 0x573A22);                // Rueckwand, oben im Schatten
      for (int x = 58; x < 220; x += 41) c.drawFastVLine(x, fy - y0, fh, hex(0x2A1B0F));
      c.drawFastVLine(17, fy - y0, fh, hex(0x150C05)); c.drawFastVLine(222, fy - y0, fh, hex(0x8A5A30));
    }
    static const int BRETT[2] = { 58, 95 };
    for (int r = 0; r < 2; r++) {
      const int by = BRETT[r];
      verlauf(c, y0, 13, by, 214, 7, 0xE0A263, 0x7A481E, 2);
      c.drawFastHLine(15, by - y0, 210, hex(0xFAD09A));
      if (r == 0) licht(c, y0, 120, by + 7, 106, 7, -26, -20, -14, 17, 223, by + 7, by + 14);
    }
  }

  // Pokal im Vorlagen-Stil: Rand, Schale mit Licht/Schatten, Henkel, Stiel,
  // zweistufiger Sockel. Stufe 0 = grau (gesperrt), 1 Bronze, 2 Silber, 3 Gold.
  static void pokal(M5Canvas &c, int cx, int top, int stufe) {
    uint16_t f, hl, sh;
    if      (stufe >= 3) { f = c.color565(244, 192, 30);  hl = c.color565(255, 226, 110); sh = c.color565(204, 142, 12); }
    else if (stufe == 2) { f = c.color565(196, 202, 212); hl = c.color565(236, 239, 245); sh = c.color565(146, 152, 166); }
    else if (stufe == 1) { f = c.color565(201, 138, 58);  hl = c.color565(234, 178, 108); sh = c.color565(150, 94, 36); }
    else                 { f = c.color565(92, 94, 100);   hl = c.color565(116, 118, 124); sh = c.color565(70, 72, 78); }
    // Henkel (Ringe links/rechts, innen hohl)
    c.fillArc(cx - 8, top + 6, 5, 3, 90, 270, f);
    c.fillArc(cx + 8, top + 6, 5, 3, 270, 360, f);
    c.fillArc(cx + 8, top + 6, 5, 3, 0, 90, f);
    // Schale
    c.fillRect(cx - 8, top + 2, 17, 5, f);
    c.fillEllipse(cx, top + 7, 8, 5, f);
    c.fillRect(cx + 4, top + 3, 4, 5, sh);                           // Schatten rechts
    c.fillEllipse(cx + 5, top + 8, 2, 3, sh);
    c.fillRect(cx - 6, top + 3, 2, 6, hl);                           // Glanz links
    c.fillRoundRect(cx - 9, top, 19, 3, 1, hl);                      // Rand oben
    // Stiel + Knoten
    c.fillTriangle(cx - 3, top + 11, cx + 3, top + 11, cx, top + 14, f);
    c.fillRect(cx - 1, top + 12, 3, 4, f);
    c.fillRect(cx - 3, top + 15, 7, 2, sh);
    // Sockel zweistufig
    c.fillRect(cx - 5, top + 17, 11, 2, f);
    c.fillRect(cx - 7, top + 19, 15, 3, f);
    c.drawFastHLine(cx - 7, top + 21, 15, sh);
  }

  // Fuenfzackiger Stern (10 Eckpunkte, als Faecher aus Dreiecken gefuellt).
  static void stern(M5Canvas &c, int cx, int cy, int r, uint16_t col) {
    int px[10], py[10];
    for (int i = 0; i < 10; i++) {
      const float a = -PI / 2 + i * PI / 5;
      const float rr = (i % 2) ? r * 0.45f : r;
      px[i] = cx + (int)lroundf(cosf(a) * rr);
      py[i] = cy + (int)lroundf(sinf(a) * rr);
    }
    for (int i = 0; i < 10; i++) {
      const int j = (i + 1) % 10;
      c.fillTriangle(cx, cy, px[i], py[i], px[j], py[j], col);
    }
  }

  // Pfotenabdruck: Ballen + 4 Zehen.
  static void pfote(M5Canvas &c, int cx, int cy, uint16_t col) {
    c.fillEllipse(cx, cy + 2, 4, 3, col);
    c.fillCircle(cx - 5, cy - 2, 2, col);
    c.fillCircle(cx - 2, cy - 5, 2, col);
    c.fillCircle(cx + 2, cy - 5, 2, col);
    c.fillCircle(cx + 5, cy - 2, 2, col);
  }

  // Kopiert die Pixel des aktuellen Bildes direkt in den Streifen.
  // spiegel=true: horizontal gespiegelt (fuer die Gegenrichtung beim Laufen,
  // damit KEIN zweites Sprite noetig ist - Pixel je Zeile rueckwaerts gesetzt).
  void kruemel(M5Canvas &c, int x0, int oben, int y0, bool spiegel = false) { figurMalen(c, anim, bild, x0, oben, y0, spiegel); }
  static void figurMalen(M5Canvas &c, uint8_t art, uint8_t nr, int x0, int oben, int y0, bool spiegel = false) {
    const KruemelAnim &a = KRUEMEL_ANIM[art];
    const uint8_t *d = KRUEMEL_DATEN + KRUEMEL_START[a.erstes + nr];
    uint8_t *ziel = (uint8_t *)c.getBuffer();
    const int W = c.width();
    for (int y = 0; y < a.h; y++) {
      const int zeile = oben + y - y0;
      if (zeile >= STREIFEN_H) return;
      int x = x0;
      for (int n = *d++; n > 0; n--) {
        x += d[0];
        const int l = d[1];
        d += 2;
        if (zeile >= 0) {
          if (!spiegel) {                             // am Rand pixelweise clippen (nicht ganzen Lauf verwerfen)
            const int von = x < 0 ? -x : 0;
            const int bis = (x + l > W) ? (W - x) : l;
            if (bis > von) memcpy(ziel + (zeile * W + x + von) * 2, d + von * 2, (bis - von) * 2);
          } else {
            const int lokal = x - x0;                 // lokale Spalte im Sprite
            for (int i = 0; i < l; i++) {
              const int px = x0 + (a.w - 1 - lokal - i);
              if (px >= 0 && px < W) {
                ziel[(zeile * W + px) * 2]     = d[i * 2];
                ziel[(zeile * W + px) * 2 + 1] = d[i * 2 + 1];
              }
            }
          }
        }
        d += l * 2;
        x += l;
      }
    }
  }

};
