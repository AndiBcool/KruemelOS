// =====================================================================
//  nfc.h - NFC mit dem Cap CC1101 & NFC (M5-U219, Chip ST25R3916) ueber
//  die getestete M5-Bibliothek M5Unit-NFC (M5UnitUnified).
//  Lesen (UID/Typ, ISO14443A) + Komplett-Auslesen (Type-2) + Klonen +
//  **Emulation** (NTAG/Ultralight). Kein M5Unified-Framework noetig:
//  das Unit haengt direkt an unserem gemeinsamen FSPI-Bus.
//  SPI: SCK G40 / MISO G39 / MOSI G14 (geteilt mit SD), NFC-CS G6
//  (von der Lib automatisch verwaltet), IRQ G4, Cap-Strom POWER_EN G3.
//  MIFARE Classic kann NICHT emuliert werden (Crypto1) - nur NTAG/UL.
//  NFC-B / NFC-F (FeliCa) / NFC-V (ISO 15693): nur Erkennen + Infos, eigene
//  Menuepunkte. takt() laeuft IMMER in NFC-A, taktAndere() in B/F/V.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <vector>
#include <M5UnitUnified.h>
#include <M5UnitUnifiedNFC.h>
#include "ndef_text.h"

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
  // Dump stammt aus einer Datei: UID + Typ fuer die Emulation kommen dann NUR aus ihm.
  bool dumpDatei = false;
  String dumpFehler;                         // leer = emulierbar, sonst der Grund
  String dumpUid, dumpTyp;                   // nur gesetzt, wenn emulierbar

  // Klonen (Schreiben des Dumps auf einen leeren NTAG)
  bool klonStart = false, klonFertig = false;
  int klonSoll = 0;                          // so viele Seiten haette das Klonen schreiben sollen
  int klonSeiten = 0;                        // >0 geschrieben, -1 kein Dump, -2 Ziel kein Type-2, -3 Fehler

  // NDEF beschreiben (eigenen NTAG/Ultralight mit URL oder Text)
  bool schreibStart = false, schreibFertig = false;
  String schreibInhalt;                      // was geschrieben werden soll
  bool schreibWlan = false;                  // WLAN-Aufkleber: schreibInhalt = Netzname. NACH auftrag() setzen.
  String schreibPass;                        // wird nach dem Schreiben sofort geloescht
  int schreibErg = 0;                        // 1 ok, -1 kein NTAG, -2 kein NDEF, -3 Schreibfehler, -4 zu lang

  // Inhalt lesbar anzeigen (Link, Text ...). Eigener Puffer: ein geladener Dump bleibt unberuehrt.
  bool inhaltStart = false, inhaltFertig = false;
  int inhaltErg = 0;                         // 1 ok, 2 beschaedigt, 0 leer, -1 kein NTAG, -2 kein NDEF, -3 Lesefehler
  std::vector<ndeftext::Eintrag> inhalt;

  // Auslesen/Klonen/Beschreiben gelten nur fuer die Karte, die beim Tastendruck
  // erkannt war, und nur fuer den naechsten takt(). start = dumpStart/klonStart/
  // schreibStart/inhaltStart.
  void auftrag(bool &start) {
    auftraegeLoeschen();
    if (!karteDa || !letzteUidN) return;
    memcpy(auftragUid, letzteUid, sizeof auftragUid);
    auftragUidN = letzteUidN;
    start = true;
  }
  void auftraegeLoeschen() {
    if (auftragOffen()) meldung = "";   // "Schreibe ..." stimmt nicht mehr
    dumpStart = klonStart = schreibStart = inhaltStart = schreibWlan = false;
    schreibPass = "";
    auftragUidN = 0;
  }
  bool auftragOffen() const { return dumpStart || klonStart || schreibStart || inhaltStart; }

  // Card Check (eigene Bankkarte pruefen). Bewusst NUR: Kartennetz, Name der
  // Anwendung, die LETZTEN 4 Ziffern und das Ablaufdatum. Die volle Nummer wird
  // nie gespeichert, nie ausgegeben (kein SD, kein Serial) und die Puffer werden
  // sofort geloescht. Faellt die Karte weg, werden auch diese Anzeigewerte geloescht.
  bool ccStart = false, ccFertig = false;
  String ccNetz, ccLabel, ccEnde4, ccGueltig, ccFehler;
  void ccLoeschen() { ccFertig = false; ccNetz = ccLabel = ccEnde4 = ccGueltig = ccFehler = ""; }

  // Karteninfos der zuletzt erkannten Karte (Detailseite, alle Verfahren)
  struct Info { String name, wert; };
  std::vector<Info> infos;

  // NFC-B / NFC-F / NFC-V. Bewusst eigene Variablen: uid/typ/sak/karteDa oben
  // gehoeren allein NFC-A (Dump, Klonen, NDEF, Card Check, Emulation).
  bool andereDa = false;
  String andereNr, andereTyp;                // PUPI / IDm / UID

  // Emulation (NTAG/Ultralight nachstellen)
  bool emuAktiv = false;
  String emuMeldung;
  String emuUid, emuTyp;                     // was gerade emuliert wird
  uint8_t emuMem[1024] = {0};                // deckt NTAG216 (924B) und kleiner ab

  void starten() {
    auftraegeLoeschen();
    meldung = "";
    karteDa = false;
    uid = typ = "";
    infos.clear(); andereDa = false;
    if (bereit) return;                       // Verfahren stellt takt() selbst ein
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
    auftraegeLoeschen();
    if (emuAktiv) emuStop();
    if (bereit && verfahren == m5::nfc::NFC::A) nfc_a.deactivate();
    if (bereit) aufVerfahren(m5::nfc::NFC::A);   // nach B/F/V zurueck auf NFC-A
    andereDa = false;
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
    if (verfahren != m5::nfc::NFC::A) {
      if (!aufVerfahren(m5::nfc::NFC::A)) return umschaltMeldung();
      meldung = "";
      return true;
    }
    Units.update();

    bool wechsel = false;
    bool aktiv   = false;              // liegt gerade eine aktivierte Karte an?
    m5::nfc::a::PICC p{};

    // 1) Schon bekannte Karte wieder aufwecken und erneut selektieren.
    bool selektiert = false;           // Karte gerade per Wakeup+Select aktiv (nicht HALT)
    if (karteDa) {
      uint16_t a = 0;
      if (nfc_a.wakeup(a) && nfc_a.select(cachedPicc)) {
        // select() nimmt JEDE Karte, die antwortet. Ist es eine andere als angezeigt,
        // Feld neu starten: dann wird sie als neue Karte erkannt. (Zufalls-UIDs
        // duerfen wechseln, solche Karten sind weder beschreibbar noch emulierbar.)
        const bool zufall = cachedPicc.size == 4 && cachedPicc.uid[0] == 0x08 && letzteUidN == 4 && letzteUid[0] == 0x08;
        if (!istLetzte(cachedPicc) && !zufall) {
          zustandLoeschen();
          feldNeu(m5::nfc::NFC::A);
          return true;
        }
        // select() setzt den Typ auf die grobe SAK-Schaetzung zurueck: aus jedem NTAG wuerde
        // ein Ultralight mit nur 48 Byte. Den erkannten Typ wieder eintragen.
        if (cachedPicc.sak == 0 && letzteType != m5::nfc::a::Type::Unknown) {
          cachedPicc.type   = letzteType;
          cachedPicc.blocks = m5::nfc::a::get_number_of_blocks(letzteType);
        }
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
      if (!istLetzte(p)) {              // andere Karte: alte Ergebnisse gehoeren nicht zu ihr
        dumpFertig = klonFertig = schreibFertig = false;
        meldung = emuMeldung = "";
      }
      const bool erkannt = nfc_a.identify(p);
      ausSpeicher = false; versionRoh = seite3Roh = "";
      if (erkannt && p.sak == 0 && (p.type == m5::nfc::a::Type::Unknown || p.type == m5::nfc::a::Type::MIFARE_Ultralight))
        speicherErkennen(p);
      uid        = hexBytes(p.uid, p.size);
      sak        = p.sak;
      atqa       = p.atqa;
      typ        = String(p.typeAsString().c_str());
      letzteType = p.type;
      letzteUidN = p.size;
      memcpy(letzteUid, p.uid, p.size <= 10 ? p.size : 10);
      cachedPicc = p;
      infosA(p, erkannt);              // Anzeige-Infos, aendert p nicht
      karteDa    = true;
      aktiv      = true;
      wechsel    = true;
    }

    // Gar keine Karte mehr im Feld -> Card-Check-Anzeige sofort loeschen.
    if (!aktiv && (ccFertig || ccStart)) { ccStart = false; ccLoeschen(); wechsel = true; }

    // Auftrag nur, wenn dieselbe Karte ohne Unterbrechung noch da ist - sonst verwerfen,
    // damit er nie auf eine spaeter aufgelegte Karte wirkt.
    if (auftragOffen() && !(selektiert && auftragPasst(p))) {
      auftraegeLoeschen();
      meldung = T("Abgebrochen: Karte war weg", "Cancelled: card was removed");
      wechsel = true;
    }

    // 3) Karte ist aktiviert: optional auslesen/klonen, dann HALT fuer naechste Runde.
    if (aktiv) {
      letzteSicht = millis();
      // Auftraege brauchen den genauen Typ auch in der Bibliothek (Seitenzahl, Lesebefehl).
      // Klappt das nicht, melden die Auftraege selbst "fehlgeschlagen".
      if (auftragOffen() && p.sak == 0) nfc_a.reactivate(p);
      if (dumpStart) { dumpSeiten = dumpT2T(p); dumpDatei = false; dumpStart = false; dumpFertig = true; wechsel = true; }
      if (klonStart) { klonSeiten = klonT2T(p); klonStart = false; klonFertig = true; meldung = ""; wechsel = true; }
      if (ccStart) {
        // detect() hat die Karte schon angehalten (HALT) -> fuer die APDUs neu wecken.
        // Geht unterwegs eine Antwort verloren (Karte bewegt), bis zu 3-mal von selbst neu versuchen.
        // Hat die Karte klar geantwortet, aber abgelehnt, bringt Wiederholen nichts.
        const uint32_t t0 = millis();
        bool wach = selektiert;
        int versuch = 0;
        do {
          if (versuch) { nfc_a.deactivate(); delay(5); wach = false; }
          uint16_t a = 0;
          for (int i = 0; i < 3 && !wach; i++) { wach = nfc_a.wakeup(a) && nfc_a.select(p); if (!wach) { unit.nfcaHlt(); delay(5); } }
          if (!wach) { ccLoeschen(); ccFehler = T("Karte nicht ansprechbar", "Card not responding"); break; }
          ccGestoert = false;
          if (auto *iso = nfc_a.isoDEP()) {    // Wartezeit laut Karte plus etwas Luft
            auto cfg = iso->config(); cfg.fwt_ms += 20; iso->config(cfg);
          }
          kartePruefen();
        } while (!ccEnde4.length() && ccGestoert && ++versuch < 3);
        Serial.printf("[CARD] %s, %u Wiederholungen, %lu ms\n", ccEnde4.length() ? "gelesen" : "nicht gelesen",
                      (unsigned)versuch, (unsigned long)(millis() - t0));
        ccStart = false; ccFertig = true; meldung = ""; wechsel = true;
      }
      if (schreibStart) { schreibErg = ndefSchreiben(p); schreibStart = schreibWlan = false; schreibPass = ""; schreibFertig = true; meldung = ""; wechsel = true; }
      if (inhaltStart) { inhaltErg = inhaltLesen(p); inhaltStart = false; inhaltFertig = true; meldung = ""; wechsel = true; }
      nfc_a.deactivate();
    }
    return wechsel;
  }

  // ---- NFC-B / NFC-F / NFC-V: nur erkennen und Infos lesen ----
  // Rueckgabe true: Anzeige neu zeichnen.
  bool taktAndere(m5::nfc::NFC v) {
    if (!bereit || emuAktiv) return false;
    if (verfahren != v) {
      if (!aufVerfahren(v)) return umschaltMeldung();
      meldung = "";
      return true;
    }
    Units.update();
    if (andereDa) {                    // liegt die Karte noch da?
      if (millis() - andereWann < 500) return false;
      const int da = andereNochDa();   // 1 gleiche, 0 keine Antwort, -1 andere Karte
      andereWann = millis();
      if (verfahren != v) { umschaltMeldung(); return true; }   // Neustart (NFC-V) misslungen, Karte ist geloescht
      if (da == 1) { andereFehl = 0; return false; }
      if (da == 0 && ++andereFehl < 3) return false;   // kurze Aussetzer verzeihen
      andereDa = false;
      infos.clear();
      feldNeu(v);                      // Karten aus HALT/QUIET zuruecksetzen
      return true;
    }
    const bool gefunden = v == m5::nfc::NFC::B ? sucheB() : v == m5::nfc::NFC::F ? sucheF() : sucheV();
    if (!gefunden) return false;
    andereDa = true; andereFehl = 0; andereWann = millis(); meldung = "";
    return true;
  }

  // ---- Emulation: zuletzt gelesenen NTAG/Ultralight nachstellen ----
  // Rueckgabe false + emuMeldung bei Fehler (z.B. MIFARE Classic).
  bool emuStart() {
    using namespace m5::nfc::a;
    auftraegeLoeschen();
    emuMeldung = "";
    uint8_t id[10] = {0};
    uint8_t idN = 0;
    Type t = Type::Unknown;
    if (dumpDatei) {                          // geladener Dump: alles aus der Datei
      if (dumpFehler.length()) { emuMeldung = dumpFehler; return false; }
      memcpy(id, dumpRoh, 3); memcpy(id + 3, dumpRoh + 4, 4);
      idN = 7;
      t = dateiType;
    } else {                                  // zuletzt gelesene Karte
    if (letzteUidN == 0) { emuMeldung = T("Erst eine Karte lesen", "Read a card first"); return false; }

    // Typ bevorzugt aus identify(); sonst grob aus dem SAK ableiten.
    t = letzteType;
    if (t == Type::Unknown) t = sak_to_type(sak);
    if (!(is_ntag2(t) || t == Type::MIFARE_Ultralight)) {
      emuMeldung = T("Nur NTAG/Ultralight", "Only NTAG/Ultralight");
      return false;
    }

    // UID und Speicherinhalt muessen von derselben Karte stammen.
    if (dumpSeiten <= 0) { emuMeldung = T("Erst mit D auslesen", "Dump with D first"); return false; }
    if (!dumpPasst())    { emuMeldung = T("Dump gehört zu anderer Karte", "Dump is from another card"); return false; }
    memcpy(id, letzteUid, sizeof letzteUid);
    idN = letzteUidN;
    }

    // Ab hier kein Leser-Modus mehr: erst ein gelungener Neustart macht ihn wieder gueltig.
    verfahren = m5::nfc::NFC::None;
    auto cfg = unit.config();
    cfg.emulation = true;
    cfg.mode = m5::nfc::NFC::A;
    unit.config(cfg);
    if (!unit.begin()) {
      emuMeldung = T("Emulation-Start fehlgeschlagen", "Emulation start failed");
      emuStopIntern();
      return false;
    }

    if (!picc.emulate(t, id, idN)) {
      emuMeldung = T("Typ/UID nicht emulierbar", "Type/UID not emulatable");
      emuStopIntern();
      return false;
    }
    // Speicherinhalt: falls vorher ausgelesen (Taste D), den Dump nachbilden.
    memset(emuMem, 0, sizeof(emuMem));
    memcpy(emuMem, dumpRoh, min((int)sizeof(emuMem), dumpSeiten * 4));
    if (!emu_a.begin(picc, emuMem, sizeof(emuMem))) {
      emuMeldung = T("Emulation begin fehlgeschlagen", "Emulation begin failed");
      emuStopIntern();
      return false;
    }
    emuUid = hexBytes(id, idN);
    emuTyp = picc.typeAsString().c_str();
    emuGelesen = false;
    emuAktiv = true;
    return true;
  }

  // Laufend im Loop aufrufen, solange emuAktiv. Rueckgabe = Zustandscode fuer die Anzeige
  // (0 None, 1 Off, 2 Idle, 3 Ready, 4 Active, 5 Halt).
  // Ein Lesegeraet wartet nur wenige Millisekunden auf jede Antwort. Darum hier ohne Pause
  // abfragen: ohne Leser kurz, bei laufendem Gespraech bis es 80 ms still ist. Zeichnen und
  // alles andere kommt erst danach dran. Eine Taste (INT der Tastatur, G11) beendet die Runde.
  uint32_t emuGelesenAb = 0;                 // zuletzt von einem Lesegeraet ausgewaehlt
  bool     emuGelesen = false;
  uint8_t emuTakt() {
    if (!emuAktiv) return 0;
    using Z = m5::nfc::EmulationLayerA::State;
    const uint32_t start = millis();
    uint32_t ruhigSeit = start;
    Z vorher = emu_a.state();
    for (;;) {
      Units.update();
      emu_a.update();
      const Z z = emu_a.state();
      const uint32_t t = millis();
      if (z == Z::Active) { emuGelesen = true; emuGelesenAb = t; }
      if (z != vorher) { vorher = z; ruhigSeit = t; }
      const bool gespraech = z == Z::Ready || z == Z::Active || t - ruhigSeit < 80;
      if (t - start >= (gespraech ? 1500u : 40u)) break;
      if (!gespraech && digitalRead(11) == LOW) break;
    }
    if (emuGelesen && millis() - emuGelesenAb < 3000) return 4;    // Erfolg lange genug zeigen
    return (uint8_t)emu_a.state();
  }

  // Steht im nachgestellten Speicher ueberhaupt etwas, das ein Handy anzeigen kann?
  bool emuLeer() const {
    int i = 16;
    while (i + 1 < (int)sizeof(emuMem)) {
      const uint8_t art = emuMem[i];
      if (art == 0x00) { i++; continue; }
      if (art == 0x03) return emuMem[i + 1] == 0;
      if (art == 0xFE) return true;
      i += 2 + emuMem[i + 1];                // z.B. Sperr-Angaben beim NTAG213
    }
    return true;
  }

  void emuStop() {
    if (!emuAktiv) return;
    emu_a.end();
    emuStopIntern();
    emuAktiv = false;
  }

  // Laedt einen gespeicherten Dump (/nfc/dump_*.txt) in den Speicher, damit er
  // mit Taste K auf einen leeren NTAG geschrieben oder mit E emuliert werden kann.
  // Erwartet Zeilen "Snnn XX XX XX XX". Ob er emulierbar ist, sagt dumpFehler.
  // Rueckgabe: Anzahl Seiten (>4 brauchbar), -2 wenn nichts Lesbares drin.
  int dateiLaden(const String &text) {
    auftraegeLoeschen();
    memset(dumpRoh, 0, sizeof dumpRoh);       // keine Reste eines frueheren Dumps
    bool gesehen[MAX_SEITEN] = {false};
    bool kaputt = false;
    int anzahl = 0, kopfSeiten = 0;
    String kopfUid, kopfTyp;
    int maxSeite = -1;
    int pos = 0; const int len = text.length();
    while (pos < len) {
      int nl = text.indexOf('\n', pos);
      if (nl < 0) nl = len;
      String z = text.substring(pos, nl); pos = nl + 1;
      z.trim();
      if (z.startsWith("UID:"))    { kopfUid = z.substring(4); kopfUid.trim(); continue; }
      if (z.startsWith("Typ:"))    { kopfTyp = z.substring(4); kopfTyp.trim(); continue; }
      if (z.startsWith("Seiten:")) { kopfSeiten = z.substring(7).toInt(); continue; }
      int s; unsigned v0, v1, v2, v3;
      if (sscanf(z.c_str(), " S%d %x %x %x %x", &s, &v0, &v1, &v2, &v3) == 5
          && s >= 0 && s < MAX_SEITEN) {
        dumpRoh[s * 4 + 0] = (uint8_t)v0; dumpRoh[s * 4 + 1] = (uint8_t)v1;
        dumpRoh[s * 4 + 2] = (uint8_t)v2; dumpRoh[s * 4 + 3] = (uint8_t)v3;
        if (s > maxSeite) maxSeite = s;
        if (gesehen[s] || z.length() != 16 || v0 > 255 || v1 > 255 || v2 > 255 || v3 > 255) kaputt = true;
        gesehen[s] = true; anzahl++;
      } else if (z.length()) kaputt = true;
    }
    dumpSeiten  = (maxSeite >= 0) ? maxSeite + 1 : -2;
    dumpText    = "";
    dumpFertig  = false;
    klonFertig  = false;
    dumpDatei   = dumpSeiten > 0;
    dumpFehler  = dateiPruefen(anzahl, kaputt, kopfUid, kopfTyp, kopfSeiten);
    return dumpSeiten;
  }

  // Inhalt des geladenen Dumps lesbar machen (gleiche Rueckgabe wie inhaltErg).
  void inhaltAusDump() {
    inhalt.clear();
    if (dumpSeiten <= 4 || dumpRoh[12] != 0xE1) { inhaltErg = -2; return; }
    inhaltErg = inhaltDeuten(dumpRoh + 16, (dumpSeiten - 4) * 4);
  }

private:
  int inhaltDeuten(const uint8_t *d, size_t n) {
    const uint8_t *v = nullptr; size_t len = 0;
    const int da = ndeftext::nachricht(d, n, v, len);
    if (da <= 0) return da ? 2 : 0;
    const bool ganz = ndeftext::lesen(v, len, inhalt, [](uint8_t c) {
      return c ? m5::nfc::ndef::get_uri_idc_string((m5::nfc::ndef::URIProtocol)c) : "";
    });
    return !ganz ? 2 : inhalt.empty() ? 0 : 1;
  }

  // Liest nur so viele Seiten, wie die Nachricht lang ist.
  int inhaltLesen(m5::nfc::a::PICC &p) {
    inhalt.clear();
    if (p.sak != 0x00) return -1;
    uint8_t r4[4];
    if (!nfc_a.read4(r4, 3)) return -3;
    if (r4[0] != 0xE1) return -2;              // Seite 3 nennt kein NDEF
    const size_t platz = min((size_t)r4[2] * 8, (size_t)(MAX_SEITEN - 4) * 4);
    std::vector<uint8_t> d;
    d.reserve(platz);
    const uint8_t *v = nullptr; size_t len = 0;
    for (int s = 4; d.size() < platz; s++) {
      if (!nfc_a.read4(r4, (uint8_t)s)) return -3;
      d.insert(d.end(), r4, r4 + 4);
      if (ndeftext::nachricht(d.data(), d.size(), v, len) >= 0) break;
    }
    return inhaltDeuten(d.data(), d.size());
  }

  // ===== Card Check (EMV kontaktlos, nur lesen) =====
  // Normaler EMV-Ablauf (EMV Book 1 und 3, EMV Contactless Book B): SELECT PPSE -> SELECT AID ->
  // GET PROCESSING OPTIONS (mit den Angaben, die die Karte verlangt) -> READ RECORD laut AFL.
  bool ccGestoert = false;                  // eine Antwort ging verloren (Funk), nicht: Karte lehnt ab
  bool apdu(const uint8_t *cmd, uint16_t n, uint8_t *rx, uint16_t &rxN) {
    auto *iso = nfc_a.isoDEP();
    if (!iso) return false;
    const uint16_t kap = rxN;
    if (!iso->transceiveAPDU(rx, rxN, cmd, n) || rxN < 2) { ccGestoert = true; return false; }
    if (rx[rxN - 2] == 0x61) {                         // weitere Daten: GET RESPONSE
      const uint8_t gr[5] = { 0x00, 0xC0, 0x00, 0x00, rx[rxN - 1] };
      rxN = kap;
      if (!iso->transceiveAPDU(rx, rxN, gr, 5) || rxN < 2) { ccGestoert = true; return false; }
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
      // Angaben des Lesegeraets, je nach Bedeutung des Felds gewaehlt. Alles andere bleibt Null.
      struct W { uint16_t tag; uint8_t n; uint8_t b[6]; };
      W werte[] = {
        {0x9F66,4,{0x26,0x00,0x00,0x00}},              // Terminal: EMV-Modus, PIN oder Unterschrift. Keine
                                                       // Online-Pruefsumme verlangen, das kostet nur Zeit
        {0x9F35,1,{0x22}},                             // Terminalart: Haendler, bedient, online und offline
        {0x9F02,6,{0x00,0x00,0x00,0x00,0x00,0x01}},    // Betrag 0,01 (es wird nichts gebucht)
        {0x9F1A,2,{0x02,0x76}},                        // Land: Deutschland (ISO 3166: 276)
        {0x5F2A,2,{0x09,0x78}},                        // Waehrung: Euro (ISO 4217: 978)
        {0x9A,3,{0x26,0x01,0x01}},                     // Datum JJMMTT, unten durch heute ersetzt
        {0x9F37,4,{0}},                                // Zufallszahl, unten gefuellt
      };
      for (W &w : werte) {
        if (w.tag == 0x9F37) esp_fill_random(w.b, 4);
        const time_t jetzt = time(nullptr);
        tm z;
        if (w.tag == 0x9A && jetzt > 1700000000 && localtime_r(&jetzt, &z)) {
          const auto bcd = [](int x) { return (uint8_t)((x / 10 % 10) << 4 | x % 10); };
          w.b[0] = bcd(z.tm_year % 100); w.b[1] = bcd(z.tm_mon + 1); w.b[2] = bcd(z.tm_mday);
        }
      }
      size_t i = 0;
      while (i < vl) {
        uint16_t tag = v[i++];
        if ((tag & 0x1F) == 0x1F && i < vl) tag = (tag << 8) | v[i++];
        if (i >= vl) break;
        const uint8_t len = v[i++];
        if (pdN + len > sizeof pd) { pdN = 0; break; }
        memset(pd + pdN, 0, len);                      // Unbekanntes = Nullen
        for (auto &w : werte) if (w.tag == tag) { memcpy(pd + pdN, w.b, len < w.n ? len : w.n); break; }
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
  m5::nfc::NFCLayerB       nfc_b{unit};
  m5::nfc::NFCLayerF       nfc_f{unit};
  m5::nfc::NFCLayerV       nfc_v{unit};
  m5::nfc::a::PICC         picc{};
  m5::nfc::a::PICC         cachedPicc{};    // zuletzt erkannte Karte (zum Wieder-Selektieren)
  uint32_t letzteSicht = 0;

  // Fuer die Emulation gemerkt (letzte erkannte Karte):
  m5::nfc::a::Type letzteType{m5::nfc::a::Type::Unknown};
  uint8_t letzteUid[10] = {0};
  uint8_t letzteUidN = 0;

  m5::nfc::a::Type dateiType{m5::nfc::a::Type::Unknown};   // Typ des geladenen Dumps

  // Ist der geladene Dump ein vollstaendiger, in sich stimmiger NTAG213/215/216?
  // Rueckgabe: leer = ja (dumpUid/dumpTyp/dateiType gesetzt), sonst der Grund.
  String dateiPruefen(int anzahl, bool kaputt, const String &kopfUid, const String &kopfTyp, int kopfSeiten) {
    const String defekt = T("Dump beschädigt", "Dump damaged");
    const String fehlt  = T("Dump unvollständig", "Dump incomplete");
    const String wider  = T("Dump widersprüchlich", "Dump inconsistent");
    dumpUid = dumpTyp = "";
    dateiType = m5::nfc::a::Type::Unknown;
    if (dumpSeiten <= 0 || kaputt) return defekt;
    if (anzahl != dumpSeiten || dumpSeiten < 4 || kopfSeiten > dumpSeiten) return fehlt;   // Luecken / abgeschnitten

    // Seite 3 (Capability Container): E1, Version, Groesse. Daraus Typ und Seitenzahl.
    int soll = 0;
    m5::nfc::a::Type t = m5::nfc::a::Type::Unknown;
    String name;
    if (dumpRoh[12] == 0xE1) {
      if (dumpRoh[14] == 0x12) { soll = 45;  t = m5::nfc::a::Type::NTAG_213; name = "NTAG 213"; }
      if (dumpRoh[14] == 0x3E) { soll = 135; t = m5::nfc::a::Type::NTAG_215; name = "NTAG 215"; }
      if (dumpRoh[14] == 0x6D) { soll = 231; t = m5::nfc::a::Type::NTAG_216; name = "NTAG 216"; }
    }
    if (!soll) return T("Kein NTAG213/215/216", "Not NTAG213/215/216");
    if (dumpSeiten < soll) return fehlt;
    if (dumpSeiten > soll || (kopfSeiten && kopfSeiten != dumpSeiten)) return wider;

    // UID mit beiden Pruefbytes (Seite 0-2); 0x88 ist als erstes Byte nicht erlaubt.
    uint8_t id[7] = {0};
    memcpy(id, dumpRoh, 3); memcpy(id + 3, dumpRoh + 4, 4);
    if (id[0] == 0x88 || dumpRoh[3] != (0x88 ^ id[0] ^ id[1] ^ id[2]) || dumpRoh[8] != (id[3] ^ id[4] ^ id[5] ^ id[6])) return defekt;

    // Dateikopf (falls vorhanden) muss dasselbe sagen wie der Inhalt.
    const String nr = hexBytes(id, 7);
    if (kopfUid.length() && !kopfUid.equalsIgnoreCase(nr)) return wider;
    if (kopfTyp.startsWith("NTAG") && !kopfTyp.startsWith(name)) return wider;
    dumpUid = nr; dumpTyp = name; dateiType = t;
    return "";
  }

  // Karte, fuer die der offene Auftrag (Auslesen/Klonen/Beschreiben) gilt
  uint8_t auftragUid[10] = {0};
  uint8_t auftragUidN = 0;

  bool istLetzte(const m5::nfc::a::PICC &p) const {
    return letzteUidN && p.size == letzteUidN && !memcmp(p.uid, letzteUid, letzteUidN);
  }
  bool auftragPasst(const m5::nfc::a::PICC &p) const {
    return auftragUidN && p.size == auftragUidN && !memcmp(p.uid, auftragUid, auftragUidN);
  }
  // Jeder NTAG/Ultralight-Dump enthaelt die UID der Karte selbst: Seite 0 = UID0-2 +
  // Pruefbyte, Seite 1 = UID3-6. Gilt damit auch fuer Dumps aus einer Datei.
  bool dumpPasst() const {
    return letzteUidN == 7 && dumpSeiten > 2 &&
           !memcmp(dumpRoh, letzteUid, 3) && !memcmp(dumpRoh + 4, letzteUid + 3, 4) &&
           dumpRoh[3] == (uint8_t)(0x88 ^ letzteUid[0] ^ letzteUid[1] ^ letzteUid[2]);
  }

  // ===== Verfahren umschalten (A/B/F/V) =====
  m5::nfc::NFC verfahren = m5::nfc::NFC::A;   // starten() beginnt mit NFC-A
  uint32_t umschaltFehler = 0;                // millis() des letzten Fehlversuchs
  uint32_t andereWann = 0;
  uint8_t  andereFehl = 0;
  uint8_t  andereId[8] = {0};                 // PUPI (4) / IDm (8) / UID (8)

  // Alles vergessen, was zur bisherigen Karte gehoert (nicht: Dump und Emulationsdaten).
  void zustandLoeschen() {
    karteDa = false; andereDa = false; andereFehl = 0;
    ccStart = false; ccLoeschen();
    infos.clear();
    auftraegeLoeschen();
  }
  // Rueckgabe true: Meldung ist neu, Anzeige zeichnen.
  bool umschaltMeldung() {
    const String m = T("Umschalten fehlgeschlagen", "Mode switch failed");
    if (meldung == m) return false;
    meldung = m;
    return true;
  }

  // Immer ueber unit.begin(): das setzt den Chip per "Set Default" komplett
  // zurueck. configureNFCMode() allein reicht nicht - NFC-B/V verstellen Sender,
  // Regler, Timer und Interrupt-Masken, die NFC-A nicht zuruecksetzt.
  bool feldNeu(m5::nfc::NFC v) {
    auto cfg = unit.config();
    cfg.emulation = false;
    cfg.mode = v;
    unit.config(cfg);
    if (!unit.begin()) {
      verfahren = m5::nfc::NFC::None;
      umschaltFehler = millis() | 1;
      zustandLoeschen();                      // nichts Altes mehr anzeigen oder verwenden
      return false;
    }
    umschaltFehler = 0;
    verfahren = v;
    if (v == m5::nfc::NFC::F) delay(20);      // FeliCa braucht 20 ms Feld bis zur ersten Antwort
    return true;
  }
  bool aufVerfahren(m5::nfc::NFC v) {
    if (verfahren == v) return true;
    if (umschaltFehler && millis() - umschaltFehler < 1000) return false;   // nicht dauernd blockieren
    zustandLoeschen();
    return feldNeu(v);
  }

  // ===== Karteninfos =====
  void info(const char *name, const String &wert) { infos.push_back({ String(name), wert }); }
  static String hex2(uint8_t b) { char t[4]; snprintf(t, sizeof t, "%02X", b); return t; }

  // Herstellercode nach ISO/IEC 7816-6
  static String hersteller(uint8_t c) {
    switch (c) {
      case 0x02: return "STMicroelectronics";
      case 0x04: return "NXP";
      case 0x05: return "Infineon";
      case 0x07: return "Texas Instruments";
      case 0x08: return "Fujitsu";
      case 0x0E: return "Samsung";
      case 0x16: return "EM Microelectronic";
      case 0x1A: return "Sony";
      case 0x1D: return "Fudan";
      case 0x2B: return "Maxim";
      case 0x2E: return "Broadcom";
      default:   return "Code " + hex2(c);
    }
  }
  // Einsatzbereich (AFI), wie ihn die Karte selbst angibt
  static String bereich(uint8_t afi) {
    const char *n = "";
    if (afi == 0) n = T("keine Angabe", "not specified");
    else switch (afi >> 4) {
      case 0x1: n = T("Verkehr", "transport");          break;
      case 0x2: n = T("Bezahlen", "payment");           break;
      case 0x3: n = T("Ausweis", "identification");     break;
      case 0x4: n = T("Telefon", "telecom");            break;
      case 0x5: n = T("Medizin", "medical");            break;
      case 0x6: n = "Multimedia";                       break;
      case 0x7: n = T("Spiele", "gaming");              break;
      case 0x8: n = T("Datenspeicher", "data storage"); break;
      default:  break;
    }
    return hex2(afi) + (*n ? String(" (") + n + ")" : String(""));
  }
  // Hoechste Geschwindigkeit; Bits 0-2 = 212/424/847 (bei ATS-TA und ATQB gleich)
  static String tempo(uint8_t bits) {
    return String(bits & 4 ? "847" : bits & 2 ? "424" : bits & 1 ? "212" : "106") + " kbit/s";
  }

  // DESFire/Plus mit einer Groesse, die die Bibliothek nicht kennt (16K/32K):
  // sie meldet nur "ISO14443-4". GetVersion selbst lesen und genau auswerten.
  String versionLesen(m5::nfc::a::PICC p) {
    String erg;
    if (nfc_a.reactivate(p)) {
      if (auto *iso = nfc_a.isoDEP()) {
        const uint8_t cmd[5] = { 0x90, 0x60, 0x00, 0x00, 0x00 };
        uint8_t rx[32]; uint16_t n = sizeof rx;
        if (iso->transceiveAPDU(rx, n, cmd, sizeof cmd) && n >= 9 && rx[n - 2] == 0x91 && rx[0] == 0x04) {
          const uint8_t art = rx[1] & 0x0F, gen = rx[3] & 0x0F, gr = rx[5];
          if (art == 0x01 || art == 0x02) {
            erg = art == 0x01 ? "MIFARE DESFire" : "MIFARE Plus";
            if (gen >= 1 && gen <= 3) erg += " EV" + String(gen);
            if (!(gr & 1) && gr >= 0x14 && gr <= 0x24) erg += " " + String(1 << ((gr >> 1) - 10)) + "K";
          }
        }
      }
    }
    nfc_a.deactivate();
    return erg;
  }

  // Typ nach der Groessenangabe im Speicher (Seite 3: E1 <Version> <Groesse>), fuer Chips, die auf
  // GetVersion nicht oder nicht wie das NXP-Original antworten. Liest nur, schreibt nichts.
  bool   ausSpeicher = false;               // Typ stammt aus Seite 3
  String versionRoh;                        // Antwort auf GetVersion, wenn sie nicht zuzuordnen war
  String seite3Roh;                         // Seite 3, ebenso
  void speicherErkennen(m5::nfc::a::PICC &p) {
    using namespace m5::nfc::a;
    // Mit gueltigem Typ arbeiten: bei "Unknown" schickt die Bibliothek die Karte zwischen zwei
    // Befehlen nicht in den Haltezustand, und eine noch aktive Karte laesst sich nicht aufwecken.
    PICC q = p;
    q.type = Type::MIFARE_Ultralight; q.blocks = get_number_of_blocks(q.type);
    const auto wecken = [&](const PICC &k) {
      for (int i = 0; i < 3; i++) {
        if (nfc_a.reactivate(k)) return true;
        unit.nfcaHlt(); delay(3);
      }
      return false;
    };
    unit.nfcaHlt(); delay(3);

    uint8_t cc[4] = {0}, v[8] = {0};
    bool ccDa = false, vDa = false;
    for (int i = 0; i < 3 && !ccDa; i++) ccDa = wecken(q) && nfc_a.read4(cc, 3);
    for (int i = 0; i < 3 && !vDa; i++) {
      const uint8_t cmd = 0x60;
      uint16_t n = sizeof v;
      vDa = wecken(q) && unit.nfcaTransceive(v, n, &cmd, 1, 10, 8) && n == 8;   // nur ganze Antworten
    }
    versionRoh = vDa  ? hexBytes(v, 8)  : String(T("keine Antwort", "no answer"));
    seite3Roh  = ccDa ? hexBytes(cc, 4) : String(T("nicht lesbar", "not readable"));

    // 1. Antwort wie vom Original (beim ersten Mal nur gestoert), 2. Groesse aus Seite 3,
    // 3. NTAG-Antwort eines anderen Herstellers.
    Type t = vDa ? version3_to_type(v) : Type::Unknown;
    const bool original = t != Type::Unknown;
    if (!original && ccDa && cc[0] == 0xE1)
      t = cc[2] == 0x12 ? Type::NTAG_213 : cc[2] == 0x3E ? Type::NTAG_215 : cc[2] == 0x6D ? Type::NTAG_216 : Type::Unknown;
    if (t == Type::Unknown && vDa && v[0] == 0x00 && v[2] == 0x04 && v[7] == 0x03)
      t = v[6] == 0x0F ? Type::NTAG_213 : v[6] == 0x11 ? Type::NTAG_215 : v[6] == 0x13 ? Type::NTAG_216 : Type::Unknown;

    if (original) {
      p.type = t; p.blocks = get_number_of_blocks(t);
      versionRoh = seite3Roh = "";
    } else if (t != Type::Unknown) {
      // Kann der Chip auch den Lesebefehl der NTAGs? Sonst als Ultralight weiterfuehren.
      PICC z = p;
      z.type = t; z.blocks = get_number_of_blocks(t);
      uint8_t probe[4] = {0};
      bool ok = false;
      for (int i = 0; i < 3 && !ok; i++) ok = wecken(z) && nfc_a.read4(probe, 3) && (!ccDa || !memcmp(probe, cc, 4));
      p = ok ? z : q;
      ausSpeicher = ok;
    } else if (ccDa) p = q;                 // antwortet auf Ultralight-Lesen: wenigstens so fuehren
    nfc_a.deactivate();
  }

  void infosA(const m5::nfc::a::PICC &p, bool erkannt) {
    using namespace m5::nfc::a;
    infos.clear();
    const char *wie;
    if (!erkannt) wie = T("nur laut SAK, vorläufig", "by SAK only, tentative");
    else if (p.type == Type::Unknown) { wie = T("nicht möglich", "not possible"); typ = T("Unbekannt (NFC-A)", "Unknown (NFC-A)"); }
    else if (p.type == Type::ISO_14443_4) {
      // sub_type gesetzt = Karte hat auf GetVersion geantwortet, Groesse unbekannt
      const String v = p.sub_type ? versionLesen(p) : String("");
      if (v.length()) { typ = v; wie = "GetVersion"; }
      else { typ += T(" (Typ offen)", " (type open)"); wie = T("nur Protokoll erkannt", "protocol only"); }
    }
    else if (p.type == Type::MIFARE_Ultralight) wie = T("laut SAK, Bauart unbestätigt", "by SAK, model unconfirmed");
    else if (p.type == Type::MIFARE_UltralightC) wie = T("3DES-Antwort der Karte", "card's 3DES response");
    else if (is_mifare_classic(p.type)) wie = p.ats.TL ? T("laut SAK", "by SAK") : T("laut SAK, ohne ATS", "by SAK, no ATS");
    else if (is_mifare_plus(p.type) && p.sub_type_plus == SubTypePlus::None && p.type != Type::MIFARE_Plus_SE) wie = T("laut SAK", "by SAK");
    else if (ausSpeicher) wie = T("nach Größe, kein NXP-Original", "by size, not an NXP original");
    else if (is_ntag2(p.type) || is_mifare_ultralight(p.type)) wie = "GetVersion";
    else wie = T("Antwort der Karte", "card's response");

    // Plus EV1/EV2 (GetVersion) oder nur per SAK: die Bibliothek misst die Stufe nicht und
    // schreibt trotzdem "SL0" dazu. Ungemessenes nicht anzeigen.
    const bool stufeOffen = p.isMifarePlus() && p.security_level == 0 &&
                            (p.sub_type_plus == SubTypePlus::EV1 || p.sub_type_plus == SubTypePlus::EV2 ||
                             (p.sub_type_plus == SubTypePlus::None && p.type != Type::MIFARE_Plus_SE));
    if (stufeOffen && typ.endsWith(" SL0")) typ.remove(typ.length() - 4);

    String kurz = typ;
    kurz.replace(" Classic compatible", "");   // steht unten bei der Sicherheitsstufe
    info(T("Typ", "Type"), kurz);
    info(T("Erkannt durch", "Identified by"), wie);
    info(T("Verfahren", "Technology"), (p.sak & 0x20) ? "NFC-A, ISO 14443-4" : "NFC-A, ISO 14443-3");
    info(T("Nummer (UID)", "Number (UID)"), uid);
    // Nur 7/10-Byte-UIDs tragen den Herstellercode; 4-Byte-Nummern nicht.
    if (p.size >= 7) info(T("Chip-Hersteller", "Chip maker"), hersteller(p.uid[0]));
    if (p.isMifarePlus())
      info(T("Sicherheitsstufe", "Security level"), stufeOffen ? String(T("nicht bestimmt", "not determined")) : "SL" + String(p.security_level));
    // Groesse nur, wenn der Typ bestaetigt ist
    if (erkannt && p.type != Type::MIFARE_Ultralight && p.totalSize() > 0) {
      info(T("Speicher gesamt", "Total memory"), String(p.totalSize()) + " Byte");
      if (p.userAreaSize() > 0) info(T("Davon nutzbar", "Usable"), String(p.userAreaSize()) + " Byte");
    }
    switch (p.nfcForumTagType()) {
      case m5::nfc::NFCForumTag::Type2: info("NFC Forum", T("Typ 2", "Type 2")); break;
      case m5::nfc::NFCForumTag::Type4: info("NFC Forum", T("Typ 4", "Type 4")); break;
      default: break;
    }
    char t[32];
    snprintf(t, sizeof t, "%04X / %02X", p.atqa, p.sak);
    info("ATQA / SAK", t);
    if (versionRoh.length()) info("GetVersion", versionRoh);
    if (seite3Roh.length())  info(T("Speicherseite 3", "Memory page 3"), seite3Roh);
    if (p.isISO14443_4() && p.ats.TL) {
      info(T("Max. Paketgröße", "Max. frame size"), String(m5::nfc::isodep::fsci_to_fsc(p.ats.fsci())) + " Byte");
      if (p.ats.validTA()) {
        info(T("Tempo Karte zu Leser", "Speed card to reader"), tempo((p.ats.TA >> 4) & 7));
        info(T("Tempo Leser zu Karte", "Speed reader to card"), tempo(p.ats.TA & 7));
      }
    }
  }

  bool sucheB() {
    m5::nfc::b::PICC p{};
    if (!nfc_b.detect(p)) return false;
    memcpy(andereId, p.pupi, 4);
    andereNr = hexBytes(p.pupi, 4);
    // NFC-B nennt keinen Kartentyp - nur, ob ISO 14443-4 gesprochen wird.
    andereTyp = p.isISO14443_4() ? T("ISO14443-4B (Typ offen)", "ISO14443-4B (type open)")
                                 : T("NFC-B (Typ offen)", "NFC-B (type open)");
    infos.clear();
    info(T("Typ", "Type"), andereTyp);
    info(T("Verfahren", "Technology"), p.isISO14443_4() ? "NFC-B, ISO 14443-4" : "NFC-B, ISO 14443-3");
    info(T("Nummer (PUPI)", "Number (PUPI)"), andereNr);
    if (((p.protocol[2] >> 2) & 3) == 1) {     // Anwendungsdaten nach Norm kodiert
      info(T("Einsatzbereich (AFI)", "Application family (AFI)"), bereich(p.application[0]));
      info(T("Anwendungen", "Applications"), String(p.application[3] & 0x0F));
    } else {
      info(T("Anwendungsdaten (Hersteller)", "Application data (vendor)"), hexBytes(p.application, 4));
    }
    info(T("Protokolldaten", "Protocol info"), hexBytes(p.protocol, 3));
    if (p.maximumFrameLengthBits() <= 8) info(T("Max. Paketgröße", "Max. frame size"), String(p.maximumFrameLength()) + " Byte");
    if (p.fwi() < 15) info(T("Max. Antwortzeit", "Max. response time"), String(0.302f * (1 << p.fwi()), 1) + " ms");
    info(T("Tempo Karte zu Leser", "Speed card to reader"), tempo((p.communicationSpeed() >> 4) & 7));
    info(T("Tempo Leser zu Karte", "Speed reader to card"), tempo(p.communicationSpeed() & 7));
    info("CID / NAD", String(p.supportsCID() ? T("ja", "yes") : T("nein", "no")) + " / " + (p.supportsNAD() ? T("ja", "yes") : T("nein", "no")));
    return true;
  }

  bool sucheF() {
    using namespace m5::nfc::f;
    PICC p{};
    if (!nfc_f.detect(p)) return false;
    memcpy(andereId, p.idm, 8);
    andereNr  = hexBytes(p.idm, 8);
    andereTyp = p.typeAsString().c_str();
    infos.clear();
    info(T("Typ", "Type"), andereTyp);
    info(T("Verfahren", "Technology"), "NFC-F, FeliCa");
    info(T("Nummer (IDm)", "Number (IDm)"), andereNr);
    info(T("Parameter (PMm)", "Parameters (PMm)"), hexBytes(p.pmm, 8));
    if (p.type == Type::FeliCaStandard && nfc_f.activate(p)) {
      std::vector<uint16_t> codes(255);        // so gross verlangt es die Bibliothek
      uint8_t n = 0;
      if (nfc_f.requestSystemCode(codes.data(), n) && n) {
        String l; char t[8];
        for (int i = 0; i < n && i < 4; i++) { snprintf(t, sizeof t, "%04X", codes[i]); if (i) l += ' '; l += t; }
        if (n > 4) l += " +" + String(n - 4);
        info(T("Systemcodes", "System codes"), l);
      }
      nfc_f.deactivate();
    }
    String m;
    auto dazu = [&](Format f, const char *n) { if (p.checkFormat(f)) { if (m.length()) m += ", "; m += n; } };
    dazu(format_ndef, "NDEF"); dazu(format_shared, T("geteilt", "shared"));
    dazu(format_secure, "SecureID"); dazu(format_nfcip1, "DEP");
    if (m.length()) info(T("Bereiche", "Areas"), m);
    if (p.userAreaSize() > 0) info(T("Speicher nutzbar", "Usable memory"), String(p.userAreaSize()) + " Byte");
    return true;
  }

  bool sucheV() {
    using namespace m5::nfc::v;
    PICC p{};
    if (!nfc_v.detect(p)) return false;
    memcpy(andereId, p.uid, 8);
    andereNr  = hexBytes(p.uid, 8);
    andereTyp = p.typeAsString().c_str();
    andereTyp.replace("(Unclassified)", T(" (Typ offen)", " (type open)"));
    if (p.type == Type::Unknown || p.type == Type::Unclassified) andereTyp = T("ISO15693 (Typ offen)", "ISO15693 (type open)");

    // Die Bibliothek fuellt fehlende Angaben mit 0 oder Schaetzwerten. Darum die
    // Systeminfo selbst lesen: die Flags sagen, was die Karte wirklich meldet.
    uint8_t cmd[10] = { (uint8_t)(address_flag | data_rate_flag), (uint8_t)Command::GetSystemInformation };
    for (int i = 0; i < 8; i++) cmd[2 + i] = p.uid[7 - i];
    uint8_t rx[16], flags = 0; uint16_t n = 0;
    for (int v = 0; v < 2; v++) {
      n = sizeof rx;
      if (unit.nfcvTransceive(rx, n, cmd, sizeof cmd, TIMEOUT_GET_SYSTEM_INFORMATION, nfc_v.modulationMode()) && n >= 10 && rx[0] == 0) { flags = rx[1]; break; }
      n = 0;
    }
    uint8_t w[5] = {0};                        // DSFID, AFI, Bloecke-1, Groesse-1, IC
    int i = 10;
    auto hole = [&](uint8_t bit, int ziel, int anz) {
      if (!(flags & bit)) return;
      if (i + anz > n) { flags &= ~bit; return; }
      for (int k = 0; k < anz; k++) w[ziel + k] = rx[i++];
    };
    hole(0x01, 0, 1); hole(0x02, 1, 1); hole(0x04, 2, 2); hole(0x08, 4, 1);

    const String nix = T("nicht gemeldet", "not reported");
    infos.clear();
    info(T("Typ", "Type"), andereTyp);
    info(T("Verfahren", "Technology"), "NFC-V, ISO 15693");
    info(T("Nummer (UID)", "Number (UID)"), andereNr);
    info(T("Chip-Hersteller", "Chip maker"), hersteller(p.uid[1]));
    info(T("Einsatzbereich (AFI)", "Application family (AFI)"), flags & 0x02 ? bereich(w[1]) : nix);
    info(T("Datenformat (DSFID)", "Data format (DSFID)"), flags & 0x01 ? hex2(w[0]) : nix);
    if (flags & 0x04) {
      const int bl = w[2] + 1, gr = (w[3] & 0x1F) + 1;
      info(T("Speicher", "Memory"), String(bl * gr) + " Byte (" + bl + " x " + gr + ")");
    } else info(T("Speicher (unbestätigt)", "Memory (unconfirmed)"), String((uint32_t)p.blocks * p.block_size) + " Byte");
    info(T("Chip-Version (IC Ref)", "Chip version (IC ref)"), flags & 0x08 ? hex2(w[4]) : nix);
    return true;
  }

  int andereNochDa() {
    if (verfahren == m5::nfc::NFC::B) {
      uint8_t atqb[m5::nfc::b::ATQB_LENGTH] = {0}; uint16_t n = sizeof atqb;
      if (!nfc_b.wakeup(atqb, n)) return 0;
      nfc_b.hlt(atqb);
      return memcmp(atqb, andereId, 4) ? -1 : 1;
    }
    if (verfahren == m5::nfc::NFC::F) {
      m5::nfc::f::PICC p{};
      if (!nfc_f.polling(p, m5::nfc::f::system_code_wildcard, m5::nfc::f::RequestCode::None, m5::nfc::f::TimeSlot::Slot1)) return 0;
      return memcmp(p.idm, andereId, 8) ? -1 : 1;
    }
    // NFC-V: erkannte Karten schweigen (Stay Quiet) bis das Feld kurz weg war.
    m5::nfc::v::PICC p{};
    if (!feldNeu(m5::nfc::NFC::V) || !nfc_v.detect(p)) return 0;
    return memcmp(p.uid, andereId, 8) ? -1 : 1;
  }

  // Unit zurueck in den Leser-Modus (auch nach Fehlstart).
  // Misslingt das, ist verfahren = None und takt() startet den Chip erneut.
  void emuStopIntern() { feldNeu(m5::nfc::NFC::A); }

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
    klonSoll = ende - 3;
    // Groesse von Quelle und Ziel laut Seite 3. Nie ueber den Datenbereich des Ziels hinaus:
    // dahinter liegen Sperr- und Einstellseiten.
    uint8_t cc[4] = {0};
    if (!nfc_a.read4(cc, 3)) return -3;
    const bool ntagDump = dumpRoh[12] == 0xE1 && (dumpSeiten == 45 || dumpSeiten == 135 || dumpSeiten == 231);
    if (ntagDump && (cc[0] != 0xE1 || cc[2] < dumpRoh[14])) return -4;
    int ok = 0;
    for (int s = 4; s <= ende; s++) {
      if (!nfc_a.write4((uint8_t)s, &dumpRoh[s * 4], 4, !ntagDump)) break;
      delay(12);
      ok++;
    }
    return ok > 0 ? ok : -3;
  }

  // Schreibt eine NDEF-Nachricht (URL automatisch erkannt, sonst Text) auf
  // den aktuell aktivierten NTAG/Ultralight. 1 ok, -1 kein NTAG, -2 kein NDEF,
  // -3 Schreibfehler, -4 zu lang. Die Karte ist hier bereits selektiert (aus takt()).
  int ndefSchreiben(m5::nfc::a::PICC &p) {
    using namespace m5::nfc::a;
    using namespace m5::nfc::ndef;
    if (p.sak != 0x00)     return -1;         // nur NTAG/Ultralight
    nfc_a.reactivate(p);                       // sauberer Zustand fuer NDEF
    if (!p.supportsNDEF()) return -2;
    if (p.isMifareUltralight()) nfc_a.mifareUltralightChangeFormatToNDEF();

    String s = schreibInhalt;
    if (!schreibWlan) s.trim();
    if (s.length() == 0) return -2;

    Record rec(schreibWlan ? TNF::MIMEMedia : TNF::Wellknown);
    const bool einWort = s.indexOf(' ') < 0;   // Link mit Text dahinter ist ein Text
    if (einWort && s.startsWith("www.")) s = "https://" + s;
    if (schreibWlan) {
      const std::vector<uint8_t> w = ndeftext::wlanBauen(s.c_str(), schreibPass.c_str());
      rec.setType("application/vnd.wfa.wsc");
      rec.setPayload(w.data(), w.size());
    } else if (s.startsWith("tel:")) {
      s = s.substring(4); s.replace(" ", "");
      rec.setURIPayload(s.c_str(), URIProtocol::TEL);
    } else if (einWort && s.startsWith("mailto:")) {
      rec.setURIPayload(s.substring(7).c_str(), URIProtocol::MAILTO);
    } else if (einWort && (s.startsWith("http://") || s.startsWith("https://"))) {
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
    if (msg.required() > p.userAreaSize()) return -4;   // passt nicht drauf, nichts geschrieben
    return nfc_a.ndefWrite(msg) ? 1 : -3;
  }

  static String hexBytes(const uint8_t *b, uint8_t n) {
    String s; char t[4];
    for (uint8_t i = 0; i < n; i++) { snprintf(t, sizeof t, "%02X", b[i]); if (i) s += ' '; s += t; }
    return s;
  }
};
