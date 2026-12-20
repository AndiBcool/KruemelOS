// =====================================================================
//  morse.h - Morse-Decoder (klassisch, selbst implementiert)
//  Bekommt pro Block die Goertzel-Magnitude bei der Zieltonhoehe und die
//  Blockdauer in ms. Erkennt Ton an/aus ueber eine ADAPTIVE Schwelle
//  (gegen Dauerrauschen wie Luefter), misst dit/dah- und Pausenlaengen
//  und setzt Buchstaben/Woerter zusammen. Keine Fremdbibliothek.
//
//  Tempo: NICHT mehr aus einem Startwert nachgefuehrt (das rastete bei
//  deutlich langsameren/schnelleren Sendern falsch ein - dann gab es nur
//  noch Striche oder nur noch Punkte). Stattdessen werden die letzten
//  Tonlaengen in zwei Gruppen geteilt (kurz = Punkt, lang = Strich, 2-Means).
//  Kommt nur eine Sorte vor, entscheidet die Pause INNERHALB eines Zeichens:
//  sie ist nach Morse-Norm genau 1 Punkt lang (auch bei Farnsworth-Tempo).
// =====================================================================
#pragma once
#include <Arduino.h>

class MorseDecoder {
public:
  String text;                     // dekodierter Text (begrenzt)
  float  dotMs = 80;               // adaptive Punktlaenge (~15 WpM Start)
  float  schwelleFaktor = 0.5f;    // Empfindlichkeit: 0.2 (empfindlich) .. 0.85 (streng)
  float  quali = 0;                // Signalqualitaet/Kontrast 0..1
  bool   ton = false;              // Ton gerade an?

  int  wpm() const { return (int)lroundf(1200.0f / dotMs); }
  const char *symbol() const { return sym.c_str(); }   // gerade aufgebautes Zeichen

  void reset() {
    text = ""; sym = ""; dotMs = 80; ton = false;
    gmax = 0.0005f; gmin = 0.0005f; zeit = 0; kante = 0; wortGesetzt = true;
    nMark = nGap = nLuecke = 0; posMark = posGap = posLuecke = 0;
  }

  void block(float g, float dt) {
    // Adaptive Schwelle zwischen langsam nachgefuehrtem Min (Rauschen) und Max (Ton).
    gmax = max(g, gmax * 0.999f);
    gmin = min(g, gmin * 1.0005f + 1e-6f);
    if (gmax < gmin + 1e-5f) gmax = gmin + 1e-5f;
    quali = constrain((gmax - gmin) / (gmax + 1e-6f), 0.0f, 1.0f);
    const float schwelle = gmin + (gmax - gmin) * schwelleFaktor;
    const float hyst = (gmax - gmin) * 0.12f;         // Schmitt-Trigger gegen Flattern
    const bool neu = ton ? (g > schwelle - hyst) : (g > schwelle + hyst);

    zeit += dt;
    if (neu != ton) {                                  // Flanke
      const float dur = zeit - kante;
      kante = zeit;
      if (!ton && dur > 1500.0f) {                     // lange Stille: neue Sendung,
        nMark = nGap = nLuecke = 0;                    // evtl. anderes Tempo -> alte
        posMark = posGap = posLuecke = 0;              // Messwerte nicht mitschleppen
      }
      if (ton) {                                       // ein Ton (Mark) ist zu Ende
        // Knackser ignorieren: kuerzer als 1/3 Punkt (mind. 6 ms). Bei schnellem
        // Tempo zaehlen so auch 8-16-ms-Punkte, bei normalem Tempo fallen kurze
        // Raumgeraeusch-Zacken (gemessen 8-24 ms) heraus.
        if (dur >= max(6.0f, dotMs * 0.35f)) {
          merke(marks, nMark, posMark, dur);
          tempoSchaetzen();
          sym += dur > dotMs * 2.0f ? '-' : '.';       // Mitte zwischen 1 und 3 Punkten
          wortGesetzt = false;
        }
      } else if (sym.length() && dur < dotMs * 2.0f) { // kurze Pause im Zeichen = 1 Punkt
        merke(gaps, nGap, posGap, dur);
      } else if (!sym.length() && text.length()) {     // Pause zwischen Buchstaben/Woertern
        merke(luecken, nLuecke, posLuecke, dur);
      }
      ton = neu;
    } else if (!ton) {                                 // andauernde Stille: Luecken per Timeout
      const float gap = zeit - kante;
      if (sym.length() && gap > dotMs * 2.0f) {        // Buchstabenluecke -> Zeichen ausgeben
        text += dekodiere(sym);
        sym = "";
      } else if (!sym.length() && !wortGesetzt && gap > wortGrenze()) {
        if (text.length() && !text.endsWith(" ")) text += ' ';   // Wortluecke
        wortGesetzt = true;
      }
      if (text.length() > 140) text.remove(0, text.length() - 140);
    }
  }

private:
  static const int HIST = 12;
  float marks[HIST], gaps[HIST], luecken[HIST];
  int   nMark = 0, nGap = 0, posMark = 0, posGap = 0, nLuecke = 0, posLuecke = 0;

