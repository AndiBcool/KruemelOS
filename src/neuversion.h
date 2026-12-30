// =====================================================================
//  neuversion.h - schaut nach, ob es ein neueres KruemelOS gibt.
//  Nur ein Hinweis: es wird nichts heruntergeladen oder installiert.
//  Gelesen wird die kleine Versionsliste des Web-Flashers. Der Abruf laeuft
//  in einem eigenen Task, damit die Bedienung nicht haengt.
// =====================================================================
#pragma once
#include <stddef.h>

namespace version {

// Liest "1.3" oder "1.3.1" ab p. Rueckgabe: Zahl zum Vergleichen, 0 = keine gueltige
// Version. n = gelesene Zeichen.
inline unsigned long lesen(const char *p, size_t &n) {
  unsigned long t[3] = { 0, 0, 0 };
  int teil = 0, ziffern = 0;
  n = 0;
  for (;; n++) {
    const char c = p[n];
    if (c >= '0' && c <= '9') {
      if (++ziffern > 3) return 0;
      t[teil] = t[teil] * 10 + (unsigned long)(c - '0');
    } else if (c == '.' && ziffern && teil < 2) { teil++; ziffern = 0; }
    else break;
  }
  if (!teil || !ziffern) return 0;
  return t[0] * 1000000UL + t[1] * 1000UL + t[2];
}

// Hoechste "version": "x.y" in der Liste. aus (mind. 12 Zeichen) bekommt den Text.
inline unsigned long hoechste(const char *json, char *aus) {
  const char *schl = "\"version\"";
  unsigned long best = 0;
  aus[0] = 0;
  for (const char *p = json; *p; p++) {
    size_t k = 0;
    while (schl[k] && p[k] == schl[k]) k++;
    if (schl[k]) continue;
    const char *q = p + k;
    while (*q == ' ' || *q == ':') q++;
    if (*q != '"') continue;
    size_t n = 0;
    const unsigned long v = lesen(q + 1, n);
    if (!v || n > 11 || q[1 + n] != '"' || v <= best) continue;
    best = v;
    for (size_t i = 0; i < n; i++) aus[i] = q[1 + i];
    aus[n] = 0;
  }
  return best;
}

}  // namespace version

#ifdef ARDUINO
#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

class NeuVersion {
public:
  enum Zustand : uint8_t { NIE, LAEUFT, AKTUELL, NEU, FEHLER };
  volatile Zustand zustand = NIE;
  char     text[12] = "";              // neueste Version, gueltig ab AKTUELL/NEU
  uint32_t wann = 0;                   // Beginn der letzten Abfrage

  // Rueckgabe false: gerade zu wenig Arbeitsspeicher oder laeuft schon.
  bool starten(const char *eigene) {
    if (zustand == LAEUFT) return false;
    if (ESP.getFreeHeap() < 90000 || ESP.getMaxAllocHeap() < 45000) return false;
    size_t n = 0;
    ich = version::lesen(eigene, n);
    const Zustand vorher = zustand;
    wann = millis();
    zustand = LAEUFT;
    if (xTaskCreatePinnedToCore(aufgabe, "version", 10240, this, 1, nullptr, 0) != pdPASS) { zustand = vorher; return false; }
    return true;
  }

private:
  unsigned long ich = 0;

  static void aufgabe(void *p) {
    NeuVersion *s = (NeuVersion *)p;
    s->zustand = s->holen();
    vTaskDelete(nullptr);
  }
  Zustand holen() {
    char puf[1537];
    size_t n = 0;
    {
      WiFiClientSecure c;
      // Ohne Zertifikatspruefung: die Antwort ist nur eine Versionsnummer zum Anzeigen,
      // die Adresse im Hinweis steht fest in der Firmware.
      c.setInsecure();
      c.setHandshakeTimeout(10);
      HTTPClient h;
      h.setConnectTimeout(6000);
      h.setTimeout(6000);
      h.useHTTP10(true);               // keine Stueckelung (chunked)
      h.setUserAgent("KruemelOS");
      if (!h.begin(c, "https://andibcool.github.io/KruemelOS/firmware/versionen.json")) return FEHLER;
      if (h.GET() != HTTP_CODE_OK) { h.end(); return FEHLER; }
      WiFiClient *st = h.getStreamPtr();
      const uint32_t t0 = millis();
      const int soll = h.getSize();
      while (st && n < sizeof puf - 1 && (soll < 0 || (int)n < soll) && millis() - t0 < 8000) {
        const int da = st->available();
        if (da > 0) {
          const int r = st->read((uint8_t *)puf + n, min((size_t)da, sizeof puf - 1 - n));
          if (r <= 0) break;
          n += r;
        } else if (!h.connected()) break;
        else delay(10);
      }
      h.end();
    }
    puf[n] = 0;
    char neu[12];
    const unsigned long v = version::hoechste(puf, neu);
    if (!v || !ich) return FEHLER;
    memcpy(text, neu, sizeof text);
    return v > ich ? NEU : AKTUELL;
  }
};
#endif
