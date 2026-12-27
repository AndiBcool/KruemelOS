// =====================================================================
//  mp3.h - Musikplayer (Winamp-Look als Untermenue "Musik")
//  Liest .mp3, .wav und .flac aus /Musik auf der SD, laeuft im Hintergrund.
//  Ausgabe ueber den ES8311-Codec (Pins/Register wie ton.h).
//  Decoder (frei lizenziert, lib/freie_decoder): minimp3 (CC0),
//  dr_flac / dr_wav (Public Domain oder MIT-0).
//  Vorbild fuer Aufbau und Optik: AndyAiCardputer/mp3-player-winamp-cardputer-adv (MIT).
//
//  Kein PSRAM -> bewusst sparsam: ein Titel offen, kleine Puffer.
//  SD-Zugriffe laufen ueber sdNimm()/sdGib() (geraet.h), damit der
//  Audio-Task und der Hauptablauf sich nicht auf dem SPI-Bus stoeren.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <SD.h>
#include <driver/i2s.h>
#include <vector>
#include <algorithm>
#include "geraet.h"                    // sdNimm()/sdGib()
#include "minimp3.h"
#include "dr_flac.h"
#include "dr_wav.h"

// --- Ausgabe ueber den ES8311-Codec ----------------------------------
// Belegt I2S_NUM_1 (wie ton.h). Solange der Player laeuft, bleiben die
// kurzen Toene gesperrt (ton.gesperrt), damit sich beide nicht am I2S-
// Treiber stoeren.
class AusgabeES8311 {
public:
  bool begin(int hz) {
    if (installiert) { rate(hz); return true; }
    i2s_config_t c = {};
    c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
    c.sample_rate = hz > 0 ? hz : 44100;
    c.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    c.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    c.dma_buf_count = 6;               // ~70 ms Puffer (12 KB). Gemessen: Dekodieren+SD
                                       // brauchen nur ~25 % der Zeit, mehr Puffer ist
                                       // unnoetig und fehlte sonst dem FLAC-Decoder.
    c.dma_buf_len = 512;
    c.tx_desc_auto_clear = true;
    if (i2s_driver_install(I2S_NUM_1, &c, 0, nullptr) != ESP_OK) return false;
    i2s_pin_config_t pin = {};
    pin.mck_io_num = I2S_PIN_NO_CHANGE;
    pin.bck_io_num = 41;
    pin.ws_io_num = 43;
    pin.data_out_num = 42;
    pin.data_in_num = I2S_PIN_NO_CHANGE;
    i2s_set_pin(I2S_NUM_1, &pin);
    reg(0x00, 0x80); reg(0x01, 0xB5); reg(0x02, 0x18); reg(0x0D, 0x01);
    reg(0x12, 0x00); reg(0x13, 0x10); reg(0x32, 0xBF); reg(0x37, 0x08);
    installiert = true;
    hzJetzt = c.sample_rate;
    return true;
  }

  void rate(int hz) {
    if (installiert && hz > 0 && hz != hzJetzt) { i2s_set_sample_rates(I2S_NUM_1, hz); hzJetzt = hz; }
  }

  // pcm: 'frames' Abtastwerte je Kanal, verschraenkt (L,R,L,R ... oder mono).
  // Der ES8311 ist ein MONO-Codec (ein Lautsprecher): L+R mischen, sonst
  // fehlen hart links/rechts gemischte Anteile. Derselbe Wert auf beide
  // I2S-Slots. Ausgabe immer in ganzen Bloecken, damit L/R nie verrutscht;
  // das blockierende i2s_write gibt das Abspieltempo vor.
  void schreiben(const int16_t *pcm, int frames, int kanaele, int verst16) {
    for (int i = 0; i < frames; i++) {
      int32_t m = kanaele >= 2 ? ((int32_t)pcm[i * kanaele] + pcm[i * kanaele + 1]) / 2 : pcm[i];
      m = (m * verst16) >> 4;          // Lautstaerke (16 = 1,0)
      if (m > 32767) m = 32767; else if (m < -32768) m = -32768;
      puffer[gefuellt * 2] = puffer[gefuellt * 2 + 1] = (int16_t)m;
      if (++gefuellt >= RAHMEN) blockRaus();
    }
  }

  void stop() {
    if (!installiert) return;
    i2s_driver_uninstall(I2S_NUM_1);
    installiert = false;
    gefuellt = 0;
  }

private:
  static const int RAHMEN = 512;       // Frames je Block (~12 ms)
  int16_t puffer[RAHMEN * 2];
  int gefuellt = 0, hzJetzt = 0;
  bool installiert = false;

