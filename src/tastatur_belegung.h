// =====================================================================
//  tastatur_belegung.h - Zeichenbelegung der ADV-Tastatur (TCA8418)
//  Quelle: tszarzynski/cardputer-adv (getestet, gegengeprueft).
//
//  Der TCA8418 meldet je Taste eine "Tastennummer":
//      nummer = reihe * 10 + spalte        (reihe 0..6, spalte 1..8)
//  Also 1..8, 11..18, 21..28, ... 61..68  -> 56 Tasten.
//  Daraus holen wir unten das Zeichen (Grundbelegung + Shift).
// =====================================================================
#pragma once
#include <stdint.h>

// Art einer Taste:
enum TastenArt : uint8_t {
  TA_NICHTS = 0,  // ungenutzte Position
  TA_ZEICHEN,     // normales Zeichen (grund / shift)
  TA_MOD,         // Modifier (Fn, Shift, Ctrl, Opt, Alt)
  TA_ENTER,
  TA_RUECK,       // Backspace
  TA_TAB,
  TA_LEER         // Leertaste
};

// Welcher Modifier (nur fuer TA_MOD):
enum ModArt : uint8_t { MOD_KEINE = 0, MOD_FN, MOD_SHIFT, MOD_CTRL, MOD_OPT, MOD_ALT };

struct Taste {
  TastenArt art;
  char      grund;    // Zeichen ohne Shift
  char      shift;    // Zeichen mit Shift
  ModArt    mod;      // nur falls art == TA_MOD
};

// Kurzschreibweisen fuer die Tabelle:
#define Z(a,b)   { TA_ZEICHEN, (a), (b), MOD_KEINE }
#define MOD(m)   { TA_MOD, 0, 0, (m) }
#define SONDER(t){ (t), 0, 0, MOD_KEINE }

// 7 Reihen x 8 Spalten. [reihe][spalte-1]
static const Taste TASTEN[7][8] = {
  // Reihe 0:  1..8
  { Z('`','~'), SONDER(TA_TAB), MOD(MOD_FN),  MOD(MOD_CTRL), Z('1','!'), Z('q','Q'), MOD(MOD_SHIFT), MOD(MOD_OPT) },
  // Reihe 1: 11..18
  { Z('2','@'), Z('w','W'),     Z('a','A'),   MOD(MOD_ALT),  Z('3','#'), Z('e','E'), Z('s','S'),     Z('z','Z')   },
  // Reihe 2: 21..28
  { Z('4','$'), Z('r','R'),     Z('d','D'),   Z('x','X'),    Z('5','%'), Z('t','T'), Z('f','F'),     Z('c','C')   },
  // Reihe 3: 31..38
  { Z('6','^'), Z('y','Y'),     Z('g','G'),   Z('v','V'),    Z('7','&'), Z('u','U'), Z('h','H'),     Z('b','B')   },
  // Reihe 4: 41..48
  { Z('8','*'), Z('i','I'),     Z('j','J'),   Z('n','N'),    Z('9','('), Z('o','O'), Z('k','K'),     Z('m','M')   },
  // Reihe 5: 51..58
  { Z('0',')'), Z('p','P'),     Z('l','L'),   Z(',','<'),    Z('-','_'), Z('[','{'), Z(';',':'),     Z('.','>')   },
  // Reihe 6: 61..68
  { Z('=','+'), Z(']','}'),     Z('\'','"'),  Z('/','?'),    SONDER(TA_RUECK), Z('\\','|'), SONDER(TA_ENTER), SONDER(TA_LEER) },
};

#undef Z
#undef MOD
#undef SONDER

// Tastennummer -> Tasten-Definition. Gibt TA_NICHTS zurueck, wenn unbelegt.
inline Taste taste_aus_nummer(uint8_t nummer) {
  uint8_t reihe  = nummer / 10;
  uint8_t spalte = nummer % 10;
  if (reihe <= 6 && spalte >= 1 && spalte <= 8) {
    return TASTEN[reihe][spalte - 1];
  }
  return { TA_NICHTS, 0, 0, MOD_KEINE };
}
