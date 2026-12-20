// =====================================================================
//  nfc.h - NFC mit dem Cap CC1101 & NFC (M5-U219, Chip ST25R3916) ueber
//  die getestete M5-Bibliothek M5Unit-NFC (M5UnitUnified).
//  Lesen (UID/Typ, ISO14443A) + Komplett-Auslesen (Type-2) + Klonen +
//  **Emulation** (NTAG/Ultralight). Kein M5Unified-Framework noetig:
//  das Unit haengt direkt an unserem gemeinsamen FSPI-Bus.
//  SPI: SCK G40 / MISO G39 / MOSI G14 (geteilt mit SD), NFC-CS G6
//  (von der Lib automatisch verwaltet), IRQ G4, Cap-Strom POWER_EN G3.
//  MIFARE Classic kann NICHT emuliert werden (Crypto1) - nur NTAG/UL.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <M5UnitUnified.h>
#include <M5UnitUnifiedNFC.h>

class Nfc {
public:
  bool bereit = false;
  bool karteDa = false;
  String uid, typ, meldung;
  uint16_t atqa = 0;
  uint8_t sak = 0;
  SPIClass *busExtern = nullptr;            // gemeinsamer FSPI-Bus (von der SD-Karte)

  // Komplett-Auslesen (Type-2: NTAG/Ultralight)
  bool dumpStart = false, dumpFertig = false;
  String dumpText;
  int dumpSeiten = 0;                        // >0 Seiten, -1 kein Type-2, -2 Lesefehler
  static const int MAX_SEITEN = 231;         // NTAG216
  uint8_t dumpRoh[MAX_SEITEN * 4];

  // Klonen (Schreiben des Dumps auf einen leeren NTAG)
  bool klonStart = false, klonFertig = false;
  int klonSeiten = 0;                        // >0 geschrieben, -1 kein Dump, -2 Ziel kein Type-2, -3 Fehler

  // NDEF beschreiben (eigenen NTAG/Ultralight mit URL oder Text)
  bool schreibStart = false, schreibFertig = false;
  String schreibInhalt;                      // was geschrieben werden soll (von SD)
  int schreibErg = 0;                        // 1 ok, -1 kein NTAG, -2 kein NDEF, -3 Schreibfehler

  // Card Check (eigene Bankkarte pruefen). Bewusst NUR: Kartennetz, Name der
  // Anwendung, die LETZTEN 4 Ziffern und das Ablaufdatum. Die volle Nummer wird
  // nie gespeichert, nie ausgegeben (kein SD, kein Serial) und die Puffer werden
  // sofort geloescht. Faellt die Karte weg, werden auch diese Anzeigewerte geloescht.
  bool ccStart = false, ccFertig = false;
  String ccNetz, ccLabel, ccEnde4, ccGueltig, ccFehler;
  void ccLoeschen() { ccFertig = false; ccNetz = ccLabel = ccEnde4 = ccGueltig = ccFehler = ""; }

  // Emulation (NTAG/Ultralight nachstellen)
  bool emuAktiv = false;
  String emuMeldung;
  uint8_t emuMem[1024] = {0};                // deckt NTAG216 (924B) und kleiner ab

  void starten() {
    meldung = "";
    karteDa = false;
    uid = typ = "";
    if (bereit) return;
    if (!busExtern) { meldung = T("Interner Fehler: kein Bus", "Internal error: no bus"); return; }

    // Cap mit Strom versorgen, fremde CS-Leitungen hoch parken. Die NFC-CS (G6)
    // verwaltet die Lib selbst; wir kuemmern uns nur um Strom + fremde CS.
    pinMode(3,  OUTPUT); digitalWrite(3,  HIGH);   // POWER_EN (ganzes Cap)
    pinMode(5,  OUTPUT); digitalWrite(5,  HIGH);   // CC1101-CS abgewaehlt
    pinMode(12, OUTPUT); digitalWrite(12, HIGH);   // SD-CS abgewaehlt
    delay(80);

    auto cfg = unit.config();
    cfg.mode = m5::nfc::NFC::A;                     // ISO14443A
    cfg.emulation = false;                          // erst Leser-Modus
    unit.config(cfg);
    // Unser eigener FSPI-Bus, 1 MHz, SPI-Modus 1 (wie der erprobte Roh-Test).
    if (!Units.add(unit, *busExtern, SPISettings(1000000, MSBFIRST, SPI_MODE1)) || !Units.begin()) {
      meldung = T("Chip meldet sich nicht", "Chip not responding");
      return;
    }
    bereit = true;
  }

