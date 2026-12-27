// =====================================================================
//  krdp.h - Funkprotokoll zwischen KrümelOS (Cardputer) und dem Display
//  Beide Seiten benutzen dieselben Dateien krdp.h/krdp.c.
//
//  Ein Paket passt immer in 250 Bytes (ESP-NOW, auch alte Version).
//  Ablauf der ersten Kopplung (D = Display, C = Cardputer):
//    D -> alle  HALLO        "bin frei", Zufall, Prüfwert von Ds Schlüssel
//    C -> D     KOPPELN      Cs öffentlicher Schlüssel (X25519)
//    D -> C     SCHLUESSEL   Ds öffentlicher Schlüssel (muss zum Prüfwert passen)
//    Beide zeigen dieselbe 6-stellige Zahl, der Nutzer bestätigt an beiden.
//  Danach bei jedem Verbinden:
//    D -> alle  HALLO        "bin gekoppelt", neuer Zufall
//    C -> D     VERBINDEN    Cs Zufall, mit dem gemeinsamen Schlüssel beglaubigt
//    ab da nur noch AES-128-GCM mit frischem Schlüssel je Verbindung und Richtung.
// =====================================================================
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

#define KRDP_VERSION   1
#define KRDP_MAX       250
#define KRDP_KOPF      12
#define KRDP_SIEGEL    16
#define KRDP_NUTZ      (KRDP_MAX - KRDP_KOPF - KRDP_SIEGEL)      // 222 Bytes Inhalt
#define KRDP_STILLE_MS 6000        // so lange nichts gehört = getrennt
#define KRDP_LEBT_MS   2000        // spätestens dann ein Lebenszeichen

enum { KRDP_DISPLAY = 0, KRDP_CARDPUTER = 1 };

// --- offene Pakete (nur Verbindungsaufbau) ---
enum { KP_HALLO = 1, KP_KOPPELN = 2, KP_SCHLUESSEL = 3, KP_VERBINDEN = 4 };

// --- verschlüsselte Pakete ---
enum {
    KP_LEBT        = 0x10,   // beide Richtungen, siehe k_lebt_t / k_wunsch_t
    KP_KRUEMEL     = 0x11,
    KP_GPS         = 0x12,
    KP_SATS        = 0x13,
    KP_CHAT        = 0x14,
    KP_CHATKOPF    = 0x15,
    KP_LISTE       = 0x16,
    KP_ZEILE       = 0x17,
    KP_PEGEL       = 0x18,
    KP_HINWEIS     = 0x19,   // Titel und Tastenhilfe zu den eigenen Seiten (GPS, Funk ...)
    KP_GRAFIK      = 0x1A,   // einfache Grafik zur aktuellen Liste/Textseite
    KP_PAUSE       = 0x1B,   // Cardputer braucht das Funkteil gleich selbst; ein Byte Grund
    KP_MENUE       = 0x1C,   // Aussehen des Hauptmenüs, die Namen kommen als Liste
    KP_FIGUR       = 0x1D,   // Krümel im Hauptmenü: was er gerade tut; laufen lässt ihn das Display selbst
    KP_TIPP        = 0x1E,   // Display -> Cardputer: Bedienung mit dem Finger, bis zur Antwort wiederholt
    KP_TIPPOK      = 0x1F,   // Cardputer -> Display: Antwort darauf
    KP_MUSIK       = 0x20,   // Musikplayer; die Titel kommen als normale Liste
};

// Das Display schickt nur, was angetippt wurde. Ob und wie es ausgeführt wird, entscheidet der Cardputer.
enum { KT_ZURUECK, KT_OEFFNEN, KT_WAEHLEN, KT_HOCH, KT_RUNTER, KT_MUSIK };
typedef struct __attribute__((packed)) {
    uint16_t nr;              // laufende Nummer: gleiche Nummer = Wiederholung, nicht noch einmal ausführen
    uint8_t  art;             // KT_...
    uint8_t  stand, zeile;    // OEFFNEN/WAEHLEN: Liste (k_liste_t.stand) und Zeile darin; MUSIK: Taste MT_...
    uint16_t pruef;           // k_pruef() vom Text der Zeile: trifft nie eine inzwischen andere Zeile
} k_tipp_t;
enum { KTE_OK, KTE_ALT, KTE_HIER, KTE_NEIN };   // ALT: Liste ist anders; HIER: am Cardputer bestätigen; NEIN: geht hier nicht
typedef struct __attribute__((packed)) { uint16_t nr; uint8_t ergebnis; } k_tippok_t;
static inline uint16_t k_pruef(const char *s) { uint16_t h = 0x5A17; while (*s) h = (uint16_t)(h * 31 + (uint8_t)*s++); return h; }
#define KZ_TIPPBAR 0x80       // in k_zeile_t.art: diese Zeile lässt sich antippen
enum { KL_UHR = 1, KL_TIPPEN = 2 };             // k_lebt_t.merker

