# KrümelOS

[Deutsch](README.md) · **English**

![KrümelOS – Pocket-Sized Power: Krümel the guinea pig with a Cardputer ADV](docs/bilder/titelbild.png)

**KrümelOS** is custom firmware for the **M5Stack Cardputer ADV**: radio and diagnostic tools (Wi-Fi, BLE, NFC, IR and sub-GHz), **LoRa messaging**, a file server and a guinea pig companion called Krümel ("crumb"), all with a user interface that is easy to read. It is a private **learning and hobby project**.

The whole interface can be switched to English (Settings → Language). Only Krümel's speech bubbles stay German.

## Quick start

**Easiest, in the browser:** [open the web flasher](https://andibcool.github.io/KruemelOS/) (Chrome or Edge on a computer), connect the Cardputer ADV by USB and install. An existing Launcher will be replaced.

Or by hand:

1. **Get the file** from the [latest release](https://github.com/AndiBcool/KruemelOS/releases/latest).
2. **Install it**, depending on what runs on your Cardputer:
   - **With the Launcher (bmorcelli):** copy `KruemelOS_v…_launcher.bin` to the SD card and install it in the Launcher under “SD”. The Launcher stays in place.
   - **Without the Launcher:** flash `KruemelOS_v…_vollimage.bin` by USB to address `0x0`. This replaces the current firmware and clears the internal memory.
   - **KrümelOS already runs on its own:** put `launcher.bin` into the `/update` folder of the SD card (as the only `.bin` there), open Settings > System and press U.
3. **Insert an SD card:** settings and Krümel's progress are backed up there too.
4. **Go:** browse with the arrow keys, open with Enter, go back with ESC. You can change the language in Settings.

Before updating, read the notes on the release page. They explain how to keep Krümel's progress.

## Features

| Area | What it does |
|---|---|
| **Wi-Fi** | Find and join networks, Wi-Fi analysis (channels, signal strength), deauth detector, find devices on the network, wardriving with WiGLE export |
| **Bluetooth** | Find devices, tracker finder (AirTag and others), skimmer and Flipper detection, BLE keyboard and BLE remote, Bluetooth wardriving |
| **GPS** | Position, satellites with sky view, compass, "back home" (arrow and distance to saved places), tracks as GPX |
| **Clock** | Time (set by Wi-Fi or GPS), alarm, world clock |
| **LoRa** | Text chat with public and private channels, device list and radar. Quick texts and your own position with Fn+T; add your own sentences to `/chat/texte.txt` on the SD card, one per line |
| **ESP-NOW** | Chat and scanner directly between ESP32 devices, no Wi-Fi router needed, also with quick texts (Fn+T) |
| **NFC** | Read cards (NFC-A), "Card info" page, Card Check. Dump, write, clone and emulate NTAG stickers, show their content in plain text, type a link or text right on the device, write a Wi-Fi sticker for the connected network (all tested on the device with NTAG 215). Detect NFC-B, NFC-F (FeliCa) and NFC-V (ISO 15693); these three are not yet tested with real cards |
| **Sub-GHz (CC1101)** | Signal strength, scanner, record and send, play files from the SD card (315/433/868 MHz) |
| **Infrared** | Remote control files in Flipper format, learn codes (with Unit IR), "All TVs off" |
| **Music** | MP3, WAV and FLAC from the SD card, over the speaker or headphones |
| **Audio Lab** | Analyzer, frequency detector, DTMF decoder, Morse (slow), clap light, WAV recorder |
| **Spirit level** | Uses the built-in motion sensor (BMI270) |
| **Buddy** | Krümel the guinea pig: feeding, petting, levels, trophies, a secret room with a game, finds and a diary. Can also be fed and petted with NFC stickers (NFC > Feed Krümel). Krümel is happy about every device and network you find. |
| **Notes** | Type texts and save them to the SD card |
| **SD card** | Browse files, transfer files in the browser (Wi-Fi or own hotspot), use as a USB drive on a PC |
| **Settings** | German/English, brightness, large or huge font, dark or light color scheme, three menu styles, sound, firmware update from the SD card, notice about new versions, with a reminder from Krümel every 30 minutes (when connected to Wi-Fi, the version list on GitHub is checked at most once a day; can be turned off under "Updates") |

## Screenshots

| | |
|:---:|:---:|
| <img src="docs/bilder/start_en.png" width="360"><br>**Start screen** – Krümel says hello, the bottom line shows what is ready. | <img src="docs/bilder/menue_en.png" width="360"><br>**Main menu** – one large field per function, with news right inside it. Browse with the arrow keys, open with Enter. |
| <img src="docs/bilder/menue_kacheln_en.png" width="360"><br>**Tile menu** – alternative style: icon on the left, name on the right, selection in yellow. | <img src="docs/bilder/menue_kruemel_en.png" width="360"><br>**A visit in the menu** – if you leave the keys alone for a while, Krümel drops by and says something (always in German). |
| <img src="docs/bilder/suche_en.png" width="360"><br>**Wi-Fi scan** – networks show up while scanning. The closer to the center, the stronger the signal. | <img src="docs/bilder/netze_en.png" width="360"><br>**Network list** – a lock for protected networks, bars for signal strength. |
| <img src="docs/bilder/gps_en.png" width="360"><br>**GPS search** – shows how many of the four satellites you need are received well. | <img src="docs/bilder/uhr_en.png" width="360"><br>**Clock** – the landscape changes with the time of day. |
| <img src="docs/bilder/wecker_en.png" width="360"><br>**Alarm** – rings with picture and sound, `S` snoozes for five minutes. | <img src="docs/bilder/musik_en.png" width="360"><br>**Music player** – plays MP3, WAV and FLAC from the `/Musik` folder on the SD card. |
| <img src="docs/bilder/buddy_en.png" width="360"><br>**Buddy page** – Krümel at home, with level, experience, hunger and mood. | <img src="docs/bilder/trophaeen_en.png" width="360"><br>**Trophies** – one cup for each area. |
| <img src="docs/bilder/geheimraum_en.png" width="360"><br>**Secret room** – from level 4: the cucumber game, finds and the diary. | <img src="docs/bilder/system_en.png" width="360"><br>**System** – version, free memory, uptime, battery and update from the SD card. |
| <img src="docs/bilder/einstellungen_en.png" width="360"><br>**Settings** – setting on the left, value on the right. Yellow = on, dark = off. | <img src="docs/bilder/hell_menue_en.png" width="360"><br>**Light color scheme** – calm gray with steel blue, under Settings > Colors. |

The pictures are drawn on a PC with the real program code of the firmware. They show the current state of this repository. The new look is not part of release v1.3 yet, it comes with the next version.

## Second screen (optional)

An ESP32-S3 touch display (LCDWiki ES3C35P) shows menus, GPS, chat and music in a large view and controls the Cardputer by touch. The display firmware **will follow later**. Turn it on in the ESP-NOW menu of the Cardputer.

**Why the display sometimes shows "Paused":** the radio link to the display uses about 55 KB of memory, and the Cardputer ADV has no extra memory (PSRAM). Wi-Fi, ESP-NOW and Bluetooth also share one radio. So the display pauses during

- **Bluetooth** (needs at least 80 KB of free memory to start),
- Wi-Fi scans, wardriving, the deauth detector, the device's own hotspot, and ESP-NOW chat and scanner,
- USB drive mode,
- music, if memory runs short (most likely with FLAC).

Afterwards it reconnects by itself. With a cable on the Grove port there is no radio link to the display, so it should keep running during Bluetooth too. Cable mode is built in but not yet tested on the device.

## Scope and use

All radio and security functions are meant for **authorized tests on your own hardware and networks** and for **learning**. Some transmit functions may be restricted by law, depending on your country.

## Hardware

- M5Stack Cardputer ADV (ESP32-S3, 8 MB flash, ST7789V2 240×135, TCA8418 keyboard, ES8311 audio, BMI270)
- Caps (plugged in on top, one at a time): **LoRa-1262** (SX1262 + GNSS) and **CC1101 & NFC**. Turn the device off before changing the cap.
- Grove modules on the **Grove port of the Cardputer** (switch set to 5VOUT), not on the cap:
  - **M5Stack Unit GPS v1.1** – GPS without the LoRa cap (data line G1/G2 is detected automatically)
  - **M5Stack Unit IR** – receiver for learning remote control codes (IR_RX on G1); sending uses the built-in IR LED (G44)

## Build

- **PlatformIO** (Arduino-ESP32 2.0.17, M5GFX), environment `cardputer-adv`
- `pio run -e cardputer-adv` builds, `pio run -e cardputer-adv -t upload` flashes

## Folders

- `src/` – firmware source code (comments are in German)
- `lib/` – Ed25519/X25519 and the audio decoders
- `ui/` – UI templates and specification
- `sd_vorlagen/` – files for the SD card (IR codes from Flipper-IRDB, NFC template, quick texts)
- `werkzeuge/` – helper scripts (sprite conversion, drawings for menu and scenes)
- `webflasher/` – web page for installing from the browser ([online](https://andibcool.github.io/KruemelOS/)). Put the full image from the release into `webflasher/firmware/`.
- `docs/bilder/` – pictures for this page

## License

- **Code:** MIT license, see [`LICENSE`](LICENSE).
- **Krümel artwork** (character, sprites, animations): separate license, may only be used together with this firmware or other software by the author. See [`LIZENZ-KRUEMEL.md`](LIZENZ-KRUEMEL.md).
- **Title picture** (`docs/bilder/titelbild.png`) and web flasher picture parts (`webflasher/bilder/*.webp`): made with ChatGPT and edited, not covered by the Krümel license.
- **Third-party parts** (libraries, data) keep their own licenses. See [`QUELLEN.md`](QUELLEN.md).

KrümelOS is a private project and **not an official M5Stack product**.

## Status

In development.
