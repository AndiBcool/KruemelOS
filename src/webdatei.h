// =====================================================================
//  webdatei.h - Datei-Browser per Web-GUI (SD <-> PC/Handy)
//  Zwei Betriebsarten, im Menue umschaltbar:
//    - Netzwerk: laeuft ueber die bestehende WLAN-Verbindung (zuhause)
//    - Hotspot:  das Geraet macht ein eigenes, passwortgeschuetztes WLAN
//                auf (unterwegs) - nur wer das Passwort kennt, kommt dran.
//  In BEIDEN Arten fragt der Browser nach Login (Benutzer "cardputer" +
//  Geraete-Passwort). Das Passwort wird einmal zufaellig erzeugt, im NVS
//  gespeichert und auf dem Display angezeigt (gilt auch fuers Hotspot-WLAN).
//  Laeuft NUR, solange eingeschaltet (Menue). Sonst ist der Server tot.
//  SD-Zugriffe laufen ueber sdNimm()/sdGib() (geteilt mit dem MP3-Task).
// =====================================================================
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <SD.h>
#include <Preferences.h>
#include <esp_random.h>
#include "geraet.h"

class WebDatei {
public:
  enum Modus : uint8_t { AUS, NETZWERK, HOTSPOT };
  Modus modus = AUS;
  bool  laeuft = false;
  String adresse;                       // z.B. "192.168.4.1"
  String meldung;
  const char *apName = "Cardputer-ADV";
  const char *webBenutzer = "cardputer";
  String apPass;                        // je Geraet zufaellig, 8 Zeichen (NVS "webpw")

  void passwortLaden() {
    if (apPass.length() >= 8) return;
    Preferences p;
    p.begin("adv", false);
    apPass = p.getString("webpw", "");
    if (apPass.length() < 8) {          // ohne leicht verwechselbare Zeichen (0/O, 1/l/I)
      static const char Z[] = "abcdefghjkmnpqrstuvwxyz23456789";
      apPass = "";
      for (int i = 0; i < 8; i++) apPass += Z[esp_random() % (sizeof(Z) - 1)];
      p.putString("webpw", apPass);
    }
    p.end();
  }

  // Netzwerk-Modus: setzt voraus, dass WLAN (STA) schon verbunden ist.
  bool starteNetzwerk(const IPAddress &ip) {
    if (laeuft) stoppen();
    passwortLaden();
    adresse = ip.toString();
    routen();
    server.begin();
    modus = NETZWERK; laeuft = true;
    meldung = "http://" + adresse + "/";
    return true;
  }

  // Hotspot-Modus: eigenes WLAN aufmachen (unterbricht eine STA-Verbindung).
  bool starteHotspot() {
    if (laeuft) stoppen();
    passwortLaden();
    funkFrei();
    WiFi.mode(WIFI_AP);
    if (!WiFi.softAP(apName, apPass.c_str())) { meldung = T("Hotspot-Fehler", "Hotspot error"); return false; }
    adresse = WiFi.softAPIP().toString();
    routen();
    server.begin();
    modus = HOTSPOT; laeuft = true;
    meldung = "http://" + adresse + "/";
    return true;
  }

  void stoppen() {
    if (!laeuft) return;
    server.stop();
    if (modus == HOTSPOT) { WiFi.softAPdisconnect(true); WiFi.mode(WIFI_STA); }
    laeuft = false; modus = AUS;
    meldung = T("Aus", "Off");
  }

  void takt() { if (laeuft) server.handleClient(); }

private:
  WebServer server{80};
  File upDatei;
  String upOrdner;
  uint32_t upGeschrieben = 0;
  String   upPfad;               // voller Pfad der laufenden Upload-Datei (fuer Wiederherstellung)
  bool     upFehler = false;
  uint32_t crcEmpf = 0;          // Pruefsumme der EMPFANGENEN Bytes (Kontrolle gegen das Gespeicherte)

