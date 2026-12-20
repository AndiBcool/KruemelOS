// =====================================================================
//  imu.h - Bewegungssensor BMI270 (Accel + Gyro) am ADV
//  I2C 0x68 auf dem geteilten Bus G8/G9 (SDA 8, SCL 9). Der Bus wird schon
//  von der Tastatur (TCA8418) per Wire.begin(8,9,...) initialisiert - hier
//  NICHT erneut Wire.begin() aufrufen, nur mitbenutzen.
//  Kein Magnetometer vorhanden -> echtes Norden gibt es nur aus der
//  GPS-Laufrichtung (Bewegungskompass), das Gyro haelt/dreht die Anzeige im
//  Stehen nur ungefaehr weiter.
//  Treiber: SparkFun BMI270 Arduino Library (bringt den Bosch-Config-Blob mit).
// =====================================================================
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "SparkFun_BMI270_Arduino_Library.h"

class ImuSensor {
public:
  bool  vorhanden = false;
  float ax = 0, ay = 0, az = 1;   // Beschleunigung in g
  float gx = 0, gy = 0, gz = 0;   // Drehrate in Grad/s

  String scanErgebnis;   // am Bus gefundene I2C-Adressen (Diagnose), beim Start gefuellt

  bool beginnen() {
    // Wire ist bereits offen (Tastatur). Erst den Bus abtasten (Diagnose),
    // dann den Sensor unter 0x68 und, falls das scheitert, 0x69 anmelden.
    scanErgebnis = "";
    for (uint8_t a = 8; a < 0x78; a++) {
      Wire.beginTransmission(a);
      if (Wire.endTransmission() == 0) { char t[5]; snprintf(t, sizeof t, "%02X ", a); scanErgebnis += t; }
    }
    if (!scanErgebnis.length()) scanErgebnis = T("(leer)", "(empty)");
    vorhanden = (imu.beginI2C(BMI2_I2C_PRIM_ADDR) == BMI2_OK)
             || (imu.beginI2C(BMI2_I2C_SEC_ADDR)  == BMI2_OK);
    return vorhanden;
  }

  // Neue Messwerte holen: Beschleunigung geglaettet (Zittern der Hand), Gyro
  // abzueglich seines Nullpunktfehlers. Der wird gelernt, sobald das Geraet
  // mindestens 1 s ruhig liegt - sonst wandert der Kompass von selbst weg.
  void takt() {
    if (!vorhanden) return;
    if (imu.getSensorData() != BMI2_OK) { gx = gy = gz = 0; return; }   // nie mit alter Drehrate weiterrechnen
    const uint32_t jetzt = millis();
    float dt = (jetzt - letzt) / 1000.0f;
    letzt = jetzt;
    const float a[3] = { imu.data.accelX, imu.data.accelY, imu.data.accelZ };
    const float g[3] = { imu.data.gyroX,  imu.data.gyroY,  imu.data.gyroZ };
    if (!gestartet || dt > 0.5f) {                 // erster Wert nach einer Pause: direkt uebernehmen
      gestartet = true; dt = 0; ruhigAb = jetzt;
      ax = a[0]; ay = a[1]; az = a[2];
      for (int i = 0; i < 3; i++) mittel[i] = g[i];
    }
    const float ka = dt / (0.15f + dt), kg = dt / (0.5f + dt);
    ax += (a[0] - ax) * ka; ay += (a[1] - ay) * ka; az += (a[2] - az) * ka;
    bool ruhig = fabsf(sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]) - 1.0f) < 0.08f;
    for (int i = 0; i < 3; i++) {
      mittel[i] += (g[i] - mittel[i]) * kg;
      if (fabsf(g[i] - mittel[i]) > 1.0f || fabsf(mittel[i]) > 3.0f) ruhig = false;
    }
    if (!ruhig) ruhigAb = jetzt;
    else if (jetzt - ruhigAb > 1000) for (int i = 0; i < 3; i++) nullp[i] += (mittel[i] - nullp[i]) * kg;
    gx = g[0] - nullp[0]; gy = g[1] - nullp[1]; gz = g[2] - nullp[2];
  }

  // Neigung aus der Schwerkraft (Grad, -90..90). Achsen laut M5Stack-Diagramm:
  // +X rechts (Richtung Enter), +Y zum oberen Bildschirmrand, +Z aus den Tasten.
  // Positiv = rechte bzw. obere Kante liegt hoeher.
  float neigungX() const { return atan2f(ax, sqrtf(ay * ay + az * az)) * 180.0f / (float)PI; }
  float neigungY() const { return atan2f(ay, sqrtf(ax * ax + az * az)) * 180.0f / (float)PI; }

  // Gier-Rate um die lotrechte Achse (Grad/s), orientierungsunabhaengig:
  // Projektion des Drehratenvektors auf die aus der Beschleunigung bestimmte
  // Lot-Richtung. So stimmt die Drehung, egal ob flach oder aufrecht gehalten.
  float gierRate() const {
    const float n = sqrtf(ax * ax + ay * ay + az * az);
    if (n < 0.1f) return 0.0f;
    return (gx * ax + gy * ay + gz * az) / n;
  }

private:
  BMI270 imu;
  bool     gestartet = false;
  uint32_t letzt = 0, ruhigAb = 0;
  float    mittel[3] = { 0, 0, 0 };   // geglaettete Drehrate
  float    nullp[3]  = { 0, 0, 0 };   // gelernter Nullpunktfehler des Gyros
};