  void beenden() {
    if (emuAktiv) emuStop();
    if (bereit) nfc_a.deactivate();
    karteDa = false;
    ccStart = false; ccLoeschen();
  }

  // Leser-Takt. Rueckgabe true: Anzeige neu zeichnen.
  // WICHTIG: detect() nutzt REQA und sieht eine schon selektierte Karte nicht
  // wieder (HALT-Zustand). Darum bereits erkannte Karte per WUPA (wakeup) +
  // select erneut bestaetigen; nur fuer NEUE Karten voll suchen (detect).
  // Bei Zufalls-UID (Ausweis/Bankkarte) schlaegt select fehl -> frische Suche
  // -> neue Nummer, wie beim alten Treiber.
  bool takt() {
    if (!bereit || emuAktiv) return false;
    Units.update();

    bool wechsel = false;
    bool aktiv   = false;              // liegt gerade eine aktivierte Karte an?
    m5::nfc::a::PICC p{};

    // 1) Schon bekannte Karte wieder aufwecken und erneut selektieren.
    bool selektiert = false;           // Karte gerade per Wakeup+Select aktiv (nicht HALT)
    if (karteDa) {
      uint16_t a = 0;
      if (nfc_a.wakeup(a) && nfc_a.select(cachedPicc)) {
        p = cachedPicc;
        aktiv = true;
        selektiert = true;
      } else {
        karteDa = false;
        wechsel = true;
      }
    }

    // 2) Keine bekannte Karte (mehr): neue Karte suchen.
    if (!aktiv && nfc_a.detect(p)) {
      nfc_a.identify(p);
      uid        = hexBytes(p.uid, p.size);
      sak        = p.sak;
      atqa       = p.atqa;
      typ        = String(p.typeAsString().c_str());
      letzteType = p.type;
      letzteUidN = p.size;
      memcpy(letzteUid, p.uid, p.size <= 10 ? p.size : 10);
      cachedPicc = p;
      karteDa    = true;
      aktiv      = true;
      wechsel    = true;
    }

    // Gar keine Karte mehr im Feld -> Card-Check-Anzeige sofort loeschen.
    if (!aktiv && (ccFertig || ccStart)) { ccStart = false; ccLoeschen(); wechsel = true; }

    // 3) Karte ist aktiviert: optional auslesen/klonen, dann HALT fuer naechste Runde.
    if (aktiv) {
      letzteSicht = millis();
      if (dumpStart) { dumpSeiten = dumpT2T(p); dumpStart = false; dumpFertig = true; wechsel = true; }
      if (klonStart) { klonSeiten = klonT2T(p); klonStart = false; klonFertig = true; meldung = ""; wechsel = true; }
      if (ccStart) {
        // detect() hat die Karte schon angehalten (HALT) -> fuer die APDUs neu wecken.
        uint16_t a = 0;
        if (selektiert || (nfc_a.wakeup(a) && nfc_a.select(p))) kartePruefen();
        else { ccLoeschen(); ccFehler = T("Karte nicht ansprechbar", "Card not responding"); }
        ccStart = false; ccFertig = true; meldung = ""; wechsel = true;
      }
      if (schreibStart) { schreibErg = ndefSchreiben(p); schreibStart = false; schreibFertig = true; meldung = ""; wechsel = true; }
      nfc_a.deactivate();
    }
    return wechsel;
  }