  // Kleine CRC32 (nibble-weise). Laufendes Register, nicht zwischen Aufrufen
  // invertiert - zum Vergleich empfangen vs. gespeichert reicht das Rohregister.
  static uint32_t crc32_step(uint32_t reg, const uint8_t *d, size_t n) {
    static const uint32_t t[16] = {
      0x00000000,0x1DB71064,0x3B6E20C8,0x26D930AC,0x76DC4190,0x6B6B51F4,0x4DB26158,0x5005713C,
      0xEDB88320,0xF00F9344,0xD6D6A3E8,0xCB61B38C,0x9B64C2B0,0x86D3D2D4,0xA00AE278,0xBDBDF21C };
    for (size_t i = 0; i < n; i++) {
      reg ^= d[i];
      reg = (reg >> 4) ^ t[reg & 0x0F];
      reg = (reg >> 4) ^ t[reg & 0x0F];
    }
    return reg;
  }

  // --- Hilfen -------------------------------------------------------
  static String enc(const String &s) {   // minimal fuer URLs
    String o;
    for (size_t i = 0; i < s.length(); i++) {
      const char c = s[i];
      if (c == ' ') o += "%20";
      else if (c == '#') o += "%23";
      else if (c == '%') o += "%25";
      else if (c == '?') o += "%3F";
      else if (c == '&') o += "%26";
      else if (c == '+') o += "%2B";
      else o += c;
    }
    return o;
  }
  static String htm(const String &s) {    // HTML entschaerfen
    String o;
    for (size_t i = 0; i < s.length(); i++) {
      const char c = s[i];
      if (c == '<') o += "&lt;";
      else if (c == '>') o += "&gt;";
      else if (c == '&') o += "&amp;";
      else if (c == '"') o += "&quot;";
      else o += c;
    }
    return o;
  }
  static String elternPfad(const String &p) {
    if (p == "/" || p.length() == 0) return "/";
    int i = p.lastIndexOf('/');
    return i <= 0 ? String("/") : p.substring(0, i);
  }

  void routen() {
    server.on("/", [this]() { if (erlaubt()) seite(); });
    server.on("/dl", [this]() { if (erlaubt()) herunterladen(); });
    server.on("/rm", [this]() { if (erlaubt()) loeschen(); });
    server.on("/mkdir", [this]() { if (erlaubt()) ordnerNeu(); });
    server.on("/up", HTTP_POST, [this]() {
      if (!erlaubt()) return;
      server.sendHeader("Location", "/?p=" + enc(upOrdner));
      server.send(303);
    }, [this]() { hochladenTakt(); });
    server.onNotFound([this]() { server.send(404, "text/plain", "nicht gefunden"); });
  }

