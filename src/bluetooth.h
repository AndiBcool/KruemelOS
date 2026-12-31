// =====================================================================
//  bluetooth.h - Bluetooth-LE, mehrere Funktionen:
//   * Suchen + Detailansicht + Verbinden & GATT auslesen
//   * Dauer-Scan mit Mitschnitt auf SD (Flag dauerLog, main schreibt)
//   * Eigenen Beacon (iBeacon) senden
//   * BLE-Tastatur (HID): tippt in den eigenen gekoppelten Rechner
//  Das Funkmodul ist nur an, solange die Seite offen ist.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>
#include "HIDTypes.h"
#include "HIDKeyboardTypes.h"
#include <vector>
#include <algorithm>

struct BtGeraet {
  String name, adresse;
  int dbm;
  NimBLEAddress addr;    // fuer das Verbinden (enthaelt auch den Adresstyp)
  String herst;          // Hersteller-Daten (Hex), falls vorhanden
};

// HID-Report-Beschreibung einer Standard-Tastatur (Report-ID 1).
static const uint8_t BT_REPORTMAP[] = {
  USAGE_PAGE(1),      0x01,        // Generic Desktop
  USAGE(1),           0x06,        // Keyboard
  COLLECTION(1),      0x01,        // Application
  REPORT_ID(1),       0x01,
  USAGE_PAGE(1),      0x07,        // Key Codes
  USAGE_MINIMUM(1),   0xE0,
  USAGE_MAXIMUM(1),   0xE7,
  LOGICAL_MINIMUM(1), 0x00,
  LOGICAL_MAXIMUM(1), 0x01,
  REPORT_SIZE(1),     0x01,
  REPORT_COUNT(1),    0x08,
  HIDINPUT(1),        0x02,        // Modifier-Bits
  REPORT_COUNT(1),    0x01,
  REPORT_SIZE(1),     0x08,
  HIDINPUT(1),        0x01,        // reserviert
  REPORT_COUNT(1),    0x06,
  REPORT_SIZE(1),     0x08,
  LOGICAL_MINIMUM(1), 0x00,
  LOGICAL_MAXIMUM(1), 0x65,
  USAGE_PAGE(1),      0x07,
  USAGE_MINIMUM(1),   0x00,
  USAGE_MAXIMUM(1),   0x65,
  HIDINPUT(1),        0x00,        // bis zu 6 Tasten
  END_COLLECTION(0),
  // Maus (Report-ID 2): 3 Tasten, X/Y relativ -127..127 (Standard-Bootmaus-Aufbau)
  0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x02, 0x09, 0x01, 0xA1, 0x00,
  0x05, 0x09, 0x19, 0x01, 0x29, 0x03, 0x15, 0x00, 0x25, 0x01, 0x95, 0x03, 0x75, 0x01, 0x81, 0x02,
  0x95, 0x01, 0x75, 0x05, 0x81, 0x03,
  0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x02, 0x81, 0x06,
  0xC0, 0xC0,
  // Medientasten (Report-ID 3): ein 16-Bit-Consumer-Code (HID Usage Page 0x0C)
  0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x03, 0x15, 0x00, 0x26, 0xFF, 0x03,
  0x19, 0x00, 0x2A, 0xFF, 0x03, 0x75, 0x10, 0x95, 0x01, 0x81, 0x00, 0xC0
};

class Bluetooth;
// Server-Rueckmeldungen: merkt sich, ob ein Rechner verbunden ist.
class BtServerCb : public NimBLEServerCallbacks {
public:
  bool *verbunden = nullptr;
  void onConnect(NimBLEServer *) override    { if (verbunden) *verbunden = true; }
  void onDisconnect(NimBLEServer *s) override { if (verbunden) *verbunden = false;
                                                NimBLEDevice::startAdvertising(); }
};

// Funde des laufenden Suchlaufs fuer die Anzeige. onResult() kommt aus dem Bluetooth-Task,
// darum feste Plaetze: erst fuellen, dann zahl erhoehen.
class BtSuchCb : public NimBLEAdvertisedDeviceCallbacks {
public:
  struct Fund { uint32_t kennung; int8_t dbm; char name[24]; };
  Fund fund[24];
  volatile int zahl = 0;             // alle Funde, gemerkt werden die ersten 24
  void onResult(NimBLEAdvertisedDevice *d) override {
    const int n = zahl;
    if (n < 24) {
      const std::string a = d->getAddress().toString();
      uint32_t h = 2166136261u;
      for (char c : a) h = (h ^ (uint8_t)c) * 16777619u;
      fund[n].kennung = h; fund[n].dbm = (int8_t)d->getRSSI();
      strlcpy(fund[n].name, d->haveName() ? d->getName().c_str() : "", sizeof fund[n].name);
    }
    zahl = n + 1;
  }
};

