// =====================================================================
//  dtmf.h - DTMF-Decoder (Telefon-Tastentoene), selbst implementiert
//  DTMF = je Taste GENAU zwei gleichzeitige Toene: eine tiefe + eine hohe
//  Gruppe. Der Loop misst per Goertzel die 8 Frequenzen und uebergibt die
//  Magnituden. Hier: staerkste in jeder Gruppe suchen, Paar validieren
//  (Dominanz im Band + plausibler Twist), Zeichen entprellt ausgeben.
//  Validierung ist PEGEL-UNABHAENGIG (nur Verhaeltnisse) -> abstandsrobust.
// =====================================================================
#pragma once
#include <Arduino.h>

class DtmfDecoder {
public:
  // Reihenfolge passend zu den Frequenzen im Loop:
  //   tief  = 697, 770, 852, 941 Hz   (Zeilen)
  //   hoch  = 1209, 1336, 1477, 1633  (Spalten)
  String text;                 // erkannte Zeichenfolge
  char   aktuell = 0;          // gerade gueltiges Zeichen (0 = keins)
  float  staerke = 0;          // Staerke des aktuellen Paares (fuer Anzeige)

  void reset() { text = ""; aktuell = 0; staerke = 0; kandidat = 0; stabil = 0; luecke = 2; letzter = 0; }

  void block(const float lo[4], const float hi[4]) {
    int li = 0, hj = 0;
    for (int i = 1; i < 4; i++) { if (lo[i] > lo[li]) li = i; if (hi[i] > hi[hj]) hj = i; }
    const float loMax = lo[li], hiMax = hi[hj];
    float lo2 = 0, hi2 = 0;
    for (int i = 0; i < 4; i++) {
      if (i != li && lo[i] > lo2) lo2 = lo[i];
      if (i != hj && hi[i] > hi2) hi2 = hi[i];
    }

    // Gueltiges DTMF-Paar: in JEDER Gruppe getrennt bewertet. Jeder Ton muss die
    // anderen drei seiner Gruppe klar dominieren (level-unabhaengig) und ueber
    // einem niedrigen Grundpegel liegen. KEINE Twist-Grenze und KEIN globaler
    // Durchschnitt -> auch schwache tiefe Toene (Handy-Lautsprecher!) zaehlen.
    const bool gueltig =
        loMax > FLOOR && hiMax > FLOOR &&
        loMax > lo2 * 1.6f && hiMax > hi2 * 1.6f;

    static const char KEY[4][4] = {
      { '1', '2', '3', 'A' },
      { '4', '5', '6', 'B' },
      { '7', '8', '9', 'C' },
      { '*', '0', '#', 'D' },
    };
    const char c = gueltig ? KEY[li][hj] : 0;
    aktuell = c;
    staerke = gueltig ? min(loMax, hiMax) : 0;

    // Entprellen + Wiederholsperre: ein Zeichen wird einmal ausgegeben, sobald es
    // 2 Bloecke stabil ist; dasselbe Zeichen erst nach einer Pause wieder.
    if (c == kandidat) { if (stabil < 100) stabil++; } else { kandidat = c; stabil = 0; }
    if (c == 0) { if (luecke < 100) luecke++; if (luecke >= 2) letzter = 0; } else luecke = 0;
    if (c != 0 && stabil >= 1 && c != letzter) {
      text += c;
      letzter = c;
      if (text.length() > 140) text.remove(0, text.length() - 140);
    }
  }

private:
  static constexpr float FLOOR = 0.0012f;  // niedriger Mindestpegel (schwache tiefe Toene zulassen)
  char kandidat = 0, letzter = 0;
  int  stabil = 0, luecke = 2;
};