  // --- Seiten -------------------------------------------------------
  void seite() {
    String dir = server.hasArg("p") ? server.arg("p") : "/";
    if (dir.length() > 1 && dir.endsWith("/")) dir.remove(dir.length() - 1);

    String h;
    h.reserve(4096);
    h += F("<!DOCTYPE html><html lang=de><head><meta charset=utf-8>"
           "<meta name=viewport content='width=device-width,initial-scale=1'>"
           "<title>Cardputer ADV - Dateien</title><style>"
           "body{font-family:sans-serif;background:#14161c;color:#e8e8e8;margin:0;padding:12px}"
           "h1{font-size:18px;color:#7CE0A0}a{color:#8cc8ff;text-decoration:none}"
           "table{width:100%;border-collapse:collapse;margin:10px 0}"
           "td,th{padding:6px 8px;border-bottom:1px solid #2a2e38;text-align:left;font-size:14px}"
           ".r{color:#ff8a8a}.d{color:#ffe08a}form{margin:10px 0}"
           "input[type=file]{color:#ccc}button,input[type=submit]{background:#2a7;border:0;color:#042;"
           "padding:6px 12px;border-radius:6px;font-weight:bold;cursor:pointer}"
           ".crumb{color:#9aa}</style></head><body>");
    h += F("<h1>Cardputer ADV - Dateien</h1>");
    h += "<div class=crumb>Ordner: " + htm(dir) + "</div>";

    h += "<table><tr><th>Name</th><th>Groesse</th><th></th></tr>";
    if (dir != "/")
      h += "<tr><td><a href='/?p=" + enc(elternPfad(dir)) + "'>.. (hoch)</a></td><td></td><td></td></tr>";

    sdNimm();
    File d = SD.open(dir.c_str());
    if (d && d.isDirectory()) {
      while (File f = d.openNextFile()) {
        String name = f.name();
        name = name.substring(name.lastIndexOf('/') + 1);
        const String voll = (dir == "/" ? "/" : dir + "/") + name;
        if (f.isDirectory()) {
          h += "<tr><td class=d><a href='/?p=" + enc(voll) + "'>[ " + htm(name) + " ]</a></td>"
               "<td>Ordner</td><td><a class=r href='/rm?f=" + enc(voll) + "&p=" + enc(dir) +
               "' onclick=\"return confirm('Ordner loeschen?')\">loeschen</a></td></tr>";
        } else {
          h += "<tr><td><a href='/dl?f=" + enc(voll) + "'>" + htm(name) + "</a></td>"
               "<td>" + String((uint32_t)f.size()) + "</td>"
               "<td><a class=r href='/rm?f=" + enc(voll) + "&p=" + enc(dir) +
               "' onclick=\"return confirm('Datei loeschen?')\">loeschen</a></td></tr>";
        }
        f.close();
      }
    }
    if (d) d.close();
    sdGib();
    h += "</table>";

    h += "<form method=POST action='/up?p=" + enc(dir) + "' enctype='multipart/form-data'>"
         "<input type=file name=f required> <input type=submit value='Hochladen'></form>";
    h += "<form method=GET action='/mkdir'><input type=hidden name=p value='" + htm(dir) + "'>"
         "<input name=n placeholder='Neuer Ordner' required> <button>Anlegen</button></form>";
    h += F("</body></html>");
    server.send(200, "text/html; charset=utf-8", h);
  }

  void herunterladen() {
    const String f = server.arg("f");
    sdNimm();
    File file = SD.open(f.c_str());
    if (!file || file.isDirectory()) { if (file) file.close(); sdGib();
      server.send(404, "text/plain", "nicht gefunden"); return; }
    String name = f.substring(f.lastIndexOf('/') + 1);
    server.sendHeader("Content-Disposition", "attachment; filename=\"" + name + "\"");
    server.streamFile(file, "application/octet-stream");
    file.close();
    sdGib();
  }

  void loeschen() {
    const String f = server.arg("f");
    const String zurueck = server.hasArg("p") ? server.arg("p") : "/";
    sdNimm();
    File t = SD.open(f.c_str());
    const bool ordner = t && t.isDirectory();
    if (t) t.close();
    if (ordner) SD.rmdir(f.c_str()); else SD.remove(f.c_str());
    sdGib();
    server.sendHeader("Location", "/?p=" + enc(zurueck));
    server.send(303);
  }

  void ordnerNeu() {
    const String p = server.hasArg("p") ? server.arg("p") : "/";
    const String n = server.arg("n");
    if (n.length()) {
      const String voll = (p == "/" ? "/" : p + "/") + n;
      sdNimm(); SD.mkdir(voll.c_str()); sdGib();
    }
    server.sendHeader("Location", "/?p=" + enc(p));
    server.send(303);
  }

