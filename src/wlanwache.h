// =====================================================================
//  wlanwache.h - Deauth-Waechter (rein passiv, sendet nichts)
//  Zaehlt Deauthentication- (Frame-Control 0xC0) und Disassociation-
//  Rahmen (0xA0) im Promiscuous-Modus. Werte wie SpacehuhnTech
//  DeauthDetector (MIT): 140 ms je Kanal, Kanaele 1-13, Alarm ab 5 Rahmen
//  pro Durchlauf. Ist das Geraet verbunden, bleibt es auf seinem Kanal.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include "esp_wifi.h"

class WlanWache {
public:
  bool an = false, huepfen = true;
  uint8_t kanal = 1;
  uint32_t gesamt = 0;              // alle gezaehlten Rahmen seit Start
  uint32_t rate = 0;                // Rahmen im letzten Durchlauf
  uint32_t alarmSeit = 0;           // millis() des letzten Alarms (0 = nie)
  uint32_t proKanal[14] = {};       // Rahmen je Kanal seit Start
  static const uint32_t SCHWELLE = 5;

  void starten(bool verbunden) {
    gesamt = rate = alarmSeit = 0;
    memset(proKanal, 0, sizeof proKanal);
    zaehler = 0;
    for (auto &k : neuKanal) k = 0;
    huepfen = !verbunden;
    funkFrei();
    if (!verbunden) { WiFi.mode(WIFI_STA); WiFi.disconnect(); delay(100); }
    kanal = verbunden ? WiFi.channel() : 1;
    if (kanal < 1 || kanal > 13) kanal = 1;
    wifi_promiscuous_filter_t f = {};
    f.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT;
    esp_wifi_set_promiscuous_filter(&f);
    esp_wifi_set_promiscuous_rx_cb(empfang);
    esp_wifi_set_promiscuous(true);
    if (huepfen) esp_wifi_set_channel(kanal, WIFI_SECOND_CHAN_NONE);
    wechselAb = fensterAb = millis();
    an = true;
  }

  void stoppen() {
    if (!an) return;
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr);
    an = false;
  }

  // Rueckgabe true: neu zeichnen (einmal pro Durchlauf).
  bool takt() {
    if (!an) return false;
    const uint32_t jetzt = millis();
    if (huepfen && jetzt - wechselAb >= 140) {
      wechselAb = jetzt;
      kanal = kanal % 13 + 1;
      esp_wifi_set_channel(kanal, WIFI_SECOND_CHAN_NONE);
    }
    if (jetzt - fensterAb < 13 * 140) return false;
    fensterAb = jetzt;
    rate = zaehler; zaehler = 0;
    gesamt += rate;
    for (int k = 1; k <= 13; k++) { proKanal[k] += neuKanal[k]; neuKanal[k] = 0; }
    if (rate >= SCHWELLE) alarmSeit = jetzt;
    return true;
  }

  bool alarm() const { return alarmSeit && millis() - alarmSeit < 10000; }

private:
  static volatile uint32_t zaehler;
  static volatile uint32_t neuKanal[14];
  uint32_t wechselAb = 0, fensterAb = 0;

  static void empfang(void *buf, wifi_promiscuous_pkt_type_t typ) {
    if (typ != WIFI_PKT_MGMT) return;
    const wifi_promiscuous_pkt_t *p = (const wifi_promiscuous_pkt_t *)buf;
    if (p->rx_ctrl.sig_len < 24) return;
    const uint8_t fc = p->payload[0];
    if (fc == 0xC0 || fc == 0xA0) {
      zaehler++;
      const uint8_t k = p->rx_ctrl.channel;
      if (k >= 1 && k <= 13) neuKanal[k]++;
    }
  }
};
volatile uint32_t WlanWache::zaehler = 0;
volatile uint32_t WlanWache::neuKanal[14] = {};
