// =====================================================================
//  tastatur_adv.h - Treiber fuer den Tastatur-Controller TCA8418
//  I2C: SDA 8, SCL 9, Adresse 0x34, INT 11 (hier per Abfrage gepollt).
//  Matrix: 7 Reihen x 8 Spalten (= 56 Tasten), wie im ADV verdrahtet.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <Wire.h>

class TastaturADV {
public:
  static const uint8_t ADRESSE = 0x34;
  static const uint8_t PIN_SDA = 8;
  static const uint8_t PIN_SCL = 9;
  static const uint8_t PIN_INT = 11;

  // Registeradressen des TCA8418:
  enum : uint8_t {
    REG_CFG         = 0x01,
    REG_INT_STAT    = 0x02,
    REG_KEY_LCK_EC  = 0x03,  // untere 4 Bit = Anzahl wartender Ereignisse
    REG_KEY_EVENT_A = 0x04,  // naechstes Ereignis aus der Warteschlange
    REG_KP_GPIO1    = 0x1D,  // Matrix: Reihen 0..6
    REG_KP_GPIO2    = 0x1E,  // Matrix: Spalten 0..7
    REG_KP_GPIO3    = 0x1F,  // Matrix: Spalten 8..9 (hier aus)
  };

  bool beginnen() {
    Wire.begin(PIN_SDA, PIN_SCL, 400000);
    pinMode(PIN_INT, INPUT_PULLUP);  // INT ist open-drain, aktiv-low

    // Pruefen, ob der Chip antwortet:
    Wire.beginTransmission(ADRESSE);
    if (Wire.endTransmission() != 0) return false;

    // Matrix einschalten: 7 Reihen (0x7F), 8 Spalten (0xFF), Rest aus (0x00)
    schreiben(REG_KP_GPIO1, 0x7F);
    schreiben(REG_KP_GPIO2, 0xFF);
    schreiben(REG_KP_GPIO3, 0x00);

    // Tasten-Ereignisse aktivieren (KE_IEN = Bit 0):
    schreiben(REG_CFG, 0x01);

    leeren();  // evtl. alte Ereignisse verwerfen
    return true;
  }

  // Holt ein Ereignis. nummer = Tastennummer, gedrueckt = true bei Druck.
  // Rueckgabe false, wenn nichts anliegt.
  bool ereignis(uint8_t &nummer, bool &gedrueckt) {
    if ((lesen(REG_KEY_LCK_EC) & 0x0F) == 0) return false;
    uint8_t b = lesen(REG_KEY_EVENT_A);
    nummer    = b & 0x7F;         // untere 7 Bit = Tastennummer
    gedrueckt = (b & 0x80) != 0;  // oberstes Bit: 1 = gedrueckt, 0 = losgelassen
    schreiben(REG_INT_STAT, 0x03); // Interrupt-Flags zuruecksetzen
    return nummer != 0;
  }

private:
  void leeren() {
    uint8_t n; bool g;
    while (ereignis(n, g)) { /* verwerfen */ }
  }

  void schreiben(uint8_t reg, uint8_t wert) {
    Wire.beginTransmission(ADRESSE);
    Wire.write(reg);
    Wire.write(wert);
    Wire.endTransmission();
  }

  uint8_t lesen(uint8_t reg) {
    Wire.beginTransmission(ADRESSE);
    Wire.write(reg);
    Wire.endTransmission(false);
    Wire.requestFrom((int)ADRESSE, 1);
    return Wire.available() ? Wire.read() : 0;
  }
};
