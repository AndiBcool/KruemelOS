// =====================================================================
//  wlan.h - WLAN suchen und verbinden
//  Kennwoerter liegen unverschluesselt im Geraet (so vom Nutzer gewaehlt)
//  und werden nie ueber Serial ausgegeben.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <Preferences.h>
#include <time.h>
#include <vector>
#include <algorithm>

static const char *const ZEITZONE = "CET-1CEST,M3.5.0,M10.5.0/3";   // Deutschland

struct Netz { String name, bssid; int dbm; uint8_t kanal; wifi_auth_mode_t schutz; };

class WlanSuche {
public:
  enum Ansicht : uint8_t { LISTE, DETAILS, KENNWORT };
  std::vector<Netz> liste;
  int wahl = 0, neue = 0;            // neue = in dieser Suche erstmals gesehen
  bool laeuft = false, fehler = false, verbindet = false, zeigen = false;
  Ansicht ansicht = LISTE;
  String diagnose, kennwort, meldung;

  void beginnen() {
    sp.begin("wlan", false);
    WiFi.persistent(false);
    WiFi.onEvent([this](WiFiEvent_t, WiFiEventInfo_t i) {
      grund = i.wifi_sta_disconnected.reason;
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  }

  // Beim Einschalten: staerkstes gespeichertes Netz in Reichweite verbinden.
  // NICHT blockierend: startet nur den Suchlauf asynchron. Das Auswerten +
  // Verbinden erledigt autoTakt() in der Hauptschleife, damit das Menue sofort
  // reagiert (und der Kruemel waehrenddessen laufen kann).
  void autoVerbindenStart() {
    funkFrei();
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);   // Modem-Stromsparen AUS: dessen periodisches Aufwachen
                            // laesst sonst die MP3-Wiedergabe in Abstaenden springen.
    WiFi.disconnect();
    WiFi.scanNetworks(true /* async */);   // laeuft im Hintergrund
    autoScan = true;
  }

  // Im Loop aufrufen. Wertet den Hintergrund-Scan aus und startet dann den
  // Verbindungsaufbau (der selbst ueber verbunden()/takt() im Hintergrund laeuft).
  void autoTakt() {
    if (!autoScan) return;
    const int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return;        // laeuft noch
    autoScan = false;
    if (n < 0) { WiFi.mode(WIFI_OFF); return; } // Scan fehlgeschlagen

    int bestDbm = -999, platz = -1;
    String name; wifi_auth_mode_t schutz = WIFI_AUTH_WPA2_PSK;
    for (int i = 0; i < n; i++) {
      const int p = gespeichert(WiFi.SSID(i));
      if (p >= 0 && (int)WiFi.RSSI(i) > bestDbm) {
        bestDbm = WiFi.RSSI(i); platz = p;
        name = WiFi.SSID(i); schutz = WiFi.encryptionType(i);
      }
    }
    WiFi.scanDelete();
    if (platz < 0) { WiFi.mode(WIFI_OFF); return; }   // nichts Bekanntes in der Naehe
    zielName = name;
    zielKennwort = sp.getString(("p" + String(platz)).c_str(), "");
    meldung = T("Verbinde ...", "Connecting ...");
    grund = 0;
    gewollt = verbindet = true;
    startAb = millis();
    WiFi.setMinSecurity(schutz == WIFI_AUTH_WPA_PSK ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_WPA2_PSK);
    if (zielKennwort.length()) WiFi.begin(zielName.c_str(), zielKennwort.c_str());
    else WiFi.begin(zielName.c_str());
  }

  // sucht oder verbindet gerade: das Funkteil wechselt die Kanaele
  bool beschaeftigt() const { return laeuft || verbindet || autoScan; }
  bool verbunden() const { return gewollt && WiFi.status() == WL_CONNECTED; }
  bool verbundenMit(const Netz &n) const { return verbunden() && WiFi.SSID() == n.name; }

  void starten() {
    if (laeuft || verbindet) return;
    ansicht = LISTE;
    laeuft = true;
    startAb = millis();
  }

  // Rueckgabe true: fertig, neu zeichnen. Gesucht wird Kanal fuer Kanal im Hintergrund,
  // damit die Anzeige weiterlaeuft und Funde sofort erscheinen (gefunden()).
  bool takt() {
    if (verbindet) return verbindenTakt();
    if (!laeuft || autoScan || millis() - startAb < 60) return false;
    if (!kanal) { zweiterVersuch = false; suchlaufVorbereiten(); kanalSuchen(1); return false; }
    const int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return false;
    if (n >= 0) klappt = true;
    for (int i = 0; i < n; i++) aufnehmen(i);
    WiFi.scanDelete();
    if (kanal < 13) { kanalSuchen(kanal + 1); return false; }
    if (roh.empty() && !gewollt && !zweiterVersuch) {   // zweiter Versuch mit frisch gestartetem Funk
      zweiterVersuch = true;
      WiFi.mode(WIFI_OFF);
      delay(200);
      suchlaufVorbereiten();
      kanalSuchen(1);
      return false;
    }
    kanal = 0;
    laeuft = false;
    fehler = !klappt;
    diagnose = String(T("Funk ", "Radio ")) + (funkAn ? "ok" : T("FEHLER", "ERROR")) + "  Code " + (klappt ? (int)roh.size() : -2) + "  E" + landFehler +
               "  " + (int)(ESP.getFreeHeap() / 1024) + "/" + (int)(ESP.getMaxAllocHeap() / 1024) + " KB";
    Serial.println("[WLAN] " + diagnose);
    neue = 0;
    for (const Netz &r : roh) merken(r.bssid);
    wahl = 0;
    liste.swap(roh);
    roh.clear(); roh.shrink_to_fit();
    std::sort(liste.begin(), liste.end(),
              [](const Netz &a, const Netz &b) { return a.dbm > b.dbm; });
    if (liste.size() > 60) liste.resize(60);
    return true;
  }

  // Bisherige Funde des laufenden Suchlaufs.
  const std::vector<Netz> &gefunden() const { return roh; }

  // Seite verlassen. Eine bestehende Verbindung bleibt erhalten.
  void beenden() {
    if (laeuft && kanal) {                     // Suchlauf abbrechen und sein Ende abwarten
      esp_wifi_scan_stop();
      for (int i = 0; i < 30 && WiFi.scanComplete() == WIFI_SCAN_RUNNING; i++) delay(10);
    }
    kanal = 0;
    roh.clear(); roh.shrink_to_fit();
    laeuft = false;
    ansicht = LISTE;
    kennwort = "";
    WiFi.scanDelete();
    if (!gewollt) { funkFrei(); WiFi.mode(WIFI_OFF); }
    liste.clear();
    liste.shrink_to_fit();
    wahl = 0;
  }

  // Taste V in den Details.
  void verbindenWollen() {
    const Netz &n = liste[wahl];
    meldung = "";
    if (!n.name.length()) { meldung = T("Name ist versteckt", "Name is hidden"); return; }
    if (n.schutz == WIFI_AUTH_WPA2_ENTERPRISE || n.schutz == WIFI_AUTH_WEP) {
      meldung = T("Geht hier nicht", "Not possible here"); return;
    }
    if (n.schutz == WIFI_AUTH_OPEN) { verbinden(""); return; }
    const int platz = gespeichert(n.name);
    if (platz >= 0 && fehlerBei != n.name) {
      verbinden(sp.getString(("p" + String(platz)).c_str(), ""));
      return;
    }
    kennwort = "";
    zeigen = false;
    ansicht = KENNWORT;
  }

  void kennwortFertig() {
    if (kennwort.length() < 8) { meldung = T("Mindestens 8 Zeichen", "At least 8 characters"); return; }
    verbinden(kennwort);
  }

  void trennen() {
    gewollt = verbindet = false;
    WiFi.disconnect();
    meldung = T("Getrennt", "Disconnected");
  }

  bool istGespeichert(const String &name) { return name.length() && gespeichert(name) >= 0; }
  // Gespeichertes Kennwort (fuer den WLAN-Aufkleber). Leer: nichts gespeichert.
  String kennwortVon(const String &name) {
    const int p = name.length() ? gespeichert(name) : -1;
    return p < 0 ? String("") : sp.getString(("p" + String(p)).c_str(), "");
  }
  void vergessen(const String &name) {
    const int p = gespeichert(name);
    if (p < 0) { meldung = T("Nichts gespeichert", "Nothing saved"); return; }
    sp.remove(("s" + String(p)).c_str());
    sp.remove(("p" + String(p)).c_str());
    meldung = T("Kennwort vergessen", "Password forgotten");
  }

  static const char *schutzName(wifi_auth_mode_t s) {
    switch (s) {
      case WIFI_AUTH_OPEN:            return T("Offen", "Open");
      case WIFI_AUTH_WEP:             return T("WEP (unsicher)", "WEP (insecure)");
      case WIFI_AUTH_WPA_PSK:         return T("WPA (alt)", "WPA (old)");
      case WIFI_AUTH_WPA2_PSK:        return "WPA2";
      case WIFI_AUTH_WPA_WPA2_PSK:    return "WPA/WPA2";
      case WIFI_AUTH_WPA2_ENTERPRISE: return T("WPA2 Firma", "WPA2 Enterprise");
      case WIFI_AUTH_WPA3_PSK:        return "WPA3";
      case WIFI_AUTH_WPA2_WPA3_PSK:   return "WPA2/WPA3";
      default:                        return T("Unbekannt", "Unknown");
    }
  }

private:
  static const int PLAETZE = 5;
  Preferences sp;
  uint32_t startAb = 0;
  bool gewollt = false;              // Nutzer moechte verbunden sein
  uint8_t kanal = 0;                 // Suchlauf: gerade abgefragter Kanal, 0 = ruht
  bool klappt = false, zweiterVersuch = false, funkAn = true;
  int landFehler = 0;
  std::vector<Netz> roh;             // Funde des laufenden Suchlaufs
  bool autoScan = false;             // Hintergrund-Suchlauf beim Start laeuft
  String zielName, zielKennwort, fehlerBei;
  volatile int grund = 0;

  int gespeichert(const String &name) {
    for (int i = 0; i < PLAETZE; i++) {
      const String k = "s" + String(i);
      if (sp.isKey(k.c_str()) && sp.getString(k.c_str(), "") == name) return i;
    }
    return -1;
  }

  void speichern() {
    int platz = gespeichert(zielName);
    for (int i = 0; platz < 0 && i < PLAETZE; i++)
      if (!sp.isKey(("s" + String(i)).c_str())) platz = i;
    if (platz < 0) {                 // alles voll: reihum ueberschreiben
      platz = sp.getInt("naechster", 0) % PLAETZE;
      sp.putInt("naechster", platz + 1);
    }
    sp.putString(("s" + String(platz)).c_str(), zielName);
    sp.putString(("p" + String(platz)).c_str(), zielKennwort);
  }

  void verbinden(const String &pw) {
    const Netz &n = liste[wahl];
    zielName = n.name;
    zielKennwort = pw;
    kennwort = "";
    ansicht = DETAILS;
    meldung = T("Verbinde ...", "Connecting ...");
    grund = 0;
    gewollt = verbindet = true;
    startAb = millis();
    funkFrei();
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);   // Modem-Stromsparen AUS: dessen periodisches Aufwachen
                            // laesst sonst die MP3-Wiedergabe in Abstaenden springen.
    WiFi.disconnect();
    delay(100);
    WiFi.setMinSecurity(n.schutz == WIFI_AUTH_WPA_PSK ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_WPA2_PSK);
    // Nicht pw nehmen: das kann auf das oben geleerte "kennwort" zeigen.
    if (zielKennwort.length()) WiFi.begin(zielName.c_str(), zielKennwort.c_str());
    else WiFi.begin(zielName.c_str());
  }

