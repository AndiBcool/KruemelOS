// =====================================================================
//  lora.h - kurze Textnachrichten ueber das Cap LoRa-1262 (SX1262)
//  Pins und begin()-Werte aus dem M5Stack-Beispiel cap_lora868.
//  Zusaetzlich: kurze Praesenz-Pakete, damit man sieht, welche Geraete
//  in der Naehe sind (mit Signalstaerke in dBm).
//  Abweichend: wenig Sendeleistung und hoechstens 1 % Sendezeit pro Stunde
//  (868,0 bis 868,6 MHz) im Eigen-Modus; Meshtastic/MeshCore 10 % (869,4-869,65).
// =====================================================================
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <RadioLib.h>
#include <vector>
#include <algorithm>
#include <esp_random.h>
#include "mbedtls/aes.h"
#include "mbedtls/md.h"
#include <Preferences.h>
#include "ed_25519.h"                // lib/ed25519 (orlp, zlib) - MeshCore-Advert-Unterschrift
#include "x25519.h"                  // lib/ed25519 - Meshtastic-PKI (Direktnachrichten)
#include "mbedtls/ccm.h"

// --- Quellenverifizierte Konstanten (meshtastic/firmware, meshcore-dev/MeshCore) ---
// Meshtastic Standard-Kanal ("LongFast" + Default-PSK): AES-128.
static const uint8_t MT_PSK[16] = { 0xd4, 0xf1, 0xbb, 0x3a, 0x20, 0x29, 0x07, 0x59,
                                    0xf0, 0xbc, 0xff, 0xab, 0xcf, 0x4e, 0x69, 0x01 };
// Kanal-Hash = XOR("LongFast") ^ XOR(PSK) = 0x0A ^ 0x02 = 0x08.
static const uint8_t MT_KANAL_HASH = 0x08;
// MeshCore oeffentlicher Kanal "Public", PSK base64 izOH6cXN6mrJ5e26oRXNcg==.
static const uint8_t MC_PSK[16] = { 0x8b, 0x33, 0x87, 0xe9, 0xc5, 0xcd, 0xea, 0x6a,
                                    0xc9, 0xe5, 0xed, 0xba, 0xa1, 0x15, 0xcd, 0x72 };

class LoRaFunk {
public:
  enum Ansicht : uint8_t { CHAT, GERAETE, RADAR };
  // Drei waehlbare Protokolle auf der LoRa-Cap. Nur EINES funkt zur Zeit, weil
  // Frequenz/SF/Sync je Protokoll verschieden sind -> Modus-Auswahl, kein Parallelbetrieb.
  enum Proto : uint8_t { P_EIGEN, P_MESHTASTIC, P_MESHCORE };
  // Funk-Parameter je Modus. verfuegbar=false -> Kachel sichtbar, aber Start zeigt "folgt".
  struct RadioCfg { float freq, bw; uint8_t sf, cr, sync, preamble; bool verfuegbar; };
  static RadioCfg cfgFuer(Proto p) {
    switch (p) {
      // Eigenes Protokoll (wie bisher): 868,3 MHz / BW125 / SF8 / CR4-5 / Sync 0x12.
      case P_EIGEN:      return { 868.3f, 125.0f,  8, 5, 0x12, 12, true  };
      // Meshtastic EU_868 LongFast (offizielle Doku): 869,525 MHz / BW250 / SF11 / CR4-5
      // / Sync 0x2B / Praeambel 16. Damit hoert uns ein echter Meshtastic-Node.
      case P_MESHTASTIC: return { 869.525f, 250.0f, 11, 5, 0x2B, 16, true };
      // MeshCore EU/UK-Preset (Region-Preset der offiziellen App, bestaetigt in der
      // MeshCore-Lib @81dbae5): 869,618 MHz / BW62.5 / SF8 / CR4-8 / Sync 0x12 (PRIVATE)
      // / Praeambel 32 (MeshCore 1.16+ bei SF<=8). Gruppentext auf dem Kanal "Public".
      case P_MESHCORE:   return { 869.618f, 62.5f,  8, 8, 0x12, 32, true };
    }
    return { 868.3f, 125.0f, 8, 5, 0x12, 12, true };
  }
  static const char *protoName(Proto p) {
    return p == P_EIGEN ? "Eigen" : p == P_MESHTASTIC ? "Meshtastic" : "MeshCore";
  }

  static const int HOECHSTENS = 60;       // Zeichen pro Nachricht
  static const size_t GERAETE_MAX = 20;   // Eintraege in der Node-Liste
  // hops/akku = -1 unbekannt. art: MeshCore-Advert-Typ (1 Chat, 2 Repeater, 3 Raum, 4 Sensor).
  struct Gefunden { String name; int dbm; uint32_t wann; bool hatOrt; double lat, lon;
                    int8_t hops; int8_t akku; uint8_t art; uint32_t ortWann;
                    String weg; };   // weg: Repeater, ueber die er zuletzt kam (MeshCore)

  std::vector<String>  verlauf;
  // Status je Chat-Zeile (nur eigene Meshtastic-Texte): 0 nichts, 1 wartet auf
  // Bestaetigung, 2 von einem Node weitergefunkt (angekommen), 3 keine Bestaetigung.
  std::vector<uint8_t> verlaufStatus;
  bool statusNeu = false;                  // Status geaendert -> Chat neu zeichnen
  // Fuer Kruemel (main.cpp holt ab und setzt zurueck): neue Nodes, zugestellte Privat-
  // nachrichten und von Repeatern weitergefunkte Kanal-Nachrichten.
  uint8_t neueNodes = 0, zugestellt = 0, weitergefunkt = 0;
  String  neuerNode;
  std::vector<Gefunden> geraete;
  String eingabe, meldung;
  Ansicht ansicht = CHAT;
  Proto proto = P_EIGEN;                   // aktueller Modus
  bool protoGewaehlt = false;              // false = Protokoll-Auswahl zeigen
  uint32_t fremdPakete = 0;                // Meshtastic/MeshCore: gehoerte Pakete gesamt
  int geraeteOben = 0, letzteDbm = 0;
  bool antenneOk = false, an = false, jeEmpfangen = false;

  // Laufende Nummer (ab 1) der aeltesten Zeile in verlauf
  uint32_t ersteNummer() const { return merkZaehler - verlauf.size() + 1; }

  // Eigener Name (Einstellungen -> "LoRa-Name", NVS "lname"). Leer = ADVxx.
  // Meshtastic: long_name (max. 24 Byte lt. mesh.proto) + Kurzname (4 Zeichen),
  // MeshCore: steht vor jeder Gruppennachricht ("Name: Text").
  String geraetName;
  String name() const { return geraetName.length() ? geraetName : standardName(); }
  static String standardName() {
    char t[8];
    snprintf(t, sizeof t, "ADV%02X", (unsigned)((ESP.getEfuseMac() >> 40) & 0xFF));
    return t;
  }
  String kurzName() const {
    String k, n = name();
    for (size_t i = 0; i < n.length() && k.length() < 4; i++) if (n[i] != ' ') k += n[i];
    return k;
  }

  // Meshtastic-Rolle (LoRa -> Meshtastic -> "Rolle", NVS "mrolle"). Werte und
  // Verhalten aus meshtastic config.proto / FloodingRouter / PositionModule:
  //   0 Client        - funkt fremde Pakete weiter (Standard)
  //   1 Client Mute   - funkt NICHTS weiter
  //   2 Client Hidden - meldet sich nicht von selbst, leitet nur eigenen Kanal weiter
  //   3 Tracker       - sendet regelmaessig die GPS-Position (alle 2 Minuten)
  //   4 Lost & Found  - sendet alle 5 Minuten einen Hilfe-Text mit Position
  uint8_t rolle = 0;
  static const int ROLLEN = 5;
  static const char *rolleName(int r) {
    static const char *N[ROLLEN] = { "Client", "Mute", "Hidden", "Tracker", "Lost&Found" };
    return N[(r < 0 || r >= ROLLEN) ? 0 : r];
  }
  uint32_t posGesendetAb = 0;              // letzte eigene Position (Tracker / Lost & Found)

  // Eigener Standort (setzt main.cpp aus dem GPS, solange die LoRa-Seite offen ist).
  double meinLat = 0, meinLon = 0;
  Gefunden *geraetFinden(const String &wer) {
    for (Gefunden &g : geraete) if (g.name == wer) return &g;
    return nullptr;
  }
  int    meinAkku = -1;                  // vom Hauptprogramm (Prozent), fuer Meshtastic-Telemetrie
  bool   meinFix = false;

  // MeshCore-Direktnachricht: Name des Kontakts ("" = Kanal "Public").
  String dmZiel;

  // ---------- MeshCore-Kanaele (GroupChannel: Name + 16-Byte-Schluessel) ----------
  // [0] = "Public" (fest). "#name" = Hashtag-Kanal, Schluessel = SHA256("#name")[0..15]
  // (wie die MeshCore-App). Sonst private Gruppe mit eigenem Zufallsschluessel.
  // Gespeichert im NVS "adv"/"mckanal" (ohne Public), aktiver Kanal in "mckakt".
  struct McKanal { char name[20]; uint8_t key[16]; };
  static const size_t KANAELE_MAX = 8;
  std::vector<McKanal> mcKanaele;
  int mcKanalAktiv = 0;
  void kanaeleSicher() {
    if (!mcKanaele.empty()) return;
    McKanal pub = {}; strlcpy(pub.name, "Public", sizeof pub.name); memcpy(pub.key, MC_PSK, 16);
    mcKanaele.push_back(pub);
    Preferences p; p.begin("adv", true);
    const size_t l = p.getBytesLength("mckanal");
    if (l && l % sizeof(McKanal) == 0 && l / sizeof(McKanal) < KANAELE_MAX) {
      std::vector<McKanal> v(l / sizeof(McKanal));
      p.getBytes("mckanal", v.data(), l);
      for (McKanal &k : v) { k.name[19] = 0; mcKanaele.push_back(k); }
    }
    mcKanalAktiv = p.getInt("mckakt", 0);
    p.end();
    if (mcKanalAktiv < 0 || mcKanalAktiv >= (int)mcKanaele.size()) mcKanalAktiv = 0;
  }
  void kanaeleSpeichern() {
    Preferences p; p.begin("adv", false);
    if (mcKanaele.size() <= 1) p.remove("mckanal");
    else p.putBytes("mckanal", mcKanaele.data() + 1, (mcKanaele.size() - 1) * sizeof(McKanal));
    p.putInt("mckakt", mcKanalAktiv);
    p.end();
  }
  static bool kanalPrivat(const McKanal &k) { return k.name[0] != '#' && strcmp(k.name, "Public"); }
  static String kanalSchluesselHex(const McKanal &k) {
    String h; char t[3];
    for (int q = 0; q < 16; q++) { snprintf(t, sizeof t, "%02x", k.key[q]); h += t; }
    return h;
  }
  void kanalWaehlen(int i) {
    kanaeleSicher();
    if (i >= 0 && i < (int)mcKanaele.size()) { mcKanalAktiv = i; kanaeleSpeichern(); }
  }
  void kanalLoeschen(int i) {
    kanaeleSicher();
    if (i <= 0 || i >= (int)mcKanaele.size()) return;      // Public bleibt
    mcKanaele.erase(mcKanaele.begin() + i);
    if (mcKanalAktiv == i) mcKanalAktiv = 0; else if (mcKanalAktiv > i) mcKanalAktiv--;
    kanaeleSpeichern();
  }
  // Eingabe: "#wandern" (Hashtag), "Familie" (neue private Gruppe, Zufallsschluessel)
  // oder "Familie 0123...ef" (private Gruppe mit 32-stelligem Hex-Schluessel beitreten).
  // Rueckgabe: "" = ok, sonst Fehlertext.
  String kanalHinzufuegen(String e) {
    kanaeleSicher();
    e.trim();
    if (!e.length()) return T("Bitte Namen eingeben", "Please enter a name");
    if (mcKanaele.size() >= KANAELE_MAX) return T("Höchstens 7 Kanäle", "7 channels max");
    McKanal k = {};
    if (e[0] == '#') {
      e.toLowerCase();
      String n = "#";
      for (size_t q = 1; q < e.length(); q++) { const char c = e[q]; if (isalnum((unsigned char)c) || c == '-' || c == '_') n += c; }
      if (n.length() < 2) return T("Name nach # fehlt", "Name after # missing");
      if (n.length() > 19) n = n.substring(0, 19);
      strlcpy(k.name, n.c_str(), sizeof k.name);
      uint8_t h[32]; sha256((const uint8_t *)k.name, strlen(k.name), h); memcpy(k.key, h, 16);
    } else {
      const int sp = e.lastIndexOf(' ');
      String n = e, hex;
      if (sp > 0 && e.length() - sp - 1 == 32) { n = e.substring(0, sp); hex = e.substring(sp + 1); n.trim(); }
      if (n.equalsIgnoreCase("Public")) return T("Public gibt es schon", "Public already exists");
      if (n.length() > 19) n = n.substring(0, 19);
      strlcpy(k.name, n.c_str(), sizeof k.name);
      if (hex.length()) {
        for (int q = 0; q < 16; q++) {
          char t[3] = { hex[q * 2], hex[q * 2 + 1], 0 }; char *ende;
          k.key[q] = (uint8_t)strtoul(t, &ende, 16);
          if (*ende || !isxdigit((unsigned char)t[0]) || !isxdigit((unsigned char)t[1])) return T("Schlüssel: nur 0-9 a-f", "Key: only 0-9 a-f");
        }
      } else esp_fill_random(k.key, 16);
    }
    for (const McKanal &v : mcKanaele)
      if (!strcasecmp(v.name, k.name)) return T("Kanal gibt es schon", "Channel already exists");
    mcKanaele.push_back(k);
    mcKanalAktiv = mcKanaele.size() - 1;
    kanaeleSpeichern();
    return "";
  }
  static uint8_t kanalHash(const McKanal &k) { uint8_t h[32]; sha256(k.key, 16, h); return h[0]; }
  // Privat schreiben geht an Kontakte, deren Visitenkarte (Schluessel) wir kennen
  // und die ein Chat-Geraet sind (Repeater/Raum/Sensor verstehen keinen Text).
  // MeshCore: eigene Visitenkarte sofort senden (Menue "Visitenkarte", wie "Send Advert" der App).
  void visitenkarteJetzt() { if (proto == P_MESHCORE && an) { mcAdvertFaellig = millis(); meldung = T("Visitenkarte gesendet", "Advert sent"); } }
  // true = Kontakt mit Schluessel bekannt (Visitenkarte empfangen), egal welcher Typ.
  bool kontaktBekannt(const String &wer) {
    return (proto == P_MESHCORE && mcKontaktName(wer)) || (proto == P_MESHTASTIC && mtKontaktName(wer));
  }
  // Meshtastic: Schluessel eines Nodes holen. Eine normale Steckbrief-Anfrage beantwortet die
  // Firmware demselben Geraet nur alle 12 Stunden. Auf "ich kenne deinen Schluessel nicht"
  // (Routing-Fehler PKI_UNKNOWN_PUBKEY, ReliableRouter::sniffReceived) schickt sie ihn dagegen.
  // Erst geht unser Steckbrief raus, kurz danach die Bitte.
  bool schluesselHolen(const String &wer) {
    if (proto != P_MESHTASTIC || !an) return false;
    if (schluesselUnterwegs(wer)) return true;             // hoechstens alle 60 s, eher antwortet die Firmware nicht
    uint32_t node = 0;
    for (const MtName &m : mtNamen) if (m.name == wer) node = m.node;
    if (!node && wer.length() == 9 && wer[0] == '!') node = strtoul(wer.c_str() + 1, nullptr, 16);
    if (!node || node == mtNode || !meshtasticInfoSenden(true, node)) return false;   // KrümelOS v1.2 antwortet schon darauf
    mtBitteAn = node; mtBitteWer = wer; mtBitteSeit = millis(); mtBitteOffen = true;
    return true;
  }
  bool schluesselUnterwegs(const String &wer) const {
    return mtBitteAn && mtBitteWer == wer && millis() - mtBitteSeit < 60000UL;
  }
  String umbenanntAlt, umbenanntNeu;   // Node heisst jetzt anders (Name kam erst mit dem Steckbrief)
  bool dmMoeglich(const String &wer) {
    if (proto == P_MESHTASTIC) return mtKontaktName(wer) != nullptr;   // Schluessel aus dem Steckbrief
    if (proto != P_MESHCORE) return false;
    const McKontakt *k = mcKontaktName(wer);
    return k && k->art == 1;
  }

