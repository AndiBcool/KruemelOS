// =====================================================================
//  audiolab.h - Audio Lab: Mikrofon (ES8311-ADC) + klassische DSP
//  Nur aktiv, wenn das Audio Lab offen ist. Kein Hintergrundprozess.
//
//  Mikro-Pfad (Werte aus M5Unified board_M5CardputerADV abgeleitet, MIT):
//    I2S_NUM_0 (RX), BCK 41 / WS 43 / DIN 46, 16 kHz, 16 Bit, Mono (rechter Slot).
//    BCK/WS teilt sich der Mic mit dem Lautsprecher (I2S_NUM_1) -> Audio Lab
//    laeuft EXKLUSIV: MP3 stoppen + Toene sperren, bevor der Mic startet.
//  ES8311-ADC per I2C 0x18 ein-/ausschalten (Registerfolge wie M5Unified).
//
//  Algorithmen (selbst implementiert, keine Fremdlizenz):
//    - DC-Entfernung, RMS/Peak-Pegel
//    - Hann-Fenster + 256-Punkt-Radix-2-FFT (float) -> Magnitudenspektrum
//    - Frequenzspitze numerisch
// =====================================================================
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <driver/i2s.h>
#include <math.h>

class AudioLab {
public:
  static const int N = 256;            // FFT-/Blockgroesse (Zweierpotenz!)
  static const int RATE = 16000;       // Abtastrate (ES8311-ADC am ADV)

  bool    aktiv = false;               // Mikro laeuft (I2S installiert)
  int16_t roh[N];                      // letzter Block, DC-bereinigt (fuer Wellenform)
  float   mag[N / 2];                  // Magnitudenspektrum, Bin 0..127
  float   pegel = 0;                   // RMS 0..1 (letzter Block)
  float   peak  = 0;                   // Spitzenpegel 0..1 (letzter Block)
  float   mittel = 0;                  // gleitender Mittelwert des Pegels (EMA)
  int     spitzeBin = 0;               // Bin mit groesster Magnitude
  float   spitzeMag = 0;               // deren Magnitude (0..1)

  float   binHz()  const { return (float)RATE / N; }   // Hz pro Bin (= 62,5 Hz)
  float   spitzeHz() const { return spitzeBin * binHz(); }
  float   blockMs() const { return 1000.0f * N / RATE; }  // Dauer eines Blocks (= 16 ms)

  // Goertzel-Magnitude bei einer Frequenz auf dem letzten Block (roh[]), ~0..1.
  // Fuer Morse/DTMF/Frequenzdetektor: nur EINE Frequenz, sehr guenstig.
  float goertzel(float f) const {
    const float w = 2.0f * PI * f / RATE;
    const float coeff = 2.0f * cosf(w);
    float s1 = 0, s2 = 0;
    for (int i = 0; i < N; i++) { const float s0 = roh[i] + coeff * s1 - s2; s2 = s1; s1 = s0; }
    float p = s1 * s1 + s2 * s2 - coeff * s1 * s2;
    if (p < 0) p = 0;
    return sqrtf(p) / N / 32768.0f * 2.0f;
  }
  // Wie goertzel(), aber ueber ein kleines Band (+-1 Bin) -> toleranter gegen
  // leicht verstimmte Zieltonhoehe (Morse/Frequenzdetektor).
  float goertzelBand(float f) const {
    return goertzel(f - binHz()) + goertzel(f) + goertzel(f + binHz());
  }

  // Goertzel nur ueber einen Teil des Blocks (roh[start .. start+count-1]).
  // Fuers Morse-Timing: Block in zwei Haelften werten -> 8 ms Aufloesung.
  float goertzelRange(float f, int start, int count) const {
    const float w = 2.0f * PI * f / RATE;
    const float coeff = 2.0f * cosf(w);
    float s1 = 0, s2 = 0;
    for (int i = start; i < start + count; i++) { const float s0 = roh[i] + coeff * s1 - s2; s2 = s1; s1 = s0; }
    float p = s1 * s1 + s2 * s2 - coeff * s1 * s2;
    if (p < 0) p = 0;
    return sqrtf(p) / count / 32768.0f * 2.0f;
  }
  float goertzelBandRange(float f, int start, int count) const {
    return goertzelRange(f - binHz(), start, count) + goertzelRange(f, start, count) + goertzelRange(f + binHz(), start, count);
  }

