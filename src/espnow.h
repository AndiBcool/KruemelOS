// =====================================================================
//  espnow.h - ESP-NOW-Scanner + Chat (Broadcast ODER Unicast an ein Ziel)
//  Sendet alle paar Sekunden ein Lebenszeichen ("ADVxx~") und Chat-Nachrichten
//  ("ADVxx: text"). Empfaengt die Pakete anderer Geraete und listet sie
//  (Name/MAC, Signal in dBm, Kanal, zuletzt). Man kann ein Ziel auswaehlen
//  (dann Unicast an dessen MAC) oder an alle senden (Broadcast).
//
//  Kanal-Logik wie beim Guinea-Buddy (firmware/.../funk.c), bewusst OHNE
//  Promiscuous-Modus (der stoert auf Core 2.0.17 den ESP-NOW-Empfang):
//   - Peers werden mit channel 0 (= aktueller Kanal) angelegt -> beim Kanal-
//     wechsel muss der Peer NICHT neu angelegt werden.
//   - Der Kanal eines Geraets ist einfach der Kanal, auf dem wir gerade waren,
//     als wir es gehoert haben (kein Promiscuous noetig). Dafuer kein RSSI.
//   - Auto-Suche: hoppt abwechselnd Kanal 1 <-> naechster (1,2,1,3,...), damit
//     sich zwei hoppende Geraete auf Kanal 1 treffen; pingt auf jedem Kanal.
//   - Callbacks laufen im WLAN-Task -> dort NUR leichtes Kopieren in einen
//     Ringpuffer (ein Schreiber/ein Leser); Auswertung in takt() im Hauptloop.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include <string.h>
#include <vector>
#include <algorithm>

// GBUD = Protokoll der Guinea-Buddys (firmware/guinea_buddy_demo/src/funk.c).
// Damit der Cardputer MIT den Buddys reden kann, senden/empfangen wir dieses
// Format. Zusaetzlich wird das alte ADV-Textformat ("Name: text") noch gelesen.
struct __attribute__((packed)) GbudKopf {
  char    magic[4];   // "GBUD"
  uint8_t version;    // 1
  uint8_t typ;        // 1=HALLO 2=EINLADUNG 3=KOMME 4=TEXT
  uint8_t ziel[6];    // Empfaenger-MAC (FF..FF = an alle)
  char    name[16];   // Absender-Name (die Buddys zeigen ihn an)
  uint8_t fell, fell2;
};
static const uint8_t GBUD_HALLO = 1, GBUD_TEXT = 4;

class EspNowFunk {
public:
  enum Ansicht : uint8_t { CHAT, GERAETE };
  static const int     HOECHSTENS = 60;     // Zeichen pro Nachricht
  static const uint8_t KANAL_STD  = 1;      // Standard-WLAN-Kanal

  struct Gefunden {
    uint8_t  mac[6];
    String   name;        // leer = fremdes/unbekanntes ESP-NOW-Geraet
    int      dbm;
    uint8_t  kanal;       // Kanal, auf dem wir es gehoert haben (0 = unbekannt)
    uint32_t wann;
    bool     unser;       // laeuft unsere Firmware (Protokoll erkannt)
    uint32_t pakete;
  };

  std::vector<String>   verlauf;    // Chat: eigene "> text", fremd "Name: text"
  std::vector<Gefunden> geraete;
  String  eingabe, meldung;
  Ansicht ansicht = CHAT;
  int     geraeteOben = 0, letzteDbm = 0;
  bool    an = false, jeEmpfangen = false;

  uint8_t kanal = KANAL_STD;        // aktiver Kanal (1..13)
  bool    rssiAn = false;           // Promiscuous/RSSI aktiv (nur waehrend der Suche)
  bool    scanAn = false;           // Kanal-Suche: hoppt 1..13, rastet bei Antwort ein
  bool    zielGesetzt = false;      // Unicast-Ziel gesetzt?
  uint8_t zielMac[6] = {0};
  String  zielName;
  String  meinName = "Krümel (CP)"; // so erscheinen wir bei den Buddys (CP = Cardputer)

  static String macKurz(const uint8_t *m) {
    char b[12];
    snprintf(b, sizeof b, "%02X:%02X:%02X", m[3], m[4], m[5]);
    return b;
  }

