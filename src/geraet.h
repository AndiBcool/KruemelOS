// =====================================================================
//  geraet.h - Akku und SD-Karte
//  Pins aus tszarzynski/cardputer-adv. Auf die SD-Karte kommen nur GPS-Punkte und Notizen.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <vector>
#include <algorithm>

// --- Akku: G10, Spannungsteiler 2:1 -----------------------------------
inline int akkuMillivolt() {
  uint32_t summe = 0;
  for (int i = 0; i < 16; i++) summe += analogReadMilliVolts(10);
  return summe / 16 * 2;
}
// Nur eine Naeherung: 3,3 V = 0 %, 4,15 V = 100 %.
inline int akkuProzent() {
  return constrain((akkuMillivolt() - 3300) * 100 / 850, 0, 100);
}

// --- SD-Zugriffsschloss ----------------------------------------------
// Der MP3-Player liest die SD aus einem eigenen Task (Hintergrund-Wiedergabe),
// waehrend der Hauptablauf ebenfalls auf die SD schreibt (GPS-Track, BT-Log,
// Notizen). Beides auf demselben SPI-Bus darf nicht gleichzeitig laufen -
// darum ein rekursiver Mutex um jeden SD-Zugriff.
static SemaphoreHandle_t sdLock = nullptr;
inline void sdSchlossErzeugen() { if (!sdLock) sdLock = xSemaphoreCreateRecursiveMutex(); }
inline void sdNimm() { if (sdLock) xSemaphoreTakeRecursive(sdLock, portMAX_DELAY); }
inline void sdGib()  { if (sdLock) xSemaphoreGiveRecursive(sdLock); }

// --- SD-Karte ---------------------------------------------------------
struct SdEintrag { String name; bool ordner; };

class SdKarte {
public:
  std::vector<SdEintrag> liste;
  String pfad = "/";
  bool da = false, gekuerzt = false;
  bool behalten = false;              // true: nicht neu einhaengen (MP3-Datei bleibt offen)
  int wahl = 0;

  // Bei jedem Oeffnen neu anmelden, damit ein Kartenwechsel klappt. Waehrend
  // der MP3-Player eine Datei offen hat (behalten), NICHT neu einhaengen -
  // sonst reisst SD.end() den laufenden Titel ab.
  // Das Display belegt SPI3, darum hier SPI2 (FSPI).
  void oeffnen() {
    sdNimm();
    if (!(da && behalten)) {
      pinMode(5, INPUT_PULLUP);       // LoRa-Cap teilt die Leitungen: Funkchip abgewaehlt halten
      SD.end();
      bus.begin(40, 39, 14, 12);      // SCK, MISO, MOSI, CS
      // 4 MHz: die Leitungen teilt sich der LoRa-Cap (laengere Stummel,
      // mehr Kapazitaet -> schlechtere Signalqualitaet). Bei 20 MHz brach
      // der Upload ab, bei 10 MHz kippten einzelne Bytes und mit der Zeit
      // sogar das Dateisystem (Windows konnte die Karte danach nicht mehr
      // lesen). 4 MHz ist sehr konservativ und schreibt zuverlaessig;
      // fuer MP3 (~40 KB/s) und Uploads reicht das locker.
      da = SD.begin(12, bus, 4000000);
    }
    pfad = "/";
    lesen();
    sdGib();
  }
  void hinein() {
    if (liste.empty() || !liste[wahl].ordner) return;
    sdNimm();
    pfad += (pfad == "/" ? "" : "/") + liste[wahl].name;
    lesen();
    sdGib();
  }
  // Rueckgabe false: war schon ganz oben.
  bool zurueck() {
    if (pfad == "/") return false;
    sdNimm();
    const int i = pfad.lastIndexOf('/');
    pfad = i <= 0 ? String("/") : pfad.substring(0, i);
    lesen();
    sdGib();
    return true;
  }

  // Nur einhaengen, wenn noch nicht geschehen. Fuer Schreibzugriffe im Hintergrund
  // (Wardriving, GPS-Track): KEIN SD.end()/SD.begin() und kein Ordnerlesen bei
  // jeder Zeile - das war langsam und haette eine offene Datei abreissen koennen.
  void einhaengen() {
    if (da) return;
    sdNimm();
    pinMode(5, INPUT_PULLUP);
    SD.end();
    bus.begin(40, 39, 14, 12);
    da = SD.begin(12, bus, 4000000);
    sdGib();
  }

