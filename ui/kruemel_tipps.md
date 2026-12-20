# Krümels Hilfe je Bereich (Trophäen-Hilfe, 3 Stufen)

Krümel gibt pro Bereich Hilfe, die in **3 Stufen** wächst, je öfter er dort war
(Bereichs-Level Bronze → Silber → Gold, in `buddy.h` über `bereichXp`/`bereichLevel`).

- **Stufe 1 (Bronze):** grob wofür + **Zubehör** + wichtigste **Bedientasten** (sofort loslegen).
- **Stufe 2 (Silber):** was die **Untermenüs** machen + mehr Bedienung.
- **Stufe 3 (Gold):** Profi-Tipps, Feinheiten, rechtliche Hinweise.

**Pfeiltasten (Cardputer):** `;`=↑ hoch · `.`=↓ runter · `,`=← zurück/weniger · `/`=→ öffnen/mehr.
Weiter: `Enter` bestätigen · `ESC` zurück · `Fn+ESC` Menü · `Tab` Ansicht/Seite wechseln.
Inhalte stammen aus den echten Menüs/Hinweisen der Firmware (nicht geraten).
Der **Zubehör-Satz** sollte gelb hervorgehoben werden (sofort sichtbar, ob ein Cap nötig ist).

---

## WLAN  (kein Zubehör – eingebaut)
- **Bronze:** WLAN suchen & verbinden. Tasten: `;`/`.` (Pfeile) Netz wählen, `R` neu, `Enter` verbinden/Details, `ESC` zurück.
- **Silber:** Untermenüs: **Netze suchen** (Liste, verbinden), **Netzwerk-Tools** (eigenes Netz: Geräte per Ping-Sweep /24 finden, Ports prüfen), **Wardriving** (Netze mit Ort loggen). Kennwort: `Tab` zeigen, `Enter` ok.
- **Gold:** Verbundenes Netz: `T` trennen, `L` vergessen. Wardriving nur mit GPS sinnvoll. Netzwerk-Tools nur im eigenen Netz.

## GPS  (Zubehör: LoRa-Cap mit GNSS oder Unit GPS v1.1 am Grove)
- **Bronze:** Position, Satelliten, Kompass, Nach Hause. **Braucht LoRa-Cap (GNSS) oder GPS-Unit am Grove.** Tasten: `;`/`.` (Pfeile) wählen, `Enter` öffnen, `S` Wegpunkt, `A` Track, `ESC` zurück.
- **Silber:** **Nach Hause:** am Ziel `S` drücken, später zeigt ein Pfeil den Weg zurück (3 Ziele, `Tab` wechselt). Wegpunkte und Track (.gpx in /tracks) unter Standort.
- **Gold:** Erster Fix (Kaltstart) dauert am längsten – freier Himmel, still halten, danach schneller.

## LoRa  (Zubehör: LoRa-Cap SX1262 + Antenne)
- **Bronze:** Funk-Chat ohne WLAN/Handynetz. **Braucht LoRa-Cap + Antenne.** Protokoll wählen, `J` = Antenne dran. Menü: Chat, Nodes, Rolle bzw. Kanal. `Enter` sendet, `ESC` zurück.
- **Silber:** MeshCore: Nodes, Gerät wählen, `Enter` = Details, nochmal `Enter` = privat schreiben. Kanal: `#name` = offener Kanal, `Name` = private Gruppe. Visitenkarte senden, damit andere dich finden.
- **Gold:** Haken: grau = gesendet, grün = angekommen/weitergefunkt, rot ! = keine Bestätigung. Details zeigen Entfernung, Richtung und den Weg über Repeater. Größere Antenne = mehr Reichweite.

## Node / ESP-NOW  (kein Zubehör – eingebaut)
- **Bronze:** ESP-Geräte direkt finden & chatten, ohne Router. Tasten: `S` Suche, `A` alle, `Enter` Chat, `ESC` zurück.
- **Silber:** Zeigt andere Cardputer/ESP32 in Funkreichweite. Untermenü: Geräte suchen, alle anzeigen, dann `Enter` zum Chatten.
- **Gold:** Nur ESP-Geräte in Reichweite, keine Handys/Router. Kurze Distanz, dafür ganz ohne Infrastruktur.