  void starten(SPIClass &spi) {
    meldung = "";
    an = false;
    const RadioCfg c = cfgFuer(proto);
    if (!c.verfuegbar) { meldung = String(protoName(proto)) + " folgt bald"; return; }
    if (!antenneSchalten()) { meldung = T("Kein LoRa-Cap gefunden", "No LoRa cap found"); return; }
    pinMode(12, OUTPUT);
    digitalWrite(12, HIGH);               // SD-Karte abgewaehlt halten
    if (!radio) radio = new SX1262(new Module(5, 4, 3, 6, spi));
    int16_t e = radio->begin(c.freq, c.bw, c.sf, c.cr, c.sync, 10, c.preamble, 3.0, true);
    if (e == RADIOLIB_ERR_NONE) e = radio->setCRC(2);
    if (e == RADIOLIB_ERR_NONE) e = radio->startReceive();
    if (e != RADIOLIB_ERR_NONE) { meldung = T("LoRa-Fehler ", "LoRa error ") + String(e); radio->sleep(); return; }
    an = true;
    fremdPakete = 0;
    verlauf.clear(); verlaufStatus.clear(); eingabe = ""; geraete.clear(); ansicht = CHAT;  // frisch je Modus
    geraeteOben = 0;
    // Meshtastic-Knotennummer = die letzten 4 Bytes der MAC. Die ersten 3 sind nur die
    // Herstellerkennung und bei vielen Geraeten gleich. (getEfuseMac: Byte 0 der MAC steht unten.)
    const uint64_t mac = ESP.getEfuseMac();
    mtNode = 0;
    for (int i = 2; i < 6; i++) mtNode = (mtNode << 8) | (uint8_t)(mac >> (8 * i));
    if (mtNode < 4 || mtNode == MT_ALLE) mtNode = 0x12345678;   // reservierte Nummern
    if (proto == P_MESHCORE) {            // MeshCore-Kanalhash = SHA256(PSK)[0]
      uint8_t hh[32]; sha256(MC_PSK, 16, hh); mcKanalHash = hh[0];
    }
    beaconAb = millis() - 20000;          // bald das erste Lebenszeichen (nur Eigen-Modus)
    mtInfoAb = 0;
    mtInfoFaellig = (rolle == 2) ? 0 : millis() + 3000;   // Steckbrief kurz nach dem Start (nicht "Hidden")
    mtNamen.clear();
    for (MtGesehen &g : mtGesehen) g = {};
    for (MtRelay &r : mtRelays) r.aktiv = false;
    mtEigen.aktiv = false;
    mtAntwortAb = 0;
    mtBitteBeantwortet = 0;
    mtBitteAn = 0; mtBitteOffen = false; mtBitteWer = umbenanntAlt = umbenanntNeu = "";
    posGesendetAb = 0; mtFixSeit = 0; telemetrieAb = 0;
    mcAdvertFaellig = millis() + 4000;    // MeshCore: Visitenkarte kurz nach dem Start
    mcAdvertMitOrt = false;
    dmZiel = "";
    mcEigen.aktiv = false; mcWarte.aktiv = false;
    for (uint32_t &g : mcGesehen) g = 0;
    for (uint32_t &g : mcDmGesehen) g = 0;
    if (proto == P_MESHTASTIC) {          // PKI-Schluessel + gespeicherte Kontakte (mit Schluessel)
      mtSchluesselLaden();
      mtKontakteLaden();
      for (const MtKontakt &k : mtKontakte) {
        mtNamen.push_back({ k.node, String(k.name) });
        if (geraete.size() < GERAETE_MAX)
          geraete.push_back({ String(k.name), 0, 0, false, 0, 0, -1, -1, 0, 0 });
      }
    }
    if (proto == P_MESHCORE) {            // Schluessel + gespeicherte Kontakte gleich laden
      mcSchluesselLaden();
      mcKontakteLaden();
      kanaeleSicher();
      for (const McKontakt &k : mcKontakte) {   // als "gespeichert" (wann = 0) in die Node-Liste
        if (geraete.size() >= GERAETE_MAX) break;
        const bool o = k.lat || k.lon;
        geraete.push_back({ String(k.name), 0, 0, o, k.lat / 1e6, k.lon / 1e6, -1, -1, k.art, 0 });
      }
    }
  }

  void beenden() {
    if (an) radio->sleep();
    an = false;
    ansicht = CHAT;
  }

  // Rueckgabe true: neue Nachricht im Chat.
  bool takt() {
    bool neu = false;
    if (an && digitalRead(4)) {           // G4 (DIO1) hoch = Paket da
      uint8_t b[256];
      const size_t n = radio->getPacketLength();
      const int16_t e = radio->readData(b, min(n, sizeof b));
      const int dbm = (int)radio->getRSSI();
      radio->startReceive();
      if (e == RADIOLIB_ERR_NONE && n) {
        letzteDbm = dbm;
        jeEmpfangen = true;
        if (proto != P_EIGEN) {           // Meshtastic/MeshCore: dekodieren
          fremdPakete++;
          const bool neuText = (proto == P_MESHTASTIC) ? meshtasticEmpfang(b, n, dbm)
                                                        : meshcoreEmpfang(b, n, dbm);
          return neuText;
        }
        String s;
        for (size_t i = 0; i < n && s.length() < 100; i++)
          s += (b[i] >= 32 && b[i] < 127) ? (char)b[i] : '?';
        const String von = absender(s);
        // Lebenszeichen = "Name~[lat,lon]". Eine Nachricht ("Name: text") darf
        // selbst ein "~" enthalten - darum zaehlt die Tilde nur VOR einem ": ".
        const int tilde = s.indexOf('~'), dp = s.indexOf(": ");
        if (tilde >= 0 && (dp < 0 || tilde < dp)) {                                   // Lebenszeichen, evtl. mit Ort
          double la = 0, lo = 0;
          bool hatOrt = false;
          const String rest = s.substring(tilde + 1);
          const int komma = rest.indexOf(',');
          if (komma > 0) {
            la = rest.substring(0, komma).toDouble();
            lo = rest.substring(komma + 1).toDouble();
            hatOrt = (la != 0 || lo != 0);
          }
          geraetMerken(von, dbm, hatOrt, la, lo);
          meldung = von + T(" ist da (", " is here (") + String(dbm) + " dBm)";
        } else {                                            // echte Nachricht
          geraetMerken(von, dbm, false, 0, 0);
          merken(s);
          meldung = T("Empfang ", "Received ") + String(dbm) + " dBm";
          neu = true;
        }
      }
    }
    if (an && proto == P_EIGEN) beacon();
    if (an && proto == P_MESHTASTIC && mtInfoFaellig && millis() >= mtInfoFaellig) {
      mtInfoFaellig = 0;
      meshtasticInfoSenden(true);         // want_response: andere schicken ihren Namen zurueck
    }
    if (an && proto == P_MESHTASTIC) meshtasticTimer();
    if (an && proto == P_MESHCORE) meshcoreTimer();
    return neu;
  }

  void senden() {
    if (!an || !eingabe.length()) return;
    if (proto != P_EIGEN) {               // Meshtastic/MeshCore
      if (proto == P_MESHTASTIC && rolle != 2 && (!mtInfoAb || millis() - mtInfoAb > 3600000UL))
        meshtasticInfoSenden(false);      // Namen auffrischen, damit er beim Text bekannt ist
      const bool dm = (proto != P_EIGEN && dmZiel.length());
      const bool ok = (proto == P_MESHTASTIC) ? (dm ? meshtasticDmSenden(eingabe) : meshtasticSenden(eingabe))
                    : dm ? meshcoreDmSenden(eingabe) : meshcoreSenden(eingabe);
      if (!ok) { if (!meldung.length()) meldung = T("Sendefehler", "Send error"); return; }
      String tag;                         // eigener Text in anderem Kanal als Public: "[#kanal] "
      if (proto == P_MESHCORE && !dm && mcKanalAktiv > 0 && mcKanalAktiv < (int)mcKanaele.size())
        tag = String("[") + mcKanaele[mcKanalAktiv].name + "] ";
      merken(dm ? "> @" + dmZiel + ": " + eingabe : "> " + tag + eingabe);
      if (proto == P_MESHTASTIC && mtEigen.aktiv && mtEigen.versuche == 1) {   // Haken: wartet
        mtEigen.nummer = merkZaehler - 1; statusSetzen(mtEigen.nummer, 1);
      }
      if (proto == P_MESHCORE && mcEigen.aktiv) {   // Haken: wartet auf Repeater bzw. Empfaenger
        mcEigen.nummer = merkZaehler - 1; statusSetzen(mcEigen.nummer, 1);
      }
      eingabe = "";
      meldung = T("Gesendet", "Sent");
      return;
    }
    const String s = name() + ": " + eingabe;
    const uint32_t ms = radio->getTimeOnAir(s.length()) / 1000 + 1;
    if (!budgetFrei(ms)) { meldung = T("Sendezeit verbraucht, warten", "Airtime used up, wait"); return; }
    const int16_t e = radio->transmit((uint8_t *)s.c_str(), s.length());
    gesendet.push_back({ millis(), ms });
    radio->startReceive();
    if (e != RADIOLIB_ERR_NONE) { meldung = T("Sendefehler ", "Send error ") + String(e); return; }
    merken("> " + eingabe);
    eingabe = "";
    meldung = T("Gesendet", "Sent");
  }

private:
  SX1262 *radio = nullptr;
  struct Sendung { uint32_t wann, ms; };
  std::vector<Sendung> gesendet;
  uint32_t beaconAb = 0;
  uint32_t mtNode = 0;                 // eigene Meshtastic-Knotennummer
  uint8_t  mcKanalHash = 0;            // MeshCore-Kanalhash (SHA256(PSK)[0])
  uint32_t mtInfoAb = 0, mtInfoFaellig = 0;   // Meshtastic-Steckbrief (NODEINFO_APP)
  struct MtName { uint32_t node; String name; };

