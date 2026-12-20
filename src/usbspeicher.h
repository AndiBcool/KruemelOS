// =====================================================================
//  usbspeicher.h - SD-Karte als USB-Laufwerk am PC (Massenspeicher)
//  Aufbau nach dem Beispiel USBMSC aus Arduino-ESP32 (libraries/USB/examples),
//  Sektoren direkt mit SD.readRAW/writeRAW.
//  Die Firmware bleibt auf ARDUINO_USB_MODE=1 (Flashen/Serial wie immer);
//  erst USB.begin() schaltet zur Laufzeit auf TinyUSB um. Beenden = Neustart,
//  vorher wird der USB-Anschluss wieder auf Serial/JTAG gestellt (wie es der
//  Core selbst in usb_switch_to_cdc_jtag() macht), damit Flashen weiter geht.
//  WICHTIG: Solange der PC die Karte hat, darf die Firmware die SD NICHT nutzen.
// =====================================================================
#pragma once
#include <Arduino.h>
#include <SD.h>
#include "USB.h"
#include "USBMSC.h"
#include "soc/rtc_cntl_reg.h"

class UsbSpeicher {
public:
  bool an = false;
  static volatile bool ausgeworfen;    // PC hat das Laufwerk ausgeworfen
  static volatile int32_t status;      // letztes USB-Ereignis (ARDUINO_USB_*_EVENT)

  bool starten() {
    const uint32_t sek = SD.sectorSize(), n = SD.numSectors();
    if (!sek || !n) return false;
    msc.vendorID("M5Stack");           // max. 8 Zeichen
    msc.productID("Cardputer SD");     // max. 16 Zeichen
    msc.productRevision("1.0");
    msc.onRead(lesen);
    msc.onWrite(schreiben);
    msc.onStartStop(startStop);
    msc.mediaPresent(true);
    if (!msc.begin(n, sek)) return false;
    USB.onEvent(ereignis);
    USB.begin();
    an = true;
    return true;
  }

  // Beenden: USB-Anschluss zurueck auf Serial/JTAG, dann sauber neu starten.
  [[noreturn]] void beendenUndNeustart() {
    if (an) msc.end();
    CLEAR_PERI_REG_MASK(RTC_CNTL_USB_CONF_REG,
                        RTC_CNTL_SW_HW_USB_PHY_SEL | RTC_CNTL_SW_USB_PHY_SEL | RTC_CNTL_USB_PAD_ENABLE);
    delay(100);
    ESP.restart();
    while (true) {}
  }

  bool verbunden() const { return an && status != ARDUINO_USB_STOPPED_EVENT && status != ARDUINO_USB_SUSPEND_EVENT && status >= 0; }

private:
  USBMSC msc;

  static int32_t lesen(uint32_t lba, uint32_t, void *puffer, uint32_t laenge) {
    const uint32_t sek = SD.sectorSize();
    if (!sek) return -1;
    for (uint32_t x = 0; x < laenge / sek; x++)
      if (!SD.readRAW((uint8_t *)puffer + x * sek, lba + x)) return -1;
    return laenge;
  }
  static int32_t schreiben(uint32_t lba, uint32_t, uint8_t *puffer, uint32_t laenge) {
    const uint32_t sek = SD.sectorSize();
    if (!sek) return -1;
    for (uint32_t x = 0; x < laenge / sek; x++)
      if (!SD.writeRAW(puffer + x * sek, lba + x)) return -1;
    return laenge;
  }
  static bool startStop(uint8_t, bool start, bool auswerfen) {
    if (!start && auswerfen) ausgeworfen = true;
    return true;
  }
  static void ereignis(void *, esp_event_base_t basis, int32_t id, void *) {
    if (basis == ARDUINO_USB_EVENTS) status = id;
  }
};
volatile bool UsbSpeicher::ausgeworfen = false;
volatile int32_t UsbSpeicher::status = -1;