  // ---- Emulation: zuletzt gelesenen NTAG/Ultralight nachstellen ----
  // Rueckgabe false + emuMeldung bei Fehler (z.B. MIFARE Classic).
  bool emuStart() {
    using namespace m5::nfc::a;
    emuMeldung = "";
    if (letzteUidN == 0) { emuMeldung = T("Erst eine Karte lesen", "Read a card first"); return false; }

    // Typ bevorzugt aus identify(); sonst grob aus dem SAK ableiten.
    Type t = letzteType;
    if (t == Type::Unknown) t = sak_to_type(sak);
    if (!(is_ntag2(t) || t == Type::MIFARE_Ultralight)) {
      emuMeldung = T("Nur NTAG/Ultralight (kein Classic)", "Only NTAG/Ultralight (no Classic)");
      return false;
    }

    auto cfg = unit.config();
    cfg.emulation = true;
    cfg.mode = m5::nfc::NFC::A;
    unit.config(cfg);
    if (!unit.begin()) { emuMeldung = T("Emulation-Start fehlgeschlagen", "Emulation start failed"); return false; }

    if (!picc.emulate(t, letzteUid, letzteUidN)) {
      emuMeldung = T("Typ/UID nicht emulierbar", "Type/UID not emulatable");
      emuStopIntern();
      return false;
    }
    // Speicherinhalt: falls vorher ausgelesen (Taste D), den Dump nachbilden.
    memset(emuMem, 0, sizeof(emuMem));
    if (dumpSeiten > 0) memcpy(emuMem, dumpRoh, min((int)sizeof(emuMem), dumpSeiten * 4));
    if (!emu_a.begin(picc, emuMem, sizeof(emuMem))) {
      emuMeldung = T("Emulation begin fehlgeschlagen", "Emulation begin failed");
      emuStopIntern();
      return false;
    }
    emuAktiv = true;
    return true;
  }

  // Laufend im Loop aufrufen, solange emuAktiv. Rueckgabe = Zustandscode
  // (0 None, 1 Off, 2 Idle, 3 Ready, 4 Active, 5 Halt).
  uint8_t emuTakt() {
    if (!emuAktiv) return 0;
    Units.update();
    emu_a.update();
    return (uint8_t)emu_a.state();
  }

  void emuStop() {
    if (!emuAktiv) return;
    emu_a.end();
    emuStopIntern();
    emuAktiv = false;
  }

  // Laedt einen gespeicherten Dump (/nfc/dump_*.txt) in den Speicher, damit er
  // mit Taste K auf einen leeren NTAG geschrieben werden kann - wie ein frisches
  // Auslesen, nur aus der Datei. Erwartet Zeilen "Snnn XX XX XX XX".
  // Rueckgabe: Anzahl Seiten (>4 brauchbar), -2 wenn nichts Lesbares drin.
  int dateiLaden(const String &text) {
    int maxSeite = -1;
    int pos = 0; const int len = text.length();
    while (pos < len) {
      int nl = text.indexOf('\n', pos);
      if (nl < 0) nl = len;
      String z = text.substring(pos, nl); pos = nl + 1;
      int s; unsigned v0, v1, v2, v3;
      if (sscanf(z.c_str(), " S%d %x %x %x %x", &s, &v0, &v1, &v2, &v3) == 5
          && s >= 0 && s < MAX_SEITEN) {
        dumpRoh[s * 4 + 0] = (uint8_t)v0; dumpRoh[s * 4 + 1] = (uint8_t)v1;
        dumpRoh[s * 4 + 2] = (uint8_t)v2; dumpRoh[s * 4 + 3] = (uint8_t)v3;
        if (s > maxSeite) maxSeite = s;
      }
    }
    dumpSeiten  = (maxSeite >= 0) ? maxSeite + 1 : -2;
    dumpText    = "";
    dumpFertig  = false;
    klonFertig  = false;
    return dumpSeiten;
  }

private:
  // ===== Card Check (EMV kontaktlos, nur lesen) =====
  // Ablauf und Standardwerte nach Flipper (Unleashed-Firmware,
  // lib/nfc/protocols/emv/emv_poller_i.c): SELECT PPSE -> SELECT AID ->
  // GET PROCESSING OPTIONS (PDOL mit Standardwerten) -> READ RECORD laut AFL.
  // Abweichend: Land 0276 (DE) und Waehrung 0978 (EUR) statt 0124.
  bool apdu(const uint8_t *cmd, uint16_t n, uint8_t *rx, uint16_t &rxN) {
    auto *iso = nfc_a.isoDEP();
    if (!iso) return false;
    const uint16_t kap = rxN;
    if (!iso->transceiveAPDU(rx, rxN, cmd, n) || rxN < 2) return false;
    if (rx[rxN - 2] == 0x61) {                         // weitere Daten: GET RESPONSE
      const uint8_t gr[5] = { 0x00, 0xC0, 0x00, 0x00, rx[rxN - 1] };
      rxN = kap;
      if (!iso->transceiveAPDU(rx, rxN, gr, 5) || rxN < 2) return false;
    }
    return rx[rxN - 2] == 0x90 && rx[rxN - 1] == 0x00;
  }

