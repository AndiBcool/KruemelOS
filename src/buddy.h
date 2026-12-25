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
#include "kruemel_bilder.h"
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
    // Lauf-Band fuer den Gag/Boten gleich beim Start fest anlegen: spaeter (LoRa,
    // WLAN, MP3 ...) ist der Speicher oft zerstueckelt und es klappt nicht mehr.
    gagCanvas = new M5Canvas(&d);
    gagCanvas->setColorDepth(16);
    if (!gagCanvas->createSprite(d.width(), KRUEMEL_ANIM[KA_LAUFEN].h)) {
      Serial.println("[BUDDY] Lauf-Band: zu wenig RAM");
      delete gagCanvas; gagCanvas = nullptr;
    }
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
  static void fundZeichnen(M5Canvas &c, int id, int cx, int cy) {
    auto rgb = [&c](uint8_t r, uint8_t g, uint8_t b) { return c.color565(r, g, b); };
    const uint16_t gruen = rgb(70, 170, 60), dunkelgruen = rgb(30, 110, 40), gold = rgb(244, 192, 30);
    switch (id) {
      case 0: case 11: {                                   // Gurke / Goldgurke
        const uint16_t f = id ? gold : gruen, d = id ? rgb(200, 140, 10) : dunkelgruen;
        c.fillEllipse(cx, cy, 12, 5, f);
        for (int i = -8; i <= 8; i += 4) c.fillCircle(cx + i, cy - 1 + (i / 4) % 2, 1, d);
        if (id) { c.drawLine(cx + 9, cy - 10, cx + 9, cy - 4, 0xFFFF); c.drawLine(cx + 6, cy - 7, cx + 12, cy - 7, 0xFFFF); }
        break; }
      case 1:                                              // Loewenzahn
        c.drawLine(cx, cy + 12, cx, cy, gruen);
        for (int a = 0; a < 360; a += 45) c.fillCircle(cx + 6 * cosf(a * PI / 180), cy - 4 + 6 * sinf(a * PI / 180), 3, rgb(250, 210, 40));
        c.fillCircle(cx, cy - 4, 3, rgb(230, 150, 20));
        break;
      case 2:                                              // Moehre
        c.fillTriangle(cx - 5, cy - 6, cx + 5, cy - 6, cx, cy + 12, rgb(240, 130, 30));
        c.fillTriangle(cx - 4, cy - 6, cx - 1, cy - 6, cx - 6, cy - 13, gruen);
        c.fillTriangle(cx + 1, cy - 6, cx + 4, cy - 6, cx + 6, cy - 13, gruen);
        break;
      case 3:                                              // Antenne mit Wellen
        c.fillRect(cx - 1, cy - 4, 3, 16, rgb(180, 185, 195));
        c.fillCircle(cx, cy - 6, 3, rgb(240, 70, 60));
        c.drawArc(cx, cy - 6, 9, 8, 200, 340, rgb(120, 170, 240));
        c.drawArc(cx, cy - 6, 13, 12, 210, 330, rgb(120, 170, 240));
        break;
      case 4:                                              // Kompass
        c.fillCircle(cx, cy, 11, rgb(240, 242, 246));
        c.drawCircle(cx, cy, 11, rgb(120, 90, 50));
        c.fillTriangle(cx - 3, cy, cx + 3, cy, cx, cy - 9, rgb(220, 50, 40));
        c.fillTriangle(cx - 3, cy, cx + 3, cy, cx, cy + 9, rgb(60, 70, 90));
        break;
      case 5:                                              // Heuballen
        c.fillRoundRect(cx - 12, cy - 8, 24, 17, 4, rgb(214, 180, 80));
        for (int i = -6; i <= 6; i += 6) c.drawFastVLine(cx + i, cy - 8, 17, rgb(160, 120, 40));
        break;
      case 6:                                              // Kuschelkissen
        c.fillRoundRect(cx - 12, cy - 8, 24, 17, 7, rgb(240, 150, 190));
        c.fillCircle(cx, cy, 2, rgb(200, 90, 140));
        break;
      case 7:                                              // Fernbedienung
        c.fillRoundRect(cx - 6, cy - 12, 12, 25, 3, rgb(60, 64, 74));
        c.fillCircle(cx, cy - 7, 2, rgb(230, 60, 50));
        for (int r = 0; r < 3; r++) { c.fillCircle(cx - 3, cy - 1 + r * 4, 1, 0xFFFF); c.fillCircle(cx + 3, cy - 1 + r * 4, 1, 0xFFFF); }
        break;
      case 8:                                              // Schluessel
        c.drawCircle(cx - 6, cy, 5, gold); c.drawCircle(cx - 6, cy, 4, gold);
        c.fillRect(cx - 1, cy - 1, 13, 3, gold);
        c.fillRect(cx + 6, cy + 2, 2, 4, gold); c.fillRect(cx + 10, cy + 2, 2, 3, gold);
        break;
      case 9:                                              // Notenblatt (zwei Noten)
        c.fillEllipse(cx - 6, cy + 7, 4, 3, 0xFFFF); c.fillEllipse(cx + 6, cy + 5, 4, 3, 0xFFFF);
        c.fillRect(cx - 3, cy - 9, 2, 16, 0xFFFF); c.fillRect(cx + 9, cy - 11, 2, 16, 0xFFFF);
        c.fillRect(cx - 3, cy - 11, 14, 3, 0xFFFF);
        break;
      case 10:                                             // Funkturm
        c.drawLine(cx, cy - 12, cx - 8, cy + 12, rgb(180, 185, 195));
        c.drawLine(cx, cy - 12, cx + 8, cy + 12, rgb(180, 185, 195));
        c.drawLine(cx - 5, cy + 3, cx + 5, cy + 3, rgb(180, 185, 195));
        c.drawLine(cx - 3, cy - 4, cx + 3, cy - 4, rgb(180, 185, 195));
        c.fillCircle(cx, cy - 12, 2, rgb(240, 70, 60));
        break;
      case 12: stern(c, cx, cy, 12, gold); break;   // Stern
      case 13:                                             // Krone
        c.fillRect(cx - 11, cy, 23, 8, gold);
        c.fillTriangle(cx - 11, cy, cx - 11, cy - 10, cx - 4, cy, gold);
        c.fillTriangle(cx - 5, cy, cx, cy - 12, cx + 5, cy, gold);
        c.fillTriangle(cx + 4, cy, cx + 11, cy - 10, cx + 11, cy, gold);
        c.fillCircle(cx, cy + 4, 2, rgb(220, 50, 60));
        break;
    }
  }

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
    const uint16_t wand = c.color565(112, 74, 46), fuge = c.color565(82, 52, 32), stein = c.color565(128, 88, 56);
    const uint16_t boden = c.color565(146, 100, 60), planke = c.color565(118, 78, 46);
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
    char fuss[48]; snprintf(fuss, sizeof fuss, "< %s >   Enter   ESC", STATION[wahl % 3]);
    const int fw = textBreite(c, SCHRIFT_KLEIN, fuss);
    for (int y0 = 0; y0 < HOEHE; y0 += STREIFEN_H) {
      c.fillRect(0, 0, W, STREIFEN_H, wand);
      for (int r = 0; r * 12 < BODEN; r++) {             // Ziegel
        const int y = r * 12 - y0;
        c.drawFastHLine(0, y, W, fuge);
        for (int x = (r % 2) * 14; x < W; x += 28) {
          c.drawFastVLine(x, y, 12, fuge);
          if ((x / 28 + r) % 3 == 0) c.fillRect(x + 3, y + 3, 11, 3, stein);
        }
      }
      c.fillRect(0, BODEN - y0, W, HOEHE - BODEN, boden); // Holzboden
      for (int y = BODEN + 8; y < HOEHE; y += 8) c.drawFastHLine(0, y - y0, W, planke);
      c.drawFastHLine(0, BODEN - y0, W, dunkel);
      // Laterne an der Wand
      c.drawFastVLine(156, -y0, 7, dunkel);
      c.fillCircle(156, 17 - y0, 11, c.color565(150, 104, 52));
      c.fillRoundRect(151, 7 - y0, 11, 17, 2, dunkel);
      c.fillRect(153, 10 - y0, 7, 11, c.color565(255, 216, 112));
      // Regal oben rechts mit Fundstuecken
      c.fillRect(160, 50 - y0, 76, 5, holz);
      c.drawFastHLine(160, 50 - y0, 76, holzHell);
      c.fillTriangle(166, 55 - y0, 172, 55 - y0, 166, 62 - y0, holz);
      c.fillTriangle(224, 55 - y0, 230, 55 - y0, 230, 62 - y0, holz);
      for (int k = 0; k < nz; k++) fundZeichnen(c, zeig[k], 174 + k * 25, 37 - y0);
      const uint16_t schatten = c.color565(100, 66, 40), weiss2 = c.color565(236, 238, 242);
      const uint16_t gold = c.color565(232, 178, 40), goldD = c.color565(170, 120, 20), goldH = c.color565(255, 226, 120);
      // Station 0: Teller mit Gurke und zwei Scheiben
      c.fillEllipse(150, 111 - y0, 16, 4, schatten);
      c.fillEllipse(150, 108 - y0, 16, 5, weiss2);
      c.fillEllipse(150, 108 - y0, 12, 3, c.color565(210, 214, 224));
      c.fillEllipse(146, 104 - y0, 11, 4, c.color565(40, 118, 40));
      c.fillEllipse(146, 103 - y0, 10, 3, c.color565(66, 158, 54));
      c.drawFastHLine(139, 102 - y0, 12, c.color565(140, 212, 110));
      for (int i = -9; i <= 3; i += 4) c.drawPixel(146 + i, 104 - y0, c.color565(170, 232, 140));
      c.fillEllipse(136, 104 - y0, 2, 2, c.color565(90, 70, 30));
      static const int SX[2] = { 158, 161 }, SY[2] = { 105, 102 };
      for (int k = 0; k < 2; k++) {
        const int sx = SX[k], sy = SY[k] - y0;
        c.fillCircle(sx, sy, 4, c.color565(40, 120, 40));
        c.fillCircle(sx, sy, 3, c.color565(176, 224, 128));
        const uint16_t kern = c.color565(240, 240, 200);
        c.drawPixel(sx - 1, sy, kern); c.drawPixel(sx + 1, sy, kern); c.drawPixel(sx, sy - 1, kern);
      }
      // Station 1: Schatztruhe mit Goldbeschlaegen und Schloss
      c.fillEllipse(184, 113 - y0, 19, 3, schatten);
      c.fillRect(168, 93 - y0, 33, 19, c.color565(126, 76, 38));
      c.drawFastHLine(168, 99 - y0, 33, c.color565(98, 58, 28));
      c.drawFastHLine(168, 105 - y0, 33, c.color565(98, 58, 28));
      c.fillRoundRect(168, 82 - y0, 33, 14, 6, c.color565(152, 94, 48));
      c.fillRect(168, 89 - y0, 33, 5, c.color565(152, 94, 48));
      c.drawFastHLine(172, 84 - y0, 25, c.color565(190, 128, 72));
      c.fillRect(168, 93 - y0, 33, 2, dunkel);
      for (int bx = 172; bx <= 194; bx += 22) {
        c.fillRect(bx, 82 - y0, 3, 30, gold);
        c.drawFastVLine(bx, 82 - y0, 30, goldH); c.drawFastVLine(bx + 2, 82 - y0, 30, goldD);
      }
      c.fillRoundRect(180, 90 - y0, 9, 10, 2, gold);
      c.drawRoundRect(180, 90 - y0, 9, 10, 2, goldD);
      c.fillCircle(184, 94 - y0, 1, dunkel); c.fillRect(184, 95 - y0, 1, 3, dunkel);
      c.fillEllipse(205, 111 - y0, 3, 2, gold); c.fillEllipse(208, 112 - y0, 3, 2, goldD);   // Muenzen
      c.drawLine(199, 79 - y0, 199, 85 - y0, weiss); c.drawLine(196, 82 - y0, 202, 82 - y0, weiss);   // Funkeln
      // Station 2: Pult mit aufgeschlagenem Tagebuch, Lesezeichen und Feder
      c.fillRect(204, 101 - y0, 34, 4, c.color565(110, 70, 40));
      c.drawFastHLine(204, 101 - y0, 34, c.color565(164, 112, 66));
      c.fillRect(207, 105 - y0, 3, 10, holz); c.fillRect(232, 105 - y0, 3, 10, holz);
      c.fillRoundRect(205, 95 - y0, 31, 7, 2, c.color565(150, 40, 40));
      c.fillRoundRect(206, 91 - y0, 14, 9, 2, c.color565(250, 240, 220));
      c.fillRoundRect(220, 91 - y0, 14, 9, 2, c.color565(250, 240, 220));
      c.drawFastVLine(220, 91 - y0, 10, c.color565(190, 170, 140));
      static const uint8_t ZL[6][3] = { {208,93,9},{208,95,10},{208,97,7},{222,93,9},{222,95,8},{222,97,10} };
      for (auto &z : ZL) c.drawFastHLine(z[0], z[1] - y0, z[2], c.color565(176, 156, 126));
      c.fillRect(227, 99 - y0, 2, 6, c.color565(210, 50, 50));
      c.fillTriangle(233, 76 - y0, 229, 86 - y0, 235, 84 - y0, weiss);
      c.drawLine(233, 77 - y0, 228, 93 - y0, c.color565(200, 200, 210));
      // Auswahl: gelber Doppelrahmen um die Station
      static const int RX[3] = { 132, 165, 202 }, RB[3] = { 36, 38, 37 };
      const int sx = RX[wahl % 3], sb = RB[wahl % 3];
      c.drawRoundRect(sx, 74 - y0, sb, 42, 5, gelb);
      c.drawRoundRect(sx + 1, 75 - y0, sb - 2, 40, 4, gelb);
      // Teppich + Kruemel (unten buendig)
      c.fillEllipse(62, 114 - y0, 60, 7, c.color565(84, 152, 72));
      c.drawEllipse(62, 114 - y0, 60, 7, c.color565(56, 116, 48));
      kruemel(c, 4 - ka.ox, 118 - ka.h, y0);
      // Schild bzw. Sprechblase oben links
      if (spruch) {
        const int bw = min(W - 8, textBreite(c, SCHRIFT_MITTEL, spruch) + 16);
        c.fillRoundRect(4, 4 - y0, bw, 22, 5, weiss);
        c.drawRoundRect(4, 4 - y0, bw, 22, 5, dunkel);
        textLinks(c, SCHRIFT_MITTEL, spruch, 12, 20 - y0, dunkel);
      } else {
        c.fillRoundRect(4, 4 - y0, sw, 20, 3, schild);
        c.drawRoundRect(4, 4 - y0, sw, 20, 3, dunkel);
        textLinks(c, SCHRIFT_KLEIN, titel, 10, 18 - y0, dunkel);
        pfote(c, 4 + sw - 11, 13 - y0, dunkel);
      }
      // Fusszeile
      c.fillRect(0, FUSS - y0, W, HOEHE - FUSS, dunkel);
      textLinks(c, SCHRIFT_KLEIN, fuss, (W - fw) / 2, 131 - y0, schild);
      c.pushSprite(0, y0);
    }
    anim = aAlt; bild = bAlt;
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

  // Blendet EIN Lauf-Frame flackerfrei als Overlay ein. Trick gegen das
  // Durchblitzen: der grosse Kruemel wird in ein volle-Breite-Band (16 Bit,
  // volle Farben) gemalt, DAS SCHON den Seitenhintergrund enthaelt. Danach
  // wird jede Bildschirmregion nur EINMAL beschrieben - oben die Seite (mit
  // Clip-Rechteck), unten das fertige Band. So kommt die Schrift nicht mehr
  // kurz durch. x darf links/rechts rausragen (wird pixelweise geklippt).
  void laufEinblenden(M5Canvas &hintergrund, M5GFX &disp, int x, uint8_t frame) {
    const KruemelAnim &a = KRUEMEL_ANIM[KA_LAUFEN];
    const int W = hintergrund.width(), Hh = hintergrund.height();
    const int bh = a.h, oben = Hh - bh;
    if (frame >= a.bilder || oben < 0) { hintergrund.pushSprite(0, 0); return; }
    if (!gagCanvas) {
      gagCanvas = new M5Canvas(&disp);
      gagCanvas->setColorDepth(16);
      if (!gagCanvas->createSprite(W, bh)) {   // notfalls ohne Gag, aber ohne Absturz
        Serial.printf("[BUDDY] Lauf-Band fehlt, freier Block %u\n", (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
        delete gagCanvas; gagCanvas = nullptr; hintergrund.pushSprite(0, 0); return;
      }
    }
    // 1) Seitenhintergrund (unteres Band) in den Band-Canvas kopieren.
    hintergrund.pushSprite(gagCanvas, 0, -oben);
    // 2) Kruemel-Frame bei x hineinmalen (pixelweise geklippt auf 0..W).
    const uint8_t *d = KRUEMEL_DATEN + KRUEMEL_START[a.erstes + frame];
    uint8_t *ziel = (uint8_t *)gagCanvas->getBuffer();
    for (int y = 0; y < bh; y++) {
      int sx = x;
      for (int n = *d++; n > 0; n--) {
        sx += d[0];
        const int l = d[1];
        d += 2;
        for (int i = 0; i < l; i++) {
          const int px = sx + i;
          if (px >= 0 && px < W) {
            ziel[(y * W + px) * 2]     = d[i * 2];
            ziel[(y * W + px) * 2 + 1] = d[i * 2 + 1];
          }
        }
        d += l * 2;
        sx += l;
      }
    }
    // 3) Jede Region genau einmal aufs Display: oben die Seite, unten das Band.
    disp.setClipRect(0, 0, W, oben);
    hintergrund.pushSprite(&disp, 0, 0);
    disp.clearClipRect();
    gagCanvas->pushSprite(&disp, 0, oben);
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
    if (!bereit) { hintergrund.pushSprite(0, 0); return; }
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
      hintergrund.pushSprite(&c, 0, -y0);              // 1) Menue-Ausschnitt (8 -> 16 Bit)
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
      if (!weg) kruemel(c, posX - a.ox, HOEHE - a.h, y0, (anim == KA_LAUFEN && richtung < 0));
      if (weg && menueHinweis) {                    // rechts rausgelaufen: kurze Einblendung
        const char *z1 = T("Krümel möchte sich", "Krümel wants to"), *z2 = T("das Menü ansehen.", "see the menu.");
        const int w1 = textBreite(c, SCHRIFT_MITTEL, z1), w2 = textBreite(c, SCHRIFT_MITTEL, z2);
        const int bw = max(w1, w2) + 24, bx = (W - bw) / 2, by = 44;
        c.fillRoundRect(bx, by - y0, bw, 46, 6, c.color565(19, 27, 44));
        c.drawRoundRect(bx, by - y0, bw, 46, 6, c.color565(250, 204, 21));
        textLinks(c, SCHRIFT_MITTEL, z1, (W - w1) / 2, by + 19 - y0, text);
        textLinks(c, SCHRIFT_MITTEL, z2, (W - w2) / 2, by + 38 - y0, text);
      }
      // Oben ist nur bei den niedrigen Animationen Platz:
      if (a.h <= 105) {
        if (spruch) textLinks(c, SCHRIFT_MITTEL, spruch, 6, 20 - y0, text);
        else textLinks(c, SCHRIFT_KLEIN, T("F füttern  S streicheln  Ent Raum", "F feed  S pet  Ent room"), 6, 16 - y0, info);
        // schmale EXP-Leiste direkt unter dem Text, ganz links
        textLinks(c, SCHRIFT_KLEIN, "exp", 6, 32 - y0, info);
        c.drawRect(26, 26 - y0, 94, 7, info);
        c.fillRect(27, 27 - y0, 92 * expProzent() / 100, 5, c.color565(240, 200, 40));
      }
      char t[16];
      const int x = W - 70;
      textLinks(c, SCHRIFT_MITTEL, "Krümel", x, 44 - y0, text);
      snprintf(t, sizeof t, "Lv %d", level());
      textLinks(c, SCHRIFT_MITTEL, t, x, 64 - y0, text);
      balken(c, T("Satt", "Food"), satt, x, 82 - y0, text, satt < 30 ? 0xF800 : 0x05E0);
      balken(c, T("Laune", "Mood"), laune, x, 112 - y0, text, laune < 30 ? 0xF800 : 0x05E0);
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
      textLinks(c, SCHRIFT_GROSS, kopf, (W - tw) / 2, 19 - y0, weiss);
      stern(c, (W - tw) / 2 - 16, 11 - y0, 7, blau);
      stern(c, (W + tw) / 2 + 16, 11 - y0, 7, blau);
      for (int r = 0; r < 2; r++) {
        for (int ci = 0; ci < 4; ci++) {
          const int b = r * 4 + ci, cx = SPALTE[ci], top = OBEN[r];
          const int st = bereichLevel(b);
          if (st >= 1) pokal(c, cx, top - y0, st);             // nicht erreicht: nur Schild
          // Namensschild (dunkle Pille) unten am Pokal, liegt auf dem Regalbrett
          const int nw = textBreite(c, SCHRIFT_KLEIN, BEREICH_NAME[b]);
          const int pw = max(30, nw + 12), py = top + 22;
          c.fillRoundRect(cx - pw / 2, py - y0, pw, 11, 4, c.color565(19, 27, 44));
          textLinks(c, SCHRIFT_KLEIN, BEREICH_NAME[b], cx - nw / 2, py + 9 - y0,
                    st >= 1 ? weiss : c.color565(170, 176, 188));
          if (b == wahl) {                                     // Auswahl: gelber Rahmen + Funkeln
            c.drawRoundRect(cx - 25, top - 4 - y0, 50, 38, 5, gelb);
            c.drawRoundRect(cx - 24, top - 3 - y0, 48, 36, 4, gelb);
            c.drawLine(cx - 18, top - y0,     cx - 16, top + 2 - y0, weiss);
            c.drawLine(cx - 14, top - 2 - y0, cx - 14, top + 1 - y0, weiss);
            c.drawLine(cx - 20, top + 4 - y0, cx - 17, top + 4 - y0, weiss);
          }
        }
      }
      // Fuss: Hinweis mittig, links/rechts je eine Pfote
      textLinks(c, SCHRIFT_KLEIN, fuss, (W - fw) / 2, 127 - y0, hinweis);
      pfote(c, (W - fw) / 2 - 14, 122 - y0, blau);
      pfote(c, (W + fw) / 2 + 14, 122 - y0, blau);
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
    const int maxW = W - 16, MAXN = 48;
    String  zeilen[MAXN];
    uint16_t farben[MAXN];
    int n = 0;
    if (st >= 1) umbruchAnfuegen(c, BEREICH_TIPP[b], text, gelb, info, maxW, zeilen, farben, n, MAXN);
    if (st >= 2) { if (n < MAXN) { zeilen[n] = ""; farben[n] = info; n++; }
                   umbruchAnfuegen(c, BEREICH_INFO[b], text, gelb, info, maxW, zeilen, farben, n, MAXN); }
    if (st >= 3) { if (n < MAXN) { zeilen[n] = ""; farben[n] = info; n++; }
                   umbruchAnfuegen(c, BEREICH_PROFI[b], text, gelb, info, maxW, zeilen, farben, n, MAXN); }

    const int sichtbar = 6, lineH = 14, startY = 38;
    fragenMaxScroll = (n > sichtbar) ? n - sichtbar : 0;
    if (fragenScroll > fragenMaxScroll) fragenScroll = fragenMaxScroll;
    if (fragenScroll < 0) fragenScroll = 0;

    const int hw = textBreite(c, SCHRIFT_MITTEL, BEREICH_NAME[b]);
    const int dw = textBreite(c, SCHRIFT_MITTEL, " - ");
    for (int y0 = 0; y0 < HOEHE; y0 += STREIFEN_H) {
      c.fillScreen(hg);
      // Kopf: Pokal + "Bereich - Stufe" (Stufe in Stufen-Farbe)
      miniPokal(c, 15, 6 - y0, st >= 1 ? stCol : info);
      textLinks(c, SCHRIFT_MITTEL, BEREICH_NAME[b], 30, 16 - y0, text);
      textLinks(c, SCHRIFT_MITTEL, " - ", 30 + hw, 16 - y0, info);
      textLinks(c, SCHRIFT_MITTEL, STUFE_NAME[st], 30 + hw + dw, 16 - y0, st >= 1 ? stCol : info);
      c.drawFastHLine(8, 24 - y0, W - 16, c.color565(32, 40, 58));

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
          const int trackX = W - 4, trackY = 30, trackH = 92;
          c.drawRect(trackX, trackY - y0, 3, trackH, info);
          int thumbH = trackH * sichtbar / n; if (thumbH < 8) thumbH = 8;
          const int tY = trackY + (trackH - thumbH) * fragenScroll
                         / (fragenMaxScroll > 0 ? fragenMaxScroll : 1);
          c.fillRect(trackX, tY - y0, 3, thumbH, text);
        }
      }
      textLinks(c, SCHRIFT_KLEIN, T("; . scrollen   ESC zurück", "; . scroll   ESC back"), 6, 132 - y0, info);
      c.pushSprite(0, y0);
    }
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
  M5Canvas *gagCanvas = nullptr;                   // Band-Puffer fuer den grossen Lauf-Kruemel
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

  static void balken(M5Canvas &c, const char *name, int wert, int x, int y, uint16_t f, uint16_t voll) {
    textLinks(c, SCHRIFT_MITTEL, name, x, y + 4, f);
    c.drawRect(x, y + 8, 66, 9, f);
    c.fillRect(x + 1, y + 9, 64 * wert / 100, 7, voll);
  }

  // Ein Pokal, der auf dem Regal (baseY) steht; stufe 0 = gesperrt, 1..3 waechst.
  // Flaechiger Hintergrund fuer das Buddy-Fenster (gemuetliches Zimmer).
  // Absolute y, im Streifen-Renderer mit "- y0" (Canvas clippt selbst).
  // Siehe ui/buddy_vorschau.html + UI-SPEC "Kruemel-Hintergruende".
  void fensterHintergrund(M5Canvas &c, int y0, int W) {
    c.fillScreen(c.color565(11, 17, 32));                           // Wand (dunkel)
    // Boden + Kante + 3 Dielenfugen
    c.fillRect(0, 112 - y0, W, 23, c.color565(46, 33, 20));
    c.fillRect(0, 110 - y0, W, 2, c.color565(74, 54, 38));
    const uint16_t fuge = c.color565(36, 26, 16);
    c.drawFastVLine(40,  112 - y0, 23, fuge);
    c.drawFastVLine(110, 112 - y0, 23, fuge);
    c.drawFastVLine(185, 112 - y0, 23, fuge);
    c.fillEllipse(78, 126 - y0, 60, 7, c.color565(36, 48, 73));     // Teppich
    // Fenster links mit Mond + Sternen
    const uint16_t rahmen = c.color565(55, 69, 106);
    c.fillRoundRect(10, 42 - y0, 52, 44, 2, c.color565(22, 40, 74));
    c.drawRoundRect(10, 42 - y0, 52, 44, 2, rahmen);
    c.drawRoundRect(11, 43 - y0, 50, 42, 1, rahmen);
    c.drawFastVLine(36, 42 - y0, 44, rahmen);
    c.drawFastHLine(10, 64 - y0, 52, rahmen);
    c.fillCircle(52, 52 - y0, 5, c.color565(244, 192, 30));
    const uint16_t stern = c.color565(174, 184, 208);
    c.fillCircle(20, 50 - y0, 1, stern);
    c.fillCircle(27, 56 - y0, 1, stern);
    // Wandbild Mitte mit kleinem Herz
    c.fillRoundRect(98, 40 - y0, 30, 22, 1, c.color565(22, 40, 74));
    c.drawRoundRect(98, 40 - y0, 30, 22, 1, rahmen);
    const uint16_t herz = c.color565(244, 192, 30);
    c.fillCircle(110, 51 - y0, 3, herz);
    c.fillCircle(116, 51 - y0, 3, herz);
    c.fillTriangle(107, 52 - y0, 119, 52 - y0, 113, 59 - y0, herz);
    // Pflanze links unten
    c.fillRect(8, 118 - y0, 14, 12, c.color565(107, 74, 40));
    const uint16_t blatt = c.color565(46, 107, 58);
    c.fillEllipse(11, 112 - y0, 4, 7, blatt);
    c.fillEllipse(18, 110 - y0, 4, 8, blatt);
    c.fillEllipse(24, 113 - y0, 4, 7, blatt);
    // Heuhaufen (gross, vor Krümel/Laune-Leiste gezeichnet)
    c.fillEllipse(152, 123 - y0, 80, 19, c.color565(168, 140, 66));
    c.fillEllipse(128, 113 - y0, 36, 12, c.color565(184, 154, 70));
    c.fillEllipse(120, 106 - y0, 19, 9,  c.color565(201, 169, 74));
    const uint16_t dunkel = c.color565(122, 94, 34);
    c.drawLine(88,  122 - y0, 110, 117 - y0, dunkel);
    c.drawLine(118, 127 - y0, 146, 122 - y0, dunkel);
    c.drawLine(150, 118 - y0, 178, 121 - y0, dunkel);
    c.drawLine(184, 125 - y0, 212, 122 - y0, dunkel);
    c.drawLine(198, 118 - y0, 224, 120 - y0, dunkel);
    c.drawLine(112, 124 - y0, 90,  127 - y0, dunkel);
    const uint16_t hell = c.color565(216, 190, 106);
    c.drawLine(115, 101 - y0, 111, 94 - y0, hell);
    c.drawLine(122, 100 - y0, 124, 92 - y0, hell);
    c.drawLine(130, 102 - y0, 136, 95 - y0, hell);
    c.drawLine(140, 105 - y0, 147, 99 - y0, hell);
  }

  // Flaechiger Hintergrund fuer den Trophaeenraum (Vitrine/Schrank).
  // Zeichnet auch die beiden Regalbretter (statt der alten 3px-Linie).
  // Trophaeenraum-Hintergrund nach ui-Vorlage (Holzregal mit 2 Faechern).
  // Absolute y, im Streifen-Renderer mit "- y0" (Canvas clippt selbst).
  void raumHintergrund(M5Canvas &c, int y0, int W) {
    c.fillScreen(c.color565(16, 30, 54));                           // Nachtblau
    const uint16_t holz  = c.color565(176, 112, 52);
    const uint16_t hell  = c.color565(214, 150, 84);
    const uint16_t dunkel= c.color565(112, 66, 28);
    // Rahmen (aussen dunkel, innen Holz) + Beine
    c.fillRect(13, 106 - y0, 6, 5, dunkel);
    c.fillRect(221, 106 - y0, 6, 5, dunkel);
    c.fillRoundRect(10, 24 - y0, 220, 84, 6, dunkel);
    c.fillRoundRect(11, 24 - y0, 218, 82, 5, holz);
    c.drawFastHLine(16, 25 - y0, 208, hell);                         // Licht auf oberer Leiste
    c.drawFastVLine(12, 30 - y0, 72, hell);                          // Licht auf linkem Pfosten
    // Rueckwand: zwei Faecher, oben je etwas dunkler (Schatten der Leiste)
    for (int r = 0; r < 2; r++) {
      const int fy = r == 0 ? 30 : 64, fh = r == 0 ? 28 : 31;
      c.fillRect(17, fy - y0, 206, fh, c.color565(44, 31, 20));
      c.fillRect(17, fy - y0, 206, 4, c.color565(30, 21, 13));
    }
    // Regalbretter (stehen seitlich etwas ueber) mit Licht- und Schattenkante
    static const int BRETT[2] = { 58, 95 };
    for (int r = 0; r < 2; r++) {
      const int by = BRETT[r];
      c.fillRoundRect(13, by - y0, 214, 6, 2, holz);
      c.drawFastHLine(15, by - y0, 210, hell);
      c.drawFastHLine(15, by + 5 - y0, 210, dunkel);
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
  void kruemel(M5Canvas &c, int x0, int oben, int y0, bool spiegel = false) {
    const KruemelAnim &a = KRUEMEL_ANIM[anim];
    const uint8_t *d = KRUEMEL_DATEN + KRUEMEL_START[a.erstes + bild];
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
