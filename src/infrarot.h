// =====================================================================
//  infrarot.h - Fernbedienung, Lernen und Stoerer (Sender an G44)
//  Lernen braucht einen IR-Empfaenger am Grove-Anschluss: M5 Unit IR (U002) hat
//  laut Datenblatt IR_RX an der WEISSEN Ader = G1 (gelb/G2 ist dort die Sende-LED).
//  Der Traeger kommt aus einem PWM-Timer (ledc), eigener Kanal.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <vector>
#include <IRrecv.h>                    // Erkennen beim Lernen (gleiche Bibliothek wie Senden)
#include <IRutils.h>
#include <driver/gpio.h>

enum IrArt : uint8_t { IR_NEC, IR_SAMSUNG, IR_SONY, IR_PANASONIC };
struct IrMarke { const char *name; IrArt art; uint64_t code[4]; };

static const char *const IR_BEFEHL[] = { "An / Aus", "Lauter", "Leiser", "Stumm" };
static const int IR_BEFEHLE = 4;
static const IrMarke IR_MARKEN[] = {
  { "Samsung",   IR_SAMSUNG,   { 0xE0E040BF, 0xE0E0E01F, 0xE0E0D02F, 0xE0E0F00F } },
  { "LG",        IR_NEC,       { 0x20DF10EF, 0x20DF40BF, 0x20DFC03F, 0x20DF906F } },
  { "Sony",      IR_SONY,      { 0xA90, 0x490, 0xC90, 0x290 } },
  { "Panasonic", IR_PANASONIC, { 0x40040100BCBDULL, 0x400401000405ULL, 0x400401008485ULL, 0x400401004C4DULL } },
};
static const int IR_MARKEN_N = sizeof(IR_MARKEN) / sizeof(IR_MARKEN[0]);