// Welche Seite der Cardputer gerade zeigt / welche das Display haben möchte
enum { KS_LISTE = 0, KS_KRUEMEL = 1, KS_GPS = 2, KS_CHAT = 3, KS_PEGEL = 4, KS_ANZAHL = 5 };

typedef struct __attribute__((packed)) {      // Cardputer -> Display
    int8_t   akku;            // Prozent, -1 = unbekannt
    uint8_t  merker;          // KL_... Uhr gestellt, Bedienung per Display möglich
    uint8_t  sprache;         // 0 Deutsch, 1 Englisch
    uint8_t  seite;           // KS_...
    uint32_t ortszeit;        // Sekunden seit 1970, schon in Ortszeit
} k_lebt_t;

typedef struct __attribute__((packed)) {      // Display -> Cardputer
    uint8_t seite;            // KS_... die gebraucht wird, 255 = die vom Cardputer
} k_wunsch_t;

typedef struct __attribute__((packed)) {
    uint16_t level;
    uint8_t  exp, satt, laune; // Prozent
    uint8_t  schlaeft;
    char     spruch[96];       // leer = nichts sagen; darf kürzer gesendet werden
} k_kruemel_t;

enum { KG_EMPFAENGER = 1, KG_FIX = 2, KG_KURS = 4, KG_ZIEL = 8, KG_HOEHE = 16,
       KG_ZIELDA = 32,         // Ziel ist gespeichert
       KG_GENAU = 64,          // Kurs kommt gerade vom GPS, sonst nur geschätzt
       KG_SENSOR = 128 };      // Lagesensor vorhanden
enum { KA_ORT, KA_SATS, KA_KOMPASS, KA_ZIEL };
typedef struct __attribute__((packed)) {
    uint8_t  merker;           // KG_...
    uint8_t  benutzt, sichtbar;
    int32_t  lat, lon;         // Grad * 10^7
    int16_t  hoehe;            // Meter
    uint16_t tempo;            // 0,1 km/h
    uint16_t kurs;             // Grad
    uint32_t ziel_m;           // Entfernung zum Ziel
    uint16_t ziel_grad;        // Richtung zum Ziel
    char     ziel_name[24];
    uint8_t  ansicht;          // KA_... die der Cardputer zeigt
} k_gps_t;

typedef struct __attribute__((packed)) {
    uint8_t  sys;              // 0 GPS, 1 Galileo, 2 GLONASS, 3 BeiDou, 4 sonst
    uint8_t  nr;
    int8_t   hoehe;            // Grad über dem Horizont, -1 unbekannt
    uint8_t  snr;              // dB-Hz
    uint16_t azimut;           // Grad; Bit 15 = für den Standort benutzt
} k_sat_t;
#define K_SATS_MAX 48
#define K_SATS_JE_PAKET 36
typedef struct __attribute__((packed)) { uint8_t ab, gesamt, anzahl; k_sat_t sat[K_SATS_JE_PAKET]; } k_sats_t;

typedef struct __attribute__((packed)) {
    uint32_t nr;               // laufende Nummer; gleiche Nummer = Zeile ersetzen, 0 = Verlauf leeren
    uint8_t  eigen;
    uint8_t  status;           // 0 nichts, 1 wartet, 2 angekommen, 3 keine Bestätigung
    int16_t  dbm;              // 0 = unbekannt
    int16_t  minute;           // Minuten seit Mitternacht, -1 = unbekannt
    char     name[24];
    char     text[184];        // darf kürzer gesendet werden
} k_chat_t;

typedef struct __attribute__((packed)) { uint8_t an; char titel[48]; } k_chatkopf_t;