  // TLV: Tag (1-2 Byte) + Laenge lesen. Rueckgabe false bei kaputten Daten.
  static bool tlvKopf(const uint8_t *d, size_t n, size_t &i, uint16_t &tag, size_t &len, bool &zus) {
    if (i >= n) return false;
    uint8_t b = d[i++];
    zus = b & 0x20;
    tag = b;
    if ((b & 0x1F) == 0x1F) { if (i >= n) return false; tag = (tag << 8) | d[i++]; }
    if (i >= n) return false;
    uint8_t l = d[i++];
    if (l == 0x81) { if (i >= n) return false; len = d[i++]; }
    else if (l == 0x82) { if (i + 1 >= n) return false; len = (d[i] << 8) | d[i + 1]; i += 2; }
    else if (l < 0x80) len = l;
    else return false;
    return i + len <= n;
  }
  // Tag rekursiv suchen (auch in verschachtelten Vorlagen).
  static bool tlvFinde(const uint8_t *d, size_t n, uint16_t such, const uint8_t *&v, size_t &vl, int tiefe = 0) {
    size_t i = 0;
    while (i < n) {
      if (d[i] == 0x00 || d[i] == 0xFF) { i++; continue; }   // Fuellbytes
      uint16_t tag; size_t len; bool zus;
      if (!tlvKopf(d, n, i, tag, len, zus)) return false;
      if (tag == such) { v = d + i; vl = len; return true; }
      if (zus && tiefe < 6 && tlvFinde(d + i, len, such, v, vl, tiefe + 1)) return true;
      i += len;
    }
    return false;
  }

  static const char *netzVonAid(const uint8_t *aid, size_t n) {
    if (n < 5 || aid[0] != 0xA0 || aid[1] != 0x00 || aid[2] != 0x00) return T("Bankkarte", "Bank card");
    const uint16_t rid = (aid[3] << 8) | aid[4];
    switch (rid) {
      case 0x0003: return "Visa";
      case 0x0004: return (n >= 7 && aid[5] == 0x30 && aid[6] == 0x60) ? "Maestro" : "Mastercard";
      case 0x0359: return "girocard";
      case 0x0025: return "American Express";
      case 0x0065: return "JCB";
      case 0x0152: return "Discover/Diners";
      case 0x0333: return "UnionPay";
    }
    return T("Bankkarte", "Bank card");
  }

  // Aus BCD-Ziffern (5A oder 57) nur die letzten 4 Ziffern + ggf. Ablauf (aus 57).
  void ziffernAuswerten(const uint8_t *v, size_t vl, bool track2) {
    char z[40]; int nz = 0;
    for (size_t k = 0; k < vl && nz < 38; k++) {
      const uint8_t hi = v[k] >> 4, lo = v[k] & 15;
      if (hi > 9) break; z[nz++] = '0' + hi;
      if (lo > 9) break; z[nz++] = '0' + lo;
    }
    if (nz >= 4) { char e4[5]; memcpy(e4, z + nz - 4, 4); e4[4] = 0; ccEnde4 = e4; memset(e4, 0, sizeof e4); }
    if (track2 && !ccGueltig.length()) {             // 57: Nummer 'D' JJMM ...
      for (size_t k = 0; k < vl; k++) {
        const uint8_t hi = v[k] >> 4, lo = v[k] & 15;
        int pos = -1;
        if (hi == 0xD) pos = k * 2; else if (lo == 0xD) pos = k * 2 + 1;
        if (pos >= 0) {
          char d[4]; int nd = 0;
          for (int q = pos + 1; nd < 4 && q / 2 < (int)vl; q++) {
            const uint8_t b = v[q / 2]; d[nd++] = '0' + ((q & 1) ? (b & 15) : (b >> 4));
          }
          if (nd == 4) { char g[8]; snprintf(g, sizeof g, "%c%c/%c%c", d[2], d[3], d[0], d[1]); ccGueltig = g; }
          break;
        }
      }
    }
    memset(z, 0, sizeof z);                           // Ziffern sofort loeschen
  }

