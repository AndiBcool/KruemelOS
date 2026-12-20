// =====================================================================
//  flipper.h - Flipper-Zero-Dateien von der SD abspielen
//   * .ir   (Infrarot-Fernbedienungen) -> ueber IRremoteESP8266
//   * .sub  (Sub-GHz, nur Protocol: RAW) -> Rohzeiten, vom Aufrufer an den
//            CC1101 weitergegeben.
//  Das Dateiformat stammt vom Flipper Zero; die riesigen freien Sammlungen
//  im Netz passen damit 1:1 auf die SD. Sende-Logik selbst geschrieben nach
//  der Flipper-Formatbeschreibung und der IRremoteESP8266-Dokumentation.
//  Nur fuer eigene/autorisierte Geraete. Rolling-Code geht nicht.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <SD.h>
#include <vector>
#include <algorithm>
#include <string.h>
#include <IRsend.h>
#include <IRutils.h>

class Flipper {
public:
  static const int IR_PIN = 44;          // IR-LED am Cardputer ADV (G44)

  // Datei-Browser mit Unterordnern (Ordner zuerst, dann passende Dateien).
  struct FEintrag { String name; bool ordner; };
  std::vector<FEintrag> eintraege;
  String basis, aktPfad, endung, meldung;

  // IR
  std::vector<String> irKnopf;           // Tastennamen der offenen .ir-Datei
  String irPfad;
  bool irAltTxt = false;                 // alte "gelernt_xxx.txt" (nur Rohzeiten, ohne name:)

  // Sub-GHz (nur RAW)
  uint32_t subFreqHz = 0;
  String   subProtokoll;
  std::vector<int32_t> subZeiten;        // signierte Rohzeiten (+ an / - aus)

  // --- Browser: im Basisordner starten (SD muss gemountet sein) -------
  void browserStart(const char *bas, const char *end) {
    basis = bas; aktPfad = bas; endung = end; listeAkt();
  }
  void listeAkt() {
    eintraege.clear();
    if (!SD.exists(aktPfad.c_str())) return;
    File d = SD.open(aktPfad.c_str());
    if (!d || !d.isDirectory()) return;
    while (File f = d.openNextFile()) {
      String n = f.name();
      n = n.substring(n.lastIndexOf('/') + 1);
      if (f.isDirectory())              eintraege.push_back({ n, true });
      else if (endungPasst(n)) eintraege.push_back({ n, false });
      f.close();
      if (eintraege.size() >= 300) break;
    }
    d.close();
    std::sort(eintraege.begin(), eintraege.end(), [](const FEintrag &a, const FEintrag &b) {
      if (a.ordner != b.ordner) return a.ordner;      // Ordner zuerst
      return strcasecmp(a.name.c_str(), b.name.c_str()) < 0;
    });
  }
  void hinein(int i) {
    if (i < 0 || i >= (int)eintraege.size() || !eintraege[i].ordner) return;
    aktPfad += "/" + eintraege[i].name; listeAkt();
  }
  // Eine Ebene hoch. Rueckgabe false: war schon im Basisordner (Browser schliessen).
  bool hoch() {
    if (aktPfad == basis) return false;
    const int s = aktPfad.lastIndexOf('/');
    aktPfad = (s > 0) ? aktPfad.substring(0, s) : basis;
    listeAkt();
    return true;
  }
  String pfadVon(int i) const { return aktPfad + "/" + eintraege[i].name; }

  // --- .ir oeffnen: nur die Tastennamen einsammeln -------------------
  bool irOeffnen(const String &pfad) {
    irPfad = pfad; irKnopf.clear(); irAltTxt = false;
    File f = SD.open(pfad);
    if (!f) return false;
    bool nurZahlen = true, etwas = false;
    while (f.available()) {
      String z = f.readStringUntil('\n'); z.trim();
      if (z.startsWith("name:")) { String n = z.substring(5); n.trim(); irKnopf.push_back(n); }
      for (size_t i = 0; i < z.length() && nurZahlen; i++)
        if (!isdigit((unsigned char)z[i]) && z[i] != ' ') nurZahlen = false;
      if (z.length()) etwas = true;
      if (irKnopf.size() >= 200) break;
    }
    f.close();
    // Frueher gelernte Codes lagen als .txt mit nackten Zeiten auf der SD.
    if (irKnopf.empty() && nurZahlen && etwas) { irAltTxt = true; irKnopf.push_back("Gelernt"); }
    return !irKnopf.empty();
  }

