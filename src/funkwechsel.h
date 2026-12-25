// =====================================================================
//  funkwechsel.h - wer das Funkteil braucht, sagt vorher Bescheid
//  Der Zweitbildschirm nutzt ESP-NOW im Hintergrund. Bevor ein anderer Teil
//  das WLAN umschaltet, sucht oder ganz abschaltet, ruft er funkFrei() auf;
//  der Zweitbildschirm macht danach von allein weiter, sobald es geht.
// =====================================================================
#pragma once

// Das Display haengt per Kabel am Grove-Anschluss (G1/G2): GPS- und IR-Unit duerfen dort nicht ran.
inline bool groveBelegt = false;

inline void (*funkFreigeben)(bool wlanAus) = nullptr;
// wlanAus = true: auch das WLAN abschalten, falls es nur dafuer laeuft (spart ~50 KB RAM)
inline void funkFrei(bool wlanAus = false) { if (funkFreigeben) funkFreigeben(wlanAus); }
