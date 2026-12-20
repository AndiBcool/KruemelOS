// =====================================================================
//  cc1101.h - Sub-GHz-Funk mit dem CC1101 auf der Cap "CC1101 & NFC"
//  (M5-U219). Stufe 1: Chip erkennen + Signalstaerke (RSSI) auf 433 oder
//  868 MHz anzeigen (Peak-Halten) - ein einfacher "ist da ein Signal?"-
//  Detektor. Aufnehmen/Wiedersenden kommt spaeter, am Geraet getestet.
//
//  Verdrahtung laut M5Stack-Doku (Cap_CC1101, SKU U219):
//   SPI SCK G40 / MISO G39 / MOSI G14 (geteilt mit SD + NFC),
//   CC1101-CS G5, GDO0 G15, RF_SW0 G13, RF_SW1 = CC1101-GDO2,
//   Cap-Strom (DC-DC) ueber POWER_EN G3.
//  Band-Umschalter: 433 -> SW0=1,SW1=0 ; 868/915 -> SW0=1,SW1=1.
//  RF_SW1 wird ueber das CC1101-Register IOCFG2 fest gesetzt
//  (0x2F = dauerhaft 0, 0x6F = dauerhaft 1).
//
//  WICHTIG: Nur fuer eigene/autorisierte Tests. Rolling-Code-Funk
//  (moderne Autoschluessel) laesst sich damit NICHT nachmachen.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <RadioLib.h>

class SubGhz {
public:
  bool bereit = false;
  String meldung;
  SPIClass *busExtern = nullptr;     // gemeinsamer FSPI-Bus (von der SD-Karte)

  int   band = 1;                    // 0 = 315, 1 = 433, 2 = 868 MHz
  float freq = 433.92;
  float rssi = -120, rssiMax = -120; // aktueller Wert und gehaltener Spitzenwert
  static const int VERLAUF = 56;
  int8_t  verlauf[VERLAUF];          // RSSI-Verlauf (dBm), aeltester zuerst
  uint32_t verlaufAb = 0;

  // Frequenz-Scanner (Sweep ueber das Band)
  static const int BINS = 56;
  int16_t spektrum[BINS];            // RSSI je Frequenz-Schritt
  float   scanStart = 433, scanEnd = 434, scanPeakF = 0;
  int     scanPeak = -200;

  // Aufnehmen / Wiedergeben (rohe OOK-Flanken ueber GDO0 = G15)
  static const int MAXKANTEN = 512;
  uint16_t dauer[MAXKANTEN];         // Flankendauern in Mikrosekunden
  int      kanten = 0;               // Anzahl aufgenommener Flanken
  int      startLevel = 0;           // Pegel der ersten Flanke

  static float bandFreq(int b) { return b == 0 ? 315.00 : b == 2 ? 868.35 : 433.92; }
  static const char *bandName(int b) { return b == 0 ? "315 MHz" : b == 2 ? "868 MHz" : "433 MHz"; }

  // Band VORHER setzen (passend zur aufgesteckten Antenne), dann starten().
  void starten() {
    meldung = "";
    if (bereit) return;
    if (!busExtern) { meldung = T("Interner Fehler: kein Bus", "Internal error: no bus"); return; }
    freq = bandFreq(band);

    // Cap mit Strom versorgen, fremde CS-Leitungen hoch parken.
    pinMode(3,  OUTPUT); digitalWrite(3,  HIGH);   // POWER_EN (ganzes Cap)
    pinMode(6,  OUTPUT); digitalWrite(6,  HIGH);   // NFC-CS abgewaehlt
    pinMode(12, OUTPUT); digitalWrite(12, HIGH);   // SD-CS abgewaehlt
    pinMode(13, OUTPUT);                           // RF_SW0
    delay(80);

    if (!radio)
      radio = new CC1101(new Module(5, 15, RADIOLIB_NC, RADIOLIB_NC, *busExtern));

    int st = radio->begin(freq);
    if (st != RADIOLIB_ERR_NONE) {
      meldung = T("CC1101 nicht gefunden (", "CC1101 not found (") + String(st) + ")";
      return;
    }
    ookEmpfang();                      // OOK, breit, ohne Paketfilter
    bandSetzen(band);
    bereit = true;
  }