// --- "Alle TV aus" (TV-B-Gone) --------------------------------------
// Power-Codes vieler Marken; nacheinander gesendet geht so fast jeder
// Fernseher im Raum aus. Liste selbst zusammengestellt aus den "Power"-Tasten
// aller Fernseher-Dateien der Flipper-IRDB (Lucaslhm/Flipper-IRDB, CC0):
// je Protokoll die Codes, die bei den meisten Marken vorkommen (64 Codes,
// 103 Marken). Der Sender baut daraus den korrekten On-Air-Rahmen (siehe unten).
// Adresse bei NECext = byte0 | byte1<<8; sonst nur das erste Byte.
enum PwrProto : uint8_t { P_NEC, P_NECX, P_SAMS, P_SONY, P_RC5 };
struct PwrCode { PwrProto proto; uint16_t addr; uint16_t cmd; };
static const PwrCode IR_POWER[] = {
  // NEC (8-Bit Adresse)
  { P_NEC, 0x04, 0x08 }, { P_NEC, 0x40, 0x12 }, { P_NEC, 0x20, 0x52 }, { P_NEC, 0x01, 0x10 },
  { P_NEC, 0xA0, 0x5F }, { P_NEC, 0x40, 0x0B }, { P_NEC, 0x38, 0x12 }, { P_NEC, 0x6E, 0x02 },
  { P_NEC, 0x01, 0x40 }, { P_NEC, 0x08, 0xD7 }, { P_NEC, 0x04, 0x40 }, { P_NEC, 0x80, 0x82 },
  { P_NEC, 0x00, 0x1A }, { P_NEC, 0x80, 0x12 }, { P_NEC, 0x50, 0x12 }, { P_NEC, 0x50, 0x17 },
  { P_NEC, 0x19, 0x18 }, { P_NEC, 0x38, 0x01 }, { P_NEC, 0x28, 0x0B }, { P_NEC, 0xA0, 0x1C },
  { P_NEC, 0x01, 0x1C }, { P_NEC, 0x00, 0x1C },
  // NECext (16-Bit Adresse)
  { P_NECX, 0x7D02, 0x46 }, { P_NECX, 0xC7EA, 0x17 }, { P_NECX, 0x7F00, 0x15 }, { P_NECX, 0x0586, 0x0F },
  { P_NECX, 0x7F00, 0x0A }, { P_NECX, 0x7F00, 0x1E }, { P_NECX, 0x4040, 0x0A }, { P_NECX, 0xBF00, 0x0D },
  { P_NECX, 0x7201, 0x1E }, { P_NECX, 0xE084, 0x20 }, { P_NECX, 0xDF00, 0x1C }, { P_NECX, 0x2287, 0xE0 },
  { P_NECX, 0x6969, 0x01 }, { P_NECX, 0x7A83, 0x08 }, { P_NECX, 0xDD72, 0x0E }, { P_NECX, 0xBF00, 0x03 },
  { P_NECX, 0xB7A0, 0xE9 }, { P_NECX, 0xA0BA, 0x4C }, { P_NECX, 0x4664, 0x5D }, { P_NECX, 0x3E01, 0x0A },
  { P_NECX, 0xF404, 0x08 }, { P_NECX, 0x7C85, 0x80 }, { P_NECX, 0xBF00, 0x00 }, { P_NECX, 0xFB00, 0x0A },
  { P_NECX, 0xBD00, 0x01 }, { P_NECX, 0xF700, 0x0C }, { P_NECX, 0xDD72, 0x10 }, { P_NECX, 0x7F00, 0xF3 },
  { P_NECX, 0xB904, 0x00 }, { P_NECX, 0xC7EA, 0x97 },
  // Samsung32
  { P_SAMS, 0x0E, 0x0C }, { P_SAMS, 0x07, 0x02 }, { P_SAMS, 0x07, 0xE6 }, { P_SAMS, 0x07, 0x98 },
  { P_SAMS, 0x17, 0x14 }, { P_SAMS, 0x3E, 0x0C },
  // Sony SIRC (12 Bit)
  { P_SONY, 0x01, 0x15 }, { P_SONY, 0x01, 0x2F }, { P_SONY, 0x01, 0x2E },
  // Philips RC5
  { P_RC5, 0x01, 0x0C }, { P_RC5, 0x00, 0x0C }, { P_RC5, 0x03, 0x0C },
};
static const int IR_POWER_N = sizeof(IR_POWER) / sizeof(IR_POWER[0]);

class Infrarot {
public:
  enum Modus : uint8_t { HAUPT, FERNSEHER, LERNEN, STOEREN, BGONE };
  Modus modus = HAUPT;
  int haupt = 0;                       // 0 Fernseher, 1 Alle TV aus, 2 Lernen, 3 Stoerer, 4 SD
  int marke = 0, befehl = 0;
  bool markeOffen = false;             // in FERNSEHER: Befehle statt Marken
  bool stoert = false, lernBereit = false;
  int  bgoneIdx = 0;                   // Fortschritt beim "Alle TV aus"
  bool bgoneLaeuft = false;
  std::vector<uint16_t> gelernt;       // aufgenommene Zeiten in Mikrosekunden
  String meldung;
  // Ergebnis der Erkennung. proto leer = unbekannt -> nur Rohdaten.
  // Feldnamen/Schreibweise wie in Flipper-.ir-Dateien (protocol/address/command).
  String erkanntProto, erkanntName;    // erkanntName: was die Bibliothek erkannt hat (auch ohne Sender)
  uint32_t erkanntAdr = 0, erkanntCmd = 0;

