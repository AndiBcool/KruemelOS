// =====================================================================
//  wifitools.h - Netzwerk-Werkzeuge im eigenen WLAN:
//   * Netzwerk-Scan: welche Geraete sind im Netz? (Ping-Sweep /24)
//   * Port-Scan: welche Dienste hat ein Geraet offen? (TCP-Connect)
//  Nur passiv/lesend und nur fuers eigene Netz gedacht.
//  Ping ueber die ESP-IDF-Funktion (kurze Zeitueberschreitung), kein
//  externes Paket noetig.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include "ping/ping_sock.h"
#include "lwip/ip_addr.h"
#include <vector>

class WifiTools {
public:
  // --- Netzwerk-Scan ---
  std::vector<String> hosts;        // gefundene IP-Adressen
  bool scanLaeuft = false;
  int  scanPos = 0;                 // aktuell geprueftes letztes Oktett (1..254)
  IPAddress basis;                  // x.x.x.0 des eigenen Netzes
  String meldung;

  // --- Port-Scan ---
  String portZiel;
  std::vector<int> offen;
  bool portLaeuft = false;
  int  portIdx = 0;

  void netzScanStart() {
    hosts.clear(); meldung = "";
    if (WiFi.status() != WL_CONNECTED) { meldung = T("Nicht verbunden", "Not connected"); scanLaeuft = false; return; }
    IPAddress ip = WiFi.localIP();
    basis = IPAddress(ip[0], ip[1], ip[2], 0);
    scanPos = 1; scanLaeuft = true;
  }
  // Einen Host pro Aufruf pingen (haelt die Anzeige fluessig). true = fertig.
  bool netzScanSchritt() {
    if (!scanLaeuft) return true;
    IPAddress ziel(basis[0], basis[1], basis[2], scanPos);
    if (pingHost(ziel, 150)) hosts.push_back(ziel.toString());
    scanPos++;
    if (scanPos > 254) { scanLaeuft = false; return true; }
    return false;
  }
  void netzScanStop() { scanLaeuft = false; }

  void portScanStart(const String &ziel) {
    portZiel = ziel; offen.clear(); portIdx = 0; portLaeuft = true; meldung = "";
  }
  // Einen Port pro Aufruf testen. true = fertig.
  bool portScanSchritt() {
    if (!portLaeuft) return true;
    IPAddress ip; ip.fromString(portZiel);
    WiFiClient c;
    if (c.connect(ip, PORTE[portIdx], 300)) { offen.push_back(PORTE[portIdx]); c.stop(); }
    portIdx++;
    if (portIdx >= PORTE_N) { portLaeuft = false; return true; }
    return false;
  }
  void portScanStop() { portLaeuft = false; }

  static const int PORTE[];
  static const int PORTE_N;
  static const char *dienst(int port) {
    switch (port) {
      case 21:   return "FTP";       case 22:   return "SSH";    case 23:   return "Telnet";
      case 53:   return "DNS";       case 80:   return "HTTP";   case 139:  return "SMB";
      case 443:  return "HTTPS";     case 445:  return "SMB";    case 554:  return "RTSP";
      case 1883: return "MQTT";      case 3389: return "RDP";    case 5900: return "VNC";
      case 8080: return "HTTP-alt";  case 8443: return "HTTPS";  case 8883: return "MQTT-TLS";
      case 9100: return T("Drucker", "Printer");
      default:   return "";
    }
  }

private:
  static volatile bool s_antwort, s_fertig;
  static void cbSucc(esp_ping_handle_t, void *) { s_antwort = true; }
  static void cbEnd(esp_ping_handle_t, void *)  { s_fertig = true; }

  // Ein einzelner Ping mit kurzer Zeitueberschreitung. true = Antwort.
  static bool pingHost(IPAddress ip, uint32_t timeout_ms) {
    ip_addr_t ziel;
    IP_ADDR4(&ziel, ip[0], ip[1], ip[2], ip[3]);
    esp_ping_config_t cfg = ESP_PING_DEFAULT_CONFIG();
    cfg.target_addr  = ziel;
    cfg.count        = 1;
    cfg.timeout_ms   = timeout_ms;
    cfg.interval_ms  = 10;
    s_antwort = false; s_fertig = false;
    esp_ping_callbacks_t cbs = {};
    cbs.on_ping_success = cbSucc;
    cbs.on_ping_end     = cbEnd;
    cbs.cb_args         = nullptr;
    esp_ping_handle_t h;
    if (esp_ping_new_session(&cfg, &cbs, &h) != ESP_OK) return false;
    esp_ping_start(h);
    const uint32_t t0 = millis();
    while (!s_fertig && millis() - t0 < timeout_ms + 200) delay(5);
    esp_ping_stop(h);
    esp_ping_delete_session(h);
    return s_antwort;
  }
};

volatile bool WifiTools::s_antwort = false;
volatile bool WifiTools::s_fertig  = false;
const int WifiTools::PORTE[] = { 21, 22, 23, 53, 80, 139, 443, 445, 554,
                                 1883, 3389, 5900, 8080, 8443, 8883, 9100 };
const int WifiTools::PORTE_N = sizeof(WifiTools::PORTE) / sizeof(WifiTools::PORTE[0]);