  // Empfang fuer Scanner/Pegelmesser: nur ueber RadioLib eingestellt.
  // - OOK: so funken die meisten einfachen Fernbedienungen
  // - 270 kHz Bandbreite: breit genug fuer ungenaue Sender (Datenblatt Tab. 26)
  // - ca. 4 kBaud: typische Rate solcher Fernbedienungen
  // - ohne Sync-Wort/CRC: wir messen nur den Pegel, keine Pakete
  // Die Verstaerkungsregelung (AGC) bleibt auf den Grundwerten des Chips.
  void ookEmpfang() {
    if (!radio) return;
    radio->setOOK(true);
    radio->setRxBandwidth(270.0);
    radio->setBitRate(4.0);
    radio->setPromiscuousMode(true);
  }

  // Band einstellen: Frequenz, RF_SW0 (G13) und RF_SW1 (CC1101-GDO2 ueber
  // IOCFG2). 315: SW0=0,SW1=1 | 433: SW0=1,SW1=0 | 868: SW0=1,SW1=1.
  void bandSetzen(int b) {
    band = (b < 0 || b > 2) ? 1 : b;
    freq = bandFreq(band);
    digitalWrite(13, band == 0 ? LOW : HIGH);           // RF_SW0
    if (radio) {
      regSchreiben(0x00, band == 1 ? 0x2F : 0x6F);      // IOCFG2 = RF_SW1
      radio->setFrequency(freq);
      radio->startReceive();
      rssiMax = -120;
    }
  }

  // Laufend aufrufen: aktuellen RSSI lesen, Spitzenwert halten.
  // RadioLibs getRSSI() liefert im Paketmodus nur den gespeicherten Wert des
  // letzten EMPFANGENEN Pakets (rawRSSI) - ohne Paket bleibt er fest stehen.
  // Darum das RSSI-Statusregister (0x34) direkt lesen; Umrechnung wie in
  // RadioLib/CC1101-Datenblatt: raw>=128 -> (raw-256)/2-74, sonst raw/2-74.
  void takt() {
    if (!bereit || !radio) return;
    rssi = rssiLesen();
    if (rssi > rssiMax) rssiMax = rssi;
    if (millis() - verlaufAb >= 60) {          // ~3,4 s Verlauf ueber die Bildbreite
      verlaufAb = millis();
      memmove(verlauf, verlauf + 1, VERLAUF - 1);
      verlauf[VERLAUF - 1] = (int8_t)constrain((int)rssi, -127, 0);
    }
  }
  void peakReset() { rssiMax = -120; for (auto &v : verlauf) v = -120; }

  // Empfang wieder auf Bandmitte stellen (nach Scanner/Senden).
  void empfangZuruecksetzen() {
    if (radio) { radio->setFrequency(freq); radio->startReceive(); }
  }

  // ----- Frequenz-Scanner ----------------------------------------------
  // Sweep-Bereich je Band (grob, innerhalb der Antennen-Weiche).
  void scanBereich() {
    if (band == 0)      { scanStart = 300; scanEnd = 348; }  // 315-Band
    else if (band == 2) { scanStart = 860; scanEnd = 895; }  // 868-Band
    else                { scanStart = 420; scanEnd = 450; }  // 433-Band
  }

  // Einen kompletten Sweep machen: RSSI je Schritt messen, Spitze finden.
  void scanSchritt() {
    if (!bereit || !radio) return;
    const float span = scanEnd - scanStart;
    scanPeak = -200;
    for (int i = 0; i < BINS; i++) {
      const float fr = scanStart + span * i / (BINS - 1);
      radio->setFrequency(fr);
      radio->startReceive();
      // Warten, bis der Chip nach der Kalibrierung wirklich im Empfang ist
      // (MARCSTATE 0x0D = RX), dann kurz einschwingen lassen.
      const uint32_t t0 = micros();
      while ((statusLesen(0x35) & 0x1F) != 0x0D && micros() - t0 < 3000) {}
      delayMicroseconds(1000);
      const int r = (int)rssiLesen();
      spektrum[i] = r;
      if (r > scanPeak) { scanPeak = r; scanPeakF = fr; }
    }
  }