class Bluetooth {
public:
  BtSuchCb suche;
  std::vector<BtGeraet> liste;
  int wahl = 0;
  bool laeuft = false, details = false;
  String fehler;

  // GATT-Auslesen
  bool gattStart = false;
  bool zeigeGatt = false;
  std::vector<String> gatt;
  int gattOben = 0;
  String meldung;

  // Dauer-Scan + Log (main schreibt die Zeilen auf SD und startet neu)
  bool dauerLog = false;

  // ---- Tracker-Finder (Anti-Stalking) ---------------------------------
  struct Tracker { String art, adresse; int dbm; bool separiert; uint8_t sicher; uint32_t wann; };
  std::vector<Tracker> tracker;        // erkannte Tracker, bleiben bis 60 s ohne Signal
  int  trackerWahl = 0;
  bool trackerScan = false;            // true: Tracker-Modus (Dauerscan)
  uint8_t suchModus = 0;               // 0 = Tracker, 1 = Skimmer & Flipper
  // Jagd: einen Tracker ueber die Signalstaerke aufspueren.
  bool     jagd = false;
  String   jagdAdresse, jagdArt;
  int      jagdDbm = -127;
  uint32_t jagdWann = 0;               // zuletzt gesehen (fuer stabile Anzeige)

  // Beacon / Tastatur
  bool beaconAn = false;
  bool tasteAn = false;
  bool tasteVerbunden = false;

  // ---- Suchen ----------------------------------------------------------
  void starten() {
    if (laeuft) return;
    details = false; zeigeGatt = false;
    fehler = "";
    if (!sicherInit()) { fehler = T("Zu wenig RAM, WLAN trennen", "Not enough RAM, disconnect Wi-Fi"); return; }
    NimBLEScan *s = NimBLEDevice::getScan();
    s->clearResults();
    suche.zahl = 0;
    s->setAdvertisedDeviceCallbacks(&suche);
    s->setActiveScan(true);
    s->setInterval(100);
    s->setWindow(60);
    s->setMaxResults(ESP.getFreeHeap() < 30000 ? 30 : 60);
    laeuft = s->start(trackerScan ? 3 : dauerLog ? 4 : 6, fertig, false);
    if (!laeuft) fehler = T("Suche fehlgeschlagen", "Scan failed");
  }

  // Tracker-Modus starten/stoppen (nutzt denselben Scan).
  void trackerStart(uint8_t modus = 0) { suchModus = modus; trackerScan = true; jagd = false; tracker.clear(); trackerWahl = 0; fehler = ""; starten(); }
  void trackerStop()  { jagd = false; trackerScan = false; tracker.clear(); scanStop(); }

  void scanStop() {
    if (an) NimBLEDevice::getScan()->stop();
    laeuft = false; details = false; zeigeGatt = false; dauerLog = false;
  }

  bool takt() {
    if (!laeuft || NimBLEDevice::getScan()->isScanning()) return false;
    laeuft = false;
    liste.clear();
    if (!dauerLog && !trackerScan) wahl = 0;
    NimBLEScanResults r = NimBLEDevice::getScan()->getResults();
    for (int i = 0; i < r.getCount(); i++) {
      NimBLEAdvertisedDevice g = r.getDevice(i);
      const String adr = String(g.getAddress().toString().c_str());
      liste.push_back({ String(g.getName().c_str()), adr, g.getRSSI(), g.getAddress(), herstHex(g) });
      if (trackerScan) {
        bool sep = false; uint8_t sic = 2;
        const String art = suchModus ? skimmerFlipperArt(g, sep, sic) : trackerArt(g, sep, sic);
        if (art.length()) {
          trackerMerken(art, adr, g.getRSSI(), sep, sic);
          if (jagd && adr == jagdAdresse) { jagdDbm = g.getRSSI(); jagdWann = millis(); }
        }
      }
    }
    NimBLEDevice::getScan()->clearResults();
    // Tracker bleiben in der Liste; erst nach 60 s ohne neues Signal raus.
    if (trackerScan) {
      for (int i = (int)tracker.size() - 1; i >= 0; i--)
        if (millis() - tracker[i].wann > 60000) tracker.erase(tracker.begin() + i);
      std::sort(tracker.begin(), tracker.end(),
                [](const Tracker &a, const Tracker &b) { return a.dbm > b.dbm; });
    }
    std::sort(liste.begin(), liste.end(),
              [](const BtGeraet &a, const BtGeraet &b) { return a.dbm > b.dbm; });
    if (wahl >= (int)liste.size()) wahl = liste.empty() ? 0 : liste.size() - 1;
    if (trackerWahl >= (int)tracker.size()) trackerWahl = tracker.empty() ? 0 : tracker.size() - 1;
    return true;
  }