  // Verhaeltnis der Energie im Ziel-Bin (+-1) zum Spektrum-Durchschnitt (aus der
  // bereits berechneten FFT, mag[]). PEGEL-UNABHAENGIG: Rauschen ~1, klarer Ton
  // deutlich hoeher -> abstands-/lautstaerkeunabhaengiger Frequenzdetektor.
  float binRatio(float f) const {
    int b = (int)lroundf(f / binHz());
    b = constrain(b, 3, N / 2 - 2);
    const float inband = (mag[b - 1] + mag[b] + mag[b + 1]) / 3.0f;
    float summe = 0; int n = 0;
    for (int k = 2; k < N / 2; k++) { summe += mag[k]; n++; }
    const float avg = summe / max(1, n);
    return inband / (avg + 1e-6f);
  }

  // ES8311-ADC einschalten + I2S-RX installieren + kurz aufwaermen.
  // Vorbedingung: MP3 gestoppt, I2S_NUM_1 frei. Rueckgabe false bei Fehler.
  bool starten() {
    if (aktiv) return true;
    for (int i = 0; i < N; i++)
      fenster[i] = 0.5f * (1.0f - cosf(2.0f * PI * i / (N - 1)));   // Hann

    i2s_config_t c = {};
    c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
    c.sample_rate = RATE;
    c.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    c.channel_format = I2S_CHANNEL_FMT_ONLY_RIGHT;        // ES8311-ADC: rechter Slot
    c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    c.intr_alloc_flags = 0;
    c.dma_buf_count = 8;
    c.dma_buf_len = 128;
    c.use_apll = false;
    if (i2s_driver_install(I2S_NUM_0, &c, 0, nullptr) != ESP_OK) return false;
    i2s_pin_config_t pin = {};
    pin.mck_io_num = I2S_PIN_NO_CHANGE;
    pin.bck_io_num = 41;
    pin.ws_io_num = 43;
    pin.data_out_num = I2S_PIN_NO_CHANGE;
    pin.data_in_num = 46;                                 // ADCDAT vom ES8311
    if (i2s_set_pin(I2S_NUM_0, &pin) != ESP_OK) { i2s_driver_uninstall(I2S_NUM_0); return false; }

    adcEin();
    aktiv = true;

    // Aufwaermen: der ES8311-ADC liefert nach dem Einschalten ~1 s evtl. Nullen.
    // Erste Bloecke verwerfen, damit die Anzeige nicht mit Stille startet.
    const uint32_t ab = millis();
    int16_t weg[N];
    while (millis() - ab < 350) {
      size_t gelesen = 0;
      i2s_read(I2S_NUM_0, weg, sizeof weg, &gelesen, pdMS_TO_TICKS(40));
    }
    return true;
  }

  void beenden() {
    if (!aktiv) return;
    i2s_driver_uninstall(I2S_NUM_0);   // erst den Mic-Takt stoppen
    adcAus();                          // dann Codec in den ruhigen Ausgabe-Zustand
    aktiv = false;
    pegel = peak = mittel = spitzeMag = 0;
    spitzeBin = 0;
  }