  // --- Fernseher: einen festen Code senden ---------------------------
  void senden() {
    const IrMarke &m = IR_MARKEN[marke];
    const uint64_t c = m.code[befehl];
    const int hz = m.art == IR_SONY ? 40000 : m.art == IR_PANASONIC ? 37000 : 38000;
    traegerAn(hz);
    switch (m.art) {
      case IR_NEC:       kopf(9000, 4500); bits(c, 32, 560, 560, 1690); impuls(560, 0); break;
      case IR_SAMSUNG:   kopf(4500, 4500); bits(c, 32, 560, 560, 1690); impuls(560, 0); break;
      case IR_PANASONIC: kopf(3456, 1728); bits(c, 48, 432, 432, 1296); impuls(432, 0); break;
      case IR_SONY:
        for (int i = 0; i < 3; i++) {
          const uint32_t ab = micros();
          kopf(2400, 600);
          for (int b = 11; b >= 0; b--) impuls((c >> b) & 1 ? 1200 : 600, 600);
          while (micros() - ab < 45000) {}
        }
        break;
    }
    traegerAus();
    meldung = String(T("Gesendet: ", "Sent: ")) + IR_BEFEHL[befehl];
  }

  // --- Lernen: Signal am Empfaenger (G1) aufnehmen + erkennen ---------
  // Aufnahme und Erkennung mit IRrecv aus IRremoteESP8266 (nach dem Bibliotheks-
  // beispiel IRrecvDumpV2).
  // Erkannte Protokolle, die wir auch senden koennen, werden als "parsed"
  // gespeichert (wie beim Flipper), alles andere als Rohdaten.
  bool lernen() {
    static IRrecv *rx = nullptr;       // einmal anlegen, nie loeschen (Destruktor raeumt den Timer doppelt ab)
    if (!rx) rx = new IRrecv(LERN_PIN, 1024, 15, true);
    pinMode(LED_PIN, INPUT_PULLDOWN);  // Sende-LED der Unit (G2) sanft aus, ohne zu treiben
    gelernt.clear();
    lernBereit = false;
    erkanntProto = erkanntName = ""; erkanntAdr = erkanntCmd = 0;
    rx->enableIRIn();
    gpio_pullup_en((gpio_num_t)LERN_PIN);   // Ruhe = HIGH, auch ohne Pullup im Empfaenger
    decode_results r;
    bool da = false;
    const uint32_t warten = millis();
    while (millis() - warten < 6000) {
      if (rx->decode(&r)) {
        // Wiederholcodes (Taste gehalten) und kurze Stoerungen ueberspringen.
        if (!r.repeat && getCorrectedRawLength(&r) > 8) { da = true; break; }
        rx->resume();
      }
      delay(2);
    }
    rx->disableIRIn();
    if (!da) return false;
    uint16_t *roh = resultToRawArray(&r);
    const uint16_t n = getCorrectedRawLength(&r);
    for (uint16_t i = 0; i < n && i < 600; i++) gelernt.push_back(roh[i]);
    delete[] roh;
    if (r.decode_type != decode_type_t::UNKNOWN) erkanntName = typeToString(r.decode_type, false);
    switch (r.decode_type) {           // nur, was flipper.h auch senden kann
      case decode_type_t::NEC:     erkanntProto = r.address > 0xFF ? "NECext" : "NEC"; break;
      case decode_type_t::SAMSUNG: erkanntProto = "Samsung32"; break;
      case decode_type_t::SONY:    erkanntProto = r.bits == 20 ? "SIRC20" : r.bits == 15 ? "SIRC15" : "SIRC"; break;
      case decode_type_t::RC5:     erkanntProto = r.command > 0x3F ? "RC5X" : "RC5"; break;
      case decode_type_t::RC6:     if (r.bits == 20) erkanntProto = "RC6"; break;
      default: break;
    }
    erkanntAdr = r.address; erkanntCmd = r.command;
    if (erkanntProto == "NECext") erkanntCmd = (r.command & 0xFF) | ((~r.command & 0xFF) << 8);   // 16 Bit mit Inverse
    if (erkanntProto == "SIRC20") {    // Bibliothek: Zusatzbits im Kommando; Flipper: 13-Bit-Adresse
      erkanntAdr = (r.address & 0x1F) | ((r.command >> 7) << 5);
      erkanntCmd = r.command & 0x7F;
    }
    lernBereit = gelernt.size() > 4;
    return lernBereit;
  }