  bool verbindenTakt() {
    if (WiFi.status() == WL_CONNECTED) {
      verbindet = false;
      fehlerBei = "";
      if (zielKennwort.length()) speichern();
      zielKennwort = "";
      meldung = "IP " + WiFi.localIP().toString();
      configTzTime(ZEITZONE, "de.pool.ntp.org", "pool.ntp.org");
      return true;
    }
    if (millis() - startAb < 20000) return false;
    verbindet = gewollt = false;
    zielKennwort = "";
    fehlerBei = zielName;            // V fragt danach wieder nach dem Kennwort
    const int g = grund;
    WiFi.disconnect();
    if (g == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || g == WIFI_REASON_AUTH_FAIL ||
        g == WIFI_REASON_HANDSHAKE_TIMEOUT || g == WIFI_REASON_AUTH_EXPIRE)
      meldung = T("Kennwort falsch? (", "Wrong password? (") + String(g) + ")";
    else if (g == WIFI_REASON_NO_AP_FOUND) meldung = T("Netz nicht gefunden", "Network not found");
    else meldung = T("Fehler ", "Error ") + String(g);
    return true;
  }

  // Ablauf wie im Espressif-Beispiel WiFiScan: STA, trennen, 100 ms, suchen.
  void suchlaufVorbereiten() {
    funkAn = true; landFehler = 0; klappt = false;
    roh.clear();
    funkFrei();
    if (gewollt) return;             // eine Verbindung nicht kappen
    funkAn = WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    delay(100);
    wifi_country_t land = {};        // Deutschland: Kanal 1 bis 13
    memcpy(land.cc, "DE", 3);
    land.schan = 1;
    land.nchan = 13;
    land.policy = WIFI_COUNTRY_POLICY_MANUAL;
    landFehler = (int)esp_wifi_set_country(&land);
  }
  void kanalSuchen(uint8_t k) { kanal = k; WiFi.scanNetworks(true, false, false, 300, k); }
  // Ein Netz taucht oft auch auf den Nachbarkanaelen auf: nur einmal, mit dem besten Wert.
  void aufnehmen(int i) {
    const String id = WiFi.BSSIDstr(i);
    for (Netz &r : roh) if (r.bssid == id) { r.dbm = max(r.dbm, (int)WiFi.RSSI(i)); return; }
    if (roh.size() < 100) roh.push_back({ WiFi.SSID(i), id, (int)WiFi.RSSI(i), (uint8_t)WiFi.channel(i), WiFi.encryptionType(i) });
  }

  std::vector<uint32_t> bekannt;     // Pruefsummen gesehener Sender, bis zum Ausschalten
public:
  static uint32_t kennung(const String &bssid) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < bssid.length(); i++) h = (h ^ (uint8_t)bssid[i]) * 16777619u;
    return h;
  }
private:
  void merken(const String &bssid) {
    if (bekannt.size() >= 300) return;
    const uint32_t h = kennung(bssid);
    if (std::find(bekannt.begin(), bekannt.end(), h) != bekannt.end()) return;
    bekannt.push_back(h);
    neue++;
  }
};