typedef struct __attribute__((packed)) {
    uint8_t  stand;            // ändert sich mit jeder neuen Liste
    uint8_t  anzahl, wahl;     // wahl 255 = keine
    char     titel[40];
    char     fuss[100];
} k_liste_t;

typedef struct __attribute__((packed)) {
    uint8_t  stand, nr;
    uint8_t  art;              // 0 Kachel, 1 Schalter an, 2 Schalter aus, 3 Text ohne Kachel
    char     wert[32];
    char     text[100];
} k_zeile_t;
#define K_ZEILEN_MAX 64
#define K_AUSSCHNITT 32       // so viele Zeilen schickt der Cardputer höchstens, bei mehr rund um die Auswahl

typedef struct __attribute__((packed)) { char titel[40]; char fuss[100]; } k_hinweis_t;

// Hauptmenü genau wie auf dem Cardputer. Gilt, solange stand zur aktuellen Liste passt.
enum { KM_PUNKTE = 1, KM_AKKUBILD = 2, KM_MUSIK = 4, KM_MUSIKPAUSE = 8, KM_WEB = 16, KM_WLAN = 32 };
enum { KF_HG, KF_TEXT, KF_INFO, KF_KOPF, KF_KOPFTEXT, KF_WAHL, KF_WAHLTEXT, KF_ANZAHL };
#define K_SYMBOLE_MAX 24
typedef struct __attribute__((packed)) {
    uint8_t  stand;            // gehört zu dieser Liste (k_liste_t.stand)
    uint8_t  stil;             // 0 eine große Kachel, 1 Kacheln, 2 Liste
    uint8_t  sichtbar;         // Zeilen gleichzeitig (Stil 1 und 2)
    uint8_t  merker;           // KM_...
    uint16_t farbe[KF_ANZAHL]; // RGB565
    uint8_t  symbol[K_SYMBOLE_MAX];   // je Zeile, Nummern wie enum Icon in main.cpp
} k_menue_t;

typedef struct __attribute__((packed)) {
    uint8_t  da;               // Krümel ist im Bild
    uint8_t  art;              // 0 steht, 1 kaut, 2 schläft, 3 freut sich, 4 piepst, 5 läuft
    uint8_t  rechts;           // Laufrichtung
    int16_t  x;                // linke Kante im 240 breiten Cardputer-Bild
    uint16_t alter;            // ms seit dem ersten Bild der Bewegung
    int16_t  mini_x;           // kleiner Krümel in der Fußzeile
    int8_t   mini_dir;
    char     spruch[64];       // Sprechblase, leer = keine; darf kürzer gesendet werden
} k_figur_t;

// Musikplayer. Gilt, solange stand zur aktuellen Liste passt. Die Zeit zählt das Display selbst
// weiter, deshalb kommt nur dann etwas, wenn sich etwas geändert hat.
enum { MZ_STOP, MZ_SPIELT, MZ_PAUSE, MZ_FEHLER };
enum { MT_VORIGER, MT_SPIELEN, MT_STOP, MT_NAECHSTER, MT_LEISER, MT_LAUTER, MT_ANZAHL };
#define K_LAUT_MAX 12
typedef struct __attribute__((packed)) {
    uint8_t  stand;            // gehört zu dieser Liste (k_liste_t.stand)
    uint8_t  zustand;          // MZ_...
    uint8_t  laut;             // 0..K_LAUT_MAX
    uint8_t  zeile;            // Zeile des geladenen Titels, 255 = nicht im Ausschnitt
    uint32_t pos_ms;
    uint32_t dauer_ms;         // 0 = unbekannt
    char     titel[100];       // darf kürzer gesendet werden
} k_musik_t;

enum { KB_KEINE, KB_BALKEN, KB_PEGEL, KB_WAAGE, KB_PFEIL, KB_KANAELE, KB_ANALYSE };
#define K_GRAFIK_MAX 200
#define K_SPEKTRUM   63        // ANALYSE: zuerst die Balken, dahinter die Wellenform
#define K_WELLE      128
typedef struct __attribute__((packed)) {
    uint8_t  stand;            // gehört zu dieser Liste (k_liste_t.stand)
    uint8_t  art;              // KB_...
    uint8_t  anzahl;           // Balken in w
    uint8_t  betont;           // hervorgehobener Balken, 255 = keiner
    int16_t  a, b;             // WAAGE: Neigung in 0,1 Grad; PFEIL: a = Grad, b = 1: Norden ist oben
    uint8_t  w[K_GRAFIK_MAX];  // BALKEN 0..100; KANAELE Anzahl; PEGEL [0] Wert, [1] Schwelle (0..100); WAAGE [0] = eben; ANALYSE Welle 0..200, Mitte 100
} k_grafik_t;