  // ---- Verbinden & GATT ------------------------------------------------
  void gattAuslesen() {
    zeigeGatt = true; gattOben = 0;
    gatt.clear(); meldung = "";
    if (liste.empty()) { gatt.push_back(T("Keine Auswahl.", "Nothing selected.")); return; }
    const BtGeraet g = liste[wahl];
    if (!sicherInit()) { gatt.push_back(T("Zu wenig RAM.", "Not enough RAM.")); return; }

    NimBLEClient *c = NimBLEDevice::createClient();
    c->setConnectTimeout(8);
    if (!c->connect(g.addr)) {
      NimBLEDevice::deleteClient(c);
      gatt.push_back(T("Verbindung fehlgeschlagen.", "Connection failed."));
      gatt.push_back(T("Geraet nicht verbindbar", "Device not connectable"));
      gatt.push_back(T("oder zu weit weg.", "or too far away."));
      return;
    }
    gatt.push_back(T("Verbunden: ", "Connected: ") + g.adresse);
    if (g.herst.length()) gatt.push_back(T("Hersteller: ", "Maker: ") + g.herst);
    gatt.push_back("");
    std::vector<NimBLERemoteService*> *svcs = c->getServices(true);
    if (!svcs || svcs->empty()) gatt.push_back(T("Keine Dienste gefunden.", "No services found."));
    else for (auto *s : *svcs) {
      gatt.push_back(T("Dienst ", "Service ") + String(s->getUUID().toString().c_str()));
      std::vector<NimBLERemoteCharacteristic*> *chs = s->getCharacteristics(true);
      if (chs) for (auto *ch : *chs) {
        String pr;
        if (ch->canRead())                              pr += "R";
        if (ch->canWrite() || ch->canWriteNoResponse()) pr += "W";
        if (ch->canNotify())                            pr += "N";
        if (ch->canIndicate())                          pr += "I";
        gatt.push_back(" " + String(ch->getUUID().toString().c_str()) + " [" + pr + "]");
        if (ch->canRead()) {
          NimBLEAttValue v = ch->readValue();
          if (v.length()) gatt.push_back("  = " + wertText(v.data(), v.length()));
        }
      }
    }
    c->disconnect();
    NimBLEDevice::deleteClient(c);
  }

  String gattText() const {
    String s;
    for (const String &z : gatt) { s += z; s += '\n'; }
    return s;
  }

  // ---- Beacon senden ---------------------------------------------------
  void beaconStart() {
    if (!sicherInit()) { fehler = T("Zu wenig RAM", "Not enough RAM"); return; }
    NimBLEDevice::getScan()->stop();
    NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
    adv->stop();
    // iBeacon (Apple, Hersteller 0x004C): 16-Byte-UUID + Major/Minor + TxPower
    uint8_t md[25] = {
      0x4C, 0x00, 0x02, 0x15,
      0xC0, 0xFF, 0xEE, 0x00, 0x11, 0x22, 0x33, 0x44,   // UUID (frei gewaehlt)
      0x55, 0x66, 0x77, 0x88, 0x99, 0xAA, 0xBB, 0xCC,
      0x00, 0x01,     // Major
      0x00, 0x01,     // Minor
      0xC5            // TxPower
    };
    NimBLEAdvertisementData d;
    d.setFlags(0x06);
    d.setName("Kruemel-ADV");
    d.setManufacturerData(std::string((char *)md, sizeof md));
    adv->setAdvertisementData(d);
    adv->setScanResponse(false);
    adv->start();
    beaconAn = true;
  }
  void beaconStop() {
    if (beaconAn) NimBLEDevice::getAdvertising()->stop();
    beaconAn = false;
  }

