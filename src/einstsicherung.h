// =====================================================================
//  einstsicherung.h - Einstellungen + Kruemel-Stand zusaetzlich auf SD
//  Sichert ALLE Eintraege des NVS-Namensraums "adv" (Einstellungen, Wecker,
//  Kruemel-XP/Laune/Trophaeen ...) in /cardputer/einstellungen.txt.
//  Ist der NVS-Bereich leer (z.B. nach komplettem Loeschen des Flash oder
//  nach einer anderen Firmware aus dem Launcher), wird beim Start von dort
//  zurueckgeladen.
//  NICHT gesichert: Kennwoerter (Web-Kennwort "webpw"; die WLAN-Zugaenge
//  liegen im eigenen Namensraum "wlan" und bleiben ohnehin aussen vor).
//  Format je Zeile: schluessel;typ;wert  (Zahlen dezimal, Text/Blob als Hex)
// =====================================================================
#pragma once
#include <Arduino.h>
#include <SD.h>
#include <nvs.h>
#include <nvs_flash.h>
#include <vector>

namespace einstSicherung {

static const char *DATEI  = "/cardputer/einstellungen.txt";
static const char *DATEI_ALT = "/cardputer/einstellungen_alt.txt";   // weiter fortgeschrittener Stand
static const char *NS     = "adv";
static const size_t BLOB_MAX = 4000;   // LoRa-Kontaktlisten: 20 x 72 Byte
static String letzterInhalt;          // zuletzt geschrieben -> nur bei Aenderung schreiben

inline bool ausgeschlossen(const char *k) { return strcmp(k, "webpw") == 0; }

inline String hex(const uint8_t *d, size_t n) {
  static const char *H = "0123456789abcdef";
  String s; s.reserve(n * 2);
  for (size_t i = 0; i < n; i++) { s += H[d[i] >> 4]; s += H[d[i] & 15]; }
  return s;
}
inline size_t unhex(const String &s, uint8_t *d, size_t max) {
  size_t n = 0;
  for (size_t i = 0; i + 1 < s.length() && n < max; i += 2) {
    auto v = [](char c) -> int { return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10; };
    d[n++] = (uint8_t)((v(s[i]) << 4) | v(s[i + 1]));
  }
  return n;
}

// Anzahl Eintraege im Namensraum (0 = leer / frisch geloescht).
inline int anzahl() {
  int n = 0;
  nvs_iterator_t it = nvs_entry_find("nvs", NS, NVS_TYPE_ANY);
  while (it) { n++; it = nvs_entry_next(it); }
  nvs_release_iterator(it);
  return n;
}

// Alle Eintraege als Text (eine Zeile je Schluessel).
inline String inhalt() {
  String out = "# Cardputer ADV - Einstellungen (automatisch gesichert)\n";
  nvs_handle_t h;
  if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) return out;
  nvs_iterator_t it = nvs_entry_find("nvs", NS, NVS_TYPE_ANY);
  while (it) {
    nvs_entry_info_t info;
    nvs_entry_info(it, &info);
    it = nvs_entry_next(it);
    if (ausgeschlossen(info.key)) continue;
    String wert; bool ok = true;
    switch (info.type) {
      case NVS_TYPE_U8:  { uint8_t  v; ok = nvs_get_u8 (h, info.key, &v) == ESP_OK; wert = String(v); break; }
      case NVS_TYPE_I8:  { int8_t   v; ok = nvs_get_i8 (h, info.key, &v) == ESP_OK; wert = String(v); break; }
      case NVS_TYPE_U16: { uint16_t v; ok = nvs_get_u16(h, info.key, &v) == ESP_OK; wert = String(v); break; }
      case NVS_TYPE_I16: { int16_t  v; ok = nvs_get_i16(h, info.key, &v) == ESP_OK; wert = String(v); break; }
      case NVS_TYPE_U32: { uint32_t v; ok = nvs_get_u32(h, info.key, &v) == ESP_OK; wert = String(v); break; }
      case NVS_TYPE_I32: { int32_t  v; ok = nvs_get_i32(h, info.key, &v) == ESP_OK; wert = String(v); break; }
      case NVS_TYPE_U64: { uint64_t v; ok = nvs_get_u64(h, info.key, &v) == ESP_OK; wert = String((unsigned long long)v); break; }
      case NVS_TYPE_I64: { int64_t  v; ok = nvs_get_i64(h, info.key, &v) == ESP_OK; wert = String((long long)v); break; }
      case NVS_TYPE_STR: {
        size_t n = 0; ok = nvs_get_str(h, info.key, nullptr, &n) == ESP_OK && n <= 512;
        if (ok) { char buf[513]; nvs_get_str(h, info.key, buf, &n); wert = hex((const uint8_t *)buf, n ? n - 1 : 0); }
        break;
      }
      case NVS_TYPE_BLOB: {
        size_t n = 0; ok = nvs_get_blob(h, info.key, nullptr, &n) == ESP_OK && n <= BLOB_MAX;
        if (ok) { std::vector<uint8_t> buf(n + 1); nvs_get_blob(h, info.key, buf.data(), &n); wert = hex(buf.data(), n); }
        break;
      }
      default: ok = false;
    }
    if (ok) { out += info.key; out += ';'; out += String((int)info.type); out += ';'; out += wert; out += '\n'; }
  }
  nvs_release_iterator(it);
  nvs_close(h);
  return out;
}

