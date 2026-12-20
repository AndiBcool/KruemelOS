# Prompt für Claude Code (Opus 4.8) — UI-Umbau Cardputer-ADV-Firmware

Kopiere den folgenden Block in Claude Code (im Ordner `D:\Claude-Projekte\Cardputer adv`):

---

Lies zuerst diese Dateien vollständig und halte dich exakt daran:
- `CLAUDE.md`
- `ui/UI-SPEC.md` (verbindliche Farben als RGB565, Geometrie, Designstand)
- `ui/icons.svg` (neues Symbol-Set, jedes Icon um (0,0), exakte Geometrie)
- `ui/menus_vorschau.html` (so sollen die Screens aussehen)

Baue das UI in `src/main.cpp` entsprechend um. Arbeite Schritt für Schritt und kompiliere nach jedem Schritt (`pio run`), damit nichts bricht. Alle Farben als RGB565 (nicht aus Hex schätzen), Hintergrund vor dem Zeichnen löschen, Text mittig (`setTextDatum`).

Aufgaben:
1. **Theme:** Ersetze `FARBEN[0]` ("Dunkel") durch:
   `{ "Dunkel", 0x0884, 0xFFFF, 0x9D16, 0x19CD, 0xFFFF, 0xF603, 0x6B90 },`
   (wärmeres Gelb, dunkler Grund, **graue** statt schwarze Schrift im gewählten Zustand). „Hell"/„Gelb" sinngemäß angleichen.
2. **Hauptmenü:** Stil 0 (große Einzelkachel) bleibt Default. Ergänze **Blätterpfeile ◀ ▶** links/rechts neben der Riesenkachel (vertikal mittig, Farbe `info`). Punkte unten bleiben. **Lange Namen fitten:** in `menueRiesen()` die Textbreite messen und bei Überlauf Schrift auf `SCHRIFT_MITTEL` verkleinern bzw. mit `passtEin` kürzen, damit der Name nie über die Kachel hinausragt (Beispiel „Sub-GHz (CC1101)").
3. **Symbole:** Schreibe `menuIcon()` auf das neue, gefüllte/runde Set aus `ui/icons.svg` um (gefüllte M5GFX-Primitive bzw. kleine Bitmaps). Normal = gelb (`wahl`), gewählt = grau (`wahlText`), ausgestanzte Löcher in Kachelfarbe. Ergänze passende kleine Icons auch für Untermenü-Einträge (Suchen, Netzwerk-Tools, Wardriving, Band, Dateien/Ordner …).
4. **Untermenüs vereinheitlichen:** ALLE Untermenüs/Listen im **Balken-Stil** (umrandete Kacheln, Symbol links + Text rechts), gewählt = gelbe Füllung / grauer Rand / graue Schrift+Symbol. Status An/Aus als 1/3-Kachel rechts (An = gelb, Aus = grau). D.h. die einfache `liste()` (volle gelbe Leiste ohne Icon) auf denselben Kachel-Stil mit Icon umstellen.
5. **Kopfzeile:** **Akku-Symbol entfernen**, nur noch Prozentzahl rechts anzeigen. Neue Einstellung „Akku: % / Symbol" (Standard %).
6. **LoRa-Chat (S_LORA):** Zeichne die drei Ansichten CHAT / GERAETE / RADAR nach `ui/chat_vorschau.html` und dem Abschnitt „LoRa-Chat" in `ui/UI-SPEC.md`. Die Logik in `lora.h` bleibt unverändert — nur das Rendering gestalten (Sprechblasen links grau/ rechts gelb mit Absender+dBm, Eingabezeile mit Sende-Button, Geräteliste mit Signal/GPS/dBm, Radar mit Ringen).
7. **Krümel-Hintergründe (buddy.h):** Ersetze das graue `fillScreen` in `zeichnen()` (Buddy-Fenster) und `raumZeichnen()` (Trophäenraum) durch die flächigen Hintergründe aus `ui/buddy_vorschau.html` / Abschnitt „Krümel-Hintergründe" in `ui/UI-SPEC.md`. Nur Hintergrund ergänzen — EXP-Leiste, rechte Stats, Krümel-Lauf, Regale/Pokale/Namen unverändert lassen und VOR diesen zeichnen. Alles mit `color565`/`fillRect`/Ellipsen im Streifen-Renderer (`- y0`).
8. **Krümel-Hilfe (buddy.h, 3 Stufen):** Ersetze `BEREICH_TIPP[B_ANZ][3]` durch das 3-Array-Modell aus `ui/kruemel_tipps.md` (Abschnitt „Code-Modell"): `BEREICH_TIPP[b]` = **Bronze** (grob wofür + Zubehör + Bedientasten inkl. Tab/Pfeile), `BEREICH_INFO[b]` = **Silber** (Untermenüs + Bedienung), `BEREICH_PROFI[b]` = **Gold** (Profi-Tipps). Reihenfolge/Indizes (WLAN, GPS, LoRa, Node, BT, IR, NFC, SubG) unverändert. Baue `fragenZeichnen()` zu einer **scrollbaren, wortumgebrochenen** Hilfeseite um: Kopf „Bereich – Stufe" + kleiner Pokal (in Stufen-Farbe); Text = TIPP, ab Stufe 2 zusätzlich INFO, ab Stufe 3 zusätzlich PROFI; Wortumbruch auf Breite `W-16` (SCHRIFT_KLEIN), Scrollen mit `;`/`.`, Scrollbalken rechts, Textbereich endet über dem Fuß „; . scrollen  ESC zurück". **Zubehör-Satz („Braucht …") gelb** (`wahl`) einfärben. Vorlage: `ui/kruemel_hilfe_vorschau.html`.

**WICHTIG — NICHT anfassen:**
- **Musik** (`mp3.h` / S_MP3): Der MP3-Player im Winamp-Stil ist fertig und soll unverändert bleiben.
- **Krümel / Buddy** (`buddy.h`, `kruemel_bilder.h`, S_BUDDY): Der laufende Guinea-Buddy ist fertig und bleibt unverändert.
Diese beiden Screens NICHT umbauen, nur ihre Menü-Icons im neuen Stil sind ok.

Prüfe am Ende jeden Screen gegen `ui/menus_vorschau.html` und nenne mir, was du geändert hast.

---
