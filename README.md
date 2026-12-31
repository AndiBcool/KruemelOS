# KrümelOS

**Deutsch** · [English](README.en.md)

![KrümelOS – Pocket-Sized Power: Meerschweinchen Krümel mit einem Cardputer ADV](docs/bilder/titelbild.png)

**KrümelOS** ist eine eigene Firmware für den **M5Stack Cardputer ADV**: Funk- und Diagnose-Tools (WLAN-/BLE-/NFC-/IR-/Sub-GHz-Scan & -Test), **LoRa-Messaging**, Datei-Server und ein Meerschweinchen-Buddy („Krümel") — mit gut lesbarer UI. Privates **Lern- und Hobbyprojekt**.

## Schnellstart

**Am einfachsten im Browser:** [Web-Flasher öffnen](https://andibcool.github.io/KruemelOS/) (Chrome oder Edge am Computer), Cardputer ADV per USB anstecken, installieren. Ein vorhandener Launcher wird dabei ersetzt.

Oder von Hand:

1. **Datei holen:** beim [neuesten Release](https://github.com/AndiBcool/KruemelOS/releases/latest) herunterladen.
2. **Installieren**, je nachdem, was auf dem Cardputer läuft:
   - **Mit Launcher (bmorcelli):** `KruemelOS_v…_launcher.bin` auf die SD-Karte kopieren und im Launcher über „SD“ installieren. Der Launcher bleibt erhalten.
   - **Ohne Launcher:** `KruemelOS_v…_vollimage.bin` per USB ab Adresse `0x0` flashen. Das ersetzt die bisherige Firmware und leert den internen Speicher.
   - **KrümelOS läuft schon direkt:** die `launcher.bin` als einzige `.bin` in den Ordner `/update` der SD-Karte legen, dann Einstellungen > System öffnen und U drücken.
3. **SD-Karte einstecken:** Darauf werden auch Einstellungen und Krümels Fortschritt gesichert.
4. **Loslegen:** mit den Pfeiltasten blättern, mit Enter öffnen, mit ESC zurück. Die Sprache lässt sich in den Einstellungen umstellen.

Vor einem Update die Hinweise beim Release lesen, dort steht, wie Krümels Stand erhalten bleibt.

## Funktionen

| Bereich | Was es kann |
|---|---|
| **WLAN** | Netze suchen und verbinden, WLAN-Analyse (Kanäle, Signalstärke), Deauth-Wächter, Geräte im Netz finden, Wardriving mit Export für WiGLE |
| **Bluetooth** | Geräte suchen, Tracker-Finder (AirTag & Co.), Skimmer- und Flipper-Erkennung, BLE-Tastatur und BLE-Fernbedienung, Bluetooth-Wardriving |
| **GPS** | Standort, Satelliten mit Himmelsansicht, Kompass, „Nach Hause“ (Pfeil und Entfernung zu gespeicherten Zielen), Strecken als GPX |
| **Uhr** | Uhrzeit (per WLAN oder GPS gestellt), Wecker, Weltzeit |
| **LoRa** | Textchat mit öffentlichen und privaten Kanälen, Geräteliste und Radar. Schnelltexte und eigener Standort mit Fn+T; eigene Sätze in `/chat/texte.txt` auf der SD-Karte, einer je Zeile |
| **ESP-NOW** | Chat und Scanner direkt zwischen ESP32-Geräten, ganz ohne WLAN-Router, ebenfalls mit Schnelltexten (Fn+T) |
| **NFC** | Karten lesen (NFC-A), Seite „Karteninfo“, Card Check. NTAG-Aufkleber auslesen, beschreiben, klonen und emulieren, Inhalt lesbar anzeigen, Link oder Text direkt eintippen, WLAN-Aufkleber für das verbundene WLAN schreiben (alles mit NTAG 215 am Gerät getestet). NFC-B, NFC-F (FeliCa) und NFC-V (ISO 15693) erkennen (noch nicht mit echten Karten getestet) |
| **Sub-GHz (CC1101)** | Signalstärke, Scanner, Aufnehmen und Senden, Abspielen von der SD-Karte (315/433/868 MHz) |
| **Infrarot** | Fernbedienungs-Dateien im Flipper-Format, Codes lernen (mit Unit IR), „Alle TV aus“ |
| **Musik** | MP3, WAV und FLAC von der SD-Karte, über Lautsprecher oder Kopfhörer |
| **Audio Lab** | Analyzer, Frequenzdetektor, DTMF-Decoder, Morse (langsam), Klatsch-Licht, WAV-Recorder |
| **Wasserwaage** | mit dem eingebauten Bewegungssensor (BMI270) |
| **Buddy** | Meerschweinchen Krümel: füttern, streicheln, Level, Trophäen, Geheimraum mit Spiel, Fundstücken und Tagebuch. Lässt sich auch mit NFC-Aufklebern füttern und streicheln (NFC > Krümelfutter). Krümel freut sich über gefundene Geräte und Netze. |
| **Notizen** | Texte tippen und auf der SD-Karte speichern |
| **SD-Karte** | Dateien ansehen, Datei-Transfer im Browser (WLAN oder eigener Hotspot), als USB-Stick am PC |
| **Einstellungen** | Deutsch/Englisch, Helligkeit, große oder riesige Schrift, Farbschema Dunkel oder Hell, drei Menü-Stile, Ton, Firmware-Update von der SD-Karte, Hinweis auf neue Versionen, an die Krümel alle 30 Minuten erinnert (bei WLAN-Verbindung wird dafür höchstens einmal täglich die Versionsliste auf GitHub abgefragt, abschaltbar unter „Updates“) |

## Zweitbildschirm (optional)

Ein ESP32-S3-Touchdisplay (LCDWiki ES3C35P) zeigt Menüs, GPS, Chat und Musik groß an und bedient den Cardputer per Finger.
Die Firmware für das Display **folgt später**,
eingeschaltet wird er am Cardputer unter „ESP-NOW“ > „Zweitbildschirm“.

**Warum das Display manchmal „Pause“ zeigt:** Der Funk zum Display belegt rund 55 KB Arbeitsspeicher, und der Cardputer ADV
hat keinen Zusatzspeicher (PSRAM). Außerdem teilen sich WLAN, ESP-NOW und Bluetooth ein Funkteil. Deshalb pausiert das Display bei

- **Bluetooth** (braucht zum Starten mindestens 80 KB freien Speicher),
- WLAN-Suche, Wardriving, Deauth-Wächter, eigenem Hotspot sowie ESP-NOW-Chat und -Scanner,
- USB-Speicher am PC,
- Musik, falls der Speicher nicht reicht (am ehesten bei FLAC).

Danach verbindet es sich von selbst wieder. Über ein Kabel am Grove-Anschluss entfällt der Funk zum Display, es soll dann auch
bei Bluetooth weiterlaufen. Der Kabelbetrieb ist eingebaut, aber am Gerät noch nicht getestet.

## So sieht es aus

| | |
|:---:|:---:|
| <img src="docs/bilder/start.png" width="360"><br>**Startbild** – Krümel begrüßt dich, unten siehst du, was schon bereit ist. | <img src="docs/bilder/menue.png" width="360"><br>**Hauptmenü** – ein großes Feld pro Funktion, mit Neuigkeiten direkt im Feld. Blättern mit den Pfeiltasten, Enter öffnet. |
| <img src="docs/bilder/menue_kacheln.png" width="360"><br>**Menü als Kacheln** – alternativer Menü-Stil: Symbol links, Name rechts, Auswahl gelb. | <img src="docs/bilder/menue_kruemel.png" width="360"><br>**Besuch im Menü** – wenn man eine Weile nichts drückt, schaut Krümel vorbei und sagt etwas. |
| <img src="docs/bilder/suche.png" width="360"><br>**WLAN-Suche** – Netze erscheinen schon während der Suche. Je näher an der Mitte, desto stärker das Signal. | <img src="docs/bilder/netze.png" width="360"><br>**Netzliste** – Schloss für geschützte Netze, Balken für die Signalstärke. |
| <img src="docs/bilder/gps.png" width="360"><br>**GPS-Suche** – zeigt, wie viele der vier nötigen Satelliten gut empfangen werden. | <img src="docs/bilder/uhr.png" width="360"><br>**Uhr** – die Landschaft wechselt mit der Tageszeit. |
| <img src="docs/bilder/wecker.png" width="360"><br>**Wecker** – klingelt mit Bild und Ton, `S` schlummert fünf Minuten. | <img src="docs/bilder/musik.png" width="360"><br>**Musik** – spielt MP3, WAV und FLAC von der SD-Karte (Ordner `/Musik`). |
| <img src="docs/bilder/buddy.png" width="360"><br>**Buddy-Seite** – Krümel in seinem Zimmer, mit Level, Erfahrung, Hunger und Laune. Füttern mit `F`, streicheln mit `S`. | <img src="docs/bilder/trophaeen.png" width="360"><br>**Trophäen** – für jeden Bereich gibt es einen Pokal. |
| <img src="docs/bilder/geheimraum.png" width="360"><br>**Krümels Geheimraum** – ab Level 4: Gurkenfangen-Spiel, Fundstücke und Tagebuch. | <img src="docs/bilder/system.png" width="360"><br>**System** – Version, freier Speicher, Laufzeit, Akku und Update von der SD-Karte. |
| <img src="docs/bilder/einstellungen.png" width="360"><br>**Einstellungen** – links die Einstellung, rechts der Wert. Gelb = an, dunkel = aus. | <img src="docs/bilder/hell_menue.png" width="360"><br>**Farbschema „Hell“** – ruhiges Grau mit Stahlblau, umschaltbar unter Einstellungen > Farben. |

<details>
<summary>English UI</summary>

The whole firmware can be switched to English (Settings → Language). Only Krümel's speech bubbles stay German.

| | |
|:---:|:---:|
| <img src="docs/bilder/menue_en.png" width="360"><br>**Main menu** | <img src="docs/bilder/suche_en.png" width="360"><br>**Wi-Fi scan** |
| <img src="docs/bilder/netze_en.png" width="360"><br>**Network list** | <img src="docs/bilder/uhr_en.png" width="360"><br>**Clock** |
| <img src="docs/bilder/buddy_en.png" width="360"><br>**Buddy page** | <img src="docs/bilder/geheimraum_en.png" width="360"><br>**Secret room** |
| <img src="docs/bilder/musik_en.png" width="360"><br>**Music player** | <img src="docs/bilder/einstellungen_en.png" width="360"><br>**Settings** |

</details>

Die Bilder sind am PC mit dem echten Programmcode der Firmware gezeichnet. Sie zeigen den aktuellen Stand
hier im Repository. Das neue Aussehen ist im Release v1.3 noch nicht enthalten, es kommt mit der nächsten Version.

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
- `sd_vorlagen/` – Dateien für die SD-Karte (IR-Codes aus Flipper-IRDB, NFC-Vorlage, Schnelltexte)
- `werkzeuge/` – Hilfsskripte (Umwandlung der Krümel-Sprites, Zeichnungen für Menü und Szenen)
- `webflasher/` – Webseite zum Installieren im Browser ([online](https://andibcool.github.io/KruemelOS/)). Das Voll-Image aus dem Release gehört nach `webflasher/firmware/`.
- `docs/bilder/` – Bildschirmfotos für diese Seite
- `platformio.ini` – Build-Konfiguration

## Lizenz
- **Code:** MIT-Lizenz, siehe [`LICENSE`](LICENSE).
- **Krümel-Grafiken** (Figur, Sprites, Animationen): eigene Lizenz, nur zusammen mit dieser
  Firmware bzw. Software des Urhebers nutzbar – siehe [`LIZENZ-KRUEMEL.md`](LIZENZ-KRUEMEL.md).
- **Titelbild** (`docs/bilder/titelbild.png`) und Bildausschnitte des Web-Flashers (`webflasher/bilder/*.webp`): mit ChatGPT erstellt und nachbearbeitet, nicht Teil der Krümel-Lizenz.
- **Fremde Bestandteile** (Bibliotheken, Daten) behalten ihre eigenen Lizenzen – siehe
  [`QUELLEN.md`](QUELLEN.md).

KrümelOS ist ein privates Projekt und **kein offizielles Produkt von M5Stack**.

## Status
In Entwicklung.