// Kruemels XP aus einem Sicherungstext (0 = nicht enthalten).
inline uint32_t xpAus(const String &s) {
  const int a = s.indexOf("\nb_xp;");
  if (a < 0) return 0;
  const int b = s.indexOf(';', a + 6);
  return b < 0 ? 0 : (uint32_t)strtoul(s.c_str() + b + 1, nullptr, 10);
}
inline uint32_t xpInDatei(const char *pfad) {
  if (!SD.exists(pfad)) return 0;
  File f = SD.open(pfad, FILE_READ);
  if (!f) return 0;
  const String s = f.readString();
  f.close();
  return xpAus(s);
}

// Auf SD schreiben, falls Karte eingehaengt und sich etwas geaendert hat.
inline bool sichern(bool sdDa) {
  if (!sdDa) return false;
  const String s = inhalt();
  if (s == letzterInhalt) return true;
  if (!SD.exists("/cardputer")) SD.mkdir("/cardputer");
  // XP sinken nie. Hat die Karte mehr als das Geraet, wurde der Flash geloescht und
  // ohne Karte neu gestartet: den alten Stand aufheben statt ueberschreiben.
  const uint32_t xpKarte = xpInDatei(DATEI);
  if (xpKarte > xpAus(s) && xpKarte >= xpInDatei(DATEI_ALT)) {
    SD.remove(DATEI_ALT);
    if (!SD.rename(DATEI, DATEI_ALT)) return false;
  }
  File f = SD.open(DATEI, FILE_WRITE);
  if (!f) return false;
  const bool ok = f.print(s) == s.length();
  f.close();
  if (ok) letzterInhalt = s;
  return ok;
}

// Vorhandenen SD-Sicherungsstand als Vergleichsbasis merken, OHNE zu schreiben.
// Beim Booten aufrufen: so schreibt der erste spaetere sichern()-Aufruf nur noch
// bei einer echten Aenderung, nicht einmal pauschal beim Start.
inline void grundstand(bool sdDa) {
  if (!sdDa || !SD.exists(DATEI)) return;
  File f = SD.open(DATEI, FILE_READ);
  if (!f) return;
  letzterInhalt = f.readString();
  f.close();
}

// Von SD zurueckladen (nur sinnvoll, wenn NVS leer ist). Rueckgabe: Anzahl Werte.
inline int laden(bool sdDa) {
  if (!sdDa || !SD.exists(DATEI)) return 0;
  File f = SD.open(DATEI, FILE_READ);
  if (!f) return 0;
  nvs_handle_t h;
  if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) { f.close(); return 0; }
  int n = 0;
  while (f.available()) {
    String z = f.readStringUntil('\n'); z.trim();
    if (!z.length() || z[0] == '#') continue;
    const int a = z.indexOf(';'), b = z.indexOf(';', a + 1);
    if (a <= 0 || b <= a) continue;
    const String k = z.substring(0, a);
    if (k.length() > 15 || ausgeschlossen(k.c_str())) continue;
    const int typ = z.substring(a + 1, b).toInt();
    const String w = z.substring(b + 1);
    const long long v = atoll(w.c_str());
    esp_err_t e = ESP_FAIL;
    switch (typ) {
      case NVS_TYPE_U8:  e = nvs_set_u8 (h, k.c_str(), (uint8_t)v);  break;
      case NVS_TYPE_I8:  e = nvs_set_i8 (h, k.c_str(), (int8_t)v);   break;
      case NVS_TYPE_U16: e = nvs_set_u16(h, k.c_str(), (uint16_t)v); break;
      case NVS_TYPE_I16: e = nvs_set_i16(h, k.c_str(), (int16_t)v);  break;
      case NVS_TYPE_U32: e = nvs_set_u32(h, k.c_str(), (uint32_t)strtoull(w.c_str(), nullptr, 10)); break;
      case NVS_TYPE_I32: e = nvs_set_i32(h, k.c_str(), (int32_t)v);  break;
      case NVS_TYPE_U64: e = nvs_set_u64(h, k.c_str(), strtoull(w.c_str(), nullptr, 10)); break;
      case NVS_TYPE_I64: e = nvs_set_i64(h, k.c_str(), (int64_t)v);  break;
      case NVS_TYPE_STR: { char buf[513]; const size_t m = unhex(w, (uint8_t *)buf, 512); buf[m] = 0;
                           e = nvs_set_str(h, k.c_str(), buf); break; }
      case NVS_TYPE_BLOB: { std::vector<uint8_t> buf(w.length() / 2 + 1); const size_t m = unhex(w, buf.data(), buf.size());
                            e = nvs_set_blob(h, k.c_str(), buf.data(), m); break; }
    }
    if (e == ESP_OK) n++;
  }
  nvs_commit(h);
  nvs_close(h);
  f.close();
  return n;
}

}  // namespace einstSicherung
