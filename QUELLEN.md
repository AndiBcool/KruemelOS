# KrümelOS – Quellen & Lizenzen

Der Großteil dieser Firmware ist selbst geschrieben. Einige Teile stammen aber aus
anderen Open-Source-Projekten oder beruhen auf deren Daten. Hier steht, was woher kommt.

## 1. Bibliotheken (werden beim Bauen von PlatformIO geladen)

| Bibliothek | Wofür | Lizenz |
|---|---|---|
| [M5GFX](https://github.com/m5stack/M5GFX) | Display, Zeichnen, Schriften | MIT |
| [M5Unit-NFC](https://github.com/m5stack/M5Unit-NFC) (+ M5UnitUnified, M5Utility, M5HAL) | NFC lesen/emulieren | MIT |
| [RadioLib](https://github.com/jgromes/RadioLib) | LoRa (SX1262), CC1101 | MIT |
| [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) | Bluetooth LE | Apache-2.0 |
| [IRremoteESP8266](https://github.com/crankyoldgit/IRremoteESP8266) | IR senden und erkennen | LGPL-2.1 |
| [TinyGPSPlus](https://github.com/mikalhart/TinyGPSPlus) | GPS (NMEA) auswerten | LGPL-2.1 |
| [SparkFun BMI270 Arduino Library](https://github.com/sparkfun/SparkFun_BMI270_Arduino_Library) (enthält Bosch BMI270 API) | Lage-/Bewegungssensor | MIT (SparkFun) / BSD-3-Clause (Bosch) |
| [minimp3](https://github.com/lieff/minimp3) (in `lib/freie_decoder/`) | MP3 dekodieren | CC0 1.0 |
| [dr_flac / dr_wav](https://github.com/mackron/dr_libs) (in `lib/freie_decoder/`) | FLAC / WAV dekodieren | Public Domain (Unlicense) oder MIT-0 |
| [esptool-js](https://github.com/espressif/esptool-js) 0.7.1 (nur Web-Flasher, unverändert in `webflasher/lib/`, enthält [pako](https://github.com/nodeca/pako), MIT und Zlib) | Flashen im Browser | Apache-2.0 |
| [Arduino-ESP32](https://github.com/espressif/arduino-esp32) / ESP-IDF | Grundsystem | LGPL-2.1 / Apache-2.0 |

## 2. Übernommener oder angelehnter Code

| Quelle | Was | Wo | Lizenz |
|---|---|---|---|
| [mp3-player-winamp-cardputer-adv](https://github.com/AndyAiCardputer/mp3-player-winamp-cardputer-adv) | Vorbild für den Musikplayer im Winamp-Stil (Ausgabe über ES8311). Copyright (c) 2025 AndyAiCardputer, Original [M5Mp3](https://github.com/VolosR/M5Mp3) Copyright (c) VolosR | `src/mp3.h` | MIT |
| [orlp/ed25519](https://github.com/orlp/ed25519) (über [MeshCore](https://github.com/meshcore-dev/MeshCore) `lib/ed25519`) | Ed25519-Signaturen, unverändert | `lib/ed25519/` | zlib |
| ebenda, `key_exchange.c` | Montgomery-Leiter für X25519 (Meshtastic-PKI) | `lib/ed25519/x25519.c` | zlib |

IR-Senden (`src/flipper.h`) und die CC1101-Einstellung (`src/cc1101.h`) sind selbst geschrieben,
nach der Flipper-Formatbeschreibung, der IRremoteESP8266- und RadioLib-Dokumentation und dem
CC1101-Datenblatt.

## 3. Daten, Kennungen und Codes

| Quelle | Was | Wo | Lizenz |
|---|---|---|---|
| [Flipper-IRDB](https://github.com/Lucaslhm/Flipper-IRDB) | IR-Fernbedienungsdateien für die SD-Karte | `sd_vorlagen/infrared/` | CC0-1.0 |
| [Flipper-IRDB](https://github.com/Lucaslhm/Flipper-IRDB) | „Alle TV aus“: aus allen Power-Tasten der Fernseher-Dateien ausgewählt (64 Codes, 103 Marken) | `src/infrarot.h` | CC0-1.0 |
| Bluetooth SIG „Assigned Numbers“ | Firmen-IDs und Dienst-UUIDs für Tracker-Erkennung | `src/bluetooth.h` | – (technische Fakten) |

Als Hinweisgeber, welche Bluetooth-Kennungen sinnvoll sind, dienten
[SquachWatch-CYD](https://github.com/skizzophrenic/SquachWatch-CYD) (Tracker) und
[kvxputer](https://github.com/kvx17/kvxputer) / Evil-M5Project (Skimmer, Flipper).
Von dort wurde kein Code übernommen.

## 4. Protokolle und Vorbilder (selbst umgesetzt)

- [Meshtastic](https://github.com/meshtastic/firmware) (GPL-3.0): Funkparameter, Paketaufbau,
  Verschlüsselung und PKI-Direktnachrichten sind passend zum Protokoll selbst geschrieben (Verschlüsselung mit mbedTLS).
  Die Quelltexte `CryptoEngine.cpp`, `Router.cpp` und die `.proto`-Dateien dienten zum Nachschlagen des Formats.
- [MeshCore](https://github.com/meshcore-dev/MeshCore) (MIT): Funkparameter, Adverts, Kanäle, Direktnachrichten.
- „Card Check“: üblicher Ablauf nach den öffentlichen EMV-Spezifikationen (Book 1, Book 3, Contactless Book B).
  Bis Version 1.1 stammten die Standardwerte der Abfrage aus der
  [Unleashed-Firmware](https://github.com/DarkFlippers/unleashed-firmware) (GPL-3.0), sie sind seitdem durch eigene ersetzt.
- [SpacehuhnTech DeauthDetector](https://github.com/SpacehuhnTech/DeauthDetector) (MIT): Vorbild für den Deauth-Wächter.
- [WiGLE CSV-Format 1.6](https://api.wigle.net/csvFormat.html): Format der Wardriving-Dateien.
- RFC 7748: X25519-Testwerte für den Selbsttest.
- [tszarzynski/cardputer-adv](https://github.com/tszarzynski/cardputer-adv) (Apache-2.0 oder MIT): Pinbelegung des Cardputer ADV.
- Guinea-Buddy: ESP-NOW-Protokoll („GBUD“) und die Krümel-Sprites stammen aus dem eigenen Projekt Guinea Buddy.

## Lizenz dieser Firmware

Der eigene Code steht unter der **MIT-Lizenz** (siehe [`LICENSE`](LICENSE)). Code aus
Copyleft-Projekten (Bruce, ESP8266Audio, Flipper-Firmware) ist nicht enthalten. Die
Bibliotheken unter LGPL-2.1 (IRremoteESP8266, TinyGPSPlus, Arduino-ESP32) bleiben unter
ihrer eigenen Lizenz; ihr Quellcode ist frei erhältlich.

Die Krümel-Grafiken (`src/kruemel_bilder.h`) haben eine eigene Lizenz, siehe
[`LIZENZ-KRUEMEL.md`](LIZENZ-KRUEMEL.md).