  void blockRaus() {
    const uint8_t *p = (const uint8_t *)puffer;
    size_t rest = (size_t)gefuellt * 4, ab = 0;
    while (rest) {
      size_t fertig = 0;
      if (i2s_write(I2S_NUM_1, p + ab, rest, &fertig, pdMS_TO_TICKS(200)) != ESP_OK) break;
      if (fertig == 0) break;          // DMA dauerhaft dicht -> Rest verwerfen
      ab += fertig; rest -= fertig;
    }
    gefuellt = 0;
  }

  static void reg(uint8_t r, uint8_t w) {
    Wire.beginTransmission(0x18);
    Wire.write(r); Wire.write(w);
    Wire.endTransmission();
  }
};

// --- Ein offener Titel: Datei + passender Decoder ---------------------
// SD-Sperre nur um die kurzen Datei-Zugriffe, nie um das i2s_write - so
// bleibt die SD fuer den Hauptablauf frei und Tasten reagieren sofort.
class Titel {
public:
  static const int MAX_FRAMES = 1152;  // groesster MP3-Frame je Kanal
  int16_t *pcm = nullptr;              // MAX_FRAMES * 2 Werte
  int kanaele = 0, hz = 0;
  const char *grund = "";              // letzter Fehlergrund (nur fuers Protokoll)
  uint32_t sdUs = 0;                   // Zeit in SD-Zugriffen (Messung)
  uint64_t framesGesamt = 0;           // WAV/FLAC: Laenge laut Kopf, 0 = unbekannt

  // Laenge des Titels in ms, 0 = (noch) unbekannt. MP3: aus dem bisherigen Verbrauch hochgerechnet.
  uint32_t dauerMs(uint32_t posMs) const {
    if (art != A_MP3) return hz > 0 ? (uint32_t)(framesGesamt * 1000 / hz) : 0;
    const uint32_t weg = gelesen - einFuell;
    return posMs < 3000 || !weg ? 0 : (uint32_t)((uint64_t)musikBytes * posMs / weg);
  }

  bool oeffnen(const String &pfad) {
    schliessen();
    sdNimm(); datei = SD.open(pfad); sdGib();
    if (!datei) { grund = "Datei nicht lesbar"; return false; }
    if (!pcm) pcm = (int16_t *)malloc(MAX_FRAMES * 2 * sizeof(int16_t));   // einmal, bleibt
    if (!pcm) { grund = "kein RAM (pcm)"; schliessen(); return false; }
    String klein = pfad; klein.toLowerCase();
    if (klein.endsWith(".wav")) {
      art = A_WAV;
      wav = (drwav *)malloc(sizeof(drwav));
      if (!wav || !drwav_init(wav, lesen, suchenWav, woWav, this, nullptr)) { grund = "WAV-Kopf/RAM"; free(wav); wav = nullptr; schliessen(); return false; }
      kanaele = wav->channels; hz = wav->sampleRate; framesGesamt = wav->totalPCMFrameCount;
    } else if (klein.endsWith(".flac")) {
      art = A_FLAC;
      flac = drflac_open(lesen, suchenFlac, woFlac, this, nullptr);
      if (!flac) { grund = "FLAC-Kopf/RAM"; schliessen(); return false; }
      kanaele = flac->channels; hz = flac->sampleRate; framesGesamt = flac->totalPCMFrameCount;
    } else {
      art = A_MP3;
      id3Ueberspringen();
      if (!mp3) mp3 = (mp3dec_t *)malloc(sizeof(mp3dec_t));            // einmal, bleibt
      if (!ein) ein = (uint8_t *)malloc(EIN_GROESSE);
      if (!mp3 || !ein) { grund = "kein RAM (mp3)"; schliessen(); return false; }
      mp3dec_init(mp3);
      einFuell = 0; dateiEnde = false; gelesen = 0;
      kanaele = 0; hz = 0;             // kommt mit dem ersten Frame
    }
    if (art != A_MP3 && (kanaele < 1 || kanaele > 2)) { grund = "Kanaele"; schliessen(); return false; }
    return true;
  }