  void kartePruefen() {
    ccLoeschen();
    static uint8_t rx[260];
    uint16_t rxN;
    uint8_t aid[16]; size_t aidN = 0;
    const uint8_t *v; size_t vl;

    // 1) PPSE waehlen -> erste Anwendung (AID + Name)
    static const uint8_t PPSE[] = { 0x00, 0xA4, 0x04, 0x00, 0x0E, '2','P','A','Y','.','S','Y','S','.','D','D','F','0','1', 0x00 };
    rxN = sizeof rx;
    if (apdu(PPSE, sizeof PPSE, rx, rxN) && tlvFinde(rx, rxN - 2, 0x4F, v, vl) && vl <= sizeof aid) {
      memcpy(aid, v, vl); aidN = vl;
    } else {
      // Fallback: bekannte Anwendungen direkt probieren (z.B. girocard ohne PPSE)
      static const uint8_t KANDIDAT[][11] = {                   // [0] = Laenge
        { 7, 0xA0,0x00,0x00,0x00,0x03,0x10,0x10 },                    // Visa
        { 7, 0xA0,0x00,0x00,0x00,0x04,0x10,0x10 },                    // Mastercard
        { 7, 0xA0,0x00,0x00,0x00,0x04,0x30,0x60 },                    // Maestro
        { 10, 0xA0,0x00,0x00,0x03,0x59,0x10,0x10,0x02,0x80,0x01 },    // girocard
      };
      for (auto &k : KANDIDAT) {
        const uint8_t n = k[0];
        uint8_t cmd[24] = { 0x00, 0xA4, 0x04, 0x00, n };
        memcpy(cmd + 5, k + 1, n);
        cmd[5 + n] = 0x00;
        rxN = sizeof rx;
        if (apdu(cmd, 6 + n, rx, rxN)) { memcpy(aid, k + 1, n); aidN = n; break; }
      }
      if (!aidN) { ccFehler = T("Keine Bankkarte erkannt", "No bank card detected"); memset(rx, 0, sizeof rx); return; }
    }
    ccNetz = netzVonAid(aid, aidN);

    // 2) Anwendung waehlen -> Name (50) und PDOL (9F38)
    uint8_t cmd[64] = { 0x00, 0xA4, 0x04, 0x00, (uint8_t)aidN };
    memcpy(cmd + 5, aid, aidN); cmd[5 + aidN] = 0x00;
    rxN = sizeof rx;
    if (!apdu(cmd, 6 + aidN, rx, rxN)) { ccFehler = T("Anwendung nicht wählbar", "App not selectable"); memset(rx, 0, sizeof rx); return; }
    if (tlvFinde(rx, rxN - 2, 0x50, v, vl)) {
      for (size_t k = 0; k < vl && k < 16; k++) if (v[k] >= 32 && v[k] < 127) ccLabel += (char)v[k];
    }

    // 3) GET PROCESSING OPTIONS: PDOL mit Standardwerten fuellen
    uint8_t pd[48]; size_t pdN = 0;
    if (tlvFinde(rx, rxN - 2, 0x9F38, v, vl)) {
      struct W { uint16_t tag; uint8_t n; uint8_t b[6]; };
      static const W WERTE[] = {
        {0x9F59,3,{0xC8,0x80,0x00}}, {0x9F5A,1,{0x00}}, {0x9F58,1,{0x01}},
        {0x9F66,4,{0x79,0x00,0x40,0x80}}, {0x9F40,4,{0x79,0x00,0x40,0x80}},
        {0x9F02,6,{0x00,0x00,0x00,0x10,0x00,0x00}}, {0x9F03,6,{0}},
        {0x9F1A,2,{0x02,0x76}}, {0x5F2A,2,{0x09,0x78}}, {0x95,5,{0}},
        {0x9A,3,{0x19,0x01,0x01}}, {0x9C,1,{0x00}}, {0x9F37,4,{0x82,0x3D,0xDE,0x7A}},
      };
      size_t i = 0;
      while (i < vl) {
        uint16_t tag = v[i++];
        if ((tag & 0x1F) == 0x1F && i < vl) tag = (tag << 8) | v[i++];
        if (i >= vl) break;
        const uint8_t len = v[i++];
        if (pdN + len > sizeof pd) { pdN = 0; break; }
        memset(pd + pdN, 0, len);                      // Unbekanntes = Nullen
        for (auto &w : WERTE) if (w.tag == tag) { memcpy(pd + pdN, w.b, len < w.n ? len : w.n); break; }
        pdN += len;
      }
    }
    uint8_t gpo[60] = { 0x80, 0xA8, 0x00, 0x00, (uint8_t)(pdN + 2), 0x83, (uint8_t)pdN };
    memcpy(gpo + 7, pd, pdN); gpo[7 + pdN] = 0x00;
    rxN = sizeof rx;
    if (!apdu(gpo, 8 + pdN, rx, rxN)) { ccFehler = T("Karte antwortet nicht", "Card not answering"); memset(rx, 0, sizeof rx); return; }

    // Antwort: Format 2 (77 ...) mit evtl. 57/5A direkt, oder Format 1 (80: AIP + AFL)
    uint8_t afl[64]; size_t aflN = 0;
    if (tlvFinde(rx, rxN - 2, 0x57, v, vl)) ziffernAuswerten(v, vl, true);
    if (tlvFinde(rx, rxN - 2, 0x5A, v, vl)) ziffernAuswerten(v, vl, false);
    if (tlvFinde(rx, rxN - 2, 0x94, v, vl) && vl <= sizeof afl) { memcpy(afl, v, vl); aflN = vl; }
    else if (rx[0] == 0x80 && tlvFinde(rx, rxN - 2, 0x80, v, vl) && vl > 2 && vl - 2 <= sizeof afl) {
      memcpy(afl, v + 2, vl - 2); aflN = vl - 2;
    }

    // 4) Datensaetze laut AFL lesen, bis Nummer + Ablauf gefunden
    for (size_t e = 0; e + 3 < aflN && !(ccEnde4.length() && ccGueltig.length()); e += 4) {
      const uint8_t sfi = afl[e] >> 3;
      for (uint8_t r = afl[e + 1]; r <= afl[e + 2] && r; r++) {
        const uint8_t rr[5] = { 0x00, 0xB2, r, (uint8_t)((sfi << 3) | 0x04), 0x00 };
        rxN = sizeof rx;
        if (!apdu(rr, 5, rx, rxN)) continue;
        if (!ccEnde4.length() && tlvFinde(rx, rxN - 2, 0x5A, v, vl)) ziffernAuswerten(v, vl, false);
        if (tlvFinde(rx, rxN - 2, 0x57, v, vl)) ziffernAuswerten(v, vl, true);
        if (!ccGueltig.length() && tlvFinde(rx, rxN - 2, 0x5F24, v, vl) && vl >= 2) {
          char g[8]; snprintf(g, sizeof g, "%02X/%02X", v[1], v[0]); ccGueltig = g;   // JJMMTT -> MM/JJ
        }
        if (ccEnde4.length() && ccGueltig.length()) break;
      }
    }
    memset(rx, 0, sizeof rx);                          // nichts von der Karte im RAM lassen
    memset(afl, 0, sizeof afl);
    if (!ccEnde4.length()) ccFehler = T("Nummer nicht lesbar", "Number not readable");
  }

