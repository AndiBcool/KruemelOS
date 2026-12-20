# Cardputer ADV – eigene Firmware

Eigene Firmware für den **M5Stack Cardputer ADV**: Funk- und Diagnose-Tools (WLAN-/BLE-/NFC-/IR-/Sub-GHz-Scan & -Test), **LoRa-Messaging**, Datei-Server und ein Meerschweinchen-Buddy („Krümel") — mit gut lesbarer UI. Privates **Lern- und Hobbyprojekt**.

## Scope / Nutzung
Alle Funk- und Sicherheitsfunktionen sind für **autorisierte Tests an eigener Hardware und eigenen Netzen** sowie zu **Lernzwecken** gedacht. Der Betrieb bestimmter Sendefunktionen kann je nach Land rechtlich eingeschränkt sein.

## Hardware
- M5Stack Cardputer ADV (ESP32-S3, 8 MB Flash, ST7789V2 240×135, TCA8418-Tastatur, ES8311-Audio, BMI270)
- Caps (oben aufgesteckt, eines zur Zeit): **LoRa-1262** (SX1262 + GNSS) und **CC1101 & NFC**
- Grove-Module am **Grove-Anschluss des Cardputers** (Schalter auf 5VOUT), nicht an der Cap:
  - **M5Stack Unit GPS v1.1** – GPS ohne LoRa-Cap (Datenleitung G1/G2 wird automatisch erkannt)
  - **M5Stack Unit IR** – Empfänger zum Lernen von Fernbedienungs-Codes (IR_RX an G1);
    gesendet wird über die eingebaute IR-LED (G44)

## Build
- **PlatformIO** (Arduino-ESP32 2.0.17, M5GFX), Umgebung `cardputer-adv`.
- `pio run -e cardputer-adv` zum Bauen, `pio run -e cardputer-adv -t upload` zum Flashen.

## Struktur
- `src/` – Firmware-Quellcode
- `lib/ed25519/` – Ed25519/X25519 (orlp/ed25519, zlib-Lizenz)
- `ui/` – UI-Vorlagen & Spezifikation (`UI-SPEC.md`, Mockups, Icons)
- `sd_vorlagen/` – Dateien für die SD-Karte (IR-Codes aus Flipper-IRDB, NFC-Vorlage)
- `werkzeuge/` – Hilfsskripte (z. B. Umwandlung der Krümel-Sprites)
- `platformio.ini` – Build-Konfiguration

## Lizenz
- **Code:** MIT-Lizenz, siehe [`LICENSE`](LICENSE).
- **Krümel-Grafiken** (Figur, Sprites, Animationen): eigene Lizenz, nur zusammen mit dieser
  Firmware bzw. Software des Urhebers nutzbar – siehe [`LIZENZ-KRUEMEL.md`](LIZENZ-KRUEMEL.md).
- **Fremde Bestandteile** (Bibliotheken, Daten) behalten ihre eigenen Lizenzen – siehe
  [`QUELLEN.md`](QUELLEN.md).

## Status
In Entwicklung.