  // Naechstes Stueck dekodieren. Rueckgabe: Frames in pcm, 0 = Titelende.
  int dekodieren() {
    if (art == A_WAV)  return (int)drwav_read_pcm_frames_s16(wav, MAX_FRAMES, pcm);
    if (art == A_FLAC) return (int)drflac_read_pcm_frames_s16(flac, MAX_FRAMES, pcm);
    if (art != A_MP3) return 0;
    while (true) {
      if (!dateiEnde && einFuell < EIN_GROESSE / 2) {   // Eingang nachfuellen
        const uint32_t t0 = micros();
        sdNimm(); const int n = datei.read(ein + einFuell, EIN_GROESSE - einFuell); sdGib();
        sdUs += micros() - t0;
        if (n <= 0) dateiEnde = true; else { einFuell += n; gelesen += n; }
      }
      if (einFuell == 0) return 0;
      mp3dec_frame_info_t info;
      const int n = mp3dec_decode_frame(mp3, ein, einFuell, pcm, &info);
      if (info.frame_bytes == 0) {               // nichts Brauchbares mehr im Puffer
        if (dateiEnde) return 0;
        einFuell = 0; continue;                  // Muell verwerfen, neu lesen
      }
      einFuell -= info.frame_bytes;
      memmove(ein, ein + info.frame_bytes, einFuell);
      if (n > 0) { kanaele = info.channels; hz = info.hz; return n; }
      // n == 0: Kopf/Metadaten uebersprungen -> weiter
    }
  }

  // Nur fuer MP3 noetige Puffer abgeben (vor FLAC, das ~34 KB am Stueck braucht).
  void mp3Freigeben() {
    free(mp3); mp3 = nullptr;
    free(ein); ein = nullptr;
  }

  // Alles abgeben (nach Stopp): der Zweitbildschirm braucht den Platz.
  void freigeben() { mp3Freigeben(); free(pcm); pcm = nullptr; }

  void schliessen() {
    if (wav)  { drwav_uninit(wav); free(wav); wav = nullptr; }
    if (flac) { drflac_close(flac); flac = nullptr; }
    // pcm/mp3/ein bleiben bis zum Stopp reserviert: so wird der Speicher nicht zerstueckelt
    // und der naechste Titel findet sicher wieder Platz.
    if (datei) { sdNimm(); datei.close(); sdGib(); }
    art = A_KEIN; kanaele = hz = 0; framesGesamt = 0;
  }

private:
  enum Art { A_KEIN, A_MP3, A_WAV, A_FLAC } art = A_KEIN;
  static const int EIN_GROESSE = 8192; // Eingangspuffer MP3 (mehrere Frames)
  File datei;
  mp3dec_t *mp3 = nullptr;
  uint8_t *ein = nullptr;
  int einFuell = 0;
  uint32_t gelesen = 0, musikBytes = 0;   // MP3: bisher gelesen / insgesamt ab dem ersten Ton
  bool dateiEnde = false;
  drwav *wav = nullptr;
  drflac *flac = nullptr;

  // ID3v2-Block (oft mit Coverbild) am Anfang komplett ueberspringen,
  // damit der Decoder sofort beim ersten Audio-Frame startet.
  void id3Ueberspringen() {
    uint8_t h[10];
    sdNimm();
    if (datei.read(h, 10) == 10 && h[0] == 'I' && h[1] == 'D' && h[2] == '3') {
      const uint32_t sz = ((uint32_t)(h[6] & 0x7F) << 21) | ((h[7] & 0x7F) << 14) |
                          ((h[8] & 0x7F) << 7) | (h[9] & 0x7F);
      datei.seek(10 + sz);
      musikBytes = datei.size() > 10 + sz ? datei.size() - 10 - sz : 0;
    } else {
      datei.seek(0);
      musikBytes = datei.size();
    }
    sdGib();
  }

  // Rueckrufe fuer dr_wav/dr_flac (Herkunft: 0 = Anfang, 1 = aktuell, 2 = Ende)
  static size_t lesen(void *u, void *ziel, size_t n) {
    Titel *t = (Titel *)u;
    const uint32_t t0 = micros();
    sdNimm(); const int r = t->datei.read((uint8_t *)ziel, n); sdGib();
    t->sdUs += micros() - t0;
    return r > 0 ? (size_t)r : 0;
  }
  static uint32_t suchen(void *u, int off, int herkunft) {
    Titel *t = (Titel *)u;
    sdNimm();
    const int64_t basis = herkunft == 1 ? (int64_t)t->datei.position() : herkunft == 2 ? (int64_t)t->datei.size() : 0;
    const int64_t ziel = basis + off;
    const bool ok = ziel >= 0 && t->datei.seek((uint32_t)ziel);
    sdGib();
    return ok;
  }
  static uint32_t wo(void *u, int64_t *pos) {
    Titel *t = (Titel *)u;
    sdNimm(); *pos = t->datei.position(); sdGib();
    return 1;
  }
  // Adapter auf die exakten Funktionstypen der Bibliotheken
  static drwav_bool32 suchenWav(void *u, int o, drwav_seek_origin h)  { return suchen(u, o, (int)h); }
  static drwav_bool32 woWav(void *u, drwav_int64 *p)                  { return wo(u, (int64_t *)p); }
  static drflac_bool32 suchenFlac(void *u, int o, drflac_seek_origin h) { return suchen(u, o, (int)h); }
  static drflac_bool32 woFlac(void *u, drflac_int64 *p)                 { return wo(u, (int64_t *)p); }
};