  // ---------- Meshtastic-PKI (Direktnachrichten, ab Firmware 2.5) ----------
  // Quelle: meshtastic/firmware CryptoEngine.cpp + Router.cpp (perhapsEncode/perhapsDecode):
  //  - Schluesselpaar Curve25519 (X25519), public_key steht im Steckbrief (User, Feld 8).
  //  - Geheimnis = SHA256(X25519(eigener priv, fremder pub)) -> AES-256-CCM, Tag 8 Byte.
  //  - Nonce (13 Byte) = packetId(4) | extraNonce(4) | fromNode(4) | 0.
  //  - Funkpaket: Kanal-Byte 0, Nutzdaten = Chiffrat | Tag(8) | extraNonce(4).
  uint8_t mtPrv[32], mtPub[32];
  bool    mtSchluessel = false;
  void mtSchluesselLaden() {
    if (mtSchluessel) return;
    // Selbsttest mit dem Testwert aus RFC 7748 (6.1) - Ergebnis im seriellen Log.
    static const uint8_t TA[32] = { 0x77,0x07,0x6d,0x0a,0x73,0x18,0xa5,0x7d,0x3c,0x16,0xc1,0x72,0x51,0xb2,0x66,0x45,
                                    0xdf,0x4c,0x2f,0x87,0xeb,0xc0,0x99,0x2a,0xb1,0x77,0xfb,0xa5,0x1d,0xb9,0x2c,0x2a };
    static const uint8_t TP[32] = { 0x85,0x20,0xf0,0x09,0x89,0x30,0xa7,0x54,0x74,0x8b,0x7d,0xdc,0xb4,0x3e,0xf7,0x5a,
                                    0x0d,0xbf,0x3a,0x0d,0x26,0x38,0x1a,0xf4,0xeb,0xa4,0xa9,0x8e,0xaa,0x9b,0x4e,0x6a };
    uint8_t tp[32]; x25519_public(tp, TA);
    Serial.printf("[PKI] X25519-Selbsttest %s\n", memcmp(tp, TP, 32) ? "FEHLER" : "ok");
    Preferences p; p.begin("adv", false);
    if (p.getBytes("mtprv", mtPrv, 32) == 32 && p.getBytes("mtpub", mtPub, 32) == 32) mtSchluessel = true;
    else {
      esp_fill_random(mtPrv, 32);
      mtPrv[0] &= 248; mtPrv[31] &= 127; mtPrv[31] |= 64;  // geklemmt wie Curve25519::dh1
      x25519_public(mtPub, mtPrv);
      p.putBytes("mtprv", mtPrv, 32); p.putBytes("mtpub", mtPub, 32);
      mtSchluessel = true;
    }
    p.end();
  }
  bool mtPkiSchluessel(const uint8_t pub[32], uint8_t key[32]) {
    mtSchluesselLaden();
    uint8_t s[32];
    if (!x25519(s, mtPrv, pub)) return false;              // schwacher Schluessel
    sha256(s, 32, key);                                    // CryptoEngine::hash
    return true;
  }
  static void mtPkiNonce(uint8_t n[13], uint32_t id, uint32_t extra, uint32_t from) {
    memset(n, 0, 13); memcpy(n, &id, 4); memcpy(n + 4, &extra, 4); memcpy(n + 8, &from, 4);
  }
  bool mtPkiVerschluesseln(const uint8_t pub[32], uint32_t id, uint32_t from,
                           const uint8_t *in, size_t n, uint8_t *aus) {
    uint8_t key[32]; if (!mtPkiSchluessel(pub, key)) return false;
    const uint32_t extra = esp_random();
    uint8_t nonce[13]; mtPkiNonce(nonce, id, extra, from);
    mbedtls_ccm_context c; mbedtls_ccm_init(&c);
    bool ok = mbedtls_ccm_setkey(&c, MBEDTLS_CIPHER_ID_AES, key, 256) == 0
           && mbedtls_ccm_encrypt_and_tag(&c, n, nonce, 13, nullptr, 0, in, aus, aus + n, 8) == 0;
    mbedtls_ccm_free(&c);
    memcpy(aus + n + 8, &extra, 4);
    return ok;
  }
  bool mtPkiEntschluesseln(const uint8_t pub[32], uint32_t id, uint32_t from,
                           const uint8_t *in, size_t n, uint8_t *aus) {
    if (n <= 12) return false;
    uint8_t key[32]; if (!mtPkiSchluessel(pub, key)) return false;
    uint32_t extra; memcpy(&extra, in + n - 4, 4);
    uint8_t nonce[13]; mtPkiNonce(nonce, id, extra, from);
    mbedtls_ccm_context c; mbedtls_ccm_init(&c);
    bool ok = mbedtls_ccm_setkey(&c, MBEDTLS_CIPHER_ID_AES, key, 256) == 0
           && mbedtls_ccm_auth_decrypt(&c, n - 12, nonce, 13, nullptr, 0, in, aus, in + n - 12, 8) == 0;
    mbedtls_ccm_free(&c);
    return ok;
  }

  // Meshtastic-Kontakte mit Schluessel (aus Steckbriefen), NVS "adv"/"mtkont", max. 20.
  struct MtKontakt { uint32_t node; uint8_t pub[32]; char name[25]; };
  std::vector<MtKontakt> mtKontakte;
  bool mtKontakteGeladen = false;
  void mtKontakteLaden() {
    if (mtKontakteGeladen) return;
    mtKontakteGeladen = true;
    Preferences p; p.begin("adv", true);
    const size_t l = p.getBytesLength("mtkont");
    if (l && l % sizeof(MtKontakt) == 0 && l / sizeof(MtKontakt) <= KONTAKTE_MAX) {
      mtKontakte.resize(l / sizeof(MtKontakt));
      p.getBytes("mtkont", mtKontakte.data(), l);
      for (MtKontakt &k : mtKontakte) k.name[24] = 0;
    }
    p.end();
  }
  MtKontakt *mtKontaktName(const String &wer) {
    for (MtKontakt &k : mtKontakte) if (wer == k.name) return &k;
    return nullptr;
  }
  MtKontakt *mtKontaktNode(uint32_t node) {
    for (MtKontakt &k : mtKontakte) if (k.node == node) return &k;
    return nullptr;
  }
  void mtKontaktMerken(uint32_t node, const String &nm, const uint8_t *pub) {
    mtKontakteLaden();
    // Gleicher Schluessel unter anderer Nummer = dasselbe Geraet mit neuer Knotennummer
    // (KruemelOS vor v1.3): alten Eintrag ersetzen, sonst gingen Nachrichten an die alte Nummer.
    for (size_t i = mtKontakte.size(); i-- > 0; )
      if (mtKontakte[i].node != node && !memcmp(mtKontakte[i].pub, pub, 32)) {
        const uint32_t alt = mtKontakte[i].node;
        for (size_t m = mtNamen.size(); m-- > 0; ) if (mtNamen[m].node == alt) mtNamen.erase(mtNamen.begin() + m);
        mtKontakte.erase(mtKontakte.begin() + i);
      }
    if (MtKontakt *k = mtKontaktNode(node)) {
      if (!memcmp(k->pub, pub, 32) && nm == k->name) return;   // unveraendert
      memcpy(k->pub, pub, 32); strlcpy(k->name, nm.c_str(), sizeof k->name);
    } else {
      if (mtKontakte.size() >= KONTAKTE_MAX) mtKontakte.erase(mtKontakte.begin());   // aeltesten raus
      MtKontakt neu = {}; neu.node = node; memcpy(neu.pub, pub, 32); strlcpy(neu.name, nm.c_str(), sizeof neu.name);
      mtKontakte.push_back(neu);
    }
    Preferences p; p.begin("adv", false);
    p.putBytes("mtkont", mtKontakte.data(), mtKontakte.size() * sizeof(MtKontakt));
    p.end();
  }
  std::vector<MtName> mtNamen;         // gehoerte Meshtastic-Namen
  String mtNameVon(uint32_t node) const {
    for (const MtName &m : mtNamen) if (m.node == node) return m.name;
    char t[12]; snprintf(t, sizeof t, "!%08x", (unsigned)node); return t;
  }

  // ---------- Meshtastic: Weiterleiten + Bestaetigen ----------
  // So funktioniert die Bestaetigung bei Kanal-Nachrichten (meshtastic/firmware
  // ReliableRouter + FloodingRouter): Der Absender wiederholt seine Nachricht
  // (insgesamt 3 Versuche), bis er hoert, dass IRGENDEIN Node sie weiterfunkt
  // ("implizites ACK"). Darum funken wir fremde Pakete einmal weiter (hop_limit-1).
  // Direktnachrichten an uns mit want_ack bekommen ein echtes ROUTING-ACK.
  static const uint32_t MT_ALLE = 0xFFFFFFFF;
  struct MtGesehen { uint32_t from, id; };
  MtGesehen mtGesehen[32] = {};        // zuletzt gehoerte Pakete (gegen Doppelte)
  uint8_t   mtGesehenPos = 0;
  struct MtRelay { bool aktiv; uint32_t from, id, faellig; uint8_t len; uint8_t b[256]; };
  MtRelay mtRelays[3] = {};            // wartende Weiterleitungen
  struct MtEigen { bool aktiv, dm; uint32_t id, faellig, nummer; uint8_t versuche, len; uint8_t b[200]; };
  MtEigen mtEigen = {};                // eigene Text-Nachricht, bis jemand sie weiterfunkt
  uint32_t mtAntwortAb = 0;            // letzte Steckbrief-Antwort (Drossel)
  uint32_t mtBitteBeantwortet = 0;
  uint32_t mtBitteAn = 0, mtBitteSeit = 0;   // Bitte um den Schluessel (schluesselHolen)
  bool     mtBitteOffen = false;
  String   mtBitteWer;

  bool mtSchonGesehen(uint32_t from, uint32_t id) {
    for (const MtGesehen &g : mtGesehen) if (g.id == id && g.from == from && id) return true;
    mtGesehen[mtGesehenPos] = { from, id };
    mtGesehenPos = (mtGesehenPos + 1) % 32;
    return false;
  }

  // Hops fuer eine Antwort: der Hinweg plus ein Sprung Reserve, mindestens der Standard 3.
  static uint8_t mtAntwortHops(uint8_t flags) {
    const int gestartet = flags >> 5, uebrig = flags & 7;
    return (uint8_t)constrain(gestartet - uebrig + 1, 3, 7);
  }

  // Entscheidet bei jedem gehoerten Paket, ob wir es (spaeter) weiterfunken.
  void mtWeiterleitenPruefen(const uint8_t *buf, size_t n, uint32_t to, uint32_t from,
                             uint32_t id, bool doppelt) {
    const uint8_t flags = buf[12], hl = flags & 7, hs = flags >> 5;
    MtRelay *wartend = nullptr;
    for (MtRelay &r : mtRelays) if (r.aktiv && r.from == from && r.id == id) wartend = &r;
    if (doppelt) {
      const bool wiederholt = hs > 0 && hs == hl;          // Absender wiederholt selbst
      if (!wiederholt) { if (wartend) wartend->aktiv = false; return; }   // schon von anderem weitergefunkt
      if (wartend) return;                                 // steht schon in der Warteschlange
    }
    if (rolle == 1) return;                                // Client Mute: nie weiterfunken
    if (rolle == 2 && buf[13] != MT_KANAL_HASH) return;    // Hidden: nur eigener Kanal
    if (to == mtNode || from == mtNode || id == 0 || hl == 0 || n > 255) return;
    if (buf[14] != 0 && buf[14] != (uint8_t)(mtNode & 0xFF)) return;   // gezielt an anderen Nachbarn
    MtRelay *frei = nullptr;
    for (MtRelay &r : mtRelays) if (!r.aktiv) { frei = &r; break; }
    if (!frei) return;
    frei->aktiv = true; frei->from = from; frei->id = id; frei->len = (uint8_t)n;
    memcpy(frei->b, buf, n);
    frei->b[12] = (flags & ~7) | (hl - 1);                 // hop_limit - 1, Rest bleibt
    frei->b[15] = (uint8_t)(mtNode & 0xFF);                // relay_node = wir
    frei->faellig = millis() + random(400, 2200);          // kurz warten, andere evtl. zuerst
  }