## BT (Bluetooth)  (kein Zubehör – eingebaut)
- **Bronze:** Bluetooth scannen & orten. Tasten: `R` neu, `;`/`.` (Pfeile) wählen, `Enter` Details, `ESC` zurück.
- **Silber:** Untermenüs: **Geräte suchen** (Details, GATT auslesen mit `C`), **Bluetooth Wardriving** (mit Ort loggen), **Beacon senden**, **BLE-Tastatur** (tippt am gekoppelten Gerät), **Tracker-Finder** (AirTag & Co. orten).
- **Gold:** Tracker-Finder: `Enter` orten, Signal = Nähe. GATT zeigt Dienste/Werte. BLE-Tastatur braucht Kopplung.

## IR (Infrarot)  (kein Zubehör – IR-Sender eingebaut)
- **Bronze:** TV & Co. per Infrarot steuern. Tasten: `;`/`.` (Pfeile) Marke wählen, `Enter` senden, `ESC` zurück.
- **Silber:** Untermenüs: **Fernseher** (Marke wählen), **Lernen** (eigene Fernbedienung mit `Enter` aufnehmen), **SD: .ir abspielen** (aus /ir), **Störer** (Dauersignal).
- **Gold:** Lernen: `Enter` aufnehmen, dann speichern. Störer nur für eigene Geräte. Direkt aufs Gerät zielen.

## NFC  (Zubehör: NFC-Cap / PN532)
- **Bronze:** NFC-Tags lesen, klonen, emulieren. **Braucht NFC-Cap (PN532).** Tasten: `Enter` liest/schreibt, `ESC` stop.
- **Silber:** Tag auflegen, `Enter` liest. Auf leeren NTAG klonen (erst Original mit `D` auslesen, dann schreiben). Als Datei emulieren. Dumps auf SD unter /nfc.
- **Gold:** Nur eigene Tags. Verschlüsselte/gesicherte Karten lassen sich nicht einfach klonen.

## SubG (Sub-GHz)  (Zubehör: CC1101-Cap + passende Antenne)
- **Bronze:** Funk 315/433/868 MHz. **Braucht CC1101-Cap + passende Antenne.** Tasten: `Enter` wählen/senden, `;`/`.` (Pfeile) wählen, `R` Peak, `ESC` Band.
- **Silber:** Erst Band wählen. Untermenüs: **Signalstärke** (Peak messen), **Frequenz-Scanner** (aktive Frequenz suchen), **Aufnehmen & Senden**, **SD: .sub abspielen**.
- **Gold:** Antenne passend zum Band wählen, sonst schwache Reichweite. Aufnehmen & Senden gibt ein Signal wieder. Nur eigene Geräte.

---

## Code-Modell für `buddy.h`
Drei Textblöcke je Bereich; `fragenZeichnen()` baut daraus den sichtbaren Text je Stufe,
bricht um und scrollt. Reihenfolge der Bereiche: WLAN, GPS, LoRa, Node, BT, IR, NFC, SubG.