  // ---- BLE-Tastatur (HID) ---------------------------------------------
  void tasteStart() {
    if (!sicherInit()) { fehler = T("Zu wenig RAM", "Not enough RAM"); return; }
    NimBLEDevice::getScan()->stop();
    tasteVerbunden = false;
    NimBLEDevice::setSecurityAuth(true, false, true);  // Bonding, "just works"
    server = NimBLEDevice::createServer();
    cb.verbunden = &tasteVerbunden;
    server->setCallbacks(&cb);
    hid = new NimBLEHIDDevice(server);
    eingabe = hid->inputReport(1);
    maus    = hid->inputReport(2);
    medien  = hid->inputReport(3);
    hid->manufacturer("Cardputer");
    hid->pnp(0x02, 0xE502, 0xA111, 0x0210);
    hid->hidInfo(0x00, 0x01);
    hid->reportMap((uint8_t *)BT_REPORTMAP, sizeof BT_REPORTMAP);
    hid->startServices();
    hid->setBatteryLevel(100);
    NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
    adv->setAppearance(0x03C1);                 // Tastatur
    adv->addServiceUUID(hid->hidService()->getUUID());
    adv->setScanResponse(true);
    adv->start();
    tasteAn = true;
  }
  void tasteStop() {
    if (tasteAn) NimBLEDevice::getAdvertising()->stop();
    tasteAn = false; tasteVerbunden = false;
    // Server/HID bleiben bis beenden() stehen (deinit raeumt alles ab).
  }
  // Tippt den Text in den gekoppelten Rechner (US-Tastaturbelegung).
  void tippe(const String &text) {
    if (!tasteVerbunden || !eingabe) return;
    for (size_t i = 0; i < text.length(); i++) sendeZeichen((uint8_t)text[i]);
  }

  // ---- Fernbedienung (gleiche HID-Verbindung) ----------------------------
  // Einzelne Taste druecken + loslassen (HID-Usage, z.B. 0x4F = Pfeil rechts).
  void taste(uint8_t usage, uint8_t mod = 0) {
    if (!tasteVerbunden || !eingabe) return;
    uint8_t rep[8] = { mod, 0, usage, 0, 0, 0, 0, 0 };
    eingabe->setValue(rep, 8); eingabe->notify(); delay(8);
    uint8_t rel[8] = { 0 };
    eingabe->setValue(rel, 8); eingabe->notify(); delay(8);
  }
  // Medientaste (Consumer-Usage, z.B. 0xCD = Play/Pause).
  void medienTaste(uint16_t usage) {
    if (!tasteVerbunden || !medien) return;
    uint8_t r[2] = { (uint8_t)(usage & 0xFF), (uint8_t)(usage >> 8) };
    medien->setValue(r, 2); medien->notify(); delay(8);
    uint8_t z[2] = { 0, 0 };
    medien->setValue(z, 2); medien->notify(); delay(8);
  }
  // Maus relativ bewegen (ohne Tasten).
  void mausBewegen(int8_t dx, int8_t dy) {
    if (!tasteVerbunden || !maus) return;
    uint8_t r[3] = { 0, (uint8_t)dx, (uint8_t)dy };
    maus->setValue(r, 3); maus->notify(); delay(8);
  }

  // ---- Aufraeumen ------------------------------------------------------
  void beenden() {
    if (an) {
      NimBLEDevice::getScan()->stop();
      NimBLEDevice::getAdvertising()->stop();
      NimBLEDevice::deinit(true);
    }
    an = laeuft = details = zeigeGatt = gattStart = false;
    beaconAn = tasteAn = tasteVerbunden = false;
    trackerScan = jagd = false;
    tracker.clear(); tracker.shrink_to_fit();
    server = nullptr; hid = nullptr; eingabe = nullptr; maus = nullptr; medien = nullptr;
    liste.clear(); liste.shrink_to_fit();
    gatt.clear();  gatt.shrink_to_fit();
    wahl = gattOben = 0; meldung = "";
  }

  bool aktiv() const { return an; }