  // Ab welcher Pause ein Wort endet: normal 5 Punkte (Mitte zwischen 3 und 7).
  // Bei Farnsworth (Zeichen schnell, Pausen gedehnt) aus den gemessenen
  // Buchstaben-/Wortpausen: zwei Gruppen -> Mitte, eine Gruppe -> 5/3 davon.
  float wortGrenze() const {
    const float basis = dotMs * 5.0f;
    if (nLuecke < 3) return basis;
    float lo = 1e9f, hi = 0, summe = 0;
    for (int i = 0; i < nLuecke; i++) { lo = min(lo, luecken[i]); hi = max(hi, luecken[i]); summe += luecken[i]; }
    if (hi >= lo * 1.8f) {
      float grenze = (lo + hi) / 2;
      for (int it = 0; it < 4; it++) {
        float sL = 0, sH = 0; int cL = 0, cH = 0;
        for (int i = 0; i < nLuecke; i++) {
          if (luecken[i] < grenze) { sL += luecken[i]; cL++; } else { sH += luecken[i]; cH++; }
        }
        if (!cL || !cH) break;
        grenze = (sL / cL + sH / cH) / 2;
      }
      return max(basis, grenze);
    }
    return max(basis, summe / nLuecke * 5.0f / 3.0f);
  }

  static void merke(float *a, int &n, int &pos, float v) {
    a[pos] = v; pos = (pos + 1) % HIST; if (n < HIST) n++;
  }

  // Punktlaenge aus den letzten Tonlaengen (2-Means) bzw. den Pausen im Zeichen.
  void tempoSchaetzen() {
    if (nMark < 2) {                                   // ganz am Anfang
      if (nGap) dotMs = gaps[(posGap + HIST - 1) % HIST];
      dotMs = constrain(dotMs, 25.0f, 400.0f);
      return;
    }
    float lo = 1e9f, hi = 0;
    for (int i = 0; i < nMark; i++) { lo = min(lo, marks[i]); hi = max(hi, marks[i]); }
    if (hi >= lo * 2.0f) {                             // Punkte UND Striche vorhanden
      float grenze = (lo + hi) / 2, mLo = lo, mHi = hi;
      for (int it = 0; it < 4; it++) {
        float sL = 0, sH = 0; int cL = 0, cH = 0;
        for (int i = 0; i < nMark; i++) {
          if (marks[i] < grenze) { sL += marks[i]; cL++; } else { sH += marks[i]; cH++; }
        }
        if (!cL || !cH) break;
        mLo = sL / cL; mHi = sH / cH;
        grenze = (mLo + mHi) / 2;
      }
      dotMs = (mLo + mHi / 3.0f) / 2;                  // beide Gruppen tragen bei
    } else {                                           // nur eine Sorte Ton gesehen
      float m = 0;
      for (int i = 0; i < nMark; i++) m += marks[i];
      m /= nMark;
      float g = 0;
      for (int i = 0; i < nGap; i++) g += gaps[i];
      if (nGap) {
        g /= nGap;                                     // Pause im Zeichen = 1 Punkt
        dotMs = (m > g * 2.0f) ? m / 3.0f : m;         // Toene ~3x so lang -> Striche
      }                                                // ohne Pausen: alte Schaetzung lassen
    }
    dotMs = constrain(dotMs, 25.0f, 400.0f);
  }

  String sym;
  float  gmax = 0.0005f, gmin = 0.0005f, zeit = 0, kante = 0;
  bool   wortGesetzt = true;

  static char dekodiere(const String &s) {
    struct M { const char *code; char zeichen; };
    static const M TAB[] = {
      {".-",'A'},{"-...",'B'},{"-.-.",'C'},{"-..",'D'},{".",'E'},{"..-.",'F'},
      {"--.",'G'},{"....",'H'},{"..",'I'},{".---",'J'},{"-.-",'K'},{".-..",'L'},
      {"--",'M'},{"-.",'N'},{"---",'O'},{".--.",'P'},{"--.-",'Q'},{".-.",'R'},
      {"...",'S'},{"-",'T'},{"..-",'U'},{"...-",'V'},{".--",'W'},{"-..-",'X'},
      {"-.--",'Y'},{"--..",'Z'},
      {"-----",'0'},{".----",'1'},{"..---",'2'},{"...--",'3'},{"....-",'4'},
      {".....",'5'},{"-....",'6'},{"--...",'7'},{"---..",'8'},{"----.",'9'},
      {".-.-.-",'.'},{"--..--",','},{"..--..",'?'},{"-..-.",'/'},{"-...-",'='},
      {".-.-.",'+'},{"-....-",'-'},{"---...",':'},{".--.-.",'@'},
    };
    for (const M &m : TAB) if (s == m.code) return m.zeichen;
    return '?';                                        // unbekannte Folge
  }
};