  // Schreibt einen Datenblock komplett auf die SD. Lehnt die Karte den Zugriff
  // ab (write == 0), wird die Datei geschlossen und am Ende wieder geoeffnet
  // (Append) - danach klappt der naechste Zugriff meist. Erst wenn das mehrfach
  // hintereinander scheitert, gilt es als echter Fehler.
  bool schreibeBlock(const uint8_t *b, size_t n) {
    size_t off = 0;
    int neuAuf = 0;
    while (n) {
      sdNimm();
      const size_t w = upDatei ? upDatei.write(b + off, n) : 0;
      sdGib();
      if (w == 0) {                          // Karte zickt -> Datei neu anhaengen und nochmal
        if (++neuAuf > 6) {
          Serial.printf("[WEB] SD schreibfehler bei %lu bytes\n", (unsigned long)upGeschrieben);
          return false;
        }
        sdNimm();
        if (upDatei) { upDatei.flush(); upDatei.close(); }
        delay(10);
        upDatei = SD.open(upPfad.c_str(), FILE_APPEND);
        sdGib();
        continue;
      }
      neuAuf = 0;
      off += w; n -= w; upGeschrieben += w;
    }
    return true;
  }

  // HTTP-Basic-Login (Browser fragt einmal, merkt es sich dann).
  bool erlaubt() {
    if (server.authenticate(webBenutzer, apPass.c_str())) return true;
    server.requestAuthentication(BASIC_AUTH, "Cardputer");
    return false;
  }

  void hochladenTakt() {
    if (!server.authenticate(webBenutzer, apPass.c_str())) return;   // ohne Login nichts schreiben
    HTTPUpload &u = server.upload();
    if (u.status == UPLOAD_FILE_START) {
      upOrdner = server.hasArg("p") ? server.arg("p") : "/";
      upPfad = upOrdner;
      if (!upPfad.endsWith("/")) upPfad += "/";
      upPfad += u.filename;
      sdNimm();
      if (SD.exists(upPfad.c_str())) SD.remove(upPfad.c_str());   // immer frisch anlegen
      upDatei = SD.open(upPfad.c_str(), FILE_WRITE);
      const uint64_t frei = SD.totalBytes() - SD.usedBytes();
      sdGib();
      upGeschrieben = 0;
      upFehler = false;
      crcEmpf = 0xFFFFFFFF;
      Serial.printf("[WEB] upload start %s (SD frei %llu bytes)\n", upPfad.c_str(), (unsigned long long)frei);
    } else if (u.status == UPLOAD_FILE_WRITE) {
      if (u.currentSize) crcEmpf = crc32_step(crcEmpf, u.buf, u.currentSize);  // ueber die empfangenen Bytes
      if (upDatei && !upFehler && u.currentSize) {
        if (!schreibeBlock(u.buf, u.currentSize)) upFehler = true;
      }
    } else if (u.status == UPLOAD_FILE_END) {
      if (upDatei) { sdNimm(); upDatei.flush(); upDatei.close(); sdGib(); }
      // Kontrolle: die gespeicherte Datei zuruecklesen und die Pruefsumme
      // mit der der empfangenen Bytes vergleichen. Stimmen sie nicht ueberein,
      // hat die SD beim Schreiben Bytes gekippt (Datei ist beschaedigt).
      uint32_t crcGesp = 0xFFFFFFFF;
      uint32_t gelesen = 0;
      sdNimm();
      File v = SD.open(upPfad.c_str(), FILE_READ);
      if (v) {
        uint8_t block[1024];
        for (;;) {
          const int r = v.read(block, sizeof block);
          if (r <= 0) break;
          crcGesp = crc32_step(crcGesp, block, r);
          gelesen += r;
        }
        v.close();
      }
      sdGib();
      const bool heil = !upFehler && crcEmpf == crcGesp && gelesen == upGeschrieben;
      Serial.printf("[WEB] upload ende %lu / %lu bytes | crc empf=%08X sd=%08X (%lu gelesen) -> %s\n",
                    (unsigned long)upGeschrieben, (unsigned long)u.totalSize,
                    (unsigned)(crcEmpf ^ 0xFFFFFFFF), (unsigned)(crcGesp ^ 0xFFFFFFFF),
                    (unsigned long)gelesen,
                    upFehler ? "SCHREIBFEHLER!" : heil ? "OK" : "BESCHAEDIGT!");
    }
  }
};