  // Unser eigenes Paket kam zurueck: ein Node hat es weitergefunkt = angekommen.
  void mtEchoGehoert(uint32_t id) {
    // Privatnachricht: Weiterfunken heisst noch nicht angekommen -> auf das echte ACK warten.
    if (mtEigen.aktiv && mtEigen.id == id && !mtEigen.dm) {
      mtEigen.aktiv = false;
      meldung = T("Angekommen (weitergefunkt)", "Arrived (relayed)");
      if (weitergefunkt < 255) weitergefunkt++;
      statusSetzen(mtEigen.nummer, 2);
    }
  }

  void mtRoh(const uint8_t *b, size_t len) {               // fertiges Paket senden
    const uint32_t ms = radio->getTimeOnAir(len) / 1000 + 1;
    if (!budgetFrei(ms)) return;
    radio->transmit((uint8_t *)b, len);
    gesendet.push_back({ millis(), ms });
    radio->startReceive();
  }

  uint32_t mtFixSeit = 0;              // seit wann GPS-Fix (erste Position etwas spaeter)
  uint32_t telemetrieAb = 0;           // letzte Akku-Meldung

  // TELEMETRY_APP (portnum 67): Telemetry { time (1, fixed32), device_metrics (2) {
  // battery_level (1), uptime_seconds (5) } }.
  bool meshtasticTelemetrie() {
    uint8_t m[16]; size_t ml = 0;
    m[ml++] = 0x08; m[ml++] = (uint8_t)constrain(meinAkku, 0, 100);
    uint32_t up = millis() / 1000;
    m[ml++] = 0x28; do { uint8_t b = up & 0x7f; up >>= 7; m[ml++] = b | (up ? 0x80 : 0); } while (up);
    uint8_t t[28]; size_t tl = 0;
    const time_t jetzt = time(nullptr);
    if (jetzt > 1700000000) { const uint32_t ts = (uint32_t)jetzt; t[tl++] = 0x0D; memcpy(t + tl, &ts, 4); tl += 4; }
    t[tl++] = 0x12; t[tl++] = (uint8_t)ml; memcpy(t + tl, m, ml); tl += ml;
    uint8_t d[40]; size_t dl = 0;
    d[dl++] = 0x08; d[dl++] = 0x43;                        // portnum = 67
    d[dl++] = 0x12; d[dl++] = (uint8_t)tl; memcpy(d + dl, t, tl); dl += tl;
    return meshtasticPaket(d, dl);
  }

  // POSITION_APP (portnum 3), Position-Protobuf: latitude_i (1, sfixed32), longitude_i
  // (2, sfixed32), time (4, fixed32), location_source (5) = LOC_INTERNAL, precision_bits (23) = 32.
  bool meshtasticPosition() {
    const int32_t la = (int32_t)lround(meinLat * 1e7), lo = (int32_t)lround(meinLon * 1e7);
    const time_t jetzt = time(nullptr);
    const uint32_t ts = jetzt > 1700000000 ? (uint32_t)jetzt : 0;
    uint8_t p[32]; size_t pl = 0;
    p[pl++] = 0x0D; memcpy(p + pl, &la, 4); pl += 4;
    p[pl++] = 0x15; memcpy(p + pl, &lo, 4); pl += 4;
    if (ts) { p[pl++] = 0x25; memcpy(p + pl, &ts, 4); pl += 4; }
    p[pl++] = 0x28; p[pl++] = 0x02;
    p[pl++] = 0xB8; p[pl++] = 0x01; p[pl++] = 32;
    uint8_t d[40]; size_t dl = 0;
    d[dl++] = 0x08; d[dl++] = 0x03;                        // portnum = 3 (POSITION_APP)
    d[dl++] = 0x12; d[dl++] = (uint8_t)pl; memcpy(d + dl, p, pl); dl += pl;
    return meshtasticPaket(d, dl);
  }
  // Lost & Found: eigener Hinweistext mit Position (\a = Klingel beim Empfaenger).
  bool meshtasticVerloren() {
    char t[64];
    snprintf(t, sizeof t, "Lost device, please help! Position: %.5f, %.5f\a", meinLat, meinLon);
    const size_t tl = strlen(t);
    uint8_t d[80]; size_t dl = 0;
    d[dl++] = 0x08; d[dl++] = 0x01; d[dl++] = 0x12; d[dl++] = (uint8_t)tl;
    memcpy(d + dl, t, tl); dl += tl;
    const bool ok = meshtasticPaket(d, dl);
    if (ok) merken(String("> Lost device: ") + String(meinLat, 5) + ", " + String(meinLon, 5));
    return ok;
  }

  void meshtasticTimer() {
    const uint32_t jetzt = millis();
    if (mtBitteOffen && jetzt - mtBitteSeit > 2500) { mtBitteOffen = false; meshtasticAck(mtBitteAn, 0, 3, MT_FEHLT_SCHLUESSEL); }
    // Client / Mute: Position alle 15 Min (wie position.broadcast_secs), Akku alle 30 Min
    // (device_update_interval). Hidden sendet von sich aus nichts.
    if ((rolle == 0 || rolle == 1) && meinFix) {
      if (!mtFixSeit) mtFixSeit = jetzt;
      if (jetzt - mtFixSeit > 15000 && (!posGesendetAb || jetzt - posGesendetAb >= 900000UL)) {
        posGesendetAb = jetzt;
        meshtasticPosition();
      }
    } else if (rolle == 0 || rolle == 1) mtFixSeit = 0;
    if (rolle != 2 && meinAkku >= 0 && (!telemetrieAb ? jetzt > 20000 : jetzt - telemetrieAb >= 1800000UL)) {
      telemetrieAb = jetzt;
      meshtasticTelemetrie();
    }
    if (rolle == 3 || rolle == 4) {                        // Tracker / Lost & Found
      if (!meinFix) mtFixSeit = 0;
      else if (!mtFixSeit) mtFixSeit = jetzt;
      const uint32_t takt = (rolle == 3) ? 120000UL : 300000UL;
      if (mtFixSeit && jetzt - mtFixSeit > 15000 && (!posGesendetAb || jetzt - posGesendetAb >= takt)) {
        posGesendetAb = jetzt;
        meshtasticPosition();
        if (rolle == 4) meshtasticVerloren();
      }
    }
    for (MtRelay &r : mtRelays)
      if (r.aktiv && (int32_t)(jetzt - r.faellig) >= 0) { r.aktiv = false; mtRoh(r.b, r.len); }
    if (mtEigen.aktiv && (int32_t)(jetzt - mtEigen.faellig) >= 0) {
      if (mtEigen.versuche >= 3) {
        mtEigen.aktiv = false; meldung = T("Kein Node hat bestätigt", "No node confirmed");
        statusSetzen(mtEigen.nummer, 3);
        return;
      }
      mtEigen.versuche++;
      mtEigen.faellig = jetzt + 8000;
      mtRoh(mtEigen.b, mtEigen.len);                       // gleiche id = Wiederholung
    }
  }

  // ROUTING_APP-ACK (portnum 5) wie MeshModule::allocAckNak: Routing{error_reason=NONE},
  // request_id = id des bestaetigten Pakets, an den Absender.
  // fehler != 0: Ablehnung (NAK), z.B. PKI_UNKNOWN_PUBKEY.
  static const uint8_t MT_KEIN_KANAL = 6, MT_FEHLT_SCHLUESSEL = 35;
  void meshtasticAck(uint32_t an, uint32_t reqId, uint8_t hops, uint8_t fehler = 0) {
    uint8_t d[12]; size_t dl = 0;
    d[dl++] = 0x08; d[dl++] = 0x05;                        // portnum = 5 (ROUTING_APP)
    d[dl++] = 0x12; d[dl++] = 0x02; d[dl++] = 0x18; d[dl++] = fehler;   // payload: error_reason
    if (reqId) { d[dl++] = 0x35; memcpy(d + dl, &reqId, 4); dl += 4; }   // 6: request_id (fixed32)
    meshtasticPaket(d, dl, an, hops);
  }

