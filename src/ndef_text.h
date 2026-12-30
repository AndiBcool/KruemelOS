// =====================================================================
//  ndef_text.h - macht den Inhalt eines NFC-Aufklebers (NDEF) lesbar:
//  Links, Texte, Telefonnummern, WLAN-Namen, Apps ...
//  Nach den NFC-Forum-Regeln (Type 2 Tag, NDEF, RTD URI/Text/Smart Poster).
//  Ohne Arduino-Abhaengigkeit, damit es sich am PC pruefen laesst.
//  Die Daten kommen von fremden Aufklebern: jede Laenge wird geprueft.
// =====================================================================
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>

namespace ndeftext {

enum Art : uint8_t { LINK, TELEFON, MAIL, TEXT, WLAN, KONTAKT, APP, DATEN };
struct Eintrag { Art art; std::string wert; std::string geheim = {}; };   // geheim: WLAN-Passwort

// Sucht im Datenbereich (ab Seite 4) die NDEF-Nachricht.
// Rueckgabe: 1 vollstaendig (v/len gesetzt), 0 keine/leere Nachricht,
// -1 es fehlen noch Daten dahinter.
inline int nachricht(const uint8_t *d, size_t n, const uint8_t *&v, size_t &len) {
  size_t i = 0;
  while (i < n) {
    const uint8_t art = d[i++];
    if (art == 0x00) continue;                       // Fuellbyte
    if (art == 0xFE) return 0;                       // Ende
    if (i >= n) return -1;
    size_t l = d[i++];
    if (l == 0xFF) {
      if (i + 2 > n) return -1;
      l = ((size_t)d[i] << 8) | d[i + 1]; i += 2;
    }
    if (art == 0x03) {
      if (l == 0) return 0;
      if (l > n - i) return -1;
      v = d + i; len = l;
      return 1;
    }
    if (l > n - i) return -1;
    i += l;
  }
  return -1;
}

inline void utf8Dazu(std::string &s, uint32_t c) {
  if (c < 0x80) s += (char)c;
  else if (c < 0x800) { s += (char)(0xC0 | (c >> 6)); s += (char)(0x80 | (c & 0x3F)); }
  else if (c < 0x10000) { s += (char)(0xE0 | (c >> 12)); s += (char)(0x80 | ((c >> 6) & 0x3F)); s += (char)(0x80 | (c & 0x3F)); }
  else { s += (char)(0xF0 | ((c >> 18) & 7)); s += (char)(0x80 | ((c >> 12) & 0x3F)); s += (char)(0x80 | ((c >> 6) & 0x3F)); s += (char)(0x80 | (c & 0x3F)); }
}

// Nur Zeichen durchlassen, die unsere Schrift kennt (ASCII und Umlaute);
// uebliche Satzzeichen ersetzen, alles andere wird '?'.
inline std::string anzeigbar(const std::string &e) {
  std::string s;
  for (size_t i = 0; i < e.size();) {
    const uint8_t b = e[i];
    if (b < 0x80) {
      if (b == '\n') s += '\n';
      else if (b == '\t') s += ' ';
      else if (b >= 0x20 && b != 0x7F) s += (char)b;
      i++; continue;
    }
    const int n = b >= 0xF0 ? 4 : b >= 0xE0 ? 3 : b >= 0xC2 ? 2 : 0;
    bool ok = n && i + n <= e.size();
    uint32_t c = n == 4 ? b & 0x07 : n == 3 ? b & 0x0F : b & 0x1F;
    for (int k = 1; ok && k < n; k++) {
      const uint8_t w = e[i + k];
      if ((w & 0xC0) != 0x80) ok = false;
      c = (c << 6) | (w & 0x3F);
    }
    if (!ok) { s += '?'; i++; continue; }
    i += n;
    switch (c) {
      case 0xC4: case 0xD6: case 0xDC: case 0xE4: case 0xF6: case 0xFC: case 0xDF: utf8Dazu(s, c); break;
      case 0xB0: utf8Dazu(s, c); break;                  // Gradzeichen
      case 0xA0: s += ' '; break;
      case 0x2013: case 0x2014: s += '-'; break;
      case 0x2018: case 0x2019: case 0x201A: s += '\''; break;
      case 0x201C: case 0x201D: case 0x201E: s += '"'; break;
      case 0x2026: s += "..."; break;
      case 0x20AC: s += "EUR"; break;
      case 0xFE0F: case 0xFEFF: case 0x200D: break;      // unsichtbar
      default:                                           // Buchstaben mit Akzent: ohne Akzent
        s += c >= 0xC0 && c <= 0xFF
             ? "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty"[c - 0xC0] : '?';
    }
  }
  return s;
}

inline bool beginnt(const std::string &s, const char *p) { return s.rfind(p, 0) == 0; }

inline void uriDazu(std::vector<Eintrag> &aus, const std::string &u) {
  if (beginnt(u, "tel:"))         aus.push_back({ TELEFON, anzeigbar(u.substr(4)) });
  else if (beginnt(u, "mailto:")) aus.push_back({ MAIL, anzeigbar(u.substr(7)) });
  else                            aus.push_back({ LINK, anzeigbar(u) });
}

// WLAN-Aufkleber (WPS-Format "application/vnd.wfa.wsc"): Netzname und Passwort.
// Rueckgabe false: kein Netzname gefunden oder Daten beschaedigt.
inline bool wlanLesen(const uint8_t *d, size_t n, std::string &name, std::string &pass, int tiefe = 0) {
  size_t i = 0;
  bool da = false;
  while (i + 4 <= n) {
    const uint16_t id = (d[i] << 8) | d[i + 1];
    const size_t l = ((size_t)d[i + 2] << 8) | d[i + 3];
    i += 4;
    if (l > n - i) return false;
    if (id == 0x1045) { name.assign(d + i, d + i + l); da = true; }
    if (id == 0x1027) pass.assign(d + i, d + i + l);
    if (id == 0x100E && tiefe < 2) return wlanLesen(d + i, l, name, pass, tiefe + 1);   // wie Android: nur das erste Netz
    i += l;
  }
  return da;
}

inline void wlanFeld(std::vector<uint8_t> &aus, uint16_t id, const std::string &w) {
  aus.push_back(id >> 8); aus.push_back(id & 0xFF);
  aus.push_back((w.size() >> 8) & 0xFF); aus.push_back(w.size() & 0xFF);
  for (char c : w) aus.push_back((uint8_t)c);
}
// Baut den Inhalt eines WLAN-Aufklebers. Ohne Passwort: offenes Netz, sonst WPA2.
inline std::vector<uint8_t> wlanBauen(const std::string &name, const std::string &pass) {
  const bool offen = pass.empty();
  std::vector<uint8_t> k;
  wlanFeld(k, 0x1026, std::string(1, (char)1));                       // Netz Nr. 1
  wlanFeld(k, 0x1045, name);
  std::string art(2, (char)0), schutz(2, (char)0);
  art[1] = offen ? 0x01 : 0x20;                                       // offen / WPA2-PSK
  schutz[1] = offen ? 0x01 : 0x08;                                    // keine / AES
  wlanFeld(k, 0x1003, art);
  wlanFeld(k, 0x100F, schutz);
  if (!offen) wlanFeld(k, 0x1027, pass);
  wlanFeld(k, 0x1020, std::string(6, (char)0xFF));                    // fuer jedes Geraet
  std::vector<uint8_t> aus;
  aus.push_back(0x10); aus.push_back(0x0E);
  aus.push_back((k.size() >> 8) & 0xFF); aus.push_back(k.size() & 0xFF);
  for (uint8_t c : k) aus.push_back(c);
  return aus;
}

// Zerlegt eine NDEF-Nachricht. praefix(code) liefert den Link-Anfang ("https://" ...).
// Rueckgabe false: Daten beschaedigt (bis dahin Gelesenes steht trotzdem in aus).
template <typename P>
inline bool lesen(const uint8_t *d, size_t n, std::vector<Eintrag> &aus, P praefix, int tiefe = 0) {
  size_t i = 0;
  while (i < n) {
    if (aus.size() >= 20) return true;
    const uint8_t kopf = d[i++];
    if (i >= n) return false;
    const size_t tl = d[i++];
    size_t pl = 0;
    if (kopf & 0x10) { if (i >= n) return false; pl = d[i++]; }
    else {
      if (n - i < 4) return false;
      pl = ((size_t)d[i] << 24) | ((size_t)d[i + 1] << 16) | ((size_t)d[i + 2] << 8) | d[i + 3]; i += 4;
    }
    size_t il = 0;
    if (kopf & 0x08) { if (i >= n) return false; il = d[i++]; }
    if (tl > n - i) return false;
    const std::string typ(d + i, d + i + tl); i += tl;
    if (il > n - i) return false;
    i += il;
    if (pl > n - i) return false;
    const uint8_t *p = d + i; i += pl;

    const uint8_t tnf = kopf & 0x07;
    if (tnf == 0) {
      /* leerer Eintrag */
    } else if (kopf & 0x20) {
      aus.push_back({ DATEN, anzeigbar(typ) });          // zerstueckelt: nicht zusammensetzen
    } else if (tnf == 1 && typ == "U" && pl >= 1) {
      std::string u = praefix(p[0]);
      for (size_t k = 1; k < pl; k++) u += (char)p[k];
      uriDazu(aus, u);
    } else if (tnf == 1 && typ == "T" && pl >= 1) {
      const size_t sl = p[0] & 0x3F;
      if (1 + sl > pl) return false;
      const uint8_t *t = p + 1 + sl; size_t m = pl - 1 - sl;
      std::string s;
      if (p[0] & 0x80) {                                 // UTF-16
        bool klein = false;
        if (m >= 2 && t[0] == 0xFF && t[1] == 0xFE) { klein = true; t += 2; m -= 2; }
        else if (m >= 2 && t[0] == 0xFE && t[1] == 0xFF) { t += 2; m -= 2; }
        auto wort = [&](size_t k) -> uint32_t { return klein ? (t[k + 1] << 8 | t[k]) : (t[k] << 8 | t[k + 1]); };
        for (size_t k = 0; k + 1 < m; k += 2) {
          uint32_t c = wort(k);
          if (c >= 0xD800 && c < 0xDC00 && k + 3 < m) { c = 0x10000 + ((c - 0xD800) << 10) + ((wort(k + 2) - 0xDC00) & 0x3FF); k += 2; }
          utf8Dazu(s, c);
        }
      } else s.assign(t, t + m);
      aus.push_back({ TEXT, anzeigbar(s) });
    } else if (tnf == 1 && typ == "Sp" && tiefe < 2) {   // Smart Poster: Nachricht in der Nachricht
      if (!lesen(p, pl, aus, praefix, tiefe + 1)) return false;
    } else if (tnf == 1 && tiefe > 0) {
      /* Zusatzangaben im Smart Poster (Aktion, Groesse, Typ) */
    } else if (tnf == 2 && typ == "application/vnd.wfa.wsc") {
      std::string name, pass;
      if (!wlanLesen(p, pl, name, pass)) return false;
      aus.push_back({ WLAN, anzeigbar(name), anzeigbar(pass) });
    } else if (tnf == 2 && (typ == "text/vcard" || typ == "text/x-vcard" || typ == "text/x-vCard")) {
      aus.push_back({ KONTAKT, anzeigbar(std::string(p, p + pl)) });
    } else if (tnf == 2 && beginnt(typ, "text/")) {
      aus.push_back({ TEXT, anzeigbar(std::string(p, p + pl)) });
    } else if (tnf == 3) {
      uriDazu(aus, typ);
    } else if (tnf == 4 && typ == "android.com:pkg") {
      aus.push_back({ APP, anzeigbar(std::string(p, p + pl)) });
    } else {
      aus.push_back({ DATEN, anzeigbar(typ) });
    }
    if (kopf & 0x40) return true;                        // letzter Eintrag
  }
  return true;
}

}  // namespace ndeftext