  // Eine gelernte Taste (Rohzeiten, Puls zuerst) in eine .ir-Datei schreiben.
  // Bloecke, deren Name in "weg" steht, werden ersetzt. Legt die Datei an,
  // falls es sie nicht gibt. Format = Flipper "IR signals file" (type: raw).
  bool irKnopfSpeichern(const String &pfad, const String &name,
                        const std::vector<String> &weg, const String &inhalt) {
    String aus = "Filetype: IR signals file\nVersion: 1\n";
    File f = SD.open(pfad);
    if (f) {
      if (f.size() > 48000) { f.close(); return false; }   // RAM schonen
      String block; bool imBlock = false, behalten = true;
      auto ablegen = [&]() { if (imBlock && behalten) aus += "#\n" + block; block = ""; };
      while (f.available()) {
        String z = f.readStringUntil('\n'); z.trim();
        if (!z.length() || z.startsWith("#") || z.startsWith("Filetype:") || z.startsWith("Version:")) continue;
        if (z.startsWith("name:")) {
          ablegen();
          String n = z.substring(5); n.trim();
          imBlock = true; behalten = true;
          for (const String &w : weg) if (n.equalsIgnoreCase(w)) behalten = false;
        }
        if (imBlock) block += z + "\n";
      }
      ablegen();
      f.close();
    }
    aus += "#\nname: " + name + "\n" + inhalt;
    SD.remove(pfad);
    File w = SD.open(pfad, FILE_WRITE);
    if (!w) return false;
    const bool ok = w.print(aus) == aus.length();
    w.close();
    return ok;
  }

  // Die idx-te Taste der offenen .ir-Datei senden. Rueckgabe: Meldung.
  String irSenden(int idx) {
    File f = SD.open(irPfad);
    if (!f) return T("Datei weg", "File missing");
    int treffer = -1; bool drin = false, fertig = false;
    String typ, protokoll, address, command, data; int freq = 38000;
    while (f.available() && !fertig) {
      String z = f.readStringUntil('\n'); z.trim();
      if (z.startsWith("name:")) {
        if (drin) { fertig = true; break; }       // naechster Block -> unseren beenden
        treffer++;
        drin = (treffer == idx);
        typ = protokoll = address = command = data = ""; freq = 38000;
      } else if (drin) {
        if      (z.startsWith("type:"))      { typ = z.substring(5); typ.trim(); }
        else if (z.startsWith("protocol:"))  { protokoll = z.substring(9); protokoll.trim(); }
        else if (z.startsWith("address:"))   { address = z.substring(8); address.trim(); }
        else if (z.startsWith("command:"))   { command = z.substring(8); command.trim(); }
        else if (z.startsWith("frequency:")) { freq = z.substring(10).toInt(); }
        else if (z.startsWith("data:"))      { data = z.substring(5); data.trim(); }
      }
    }
    f.close();
    if (irAltTxt) return irRaw(38000, altZahlen());
    if (treffer < idx && !drin) return T("Nicht gefunden", "Not found");
    return irAusgeben(typ, protokoll, address, command, data, freq);
  }

  // --- .sub (RAW) laden ----------------------------------------------
  // Rueckgabe: "" = ok, sonst Fehlertext.
  String subOeffnen(const String &pfad) {
    subFreqHz = 0; subProtokoll = ""; subZeiten.clear();
    File f = SD.open(pfad);
    if (!f) return T("Datei weg", "File missing");
    while (f.available()) {
      String z = f.readStringUntil('\n'); z.trim();
      if      (z.startsWith("Frequency:")) subFreqHz = (uint32_t)z.substring(10).toInt();
      else if (z.startsWith("Protocol:"))  { subProtokoll = z.substring(9); subProtokoll.trim(); }
      else if (z.startsWith("RAW_Data:"))  zahlen(z.substring(9));
      else if (z.startsWith("Data_RAW:"))  zahlen(z.substring(9));
    }
    f.close();
    if (subFreqHz == 0)                     return T("Keine Frequenz", "No frequency");
    if (!subProtokoll.equalsIgnoreCase("RAW")) return T("Nur RAW (", "RAW only (") + subProtokoll + ")";
    if (subZeiten.empty())                  return T("Keine RAW-Daten", "No RAW data");
    return "";
  }

private:
  // Alte .txt-Datei: alle Zahlen (Mikrosekunden) als eine Zeile.
  String altZahlen() {
    String d; File f = SD.open(irPfad);
    if (!f) return d;
    while (f.available() && d.length() < 6000) { const char c = f.read(); d += (c == '\n' || c == '\r') ? ' ' : c; }
    f.close();
    return d;
  }
  // "endung" darf mehrere Endungen enthalten, getrennt mit '|' (z.B. ".ir|.txt").
  bool endungPasst(const String &n) const {
    int a = 0;
    while (a <= (int)endung.length()) {
      int b = endung.indexOf('|', a); if (b < 0) b = endung.length();
      if (b > a && endetAuf(n, endung.substring(a, b).c_str())) return true;
      a = b + 1;
    }
    return false;
  }
  static bool endetAuf(const String &n, const char *endung) {
    const int le = strlen(endung);
    if ((int)n.length() < le) return false;
    return strcasecmp(n.c_str() + n.length() - le, endung) == 0;
  }
  // Zahlen aus einer RAW_Data-Zeile anhaengen (ohne grosse Zwischen-Strings).
  void zahlen(const String &s) {
    int i = 0, n = s.length();
    while (i < n && subZeiten.size() < 8000) {
      while (i < n && (s[i] == ' ' || s[i] == '\t')) i++;
      int start = i;
      while (i < n && s[i] != ' ' && s[i] != '\t') i++;
      if (i > start) { long v = s.substring(start, i).toInt(); if (v) subZeiten.push_back((int32_t)v); }
    }
  }