  m5::unit::UnitUnified    Units;
  m5::unit::CapCC1101NFC   unit;              // = CapST25R3916, CS automatisch G6
  m5::nfc::NFCLayerA       nfc_a{unit};
  m5::nfc::EmulationLayerA emu_a{unit};
  m5::nfc::a::PICC         picc{};
  m5::nfc::a::PICC         cachedPicc{};    // zuletzt erkannte Karte (zum Wieder-Selektieren)
  uint32_t letzteSicht = 0;

  // Fuer die Emulation gemerkt (letzte erkannte Karte):
  m5::nfc::a::Type letzteType{m5::nfc::a::Type::Unknown};
  uint8_t letzteUid[10] = {0};
  uint8_t letzteUidN = 0;

  // Unit zurueck in den Leser-Modus (auch nach Fehlstart).
  void emuStopIntern() {
    auto cfg = unit.config();
    cfg.emulation = false;
    cfg.mode = m5::nfc::NFC::A;
    unit.config(cfg);
    unit.begin();
  }

  int dumpT2T(m5::nfc::a::PICC &p) {
    dumpText = "";
    if (p.sak != 0x00) return -1;             // nur NTAG/Ultralight (SAK 0)
    uint8_t rx[4];
    int seiten = 64;                           // Standard-Annahme (Ultralight)
    if (nfc_a.read4(rx, 3)) {                   // Capability-Container: Seite 3, Byte 2
      switch (rx[2]) {
        case 0x12: seiten = 45;  break;         // NTAG213
        case 0x3E: seiten = 135; break;         // NTAG215
        case 0x6D: seiten = 231; break;         // NTAG216
        default:   seiten = 64;  break;
      }
    }
    if (seiten > MAX_SEITEN) seiten = MAX_SEITEN;
    char zeile[32];
    int gelesen = 0;
    for (int s = 0; s < seiten; s++) {
      uint8_t r4[4];
      if (!nfc_a.read4(r4, (uint8_t)s)) break;
      memcpy(&dumpRoh[s * 4], r4, 4);
      snprintf(zeile, sizeof zeile, "S%03d %02X %02X %02X %02X\n", s, r4[0], r4[1], r4[2], r4[3]);
      dumpText += zeile; gelesen++;
    }
    return gelesen > 0 ? gelesen : -2;
  }