  // Kurzbeschreibung fuer das Display, z.B. "NEC  Adr 04  Bef 08" oder "Rohdaten".
  String erkanntText() const {
    if (!erkanntProto.length()) return erkanntName.length() ? erkanntName + T(" (als Rohdaten)", " (as raw data)") : String(T("Unbekannt: Rohdaten", "Unknown: raw data"));
    char b[40]; snprintf(b, sizeof b, T("%s  Adr %02X  Bef %02X", "%s  Adr %02X  Cmd %02X"), erkanntProto.c_str(),
                         (unsigned)erkanntAdr, (unsigned)(erkanntCmd & 0xFF));
    return b;
  }
  // Block fuer die .ir-Datei (ohne "name:"), Flipper-Schreibweise.
  String dateiBlock() const {
    auto bytes = [](uint32_t v) {
      char b[16]; snprintf(b, sizeof b, "%02X %02X %02X %02X", (unsigned)(v & 0xFF), (unsigned)((v >> 8) & 0xFF),
                           (unsigned)((v >> 16) & 0xFF), (unsigned)((v >> 24) & 0xFF));
      return String(b);
    };
    if (erkanntProto.length())
      return "type: parsed\nprotocol: " + erkanntProto + "\naddress: " + bytes(erkanntAdr) +
             "\ncommand: " + bytes(erkanntCmd) + "\n";
    String s = "type: raw\nfrequency: 38000\nduty_cycle: 0.330000\ndata:";
    for (uint16_t d : gelernt) { s += ' '; s += d; }
    return s + "\n";
  }

  void gelerntSenden() {
    if (!lernBereit) return;
    traegerAn(38000);                  // Traegerfrequenz unbekannt: 38 kHz annehmen
    for (size_t i = 0; i < gelernt.size(); i++) {
      ledcWrite(KANAL, i % 2 ? 0 : 85);
      delayMicroseconds(gelernt[i]);
    }
    traegerAus();
  }

  // --- Stoerer: dauernd Traeger senden ------------------------------
  void stoerStart() { stoert = true; traegerAn(38000); }
  void stoerStop()  { stoert = false; traegerAus(); }
  void stoerTakt() {                   // rund 4 ms, danach kehrt loop() zurueck
    if (!stoert) return;
    const uint32_t ab = millis();
    while (millis() - ab < 4) {
      ledcWrite(KANAL, 128);
      delayMicroseconds(random(200, 600));
      ledcWrite(KANAL, 0);
      delayMicroseconds(random(200, 600));
    }
  }

  // --- "Alle TV aus": Power-Codes nacheinander senden ----------------
  void bgoneStart() { bgoneIdx = 0; bgoneLaeuft = true; }
  void bgoneStop()  { bgoneLaeuft = false; traegerAus(); }
  void bgoneTakt() {                   // ein Code pro Aufruf; stoppt am Ende
    if (!bgoneLaeuft) return;
    if (bgoneIdx >= IR_POWER_N) { bgoneLaeuft = false; return; }
    powerSenden(bgoneIdx++);
    delay(30);                         // kurze Pause zwischen den Codes
  }
  bool bgoneFertig() const { return bgoneIdx >= IR_POWER_N; }