  bool starten() {
    meldung = ""; an = false; jeEmpfangen = false; scanAn = false;
    kopf = schwanz = 0; neueNachricht = false;
    zielBroadcast();

    funkFrei();                              // Zweitbildschirm gibt ESP-NOW ab
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    WiFi.setSleep(false);
    esp_wifi_set_promiscuous(false);         // KEIN Promiscuous (stoert ESP-NOW-Empfang)
    esp_wifi_set_channel(kanal, WIFI_SECOND_CHAN_NONE);

    if (esp_now_init() != ESP_OK) { meldung = T("ESP-NOW-Fehler", "ESP-NOW error"); WiFi.mode(WIFI_OFF); return false; }
    self = this;
    esp_now_register_recv_cb(recvStatisch);
    broadcastPeer();
    an = true;
    beaconAb = millis() - 10000;
    return true;
  }

  void beenden() {
    if (an) {
      esp_wifi_set_promiscuous(false);
      esp_now_unregister_recv_cb();
      esp_now_deinit();
      WiFi.mode(WIFI_OFF);
    }
    self = nullptr;
    an = false;
    ansicht = CHAT;
  }

  bool takt() {
    neueNachricht = false;
    while (schwanz != kopf) {
      RohPaket p = ring[schwanz];
      schwanz = (schwanz + 1) % RING;
      verarbeiten(p);
    }
    if (an) {
      if (scanAn) {                               // Kanal-Suche (wie Guinea-Buddy):
        if (millis() - scanAb >= 500) {           // abwechselnd Kanal 1 <-> naechster,
          scanAb = millis();                      // damit sich zwei hoppende Geraete auf 1 treffen
          if (kanal == 1) { kanal = scanNaechster; scanNaechster = scanNaechster % 13 + 1; if (scanNaechster == 1) scanNaechster = 2; }
          else            { kanal = 1; }
          esp_wifi_set_channel(kanal, WIFI_SECOND_CHAN_NONE);   // Peer hat channel 0 -> kein Neu-Anlegen
          scanPing();
        }
      } else {
        beacon();
      }
    }
    return neueNachricht;
  }

  void senden() {
    if (!an || !eingabe.length()) return;
    if (!sendeText(eingabe)) { meldung = T("Sendefehler", "Send error"); return; }
    merken("> " + eingabe);
    eingabe = "";
    meldung = zielGesetzt ? (T("An ", "To ") + zielName) : T("An alle", "To all");
  }

  // Kanal 1..13 setzen. Peers haben channel 0 (= aktueller Kanal), daher reicht
  // es, den Funk-Kanal zu wechseln - kein Neu-Anlegen noetig.
  void kanalSetzen(uint8_t k) {
    kanal = (uint8_t)constrain((int)k, 1, 13);
    if (!an) return;
    esp_wifi_set_channel(kanal, WIFI_SECOND_CHAN_NONE);
    meldung = T("Kanal ", "Channel ") + String(kanal);
  }
  void kanalWeiter(int d) { kanalSetzen((uint8_t)(((kanal - 1 + d + 13) % 13) + 1)); }

  // Kanal-Suche laeuft automatisch, solange die Geraeteliste offen ist
  // (wie beim Guinea-Buddy, ohne Promiscuous). Der Kanal pro Geraet ist einfach
  // der Kanal, auf dem wir gerade waren, als wir es gehoert haben. Eingerastet
  // wird erst beim Auswaehlen (zielWaehlen).
  void scanStart() { scanAn = true; scanNaechster = 2; scanAb = millis() - 1000; }
  void scanStop()  { scanAn = false; if (an) esp_wifi_set_channel(kanal, WIFI_SECOND_CHAN_NONE); }