// --- Der Player -------------------------------------------------------
class Mp3Player {
public:
  std::vector<String> dateien;         // Dateinamen in /Musik (ohne Pfad)
  char titel[64] = "", interpret[64] = "", album[64] = "";
  volatile int aktuell = 0;            // Index in dateien
  volatile int lautst = 6;             // 0..12 (Verstaerkung = lautst/6)
  volatile bool belegt = false;        // ein Titel ist geladen (spielt oder pausiert)
  volatile bool pause = false;
  volatile uint32_t posMs = 0;         // abgespielte Zeit des aktuellen Titels (ms)
  volatile uint32_t dauerMs = 0;       // Laenge des Titels (MP3: geschaetzt), 0 = unbekannt
  volatile bool nichtSpielbar = false; // letzter Titel liess sich nicht abspielen
  volatile bool ramKnapp = false;      // ... weil Speicher fehlte (das Hauptprogramm schafft Platz)

  // Liste aus /Musik einlesen (SD muss eingehaengt sein).
  void einlesen() {
    dateien.clear();
    sdNimm();
    File d = SD.open("/Musik");
    if (d && d.isDirectory()) {
      while (File f = d.openNextFile()) {
        if (!f.isDirectory()) {
          String n = f.name();
          n = n.substring(n.lastIndexOf('/') + 1);
          String klein = n; klein.toLowerCase();
          if ((klein.endsWith(".mp3") || klein.endsWith(".wav") || klein.endsWith(".flac")) &&
              dateien.size() < 200) dateien.push_back(n);
        }
        f.close();
      }
    }
    if (d) d.close();
    sdGib();
    std::sort(dateien.begin(), dateien.end(), [](const String &a, const String &b) {
      return strcasecmp(a.c_str(), b.c_str()) < 0;
    });
  }

  void starten() {
    if (gestartet) return;
    gestartet = true;
    // Core 1 (nicht 0): Core 0 teilt sich die Zeit mit dem WLAN-Stack, das den
    // Decoder ausbremst und den Ton springen laesst. Auf Core 1 laeuft nur der
    // leichte Hauptablauf - genug Luft fuers Dekodieren. Prioritaet 1 = wie die
    // Hauptschleife: beide bekommen faire Zeitscheiben, die Bedienung bleibt flott.
    xTaskCreatePinnedToCore(aufgabe, "mp3", 24576, this, 1, nullptr, 1);   // minimp3 legt ~16 KB Arbeitsspeicher auf den Stapel
  }

  // Befehle vom Hauptablauf (nur Flags setzen - Objekte baut der Task).
  void abspielen(int i) { startWunsch = i; cmdStart = true; }
  void stopp()          { cmdStop = true; }
  void naechster()      { cmdNext = true; }
  void voriger()        { cmdPrev = true; }
  void pauseUmschalten(){ if (belegt) pause = !pause; }
  void lauter()         { if (lautst < 12) lautst++; }
  void leiser()         { if (lautst > 0)  lautst--; }

private:
  bool gestartet = false;
  volatile bool cmdStart = false, cmdStop = false, cmdNext = false, cmdPrev = false;
  volatile int startWunsch = -1;

  Titel          titelDaten;
  bool           offen = false;          // Decoder bereit
  AusgabeES8311 *aus = nullptr;
  uint64_t       gespielt = 0;           // ausgegebene Frames des Titels
  uint32_t       decUs = 0, i2sUs = 0, messAb = 0;

  static void aufgabe(void *p) { ((Mp3Player *)p)->schleife(); }