  // Einen Power-Code aus IR_POWER senden (baut den korrekten Rahmen).
  void powerSenden(int i) {
    if (i < 0 || i >= IR_POWER_N) return;
    const PwrCode &p = IR_POWER[i];
    const uint8_t cmd = p.cmd & 0xFF, ci = (uint8_t)~cmd;
    switch (p.proto) {
      case P_NEC: {                    // Kopf 9000/4500, Adresse + Inverse
        const uint8_t a = p.addr & 0xFF, ai = (uint8_t)~a;
        necRahmen((uint32_t)a | ((uint32_t)ai << 8) | ((uint32_t)cmd << 16) | ((uint32_t)ci << 24), 9000, 4500);
        break; }
      case P_NECX: {                   // 16-Bit-Adresse, keine Adress-Inverse
        const uint8_t aL = p.addr & 0xFF, aH = (p.addr >> 8) & 0xFF;
        necRahmen((uint32_t)aL | ((uint32_t)aH << 8) | ((uint32_t)cmd << 16) | ((uint32_t)ci << 24), 9000, 4500);
        break; }
      case P_SAMS: {                   // Kopf 4500/4500, Adresse doppelt
        const uint8_t a = p.addr & 0xFF;
        necRahmen((uint32_t)a | ((uint32_t)a << 8) | ((uint32_t)cmd << 16) | ((uint32_t)ci << 24), 4500, 4500);
        break; }
      case P_SONY: sonyRahmen((uint16_t)((cmd & 0x7F) | ((p.addr & 0x1F) << 7))); break;
      case P_RC5:  rc5Rahmen(p.addr & 0x1F, cmd & 0x3F); break;
    }
  }

private:
  static const int KANAL = 4;          // eigener Timer, nicht der des Displays
  static const int LERN_PIN = 1;       // Grove weiss (G1) = IR_RX der Unit IR
  static const int LED_PIN  = 2;       // Grove gelb (G2) = IR_TX der Unit IR

  void traegerAn(int hz) {
    ledcSetup(KANAL, hz, 8);
    ledcAttachPin(44, KANAL);
    ledcWrite(KANAL, 0);
  }
  void traegerAus() {
    ledcWrite(KANAL, 0);
    ledcDetachPin(44);
    pinMode(44, OUTPUT);
    digitalWrite(44, LOW);             // Leuchtdiode sicher aus
  }
  void impuls(uint32_t an, uint32_t aus) {
    ledcWrite(KANAL, 85);              // ein Drittel der Zeit an
    delayMicroseconds(an);
    ledcWrite(KANAL, 0);
    if (aus) delayMicroseconds(aus);
  }
  void kopf(uint32_t an, uint32_t aus) { impuls(an, aus); }
  void bits(uint64_t c, int n, uint32_t an, uint32_t null, uint32_t eins) {
    for (int b = n - 1; b >= 0; b--) impuls(an, (c >> b) & 1 ? eins : null);
  }

  // NEC/NECext/Samsung: 32 Bit LSB-first (Bit 0 zuerst), danach Stop-Puls.
  void necRahmen(uint32_t f, uint32_t kopfAn, uint32_t kopfAus) {
    traegerAn(38000);
    impuls(kopfAn, kopfAus);
    for (int b = 0; b < 32; b++) impuls(560, ((f >> b) & 1) ? 1690 : 560);
    impuls(560, 0);
    traegerAus();
  }
  // Sony SIRC 12 Bit LSB-first, 40 kHz, dreimal mit ~45 ms Rahmenabstand.
  void sonyRahmen(uint16_t v) {
    traegerAn(40000);
    for (int r = 0; r < 3; r++) {
      const uint32_t ab = micros();
      impuls(2400, 600);
      for (int b = 0; b < 12; b++) impuls(((v >> b) & 1) ? 1200 : 600, 600);
      while (micros() - ab < 45000) {}
    }
    traegerAus();
  }
  // Philips RC5: 14 Bit Manchester (889 us je Halbbit), 36 kHz. S1=S2=1, T=0.
  void rc5Rahmen(uint8_t addr, uint8_t cmd) {
    const uint16_t f = (3 << 12) | ((addr & 0x1F) << 6) | (cmd & 0x3F);
    traegerAn(36000);
    for (int b = 13; b >= 0; b--) {
      if ((f >> b) & 1) { ledcWrite(KANAL, 0);  delayMicroseconds(889); ledcWrite(KANAL, 85); delayMicroseconds(889); }
      else              { ledcWrite(KANAL, 85); delayMicroseconds(889); ledcWrite(KANAL, 0);  delayMicroseconds(889); }
    }
    traegerAus();
  }
};