```c
// Stufe 1 (Bronze): grob wofür + Zubehör + Bedientasten
static const char *BEREICH_TIPP[B_ANZ] = {
  "WLAN suchen & verbinden. Tasten: ;/. (Pfeile) Netz wählen, R neu, Enter verbinden/Details, ESC zurück.",
  "Position, Satelliten, Kompass, Nach Hause. Braucht LoRa-Cap (GNSS) oder GPS-Unit am Grove. Tasten: ;/. (Pfeile) wählen, Enter öffnen, S Wegpunkt, A Track, ESC zurück.",
  "Funk-Chat ohne WLAN/Handynetz. Braucht LoRa-Cap + Antenne. Protokoll wählen, J = Antenne dran. Menü: Chat, Nodes, Rolle bzw. Kanal. Enter sendet, ESC zurück.",
  "ESP-Geräte direkt finden & chatten, ohne Router. Tasten: S Suche, A alle, Enter Chat, ESC zurück.",
  "Bluetooth scannen & orten. Tasten: R neu, ;/. (Pfeile) wählen, Enter Details, ESC zurück.",
  "TV & Co. per Infrarot steuern. Tasten: ;/. (Pfeile) Marke wählen, Enter senden, ESC zurück.",
  "NFC-Tags lesen, klonen, emulieren. Braucht NFC-Cap (PN532). Tasten: Enter liest/schreibt, ESC stop.",
  "Funk 315/433/868 MHz. Braucht CC1101-Cap + passende Antenne. Tasten: Enter wählen/senden, ;/. (Pfeile) wählen, R Peak, ESC Band.",
};
// Stufe 2 (Silber): Untermenüs + Bedienung
static const char *BEREICH_INFO[B_ANZ] = {
  "Untermenüs: Netze suchen (Liste, verbinden), Netzwerk-Tools (eigenes Netz: Geräte per Ping-Sweep /24 finden, Ports prüfen), Wardriving (Netze mit Ort loggen). Kennwort: Tab zeigen, Enter ok.",
  "Wegpunkte markieren, Track als .gpx in /tracks aufzeichnen, Kompass-Ansicht. Die Kopfzeile zeigt Fix und Satellitenzahl.",
  "MeshCore: Nodes, Gerät wählen, Enter = Details, nochmal Enter = privat schreiben. Kanal: #name = offener Kanal, Name = private Gruppe. Visitenkarte senden, damit andere dich finden.",
  "Zeigt andere Cardputer/ESP32 in Funkreichweite. Untermenü: Geräte suchen, alle anzeigen, dann Enter zum Chatten.",
  "Untermenüs: Geräte suchen (Details, GATT auslesen mit C), Bluetooth Wardriving (mit Ort loggen), Beacon senden, BLE-Tastatur (tippt am gekoppelten Gerät), Tracker-Finder (AirTag & Co. orten).",
  "Fernbedienung: + Neue, Namen tippen, dann Tasten lernen. Senden: Pfeile, Enter = OK, P Power, M Stumm, = und - Lautstärke. Tab = Lernen an/aus.",
  "Tag auflegen, Enter liest. Auf leeren NTAG klonen (erst Original mit D auslesen, dann schreiben). Als Datei emulieren. Dumps auf SD unter /nfc.",
  "Erst Band wählen. Untermenüs: Signalstärke (Peak messen), Frequenz-Scanner (aktive Frequenz suchen), Aufnehmen & Senden, SD: .sub abspielen.",
};
// Stufe 3 (Gold): Profi-Tipps + Feinheiten
static const char *BEREICH_PROFI[B_ANZ] = {
  "Verbundenes Netz: T trennen, L vergessen. Wardriving nur mit GPS sinnvoll. Netzwerk-Tools nur im eigenen Netz.",
  "Erster Fix (Kaltstart) dauert am längsten - freier Himmel, still halten, danach schneller.",
  "Radar braucht eigenen GPS-Fix. Größere Antenne = mehr Reichweite. Alle brauchen gleiches Protokoll/Frequenz.",
  "Nur ESP-Geräte in Reichweite, keine Handys/Router. Kurze Distanz, dafür ganz ohne Infrastruktur.",
  "Tracker-Finder: Enter orten, Signal = Nähe. GATT zeigt Dienste/Werte. BLE-Tastatur braucht Kopplung.",
  "Fertige Flipper-.ir-Dateien: SD: .ir abspielen, Datei öffnen, Tab = als Fernbedienung zeigen. IR-Unit an den Cardputer-Grove, nicht an die Cap.",
  "Nur eigene Tags. Verschlüsselte/gesicherte Karten lassen sich nicht einfach klonen.",
  "Antenne passend zum Band wählen, sonst schwache Reichweite. Aufnehmen & Senden gibt ein Signal wieder. Nur eigene Geräte.",
};
```

## Detailseite `fragenZeichnen(b)` (scrollbar + Umbruch)
- Kopf: „BEREICH – STUFE" (Bronze/Silber/Gold), kleiner Pokal links (in Stufen-Farbe).
- `st==0`: wie bisher „Krümel war hier noch nicht. Schau mal vorbei!".
- sonst Text zusammenbauen: `BEREICH_TIPP[b]` · ab `st>=2` + Leerzeile + `BEREICH_INFO[b]` · ab `st>=3` + Leerzeile + `BEREICH_PROFI[b]`.
- **Wortumbruch** auf Breite `W-16` (SCHRIFT_KLEIN), mit `textBreite` an Leerzeichen brechen.
- **Scroll-Fenster** (~6–7 Zeilen, Zeilenhöhe ~13) mit `;`/`.` scrollen, Scrollbalken rechts; Textbereich endet über dem Fuß.
- Fuß: „; . scrollen   ESC zurück".
- **Zubehör-Satz gelb** einfärben (Teilstring „Braucht …") – sofort sichtbar.