  // Nur das Funkteil abschalten, gefundene Geraete bleiben stehen (Zweitbildschirm).
  void funkAus() {
    if (!an) return;
    NimBLEDevice::getScan()->stop();
    NimBLEDevice::getAdvertising()->stop();
    NimBLEDevice::deinit(true);
    an = laeuft = beaconAn = tasteAn = tasteVerbunden = false;
    server = nullptr; hid = nullptr; eingabe = nullptr; maus = nullptr; medien = nullptr;
  }

private:
  static const uint32_t RAM_GUT = 90000, RAM_MIN = 80000;   // init() stuerzt ohne genug RAM ab
  bool an = false;
  NimBLEServer *server = nullptr;
  NimBLEHIDDevice *hid = nullptr;
  NimBLECharacteristic *eingabe = nullptr;
  NimBLECharacteristic *maus = nullptr, *medien = nullptr;
  BtServerCb cb;

  static void fertig(NimBLEScanResults) {}

  bool sicherInit() {
    if (an) return true;
    funkFrei(true);                   // Zweitbildschirm macht Pause, sein RAM wird hier gebraucht
    // Das WLAN gibt seinen Speicher erst nach und nach zurueck: kurz warten statt gleich abbrechen.
    for (int i = 0; i < 60 && ESP.getFreeHeap() < RAM_GUT; i++) delay(10);
    const uint32_t vorher = ESP.getFreeHeap();
    if (vorher < RAM_MIN) { Serial.printf("[BT] zu wenig RAM: %u\n", (unsigned)vorher); return false; }
    NimBLEDevice::init("Cardputer-ADV");
    Serial.printf("[BT] an, RAM frei vorher %u, jetzt %u\n", (unsigned)vorher, (unsigned)ESP.getFreeHeap());
    an = true;
    return true;
  }

  void sendeZeichen(uint8_t c) {
    uint8_t usage = 0, mod = 0;
    if (c == '\n')      usage = 0x28;   // Enter
    else if (c == '\t') usage = 0x2B;   // Tab
    else if (c >= 0x20 && (c - 0x20) < KEYMAP_SIZE) {
      usage = keymap[c - 0x20].usage;
      mod   = keymap[c - 0x20].modifier;
    } else return;
    uint8_t rep[8] = { mod, 0, usage, 0, 0, 0, 0, 0 };
    eingabe->setValue(rep, 8); eingabe->notify(); delay(8);
    uint8_t rel[8] = { 0 };
    eingabe->setValue(rel, 8); eingabe->notify(); delay(8);
  }

  // Haelt die Trackerliste aktuell: bekannten Eintrag auffrischen, sonst neu.
  void trackerMerken(const String &art, const String &adr, int dbm, bool sep, uint8_t sic) {
    for (Tracker &t : tracker)
      if (t.adresse == adr) { t.dbm = dbm; t.wann = millis(); t.art = art; t.separiert = sep; t.sicher = sic; return; }
    if (tracker.size() >= 20) tracker.erase(tracker.begin());
    tracker.push_back({ art, adr, dbm, sep, sic, millis() });
  }

  // Vergleicht eine (evtl. 128-Bit) UUID mit einer 16-Bit-UUID.
  static bool uuidIst(const NimBLEUUID &u, uint16_t v) {
    return NimBLEUUID(u).to128() == NimBLEUUID(v).to128();
  }