  void zielBroadcast() { zielGesetzt = false; zielName = ""; }
  void zielWaehlen(const Gefunden &g) {
    scanAn = false;                                           // Suche beenden
    memcpy(zielMac, g.mac, 6);
    zielGesetzt = true;
    zielName = g.name.length() ? g.name : macKurz(g.mac);
    kanal = g.kanal ? g.kanal : kanal;                        // auf seinen Kanal
    if (an) esp_wifi_set_channel(kanal, WIFI_SECOND_CHAN_NONE);
    meldung = T("Chat mit ", "Chat with ") + zielName + " (K" + String(kanal) + ")";
  }

private:
  static const int RING   = 8;
  static const int ROH_MAX = 210;   // GBUD-Text kann ~198 Bytes sein
  struct RohPaket   { uint8_t mac[6]; int dbm; uint8_t kanal; uint16_t len; uint8_t data[ROH_MAX]; };

  static EspNowFunk *self;
  volatile int kopf = 0, schwanz = 0;
  RohPaket    ring[RING];
  bool        neueNachricht = false;
  uint32_t    beaconAb = 0;
  uint32_t    scanAb = 0;
  uint8_t     scanNaechster = 2;    // naechster zu testender Kanal (2..13), Kanal 1 = Treffpunkt

  // Peers mit channel 0 = "aktueller Kanal" (wie Guinea-Buddy). So muss der Peer
  // bei einem Kanalwechsel NICHT neu angelegt werden.
  void broadcastPeer() {
    const uint8_t bc[6] = { 0xFF,0xFF,0xFF,0xFF,0xFF,0xFF };
    if (esp_now_is_peer_exist(bc)) return;
    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, bc, 6);
    peer.channel = 0;
    peer.ifidx   = WIFI_IF_STA;
    peer.encrypt = false;
    esp_now_add_peer(&peer);
  }

  // --- Callback (WLAN-Task: nur leichtes Kopieren) ---
  static void recvStatisch(const uint8_t *mac, const uint8_t *data, int len) {
    if (self) self->einreihen(mac, data, len);
  }

  void einreihen(const uint8_t *mac, const uint8_t *data, int len) {
    const int nn = (kopf + 1) % RING;
    if (nn == schwanz) return;
    RohPaket &s = ring[kopf];
    memcpy(s.mac, mac, 6);
    s.len = (uint16_t)min(len, ROH_MAX - 1);
    memcpy(s.data, data, s.len);
    s.data[s.len] = 0;
    s.dbm = 0; s.kanal = kanal;               // Kanal = der, auf dem wir es gehoert haben
    kopf = nn;
  }

  void verarbeiten(const RohPaket &p) {
    jeEmpfangen = true;
    String nm;
    bool   freund = false;    // GBUD-Geraet (Buddy) oder unser ADV -> einrasten

    if (p.len >= (int)sizeof(GbudKopf) && !memcmp(p.data, "GBUD", 4) && p.data[4] == 1) {
      // --- GBUD (Guinea-Buddy / neuer ADV) ---
      const GbudKopf *k = (const GbudKopf *)p.data;
      char nbuf[17]; memcpy(nbuf, k->name, 16); nbuf[16] = 0;
      nm = nbuf; nm.trim();
      freund = true;
      if (k->typ == GBUD_TEXT) {
        uint8_t mymac[6]; WiFi.macAddress(mymac);
        const uint8_t bc[6] = { 0xFF,0xFF,0xFF,0xFF,0xFF,0xFF };
        const bool fuerUns = !memcmp(k->ziel, mymac, 6) || !memcmp(k->ziel, bc, 6);
        if (fuerUns && p.len > (int)sizeof(GbudKopf)) {
          String text = String((const char *)(p.data + sizeof(GbudKopf)));
          merken(nm + ": " + text);
          neueNachricht = true;
          meldung = T("Empfang (K", "Receiving (ch") + String(p.kanal) + ")";
        }
      }
      geraetMerken(p.mac, nm, 0, p.kanal, true);
    } else {
      // --- altes ADV-Textformat ("Name~" / "Name: text") ---
      String s;
      for (int i = 0; i < p.len && s.length() < 200; i++)
        s += (p.data[i] >= 32 && p.data[i] < 127) ? (char)p.data[i] : '?';
      const int t = s.indexOf('~');
      const int c = s.indexOf(':');
      bool unser = false;
      if (t >= 0) {
        nm = s.substring(0, t);
        unser = nm.startsWith("ADV");
      } else if (c > 0) {
        nm = s.substring(0, c);
        unser = nm.startsWith("ADV");
        String text = s.substring(c + 1); text.trim();
        merken(nm + ": " + text);
        neueNachricht = true;
        meldung = T("Empfang (K", "Receiving (ch") + String(p.kanal) + ")";
      }
      freund = unser;
      geraetMerken(p.mac, unser ? nm : String(""), 0, p.kanal, unser);
    }

    // Wie Guinea-Buddy: sobald wir einen Freund hoeren, HOEREN WIR AUF ZU HOPPEN
    // und bleiben auf dessen Kanal. Nur so sind beide Geraete dauerhaft synchron.
    if (scanAn && freund) {
      scanAn = false;
      if (p.kanal) { kanal = p.kanal; esp_wifi_set_channel(kanal, WIFI_SECOND_CHAN_NONE); }
      meldung = T("Verbunden (K", "Connected (ch") + String(kanal) + ")";
    }
  }

  void geraetMerken(const uint8_t *mac, const String &nm, int dbm, uint8_t kan, bool unser) {
    for (Gefunden &g : geraete)
      if (!memcmp(g.mac, mac, 6)) {
        g.dbm = dbm; g.wann = millis(); g.pakete++;
        if (kan) g.kanal = kan;
        if (nm.length()) { g.name = nm; g.unser = unser; }
        sortieren(); return;
      }
    if (geraete.size() >= 16) geraete.erase(geraete.begin());
    Gefunden g;
    memcpy(g.mac, mac, 6);
    g.name = nm; g.dbm = dbm; g.kanal = kan; g.wann = millis(); g.unser = unser; g.pakete = 1;
    geraete.push_back(g);
    sortieren();
  }
  void sortieren() {
    // Stabil, damit die Auswahl beim Scannen nicht springt: eigene Firmware oben,
    // Reihenfolge sonst wie gefunden.
    std::stable_sort(geraete.begin(), geraete.end(),
                     [](const Gefunden &a, const Gefunden &b) { return a.unser && !b.unser; });
  }

  void merken(const String &s) {
    if (verlauf.size() >= 20) verlauf.erase(verlauf.begin());
    verlauf.push_back(s);
  }

  void beacon() {
    if (millis() - beaconAb < 5000) return;
    sendeHallo();
    beaconAb = millis();
  }

  // Beim Kanal-Suchen auf JEDEM Kanal sofort ein HALLO senden (umgeht 5-s-Drossel).
  void scanPing() { sendeHallo(); }

  // --- GBUD senden (immer Radio-Broadcast; Adressierung ueber das ziel-Feld,
  //     genau wie funk.c beim Guinea-Buddy) ---
  bool sendeHallo() {
    GbudKopf k = {};
    memcpy(k.magic, "GBUD", 4);
    k.version = 1; k.typ = GBUD_HALLO;              // ziel bleibt 0 -> an alle
    strncpy(k.name, meinName.c_str(), sizeof k.name - 1);
    const uint8_t bc[6] = { 0xFF,0xFF,0xFF,0xFF,0xFF,0xFF };
    return esp_now_send(bc, (const uint8_t *)&k, sizeof k) == ESP_OK;
  }
  bool sendeText(const String &txt) {
    uint8_t buf[sizeof(GbudKopf) + 180];
    GbudKopf *k = (GbudKopf *)buf;
    memset(buf, 0, sizeof(GbudKopf));
    memcpy(k->magic, "GBUD", 4);
    k->version = 1; k->typ = GBUD_TEXT;
    if (zielGesetzt) memcpy(k->ziel, zielMac, 6);
    else             memset(k->ziel, 0xFF, 6);      // an alle
    strncpy(k->name, meinName.c_str(), sizeof k->name - 1);
    int tl = txt.length(); if (tl > 168) tl = 168;
    memcpy(buf + sizeof(GbudKopf), txt.c_str(), tl);
    buf[sizeof(GbudKopf) + tl] = 0;
    const uint8_t bc[6] = { 0xFF,0xFF,0xFF,0xFF,0xFF,0xFF };
    return esp_now_send(bc, buf, sizeof(GbudKopf) + tl + 1) == ESP_OK;
  }
};

EspNowFunk *EspNowFunk::self = nullptr;