enum { KW_FUNK, KW_BLUETOOTH, KW_RAM, KW_AUS, KW_SPAREN };   // Grund einer Pause
// KW_SPAREN: Funk schläft, die Verbindung bleibt gültig. Mindestens alle KRDP_SCHLAF_MS
// meldet sich der Cardputer kurz; das Display wartet so lange auf dem Kanal.
#define KRDP_SCHLAF_MS 30000
// In den ersten Minuten nach der letzten Bedienung öfter, damit Antippen schnell ankommt.
#define KRDP_NICKERCHEN_MS 4000

#define K_PEGEL_MAX 56
typedef struct __attribute__((packed)) {
    uint32_t khz;
    int8_t   rssi, spitze;
    uint8_t  anzahl;
    int8_t   verlauf[K_PEGEL_MAX];   // ältester zuerst
} k_pegel_t;

// ---------------------------------------------------------------------
typedef enum {
    KE_NICHTS = 0,     // verworfen oder nichts zu tun
    KE_CODE,           // Zahl vergleichen: code anzeigen, Nutzer bestätigt
    KE_VERBUNDEN,      // neue Verbindung steht
    KE_DATEN,          // Inhalt in nutz/nutz_n, Art in nutz_typ
    KE_DISPLAY_DA,     // (Cardputer) freies Display gehört
    KE_VERSION,        // Gegenstelle spricht eine andere Version
} krdp_ereignis_t;

typedef struct {
    uint8_t rolle;
    char    name[16];
    void  (*zufall)(void *puffer, size_t n);

    bool    gekoppelt;               // schluessel gültig
    uint8_t schluessel[32];          // gemeinsamer Schlüssel (dauerhaft speichern)

    bool    code_da;                 // Zahl wird gerade verglichen
    uint32_t code;
    uint8_t neu[32];                 // Schlüssel, solange noch nicht bestätigt

    bool    verbunden;
    uint8_t partner[6];
    char    partner_name[16];
    uint8_t version_fremd;

    uint8_t nutz_typ;
    int     nutz_n;
    uint8_t nutz[KRDP_NUTZ + 1];     // immer mit 0 abgeschlossen

    // intern
    uint8_t geheim[32], oeffentlich[32], fremd[32];
    uint8_t zufall_d[8], pruefwert[16];
    uint8_t s_raus[16], s_rein[16];
    uint32_t n_raus, n_rein;
} krdp_t;

// schluessel = NULL: noch nicht gekoppelt
void krdp_start(krdp_t *k, int rolle, const char *name, const uint8_t *schluessel,
                void (*zufall)(void *, size_t));
// Paket auswerten. antwort: Platz für KRDP_MAX Bytes; *antwort_n > 0 = an mac senden.
krdp_ereignis_t krdp_empfangen(krdp_t *k, const uint8_t mac[6], const uint8_t *d, int n,
                               uint8_t *antwort, int *antwort_n);
// Display: HALLO an alle (solange nicht verbunden, regelmäßig)
int  krdp_hallo(krdp_t *k, uint8_t *aus);
// Cardputer: Kopplung mit dem zuletzt gehörten freien Display beginnen
int  krdp_koppeln(krdp_t *k, const uint8_t mac[6], uint8_t *aus);
void krdp_bestaetigen(krdp_t *k);    // Nutzer: Zahl stimmt -> schluessel speichern
void krdp_abbrechen(krdp_t *k);      // Kopplungsversuch verwerfen
void krdp_vergessen(krdp_t *k);      // Kopplung löschen
void krdp_trennen(krdp_t *k);        // zu lange nichts gehört
// Inhalt verschlüsselt verpacken; 0 = nicht verbunden oder zu lang
int  krdp_packen(krdp_t *k, uint8_t typ, const void *daten, int n, uint8_t *aus);
// X25519: gemeinsames Geheimnis (für den Test mit den Werten aus RFC 7748 öffentlich)
bool krdp_x25519(const uint8_t geheim[32], const uint8_t fremd[32], uint8_t aus[32]);

#ifdef __cplusplus
}
#endif