  // Erkennt bekannte Personen-Tracker an ihren BLE-Signaturen.
  // Code selbst geschrieben. Die Kennungen sind technische Fakten: Firmen-IDs
  // und 16-Bit-Dienst-UUIDs aus den "Assigned Numbers" der Bluetooth SIG
  // (Apple 0x004C, Tile, Samsung, Chipolo, Google, DULT 0xFCB2). Hinweisgeber
  // fuer die Auswahl: SquachWatch-CYD (skizzophrenic), docs/DETECTIONS.md.
  // Rueckgabe: Art ("" = kein Tracker). separiert = vom Besitzer getrennt (Stalking-Verdacht).
  static String trackerArt(NimBLEAdvertisedDevice &g, bool &separiert, uint8_t &sicher) {
    separiert = false; sicher = 2;                       // 2 = hoch, 1 = mittel
    if (g.haveManufacturerData()) {
      const std::string md = g.getManufacturerData();
      if (md.size() >= 3 && (uint8_t)md[0] == 0x4C && (uint8_t)md[1] == 0x00) {   // Apple
        const uint8_t typ = (uint8_t)md[2];
        if (typ == 0x12) { sicher = 2; return T("AirTag (beim Besitzer)", "AirTag (with owner)"); }
        if (typ == 0x1E) { separiert = true; sicher = 2; return T("AirTag (getrennt)", "AirTag (separated)"); }
        if (typ == 0x07) { sicher = 1; return "Apple Find My?"; }
      }
      if (md.size() >= 2 && (uint8_t)md[0] == 0xC3 && (uint8_t)md[1] == 0x08) {   // Chipolo 0x08C3
        sicher = 1; return "Chipolo";
      }
    }
    for (int i = 0; i < g.getServiceUUIDCount(); i++) {
      const NimBLEUUID u = g.getServiceUUID(i);
      if (uuidIst(u, 0xFEED) || uuidIst(u, 0xFEEC) || uuidIst(u, 0xFD84)) { sicher = 2; return "Tile"; }
      if (uuidIst(u, 0xFD5A))                                             { sicher = 2; return "Samsung SmartTag"; }
      if (uuidIst(u, 0xFE33) || uuidIst(u, 0xFE65))                       { sicher = 1; return "Chipolo"; }
      if (uuidIst(u, 0xFCB2))                                             { sicher = 1; return "Tracker (DULT)"; }
    }
    for (int i = 0; i < g.getServiceDataCount(); i++) {
      if (uuidIst(g.getServiceDataUUID(i), 0xFEAA)) {                     // Google Find My Device
        const std::string sd = g.getServiceData(i);
        if (!sd.empty() && (uint8_t)sd[0] == 0x40) { sicher = 1; return T("Google Find My (Besitzer)", "Google Find My (owner)"); }
        if (!sd.empty() && (uint8_t)sd[0] == 0x41) { separiert = true; sicher = 1; return T("Google Find My (weg)", "Google Find My (away)"); }
      }
    }
    return "";
  }

  // Erkennt Karten-Skimmer-Funkmodule und Flipper Zero an BLE-Werbung.
  // Code selbst geschrieben. Kennungen = technische Fakten (Modulnamen
  // billiger Funk-Seriell-Module, Flipper-BLE-Dienst-UUIDs); Hinweisgeber fuer
  // die Auswahl: kvxputer / Evil-M5Project. separiert = Skimmer-Verdacht (rot).
  static String skimmerFlipperArt(NimBLEAdvertisedDevice &g, bool &separiert, uint8_t &sicher) {
    separiert = false; sicher = 1;
    String n = String(g.getName().c_str());
    n.trim();
    // Flipper Zero: Name enthaelt "Flipper" oder Dienst-UUID 0x3080..0x3083.
    if (n.indexOf("Flipper") >= 0 || n.indexOf("flipper") >= 0) { sicher = 2; return "Flipper " + n.substring(0, 10); }
    for (int i = 0; i < g.getServiceUUIDCount(); i++)
      for (uint16_t id = 0x3080; id <= 0x3083; id++)
        if (uuidIst(g.getServiceUUID(i), id)) { sicher = 2; return "Flipper Zero"; }
    // Skimmer: typische billige Funk-Seriell-Module (Name exakt) bzw. Hersteller-Praefix.
    static const char *NAMEN[] = { "HC-03", "HC-05", "HC-06", "HC-08", "BT04-A", "BT05" };
    for (const char *b : NAMEN)
      if (n.equalsIgnoreCase(b)) { separiert = true; return String("Skimmer? ") + b; }
    String a = String(g.getAddress().toString().c_str());
    a.toLowerCase();
    static const char *MAC[] = { "00:11:22", "00:18:e4", "20:16:04" };
    for (const char *m : MAC)
      if (a.startsWith(m)) { separiert = true; return String("Skimmer? ") + m; }
    return "";
  }

  static String herstHex(NimBLEAdvertisedDevice &g) {
    if (!g.haveManufacturerData()) return "";
    std::string md = g.getManufacturerData();
    String h; char t[4];
    for (size_t i = 0; i < md.size() && i < 16; i++) {
      snprintf(t, sizeof t, "%02X", (uint8_t)md[i]); h += t;
    }
    return h;
  }
  static String wertText(const uint8_t *b, size_t n) {
    if (n > 24) n = 24;
    bool druck = n > 0;
    for (size_t i = 0; i < n; i++) if (b[i] < 32 || b[i] > 126) { druck = false; break; }
    if (druck) return String((const char *)b, n);
    String s; char t[4];
    for (size_t i = 0; i < n; i++) { snprintf(t, sizeof t, "%02X ", b[i]); s += t; }
    return s;
  }
};
