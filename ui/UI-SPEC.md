# Cardputer ADV — UI-Spezifikation (verbindlich)

> **Referenz fürs UI. Exakt einhalten — nicht raten.** Abgeglichen mit `src/main.cpp`.
> Mockups: `ui/menus_vorschau.html` (alle Screens + Symbole), Icon-Quellen: `ui/icons.svg`. Raster 240×135, 1 Einheit = 1 Pixel.
> Konstanten im Code: `W=240, H=135, KOPF=26, FUSS=18`.

## Designstand (freigegeben 05.12.)
- **Hauptmenü:** große Einzelkachel (**Stil 0**) als Default, **mit Blätterpfeilen ◀ ▶** links/rechts (y mittig; Navigation bleibt `;`/`.`). Punkte unten = Position. **Langer Name muss in die Kachel passen:** Schrift automatisch verkleinern (sonst `passtEin`-Kürzung), **nie** über den Rand links/rechts (Beispiel „Sub-GHz (CC1101)").
- **Alle Untermenüs & Listen: Balken-Stil** — umrandete Kacheln, Symbol **links** + Text rechts, gewählt = gelbe Füllung / grauer Rand / **graue** Schrift+Symbol. Status (An/Aus) als 1/3-Kachel rechts: An = gelb, Aus = grau. (Die alte „volle gelbe Leiste ohne Icon" aus `liste()` wird auf diesen Balken-Stil mit Icon vereinheitlicht.)
- **Kopfzeile:** **nur Akku-Prozent** rechts, **Akku-Symbol weglassen** (spart Platz). In Einstellungen Option **„Akku: % / Symbol"** (Standard %).
- **Symbole:** neues gefülltes/rundes Set, siehe `ui/icons.svg` + Galerie. In `menuIcon()` nachzeichnen (gefüllte Primitive) oder als kleine Bitmaps. Gewählt = graue Füllfarbe (`wahlText`), Loch = Kachelfarbe.
- **NICHT anfassen:** der große **Krümel/Buddy** (laufender Guinea-Buddy) bleibt unverändert. Der Musikplayer hat seit dem 31.12.2026 ein neues Aussehen, siehe „Musikplayer“.

## Warum sah es in der Firmware bisher anders aus?
1. **Farbraum:** M5GFX rechnet in **RGB565**. Die `Farben`-Struktur nutzt bereits RGB565 — die Zielwerte unten also 1:1 ins `FARBEN`-Array übernehmen, nicht aus Hex schätzen.
2. **Falsches Theme aktiv / falsche Werte:** Die Werte unten sind fix.
3. **Text nicht mittig:** vertikal über die Grundlinie `y + (h + s.gross)/2` zentrieren (macht der Code schon — Werte nicht verändern).
4. **Hintergrund nicht gelöscht** vor dem Neuzeichnen.

## Farben — Zielwerte für `FARBEN[0] "Dunkel"` (RGB565)
Struktur: `{ name, hg, text, info, kopf, kopfText, wahl, wahlText }`

| Feld | Bedeutung | Wert | ~Hex |
|---|---|---|---|
| `hg` | Hintergrund / Kachelfüllung normal | `0x0884` | #0B1120 |
| `text` | Schrift normal | `0xFFFF` | #FFFFFF |
| `info` | Rand-wenn-gewählt, Scrollbalken, inaktive Punkte, Status „Aus" | `0x9D16` | #9AA2B1 |
| `kopf` | Kopfleiste | `0x19CD` | #1E3A6B |
| `kopfText` | Titel/Uhr | `0xFFFF` | #FFFFFF |
| `wahl` | Akzent: Rand+Symbol normal / Füllung wenn gewählt/an | `0xF603` | #F4C01E |
| `wahlText` | Schrift+Symbol wenn gewählt/an — **Grau, nicht Schwarz** | `0x6B90` | #6B7280 |

→ **Eine Zeile zum Ersetzen:**
`{ "Dunkel", 0x0884, 0xFFFF, 0x9D16, 0x19CD, 0xFFFF, 0xF603, 0x6B90 },`

(Vorher war `wahl = 0xFFE0` reines Gelb und `hg = 0x0000` reines Schwarz — daher der Unterschied zum Mockup. Das wärmere Gelb `0xF603` + dunkler Grund `0x0884` ergeben das Mockup-Aussehen. „Hell"/„Gelb" nach Geschmack analog anpassen.)

## Kachel-Zustände (gilt für Liste und Untermenüs)
| Zustand | Füllung | Rand (2 px) | Symbol | Schrift |
|---|---|---|---|---|
| Normal | `hg` | `wahl` (gelb) | `wahl` (gelb) | `text` (weiß) |
| Gewählt / An | `wahl` (gelb) | `info` (grau) | `wahlText` (dunkel) | `wahlText` (dunkel) |
| Status „Aus" | `hg` | `info` (grau) | – | `info` (grau) |

Symbol **links**, Beschriftung **rechts daneben** (gut lesbar) — nie klein darunter. (Ausnahme: Stil 0, siehe unten.)

## Hauptmenü — drei Stile (`menuStil`), Default = 0
`EINST → "Menü-Stil"` schaltet: **0 = Einzeln**, 2 = Liste. (1 = Kacheln gab es bis v1.3, wird als Liste gelesen.)

### Stil 0 — Einzeln (EINE Riesenkachel) ← aktuell gewünscht · `ui/main_menu.svg`
Ein Menüpunkt groß, Blättern mit `;` / `.`, Positionspunkte unten.
| Element | Wert |
|---|---|
| Kachel | x `24`, y `KOPF+4 = 30`, b `W-48 = 192`, h `79`, Radius `10` |
| Füllung / Rand | Füllung `hg`; **2 px** Rand `wahl` (gelb) |
| Symbol | zentriert bei (`W/2=120`, `y+30=60`), Skala `1.8`, Farbe `wahl` |
| Name | zentriert, Grundlinie `y+h-12 = 97`, Farbe `text`. `SCHRIFT_GROSS`, aber **wenn breiter als Kachel-Innenbreite → auf `SCHRIFT_MITTEL` verkleinern bzw. `passtEin` kürzen**. Nie überstehen. |
| Positionspunkte | 13 Stück, y `H-7=128`, r `2`, Abstand `10`, ab x `60`; aktiv `wahl`, sonst `info` |
| Pfeile ◀ ▶ | optisch optional (Navigation real über Tasten) |

### Stil 2 — Liste (3 sichtbar, scrollt; bei Schrift „Riesig“ 2) · siehe `liste()`
| Element | Wert |
|---|---|
| Kachel | x `6`, b `W-16 = 224`, Zeilenhöhe `(H-KOPF-FUSS)/3 ≈ 30`, Kachelhöhe `zeile-3 = 27`, Radius `7` |
| Symbol | links bei (`x+19`, `y+h/2`), Skala `1.0` |
| Text | ab x `x+38`, vertikal mittig |
| Scrollbalken | x `W-4 = 236`, Breite `3`, Farbe `info` |

## Untermenü — 2/3 Beschreibung + 1/3 Status (`kachelListe`) · `ui/submenu.svg`
Linke Kachel (2/3) = Beschreibung + Symbol; rechte Kachel (1/3) = Status, nur wenn ein Wert da ist.
- Zustände wie oben. **Status:** „An" = gelb/ grauer Rand/ dunkle Schrift; „Aus" = `hg`/ grauer Rand/ graue Schrift.
- Gewählte Zeile: 2/3-Kachel im Gewählt-Stil (gelb, grauer Rand, dunkle Schrift).
- Sichtbare Zeilen: `3` (bei Riesen-Schrift `2`).

## Menüpunkte (echt aus `main.cpp`) — Icons existieren bereits in `menuIcon()`
Hauptmenü (13): **WLAN, Bluetooth, GPS, Uhr, LoRa, NFC, Sub-GHz (CC1101), Infrarot, Musik, Buddy, Notizen, SD-Karte, Einstellungen.**
- WLAN → Untermenü: Netze suchen · Netzwerk-Tools · Wardriving
- SD-Karte → Untermenü: Dateiansicht · Web-Daten
- Einstellungen: Licht · Schrift · Farben · Menü-Stil · Ton · Krümeltöne · System
- Icons sind als Vektor-Primitive in `menuIcon(Seite ziel, ...)` gezeichnet — hier **nichts neu erfinden**, nur Stil/Skalierung einhalten.

## Buddy = „Krümel" (Meerschweinchen)
Bilder in `kruemel_bilder.h`; läuft unten durchs Hauptmenü. Im Mockup als brauner Platzhalter unten rechts.

## LoRa-Chat (S_LORA) · `ui/chat_vorschau.html`
Drei Ansichten (Code `lora.h`: `CHAT`, `GERAETE`, `RADAR`) — nur das Zeichnen gestalten, Logik bleibt.
- **Kopf:** „LoRa – Chat/Geräte/Radar" + rechts Akku-%. Im Chat zusätzlich grüner Punkt + „AN" wenn `an`.
- **Chat (Sprechblasen):**
  - Eingehend (links): Blase `fill = COL_TILE`, Text weiß, Radius 9, ab x 8, Breite nach Textlänge. Darüber Meta: Absender (**`wahl`/gelb, fett, 9 px**) + „ · −xx dBm" (`info`). dBm aus `getRSSI()`.
  - Eigen (rechts, Absender == `name()`): Blase `fill = wahl` (gelb), Text `wahlText` (grau), rechtsbündig. Meta rechts oben: „ich · hh:mm" (`info`).
  - **Eingabezeile** unten (y≈114, h≈17): Rahmen `info`, Text „Nachricht… (n/60)" (`HOECHSTENS = 60`). Rechts Sende-Button (gelb, Pfeil in `wahlText`).
- **Geräte:** Balken-Liste (Stil 1). Pro Zeile: Name links; rechts GPS-Pin (nur wenn `hatOrt`), Signalbalken (Anzahl nach dBm), dBm-Zahl. Gewählt = gelb.
- **Radar:** eigene Position = Mitte (`wahl`), konzentrische Ringe (`COL_TILE`, Beschriftung z. B. „Ring = 100 m"), Geräte als Punkte nach Richtung/Entfernung aus GPS; Geräte ohne Ort erscheinen hier nicht. Optional dünner Sweep-Sektor.

## Krümel-Hintergründe (buddy.h) · `ui/buddy_vorschau.html`

**Stand 31.12.2026 (gilt vor den älteren Einzelmaßen unten):** Maßgeblich ist der Code in `src/buddy.h`, Bilder davon liegen in `docs/bilder/`.
- Alle Räume, Tagebuch und Fundstücke werden in vollen Farben in Streifen gezeichnet: `verlauf()`, `licht()`, `tafel()`, `fuss()` in `buddy.h`.
- Truhe, Pult, Teller und die 14 Fundstücke sind Bilder aus `src/fund_bilder.h`, erzeugt von `werkzeuge/fundstuecke.py` (dunkler Umriss wie Krümel).
- Gewählte Station im Geheimraum: goldener Umriss, Schein und Pfeil statt Kasten. Krümel selbst bleibt unverändert.
Flächig gezeichnet (fillRect/Linien/Ellipsen), **dunkel** → weißer/grauer Text bleibt lesbar. Alles absolute y, im Streifen-Renderer wie gehabt mit `- y0`. Farben als `c.color565(r,g,b)`.

**Buddy-Fenster (`zeichnen`)** — Hintergrund VOR dem vorhandenen Overlay zeichnen; rechte Stats (x≥170), EXP-Leiste (x26–120, y26–33) und unteres Krümel-Laufband frei lassen:
- Boden: `fillRect(0,112,W,23, 46,33,20)`; Kante `fillRect(0,110,W,2, 74,54,38)`; 3 Dielenfugen `drawFastVLine` bei x=40/110/185, y112–135, (36,26,16).
- Teppich: `fillEllipse(78,126,60,7, 36,48,73)`.
- Fenster links: `fillRoundRect(10,42,52,44,2, 22,40,74)` + 2px-Rahmen (55,69,106); Sprossen `drawFastVLine(36,42,44)` + `drawFastHLine(10,64,52)`; Mond `fillCircle(52,52,5, 244,192,30)`; 2 Sterne (174,184,208) bei (20,50)/(27,56).
- Wandbild Mitte: `fillRoundRect(98,40,30,22,1, 22,40,74)` + Rahmen (55,69,106); kleines Herz accent bei ~(113,52).
- Pflanze links unten: Topf `fillRect(8,118,14,12, 107,74,40)`; 3 Blätter `fillEllipse …(46,107,58)` bei (11,112)/(18,110)/(24,113).
- Heuhaufen (groß, Boden, bis zur rechten Ecke der Laune-Leiste ~x232; vor Krümel): Basis `fillEllipse(152,123,80,19, 168,140,66)` + `fillEllipse(128,113,36,12, 184,154,70)` + hellere Kuppe `fillEllipse(120,106,19,9, 201,169,74)`; einige Halme als kurze `drawLine` (dunkel 122,94,34) quer über den Haufen, ein paar oben rausstehend (hell 216,190,106). Laune-Leiste und Krümel werden danach darüber gezeichnet → bleiben lesbar.

**Trophäenraum (`raumZeichnen`)** — Hintergrund VOR Kopf/Pokalen; Regal-y bleiben 60 & 110, Spalten cx 30/90/150/210:
- Rückwand `fillRect(6,20,228,108, 22,17,11)`.
- Pfosten `fillRect(0,18,6,114, 74,51,32)` und `fillRect(234,18,6,114, …)`; oberer Rahmen `fillRect(0,18,W,4, 74,51,32)`.
- (optional, dezent) Spotlight-Ellipsen (29,23,16) hinter jeder Pokalspalte.
- Regalbrett je r statt der 3px-Linie: `fillRect(6,regal,228,6, 107,74,40)` + Oberkante `fillRect(6,regal,228,1, 138,98,56)` + Schattenlinie `fillRect(6,regal+6,228,2, 7,7,7)`. Pokale sitzen mit Basis auf `regal`.
- Kopf, Pokale (`trophaeeZeichnen`), Auswahl-Rahmen und Namen danach wie bisher.

## M5GFX-Hinweise
- Füllen `fillRoundRect`, Rand 2 px per zweitem `drawRoundRect(x+1,y+1,w-2,h-2,r-1,...)` (macht Stil 0 bereits so).
- Immer in den `bild`-Canvas/Sprite zeichnen und per `pushSprite` ausgeben (flackerfrei).

## Großes Hauptmenü und Lauftext (Stand 31.12.2026)
- **Nur** das Hauptmenü im großen Stil ist abgesetzt: Kachel 192×77 px bei (24, 31) mit Verlauf, 2 px goldenem Rand und Schatten,
  Zeichen 44 px aus `src/symbole.h` (erzeugt von `werkzeuge/symbole.py`) in dunklem Feld, Name fett in `SCHRIFT_GROSS`.
  Zeichnen über `src/stil.h` (eigene Farbtabelle, kein zusätzlicher Bildspeicher).
- Der Menü-Stil „Liste“ und die Untermenüs sind abgesetzt (`zeileAbgesetzt()`),
  behalten aber die Zeichen aus `menuIcon()` und ihre Schriftgröße.
- **Schrift wird nie kleiner, damit ein Text passt.** In der gewählten Zeile läuft er durch (`laufText()`), sonst Kürzung mit „..“.
- Krümel bleibt unverändert.
- **Alle übrigen Seiten** nutzen den abgesetzten Kopf aus `rahmen()`, dunkelblauen Grund, Tastenkappen in der Fußzeile
  und dunkle Schrift auf Gelb.

## Szenen: Bilder über der Seite (Stand 31.12.2026)
- Startbild, Suchscheibe (WLAN/Bluetooth), GPS-Himmel, „Keine Karte“/„Kein GPS“, Uhr nach Tageszeit, Gurke beim Update und
  Weckerbild liegen in `src/szenen.h`, die Zeichnungen in `src/szenen_bilder.h` (erzeugt von `werkzeuge/szenenbilder.py`).
- Die Seite zeichnet wie immer Kopf, Texte und Fußzeile und setzt `szene::art`; das Bild kommt beim Ausgeben in 16 Bit dazu.
- Große Menükachel: Gibt es etwas zu melden (`menueInfo()`), rückt das Zeichen nach links, rechts stehen zwei Zeilen in
  `SCHRIFT_KLEIN`, neue Texte bekommen eine rote Zahl. Sonst bleibt die Kachel unverändert.
- Netzliste: Schloss und vier Signalbalken (grün/gelb/rot), der genaue Wert steht in den Details.
- Die Bilder gelten in beiden Farbschemen.

## Farbschemen (Stand 31.12.2026)
- Es gibt nur noch **Dunkel** und **Hell**. Gelb ist entfallen; ein gespeichertes Gelb wird beim Start zu Dunkel.
- Hell = Hellgrau mit Stahlblau: Grund `0xCE9B`, Text `0x0000`, Info `0x4208`, Kopf und Auswahl `0x19EB`, Schrift darauf `0xFFFF`.
  Kacheln sind heller als der Grund, der gewählte Punkt und „An“ sind stahlblau. Verläufe stehen in `TOENE` in `src/stil.h`.
- Krümels Räume sind in beiden Schemen dunkel und bekommen immer die Farben von „Dunkel“.

## Kleiner Krümel
- 24×17 Pixel, 4 Schritte, `src/mini_kruemel.h` (erzeugt von `werkzeuge/mini_kruemel.py`), gezeichnet von `szene::mini()`.
- Läuft im Hauptmenü unten (y 118) bis kurz vor „Enter öffnen“ und lässt links Platz für „Musik“ und „Web“.
- **Nie zusammen mit dem großen Krümel zeigen**, auch nicht auf dem Zweitbildschirm.

## Musikplayer
- Links fünf Titel (17 px je Zeile, `SCHRIFT_MITTEL`), ohne Dateiendung. Der gewählte und der laufende Titel laufen durch,
  die anderen stehen still und enden mit „..“.
- Rechts Spielzeit, Länge (falls Platz), Fortschritt und Equalizer. Darauf hüpft der kleine Krümel mit Noten;
  bei Pause, Stopp und Fehler steht er still und darüber steht das Wort.
- Unten die Tasten in einer Zeile, Lautstärke als sechs Balken. Kein Plattenspieler.