  // ---------- Krypto-Helfer (mbedtls) ----------
  static void sha256(const uint8_t *in, size_t n, uint8_t out[32]) {
    mbedtls_md(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), in, n, out);
  }
  static void hmac256(const uint8_t *key, size_t kl, const uint8_t *in, size_t n, uint8_t out[32]) {
    mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), key, kl, in, n, out);
  }
  // AES-128-CTR (Meshtastic): Ver- und Entschluesseln identisch.
  static void aesCtr(const uint8_t key[16], const uint8_t nonce[16],
                     const uint8_t *in, uint8_t *out, size_t len) {
    mbedtls_aes_context a; mbedtls_aes_init(&a);
    mbedtls_aes_setkey_enc(&a, key, 128);
    uint8_t nc[16]; memcpy(nc, nonce, 16);
    uint8_t sb[16]; size_t off = 0;
    mbedtls_aes_crypt_ctr(&a, len, &off, nc, sb, in, out);
    mbedtls_aes_free(&a);
  }
  // AES-128-ECB blockweise (MeshCore), enc=true/false.
  static void aesEcb(bool enc, const uint8_t key[16], const uint8_t *in, uint8_t *out, size_t len) {
    mbedtls_aes_context a; mbedtls_aes_init(&a);
    if (enc) mbedtls_aes_setkey_enc(&a, key, 128); else mbedtls_aes_setkey_dec(&a, key, 128);
    for (size_t o = 0; o < len; o += 16)
      mbedtls_aes_crypt_ecb(&a, enc ? MBEDTLS_AES_ENCRYPT : MBEDTLS_AES_DECRYPT, in + o, out + o);
    mbedtls_aes_free(&a);
  }

  // ---------- Meshtastic (Text, Standard-Kanal) ----------
  // Verschluesselt ein Data-Protobuf und sendet es mit 16-Byte-Kopf
  // (PacketHeader lt. meshtastic/firmware RadioInterface.h) an alle.
  // to = Empfaenger (MT_ALLE = an alle), hops = hop_limit/hop_start, merken = als
  // eigene Nachricht behalten und wiederholen, bis ein Node sie weiterfunkt.
  bool meshtasticPaket(const uint8_t *data, size_t dl, uint32_t to = MT_ALLE, uint8_t hops = 3,
                       bool merken = false, const uint8_t *pkiPub = nullptr) {
    if (dl > 160) return false;
    uint32_t id = esp_random(); if (!id) id = 1;
    uint8_t enc[160 + 12]; size_t el = dl;
    if (pkiPub) {                                          // Router::perhapsEncode: PKI statt Kanal
      if (!mtPkiVerschluesseln(pkiPub, id, mtNode, data, dl, enc)) { meldung = T("Schlüssel-Fehler", "Key error"); return false; }
      el = dl + 12;                                        // + Tag(8) + extraNonce(4)
    } else {
      uint8_t nonce[16]; memset(nonce, 0, 16);             // CryptoEngine::initNonce:
      memcpy(nonce, &id, 4); memcpy(nonce + 8, &mtNode, 4);  // packetId (64 Bit) | fromNode
      aesCtr(MT_PSK, nonce, data, enc, dl);
    }
    uint8_t buf[16 + 172];
    if (hops > 7) hops = 7;
    memcpy(buf + 0, &to, 4); memcpy(buf + 4, &mtNode, 4); memcpy(buf + 8, &id, 4);
    buf[12] = (uint8_t)((hops << 5) | hops);               // hop_start (<<5) | hop_limit
    if (pkiPub) buf[12] |= 0x08;                           // want_ack (Direktnachricht)
    buf[13] = pkiPub ? 0 : MT_KANAL_HASH;                  // Kanal 0 = PKI-verschluesselt
    buf[14] = 0;                                           // next_hop: unbekannt
    buf[15] = (uint8_t)(mtNode & 0xFF);                    // relay_node: letztes Byte der eigenen Nummer
    memcpy(buf + 16, enc, el);
    const size_t total = 16 + el;
    const uint32_t ms = radio->getTimeOnAir(total) / 1000 + 1;
    if (!budgetFrei(ms)) { meldung = T("Sendezeit verbraucht, warten", "Airtime used up, wait"); return false; }
    const int16_t e = radio->transmit(buf, total);
    gesendet.push_back({ millis(), ms });
    radio->startReceive();
    if (e != RADIOLIB_ERR_NONE) { meldung = T("Sendefehler ", "Send error ") + String(e); return false; }
    mtSchonGesehen(mtNode, id);
    if (merken && total <= sizeof mtEigen.b) {             // Wiederholen wie ReliableRouter
      if (mtEigen.aktiv) statusSetzen(mtEigen.nummer, 0);  // aeltere wird nicht mehr verfolgt
      mtEigen.aktiv = true; mtEigen.dm = pkiPub != nullptr; mtEigen.id = id; mtEigen.versuche = 1; mtEigen.len = (uint8_t)total;
      memcpy(mtEigen.b, buf, total);
      mtEigen.faellig = millis() + 8000;
    }
    return true;
  }
  bool meshtasticSenden(const String &txt) {
    uint8_t data[80]; size_t dl = 0;                       // Data-Protobuf
    data[dl++] = 0x08; data[dl++] = 0x01;                  // portnum = 1 (TEXT_MESSAGE_APP)
    size_t tl = txt.length(); if (tl > HOECHSTENS) tl = HOECHSTENS;
    data[dl++] = 0x12; data[dl++] = (uint8_t)tl;           // payload (len < 128)
    memcpy(data + dl, txt.c_str(), tl); dl += tl;
    return meshtasticPaket(data, dl, MT_ALLE, 3, true);
  }
  // Direktnachricht (PKI): gleicher Text-Inhalt, an einen Node, mit dessen Schluessel.
  bool meshtasticDmSenden(const String &txt) {
    const MtKontakt *k = mtKontaktName(dmZiel);
    if (!k) { meldung = T("Kein Schlüssel bekannt", "No key known"); return false; }
    uint8_t data[80]; size_t dl = 0;
    data[dl++] = 0x08; data[dl++] = 0x01;                  // portnum = 1 (TEXT_MESSAGE_APP)
    size_t tl = txt.length(); if (tl > HOECHSTENS) tl = HOECHSTENS;
    data[dl++] = 0x12; data[dl++] = (uint8_t)tl;
    memcpy(data + dl, txt.c_str(), tl); dl += tl;
    return meshtasticPaket(data, dl, k->node, 3, true, k->pub);
  }
  // Steckbrief (NODEINFO_APP = 4, Payload = User): id, long_name, short_name,
  // hw_model = M5STACK_CARDPUTER_ADV (112). Feldnummern aus mesh.proto.
  // an/antwortAuf: Antwort auf eine Steckbrief-Anfrage (request_id = deren id).
  bool meshtasticInfoSenden(bool antwortErbeten, uint32_t an = MT_ALLE, uint32_t antwortAuf = 0,
                            uint8_t hops = 3) {
    mtSchluesselLaden();
    uint8_t u[110]; size_t ul = 0;
    auto str = [&](uint8_t tag, const String &v, size_t maxL) {
      size_t l = v.length(); if (l > maxL) l = maxL;
      u[ul++] = tag; u[ul++] = (uint8_t)l; memcpy(u + ul, v.c_str(), l); ul += l;
    };
    char id[12]; snprintf(id, sizeof id, "!%08x", (unsigned)mtNode);
    str(0x0A, id, 9);                                      // 1: id
    str(0x12, name(), 24);                                 // 2: long_name (max. 24 Byte)
    str(0x1A, kurzName(), 4);                              // 3: short_name
    u[ul++] = 0x28; u[ul++] = 112;                         // 5: hw_model (varint 112)
    static const uint8_t ROLLE_WERT[ROLLEN] = { 0, 1, 8, 5, 9 };   // CLIENT, _MUTE, _HIDDEN, TRACKER, LOST_AND_FOUND
    if (ROLLE_WERT[rolle % ROLLEN]) { u[ul++] = 0x38; u[ul++] = ROLLE_WERT[rolle % ROLLEN]; }   // 7: role
    if (mtSchluessel) { u[ul++] = 0x42; u[ul++] = 32; memcpy(u + ul, mtPub, 32); ul += 32; }  // 8: public_key
    uint8_t data[130]; size_t dl = 0;
    data[dl++] = 0x08; data[dl++] = 0x04;                  // portnum = 4 (NODEINFO_APP)
    data[dl++] = 0x12; data[dl++] = (uint8_t)ul;           // payload = User
    memcpy(data + dl, u, ul); dl += ul;
    if (antwortErbeten) { data[dl++] = 0x18; data[dl++] = 0x01; }   // 3: want_response
    if (antwortAuf) { data[dl++] = 0x35; memcpy(data + dl, &antwortAuf, 4); dl += 4; }   // 6: request_id
    const bool ok = meshtasticPaket(data, dl, an, hops);
    if (ok) mtInfoAb = millis();
    return ok;
  }
  bool meshtasticEmpfang(const uint8_t *buf, size_t n, int dbm) {
    if (n < 16 + 2) return false;
    uint32_t to, from, id;
    memcpy(&to, buf, 4); memcpy(&from, buf + 4, 4); memcpy(&id, buf + 8, 4);
    if (from == mtNode) { mtEchoGehoert(id); return false; }   // eigenes Paket weitergefunkt
    const bool doppelt = mtSchonGesehen(from, id);
    mtWeiterleitenPruefen(buf, n, to, from, id, doppelt);  // auch fremde Kanaele (wie Meshtastic)
    if (doppelt) return false;                             // schon gesehen (Wiederholung/Relais)
    if (to != MT_ALLE && to != mtNode) return false;       // Direktnachricht an jemand anderen
    size_t pl = n - 16; if (pl > 240) return false;
    uint8_t dec[241];
    bool pki = false;
    if (buf[13] == 0 && to == mtNode && pl > 12) {         // Router::perhapsDecode: PKI zuerst
      const MtKontakt *k = mtKontaktNode(from);
      if (!k || !mtPkiEntschluesseln(k->pub, id, from, buf + 16, pl, dec)) {
        // Wie ReliableRouter: Absender Bescheid geben. Fehlt uns sein Schluessel, schickt er ihn daraufhin.
        if (buf[12] & 0x08) meshtasticAck(from, id, mtAntwortHops(buf[12]), k ? MT_KEIN_KANAL : MT_FEHLT_SCHLUESSEL);
        meldung = k ? T("Privat: Schlüssel passt nicht", "Private: key mismatch")
                    : T("Privat: Schlüssel fehlte, angefragt", "Private: key missing, requested");
        return false;
      }
      pl -= 12; pki = true;
    } else {
      if (buf[13] != MT_KANAL_HASH) return false;          // anderer Kanal
      uint8_t nonce[16]; memset(nonce, 0, 16);
      memcpy(nonce, &id, 4); memcpy(nonce + 8, &from, 4);
      aesCtr(MT_PSK, nonce, buf + 16, dec, pl);
    }
    (void)pki;
    uint32_t portnum = 0, reqId = 0; String text; bool haveText = false, wantResp = false;   // Data-Protobuf parsen
    size_t pOff = 0, pLen = 0;
    size_t i = 0;
    while (i < pl) {
      const uint8_t tag = dec[i++]; const uint8_t field = tag >> 3, wt = tag & 7;
      if (wt == 0) { uint64_t v = 0; int s = 0;
        while (i < pl) { uint8_t b = dec[i++]; v |= (uint64_t)(b & 0x7f) << s; s += 7; if (!(b & 0x80)) break; }
        if (field == 1) portnum = (uint32_t)v;
        if (field == 3) wantResp = v != 0;
      } else if (wt == 2) { uint64_t len = 0; int s = 0;
        while (i < pl) { uint8_t b = dec[i++]; len |= (uint64_t)(b & 0x7f) << s; s += 7; if (!(b & 0x80)) break; }
        if (i + len > pl) break;
        if (field == 2) { pOff = i; pLen = len; text = ""; for (uint64_t k = 0; k < len && text.length() < 120; k++) {
            const char c = dec[i + k]; text += (c >= 32 || c == '\n') ? c : '?'; } haveText = true; }
        i += len;
      } else if (wt == 5) { if (field == 6 && i + 4 <= pl) memcpy(&reqId, dec + i, 4); i += 4; }
      else if (wt == 1) i += 8;
      else break;
    }
    // ROUTING_APP (5) an uns mit request_id = unsere wartende Privatnachricht: ACK oder Fehler.
    if (portnum == 5 && to == mtNode && mtEigen.aktiv && mtEigen.dm && reqId == mtEigen.id) {
      uint32_t fehler = 0;
      for (size_t k = pOff; k + 1 < pOff + pLen; ) {       // Routing.error_reason (Feld 3, varint)
        const uint8_t tg = dec[k++];
        if ((tg & 7) != 0) break;
        uint32_t v = 0; int sh = 0;
        while (k < pOff + pLen) { const uint8_t bb = dec[k++]; v |= (uint32_t)(bb & 0x7f) << sh; sh += 7; if (!(bb & 0x80)) break; }
        if ((tg >> 3) == 3) fehler = v;
      }
      mtEigen.aktiv = false;
      if (!fehler) { statusSetzen(mtEigen.nummer, 2); meldung = T("Zugestellt", "Delivered"); if (zugestellt < 255) zugestellt++; }
      else { statusSetzen(mtEigen.nummer, 3);
        if (fehler == MT_FEHLT_SCHLUESSEL) meshtasticInfoSenden(false, from, 0, mtAntwortHops(buf[12]));   // unseren Schluessel schicken
        meldung = (fehler == 35 || fehler == 34) ? T("Gegenüber kennt unseren Schlüssel nicht", "Peer does not know our key") : T("Fehler ", "Error ") + String(fehler); }
    }
    const uint8_t *stKey = nullptr;
    if (portnum == 4 && pLen) {                            // Steckbrief: long_name (Feld 2) lesen
      size_t k = pOff; const size_t ende = pOff + pLen;
      while (k + 1 < ende) {
        const uint8_t tg = dec[k++]; const uint8_t wt2 = tg & 7;
        if (wt2 == 2) { const uint8_t l = dec[k++]; if (k + l > ende || l & 0x80) break;
          if ((tg >> 3) == 2 && l) {
            String nm; for (uint8_t q = 0; q < l && q < 24; q++) { const char c = dec[k + q]; nm += (c >= 32) ? c : '?'; }
            nodeUmbenennen(mtNameVon(from), nm);
            bool da = false;
            for (MtName &m : mtNamen) if (m.node == from) { m.name = nm; da = true; }
            if (!da) { if (mtNamen.size() >= 30) mtNamen.erase(mtNamen.begin()); mtNamen.push_back({ from, nm }); }
          }
          if ((tg >> 3) == 8 && l == 32) stKey = dec + k;   // public_key (PKI)
          k += l;
        } else if (wt2 == 0) { while (k < ende && (dec[k++] & 0x80)) {} }
        else break;
      }
    }
    if (stKey) {                                           // Schluessel fuer Direktnachrichten
      mtKontaktMerken(from, mtNameVon(from), stKey);
      if (from == mtBitteAn) { mtBitteAn = 0; mtBitteOffen = false; }
    }
    // Position (POSITION_APP 3): latitude_i (1) / longitude_i (2), sfixed32 * 1e-7.
    bool posDa = false; double pLa = 0, pLo = 0;
    if (portnum == 3 && pLen) {
      int32_t la = 0, lo = 0; bool hatLa = false, hatLo = false;
      size_t k = pOff; const size_t ende = pOff + pLen;
      while (k < ende) {
        const uint8_t tg = dec[k++]; const uint8_t f2 = tg >> 3, w2 = tg & 7;
        if (w2 == 5) { if (k + 4 > ende) break;
          if (f2 == 1) { memcpy(&la, dec + k, 4); hatLa = true; }
          if (f2 == 2) { memcpy(&lo, dec + k, 4); hatLo = true; }
          k += 4;
        } else if (w2 == 0) { while (k < ende && (dec[k++] & 0x80)) {} }
        else if (w2 == 1) k += 8;
        else if (w2 == 2) { const uint8_t l = dec[k++]; k += l; }
        else break;
      }
      if (hatLa && hatLo && (la || lo)) { posDa = true; pLa = la * 1e-7; pLo = lo * 1e-7; }
    }
    // Telemetrie (TELEMETRY_APP 67): device_metrics (2) -> battery_level (1).
    int akkuWert = -1;
    if (portnum == 67 && pLen) {
      size_t k = pOff; const size_t ende = pOff + pLen;
      while (k < ende) {
        const uint8_t tg = dec[k++]; const uint8_t f2 = tg >> 3, w2 = tg & 7;
        if (w2 == 2) { const uint8_t l = dec[k++]; if (k + l > ende) break;
          if (f2 == 2) {                                   // DeviceMetrics
            size_t q = k; const size_t e2 = k + l;
            while (q < e2) {
              const uint8_t t3 = dec[q++];
              if ((t3 & 7) == 0) { uint32_t v = 0; int sh = 0;
                while (q < e2) { const uint8_t bb = dec[q++]; v |= (uint32_t)(bb & 0x7f) << sh; sh += 7; if (!(bb & 0x80)) break; }
                if ((t3 >> 3) == 1) akkuWert = (int)min(v, (uint32_t)101);   // 101 = am Netzteil
              } else if ((t3 & 7) == 5) q += 4;
              else break;
            }
          }
          k += l;
        } else if (w2 == 5) k += 4;
        else if (w2 == 0) { while (k < ende && (dec[k++] & 0x80)) {} }
        else break;
      }
    }
    // Jemand bittet um unseren Schluessel (siehe schluesselHolen), wie Meshtastic hoechstens alle 60 s.
    if (portnum == 5 && to == mtNode && !reqId && pLen >= 2 && dec[pOff] == 0x18 && dec[pOff + 1] == MT_FEHLT_SCHLUESSEL
        && (!mtBitteBeantwortet || millis() - mtBitteBeantwortet > 60000UL)) {
      mtBitteBeantwortet = millis();
      meshtasticInfoSenden(false, from, 0, mtAntwortHops(buf[12]));
    }
    geraetMerken(mtNameVon(from), dbm, posDa, pLa, pLo);   // Node in Liste (auch ohne Text)
    if (Gefunden *g = geraetFinden(mtNameVon(from))) {
      const uint8_t hs = buf[12] >> 5, hl = buf[12] & 0x07;
      if (hs && hs >= hl) g->hops = hs - hl;               // Spruenge = hop_start - hop_limit
      if (akkuWert >= 0) g->akku = akkuWert;
    }
    const bool anUns = (to == mtNode);
    // Direktnachricht an uns mit want_ack: echtes ACK zurueck (ReliableRouter::sniffReceived).
    if (anUns && (buf[12] & 0x08) && portnum != 5) meshtasticAck(from, id, mtAntwortHops(buf[12]));
    // Steckbrief-Anfrage: einmal pro Minute mit unserem Steckbrief antworten (NodeInfoModule).
    if (portnum == 4 && wantResp && (!mtAntwortAb || millis() - mtAntwortAb > 60000UL)) {
      mtAntwortAb = millis();
      meshtasticInfoSenden(false, from, id, mtAntwortHops(buf[12]));
    }
    if (portnum != 1 || !haveText || !text.length()) return false;
    merken(mtNameVon(from) + (anUns ? T(" (privat): ", " (private): ") : ": ") + text);
    letzteDbm = dbm;
    return true;
  }

  // ---------- MeshCore (Gruppentext, Kanal "Public") ----------
  // ---------- MeshCore-Visitenkarte (PAYLOAD_TYPE_ADVERT, Mesh::createAdvert) ----------
  // payload: pub_key(32) | timestamp(4) | signature(64) | app_data
  // app_data: flags (Typ | 0x10 Ort | 0x80 Name) [lat,lon int32 *1e6] [Name]
  // Unterschrieben wird pub_key | timestamp | app_data (Ed25519).
  uint8_t  mcPub[32], mcPrv[64];
  bool     mcSchluessel = false;
  uint32_t mcAdvertFaellig = 0, mcAdvertAb = 0;
  bool     mcAdvertMitOrt = false;

  // Schluesselpaar einmalig erzeugen und im NVS ("adv") ablegen - wie IdentityStore.
  void mcSchluesselLaden() {
    if (mcSchluessel) return;
    Preferences p; p.begin("adv", false);
    // Schluessel mit 00/FF am Anfang sind bei MeshCore verboten (LocalIdentity::validatePrivateKey):
    // das erste Byte ist die Kurzadresse von Direktnachrichten.
    if (p.getBytes("mcprv", mcPrv, 64) == 64 && p.getBytes("mcpub", mcPub, 32) == 32
        && mcPub[0] != 0x00 && mcPub[0] != 0xFF) mcSchluessel = true;
    else {
      do {
        uint8_t seed[32]; esp_fill_random(seed, 32);
        ed25519_create_keypair(mcPub, mcPrv, seed);
      } while (mcPub[0] == 0x00 || mcPub[0] == 0xFF);
      p.putBytes("mcprv", mcPrv, 64); p.putBytes("mcpub", mcPub, 32);
      mcSchluessel = true;
    }
    p.end();
  }
  // Zeitstempel muss bei jedem Advert steigen (Empfaenger verwerfen aeltere).
  uint32_t mcZeitstempel() {
    Preferences p; p.begin("adv", false);
    const uint32_t alt = p.getUInt("mcts", 0);
    const time_t jetzt = time(nullptr);
    uint32_t ts = jetzt > 1700000000 ? (uint32_t)jetzt : 0;
    if (ts <= alt) ts = alt + 1;
    p.putUInt("mcts", ts);
    p.end();
    return ts;
  }
  bool meshcoreAdvertSenden() {
    mcSchluesselLaden();
    uint8_t app[32]; size_t al = 0;
    app[al++] = 0x01;                                      // ADV_TYPE_CHAT
    if (meinFix) {
      app[0] |= 0x10;
      const int32_t la = (int32_t)lround(meinLat * 1e6), lo = (int32_t)lround(meinLon * 1e6);
      memcpy(app + al, &la, 4); al += 4; memcpy(app + al, &lo, 4); al += 4;
    }
    String nm = name();
    for (const char *v = "[]\\:,?*"; *v; v++) nm.replace(String(*v), "");   // AdvertDataParser::isValidName
    if (nm.length()) {
      app[0] |= 0x80;
      const size_t l = min((size_t)nm.length(), sizeof(app) - al);
      memcpy(app + al, nm.c_str(), l); al += l;
    }
    const uint32_t ts = mcZeitstempel();
    uint8_t msg[32 + 4 + 32]; size_t ml = 0;
    memcpy(msg, mcPub, 32); ml = 32; memcpy(msg + ml, &ts, 4); ml += 4; memcpy(msg + ml, app, al); ml += al;
    uint8_t sig[64]; ed25519_sign(sig, msg, ml, mcPub, mcPrv);
    uint8_t buf[2 + 32 + 4 + 64 + 32]; size_t bl = 0;
    buf[bl++] = 0x11;                                      // Flood | ADVERT<<2
    buf[bl++] = 0x00;                                      // path_len 0 (Hashgroesse 1)
    memcpy(buf + bl, mcPub, 32); bl += 32;
    memcpy(buf + bl, &ts, 4); bl += 4;
    memcpy(buf + bl, sig, 64); bl += 64;
    memcpy(buf + bl, app, al); bl += al;
    const uint32_t ms = radio->getTimeOnAir(bl) / 1000 + 1;
    if (!budgetFrei(ms)) return false;
    const int16_t e = radio->transmit(buf, bl);
    gesendet.push_back({ millis(), ms });
    radio->startReceive();
    mcAdvertMitOrt = meinFix;
    return e == RADIOLIB_ERR_NONE;
  }
  // Visitenkarte beim Start, dann alle 30 Min; sobald ein GPS-Fix da ist, einmal mit Ort.
  void meshcoreTimer() {
    const uint32_t jetzt = millis();
    const bool faellig = mcAdvertFaellig && jetzt >= mcAdvertFaellig;
    const bool ortNeu = meinFix && !mcAdvertMitOrt && mcAdvertAb && jetzt - mcAdvertAb > 20000;
    const bool regel = mcAdvertAb && jetzt - mcAdvertAb >= 1800000UL;
    if (faellig || ortNeu || regel) {
      mcAdvertFaellig = 0;
      mcAdvertAb = jetzt;
      meshcoreAdvertSenden();
    }
    if (mcWarte.aktiv && (int32_t)(jetzt - mcWarte.faellig) >= 0) {   // verzoegerte Antwort (ACK)
      mcWarte.aktiv = false;
      mcFunken(mcWarte.b, mcWarte.len);
    }
    if (mcEigen.aktiv && (int32_t)(jetzt - mcEigen.faellig) >= 0) {
      if (mcEigen.dm && mcEigen.versuche < 3) { mcDmVersuch(); return; }   // nochmal versuchen
      // Privat: rot = keine Bestaetigung. Kanal: ohne Repeater gibt es keine Bestaetigung
      // (Begleitgeraete funken nicht weiter) -> grauer Haken bleibt = "gesendet".
      if (mcEigen.dm) statusSetzen(mcEigen.nummer, 3);
      mcEigen.aktiv = false;
    }
  }
  void meshcoreAdvert(const uint8_t *buf, size_t n, int dbm) {
    size_t i = 1;
    const uint8_t route = buf[0] & 0x03;
    if (route == 0x00 || route == 0x03) i += 4;            // transport codes
    if (i >= n) return;
    const uint8_t plen = buf[i++]; const uint8_t cnt = plen & 63, sz = (plen >> 6) + 1;
    i += (size_t)cnt * sz;
    if (i + 32 + 4 + 64 + 1 > n) return;
    if (mcSchluessel && !memcmp(buf + i, mcPub, 32)) return;   // eigene Visitenkarte
    const uint8_t *app = buf + i + 100; const size_t al = n - i - 100;
    const uint8_t fl = app[0];
    size_t k = 1; bool hatOrt = false; double la = 0, lo = 0;
    if (fl & 0x10) { if (k + 8 > al) return; int32_t a, b; memcpy(&a, app + k, 4); memcpy(&b, app + k + 4, 4); k += 8;
      if (a || b) { hatOrt = true; la = a / 1e6; lo = b / 1e6; } }
    if (fl & 0x20) k += 2;
    if (fl & 0x40) k += 2;
    String nm;
    if (fl & 0x80) for (size_t q = k; q < al && nm.length() < 24; q++) { const char c = app[q]; if (!c) break; nm += (c >= 32) ? c : '?'; }
    if (!nm.length()) { char h[12]; snprintf(h, sizeof h, "%02X%02X%02X", buf[i], buf[i + 1], buf[i + 2]); nm = h; }
    uint32_t ts; memcpy(&ts, buf + i + 32, 4);
    mcKontaktMerken(buf + i, nm, fl & 0x0F, hatOrt, la, lo, ts);
    geraetMerken(nm, dbm, hatOrt, la, lo);
    if (Gefunden *g = geraetFinden(nm)) g->art = fl & 0x0F;
    mcWegMerken(nm, buf + i - (size_t)cnt * sz, cnt, sz);
  }

  // ---------- MeshCore-Kontakte (ContactInfo), dauerhaft im NVS "adv"/"mckont" ----------
  struct McKontakt { uint8_t pub[32]; char name[25]; uint8_t art; int32_t lat, lon; uint32_t ts; };
  static const size_t KONTAKTE_MAX = 20;
  std::vector<McKontakt> mcKontakte;
  bool mcKontakteGeladen = false;

  void mcKontakteLaden() {
    if (mcKontakteGeladen) return;
    mcKontakteGeladen = true;
    Preferences p; p.begin("adv", true);
    const size_t l = p.getBytesLength("mckont");
    if (l && l % sizeof(McKontakt) == 0 && l / sizeof(McKontakt) <= KONTAKTE_MAX) {
      mcKontakte.resize(l / sizeof(McKontakt));
      p.getBytes("mckont", mcKontakte.data(), l);
      for (McKontakt &k : mcKontakte) k.name[24] = 0;
    }
    p.end();
  }
  void mcKontakteSpeichern() {
    Preferences p; p.begin("adv", false);
    if (mcKontakte.empty()) p.remove("mckont");
    else p.putBytes("mckont", mcKontakte.data(), mcKontakte.size() * sizeof(McKontakt));
    p.end();
  }
  McKontakt *mcKontaktName(const String &wer) {
    for (McKontakt &k : mcKontakte) if (wer == k.name) return &k;
    return nullptr;
  }
  // Neue/geaenderte Visitenkarte merken. Aeltere Zeitstempel = Wiederholung -> ignorieren.
  void mcKontaktMerken(const uint8_t *pub, const String &nm, uint8_t art, bool hatOrt,
                       double la, double lo, uint32_t ts) {
    mcKontakteLaden();
    const int32_t a = hatOrt ? (int32_t)lround(la * 1e6) : 0, b = hatOrt ? (int32_t)lround(lo * 1e6) : 0;
    for (McKontakt &k : mcKontakte) {
      if (memcmp(k.pub, pub, 32)) continue;
      if (ts <= k.ts) return;
      const bool anders = nm != k.name || art != k.art || (hatOrt && (a != k.lat || b != k.lon));
      k.ts = ts;
      if (!anders) return;
      strlcpy(k.name, nm.c_str(), sizeof k.name); k.art = art;
      if (hatOrt) { k.lat = a; k.lon = b; }
      mcKontakteSpeichern();
      return;
    }
    if (mcKontakte.size() >= KONTAKTE_MAX) {               // voll: den am laengsten stillen ersetzen
      size_t alt = 0;
      for (size_t q = 1; q < mcKontakte.size(); q++) if (mcKontakte[q].ts < mcKontakte[alt].ts) alt = q;
      mcKontakte.erase(mcKontakte.begin() + alt);
    }
    McKontakt k = {};
    memcpy(k.pub, pub, 32); strlcpy(k.name, nm.c_str(), sizeof k.name);
    k.art = art; k.lat = a; k.lon = b; k.ts = ts;
    mcKontakte.push_back(k);
    mcKontakteSpeichern();
    // Neuer Chat-Kontakt: kurz darauf die eigene Visitenkarte schicken, damit er UNS auch kennt
    // (sonst erst nach 30 Min). Hoechstens alle 3 Min -> kein Hin-und-her.
    if (art == 1 && (!mcAdvertAb || millis() - mcAdvertAb > 180000UL) && !mcAdvertFaellig)
      mcAdvertFaellig = millis() + 2000 + esp_random() % 4000;
  }

  // ---------- MeshCore: gesehene Pakete, eigene Nachricht, verzoegertes Senden ----------
  // Paket-Kennung wie Packet::calculatePacketHash: Typ + Nutzdaten (ohne Pfad, der waechst).
  uint32_t mcGesehen[32] = {}; uint8_t mcGesehenPos = 0;
  uint32_t mcDmGesehen[8] = {}; uint8_t mcDmGesehenPos = 0;
  static uint32_t fnv(const uint8_t *d, size_t n, uint32_t h = 2166136261u) {
    for (size_t q = 0; q < n; q++) { h ^= d[q]; h *= 16777619u; }
    return h;
  }
  static bool tabelle(uint32_t *t, uint8_t groesse, uint8_t &pos, uint32_t h) {
    if (!h) h = 1;
    for (uint8_t q = 0; q < groesse; q++) if (t[q] == h) return true;
    t[pos] = h; pos = (pos + 1) % groesse;
    return false;
  }
  bool mcSchonGesehen(uint8_t typ, const uint8_t *p, size_t n) {
    return tabelle(mcGesehen, 32, mcGesehenPos, fnv(p, n, fnv(&typ, 1)));
  }

  // Eigene Nachricht, bis sie bestaetigt ist.
  //  Kanal:  gruen, sobald ein Repeater sie weiterfunkt (wir hoeren dieselben Nutzdaten).
  //  Privat: gruen, wenn das ACK des Empfaengers kommt; sonst 3 Versuche wie die App.
  struct McEigen { bool aktiv, dm; uint32_t nummer, faellig, ts; uint8_t versuche, len;
                   uint8_t b[112]; uint8_t pub[32]; uint32_t acks[3]; String text; };
  McEigen mcEigen = {};
  void mcEigenNeu() {
    if (mcEigen.aktiv) statusSetzen(mcEigen.nummer, 0);    // alte wartende Nachricht: Haken weg
    mcEigen.aktiv = false; mcEigen.versuche = 0; mcEigen.len = 0;
  }
  struct McWarte { bool aktiv; uint32_t faellig; uint8_t len; uint8_t b[160]; };
  McWarte mcWarte = {};                // Antwort (ACK) kurz verzoegert senden

  bool mcFunken(const uint8_t *b, size_t n) {
    const uint32_t ms = radio->getTimeOnAir(n) / 1000 + 1;
    if (!budgetFrei(ms)) { meldung = T("Sendezeit verbraucht, warten", "Airtime used up, wait"); return false; }
    const int16_t e = radio->transmit((uint8_t *)b, n);
    gesendet.push_back({ millis(), ms });
    radio->startReceive();
    if (e != RADIOLIB_ERR_NONE) { meldung = T("Sendefehler ", "Send error ") + String(e); return false; }
    return true;
  }
  void mcSpaeter(const uint8_t *b, size_t n, uint32_t ms) {
    if (n > sizeof mcWarte.b) return;
    if (mcWarte.aktiv) mcFunken(mcWarte.b, mcWarte.len);   // altes sofort raus
    memcpy(mcWarte.b, b, n); mcWarte.len = n; mcWarte.faellig = millis() + ms; mcWarte.aktiv = true;
  }
  static uint32_t mcZeit() {
    const time_t jetzt = time(nullptr);
    return jetzt > 1700000000 ? (uint32_t)jetzt : (uint32_t)(millis() / 1000);
  }
  // Utils::encryptThenMAC: AES-128-ECB (Schluessel = erste 16 Byte), Nullen auffuellen,
  // davor 2 Byte HMAC-SHA256 (ganzes 32-Byte-Geheimnis). Rueckgabe: geschriebene Bytes.
  static size_t mcVerschluesseln(const uint8_t secret[32], const uint8_t *pt, size_t pl, uint8_t *aus) {
    uint8_t tmp[160]; if (pl > sizeof tmp) return 0;
    const size_t el = ((pl + 15) / 16) * 16;
    memcpy(tmp, pt, pl); memset(tmp + pl, 0, el - pl);
    aesEcb(true, secret, tmp, aus + 2, el);
    uint8_t mac[32]; hmac256(secret, 32, aus + 2, el, mac);
    aus[0] = mac[0]; aus[1] = mac[1];
    return el + 2;
  }
  // Utils::MACThenDecrypt. Rueckgabe: Laenge oder 0 (MAC falsch).
  static size_t mcEntschluesseln(const uint8_t secret[32], const uint8_t *ein, size_t n, uint8_t *aus) {
    if (n < 2 + 16) return 0;
    const size_t cl = n - 2;
    if (cl % 16 || cl > 176) return 0;
    uint8_t mac[32]; hmac256(secret, 32, ein + 2, cl, mac);
    if (mac[0] != ein[0] || mac[1] != ein[1]) return 0;
    aesEcb(false, secret, ein + 2, aus, cl);
    return cl;
  }
  void mcGeheimnis(const uint8_t pub[32], uint8_t s[32]) {   // ECDH wie calcSharedSecret
    mcSchluesselLaden();
    ed25519_key_exchange(s, pub, mcPrv);
  }

  // ---------- MeshCore-Direktnachricht (PAYLOAD_TYPE_TXT_MSG, BaseChatMesh::composeMsgPacket) ----------
  // Klartext: timestamp(4) | flags(attempt&3, TXT_TYPE_PLAIN) | Text
  // Paket: dest_hash(pub[0]) | src_hash(unser pub[0]) | MAC(2) | Chiffrat
  // Erwartetes ACK = SHA256(Klartext + UNSER pub_key)[0..3].
  bool meshcoreDmSenden(const String &txt) {
    const McKontakt *k = mcKontaktName(dmZiel);
    if (!k) { meldung = T("Kontakt unbekannt", "Unknown contact"); return false; }
    mcEigenNeu();
    mcEigen.dm = true; memcpy(mcEigen.pub, k->pub, 32);
    mcEigen.ts = mcZeit(); mcEigen.text = txt;
    return mcDmVersuch();
  }
  bool mcDmVersuch() {
    uint8_t pt[5 + HOECHSTENS + 32]; size_t pl = 0;
    memcpy(pt, &mcEigen.ts, 4); pl = 4;
    pt[pl++] = mcEigen.versuche & 3;
    const size_t tl = min((size_t)mcEigen.text.length(), (size_t)HOECHSTENS);
    memcpy(pt + pl, mcEigen.text.c_str(), tl); pl += tl;
    uint8_t h[32];
    memcpy(pt + pl, mcPub, 32); sha256(pt, pl + 32, h);   // Hash ueber Klartext + eigenen Schluessel
    memcpy(&mcEigen.acks[mcEigen.versuche], h, 4);
    uint8_t s[32]; mcGeheimnis(mcEigen.pub, s);
    uint8_t buf[4 + 2 + 96]; size_t bl = 0;
    buf[bl++] = 0x09;                                      // Flood | TXT_MSG<<2
    buf[bl++] = 0x00;                                      // path_len 0
    buf[bl++] = mcEigen.pub[0]; buf[bl++] = mcPub[0];
    bl += mcVerschluesseln(s, pt, pl, buf + bl);
    mcSchonGesehen(0x02, buf + 2, bl - 2);                 // eigenes Echo nicht als neu zeigen
    if (!mcFunken(buf, bl)) { mcEigen.faellig = millis() + 5000; return false; }
    // Wartezeit wie calcFloodTimeoutMillisFor: 500 ms + 16 x Sendedauer
    mcEigen.faellig = millis() + max((uint32_t)8000, (uint32_t)(500 + 16 * (radio->getTimeOnAir(bl) / 1000)));
    mcEigen.versuche++;
    mcEigen.aktiv = true;
    return true;
  }
  void mcAckPruefen(const uint8_t *a) {
    if (!mcEigen.aktiv || !mcEigen.dm) return;
    for (uint8_t q = 0; q < mcEigen.versuche && q < 3; q++)
      if (!memcmp(&mcEigen.acks[q], a, 4)) {
        statusSetzen(mcEigen.nummer, 2);
        mcEigen.aktiv = false;
        meldung = T("Zugestellt", "Delivered");
        if (zugestellt < 255) zugestellt++;
        return;
      }
  }
  // TXT_MSG / PATH an uns. p = Nutzdaten (dest, src, MAC, Chiffrat).
  bool mcPrivatEmpfang(uint8_t typ, uint8_t route, uint8_t plenByte, const uint8_t *pfad,
                       const uint8_t *p, size_t n, int dbm) {
    if (n < 4 + 16 || p[0] != mcPub[0]) return false;      // nicht fuer uns
    for (const McKontakt &k : mcKontakte) {
      if (k.pub[0] != p[1]) continue;
      uint8_t s[32]; mcGeheimnis(k.pub, s);
      uint8_t d[180]; const size_t dl = mcEntschluesseln(s, p + 2, n - 2, d);
      if (!dl) continue;                                   // anderer Kontakt mit gleichem Kurzbyte
      if (typ == 0x08) {                                   // PATH: Rueckweg + evtl. ACK
        const uint8_t pl = d[0]; const size_t pk = 1 + (size_t)(pl & 63) * ((pl >> 6) + 1);
        if (pk + 5 <= dl && (d[pk] & 0x0F) == 0x03) mcAckPruefen(d + pk + 1);
        return false;
      }
      if ((d[4] >> 2) != 0) return false;                  // nur TXT_TYPE_PLAIN
      d[dl] = 0;                                           // dl <= 176 < sizeof d
      size_t tl = 0; while (5 + tl < dl && d[5 + tl]) tl++;
      // ACK = SHA256(Klartext + Absender-pub)[0..3], + erweitertes Versuchsbyte + Zufall.
      uint8_t hb[5 + 176 + 32]; memcpy(hb, d, 5 + tl); memcpy(hb + 5 + tl, k.pub, 32);
      uint8_t h[32]; sha256(hb, 5 + tl + 32, h);
      uint8_t ack[6]; memcpy(ack, h, 4);
      ack[4] = (5 + tl + 1 < dl) ? d[5 + tl + 1] : 0;
      ack[5] = (uint8_t)esp_random();
      uint8_t aus[4 + 160]; size_t al = 0;
      if (route == 0x00 || route == 0x01) {                // per Flood gekommen: Rueckweg + ACK
        const size_t pb = (size_t)(plenByte & 63) * ((plenByte >> 6) + 1);
        uint8_t r[1 + 64 + 1 + 6]; size_t rl = 0;
        if (pb > 64) return false;
        r[rl++] = plenByte; memcpy(r + rl, pfad, pb); rl += pb;
        r[rl++] = 0x03; memcpy(r + rl, ack, 6); rl += 6;   // extra_type ACK
        aus[al++] = 0x21; aus[al++] = 0x00;                // Flood | PATH<<2
        aus[al++] = k.pub[0]; aus[al++] = mcPub[0];
        al += mcVerschluesseln(s, r, rl, aus + al);
      } else {                                             // direkt gekommen: einfaches ACK
        aus[al++] = 0x0D; aus[al++] = 0x00;                // Flood | ACK<<2
        memcpy(aus + al, ack, 6); al += 6;
      }
      mcSchonGesehen(aus[0] >> 2 & 0x0F, aus + 2, al - 2);
      mcSpaeter(aus, al, 300);
      // Wiederholung (gleicher Zeitstempel + Text, anderes Versuchsbyte) nur einmal zeigen.
      uint32_t kenn = fnv(k.pub, 4, fnv(d, 4)); kenn = fnv(d + 5, tl, kenn);
      if (tabelle(mcDmGesehen, 8, mcDmGesehenPos, kenn)) return false;
      String txt; for (size_t q = 0; q < tl; q++) { const char c = d[5 + q]; txt += (c >= 32) ? c : '?'; }
      if (!txt.length()) return false;
      geraetMerken(k.name, dbm, false, 0, 0);
      mcWegMerken(k.name, pfad, plenByte & 63, (plenByte >> 6) + 1);
      merken(String(k.name) + T(" (privat): ", " (private): ") + txt);
      letzteDbm = dbm;
      return true;
    }
    return false;
  }

  // Weg eines Pakets: Repeater-Kurzadressen (erste sz Byte des pub_key) -> Namen aus den Kontakten.
  String mcWegText(const uint8_t *pfad, uint8_t cnt, uint8_t sz) {
    String w;
    for (uint8_t h = 0; h < cnt; h++) {
      const uint8_t *p = pfad + (size_t)h * sz;
      String nm;
      for (const McKontakt &k : mcKontakte)
        if (!memcmp(k.pub, p, sz) && (nm.length() == 0 || k.art == 2)) nm = String(k.name).substring(0, 10);
      if (!nm.length()) { char t[8]; snprintf(t, sizeof t, "%02X", p[0]); nm = t; }
      if (w.length()) w += ">";
      w += nm;
    }
    return w;
  }
  void mcWegMerken(const String &wer, const uint8_t *pfad, uint8_t cnt, uint8_t sz) {
    if (Gefunden *g = geraetFinden(wer)) { g->hops = cnt; g->weg = cnt ? mcWegText(pfad, cnt, sz) : String(); }
  }

  bool meshcoreSenden(const String &txt) {
    kanaeleSicher();
    const McKanal &kn = mcKanaele[mcKanalAktiv < (int)mcKanaele.size() ? mcKanalAktiv : 0];
    uint8_t pt[96]; size_t pl = 0;                     // Klartext
    // Zeitstempel in Unix-Sekunden (RTCClock::getCurrentTime), sonst Laufzeit.
    const time_t jetzt = time(nullptr);
    uint32_t ts = jetzt > 1700000000 ? (uint32_t)jetzt : (uint32_t)(millis() / 1000);
    memcpy(pt, &ts, 4); pl = 4; pt[pl++] = 0x00;           // TXT_TYPE_PLAIN
    int w = snprintf((char *)pt + pl, sizeof(pt) - pl, "%s: %s", name().c_str(), txt.c_str());
    if (w < 0) return false;
    pl += (size_t)w; if (pl > sizeof(pt)) pl = sizeof(pt);
    size_t enclen = ((pl + 15) / 16) * 16;                 // AES zero-pad
    for (size_t z = pl; z < enclen; z++) pt[z] = 0;
    uint8_t ct[96]; aesEcb(true, kn.key, pt, ct, enclen);
    uint8_t secret[32]; memcpy(secret, kn.key, 16); memset(secret + 16, 0, 16);
    uint8_t mac[32]; hmac256(secret, 32, ct, enclen, mac);
    uint8_t buf[5 + 96]; size_t bl = 0;
    buf[bl++] = 0x15;                                      // Flood | GRP_TXT<<2
    buf[bl++] = 0x00;                                      // path_len 0
    buf[bl++] = kanalHash(kn); buf[bl++] = mac[0]; buf[bl++] = mac[1];
    memcpy(buf + bl, ct, enclen); bl += enclen;
    mcEigenNeu();
    mcSchonGesehen(0x05, buf + 2, bl - 2);                 // eigenes Echo nicht als neu zeigen
    if (!mcFunken(buf, bl)) return false;
    // Haken: gruen, sobald ein Repeater genau diese Nutzdaten weiterfunkt (max. 30 s).
    mcEigen.dm = false; mcEigen.len = min(bl - 2, sizeof mcEigen.b);
    memcpy(mcEigen.b, buf + 2, mcEigen.len);
    mcEigen.faellig = millis() + 30000;
    mcEigen.aktiv = true;
    return true;
  }
  bool meshcoreEmpfang(const uint8_t *buf, size_t n, int dbm) {
    if (n < 2) return false;
    const uint8_t h = buf[0]; const uint8_t route = h & 0x03, typ = (h >> 2) & 0x0F;
    size_t i = 1;
    if (route == 0x00 || route == 0x03) { if (i + 4 > n) return false; i += 4; }  // transport codes
    if (i >= n) return false;
    const uint8_t plen = buf[i++]; const uint8_t cnt = plen & 63, sz = (plen >> 6) + 1;
    const uint8_t *pfad = buf + i;
    i += (size_t)cnt * sz;                                 // Pfad ueberspringen
    if (i >= n) return false;
    // Eigene Kanal-Nachricht von einem Repeater weitergefunkt -> gruener Haken.
    if (typ == 0x05 && mcEigen.aktiv && !mcEigen.dm && cnt > 0 && n - i == mcEigen.len
        && !memcmp(buf + i, mcEigen.b, mcEigen.len)) {
      statusSetzen(mcEigen.nummer, 2);
      mcEigen.aktiv = false;
      if (weitergefunkt < 255) weitergefunkt++;
      return false;
    }
    if (typ == 0x03) {                                     // ACK (auch per Repeater) - vor Doppel-Filter
      if (n - i >= 4) mcAckPruefen(buf + i);
    }
    if (mcSchonGesehen(typ, buf + i, n - i)) return false; // schon gehoert (anderer Repeater)
    if (typ == 0x04) { meshcoreAdvert(buf, n, dbm); return false; }   // Visitenkarte
    if (typ == 0x02 || typ == 0x08)                        // privat (Text / Rueckweg+ACK)
      return mcPrivatEmpfang(typ, route, plen, pfad, buf + i, n - i, dbm);
    if (typ != 0x05) return false;                         // sonst nur GRP_TXT
    kanaeleSicher();
    const uint8_t kh = buf[i++];
    if (i + 2 > n) return false;
    const uint8_t m0 = buf[i], m1 = buf[i + 1]; i += 2;
    const size_t clen = n - i;
    if (clen == 0 || (clen % 16) != 0 || clen > 200) return false;
    int kanal = -1;                                        // alle eigenen Kanaele mit passendem Hash probieren
    for (size_t q = 0; q < mcKanaele.size() && kanal < 0; q++) {
      if (kanalHash(mcKanaele[q]) != kh) continue;
      uint8_t secret[32]; memcpy(secret, mcKanaele[q].key, 16); memset(secret + 16, 0, 16);
      uint8_t mac[32]; hmac256(secret, 32, buf + i, clen, mac);
      if (mac[0] == m0 && mac[1] == m1) kanal = (int)q;    // MAC stimmt -> dieser Kanal
    }
    if (kanal < 0) return false;                           // fremder Kanal
    uint8_t pt[200]; aesEcb(false, mcKanaele[kanal].key, buf + i, pt, clen);
    if (clen < 6) return false;
    if ((pt[4] >> 2) != 0) return false;                   // nur TXT_TYPE_PLAIN
    pt[clen - 1] = 0;                                       // sicher terminieren
    String s; for (size_t k = 5; k < clen && pt[k]; k++) { const char c = pt[k]; s += (c >= 32) ? c : '?'; }
    if (!s.length()) return false;
    const int dp = s.indexOf(": ");                        // Absender in Node-Liste
    if (dp > 0) { geraetMerken(s.substring(0, dp), dbm, false, 0, 0);
      mcWegMerken(s.substring(0, dp), pfad, cnt, sz); }
    if (kanal > 0) s = String("[") + mcKanaele[kanal].name + "] " + s;   // nicht "Public": Kanal davor
    merken(s);                                             // "name: text"
    letzteDbm = dbm;
    return true;
  }


  // Alle 25 s ein winziges Lebenszeichen - mit eigenem Standort, falls ein
  // GPS-Fix da ist, sonst nur der Name. So sehen andere, wo man ist.
  void beacon() {
    if (millis() - beaconAb < 25000) return;
    String s = name() + "~";
    if (meinFix) {
      char p[28];
      snprintf(p, sizeof p, "%.5f,%.5f", meinLat, meinLon);
      s += p;
    }
    const uint32_t ms = radio->getTimeOnAir(s.length()) / 1000 + 1;
    if (!budgetFrei(ms)) return;
    radio->transmit((uint8_t *)s.c_str(), s.length());
    gesendet.push_back({ millis(), ms });
    radio->startReceive();
    beaconAb = millis();
  }

  // Name vor "~" (Lebenszeichen) bzw. vor ": " (Nachricht). Namen duerfen
  // Leerzeichen enthalten (einstellbarer LoRa-Name).
  static String absender(const String &s) {
    const int t = s.indexOf('~'), d = s.indexOf(": ");
    int e = -1;
    if (t >= 0 && (d < 0 || t < d)) e = t; else if (d >= 0) e = d;
    return e >= 0 ? s.substring(0, e) : s;
  }

  void geraetMerken(const String &wer, int dbm, bool hatOrt, double la, double lo) {
    if (!wer.length()) return;
    for (Gefunden &g : geraete)
      if (g.name == wer) {
        g.dbm = dbm; g.wann = millis();
        if (hatOrt) { g.hatOrt = true; g.lat = la; g.lon = lo; g.ortWann = millis(); }   // alten Ort behalten
        sortieren(); return;
      }
    if (geraete.size() >= GERAETE_MAX) geraete.pop_back();   // aeltesten (sortiert: hinten) raus
    geraete.push_back({ wer, dbm, millis(), hatOrt, la, lo, -1, -1, 0, hatOrt ? millis() : 0 });
    if (neueNodes < 255) neueNodes++;
    neuerNode = wer;
    sortieren();
  }

  // Kommt der richtige Name erst spaeter, soll der Node nicht doppelt in der Liste stehen.
  void nodeUmbenennen(const String &alt, const String &neu) {
    if (alt == neu || !neu.length()) return;
    if (dmZiel == alt) dmZiel = neu;
    if (mtBitteWer == alt) mtBitteWer = neu;
    umbenanntAlt = alt; umbenanntNeu = neu;
    Gefunden *a = geraetFinden(alt);
    if (!a) return;
    if (geraetFinden(neu)) geraete.erase(geraete.begin() + (a - geraete.data()));
    else a->name = neu;
  }

  void sortieren() {
    std::sort(geraete.begin(), geraete.end(),
              [](const Gefunden &a, const Gefunden &b) { return a.wann > b.wann; });
  }

  uint32_t merkZaehler = 0;            // laufende Nummer jeder Chat-Zeile
  void merken(const String &s) {
    if (verlauf.size() >= 20) { verlauf.erase(verlauf.begin()); verlaufStatus.erase(verlaufStatus.begin()); }
    verlauf.push_back(s);
    verlaufStatus.push_back(0);
    merkZaehler++;
  }
  void statusSetzen(uint32_t nummer, uint8_t st) {
    const uint32_t erste = merkZaehler - verlaufStatus.size();
    if (nummer >= erste && nummer < merkZaehler) { verlaufStatus[nummer - erste] = st; statusNeu = true; }
  }

  // Sendezeit pro Stunde: 868,0-868,6 MHz (Eigen) 1 % = 36 s; 869,4-869,65 MHz
  // (Meshtastic/MeshCore) 10 % = 360 s (Meshtastic RDEF EU_868: dutyCycle 10).
  bool budgetFrei(uint32_t ms) {
    const uint32_t grenze = proto == P_EIGEN ? 36000 : 360000;
    while (!gesendet.empty() && millis() - gesendet.front().wann > 3600000UL)
      gesendet.erase(gesendet.begin());
    uint32_t summe = ms;
    for (const Sendung &g : gesendet) summe += g.ms;
    return summe <= grenze;
  }

  // Antennenschalter: PI4IOE5V6408 @ 0x43, Ausgang P0 auf High.
  static bool antenneSchalten() {
    return bit0(0x05, true) && bit0(0x07, false) && bit0(0x03, true);
  }
  static bool bit0(uint8_t reg, bool an) {
    Wire.beginTransmission(0x43);
    Wire.write(reg);
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(0x43, 1) != 1) return false;
    const uint8_t w = Wire.read();
    Wire.beginTransmission(0x43);
    Wire.write(reg);
    Wire.write(an ? (w | 1) : (w & ~1));
    return Wire.endTransmission() == 0;
  }
};