  static int letzteDatenSeite(int gesamt) {
    switch (gesamt) {
      case 45:  return 39;                      // NTAG213
      case 135: return 129;                     // NTAG215
      case 231: return 225;                     // NTAG216
      default:  return gesamt > 8 ? gesamt - 5 : gesamt - 1;
    }
  }

  int klonT2T(m5::nfc::a::PICC &p) {
    if (dumpSeiten <= 4) return -1;
    if (p.sak != 0x00)   return -2;
    const int ende = letzteDatenSeite(dumpSeiten);
    int ok = 0;
    for (int s = 4; s <= ende; s++) {
      if (!nfc_a.write4((uint8_t)s, &dumpRoh[s * 4], 4)) break;
      delay(12);
      ok++;
    }
    return ok > 0 ? ok : -3;
  }

  // Schreibt eine NDEF-Nachricht (URL automatisch erkannt, sonst Text) auf
  // den aktuell aktivierten NTAG/Ultralight. 1 ok, -1 kein NTAG, -2 kein NDEF,
  // -3 Schreibfehler. Die Karte ist hier bereits selektiert (aus takt()).
  int ndefSchreiben(m5::nfc::a::PICC &p) {
    using namespace m5::nfc::a;
    using namespace m5::nfc::ndef;
    if (p.sak != 0x00)     return -1;         // nur NTAG/Ultralight
    nfc_a.reactivate(p);                       // sauberer Zustand fuer NDEF
    if (!p.supportsNDEF()) return -2;
    if (p.isMifareUltralight()) nfc_a.mifareUltralightChangeFormatToNDEF();

    String s = schreibInhalt; s.trim();
    if (s.length() == 0) return -2;

    Record rec;
    if (s.startsWith("http://") || s.startsWith("https://")) {
      URIProtocol proto = URIProtocol::NA; String pl = s;
      if      (s.startsWith("https://www.")) { proto = URIProtocol::HTTPS_WWW; pl = s.substring(12); }
      else if (s.startsWith("https://"))     { proto = URIProtocol::HTTPS;     pl = s.substring(8);  }
      else if (s.startsWith("http://www."))  { proto = URIProtocol::HTTP_WWW;  pl = s.substring(11); }
      else if (s.startsWith("http://"))      { proto = URIProtocol::HTTP;      pl = s.substring(7);  }
      rec.setURIPayload(pl.c_str(), proto);
    } else {
      rec.setTextPayload(s.c_str(), "de");
    }
    TLV msg(Tag::Message);
    msg.push_back(rec);
    return nfc_a.ndefWrite(msg) ? 1 : -3;
  }

  static String hexBytes(const uint8_t *b, uint8_t n) {
    String s; char t[4];
    for (uint8_t i = 0; i < n; i++) { snprintf(t, sizeof t, "%02X", b[i]); if (i) s += ' '; s += t; }
    return s;
  }
};