  // Haengt eine Zeile an eine Datei an (nur fuer gespeicherte GPS-Punkte).
  // Stellt sicher, dass ein Ordner existiert (fuer anhaengen() noetig).
  bool ordnerAnlegen(const char *p) {
    einhaengen();
    sdNimm();
    const bool ok = da && (SD.exists(p) || SD.mkdir(p));
    sdGib();
    return ok;
  }
  bool anhaengen(const char *datei, const String &zeile) {
    einhaengen();
    sdNimm();
    bool ok = false;
    if (da) {
      File f = SD.open(datei, FILE_APPEND);
      if (f) { ok = f.println(zeile) > 0; f.close(); }
      else if (!behalten) da = false;  // Karte weg? -> naechstes Mal neu einhaengen
    }
    sdGib();
    return ok;
  }
  // Liest den Anfang der gewaehlten Datei (hoechstens 4 KB).
  String textLesen() {
    sdNimm();
    File f = SD.open((pfad == "/" ? "/" : pfad + "/") + liste[wahl].name);
    String s;
    if (f) {
      s.reserve(4100);
      while (f.available() && s.length() < 4096) {
        const char c = f.read();
        if (c == 0) { sdGib(); return T("(Keine Textdatei)", "(Not a text file)"); }
        if (c != '\r') s += c;
      }
      if (f.available()) s += T("\n(gekuerzt)", "\n(shortened)");
      f.close();
    }
    sdGib();
    return s;
  }

  // Liest eine Datei nach vollem Pfad (hoechstens 4 KB). Leer, wenn es sie
  // nicht gibt. Fuer die BLE-Tastatur: /badble/start.txt.
  String leseDatei(const char *vollerPfad) {
    oeffnen();
    sdNimm();
    String s;
    if (da && SD.exists(vollerPfad)) {
      File f = SD.open(vollerPfad);
      if (f) {
        s.reserve(4100);
        while (f.available() && s.length() < 4096) {
          const char c = f.read();
          if (c != '\r') s += c;
        }
        f.close();
      }
    }
    sdGib();
    return s;
  }

  // Derselbe Bus wird auch vom LoRa-Cap benutzt.
  SPIClass &spi() { bus.begin(40, 39, 14, 12); return bus; }

  // Legt eine neue Datei mit beliebiger Endung an (fortlaufende Nummer).
  // Rueckgabe: voller Pfad, leer bei Fehler.
  String neuDatei(const char *ordner, const char *prefix, const char *endung, const String &text) {
    oeffnen();
    if (!da) return "";
    if (!SD.exists(ordner) && !SD.mkdir(ordner)) return "";
    for (int i = 1; i < 1000; i++) {
      char n[48];
      snprintf(n, sizeof n, "%s/%s_%03d.%s", ordner, prefix, i, endung);
      if (SD.exists(n)) continue;
      File f = SD.open(n, FILE_WRITE);
      if (!f) return "";
      const bool ok = f.print(text) == text.length();
      f.close();
      return ok ? String(n) : String("");
    }
    return "";
  }
  // Legt eine neue .txt-Datei an. Rueckgabe: voller Pfad, leer bei Fehler.
  String datei(const char *ordner, const char *prefix, const String &text) {
    return neuDatei(ordner, prefix, "txt", text);
  }
  // Legt eine neue Notiz an. Rueckgabe: Dateiname ohne Ordner, leer bei Fehler.
  String notiz(const String &text) {
    const String p = datei("/notizen", "notiz", text);
    return p.length() ? p.substring(9) : p;        // "/notizen/" = 9 Zeichen
  }

private:
  SPIClass bus{FSPI};
  static const size_t HOECHSTENS = 60;   // schont den RAM

  void lesen() {
    liste.clear();
    wahl = 0;
    gekuerzt = false;
    if (!da) return;
    File ordner = SD.open(pfad);
    if (!ordner || !ordner.isDirectory()) { da = false; return; }
    while (File f = ordner.openNextFile()) {
      if (liste.size() >= HOECHSTENS) { gekuerzt = true; break; }
      String n = f.name();
      n = n.substring(n.lastIndexOf('/') + 1);
      liste.push_back({ n, f.isDirectory() });
    }
    std::sort(liste.begin(), liste.end(), [](const SdEintrag &a, const SdEintrag &b) {
      if (a.ordner != b.ordner) return a.ordner;
      return strcasecmp(a.name.c_str(), b.name.c_str()) < 0;
    });
  }
};