  // Einen Block lesen und auswerten. false, wenn (noch) nichts kam.
  bool block() {
    if (!aktiv) return false;
    size_t gelesen = 0;
    if (i2s_read(I2S_NUM_0, roh, sizeof roh, &gelesen, pdMS_TO_TICKS(40)) != ESP_OK) return false;
    const int n = gelesen / sizeof(int16_t);
    if (n <= 0) return false;

    // DC-Offset (Mittelwert) bestimmen und abziehen.
    int32_t summe = 0;
    for (int i = 0; i < n; i++) summe += roh[i];
    const int16_t dc = summe / n;

    int64_t quad = 0; int32_t sp = 0;
    for (int i = 0; i < n; i++) {
      int v = roh[i] - dc;
      roh[i] = v;
      quad += (int64_t)v * v;
      if (abs(v) > sp) sp = abs(v);
    }
    pegel = sqrtf((float)quad / n) / 32768.0f;
    peak  = sp / 32768.0f;
    mittel = mittel * 0.9f + pegel * 0.1f;

    // Fenstern und FFT (fehlende Samples mit 0 auffuellen).
    for (int i = 0; i < N; i++) { re[i] = (i < n ? roh[i] : 0) * fenster[i]; im[i] = 0; }
    fft();
    spitzeMag = 0; spitzeBin = 0;
    for (int k = 2; k < N / 2; k++) {                     // Bin 0/1 = DC/Brummen ueberspringen
      const float m = sqrtf(re[k] * re[k] + im[k] * im[k]) / N;
      mag[k] = m;
      if (m > spitzeMag) { spitzeMag = m; spitzeBin = k; }
    }
    mag[0] = mag[1] = 0;
    return true;
  }

private:
  float re[N], im[N], fenster[N];

  static void reg(uint8_t r, uint8_t w) {                 // ES8311-Register schreiben
    Wire.beginTransmission(0x18);
    Wire.write(r); Wire.write(w);
    Wire.endTransmission();
  }
  void adcEin() {                                         // Reihenfolge wie M5Unified (ADV)
    reg(0x00, 0x80);  // Reset / CSM power on
    reg(0x01, 0xBA);  // Clock: MCLK = BCLK
    reg(0x02, 0x18);  // MULT_PRE = 3
    reg(0x0D, 0x01);  // analoge Schaltung an
    reg(0x0E, 0x02);  // analoges PGA + ADC-Modulator an
    reg(0x14, 0x17);  // Mic1p-Mic1n, analoge PGA +21 dB (lauter als M5-Default 0x10)
    reg(0x17, 0xCB);  // ADC-Volume +6 dB Reserve (0xBF = 0 dB)
    reg(0x1C, 0x6A);  // ADC-EQ bypass, DC-Offset-Cancel
  }
  // ADC abschalten und den Codec in den ruhigen AUSGABE-Zustand zuruecksetzen
  // (exakt wie ton.h nach einem Ton). NICHT in CSM-Power-Down lassen, sonst
  // brummt der NS4150B-Verstaerker ohne gueltigen I2S-Takt ("Motorgeraeusch").
  void adcAus() {
    reg(0x0E, 0x6A);  // ADC-Modulator aus
    reg(0x00, 0x80);  // Reset / CSM power on
    reg(0x01, 0xB5);  // Clock (Ausgabe), MCLK = BCLK
    reg(0x02, 0x18);
    reg(0x0D, 0x01);  // analoge Schaltung an (Ausgabe-Idle)
    reg(0x12, 0x00);
    reg(0x13, 0x10);
    reg(0x32, 0xBF);  // DAC-Volume (wie ton.h)
    reg(0x37, 0x08);
  }

  // Iterative Radix-2-FFT (Cooley-Tukey), in-place auf re[]/im[].
  void fft() {
    for (int i = 1, j = 0; i < N; i++) {                  // Bit-Umkehr
      int bit = N >> 1;
      for (; j & bit; bit >>= 1) j ^= bit;
      j ^= bit;
      if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t;
                   t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (int len = 2; len <= N; len <<= 1) {
      const float ang = -2.0f * PI / len;
      const float wr = cosf(ang), wi = sinf(ang);
      for (int i = 0; i < N; i += len) {
        float cr = 1, ci = 0;
        for (int k = 0; k < len / 2; k++) {
          const float xr = re[i + k + len / 2] * cr - im[i + k + len / 2] * ci;
          const float xi = re[i + k + len / 2] * ci + im[i + k + len / 2] * cr;
          const float ur = re[i + k], ui = im[i + k];
          re[i + k] = ur + xr; im[i + k] = ui + xi;
          re[i + k + len / 2] = ur - xr; im[i + k + len / 2] = ui - xi;
          const float ncr = cr * wr - ci * wi;
          ci = cr * wi + ci * wr; cr = ncr;
        }
      }
    }
  }
};