  // ----- Aufnehmen (blockierend, bis ~3 s oder Puffer voll) ------------
  // Rueckgabe: Anzahl aufgenommener Flanken (0 = nichts empfangen).
  int aufnehmen() {
    if (!bereit || !radio) return 0;
    kanten = 0;
    radio->setFrequency(freq);
    radio->receiveDirectAsync();        // rohe Daten auf GDO0 (G15)
    pinMode(15, INPUT);
    const uint32_t ende = millis() + 3000;

    // Auf erste Flanke warten (Ruhepegel bestimmen).
    int level = digitalRead(15);
    startLevel = level;
    while (millis() < ende && digitalRead(15) == level) { /* warten */ }
    if (millis() >= ende) { radio->standby(); return 0; }
    level = !level;

    while (kanten < MAXKANTEN && millis() < ende) {
      const uint32_t t0 = micros();
      // auf naechste Flanke warten; 15 ms Stille = Signal zu Ende
      // (gleiche Schwelle wie das erprobte IR-Lernen, infrarot.h)
      while (digitalRead(15) == level) {
        if (micros() - t0 > 15000UL) { radio->standby(); return kanten; }
      }
      uint32_t d = micros() - t0;
      dauer[kanten++] = d > 65535UL ? 65535 : (uint16_t)d;
      level = !level;
    }
    radio->standby();
    return kanten;
  }

  // ----- Senden (blockierend, mehrere Wiederholungen) ------------------
  void senden(int wdh = 6) {
    if (!bereit || !radio || kanten == 0) return;
    radio->setFrequency(freq);
    radio->transmitDirectAsync();       // wir treiben GDO0 (G15) selbst
    pinMode(15, OUTPUT);
    for (int w = 0; w < wdh; w++) {
      int level = startLevel;
      for (int i = 0; i < kanten; i++) {
        digitalWrite(15, level);
        delayMicroseconds(dauer[i]);
        level = !level;
      }
      digitalWrite(15, LOW);
      delay(20);                        // Pause zwischen Wiederholungen
    }
    radio->standby();
    empfangZuruecksetzen();
  }

  // Signierte Roh-Timings (aus einer Flipper-.sub-Datei) senden:
  // Wert > 0 = Traeger an, < 0 = aus; Betrag = Dauer in Mikrosekunden.
  // mhz ist die exakte Frequenz aus der Datei (innerhalb des gewaehlten Bands).
  void sendenSigned(float mhz, const int32_t *t, int n, int wdh = 3) {
    if (!bereit || !radio || !t || n <= 0) return;
    radio->setFrequency(mhz);
    radio->transmitDirectAsync();
    pinMode(15, OUTPUT);
    for (int w = 0; w < wdh; w++) {
      for (int i = 0; i < n; i++) {
        digitalWrite(15, t[i] > 0 ? HIGH : LOW);
        uint32_t d = t[i] > 0 ? (uint32_t)t[i] : (uint32_t)(-t[i]);
        while (d > 16000) { delayMicroseconds(16000); d -= 16000; }   // delayMicroseconds mag keine grossen Werte
        if (d) delayMicroseconds(d);
      }
      digitalWrite(15, LOW);
      delay(20);
    }
    radio->standby();
    empfangZuruecksetzen();
  }

  void beenden() {
    if (radio) radio->standby();       // Cap-Strom (G3) bleibt an, wie bei NFC
    bereit = false;
  }

private:
  CC1101 *radio = nullptr;

  // Statusregister lesen (Adresse | 0xC0 = Lesen + Burst, CC1101-Datenblatt).
  uint8_t statusLesen(uint8_t adr) {
    busExtern->beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
    digitalWrite(5, LOW);
    delayMicroseconds(5);
    busExtern->transfer(adr | 0xC0);
    const uint8_t w = busExtern->transfer(0);
    digitalWrite(5, HIGH);
    busExtern->endTransaction();
    return w;
  }
  float rssiLesen() {
    const uint8_t raw = statusLesen(0x34);
    return raw >= 128 ? ((float)raw - 256.0f) / 2.0f - 74.0f : (float)raw / 2.0f - 74.0f;
  }

  // Schreibt ein CC1101-Register roh ueber SPI (Single-Access, Modus 0),
  // CS = G5. Nur im Ruhezustand aufrufen - hier zum Setzen von RF_SW1.
  void regSchreiben(uint8_t adr, uint8_t wert) {
    busExtern->beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
    digitalWrite(5, LOW);
    delayMicroseconds(5);
    busExtern->transfer(adr & 0x3F);     // Write, Single-Access
    busExtern->transfer(wert);
    digitalWrite(5, HIGH);
    busExtern->endTransaction();
  }
};
