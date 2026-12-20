// =====================================================================
//  ton.h - kurze Toene ueber den ES8311
//  Register und Pins aus M5Unified (board_M5CardputerADV).
//  Spielt in einer eigenen Aufgabe, damit die Anzeige nicht stockt.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <driver/i2s.h>
#include <math.h>

enum TonArt : uint8_t { TON_PIEP, TON_FREUDE, TON_NACHRICHT, TON_MELDUNG };

class Ton {
public:
  volatile int staerke = 1;            // 0 = aus, 1 = leise, 2 = laut
  volatile bool gesperrt = false;      // true: MP3-Player belegt den I2S-Bus -> keine Toene
  volatile bool spielt = false;        // gerade ein Ton in Arbeit (oder wartet)

  void beginnen() {
    schlange = xQueueCreate(2, 1);
    if (schlange) xTaskCreate(aufgabe, "ton", 4096, this, 2, nullptr);
  }
  void spielen(TonArt t) {
    const uint8_t b = t;
    if (staerke && !gesperrt && schlange) { spielt = true; if (xQueueSend(schlange, &b, 0) != pdTRUE && !uxQueueMessagesWaiting(schlange)) spielt = false; }
  }

private:
  struct Stueck { uint16_t von, bis, ms; };   // Tonhoehe gleitet; 0 = Pause
  static const int RATE = 48000;
  QueueHandle_t schlange = nullptr;

  static void aufgabe(void *p) {
    Ton *t = (Ton *)p;
    uint8_t b;
    while (true)
      if (xQueueReceive(t->schlange, &b, portMAX_DELAY)) {
        t->spielt = true;
        t->abspielen(b);
        if (!uxQueueMessagesWaiting(t->schlange)) t->spielt = false;
      }
  }

  static void reg(uint8_t r, uint8_t w) {
    Wire.beginTransmission(0x18);
    Wire.write(r);
    Wire.write(w);
    Wire.endTransmission();
  }

  void abspielen(uint8_t art) {
    static const Stueck PIEP[]   = { { 1300, 2300, 170 }, { 0, 0, 50 }, { 1400, 2600, 200 }, { 0, 0, 0 } };
    static const Stueck FREUDE[] = { { 1050, 1050, 80 }, { 1320, 1320, 80 }, { 1570, 2100, 140 }, { 0, 0, 0 } };
    static const Stueck NACHR[]  = { { 1760, 1760, 90 }, { 0, 0, 50 }, { 2100, 2100, 130 }, { 0, 0, 0 } };
    // Neue Funk-Nachricht: kleine Melodie (aufsteigender Dreiklang, Echo).
    static const Stueck MELD[]   = { { 1319, 1319, 110 }, { 0, 0, 30 }, { 1568, 1568, 110 }, { 0, 0, 30 },
                                     { 2093, 2093, 220 }, { 0, 0, 160 }, { 1568, 1568, 90 }, { 0, 0, 30 },
                                     { 2093, 2093, 260 }, { 0, 0, 0 } };
    const Stueck *s = art == TON_PIEP ? PIEP : art == TON_FREUDE ? FREUDE : art == TON_MELDUNG ? MELD : NACHR;

    i2s_config_t c = {};
    c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
    c.sample_rate = RATE;
    c.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    c.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;   // ergibt den Takt, den der ES8311 braucht
    c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    c.dma_buf_count = 4;
    c.dma_buf_len = 240;
    c.tx_desc_auto_clear = true;
    if (i2s_driver_install(I2S_NUM_1, &c, 0, nullptr) != ESP_OK) return;
    i2s_pin_config_t pin = {};
    pin.mck_io_num = I2S_PIN_NO_CHANGE;
    pin.bck_io_num = 41;
    pin.ws_io_num = 43;
    pin.data_out_num = 42;
    pin.data_in_num = I2S_PIN_NO_CHANGE;
    i2s_set_pin(I2S_NUM_1, &pin);

    reg(0x00, 0x80); reg(0x01, 0xB5); reg(0x02, 0x18); reg(0x0D, 0x01);
    reg(0x12, 0x00); reg(0x13, 0x10); reg(0x32, 0xBF); reg(0x37, 0x08);

    stueck({ 0, 0, 30 });
    for (; s->ms; s++) stueck(*s);
    stueck({ 0, 0, 60 });              // Rest ausklingen lassen
    i2s_driver_uninstall(I2S_NUM_1);
  }

  void stueck(const Stueck &s) {
    static int16_t puffer[240 * 2];
    const int n = RATE / 1000 * s.ms;
    const float laut = staerke == 2 ? 14000 : 5000;
    float phase = 0;
    for (int i = 0; i < n;) {
      int k = 0;
      for (; k < 240 && i < n; k++, i++) {
        int16_t w = 0;
        if (s.von) {
          phase += 2 * PI * (s.von + (float)(s.bis - s.von) * i / n) / RATE;
          if (phase > 2 * PI) phase -= 2 * PI;
          const float rand = min(1.0f, min(i, n - i) / 240.0f);   // ohne Knacken
          w = (int16_t)(sinf(phase) * laut * rand);
        }
        puffer[k * 2] = puffer[k * 2 + 1] = w;
      }
      size_t fertig;
      i2s_write(I2S_NUM_1, puffer, k * 4, &fertig, portMAX_DELAY);
    }
  }
};
