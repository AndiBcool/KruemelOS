// =====================================================================
//  sprache.h - Zweisprachigkeit Deutsch / English
//  Eine einzige Umschaltung fuer die ganze Firmware. Jede Textstelle
//  liefert beide Fassungen inline:  T("Hallo", "Hello")
//  sprache: 0 = Deutsch (Standard), 1 = English. Wird im NVS ("adv",
//  Schluessel "sprache") gesichert, also ueber Neustarts hinweg gemerkt.
//
//  Bewusst ohne Tabelle/IDs: bei ~300-500 kurzen Texten quer durch 20+
//  Dateien ist die Inline-Form am wartungsfreundlichsten und spart Flash
//  (keine zweite Zeichenkette ohne Grund, kein Indexregister).
// =====================================================================
#pragma once

extern int sprache;   // Definition in main.cpp

// Liefert je nach eingestellter Sprache den deutschen oder englischen Text.
inline const char *T(const char *de, const char *en) { return sprache ? en : de; }
