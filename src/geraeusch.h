// =====================================================================
//  geraeusch.h - Geraeuscherkennung (Klatschen / Klopfen / Pegel-Peaks)
//  Bekommt pro Block den Spitzenpegel (peak, 0..1) + Blockdauer. Erkennt
//  TRANSIENTEN: ein ploetzlicher Pegelsprung ueber den langsam nachge-
//  fuehrten Hintergrund. PEGEL-RELATIV (peak > grund * faktor) -> robust
//  gegen Grundlautstaerke/Abstand; ein niedriger Grundpegel (FLOOR) sperrt
//  Zaehlen in der Stille. Totzeit nach jedem Treffer, damit ein Klatschen
//  nicht mehrfach zaehlt. Keine Fremdbibliothek.
// =====================================================================
#pragma once
#include <Arduino.h>

class NoiseDetector {
public:
  uint32_t anzahl = 0;          // erkannte Ereignisse gesamt
  bool     treffer = false;     // in DIESEM Block ein Ereignis?
  float    letzteStaerke = 0;   // Peak des letzten Ereignisses (Anzeige)
  float    grund = 0.003f;      // geschaetzter Hintergrundpegel
  float    faktor = 4.0f;       // Empfindlichkeit: 2 (empfindlich) .. 12 (streng)
  uint32_t letzteMs = 0;        // Zeitpunkt des letzten Ereignisses (ms)

  float schwelle() const { return max(grund * faktor, FLOOR); }

  void reset() { anzahl = 0; treffer = false; letzteStaerke = 0; grund = 0.003f; sperre = 0; }

  // peak = Spitzenpegel des Blocks (0..1), dt = Blockdauer ms, jetzt = millis().
  void block(float peak, float dt, uint32_t jetzt) {
    treffer = false;
    // Hintergrund asymmetrisch nachfuehren: faellt schnell, steigt langsam ->
    // ein lauter Impuls hebt den Grundpegel kaum, leiser Dauerpegel wird gelernt.
    if (peak < grund) grund = grund * 0.7f  + peak * 0.3f;
    else              grund = grund * 0.995f + peak * 0.005f;
    grund = constrain(grund, 0.0008f, 0.5f);

    if (sperre > 0) { sperre -= dt; return; }        // Totzeit nach einem Ereignis
    if (peak > schwelle()) {
      treffer = true; anzahl++; letzteStaerke = peak; letzteMs = jetzt;
      sperre = TOTZEIT;
    }
  }

private:
  static constexpr float FLOOR   = 0.02f;   // Mindest-Peak (sonst zaehlt leises Rauschen)
  static constexpr float TOTZEIT = 150.0f;  // ms Totzeit gegen Mehrfachzaehlung
  float sperre = 0;
};