  // ---- IR senden -----------------------------------------------------
  // Eigene Umsetzung nach dem Flipper-Dateiformat (Felder "address"/"command"
  // = 4 Hex-Bytes, niedrigstes Byte zuerst) und den Sende-Funktionen von
  // IRremoteESP8266. Die Protokolle uebertragen ihre Bits LSB-zuerst; die
  // Bibliothek erwartet sie MSB-zuerst -> Bitfolge einmal umdrehen.
  String irAusgeben(const String &typ, const String &protokoll,
                    const String &address, const String &command, const String &data, int freq) {
    if (typ.equalsIgnoreCase("raw")) return irRaw(freq, data);
    const uint32_t a = leWert(address), c = leWert(command);
    IRsend tx(IR_PIN);
    tx.begin();
    bool ok = true;
    if (protokoll.equalsIgnoreCase("NEC")) {                 // a, ~a, c, ~c
      tx.sendNEC(lsbZuerst(wort16(a & 0xFF, ~a & 0xFF) | (uint32_t)wort16(c & 0xFF, ~c & 0xFF) << 16, 32), 32);
    } else if (protokoll.equalsIgnoreCase("NECext")) {       // 16 Bit Adresse, 16 Bit Befehl
      tx.sendNEC(lsbZuerst((a & 0xFFFF) | (c & 0xFFFF) << 16, 32), 32);
    } else if (protokoll.equalsIgnoreCase("Samsung32")) {    // a, a, c, ~c
      tx.sendSAMSUNG(lsbZuerst(wort16(a & 0xFF, a & 0xFF) | (uint32_t)wort16(c & 0xFF, ~c & 0xFF) << 16, 32), 32);
    } else if (protokoll.startsWith("SIRC") || protokoll.startsWith("sirc")) {
      // Sony: 7 Bit Befehl, danach 5 / 8 / 13 Bit Adresse
      const uint16_t bits = protokoll.endsWith("20") ? 20 : protokoll.endsWith("15") ? 15 : 12;
      const uint32_t wert = (c & 0x7F) | (a & ((1u << (bits - 7)) - 1)) << 7;
      tx.sendSony(lsbZuerst(wert, bits), bits);              // Standard: 2 Wiederholungen
    } else if (protokoll.equalsIgnoreCase("RC5") || protokoll.equalsIgnoreCase("RC5X")) {
      tx.sendRC5(tx.encodeRC5X(a & 0x1F, c & 0x7F), kRC5XBits);
    } else if (protokoll.equalsIgnoreCase("RC6")) {
      tx.sendRC6(tx.encodeRC6(a & 0xFF, c & 0xFF, kRC6Mode0Bits), kRC6Mode0Bits);
    } else {
      ok = false;
    }
    digitalWrite(IR_PIN, LOW);
    if (ok) return T("Gesendet", "Sent");
    return protokoll.length() ? (T("Protokoll ", "Protocol ") + protokoll + "?") : String(T("Unbekannt", "Unknown"));
  }

  // Rohdaten: abwechselnd Puls/Pause in Mikrosekunden.
  String irRaw(int freq, const String &data) {
    std::vector<uint16_t> zeiten;
    const char *p = data.c_str();
    while (*p && zeiten.size() < 2000) {
      char *e; const long v = strtol(p, &e, 10);
      if (e == p) { p++; continue; }
      if (v > 0) zeiten.push_back(v > 65535 ? 65535 : (uint16_t)v);
      p = e;
    }
    if (zeiten.empty()) return T("Keine Rohdaten", "No raw data");
    IRsend tx(IR_PIN);
    tx.begin();
    tx.sendRaw(zeiten.data(), zeiten.size(), (freq > 0 ? freq : 38000) / 1000);
    digitalWrite(IR_PIN, LOW);
    return T("Gesendet (raw)", "Sent (raw)");
  }

private:
  // "07 00 00 00" -> 0x00000007 (Bytes in Lese-Reihenfolge = niedrigstes zuerst)
  static uint32_t leWert(const String &s) {
    uint32_t wert = 0; int pos = 0;
    const char *p = s.c_str();
    while (*p && pos < 32) {
      char *e; const unsigned long b = strtoul(p, &e, 16);
      if (e == p) { p++; continue; }
      wert |= (uint32_t)(b & 0xFF) << pos;
      pos += 8; p = e;
    }
    return wert;
  }
  static uint16_t wort16(uint32_t lo, uint32_t hi) { return (uint16_t)((lo & 0xFF) | (hi & 0xFF) << 8); }
  static uint64_t lsbZuerst(uint64_t v, uint16_t bits) {
    uint64_t r = 0;
    for (uint16_t i = 0; i < bits; i++) { r = (r << 1) | (v & 1); v >>= 1; }
    return r;
  }
};