  void schleife() {
    while (true) {
      if (cmdStop)  { cmdStop  = false; stopIntern(); }
      if (cmdStart) { cmdStart = false; laden(startWunsch); }
      if (cmdNext)  { cmdNext  = false; weiter(+1); }
      if (cmdPrev)  { cmdPrev  = false; weiter(-1); }

      if (belegt && !pause && offen) {
        const uint32_t t0 = micros(), sd0 = titelDaten.sdUs;
        const int n = titelDaten.dekodieren();
        decUs += (micros() - t0) - (titelDaten.sdUs - sd0);
        if (n > 0) {
          if (!aus) aus = new AusgabeES8311();
          if (!aus->begin(titelDaten.hz)) {     // kein Speicher fuer den Ausgabepuffer
            Serial.printf("[MP3] FEHLER: kein RAM fuer I2S, frei %u, groesster DMA-Block %u\n",
                          (unsigned)ESP.getFreeHeap(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_DMA));
            stopIntern(); nichtSpielbar = ramKnapp = true;
          } else {
            const uint32_t t1 = micros();
            aus->schreiben(titelDaten.pcm, n, titelDaten.kanaele, lautst * 16 / 6);
            i2sUs += micros() - t1;
            gespielt += n;
            if (titelDaten.hz > 0) { posMs = (uint32_t)(gespielt * 1000 / titelDaten.hz); dauerMs = titelDaten.dauerMs(posMs); }
          }
        } else {                               // Titel zu Ende (oder defekt)
          Serial.printf("[MP3] ende, gespielt=%lu ms\n", (unsigned long)posMs);
          if (posMs < 1200) { stopIntern(); nichtSpielbar = true; }   // zu kurz -> defekt/Format
          else weiter(+1);
        }
      } else {
        vTaskDelay(pdMS_TO_TICKS(10));
      }
      if (millis() - messAb >= 2000) {         // alle 2 s: wohin geht die Zeit?
        if (belegt && !pause)
          Serial.printf("[MP3] je s: dekodieren %lu ms, SD %lu ms, I2S-Warten %lu ms, %d Hz %d Kan., frei %u\n",
                        (unsigned long)(decUs / 2000), (unsigned long)(titelDaten.sdUs / 2000), (unsigned long)(i2sUs / 2000),
                        titelDaten.hz, titelDaten.kanaele, (unsigned)ESP.getFreeHeap());
        decUs = i2sUs = 0; titelDaten.sdUs = 0; messAb = millis();
      }
      vTaskDelay(1);
    }
  }

  void stopIntern() {
    titelDaten.schliessen(); titelDaten.freigeben(); offen = false;
    if (aus) { aus->stop(); delete aus; aus = nullptr; }
    belegt = false; pause = false;
    titel[0] = interpret[0] = album[0] = 0;
  }

  void laden(int index) {
    titelDaten.schliessen(); offen = false;
    if (index < 0 || index >= (int)dateien.size()) { belegt = false; return; }
    aktuell = index;
    posMs = 0; gespielt = 0; dauerMs = 0;
    strncpy(titel, dateien[aktuell].c_str(), 63); titel[63] = 0;   // nur Dateiname, keine Tags
    const uint32_t t0 = millis();
    // FLAC braucht einen grossen zusammenhaengenden Block (~33 KB). Den belegt
    // sonst der I2S-Puffer -> Ausgabe vorher kurz freigeben, sie startet danach neu.
    String klein = dateien[aktuell]; klein.toLowerCase();
    if (klein.endsWith(".flac")) {
      if (aus) { aus->stop(); delete aus; aus = nullptr; }
      titelDaten.mp3Freigeben();
    }
    offen = titelDaten.oeffnen("/Musik/" + dateien[aktuell]);
    belegt = offen;
    nichtSpielbar = !offen;
    pause = false;
    Serial.printf("[MP3] laden %lu ms, frei %u, groesster Block %u, DMA-Block %u %s%s\n", (unsigned long)(millis() - t0),
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap(),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_DMA), offen ? "" : "FEHLER: ", offen ? "" : titelDaten.grund);
    if (!offen) {
      const bool knapp = ESP.getMaxAllocHeap() < 40000 && strstr(titelDaten.grund, "RAM");
      stopIntern(); nichtSpielbar = true; ramKnapp = knapp;
    }
  }

  void weiter(int richtung) {
    if (dateien.empty()) { stopIntern(); return; }
    int n = aktuell + richtung;
    if (n < 0) n = dateien.size() - 1;
    if (n >= (int)dateien.size()) n = 0;
    laden(n);
  }
};
