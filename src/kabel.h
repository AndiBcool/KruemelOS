// =====================================================================
//  kabel.h - dieselben Inhalte wie im Funk (krdp.h), aber über ein Kabel
//  Beide Seiten benutzen dieselben Dateien kabel.h/kabel.c.
//
//  Verbunden werden nur GND und zwei Datenleitungen, keine 5 V:
//    Cardputer Grove G2 (sendet)    -> Display UART RX (IO44)
//    Cardputer Grove G1 (empfängt)  <- Display UART TX (IO43)
//  Rahmen: A5 5A | Länge | Art | Nummer | Inhalt | Prüfsumme (CRC-16, 2 Bytes)
//  Ohne Kopplung und Verschlüsselung, denn mithören kann hier niemand.
//    C -> D  KK_HALLO         solange keine Antwort kommt
//    D -> C  KP_LEBT          gewünschte Seite + Kennung; neue Kennung = Display neu gestartet
//    C -> D  KP_...           wie im Funk, jedes bestätigt mit KK_OK (gleiche Nummer)
// =====================================================================
#pragma once
#include "krdp.h"
#ifdef __cplusplus
extern "C" {
#endif

#define KABEL_BAUD 921600
#define KABEL_MAX  (KRDP_NUTZ + 7)
enum { KK_HALLO = 0x30, KK_OK = 0x31 };

typedef struct {
    uint8_t  typ, nr, n;
    uint8_t  nutz[KRDP_NUTZ + 1];    // immer mit 0 abgeschlossen
    // intern
    uint8_t  schritt;
    uint8_t  pos;
    uint16_t crc;
} kabel_t;

// Verpacken; Rückgabe Länge, 0 = zu lang. aus: Platz für KABEL_MAX Bytes
int  kabel_packen(uint8_t typ, uint8_t nr, const void *daten, int n, uint8_t *aus);
// Ein empfangenes Byte; true = ein Rahmen ist vollständig und fehlerfrei
bool kabel_byte(kabel_t *k, uint8_t b);

#ifdef __cplusplus
}
#endif
