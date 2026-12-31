// =====================================================================
//  Cardputer ADV - Oberflaeche (Schritt a)
//  Grosse Schrift, wenige Zeilen, klare Markierung.
//
//  Tasten:  ;  hoch     .  runter     ,  zurueck/weniger   /  oeffnen/mehr
//           Enter oeffnen    ` oder Ruecktaste zurueck    1-9 Direktwahl
// =====================================================================
#include <Arduino.h>
#include <M5GFX.h>
#include <Preferences.h>
#include "sprache.h"
#include "tastatur_belegung.h"
#include "tastatur_adv.h"
#include "text.h"
#include "funkwechsel.h"
#include "stil.h"
#include "buddy.h"
#include "szenen.h"
#include "geraet.h"
#include "wlan.h"
#include "gps.h"
#include "imu.h"
#include "bluetooth.h"
#include "lora.h"
#include "espnow.h"
#include "zweitschirm.h"
#include "mitschnitt.h"
#include "infrarot.h"
#include "usbspeicher.h"
#include "wlanwache.h"
#include "ton.h"
#include "nfc.h"
#include "cc1101.h"
#include "wifitools.h"
#include "flipper.h"
#include "mp3.h"
#include "webdatei.h"
#include "audiolab.h"
#include "morse.h"
#include "einstsicherung.h"
#include "neuversion.h"
#include <Update.h>
#define FW_NAME    "KrümelOS"       // Name der Firmware (Systemseite, GPX/WiGLE-Kennung als KruemelOS)
#define FW_VERSION "1.3"            // bei jedem veroeffentlichten Stand erhoehen (spaeter: GitHub-Abgleich)
static void einstellungenAufSd();
#include "dtmf.h"
#include "geraeusch.h"

M5GFX       display;
M5Canvas    bild(&display);       // Zeichenflaeche im RAM, gegen Flackern
TastaturADV tastatur;
Preferences speicher;
Buddy       buddy;
SdKarte     sd;
WlanSuche   wlan;
Gps         gps;
ImuSensor   imu;
Bluetooth   bt;
LoRaFunk    lora;
EspNowFunk  espnow;
ZweitSchirm zweit;                // kabelloser Zweitbildschirm (ESP-NOW im Hintergrund)
Mitschnitt  mit;                  // liest gezeichnete Seiten fuer ihn mit
Infrarot    ir;
UsbSpeicher usbSp;
WlanWache   wache;
Ton         ton;
Nfc         nfc;
SubGhz      funk;
WifiTools   netz;
Flipper     flip;
Mp3Player   mp3;
WebDatei    web;
AudioLab    audioLab;
MorseDecoder morse;
DtmfDecoder dtmf;
NoiseDetector geraeusch;

static const uint8_t ROTATION = 0;   // am Geraet bestaetigt
static const int KOPF = 26, FUSS = 18;

static bool tastaturOk = false, shiftAn = false, fnAn = false;
static int  W = 240, H = 135;

// --- Einstellungen (bleiben nach dem Ausschalten erhalten) ------------
static int helligkeit = 80;          // 20..100 %
static int schriftWahl = 0;          // 0 = Gross, 1 = Riesig
static int farbWahl = 0;
static bool kruemelTon = true;       // Buddy-Toene getrennt vom Haupt-Ton schaltbar
static int  menuStil = 0;            // Hauptmenue-Aussehen: 0 = Einzeln, 1 = Kacheln, 2 = Liste
static int  akkuStil = 0;            // Kopfzeile: 0 = Prozent (Standard), 1 = Batterie-Symbol
static int  punkteAn = 1;            // Positionspunkte im Hauptmenue: 1 = An (Standard), 0 = Aus
int sprache = 0;                     // 0 = Deutsch (Standard), 1 = English; Deklaration in sprache.h

struct Farben { const char *name; uint16_t hg, text, info, kopf, kopfText, wahl, wahlText; };
static const Farben FARBEN[] = {
  // Werte aus ui/UI-SPEC.md (RGB565, nicht aus Hex geschaetzt): waermeres Gelb
  // (0xF603) auf dunklem Grund (0x0884); gewaehlt = graue Schrift/Symbol (0x6B90).
  { "Dunkel", 0x0884, 0xFFFF, 0x9D16, 0x19CD, 0xFFFF, 0xF603, 0x6B90 },
  { "Hell",   0xCE9B, 0x0000, 0x4208, 0x19EB, 0xFFFF, 0x19EB, 0xFFFF },   // Hellgrau mit Stahlblau
};
static const int FARBEN_N = sizeof(FARBEN) / sizeof(FARBEN[0]);

// --- Seiten und Menues ------------------------------------------------
enum Seite : uint8_t { S_MENUE, S_EINST, S_TASTEN, S_SYSTEM, S_BUDDY, S_SDMENU, S_SD, S_WLAN, S_WLANMENU, S_GPS, S_BT, S_UHR, S_TEXT, S_LORA, S_ESPNOW, S_IR, S_NOTIZ, S_NFC, S_SUBGHZ, S_NETZ, S_MP3, S_WEB, S_AUDIO, S_USB, S_UHRMENU, S_WECKER, S_WELTZEIT, S_WLANANA, S_DEAUTH, S_WAAGE, S_ESPMENU, S_ZWEIT, S_LEER };

// Unterseiten der Bluetooth-Seite (als sichtbares Menue)
enum BtScreen : uint8_t { BT_MENU, BT_SCAN, BT_BEACON, BT_TASTE, BT_TRACKER, BT_FERN };
static BtScreen btScreen = BT_MENU;
static int btMenuWahl = 0;
static const char *BT_MENU_TITEL[] = { "Geräte suchen", "Bluetooth Wardriving", "Beacon senden", "BLE-Tastatur", "Tracker-Finder", "Skimmer & Flipper", "Fernbedienung" };
static const char *BT_MENU_TITEL_EN[] = { "Scan devices", "Bluetooth wardriving", "Send beacon", "BLE keyboard", "Tracker finder", "Skimmer & Flipper", "Remote" };
static const int BT_MENU_N = 7;
static int      fernModus = 0;          // 0 Präsentation, 1 Medien, 2 Maus-Wackler
static bool     wackelAn = false;
static uint32_t wackelAb = 0, wackelZahl = 0;
static String   fernLetzte;             // zuletzt gesendete Taste (Anzeige)
static int btLogZahl = 0;             // im Wardriving geloggte Geraete

// Sub-GHz: erst Band waehlen (Antenne!), dann Aktion, dann der Screen.
enum FunkScreen : uint8_t { FUNK_BAND, FUNK_ANTENNE, FUNK_MENU, FUNK_RSSI, FUNK_SCAN, FUNK_REC, FUNK_FILE };
static FunkScreen funkScreen = FUNK_BAND;
static int funkBandWahl = 1;   // 0=315, 1=433, 2=868
static int funkMenuWahl = 0;   // 0=Signalstärke, 1=Scanner, 2=Aufnehmen&Senden
static int funkAktion   = 0;   // 0=nichts, 1=aufnehmen, 2=senden (blockierend im Loop)
static const char *FUNK_BAND_TITEL[] = { "315 MHz", "433 MHz", "868 MHz" };
static const char *FUNK_MENU_TITEL[] = { "Signalstärke", "Scanner", "Record & Send", "SD abspielen" };
static const char *FUNK_MENU_TITEL_EN[] = { "Signal strength", "Scanner", "Record & Send", "Play from SD" };   // kurz: passt auch in grosser Schrift
static const int FUNK_MENU_N = 4;

// Flipper-Datei-Browser (geteilt: flip.dateien). IR hat zusaetzlich die Tastenliste.
enum IrFile : uint8_t { IRF_AUS, IRF_DATEI, IRF_KNOPF, IRF_FLISTE, IRF_NEU, IRF_FERN };
static IrFile irFile = IRF_AUS;
static int irFileWahl = 0, irFileSend = -1;   // irFileSend: im Loop auszufuehrende Taste
static int funkFileWahl = 0;
static String funkFilePfad = "";              // gesetzt = im Loop zu sendende .sub-Datei
// Browser-Eintrag: Ordner mit "/" markieren.
static const char *flipEintragName(int i) {
  static String s; s = flip.eintraege[i].name + (flip.eintraege[i].ordner ? "/" : ""); return s.c_str();
}
static const char *irKnopfName(int i) { static String s; s = flip.irKnopf[i]; return s.c_str(); }

// Netzwerk-Tools (nur fuers eigene WLAN): Geraete finden, Ports pruefen, Wardriving-Log.
enum NetzScreen : uint8_t { NETZ_MENU, NETZ_SCAN, NETZ_PORT, NETZ_LOG };
static NetzScreen netzScreen = NETZ_MENU;
static int  netzMenuWahl = 0, netzWahl = 0;
static bool wardriving = false;
static const char *NETZ_MENU_TITEL[] = { "Geräte im Netz finden", "WLAN-Log (Wardriving)" };
static const char *NETZ_MENU_TITEL_EN[] = { "Find network devices", "Wi-Fi log (wardriving)" };

// Symbol-Kennungen (siehe ui/icons.svg). Werden in menuIcon() gefuellt/rund
// nachgezeichnet. Fuer Menuepunkte ueber iconFuer(Seite), fuer Listen direkt.
enum Icon : uint8_t {
  IC_NONE, IC_WLAN, IC_BT, IC_GPS, IC_UHR, IC_LORA, IC_NFC, IC_SUBGHZ,
  IC_IR, IC_MP3, IC_BUDDY, IC_NOTIZ, IC_SD, IC_EINST,
  IC_SEARCH, IC_NODES, IC_RADAR, IC_BULB, IC_SPEAKER, IC_FOLDER, IC_FILE, IC_TV, IC_AKKU, IC_MIC, IC_SAT, IC_KOMPASS,
  IC_WAAGE              // ab hier nur im grossen Hauptmenue (stil::symbol), menuIcon() kennt sie nicht
};
static_assert(IC_BUDDY == stil::KRUEMEL && IC_WAAGE <= SYM_N, "werkzeuge/symbole.py passt nicht zu enum Icon");
static int iconFuer(Seite s) {
  switch (s) {
    case S_WLANMENU: case S_WLAN: case S_NETZ: case S_WLANANA: case S_DEAUTH: return IC_WLAN;
    case S_BT:     return IC_BT;
    case S_GPS:    return IC_GPS;
    case S_UHR: case S_UHRMENU: case S_WECKER: case S_WELTZEIT: return IC_UHR;
    case S_LORA:   return IC_LORA;
    case S_ESPNOW: case S_ESPMENU: case S_ZWEIT: return IC_NODES;
    case S_NFC:    return IC_NFC;
    case S_SUBGHZ: return IC_SUBGHZ;
    case S_IR:     return IC_IR;
    case S_MP3:    return IC_MP3;
    case S_BUDDY:  return IC_BUDDY;
    case S_NOTIZ:  return IC_NOTIZ;
    case S_SDMENU: case S_SD: return IC_SD;
    case S_WAAGE:  return IC_RADAR;
    case S_EINST:  return IC_EINST;
    case S_AUDIO:  return IC_MIC;
    default:       return IC_NONE;
  }
}

struct Eintrag { const char *name; Seite ziel; };
static const Eintrag MENUE[] = {
  { "WLAN",          S_WLANMENU },
  { "Bluetooth",     S_BT },
  { "GPS",           S_GPS },
  { "Uhr",           S_UHRMENU },
  { "LoRa",          S_LORA },
  { "ESP-NOW",       S_ESPMENU },
  { "NFC",           S_NFC },
  { "Sub-GHz (CC1101)", S_SUBGHZ },
  { "Infrarot",      S_IR },
  { "Musik",         S_MP3 },
  { "Audio Lab",     S_AUDIO },
  { "Wasserwaage",   S_WAAGE },
  { "Buddy",         S_BUDDY },
  { "Notizen",       S_NOTIZ },
  { "SD-Karte",      S_SDMENU },
  { "Einstellungen", S_EINST },
};
static const int MENUE_N = sizeof(MENUE) / sizeof(MENUE[0]);
// System sitzt jetzt in den Einstellungen; "Menü-Stil" waehlt Kacheln <-> Liste.
// EINST[] dient nur noch als feste Reihenfolge/Laenge; die Beschriftung liefert
// einstName() zweisprachig. Die Texte hier sind daher nur Platzhalter.
static const char *EINST[] = { "Licht", "Schrift", "Farben", "Menü-Stil", "Ton", "Krümeltöne", "Akku", "Punkte", "System", "LoRa-Name", "Sprache", "Updates" };
static const int EINST_N = 12;
static bool   nameEdit = false;          // LoRa-Name wird gerade getippt
static String nameNeu;
// Untermenue "SD-Karte": buendelt Dateibrowser und Web-Zugriff unter einem Menuepunkt.
static const char *SDMENU[] = { "Dateiansicht", "Web-Daten", "USB-Speicher" };
static const char *SDMENU_EN[] = { "Files", "Web data", "USB drive" };
static const int SDMENU_N = 3;
static const char *sdMenueName(int i) { return sprache ? SDMENU_EN[i] : SDMENU[i]; }
// Untermenue "Uhr": Uhrzeit, Wecker, Weltzeit.
static const char *UHRMENU[] = { "Uhrzeit", "Wecker", "Weltzeit" };
static const char *UHRMENU_EN[] = { "Time", "Alarm", "World clock" };
static const int UHRMENU_N = 3;
static const char *uhrMenueName(int i) { return sprache ? UHRMENU_EN[i] : UHRMENU[i]; }
static int uhrMenueWahl = 0, weltWahl = 0;
// Untermenue "WLAN": Netze suchen/verbinden, Netzwerk-Tools, Wardriving.
static const char *WLANMENU[] = { "Netze suchen", "WLAN-Analyse", "Deauth-Wächter", "Netzwerk-Tools", "Wardriving" };
static const char *WLANMENU_EN[] = { "Scan networks", "Wi-Fi analysis", "Deauth guard", "Network tools", "Wardriving" };
static const int WLANMENU_N = 5;
// Untermenue "ESP-NOW": Chat mit Geraeten in der Naehe, Zweitbildschirm.
static const int ESPMENU_N = 2;
static int espMenueWahl = 0;
static const char *espMenueName(int i) { return i == 0 ? T("Geräte & Chat", "Chat, devices")
       : schriftWahl ? T("2. Bildschirm", "2nd screen") : T("Zweitbildschirm", "Second screen"); }   // grosse Schrift: muss in die Kachel passen
static bool zweitVergessen = false;     // N gedrueckt: Rueckfrage "neu koppeln"
static int wlanAnaSicht = 0;            // 0 = Kanäle, 1 = offene Netze
static int wlanOffenWahl = 0;
static const char *wlanMenueName(int i) { return sprache ? WLANMENU_EN[i] : WLANMENU[i]; }
// Untermenue "Audio Lab": Mikrofon-Werkzeuge. Jeder Unterpunkt ist ein eigener
// Screen (alScreen). Nur der Analyzer belegt bisher das Mikro (Schritt 1).
enum AudioScreen : uint8_t { AL_MENU, AL_ANALYZER, AL_MORSE, AL_DTMF, AL_FREQ, AL_NOISE, AL_REC };
static AudioScreen alScreen = AL_MENU;
static int  alWahl = 0;
static bool alMicWunsch = false;        // Mic starten, sobald MP3 den I2S-Bus frei hat
static int  morseFreq = 700;            // Zieltonhoehe des Morse-Decoders (Hz)
static int   freqZiel = 1000;           // Frequenzdetektor: Zielfrequenz (Hz)
static float freqSchwelle = 5.0f;       // Frequenzdetektor: Schwelle als Verhaeltnis (Ton/Schnitt)
static float freqStaerke = 0;           // zuletzt gemessenes Verhaeltnis bei freqZiel
static bool  freqErkannt = false;       // Zielfrequenz aktuell erkannt?
// Klatsch-Licht (Clapper) auf dem Geraeusche-Screen: 1x Klatschen = Licht an,
// 2x Klatschen = Licht aus. Klatscher werden ueber die Geraeuscherkennung erkannt.
static bool     lampeAn = false;        // Zustand der geschalteten "Lampe" (RGB-LED)
static int      klatschN = 0;           // Klatscher in der laufenden Serie
static uint32_t klatschZeit = 0;        // Zeitpunkt des letzten Klatschers (ms)
static const uint32_t KLATSCH_FENSTER = 500;  // ms Fenster fuer die Doppelklatsch-Erkennung
// WAV-Recorder (Schritt 6): Mic-Block -> 16 kHz/16 Bit Mono PCM auf SD (/REC).
static File     recDatei;               // offene WAV-Datei waehrend der Aufnahme
static bool     recAktiv = false;       // laeuft gerade eine Aufnahme?
static uint32_t recSamples = 0;         // bisher geschriebene Samples (fuer Dauer + Header)
static String   recName;                // Pfad der aktuellen/letzten Aufnahme
static String   recInfo;                // Statuszeile (zuletzt gespeichert / Fehler)
static const char *AUDIO_MENU[] = { "Analyzer", "Morse (slow)", "DTMF-Decoder", "Frequenzdetektor", "Klatsch-Licht", "WAV-Recorder" };
static const char *AUDIO_MENU_EN[] = { "Analyzer", "Morse (slow)", "DTMF decoder", "Frequency detector", "Clap light", "WAV recorder" };
static const int AUDIO_MENU_N = 6;
static const char *audioMenueName(int i) { return sprache ? AUDIO_MENU_EN[i] : AUDIO_MENU[i]; }

static Seite  seite = S_MENUE;
static int    akku = -1;                // Prozent, -1 = noch nicht gemessen
static int    menueWahl = 0, einstWahl = 0, mp3Wahl = 0, webWahl = 0, sdMenueWahl = 0, wlanMenueWahl = 0;
static String eingabe;
static String gpsMeldung;
static String notizText, notizMeldung;
static bool   gpsGefeiert = false;
// GPS-Untermenue und seine Ansichten.
enum GpsAnsicht : uint8_t { GA_MENUE, GA_ORT, GA_SAT, GA_KOMPASS, GA_ZIEL };
static GpsAnsicht gpsAnsicht = GA_MENUE;
static int    gpsMenueWahl = 0;
static const int GPSMENU_N = 4;
static const char *gpsMenueName(int i) {
  return i == 0 ? T("Standort", "Position") : i == 1 ? T("Satelliten", "Satellites")
       : i == 2 ? T("Kompass", "Compass") : T("Nach Hause", "Go home");
}
// "Nach Hause": 3 gespeicherte Ziele (NVS "adv": zlat0/zlon0 ...), Pfeil + Entfernung.
static const int ZIELE = 3;
static int      zielWahl = 0;
static double   zielLat[ZIELE], zielLon[ZIELE];
static bool     zielDa[ZIELE];
static bool     zielGeladen = false;
static uint32_t zielSAb = 0;           // erstes S (Ueberschreiben bestaetigen)
static bool     zielAngekommen = false;
static const char *zielName(int i) {
  static const char *D[ZIELE] = { "Zuhause", "Auto", "Ziel 3" };
  static const char *E[ZIELE] = { "Home", "Car", "Target 3" };
  return T(D[i], E[i]);
}
// Bewegungskompass: Blickrichtung des Geraets relativ zu Nord (Grad, 0 = Nord).
static float  kompHeading = 0;       // aktuelle Richtung
static bool   kompRef = false;       // schon einmal per GPS eingenordet?
static uint32_t kompLetzt = 0;       // letzter Gyro-Takt (fuer dt)
// Wasserwaage: Nullpunkt (Tara), per Enter auf die aktuelle Lage gesetzt.
static float  waageNullX = 0, waageNullY = 0;
static bool     gpsTrack = false;      // Strecken-Aufzeichnung laeuft
static String   gpsTrackDatei;         // voller Pfad der laufenden .gpx-Datei
static uint32_t gpsTrackAb = 0;        // letzter geschriebener Punkt
static int      gpsTrackN = 0;         // Anzahl Punkte im aktuellen Track
// Kleiner Kruemel, der unten durchs Hauptmenue laeuft:
static int    wandX = 20, wandDir = 1, wandStep = 0;
static uint32_t wandAb = 0;
// Grosser Kruemel, der im Leerlauf ab und zu als Gag durchs Bild laeuft:
static bool     gagLaeuft = false;
static int      gagX = 0;
static uint8_t  gagFrame = 0;
static uint32_t gagAb = 0, gagNaechste = 0, letzteEingabe = 0;
// Neue Funk-Nachricht (LoRa/ESP-NOW), noch nicht "gesehen" (keine Taste seitdem):
// Melodie, LED blinkt, und nach dem Ton laeuft Kruemel als Bote rein.
// boteStufe: 0 nichts, 1 wartet aufs Ton-Ende, 2 laeuft rein, 3 steht + Blase, 4 laeuft raus.
static bool     nachrichtNeu = false;
static uint32_t nachrichtAb = 0, boteAb = 0;
static uint8_t  boteStufe = 0;
static const char *boteText = nullptr;   // eigener Text (Zweitbildschirm-Hinweis), sonst "Neue Nachricht!"
static int      loraNeu = 0, espNeu = 0; // angekommen, waehrend der Chat nicht offen war
static void neueNachricht() {
  boteText = nullptr;
  ton.spielen(TON_MELDUNG);
  nachrichtNeu = true; nachrichtAb = millis();
  if (boteStufe == 0) boteStufe = 1;
}
// Hauptmenue-Modus: Kruemel taucht im Leerlauf im Menue auf und lebt dort sein Eigenleben.
static bool     menuKruemel = false;
static uint32_t menuNaechste = 0, menuAb = 0;
static bool     buddyRaum = false;          // Buddy-Seite zeigt den Trophaeenraum statt Kruemel
static int      raumWahl = 0;               // ausgewaehlte Trophaee (0..B_ANZ-1)
static bool     raumFragen = false;         // Detailseite "Kruemel fragen" fuer raumWahl
static bool     raumAuto = false;           // Kruemel besucht den Raum von selbst (laeuft gerade raus)
// Wecker (Uhr-Seite). Zeit kommt per WLAN/GPS - ohne gestellte Uhr klingelt nichts.
static bool     weckerAn = false;
static int      weckerH = 7, weckerM = 0;
static NeuVersion neuV;                 // Hinweis auf neue Versionen
static bool     neuVAn = true;          // Einstellung "Updates"
static bool     neuVBild = false;       // Hinweis steht gerade auf dem Bildschirm
static String   neuVText;               // Antwort auf N auf der System-Seite
static bool     weckerKlingelt = false;
static uint32_t weckerSeit = 0, weckerPiep = 0, schlummerBis = 0;
static int      weckerLetzt = -1;           // Tag*1440+Minute: jede Weckzeit nur einmal
static int      weckerTonVorher = 1;
static bool     weckerEdit = false;         // Weckzeit wird gerade gestellt
static int      weckerFeld = 0, editH = 7, editM = 0;

// Ordnet eine Seite einem Kruemel-Bereich zu (-1 = keiner).
static int bereichVonSeite(Seite s) {
  switch (s) {
    case S_WLAN: case S_WLANMENU: return B_WLAN;
    case S_GPS:    return B_GPS;
    case S_LORA:   return B_LORA;
    case S_ESPNOW: case S_ESPMENU: return B_ESPNOW;
    case S_BT:     return B_BT;
    case S_IR:     return B_IR;
    case S_NFC:    return B_NFC;
    case S_SUBGHZ: return B_SUBGHZ;
    default:       return -1;
  }
}
static std::vector<String> textZeilen;
static int    textOben = 0;

// Kruemels Kommentar (ab Level 10) zur zuletzt benutzten Seite. Kurz halten: Sprechblase.
static const char *seitenKommentar(Seite s) {
  switch (s) {
    case S_WLAN: case S_WLANMENU: case S_NETZ: case S_WLANANA: case S_DEAUTH:
                   return T("So viele WLANs!", "So much Wi-Fi!");
    case S_GPS:    return T("Wohin gehen wir?", "Where are we going?");
    case S_BT:     return T("Bluetooth-Detektiv!", "Bluetooth detective!");
    case S_LORA:   return T("Funkst du wieder?", "Radio time again?");
    case S_ESPNOW: return T("Wer ist in der Nähe?", "Who's nearby?");
    case S_IR:     return T("Fernseher aus? Hihi", "TV off? Hehe");
    case S_NFC:    return T("Karten-Zauberei!", "Card magic!");
    case S_SUBGHZ: return T("Das rauscht ja!", "So much noise!");
    case S_MP3:    return T("Schöne Musik!", "Nice music!");
    case S_AUDIO:  return T("Ich hab was gehört!", "I heard something!");
    case S_UHR: case S_UHRMENU: case S_WECKER: case S_WELTZEIT:
                   return T("Schon so spät?", "That late already?");
    case S_NOTIZ: case S_TASTEN: case S_TEXT:
                   return T("Was schreibst du?", "What are you writing?");
    case S_SD: case S_SDMENU: case S_WEB: case S_USB:
                   return T("So viele Dateien!", "So many files!");
    case S_WAAGE:  return T("Alles im Lot?", "All level?");
    case S_EINST: case S_SYSTEM:
                   return T("Alles eingestellt?", "All set up?");
    default:       return nullptr;
  }
}

// Uhrzeit, sobald sie ueber WLAN oder GPS gestellt wurde.
static bool uhrzeit(tm &z) {
  const time_t t = time(nullptr);
  if (t < 1735689600) return false;       // vor 2025: noch nicht gestellt
  localtime_r(&t, &z);
  return true;
}

static Farben farbeJetzt;
static const Farben  &farbe() {
  static int gilt = -1;
  if (gilt != farbWahl) { gilt = farbWahl; farbeJetzt = FARBEN[farbWahl]; }
  return farbeJetzt;
}
// Schrift auf gelbem Grund: in den flachen Menues grau wie gewohnt, auf den abgesetzten Seiten dunkel.
static void auswahlDunkel(bool ja) {
  farbe();
  farbeJetzt.wahlText = ja && farbWahl == 0 ? 0x1906 : FARBEN[farbWahl].wahlText;
}
static const Schrift &schrift() { return schriftWahl ? SCHRIFT_GROSS : SCHRIFT_MITTEL; }

static void helligkeitSetzen() { display.setBrightness(helligkeit * 255 / 100); }

static void einstellungenLaden() {
  speicher.begin("adv", false);
  helligkeit  = constrain(speicher.getInt("hell", 80), 20, 100);
  schriftWahl = constrain(speicher.getInt("schrift", 0), 0, 1);
  sprache     = constrain(speicher.getInt("sprache", 0), 0, 1);
  farbWahl    = speicher.getInt("farbe", 0) == 1;   // 2 war "Gelb" (bis v1.3): jetzt Dunkel
  ton.staerke = constrain(speicher.getInt("ton", 1), 0, 2);
  kruemelTon  = speicher.getInt("kton", 1) != 0;
  menuStil    = constrain(speicher.getInt("mstil", 0), 0, 2);
  akkuStil    = constrain(speicher.getInt("akku", 0), 0, 1);
  neuVAn      = speicher.getInt("vinfo", 1) != 0;
  punkteAn    = constrain(speicher.getInt("punkte", 1), 0, 1);
  morseFreq   = constrain(speicher.getInt("mfreq", 700), 300, 1500);
  morse.schwelleFaktor = constrain(speicher.getFloat("msens", 0.5f), 0.2f, 0.85f);
  freqZiel    = constrain(speicher.getInt("ffreq", 1000), 100, 6000);
  freqSchwelle = constrain(speicher.getFloat("fsens2", 5.0f), 2.0f, 25.0f);
  geraeusch.faktor = constrain(speicher.getFloat("gsens", 4.0f), 2.0f, 12.0f);
  weckerAn    = speicher.getBool("wan", false);
  lora.geraetName = speicher.getString("lname", "");
  lora.rolle  = constrain(speicher.getInt("mrolle", 0), 0, LoRaFunk::ROLLEN - 1);
  weckerH     = constrain(speicher.getInt("wh", 7), 0, 23);
  weckerM     = constrain(speicher.getInt("wm", 0), 0, 59);
  waageNullX  = speicher.getFloat("wnx", 0);
  waageNullY  = speicher.getFloat("wny", 0);
}

// --- Zeichnen ---------------------------------------------------------
static bool titelLaeuft = false;   // Titel ist Lauftext -> regelmaessig neu zeichnen
static uint8_t zweitAnsicht();
static void rahmenFlach(const char *titel, const char *rechts, const char *hilfe) {
  const Farben &f = farbe();
  bild.fillScreen(f.hg);
  bild.fillRect(0, 0, W, KOPF, f.kopf);

  // Rechts im Kopf, von aussen nach innen: Akku -> Empfangszeichen -> Uhr/Position.
  // "grenze" ist die linke Kante des schon belegten rechten Blocks; so ueberlappt
  // sich nichts, egal wie breit der Akkuwert gerade ist.
  int grenze;
  if (akkuStil == 1) {                      // Batterie-Symbol statt Prozentzahl
    const int bw = 20, bh = 10, bx = W - 6 - 2 - bw, by = (KOPF - bh) / 2;
    bild.drawRect(bx, by, bw, bh, f.kopfText);
    bild.fillRect(bx + bw, by + 3, 2, bh - 6, f.kopfText);       // Pluspol
    const int fuell = (bw - 4) * max(akku, 0) / 100;
    const uint16_t fc = akku >= 0 && akku <= 15 ? 0xF800 : f.kopfText;
    if (fuell > 0) bild.fillRect(bx + 2, by + 2, fuell, bh - 4, fc);
    grenze = bx - 9;
  } else {                                  // Prozentzahl (Standard)
    char a[8];
    snprintf(a, sizeof a, "%d%%", max(akku, 0));
    textRechts(bild, SCHRIFT_MITTEL, a, W - 6, 20, f.kopfText);
    grenze = W - 6 - textBreite(bild, SCHRIFT_MITTEL, a) - 9;
  }

  if (wlan.verbunden()) {                  // kleines Empfangszeichen links neben dem Akku
    const int bx = grenze - 11;
    for (int i = 0; i < 3; i++) bild.fillRect(bx + i * 4, 16 - i * 4, 3, 4 + i * 4, f.kopfText);
    grenze = bx - 8;
  }
  if (zweit.verbunden()) {                 // Zweitbildschirm verbunden: zwei kleine Bildschirme
    const int bx = grenze - 15;
    bild.drawRect(bx, 7, 10, 8, f.kopfText);
    bild.fillRect(bx + 5, 11, 10, 8, f.kopfText);
    grenze = bx - 8;
  } else if (zweit.an) {                   // an, aber kein Display da: nur Umrisse
    const int bx = grenze - 15;
    bild.drawRect(bx, 7, 10, 8, f.kopfText);
    bild.fillRect(bx + 5, 11, 10, 8, f.kopf);
    bild.drawRect(bx + 5, 11, 10, 8, f.kopfText);
    grenze = bx - 8;
  }
  if (espnow.an) {                         // ESP-NOW-Anzeige in der Statusleiste
    char en[16];
    if (espnow.scanAn) snprintf(en, sizeof en, "%s", T("ESP-NOW sucht", "ESP-NOW scan"));     // gelb = noch nicht verbunden
    else               snprintf(en, sizeof en, "ESP-NOW K%d", espnow.kanal);  // grün = eingerastet
    const uint16_t ec = espnow.scanAn ? f.wahl : bild.color565(76, 196, 90);
    textRechts(bild, SCHRIFT_KLEIN, en, grenze, 18, ec);
    grenze -= textBreite(bild, SCHRIFT_KLEIN, en) + 8;
  }

  if (rechts && *rechts) {                 // Uhr bzw. Positionszaehler links daneben
    textRechts(bild, SCHRIFT_MITTEL, rechts, grenze, 20, f.kopfText);
    grenze -= textBreite(bild, SCHRIFT_MITTEL, rechts) + 8;
  }

  // Titel links. Passt er nicht, läuft er als Lauftext (Marquee) durch, damit man
  // ihn komplett lesen kann (z.B. langer Gerätename im ESP-NOW-Chat).
  const char *titc = titel ? titel : "";
  const int maxW = grenze - 8;                       // verfügbare Breite links
  const int tw = textBreite(bild, SCHRIFT_MITTEL, titc);
  titelLaeuft = tw > maxW;                           // Loop zeichnet dann laufend neu
  if (tw <= maxW) {
    textLinks(bild, SCHRIFT_MITTEL, titc, 8, 20, f.kopfText);
  } else {
    const int luecke = 28;                           // Abstand vor der Wiederholung
    const int periode = tw + luecke;
    const int off = (int)((millis() / 25) % (uint32_t)periode);   // ~40 px/s nach links
    bild.setClipRect(8, 0, maxW, KOPF);
    textLinks(bild, SCHRIFT_MITTEL, titc, 8 - off, 20, f.kopfText);
    textLinks(bild, SCHRIFT_MITTEL, titc, 8 - off + periode, 20, f.kopfText);  // nahtloser Umlauf
    bild.clearClipRect();
  }

  textLinks(bild, SCHRIFT_KLEIN, hilfe, 8, H - 5, f.info);
}
static void fussStatus(const char *t, uint16_t f) { stil::fussStatus(t, f, farbe().text, farbe().info, farbe().hg); }
// flach = true: Hauptmenue (die kleinen Menue-Stile bleiben ganz flach). Sonst abgesetzt.
static bool   istFlach = false;
static void rahmen(const char *titel, const char *rechts, const char *hilfe, bool flach = false) {
  mit.titel(titel);
  if (zweit.an && zweitAnsicht() != KS_LISTE) zweit.hinweis(titel, hilfe);
  istFlach = flach;
  if (flach) { rahmenFlach(titel, rechts, hilfe); return; }
  auswahlDunkel(true);
  mit.wahlFarbe(farbe().wahlText);
  const Farben &f = farbe();
  const uint16_t rollen[] = { f.hg, f.text, f.info, f.kopf, f.kopfText, f.wahl, f.wahlText };
  stil::laden(farbWahl, rollen, 7);
  bild.fillScreen(f.hg);
  // Kopf: Verlauf, helle Oberkante, auslaufende Zierlinie, weicher Schatten darunter.
  stil::flaeche(0, 0, W, KOPF - 2, 0, stil::KO, 8);
  stil::zeile(0, 0, W, stil::KLICHT);
  for (int i = 0; i < 16; i++) for (int k = 1; k <= 2; k++) stil::zeile(i * W / 16, KOPF - k, W / 16, stil::GL + i);
  stil::zeile(0, KOPF, W, stil::HG1); stil::zeile(0, KOPF + 1, W, stil::HG2);
  const uint16_t still = stil::farbton(stil::STILL);

  // Rechts im Kopf, von aussen nach innen: Akku -> Empfangszeichen -> Uhr/Position.
  // "grenze" ist die linke Kante des schon belegten rechten Blocks; so ueberlappt
  // sich nichts, egal wie breit der Akkuwert gerade ist.
  int grenze;
  if (akkuStil == 1) {                      // Batterie-Symbol statt Prozentzahl
    const int bw = 22, bh = 12, bx = W - 8 - 2 - bw, by = 6;
    stil::flaeche(bx, by, bw, bh, 3, stil::STILL);
    stil::flaeche(bx + bw, by + 3, 2, bh - 6, 1, stil::STILL);   // Pluspol
    stil::flaeche(bx + 1, by + 1, bw - 2, bh - 2, 2, stil::KO + 5);
    const int fuell = (bw - 4) * max(akku, 0) / 100;
    if (fuell > 0) stil::flaeche(bx + 2, by + 2, fuell, bh - 4, 1, akku <= 15 ? stil::ROT : stil::STILL);
    grenze = bx - 9;
  } else {                                  // Prozentzahl (Standard)
    char a[8];
    snprintf(a, sizeof a, "%d%%", max(akku, 0));
    textRechts(bild, SCHRIFT_MITTEL, a, W - 8, 19, akku >= 0 && akku <= 15 ? stil::farbton(stil::ROT) : still);
    grenze = W - 8 - textBreite(bild, SCHRIFT_MITTEL, a) - 9;
  }

  if (wlan.verbunden()) {                  // kleines Empfangszeichen links neben dem Akku
    const int bx = grenze - 11;
    for (int i = 0; i < 3; i++) bild.fillRect(bx + i * 4, 15 - i * 4, 3, 4 + i * 4, still);
    grenze = bx - 8;
  }
  if (zweit.verbunden()) {                 // Zweitbildschirm verbunden: zwei kleine Bildschirme
    const int bx = grenze - 15;
    bild.drawRect(bx, 6, 10, 8, still);
    bild.fillRect(bx + 5, 10, 10, 8, still);
    grenze = bx - 8;
  } else if (zweit.an) {                   // an, aber kein Display da: nur Umrisse
    const int bx = grenze - 15;
    bild.drawRect(bx, 6, 10, 8, still);
    bild.fillRect(bx + 5, 10, 10, 8, f.kopf);
    bild.drawRect(bx + 5, 10, 10, 8, still);
    grenze = bx - 8;
  }
  if (espnow.an) {                         // ESP-NOW-Anzeige in der Statusleiste
    char en[16];
    if (espnow.scanAn) snprintf(en, sizeof en, "%s", T("ESP-NOW sucht", "ESP-NOW scan"));     // gelb = noch nicht verbunden
    else               snprintf(en, sizeof en, "ESP-NOW K%d", espnow.kanal);  // grün = eingerastet
    const uint16_t ec = espnow.scanAn ? f.wahl : stil::farbton(stil::GRUEN);
    textRechts(bild, SCHRIFT_KLEIN, en, grenze, 17, ec);
    grenze -= textBreite(bild, SCHRIFT_KLEIN, en) + 8;
  }

  if (rechts && *rechts) {                 // Uhr bzw. Positionszaehler links daneben
    textRechts(bild, SCHRIFT_MITTEL, rechts, grenze, 19, f.kopfText);
    grenze -= textBreite(bild, SCHRIFT_MITTEL, rechts) + 8;
  }

  // Titel links. Passt er nicht, läuft er als Lauftext (Marquee) durch, damit man
  // ihn komplett lesen kann (z.B. langer Gerätename im ESP-NOW-Chat).
  const char *titc = titel ? titel : "";
  const int maxW = grenze - 8;                       // verfügbare Breite links
  const int tw = textBreite(bild, SCHRIFT_MITTEL, titc) + 1;   // fett
  titelLaeuft = tw > maxW;                           // Loop zeichnet dann laufend neu
  if (tw <= maxW) {
    stil::fett(SCHRIFT_MITTEL, titc, 8, 19, f.kopfText, stil::KSCHATTEN);
  } else {
    const int luecke = 28;                           // Abstand vor der Wiederholung
    const int periode = tw + luecke;
    const int off = (int)((millis() / 25) % (uint32_t)periode);   // ~40 px/s nach links
    bild.setClipRect(8, 0, maxW, KOPF - 2);
    stil::fett(SCHRIFT_MITTEL, titc, 8 - off, 19, f.kopfText, stil::KSCHATTEN);
    stil::fett(SCHRIFT_MITTEL, titc, 8 - off + periode, 19, f.kopfText, stil::KSCHATTEN);  // nahtloser Umlauf
    bild.clearClipRect();
  }

  stil::fusszeile(hilfe, f.text, f.info);
}

// Vorwaerts-Deklarationen: liste() zeichnet jetzt Symbole und kuerzt Namen,
// die eigentlichen Funktionen stehen weiter unten.
static void menuIcon(int ic, int cx, int cy, uint16_t c, uint16_t bg, float s);
static String passtEin(const Schrift &s, const char *name, int maxB);

// Text, der in maxB Pixel passen muss: passt er nicht, laeuft er durch (laeuft = true, die
// gewaehlte Zeile) oder wird mit ".." gekuerzt. Die Schrift wird nie kleiner.
// platz: 0 = Name, 1 = Wert daneben (jeder hat seinen eigenen Takt). plastisch = grosse Kachel.
static void laufText(int platz, const Schrift &s, const char *text, int x, int maxB, int grund,
                     uint16_t f, bool laeuft, bool plastisch = false) {
  const int b = textBreite(bild, s, text);
  if (b <= maxB) {
    if (plastisch) stil::fett(s, text, x + (maxB - b) / 2, grund, f, stil::SCHATTEN);
    else           textLinks(bild, s, text, x, grund, f);
    return;
  }
  if (!laeuft) { textLinks(bild, s, passtEin(s, text, maxB).c_str(), x, grund, f); return; }
  static String   zuletzt[3];
  static uint32_t ab[3];
  if (zuletzt[platz] != text) { zuletzt[platz] = text; ab[platz] = millis(); }
  const int periode = b + 28;                      // 28 px Abstand vor der Wiederholung
  const uint32_t t = (millis() - ab[platz]) % (uint32_t)(1000 + periode * 25);
  const int off = t < 1000 ? 0 : (int)((t - 1000) / 25);      // 1 s stehen, dann ~40 px/s
  bild.setClipRect(x, grund - s.gross - 6, maxB, s.gross + 13);
  stil::Stumm still;                               // der Zweitbildschirm bekommt die ganze Liste
  for (int k = 0; k < 2; k++) {
    if (plastisch) stil::fett(s, text, x - off + k * periode, grund, f, stil::SCHATTEN);
    else           textLinks(bild, s, text, x - off + k * periode, grund, f);
  }
  bild.clearClipRect();
  titelLaeuft = true;                              // Loop zeichnet weiter
}
struct Raster { int sichtbar, erste, x, w, zeile, th; int y(int i) const { return KOPF + 3 + i * zeile; } };
static Raster raster(int anzahl, int wahl) {
  Raster r;
  r.sichtbar = schriftWahl ? 2 : 3;
  r.erste = constrain(wahl - r.sichtbar / 2, 0, max(0, anzahl - r.sichtbar));
  r.x = 6; r.w = W - (anzahl > r.sichtbar ? 18 : 12);
  r.zeile = (H - KOPF - FUSS) / r.sichtbar; r.th = r.zeile - 4;
  return r;
}
static void rollbalken(const Raster &r, int anzahl) { stil::rollbalken(KOPF + 4, H - KOPF - FUSS - 7, r.erste, r.sichtbar, anzahl); }
// An = gelbe Flaeche mit dunkler Schrift, Aus = dunkel mit grauer Schrift, sonst neutral.
static void statusFeld(const char *t, int x, int y, int w, int h, int st, bool laeuft = false) {
  const Farben &f = farbe();
  const Schrift &s = schrift();
  stil::kachel(x, y, w, h, 7, st == 1 ? stil::GEWAEHLT : st == 0 ? stil::AUS : stil::NORMAL);
  const uint16_t farbig = st == 1 ? f.wahlText : st == 0 ? f.info : f.text;
  const int tw = textBreite(bild, s, t), grund = y + (h + s.gross) / 2;
  if (tw > w - 8) laufText(1, s, t, x + 4, w - 8, grund, farbig, laeuft);
  else            textLinks(bild, s, t, x + (w - tw) / 2, grund, farbig);
}

// Abgesetzte Zeile der Untermenues: Kachel und Zeichen (dieselben wie im flachen Menue).
// Rueckgabe: ab hier beginnt der Text.
static int zeileAbgesetzt(int x, int y, int w, int h, bool akt, int sym) {
  const Farben &f = farbe();
  stil::kachel(x, y, w, h, 7, akt ? stil::GEWAEHLT : stil::NORMAL);
  if (sym == IC_NONE) return x + 10;
  menuIcon(sym, x + 17, y + h / 2, akt ? f.wahlText : f.wahl, stil::farbton((akt ? stil::AN : stil::FL) + 4), 0.82f);
  return x + 34;
}
static void listeAbgesetzt(int anzahl, int wahl, const char *(*name)(int), String (*wert)(int),
                           int einIcon, Icon (*iconCb)(int)) {
  const Farben &f = farbe();
  const Schrift &s = schrift();
  const Raster r = raster(anzahl, wahl);
  for (int i = 0; i < r.sichtbar && r.erste + i < anzahl; i++) {
    const int nr = r.erste + i, y = r.y(i), grund = y + (r.th + s.gross) / 2;
    const bool akt = nr == wahl;
    const int tx = zeileAbgesetzt(r.x, y, r.w, r.th, akt, iconCb ? iconCb(nr) : einIcon);
    int rechts = r.x + r.w - 7;
    const String v = wert ? wert(nr) : String();
    if (v.length()) {
      textRechts(bild, s, v.c_str(), rechts, grund, akt ? f.wahlText : f.info);
      rechts -= textBreite(bild, s, v.c_str()) + 6;
    }
    laufText(0, s, name(nr), tx, rechts - tx, grund, akt ? f.wahlText : f.text, akt);
  }
  rollbalken(r, anzahl);
}

// Scroll-Liste im Balken-Stil (vereinheitlicht mit dem Hauptmenue):
// umrandete Kacheln, Symbol links (optional), Text rechts, Wert rechtsbuendig.
// Gewaehlt = gelbe Fuellung / grauer Rand / graue Schrift+Symbol.
// einIcon = ein festes Symbol fuer alle Zeilen; iconCb = Symbol je Zeile.
static void liste(int anzahl, int wahl, const char *(*name)(int), String (*wert)(int),
                  int einIcon = IC_NONE, Icon (*iconCb)(int) = nullptr) {
  mit.liste(anzahl, wahl, name, wert, nullptr);
  if (!istFlach) { listeAbgesetzt(anzahl, wahl, name, wert, einIcon, iconCb); return; }
  const Farben &f = farbe();
  const Schrift &s = schrift();
  const int sichtbar = schriftWahl ? 2 : 3;
  const int x = 6, w = W - 12 - 4;                  // 4 px rechts fuer Scrollbalken
  const int zeile = (H - KOPF - FUSS) / sichtbar;
  const int th = zeile - 3;
  const int erste = constrain(wahl - sichtbar / 2, 0, max(0, anzahl - sichtbar));

  for (int i = 0; i < sichtbar && erste + i < anzahl; i++) {
    const int nr = erste + i;
    const int y = KOPF + 2 + i * zeile;
    const bool akt = (nr == wahl);
    const uint16_t bg = akt ? f.wahl : f.hg;
    const uint16_t fg = akt ? f.wahlText : f.text;
    const uint16_t ic = akt ? f.wahlText : f.wahl;
    const uint16_t rand = akt ? f.info : f.wahl;
    if (akt) bild.fillRoundRect(x, y, w, th, 7, bg);
    bild.drawRoundRect(x, y, w, th, 7, rand);
    const int grund = y + (th + s.gross) / 2;
    const int sym = iconCb ? iconCb(nr) : einIcon;
    int tx = x + 10;
    if (sym != IC_NONE) { menuIcon(sym, x + 17, y + th / 2, ic, bg, 0.82f); tx = x + 34; }
    int labelB = w - (tx - x) - 4;
    if (wert) {
      const String v = wert(nr);
      if (v.length()) {
        const int vw = textBreite(bild, s, v.c_str());
        textLinks(bild, s, v.c_str(), x + w - vw - 8, grund, fg);
        labelB -= vw + 10;
      }
    }
    laufText(0, s, name(nr), tx, labelB, grund, fg, akt);
  }
  // Scrollbalken rechts:
  if (anzahl > sichtbar) {
    const int hoehe = H - KOPF - FUSS;
    const int b = max(10, hoehe * sichtbar / anzahl);
    const int y = KOPF + (hoehe - b) * erste / (anzahl - sichtbar);
    bild.fillRect(W - 4, y, 3, b, f.info);
  }
}

static const char *menueName(int i) {
  // Eigennamen (WLAN, Bluetooth, GPS, LoRa, ESP-NOW, NFC, Buddy ...) bleiben gleich;
  // uebersetzt werden nur die echten Woerter.
  switch (MENUE[i].ziel) {
    case S_WLANMENU: return T("WLAN", "Wi-Fi");
    case S_UHRMENU: return T("Uhr", "Clock");
    case S_IR:      return T("Infrarot", "Infrared");
    case S_MP3:     return T("Musik", "Music");
    case S_NOTIZ:   return T("Notizen", "Notes");
    case S_SDMENU:  return T("SD-Karte", "SD Card");
    case S_WAAGE:   return T("Wasserwaage", "Level");
    case S_EINST:   return T("Einstellungen", "Settings");
    default:        return MENUE[i].name;
  }
}
static const char *einstName(int i) {
  switch (i) {
    case 0:  return T("Licht", "Light");
    case 1:  return T("Schrift", "Font");
    case 2:  return T("Farben", "Colors");
    case 3:  return T("Menü-Stil", "Menu style");
    case 4:  return T("Ton", "Sound");
    case 5:  return T("Krümeltöne", "Buddy sfx");
    case 6:  return T("Akku", "Battery");
    case 7:  return T("Punkte", "Dots");
    case 8:  return T("System", "System");
    case 9:  return T("LoRa-Name", "LoRa name");
    case 10: return T("Sprache", "Language");
    case 11: return "Updates";
    default: return "";
  }
}
static String einstWert(int i) {
  switch (i) {
    case 0: return String(helligkeit) + "%";
    case 1: return schriftWahl ? T("Riesig", "Huge") : T("Gross", "Large");
    case 2: return !sprache ? farbe().name : farbWahl ? "Light" : "Dark";
    case 3: return menuStil == 0 ? T("Einzeln", "Single")
                 : menuStil == 1 ? T("Kacheln", "Tiles") : T("Liste", "List");
    case 4: return ton.staerke == 0 ? T("Aus", "Off")
                 : ton.staerke == 1 ? T("Leise", "Quiet") : T("Laut", "Loud");
    case 5: return kruemelTon ? T("An", "On") : T("Aus", "Off");
    case 6: return akkuStil == 0 ? "%" : T("Symbol", "Icon");
    case 7: return punkteAn ? T("An", "On") : T("Aus", "Off");
    case 8: return ">";                       // System: oeffnet eigene Seite
    case 9: return lora.name();
    case 11: return neuVAn ? T("An", "On") : T("Aus", "Off");   // nach neuen Versionen schauen
    case 10: return sprache ? "English" : "Deutsch";   // je in eigener Sprache, zum Wiedererkennen
    default: return "";
  }
}

// --- Icons fuer die Menue-Kacheln -------------------------------------
// Ein eigenes Icon je Zielseite, zentriert um (cx,cy). s skaliert die
// Groesse (1.0 ~ 22 px fuer Kacheln, ~1.8 fuer die Riesenkachel).
// c = Zeichenfarbe, bg = Hintergrund (fuer ausgestanzte Loecher).
static void menuIcon(int ic, int cx, int cy, uint16_t c, uint16_t bg, float s = 1.0f) {
  auto X = [&](float d) { return cx + (int)lroundf(d * s); };
  auto Y = [&](float d) { return cy + (int)lroundf(d * s); };
  auto L = [&](float d) { return max(1, (int)lroundf(d * s)); };   // Laenge/Radius
  // Dicker Bogen (Kette runder Punkte), Winkel in Grad: 0=rechts, 90=unten,
  // 180=links, 270=oben. ux/uy = Mittelpunkt relativ zum Icon-Zentrum.
  auto bogen = [&](float ux, float uy, float r, float a0, float a1, float th, uint16_t col) {
    const int n = max(3, (int)(fabsf(a1 - a0) * r * s / 60.0f));
    for (int i = 0; i <= n; i++) {
      const float a = (a0 + (a1 - a0) * i / n) * 0.0174533f;
      bild.fillCircle(X(ux + r * cosf(a)), Y(uy + r * sinf(a)), L(th), col);
    }
  };
  // Dicke Linie mit runden Enden (wie stroke-linecap=round).
  auto strich = [&](float x0, float y0, float x1, float y1, float th, uint16_t col) {
    const int n = max(2, (int)(hypotf(x1 - x0, y1 - y0) * s / 1.4f));
    for (int i = 0; i <= n; i++) {
      const float t = (float)i / n;
      bild.fillCircle(X(x0 + (x1 - x0) * t), Y(y0 + (y1 - y0) * t), L(th), col);
    }
  };
  switch (ic) {
    case IC_WLAN:                          // WLAN: zwei Boegen ueber Punkt
      bild.fillCircle(X(0), Y(5), L(2.1), c);
      bogen(0, 5, 6.5, 218, 322, 1.2, c);
      bogen(0, 5, 11,  214, 326, 1.2, c);
      break;
    case IC_BT:                            // Bluetooth-Rune
      strich(0, -9, 0, 9, 1.2, c);
      strich(0, -9, 5.5, -4, 1.2, c);
      strich(5.5, -4, -5.5, 4, 1.2, c);
      strich(-5.5, -4, 5.5, 4, 1.2, c);
      strich(5.5, 4, 0, 9, 1.2, c);
      break;
    case IC_SAT:                           // Satellit: Koerper + zwei Solarfluegel + Funkbogen
      strich(-9, -9, -4, -4, 2.6, c);
      strich(4, 4, 9, 9, 2.6, c);
      strich(-3, 0, 0, -3, 2.6, c);
      strich(0, 3, 3, 0, 2.6, c);
      bogen(-3, 3, 6, 110, 160, 1.0, c);
      bogen(-3, 3, 9.5, 110, 160, 1.0, c);
      break;
    case IC_KOMPASS:                       // Kompass: Ring + schraege Nadel
      bild.fillCircle(X(0), Y(0), L(10.5), c);
      bild.fillCircle(X(0), Y(0), L(8.3), bg);
      bild.fillTriangle(X(5), Y(-6), X(-2.4), Y(-1.8), X(2.4), Y(1.8), c);
      bild.drawLine(X(-2.4), Y(-1.8), X(-5), Y(6), c);
      bild.drawLine(X(2.4), Y(1.8), X(-5), Y(6), c);
      break;
    case IC_GPS:                           // Standort-Pin (gefuellt, Loch)
      bild.fillCircle(X(0), Y(-2), L(7.5), c);
      bild.fillTriangle(X(-6), Y(2), X(6), Y(2), X(0), Y(11), c);
      bild.fillCircle(X(0), Y(-2.4), L(3), bg);
      break;
    case IC_UHR:                           // Uhr (Ring + Zeiger)
      bild.fillCircle(X(0), Y(0), L(9.4), c);
      bild.fillCircle(X(0), Y(0), L(7.2), bg);
      strich(0, 0, 0, -5.5, 1.1, c);
      strich(0, 0, 4, 1.8, 1.1, c);
      break;
    case IC_LORA:                          // Funkwellen beidseitig
      bild.fillCircle(X(0), Y(0), L(2.2), c);
      bogen(0, 0, 6.5, 135, 225, 1.1, c);
      bogen(0, 0, 12,  130, 230, 1.1, c);
      bogen(0, 0, 6.5, -45, 45,  1.1, c);
      bogen(0, 0, 12,  -50, 50,  1.1, c);
      break;
    case IC_NFC:                           // Karte + Kontaktlos-Boegen
      bild.drawRoundRect(X(-9.5), Y(-8.5), L(11), L(17), L(2), c);
      bild.drawRoundRect(X(-9.5) + 1, Y(-8.5) + 1, L(11) - 2, L(17) - 2, max(1, L(2) - 1), c);
      bogen(-1, 0, 7.5, -48, 48, 1.1, c);
      bogen(-1, 0, 11,  -52, 52, 1.1, c);
      break;
    case IC_SUBGHZ:                        // Antenne mit Wellen oben
      strich(0, 10, 0, -3, 1.0, c);
      bild.fillCircle(X(0), Y(-5), L(2.4), c);
      bogen(0, -5, 8.5,  235, 305, 1.1, c);
      bogen(0, -5, 12.5, 232, 308, 1.1, c);
      break;
    case IC_IR:                            // Fernbedienung (gefuellt, Loecher)
      bild.fillRoundRect(X(-5.5), Y(-10), L(11), L(20), L(3), c);
      bild.fillCircle(X(0), Y(-6), L(1.7), bg);
      bild.fillCircle(X(-2.4), Y(-1), L(1.2), bg); bild.fillCircle(X(2.4), Y(-1), L(1.2), bg);
      bild.fillCircle(X(-2.4), Y(3.2), L(1.2), bg); bild.fillCircle(X(2.4), Y(3.2), L(1.2), bg);
      break;
    case IC_MP3:                           // Note (Balken + gefuellte Koepfe)
      strich(-2, 6, -2, -8, 1.1, c);
      strich(8, 4, 8, -10.5, 1.1, c);
      strich(-2, -8, 8, -10.5, 1.1, c);
      bild.fillEllipse(X(-4.6), Y(6.4), L(3.6), L(2.9), c);
      bild.fillEllipse(X(5.6), Y(4), L(3.6), L(2.9), c);
      break;
    case IC_BUDDY:                         // Kruemel-Koepfchen
      bild.fillEllipse(X(0), Y(2), L(9.5), L(7.5), c);
      bild.fillEllipse(X(-6), Y(-4.5), L(2.4), L(3), c);
      bild.fillEllipse(X(6), Y(-4.5), L(2.4), L(3), c);
      bild.fillCircle(X(-3.4), Y(0.5), L(1.3), bg);
      bild.fillCircle(X(3.4), Y(0.5), L(1.3), bg);
      bild.fillTriangle(X(-1.6), Y(4), X(1.6), Y(4), X(0), Y(6), bg);
      break;
    case IC_NOTIZ:                         // Notizzettel
      bild.drawRect(X(-8), Y(-9.5), L(16), L(19), c);
      strich(-4, -4.5, 4, -4.5, 0.7, c);
      strich(-4, 0, 4, 0, 0.7, c);
      strich(-4, 4.5, 1.5, 4.5, 0.7, c);
      break;
    case IC_SD:                            // SD-Karte (abgeschnittene Ecke)
      strich(-7, -10, 4, -10, 0.8, c);
      strich(4, -10, 7.5, -6.5, 0.8, c);
      strich(7.5, -6.5, 7.5, 10, 0.8, c);
      strich(7.5, 10, -7, 10, 0.8, c);
      strich(-7, 10, -7, -10, 0.8, c);
      strich(-3, -10, -3, -6, 0.7, c);
      strich(0, -10, 0, -6, 0.7, c);
      strich(3, -9.5, 3, -6.5, 0.7, c);
      break;
    case IC_EINST:                         // Zahnrad
      bild.fillCircle(X(0), Y(0), L(7), c);
      for (int a = 0; a < 360; a += 45) {
        const float r = a * 0.0174533f;
        bild.fillCircle(X(9.2 * cosf(r)), Y(9.2 * sinf(r)), L(2.1), c);
      }
      bild.fillCircle(X(0), Y(0), L(2.8), bg);
      break;
    case IC_SEARCH:                        // Lupe
      bild.drawCircle(X(-2), Y(-2), L(6), c);
      bild.drawCircle(X(-2), Y(-2), max(1, L(6) - 1), c);
      strich(2.5, 2.5, 9, 9, 1.1, c);
      break;
    case IC_NODES:                         // Netzknoten (Dreieck)
      strich(0, -6, -6, 5, 0.9, c);
      strich(0, -6, 6, 5, 0.9, c);
      strich(-6, 5, 6, 5, 0.9, c);
      bild.fillCircle(X(0), Y(-6), L(2.6), c);
      bild.fillCircle(X(-6), Y(5), L(2.6), c);
      bild.fillCircle(X(6), Y(5), L(2.6), c);
      break;
    case IC_RADAR:                         // Radar (Boegen + Strahl)
      bogen(0, 6, 7,  200, 340, 1.1, c);
      bogen(0, 6, 11, 200, 340, 1.1, c);
      strich(0, 6, 6.5, -3.5, 1.1, c);
      bild.fillCircle(X(0), Y(6), L(1.9), c);
      break;
    case IC_BULB:                          // Gluehbirne
      bild.drawCircle(X(0), Y(-3), L(6.2), c);
      bild.drawCircle(X(0), Y(-3), max(1, L(6.2) - 1), c);
      strich(-2.6, 5, 2.6, 5, 0.9, c);
      strich(-2, 8, 2, 8, 0.9, c);
      break;
    case IC_SPEAKER:                       // Lautsprecher + Schallwellen
      bild.fillRect(X(-8), Y(-3.5), L(4.5), L(7), c);
      bild.fillTriangle(X(-3.5), Y(-3.5), X(-3.5), Y(3.5), X(2), Y(8.5), c);
      bild.fillTriangle(X(-3.5), Y(-3.5), X(2), Y(8.5), X(2), Y(-8.5), c);
      bogen(0.5, 0, 6,  -45, 45, 1.0, c);
      bogen(0.5, 0, 10, -50, 50, 1.0, c);
      break;
    case IC_FOLDER:                        // Ordner (gefuellt)
      bild.fillRect(X(-9), Y(-3.5), L(18), L(11.5), c);
      bild.fillRect(X(-9), Y(-6), L(7), L(3), c);
      bild.fillTriangle(X(-2), Y(-6), X(0), Y(-3.5), X(-2), Y(-3.5), c);
      break;
    case IC_FILE:                          // Datei (Umriss + Ecke)
      strich(-6, -9, 3, -9, 0.8, c);
      strich(3, -9, 7, -5, 0.8, c);
      strich(7, -5, 7, 9, 0.8, c);
      strich(7, 9, -6, 9, 0.8, c);
      strich(-6, 9, -6, -9, 0.8, c);
      strich(3, -9, 3, -5, 0.7, c);
      strich(3, -5, 7, -5, 0.7, c);
      break;
    case IC_TV:                            // Bildschirm
      bild.drawRoundRect(X(-10), Y(-7), L(20), L(13), L(2), c);
      strich(-4, 9, 4, 9, 0.8, c);
      break;
    case IC_AKKU:                          // Batterie
      bild.drawRoundRect(X(-9), Y(-5), L(16), L(10), L(1), c);
      bild.fillRect(X(7), Y(-2), L(2), L(4), c);
      bild.fillRect(X(-7), Y(-3), L(7), L(6), c);
      break;
    case IC_MIC:                           // Mikrofon: Kapsel + Buegel + Fuss
      bild.fillRoundRect(X(-3.5), Y(-10), L(7), L(13), L(3), c);
      bogen(0, -1, 6, 25, 155, 1.0, c);    // Buegel (U unter der Kapsel)
      strich(0, 5, 0, 10, 1.1, c);         // Staender
      strich(-3.5, 10, 3.5, 10, 1.1, c);   // Fuss
      break;
    default:
      break;
  }
}

// Kuerzt einen Namen mit ".." bis er in die Breite maxB passt.
static String passtEin(const Schrift &s, const char *name, int maxB) {
  String n = name;
  if (textBreite(bild, s, n.c_str()) <= maxB) return n;
  while (n.length() > 1 && textBreite(bild, s, (n + "..").c_str()) > maxB) n.remove(n.length() - 1);
  return n + "..";
}

// Hauptmenue-Stil 0: EINE riesige Kachel, ein Menuepunkt gross. Blaettern
// mit ; . (Pfeil hoch/runter), Punkte unten zeigen die Position.
// Farbtabelle fuer die abgesetzte Kachel. Kopf, Hintergrund und Schrift behalten genau die
// Farben der uebrigen Seiten.
static void riesenFarben() {
  const Farben &f = farbe();
  uint16_t rollen[] = { f.hg, f.text, f.info, f.kopf, f.kopfText, f.wahl, f.wahlText };
  if (!farbWahl) for (uint16_t &r : rollen) r = stil::wieBisher(r);
  stil::laden(farbWahl + FARBEN_N, rollen, sizeof rollen / sizeof rollen[0]);
}
struct MenueInfo { String z1, z2; uint16_t farbe = 0; int marke = 0; };
static MenueInfo menueInfo(Seite s);
static void menueRiesen() {
  mit.liste(MENUE_N, menueWahl, menueName, nullptr, nullptr);
  const Farben &f = farbe();
  const int x = 24, y = KOPF + 5, w = W - 48, h = 77;
  stil::flaeche(x + 1, y + 3, w - 2, h, 11, stil::SCHATTEN);
  stil::flaeche(x, y, w, h, 11, stil::AR, 6);                    // 2 px goldener Rand mit Verlauf
  stil::flaeche(x + 2, y + 2, w - 4, h - 4, 9, stil::SCHATTEN);
  stil::flaeche(x + 3, y + 3, w - 6, h - 6, 8, stil::GF, 8);
  stil::zeile(x + 11, y + 3, w - 22, stil::GLICHT);
  const Seite ziel = MENUE[menueWahl].ziel;
  // Gibt es Neuigkeiten, rueckt das Symbol nach links und macht ihnen Platz.
  const MenueInfo info = menueInfo(ziel);
  const int sx = info.z1.length() ? x + 43 : W / 2;
  stil::mulde(sx - 29, y + 6, 58, 43, 12);
  stil::symbol(ziel == S_WAAGE ? IC_WAAGE : iconFuer(ziel), sx, y + 27, true);
  if (info.z1.length()) {
    const int tx = sx + 39, tb = x + w - 7 - tx;
    laufText(0, SCHRIFT_KLEIN, info.z1.c_str(), tx, tb, y + 23, info.farbe, true);
    if (info.z2.length()) laufText(2, SCHRIFT_KLEIN, info.z2.c_str(), tx, tb, y + 40, f.info, true);
  }
  if (info.marke) {                                              // Zahl am Symbol
    char z[4]; snprintf(z, sizeof z, "%d", min(info.marke, 9));
    stil::scheibe(sx + 26, y + 9, 8, stil::ROT);
    textLinks(bild, SCHRIFT_KLEIN, z, sx + 26 - textBreite(bild, SCHRIFT_KLEIN, z) / 2, y + 14, 0xFFFF);
  }
  // Blaetterpfeile links/rechts neben der Kachel (Navigation real ueber Tasten).
  const uint16_t pfeil = stil::farbton(stil::SY + 2);
  for (int lage = 1; lage >= 0; lage--)                          // erst Schatten, dann Pfeil
    for (int d = 0; d < 3; d++) {
      const uint16_t c = lage ? stil::farbton(stil::SCHATTEN) : pfeil;
      const int my = y + h / 2 + lage, l = 10 + lage + d, r = W - 11 + lage - d;
      bild.drawLine(l + 6, my - 7, l, my, c); bild.drawLine(l, my, l + 6, my + 7, c);
      bild.drawLine(r - 6, my - 7, r, my, c); bild.drawLine(r, my, r - 6, my + 7, c);
    }
  // Name immer in SCHRIFT_GROSS. Was nicht passt ("Sub-GHz (CC1101)"), laeuft durch.
  laufText(1, SCHRIFT_GROSS, menueName(menueWahl), x + 7, w - 14, y + h - 8, f.text, true, true);
  if (punkteAn) {                                   // Positionspunkte direkt unter der Kachel
    const int sp = min(10, (W - 40) / MENUE_N), x0 = (W - (MENUE_N - 1) * sp) / 2;
    for (int i = 0; i < MENUE_N; i++) {
      if (i == menueWahl) stil::flaeche(x0 + i * sp - 4, y + h + 5, 9, 4, 2, stil::SY + 1);
      else                stil::flaeche(x0 + i * sp - 1, y + h + 5, 4, 4, 2, stil::DIMM);
    }
  }
}

// Hauptmenue-Stil 1: grosse Kacheln, Symbol links, Text rechts. Nicht
// gewaehlt: grau + gelber Rand + gelbes Symbol + weisse Schrift.
// Gewaehlt: gelb + grauer Rand + dunkle Schrift/Symbol.
static void menueKacheln() {
  mit.liste(MENUE_N, menueWahl, menueName, nullptr, nullptr);
  const Farben &f = farbe();
  const Schrift &s = schrift();
  const int sichtbar = 3;
  const int x = 6, w = W - 12 - 4;                  // 4 px rechts fuer Scrollbalken
  const int zeile = (H - KOPF - FUSS) / sichtbar;
  const int th = zeile - 3;
  const int erste = constrain(menueWahl - sichtbar / 2, 0, max(0, MENUE_N - sichtbar));
  for (int i = 0; i < sichtbar && erste + i < MENUE_N; i++) {
    const int idx = erste + i;
    const int y = KOPF + 2 + i * zeile;
    const bool akt = (idx == menueWahl);
    const uint16_t bg = akt ? f.wahl : f.hg;
    const uint16_t fg = akt ? f.wahlText : f.text;
    const uint16_t ic = akt ? f.wahlText : f.wahl;  // Symbol: gelb, gewaehlt dunkel
    const uint16_t rand = akt ? f.info : f.wahl;    // Rand: gelb, gewaehlt grau
    if (akt) bild.fillRoundRect(x, y, w, th, 7, bg);
    bild.drawRoundRect(x, y, w, th, 7, rand);
    menuIcon(iconFuer(MENUE[idx].ziel), x + 19, y + th / 2, ic, bg, 0.9f);
    const int grund = y + (th + s.gross) / 2;
    laufText(0, s, menueName(idx), x + 38, w - 44, grund, fg, akt);
  }
  if (MENUE_N > sichtbar) {
    const int hoehe = H - KOPF - FUSS;
    const int b = max(12, hoehe * sichtbar / MENUE_N);
    const int yb = KOPF + (hoehe - b) * erste / (MENUE_N - sichtbar);
    bild.fillRect(W - 4, yb, 3, b, f.info);
  }
}

// Untermenue-Kacheln: links 2/3 Beschreibung, rechts 1/3 Status (falls ein
// Wert da ist). Status "An" = gelb/grauer Rand, "Aus" = grau, sonst neutral.
// Auswahl wie im Hauptmenue (gelb gefuellt, graue Schrift).
// status(idx): 1 = An (gelb), 0 = Aus (grau), -1 = neutral. Ohne Callback wird
// der Status aus dem Wert-Text erraten (nur "An"/"Aus") - sprachunabhaengig ist
// aber der Callback, darum nutzt ihn die Einstellungsseite.
static void kachelListe(int anzahl, int wahl, const char *(*name)(int), String (*wert)(int),
                        int einIcon = IC_NONE, Icon (*iconCb)(int) = nullptr,
                        int (*status)(int) = nullptr) {
  mit.liste(anzahl, wahl, name, wert, status);
  const Farben &f = farbe();
  const Schrift &s = schrift();
  const Raster r = raster(anzahl, wahl);
  for (int i = 0; i < r.sichtbar && r.erste + i < anzahl; i++) {
    const int idx = r.erste + i, y = r.y(i), grund = y + (r.th + s.gross) / 2;
    const bool akt = idx == wahl;
    const String v = wert ? wert(idx) : String();
    // Statusfeld so breit wie noetig, damit "Deutsch" ganz hineinpasst.
    const int statusB = v.length() ? constrain(textBreite(bild, s, v.c_str()) + 10, 62, schriftWahl ? 104 : 90) : 0;
    const int labelB = v.length() ? r.w - statusB - 4 : r.w;
    const int tx = zeileAbgesetzt(r.x, y, labelB, r.th, akt, iconCb ? iconCb(idx) : einIcon);
    laufText(0, s, name(idx), tx, r.x + labelB - tx - 5, grund, akt ? f.wahlText : f.text, akt);
    if (v.length())
      statusFeld(v.c_str(), r.x + labelB + 4, y, statusB, r.th,
                 status ? status(idx) : (v == "An" || v == "On") ? 1 : (v == "Aus" || v == "Off") ? 0 : -1, akt);
  }
  rollbalken(r, anzahl);
}

// --- Symbol je Listenzeile (siehe ui/menus_vorschau.html) ------------
static Icon flipIcon(int i)      { return flip.eintraege[i].ordner ? IC_FOLDER : IC_FILE; }
static Icon sdIcon(int i)        { return sd.liste[i].ordner ? IC_FOLDER : IC_FILE; }
static Icon menueListIcon(int i) { return (Icon)iconFuer(MENUE[i].ziel); }
static Icon irHauptIcon(int i)   { static const Icon I[] = { IC_IR, IC_TV, IC_TV, IC_IR, IC_IR, IC_SD }; return I[i]; }
static Icon btMenuIcon(int i)    { static const Icon I[] = { IC_SEARCH, IC_RADAR, IC_BT, IC_NOTIZ, IC_RADAR, IC_SEARCH, IC_BT }; return I[i]; }
static Icon netzMenuIcon(int i)  { static const Icon I[] = { IC_NODES, IC_RADAR }; return I[i]; }
static Icon funkMenuIcon(int i)  { static const Icon I[] = { IC_SUBGHZ, IC_RADAR, IC_SUBGHZ, IC_SD }; return I[i]; }
static Icon wlanMenuIcon(int i)  { static const Icon I[] = { IC_SEARCH, IC_WLAN, IC_RADAR, IC_NODES, IC_RADAR }; return I[i]; }
static Icon sdMenuIcon(int i)    { static const Icon I[] = { IC_FOLDER, IC_WLAN, IC_SD }; return I[i]; }
static Icon gpsMenuIcon(int i)   { static const Icon I[] = { IC_GPS, IC_SAT, IC_KOMPASS, IC_BUDDY }; return I[i]; }
static Icon einstIcon(int i)     { static const Icon I[] = { IC_BULB, IC_NOTIZ, IC_EINST, IC_EINST, IC_SPEAKER, IC_BUDDY, IC_AKKU, IC_NODES, IC_EINST, IC_LORA, IC_NOTIZ, IC_WLAN }; return I[i]; }
// Gelb (An) / grau (Aus) / neutral je Einstellung - unabhaengig vom angezeigten Text.
static int einstStatus(int i) {
  switch (i) {
    case 4: return ton.staerke == 0 ? 0 : 1;   // Ton: Aus=grau, Leise/Laut=gelb
    case 5: return kruemelTon ? 1 : 0;          // Krümeltöne
    case 7: return punkteAn ? 1 : 0;            // Punkte/Dots
    case 11: return neuVAn ? 1 : 0;             // Update-Info
    default: return -1;                         // Licht, Schrift, Farben, Menü-Stil, Akku, System, LoRa, Sprache: neutral
  }
}
static Icon audioMenuIcon(int i) { static const Icon I[] = { IC_RADAR, IC_NOTIZ, IC_NODES, IC_SEARCH, IC_SPEAKER, IC_MIC }; return I[i]; }

// Zeigt die letzten Zeilen des getippten Textes, selbst umgebrochen.
static void textFeld(const String &inhalt) {
  const Schrift &s = schrift();
  const int sichtbar = schriftWahl ? 2 : 3;
  const int zeile = (H - KOPF - FUSS) / sichtbar;
  String z[3];
  int n = 0;                           // aktuelle Zeile im Ringpuffer
  const String voll = inhalt + "_";
  for (size_t i = 0; i < voll.length();) {
    const size_t l = ((uint8_t)voll[i] == 0xC3 && i + 1 < voll.length()) ? 2 : 1;   // Umlaute bleiben ganz
    const String ch = voll.substring(i, i + l);
    i += l;
    if (ch == "\n") { z[++n % sichtbar] = ""; continue; }
    const String neu = z[n % sichtbar] + ch;
    if (textBreite(bild, s, neu.c_str()) > W - 16) { n++; z[n % sichtbar] = ch; }
    else z[n % sichtbar] = neu;
  }
  const int erste = max(0, n - sichtbar + 1);
  for (int i = erste; i <= n; i++) {
    const int grund = KOPF + (i - erste) * zeile + (zeile + s.gross) / 2;
    textLinks(bild, s, z[i % sichtbar].c_str(), 8, grund, farbe().text);
  }
}

static void tastenSeite() {
  rahmen(T("Tastatur", "Keyboard"), "", T("Fn+ESC zurück", "Fn+ESC back"));
  textFeld(eingabe);
}

static void notizSeite() {
  rahmen(T("Notiz", "Note"), "", notizMeldung.length() ? notizMeldung.c_str() : T("Fn+S speichern   Fn+ESC zurück", "Fn+S save   Fn+ESC back"));
  textFeld(notizText);
}

static const char *irHaupt(int i)  {
  static const char *H[] = { "Fernbedienung", "Fernseher", "Alle TV aus", "Lernen", "Störer", "SD: .ir abspielen" };
  static const char *E[] = { "Remote", "TV", "All TVs off", "Learn", "Jammer", "SD: play .ir" };
  return sprache ? E[i] : H[i];
}
static const int IR_HAUPT_N = 6;
static const char *irMarke(int i)  { return IR_MARKEN[i].name; }
static const char *irBefehl(int i) { static const char *E[] = { "On / Off", "Vol +", "Vol -", "Mute" }; return sprache ? E[i] : IR_BEFEHL[i]; }
static const char *fernListeName(int i);
static Icon fernListeIcon(int i);
static void zeichnen();
static void irFileSeite() {
  const uint16_t f = farbe().text;
  char pos[12] = "";
  if (irFile == IRF_FLISTE) {
    if (!flip.eintraege.empty()) snprintf(pos, sizeof pos, "%d", (int)flip.eintraege.size());
    rahmen(T("Fernbedienung", "Remote"), pos, flip.meldung.length() ? flip.meldung.c_str() : T("Enter öffnen   ESC zurück", "Enter open   ESC back"));
    if (sd.da) liste(flip.eintraege.size() + 1, irFileWahl, fernListeName, nullptr, IC_NONE, fernListeIcon);
    else textLinks(bild, SCHRIFT_MITTEL, T("Keine SD-Karte", "No SD card"), 8, 62, f);
    return;
  }
  if (irFile == IRF_DATEI) {
    if (!flip.eintraege.empty()) snprintf(pos, sizeof pos, "%d/%d", irFileWahl + 1, (int)flip.eintraege.size());
    rahmen("IR: /ir", pos, flip.meldung.length() ? flip.meldung.c_str() : T("Enter öffnen  ESC hoch", "Enter open  ESC up"));
    if (!flip.eintraege.empty()) liste(flip.eintraege.size(), irFileWahl, flipEintragName, nullptr, IC_NONE, flipIcon);
    else textLinks(bild, SCHRIFT_MITTEL, T("Leer (.ir in /ir)", "Empty (.ir in /ir)"), 8, 62, f);
  } else {   // IRF_KNOPF
    if (!flip.irKnopf.empty()) snprintf(pos, sizeof pos, "%d/%d", irFileWahl + 1, (int)flip.irKnopf.size());
    rahmen(T("IR senden", "IR send"), pos, flip.meldung.length() ? flip.meldung.c_str() : T("Enter senden  Tab Fernbed.", "Enter send  Tab remote"));
    if (!flip.irKnopf.empty()) liste(flip.irKnopf.size(), irFileWahl, irKnopfName, nullptr, IC_IR);
    else textLinks(bild, SCHRIFT_MITTEL, T("Keine Tasten", "No buttons"), 8, 62, f);
  }
}

// ---------------------------------------------------------------------
//  Fernbedienung: eine .ir-Datei (Flipper-Format) als kleine Fernbedienung.
//  Tasten werden ueber ihren Namen zugeordnet (Flipper-Standardnamen wie
//  "Power", "Vol_up", "Ch_next" ...), so passen auch fertige Dateien aus
//  Flipper-Sammlungen. Eigene Fernbedienungen liegen in /ir/Fernbedienung.
// ---------------------------------------------------------------------
static const char *const IR_FERN_ORDNER = "/ir/Fernbedienung";
enum FernKnopf : uint8_t { FK_POWER, FK_STUMM, FK_QUELLE, FK_HOCH, FK_RUNTER, FK_LINKS, FK_RECHTS, FK_OK,
                           FK_ZURUECK, FK_MENUE, FK_PLAY, FK_STOP, FK_LAUT, FK_LEISE, FK_KPLUS, FK_KMINUS,
                           FK_D0, FK_D9 = FK_D0 + 9, FK_N };
// Name beim Lernen (Flipper-Standard) + weitere Namen, die beim Laden erkannt werden
// (klein, nur Buchstaben/Ziffern; "+" wird zu "up", "-" am Ende zu "dn").
struct FernInfo { const char *name; const char *anzeige; const char *andere; };
static const FernInfo FERN_INFO[FK_D0] = {
  { "Power",   "Power",  "power pwr onoff standby powertoggle an aus ein" },
  { "Mute",    "Stumm",  "mute stumm" },
  { "Source",  "Quelle", "source input quelle av tvav eingang" },
  { "Up",      "",       "up hoch" },
  { "Down",    "",       "down runter" },
  { "Left",    "",       "left links" },
  { "Right",   "",       "right rechts" },
  { "Ok",      "OK",     "ok enter select center" },
  { "Back",    "",       "back return exit zurueck" },
  { "Menu",    "",       "menu home settings" },
  { "Play",    "",       "play playpause pause" },
  { "Stop",    "",       "stop" },
  { "Vol_up",  "+",      "volup volumeup volplus" },
  { "Vol_dn",  "-",      "voldn voldown volumedown volminus" },
  { "Ch_next", "+",      "chnext chup channelup chplus progup pup" },
  { "Ch_prev", "-",      "chprev chdn chdown channeldown chminus progdn pdn" },
};
static int8_t   fernIdx[FK_N];           // Index in flip.irKnopf, -1 = nicht belegt
static bool     fernLernen = false;
static int      fernBlink = -1;          // zuletzt gedrueckte Taste (kurz gelb)
static uint32_t fernBlinkAb = 0, fernMeldAb = 0;
static IrFile   fernVon = IRF_FLISTE;    // wohin ESC zurueckfuehrt
static String   fernNeuName;

static String fernNorm(String n) {
  n.toLowerCase();
  n.replace("+", "up");
  if (n.endsWith("-")) n = n.substring(0, n.length() - 1) + "dn";
  String o;
  for (size_t i = 0; i < n.length(); i++) if (isalnum((unsigned char)n[i])) o += n[i];
  return o;
}
static bool fernPasst(int k, const String &norm) {
  if (k >= FK_D0) return norm == String(k - FK_D0);
  if (norm == fernNorm(FERN_INFO[k].name)) return true;
  const char *a = FERN_INFO[k].andere;
  while (*a) {
    const char *e = strchr(a, ' '); const size_t l = e ? (size_t)(e - a) : strlen(a);
    if (norm.length() == l && !strncmp(norm.c_str(), a, l)) return true;
    a += l; while (*a == ' ') a++;
  }
  return false;
}
static void fernZuordnen() {
  for (int k = 0; k < FK_N; k++) fernIdx[k] = -1;
  for (int i = 0; i < (int)flip.irKnopf.size() && i < 127; i++) {
    const String n = fernNorm(flip.irKnopf[i]);
    for (int k = 0; k < FK_N; k++) if (fernIdx[k] < 0 && fernPasst(k, n)) { fernIdx[k] = i; break; }
  }
}
static void fernOeffnen(const String &pfad, IrFile von, bool lernen) {
  sd.oeffnen();
  flip.irOeffnen(pfad);                  // leere Datei ist ok: dann ist nichts belegt
  flip.irPfad = pfad;
  fernZuordnen();
  fernVon = von; fernLernen = lernen; fernBlink = -1;
  flip.meldung = ""; irFile = IRF_FERN;
}
static void fernMeldung(const String &m) { flip.meldung = m; fernMeldAb = millis(); }

// Liste der eigenen Fernbedienungen: Eintrag 0 = "+ Neue", dann die Dateien.
static const char *fernListeName(int i) {
  static String s;
  if (i == 0) return T("+ Neue", "+ New");
  s = flip.eintraege[i - 1].name;
  if (s.endsWith(".ir")) s.remove(s.length() - 3);
  return s.c_str();
}
static Icon fernListeIcon(int i) { return i == 0 ? IC_NOTIZ : IC_IR; }
static void fernListeStart() {
  sd.oeffnen();
  if (sd.da && !SD.exists(IR_FERN_ORDNER)) { SD.mkdir("/ir"); SD.mkdir(IR_FERN_ORDNER); }
  flip.meldung = sd.da ? "" : T("Keine SD-Karte", "No SD card");
  if (sd.da) flip.browserStart(IR_FERN_ORDNER, ".ir");
  irFile = IRF_FLISTE; irFileWahl = 0;
}

// Eine Taste der Fernbedienung zeichnen. Belegt = gelber Rand, frei = grau,
// gerade gedrueckt = gelb gefuellt (wie "gewaehlt" in der UI-Spec).
static void fernKachel(int k, int x, int y, int w, int h) {
  const Farben &F = farbe();
  const bool belegt = fernIdx[k] >= 0, an = (k == fernBlink);
  const uint16_t c     = an ? F.wahlText : belegt ? F.text : F.info;
  stil::kachel(x, y, w, h, 6, an ? stil::GEWAEHLT : belegt ? stil::EIN : stil::AUS);
  const int cx = x + w / 2, cy = y + h / 2;
  switch (k) {
    case FK_HOCH:    bild.fillTriangle(cx, cy - 6, cx - 7, cy + 5, cx + 7, cy + 5, c); break;
    case FK_RUNTER:  bild.fillTriangle(cx, cy + 6, cx - 7, cy - 5, cx + 7, cy - 5, c); break;
    case FK_LINKS:   bild.fillTriangle(cx - 6, cy, cx + 5, cy - 7, cx + 5, cy + 7, c); break;
    case FK_RECHTS:  bild.fillTriangle(cx + 6, cy, cx - 5, cy - 7, cx - 5, cy + 7, c); break;
    case FK_PLAY:    bild.fillTriangle(cx - 4, cy - 6, cx - 4, cy + 6, cx + 6, cy, c); break;
    case FK_STOP:    bild.fillRect(cx - 5, cy - 5, 11, 11, c); break;
    case FK_MENUE:   for (int i = -1; i <= 1; i++) bild.fillRect(cx - 6, cy + i * 5 - 1, 13, 2, c); break;
    case FK_ZURUECK:                     // Pfeil zurueck (Haken nach links)
      bild.fillTriangle(cx - 8, cy - 2, cx - 2, cy - 7, cx - 2, cy + 3, c);
      bild.fillRect(cx - 2, cy - 3, 7, 3, c); bild.fillRect(cx + 3, cy - 3, 3, 9, c);
      break;
    default: {
      const char *t = FERN_INFO[k].anzeige;
      const Schrift &sc = (k >= FK_LAUT) ? SCHRIFT_GROSS : SCHRIFT_KLEIN;
      textLinks(bild, sc, t, cx - textBreite(bild, sc, t) / 2, cy + sc.gross / 2, c);
    }
  }
}

static void fernSeite() {
  const Farben &F = farbe();
  if (fernBlink >= 0 && millis() - fernBlinkAb > 300) fernBlink = -1;
  static const char *const HILFE_D[] = { "P Power  M Stumm  Q Quelle", "= Lauter  - Leiser  [ ] Kanal",
                                         "Leer Play  S Stop  H Menü", "Del Zurück  0-9  Tab lernen" };
  static const char *const HILFE_E[] = { "P power  M mute  Q source", "= vol up  - vol down  [ ] channel",
                                         "Space play  S stop  H menu", "Del back  0-9  Tab learn" };
  const char *const *HILFE = sprache ? HILFE_E : HILFE_D;
  const bool melden = flip.meldung.length() && millis() - fernMeldAb < 2500;
  const char *hilfe = melden ? flip.meldung.c_str()
                    : fernLernen ? T("Taste drücken   Tab fertig", "Press key   Tab done") : HILFE[(millis() / 3000) % 4];
  String titel = flip.irPfad.substring(flip.irPfad.lastIndexOf('/') + 1);
  if (titel.endsWith(".ir")) titel.remove(titel.length() - 3);
  rahmen(titel.c_str(), fernLernen ? T("Lernen", "Learn") : "", hilfe);
  const int y1 = 29, y2 = 59, y3 = 89, hh = 26;
  fernKachel(FK_POWER,  4, y1, 70, hh);                  // links
  fernKachel(FK_STUMM,  4, y2, 70, hh);
  fernKachel(FK_QUELLE, 4, y3, 70, hh);
  const int c1 = 80, c2 = 107, c3 = 134, cw = 26;        // Steuerkreuz + Ecken
  fernKachel(FK_ZURUECK, c1, y1, cw, hh); fernKachel(FK_HOCH,  c2, y1, cw, hh); fernKachel(FK_MENUE,  c3, y1, cw, hh);
  fernKachel(FK_LINKS,   c1, y2, cw, hh); fernKachel(FK_OK,    c2, y2, cw, hh); fernKachel(FK_RECHTS, c3, y2, cw, hh);
  fernKachel(FK_PLAY,    c1, y3, cw, hh); fernKachel(FK_RUNTER, c2, y3, cw, hh); fernKachel(FK_STOP,  c3, y3, cw, hh);
  fernKachel(FK_LAUT,  166, y1, 34, hh); fernKachel(FK_KPLUS,  202, y1, 34, hh);   // rechts
  fernKachel(FK_LEISE, 166, y3, 34, hh); fernKachel(FK_KMINUS, 202, y3, 34, hh);
  textLinks(bild, SCHRIFT_KLEIN, "Vol", 183 - textBreite(bild, SCHRIFT_KLEIN, "Vol") / 2, y2 + 18, F.info);
  textLinks(bild, SCHRIFT_KLEIN, T("Kan", "Ch"), 219 - textBreite(bild, SCHRIFT_KLEIN, T("Kan", "Ch")) / 2, y2 + 18, F.info);
}

static void fernNeuSeite() {
  const Farben &F = farbe();
  rahmen(T("Neue Fernbedienung", "New remote"), "", flip.meldung.length() ? flip.meldung.c_str() : T("Enter anlegen   ESC zurück", "Enter create   ESC back"));
  textLinks(bild, SCHRIFT_KLEIN, T("Name, z.B. Fernseher:", "Name, e.g. TV or projector:"), 8, 46, F.info);
  stil::feld(6, 56, W - 12, 30);
  String t = fernNeuName + ((millis() / 500) % 2 ? "_" : "");
  textLinks(bild, SCHRIFT_MITTEL, passtEin(SCHRIFT_MITTEL, t.c_str(), W - 28).c_str(), 14, 77, F.text);
}

// Taste -> Fernbedienungsknopf (oder -1).
static int fernTasteZuKnopf(const Taste &t) {
  if (t.art == TA_ENTER) return FK_OK;
  if (t.art == TA_RUECK) return FK_ZURUECK;
  if (t.art == TA_LEER)  return FK_PLAY;
  if (t.art != TA_ZEICHEN) return -1;
  switch (t.grund) {
    case ';': return FK_HOCH;   case '.': return FK_RUNTER;
    case ',': return FK_LINKS;  case '/': return FK_RECHTS;
    case 'p': return FK_POWER;  case 'm': return FK_STUMM;  case 'q': return FK_QUELLE;
    case 's': return FK_STOP;   case 'h': return FK_MENUE;
    case '=': return FK_LAUT;   case '-': return FK_LEISE;
    case ']': return FK_KPLUS;  case '[': return FK_KMINUS;
  }
  if (t.grund >= '0' && t.grund <= '9') return FK_D0 + (t.grund - '0');
  return -1;
}

static void fernTippen(const Taste &t) {
  if (t.art == TA_ZEICHEN && t.grund == '`') {           // ESC: zurueck
    fernLernen = false; flip.meldung = "";
    if (fernVon == IRF_KNOPF) { flip.irOeffnen(flip.irPfad); irFile = IRF_KNOPF; irFileWahl = 0; }
    else fernListeStart();
    return;
  }
  if (t.art == TA_TAB) { fernLernen = !fernLernen; flip.meldung = ""; return; }
  const int k = fernTasteZuKnopf(t);
  if (k < 0) return;
  fernBlink = k; fernBlinkAb = millis();
  static const char *const DEUTSCH[FK_D0] = { "Power", "Stumm", "Quelle", "Hoch", "Runter", "Links", "Rechts",
    "OK", "Zurück", "Menü", "Play", "Stop", "Lauter", "Leiser", "Kanal +", "Kanal -" };
  static const char *const ENGLISCH[FK_D0] = { "Power", "Mute", "Source", "Up", "Down", "Left", "Right",
    "OK", "Back", "Menu", "Play", "Stop", "Vol +", "Vol -", "Ch +", "Ch -" };
  const String name = k >= FK_D0 ? String(k - FK_D0) : String(FERN_INFO[k].name);   // Name in der Datei
  const String zeig = k >= FK_D0 ? T("Taste ", "Key ") + name : String(sprache ? ENGLISCH[k] : DEUTSCH[k]);             // Name auf dem Display
  if (fernLernen) {
    flip.meldung = zeig + T(": Fernbed. ranhalten", ": hold remote close"); fernMeldAb = millis();
    zeichnen();
    if (groveBelegt) { fernMeldung(T("Am Grove steckt das Display", "Grove is used by display")); return; }
    if (!ir.lernen()) { fernMeldung(T("Nichts empfangen", "Nothing received")); return; }
    std::vector<String> weg;                              // alte Belegung dieser Taste ersetzen
    for (const String &n : flip.irKnopf) if (fernPasst(k, fernNorm(n))) weg.push_back(n);
    sd.oeffnen();
    const bool ok = sd.da && flip.irKnopfSpeichern(flip.irPfad, name, weg, ir.dateiBlock());
    flip.irOeffnen(flip.irPfad); fernZuordnen();
    if (ok) buddy.finden(7);
    fernMeldung(ok ? zeig + T(" gelernt (", " learned (") + (ir.erkanntProto.length() ? ir.erkanntProto : String(T("roh", "raw"))) + ")" : String(T("SD-Karte prüfen", "Check SD card")));
    return;
  }
  if (fernIdx[k] < 0) { fernMeldung(zeig + T(" frei - Tab lernt", " empty - Tab learns")); return; }
  irFileSend = fernIdx[k];
  fernMeldung(T("Sende ", "Sending ") + zeig);
}

static void fernNeuTippen(const Taste &t) {
  flip.meldung = "";
  if (t.art == TA_ZEICHEN && t.grund == '`' && !shiftAn) { fernListeStart(); return; }
  if (t.art == TA_RUECK) { if (fernNeuName.length()) fernNeuName.remove(fernNeuName.length() - 1); return; }
  if (t.art == TA_LEER && fernNeuName.length() && fernNeuName.length() < 24) { fernNeuName += ' '; return; }
  if (t.art == TA_ZEICHEN && fernNeuName.length() < 24) {
    const char c = shiftAn ? t.shift : t.grund;
    if (isalnum((unsigned char)c) || c == '-' || c == '_') fernNeuName += c;
    return;
  }
  if (t.art == TA_ENTER) {
    String n = fernNeuName; n.trim();
    if (!n.length()) { flip.meldung = T("Bitte einen Namen", "Please enter a name"); return; }
    sd.oeffnen();
    if (!sd.da) { flip.meldung = T("Keine SD-Karte", "No SD card"); return; }
    if (!SD.exists(IR_FERN_ORDNER)) { SD.mkdir("/ir"); SD.mkdir(IR_FERN_ORDNER); }
    const String pfad = String(IR_FERN_ORDNER) + "/" + n + ".ir";
    if (SD.exists(pfad)) { flip.meldung = T("Name gibt es schon", "Name already exists"); return; }
    File f = SD.open(pfad, FILE_WRITE);
    if (!f) { flip.meldung = T("SD-Karte prüfen", "Check SD card"); return; }
    f.print("Filetype: IR signals file\nVersion: 1\n");
    f.close();
    fernOeffnen(pfad, IRF_FLISTE, true);                // gleich im Lernmodus starten
  }
}

static void irSeite() {
  const uint16_t f = farbe().text, inf = farbe().info;
  if (irFile == IRF_FERN) { fernSeite(); return; }
  if (irFile == IRF_NEU)  { fernNeuSeite(); return; }
  if (irFile != IRF_AUS) { irFileSeite(); return; }
  switch (ir.modus) {
    case Infrarot::HAUPT:
      rahmen(T("Infrarot", "Infrared"), "", T("; . wählen   Enter   ESC zurück", "; . select   Enter   ESC back"));
      liste(IR_HAUPT_N, ir.haupt, irHaupt, nullptr, IC_NONE, irHauptIcon);
      break;
    case Infrarot::FERNSEHER:
      if (ir.markeOffen) {
        rahmen(IR_MARKEN[ir.marke].name, "", ir.meldung.length() ? ir.meldung.c_str() : T("Enter senden   ESC zurück", "Enter send   ESC back"));
        liste(IR_BEFEHLE, ir.befehl, irBefehl, nullptr, IC_TV);
      } else {
        rahmen(T("Fernseher", "TV"), "", T("Marke wählen   Enter   ESC zurück", "Pick brand   Enter   ESC back"));
        liste(IR_MARKEN_N, ir.marke, irMarke, nullptr, IC_TV);
      }
      break;
    case Infrarot::LERNEN:
      rahmen(T("IR lernen", "IR learn"), "", ir.meldung.length() ? ir.meldung.c_str() : T("Enter aufnehmen   ESC zurück", "Enter record   ESC back"));
      if (ir.lernBereit) {
        textLinks(bild, SCHRIFT_KLEIN, T("Erkannt:", "Detected:"), 8, 44, inf);
        textLinks(bild, SCHRIFT_MITTEL, passtEin(SCHRIFT_MITTEL, ir.erkanntText().c_str(), W - 16).c_str(), 8, 64, f);
        textLinks(bild, SCHRIFT_MITTEL, T("T senden   S auf SD", "T send   S to SD"), 8, 94, f);
      } else {
        textLinks(bild, SCHRIFT_KLEIN, T("IR-Unit an Grove nötig.", "Needs IR unit on Grove."), 8, 48, inf);
        textLinks(bild, SCHRIFT_KLEIN, T("Enter drücken, dann die", "Press Enter, then point"), 8, 70, f);
        textLinks(bild, SCHRIFT_KLEIN, T("Fernbedienung auf das Gerät halten.", "the remote at the device."), 8, 86, f);
      }
      break;
    case Infrarot::STOEREN:
      rahmen(T("Störer", "Jammer"), "", ir.stoert ? T("Stört ...   ESC Stop", "Jamming ...   ESC stop") : T("Enter stören   ESC zurück", "Enter jam   ESC back"));
      textLinks(bild, SCHRIFT_MITTEL, ir.stoert ? T("Sender läuft", "Transmitting") : T("Stört IR-Fernbedienungen", "Jams IR remotes"), 8, 60, ir.stoert ? stil::farbton(stil::ROT) : f);
      textLinks(bild, SCHRIFT_KLEIN, T("Nur für eigene Geräte.", "Own devices only."), 8, 92, inf);
      break;
    case Infrarot::BGONE: {
      char pos[12] = "";
      if (ir.bgoneLaeuft || ir.bgoneFertig())
        snprintf(pos, sizeof pos, "%d/%d", ir.bgoneIdx, IR_POWER_N);
      rahmen(T("Alle TV aus", "All TVs off"), pos,
             ir.bgoneLaeuft ? T("Sende ...   ESC Stop", "Sending ...   ESC stop")
             : ir.bgoneFertig() ? T("Fertig   ESC zurück", "Done   ESC back") : T("Enter sendet   ESC zurück", "Enter sends   ESC back"));
      if (ir.bgoneLaeuft) {
        textLinks(bild, SCHRIFT_MITTEL, T("Sende Power-Codes", "Sending power codes"), 8, 56, stil::farbton(stil::ROT));
        stil::balken(8, 69, W - 16, 13, ir.bgoneIdx * 1000 / IR_POWER_N);
      } else if (ir.bgoneFertig()) {
        textLinks(bild, SCHRIFT_MITTEL, T("Alle Codes gesendet", "All codes sent"), 8, 60, f);
      } else {
        textLinks(bild, SCHRIFT_MITTEL, T("Schaltet viele TVs aus", "Turns off many TVs"), 8, 56, f);
        textLinks(bild, SCHRIFT_KLEIN, T("Enter: Power-Codes reihum senden.", "Enter: send power codes in turn."), 8, 82, inf);
        textLinks(bild, SCHRIFT_KLEIN, T("Nur für eigene Geräte.", "Own devices only."), 8, 98, inf);
      }
      break; }
  }
}

// =====================================================================
//  Krümels Schatzkammer (Geheimraum ab Level 4, Tab im Trophaeenraum):
//  Tagebuch, Gurkenfangen, Fundstuecke. Daten liegen in buddy.h.
// =====================================================================
enum Kammer : uint8_t { K_AUS, K_MENUE, K_TAGEBUCH, K_FUNDE, K_SPIEL };
static Kammer kammer = K_AUS;
static int kammerWahl = 0, tageOben = 0, fundWahl = 0;
static const char *kammerMeld = nullptr;
static uint32_t kammerMeldAb = 0, tageAb = 0;   // tageAb: Beginn des Lauftexts im Tagebuch

// --- Gurkenfangen: Krümel faengt fallende Gurken, Steine meiden ---
struct Fall { int16_t x; float y; uint8_t art; bool an; };   // art: 0 Gurke, 1 Moehre, 2 Stein
static Fall fall[4];
static int spielX = 120, spielPunkte = 0, spielLeben = 3;
static int spielRicht = 0, spielBlick = 1;               // Dauerlauf: -1 links, 1 rechts, 0 steht
static float spielTempo = 1.0f;
static bool spielVorbei = false;
static uint32_t spielAb = 0, spielNeuAb = 0;
static void spielStart() {
  for (Fall &f : fall) f.an = false;
  spielX = W / 2; spielRicht = 0; spielBlick = 1; spielPunkte = 0; spielLeben = 3; spielTempo = 1.0f; spielVorbei = false;
  spielAb = spielNeuAb = millis();
}
static void spielTakt() {
  if (kammer != K_SPIEL || spielVorbei || millis() - spielAb < 30) return;
  spielAb = millis();
  if (spielRicht) {                                      // Dauerlauf, am Rand stehen bleiben
    spielX += spielRicht * 3;
    if (spielX <= 32)     { spielX = 32;     spielRicht = 0; }
    if (spielX >= W - 32) { spielX = W - 32; spielRicht = 0; }
  }
  const uint32_t abstand = (uint32_t)max(450.0f, 1100.0f / spielTempo);
  if (millis() - spielNeuAb >= abstand) {                // neues Teil oben
    spielNeuAb = millis();
    for (Fall &f : fall) if (!f.an) {
      const int r = random(100);
      f = { (int16_t)random(16, W - 16), (float)(KOPF + 4), (uint8_t)(r < 70 ? 0 : r < 82 ? 1 : 2), true };
      break;
    }
  }
  for (Fall &f : fall) {
    if (!f.an) continue;
    f.y += 1.6f * spielTempo;
    if (f.y >= 100 && f.y <= 118 && abs(f.x - spielX) < 24) {   // gefangen
      f.an = false;
      if (f.art == 2) { spielLeben--; ton.spielen(TON_PIEP); }
      else { spielPunkte += f.art == 1 ? 2 : 1; spielTempo = 1.0f + spielPunkte * 0.04f; }
    } else if (f.y > H - 6) {                            // unten raus
      f.an = false;
      if (f.art != 2) spielLeben--;                      // Gurke verpasst
    }
  }
  if (spielLeben <= 0) {
    spielVorbei = true;
    const bool rekord = spielPunkte > buddy.rekord;
    buddy.spielEnde(spielPunkte);
    if (rekord && spielPunkte) ton.spielen(TON_FREUDE);
  }
}
// Der echte Kruemel-Sprite auf halbe Groesse: je 2x2 Pixel werden zu einem
// gemittelt (nur aus sichtbaren Pixeln), das bleibt weicher als jedes zweite
// Pixel wegzulassen. Zeichnet direkt ins 8-Bit-Bild (RGB332).
static void kruemelKlein(uint8_t an, uint8_t nr, int cx, int unten, bool spiegel) {
  const KruemelAnim &a = KRUEMEL_ANIM[an];
  const uint8_t *d = KRUEMEL_DATEN + KRUEMEL_START[a.erstes + nr];
  static uint16_t pix[2][170];
  static bool da[2][170];
  const int kw = a.w / 2, kh = a.h / 2, x0 = cx - kw / 2, y0 = unten - kh;
  uint8_t *ziel = (uint8_t *)bild.getBuffer();
  for (int y = 0; y < kh * 2; y++) {
    uint16_t *p = pix[y & 1]; bool *o = da[y & 1];
    memset(o, 0, sizeof da[0]);
    int x = 0;
    for (int n = *d++; n > 0; n--) {                     // eine Zeile auspacken
      x += d[0]; const int l = d[1]; d += 2;
      for (int i = 0; i < l && x + i < 170; i++) { p[x + i] = (uint16_t)(d[i * 2] << 8) | d[i * 2 + 1]; o[x + i] = true; }
      d += l * 2; x += l;
    }
    if (!(y & 1)) continue;
    const int zy = y0 + y / 2;
    if (zy < 0 || zy >= H) continue;
    for (int k = 0; k < kw; k++) {
      int r = 0, g = 0, b = 0, n = 0;
      for (int q = 0; q < 4; q++) {
        const int z = q >> 1, sp = 2 * k + (q & 1);
        if (!da[z][sp]) continue;
        const uint16_t v = pix[z][sp];
        r += v >> 11; g += (v >> 5) & 63; b += v & 31; n++;
      }
      if (n < 2) continue;                               // Rand: nur wenn ueberwiegend Kruemel
      r /= n; g /= n; b /= n;
      const int px = spiegel ? x0 + kw - 1 - k : x0 + k;
      if (px < 0 || px >= W) continue;
      ziel[zy * W + px] = (uint8_t)(((r >> 2) << 5) | ((g >> 3) << 2) | (b >> 3));
    }
  }
}
static void spielSeite() {
  const Farben &F = farbe();
  char pkt[24]; snprintf(pkt, sizeof pkt, T("Punkte %d", "Points %d"), spielPunkte);
  bild.fillScreen(bild.color565(78, 156, 64));             // Wiese
  for (int i = 0; i < 24; i++) {                           // Grasbueschel (feste Stellen)
    const int gx = (i * 53) % 232 + 4, gy = 34 + (i * 37) % 88;
    const uint16_t g = bild.color565(52, 120, 46);
    bild.drawLine(gx, gy, gx - 2, gy - 5, g); bild.drawLine(gx, gy, gx, gy - 6, g); bild.drawLine(gx, gy, gx + 2, gy - 5, g);
  }
  bild.fillRect(0, 0, W, KOPF, bild.color565(44, 40, 56));
  textLinks(bild, SCHRIFT_MITTEL, T("Gurkenfangen", "Cucumber catch"), 8, 19, 0xFFFF);
  textRechts(bild, SCHRIFT_MITTEL, pkt, W - 8, 19, bild.color565(250, 204, 21));
  textLinks(bild, SCHRIFT_KLEIN, spielVorbei ? T("Enter nochmal   ESC zurück", "Enter again   ESC back") : T(", / laufen   ESC Ende", ", / run   ESC end"), 8, H - 4, bild.color565(20, 60, 20));
  for (int i = 0; i < 3; i++)                            // Leben als Herzchen oben links im Spielfeld
    if (i < spielLeben) { bild.fillCircle(10 + i * 14, KOPF + 6, 3, 0xF800); bild.fillCircle(15 + i * 14, KOPF + 6, 3, 0xF800);
                          bild.fillTriangle(7 + i * 14, KOPF + 7, 18 + i * 14, KOPF + 7, 12 + i * 14, KOPF + 13, 0xF800); }
  for (const Fall &f : fall) {
    if (!f.an) continue;
    const int y = (int)f.y;
    if (f.art == 0) Buddy::fundZeichnen(bild, 0, f.x, y);
    else if (f.art == 1) Buddy::fundZeichnen(bild, 2, f.x, y);
    else { bild.fillEllipse(f.x, y, 9, 7, bild.color565(130, 134, 142)); bild.fillEllipse(f.x - 2, y - 2, 3, 2, bild.color565(170, 174, 182)); }
  }
  {                                                        // laufend oder stehend, Blick in Laufrichtung
    const uint8_t an = spielRicht && !spielVorbei ? KA_LAUFEN : KA_IDLE;
    const KruemelAnim &a = KRUEMEL_ANIM[an];
    kruemelKlein(an, (millis() / a.ms) % a.bilder, spielX, H - 5, spielBlick < 0);
  }
  if (spielVorbei) {
    bild.fillRoundRect(30, 46, W - 60, 46, 6, F.kopf);
    bild.drawRoundRect(30, 46, W - 60, 46, 6, F.wahl);
    char t[32]; snprintf(t, sizeof t, T("%d Gurken!", "%d cucumbers!"), spielPunkte);
    textLinks(bild, SCHRIFT_GROSS, t, (W - textBreite(bild, SCHRIFT_GROSS, t)) / 2, 72, F.text);
    snprintf(t, sizeof t, T("Rekord %d", "Record %d"), buddy.rekord);
    textLinks(bild, SCHRIFT_KLEIN, t, (W - textBreite(bild, SCHRIFT_KLEIN, t)) / 2, 86, F.info);
  }
}

// Tagebuch und Fundstuecke zeichnet der Buddy selbst in vollen Farben.
static void kammerSeite() {
  if (kammer == K_TAGEBUCH) {
    if (buddy.tagebuchZeichnen(tageOben, tageAb)) titelLaeuft = true;
  } else if (kammer == K_FUNDE) {
    const bool da = buddy.gefunden(fundWahl);
    const String tipp = String(T("Tipp: ", "Hint: ")) + FUND_TIPP[fundWahl];
    const bool meld = kammerMeld && millis() - kammerMeldAb < 2500;
    buddy.fundeZeichnen(fundWahl, meld ? kammerMeld : !da ? tipp.c_str()
                        : Buddy::essbar(fundWahl) ? T("Enter = Leckerli   ESC zurück", "Enter = treat   ESC back")
                                                  : T("Pfeile wählen   ESC zurück", "Arrows select   ESC back"));
  }
}

static void kammerTippen(const Taste &t) {
  const char z = (t.art == TA_ZEICHEN) ? t.grund : 0;
  const bool hoch = z == ';', runter = z == '.', links = z == ',', rechts = z == '/';
  const bool enter = t.art == TA_ENTER, esc = (z == '`' || t.art == TA_RUECK);
  switch (kammer) {
    case K_MENUE:                                        // Raum: Korb / Truhe / Pult
      if (hoch || links)    kammerWahl = (kammerWahl + 2) % 3;
      if (runter || rechts) kammerWahl = (kammerWahl + 1) % 3;
      if (enter) {
        if (kammerWahl == 0) { kammer = K_SPIEL; spielStart(); }
        else if (kammerWahl == 1) kammer = K_FUNDE;
        else { kammer = K_TAGEBUCH; tageOben = 0; tageAb = millis(); }
      }
      if (esc) kammer = K_AUS;                           // zurueck in den Trophaeenraum
      break;
    case K_TAGEBUCH: {
      const int n = buddy.tagebuch.size();
      if (runter && tageOben + 4 < n) { tageOben++; tageAb = millis(); }
      if (hoch && tageOben > 0) { tageOben--; tageAb = millis(); }
      if (esc || links) kammer = K_MENUE;
      break; }
    case K_FUNDE:
      if (links)  fundWahl = (fundWahl + FUND_N - 1) % FUND_N;
      if (rechts) fundWahl = (fundWahl + 1) % FUND_N;
      if (hoch || runter) fundWahl = (fundWahl + 7) % FUND_N;
      if (enter) { const char *m = buddy.leckerli(fundWahl); if (m) { kammerMeld = m; kammerMeldAb = millis(); } }
      if (esc) kammer = K_MENUE;
      break;
    case K_SPIEL:
      if (esc) { if (!spielVorbei && spielPunkte) buddy.spielEnde(spielPunkte); kammer = K_MENUE; break; }
      if (spielVorbei) { if (enter) spielStart(); break; }
      if (links)  spielRicht = spielBlick = -1;         // einmal druecken: laeuft bis zur Ecke
      if (rechts) spielRicht = spielBlick = 1;          // oder bis zur Gegenrichtung
      break;
    default: break;
  }
}

static const char *richtung8(float deg);     // weiter unten definiert

// Entfernung zweier Koordinaten in Metern (Haversine).
static double entfernungM(double la1, double lo1, double la2, double lo2) {
  const double R = 6371000.0, g = PI / 180.0;
  const double dla = (la2 - la1) * g, dlo = (lo2 - lo1) * g;
  const double a = sin(dla / 2) * sin(dla / 2) +
                   cos(la1 * g) * cos(la2 * g) * sin(dlo / 2) * sin(dlo / 2);
  return 2 * R * atan2(sqrt(a), sqrt(1 - a));
}
// Peilung (0 = Norden, im Uhrzeigersinn) von Punkt 1 nach Punkt 2.
static double peilungGrad(double la1, double lo1, double la2, double lo2) {
  const double g = PI / 180.0;
  const double y = sin((lo2 - lo1) * g) * cos(la2 * g);
  const double x = cos(la1 * g) * sin(la2 * g) -
                   sin(la1 * g) * cos(la2 * g) * cos((lo2 - lo1) * g);
  double d = atan2(y, x) / g;
  return d < 0 ? d + 360 : d;
}
static String entfernungText(double m) {
  char t[12];
  if (m < 1000) snprintf(t, sizeof t, "%dm", (int)(m + 0.5));
  else          snprintf(t, sizeof t, "%.1fkm", m / 1000.0);
  return t;
}

static int loraChatOben = 0;   // Chat-Scroll: 0 = neueste unten; groesser = aelter
static int loraProtoWahl = 0;  // Cursor in der Protokoll-Auswahl (0=Eigen,1=Meshtastic,2=MeshCore)

// Text "fett" durch 1px-Doppeldruck (es gibt keine Fett-Schrift).
static void textFett(const Schrift &s, const char *t, int x, int y, uint16_t f) {
  textLinks(bild, s, t, x, y, f);
  textLinks(bild, s, t, x + 1, y, f);
}

// Bricht s wortweise auf Zeilen <= maxW um (ueberlange Woerter werden hart
// gebrochen). Bei mehr als maxZeilen bekommt die letzte Zeile ".." angehaengt.
static std::vector<String> chatUmbruch(const String &s, const Schrift &sc, int maxW, int maxZeilen) {
  std::vector<String> zeilen;
  String zeile, wort;
  const int len = s.length();
  for (int i = 0; i <= len && (int)zeilen.size() < maxZeilen; i++) {
    const char ch = (i < len) ? s[i] : ' ';          // am Ende ein Space zum Abschluss
    if (ch != ' ') { wort += ch; continue; }
    if (!wort.length()) continue;
    const String test = zeile.length() ? zeile + " " + wort : wort;
    if (textBreite(bild, sc, test.c_str()) <= maxW) { zeile = test; wort = ""; continue; }
    if (zeile.length()) { zeilen.push_back(zeile); zeile = ""; if ((int)zeilen.size() >= maxZeilen) break; }
    while (textBreite(bild, sc, wort.c_str()) > maxW && wort.length() > 1 && (int)zeilen.size() < maxZeilen) {
      String teil; int k = 0;
      while (k < (int)wort.length() && textBreite(bild, sc, (teil + wort[k]).c_str()) <= maxW) teil += wort[k++];
      if (!teil.length()) { teil = wort.substring(0, 1); k = 1; }
      zeilen.push_back(teil);
      wort = wort.substring(k);
    }
    zeile = wort; wort = "";
  }
  if ((int)zeilen.size() >= maxZeilen && (zeile.length() || wort.length())) {
    String &last = zeilen.back();                     // Rest passt nicht mehr -> ".."
    while (last.length() > 1 && textBreite(bild, sc, (last + "..").c_str()) > maxW) last.remove(last.length() - 1);
    if (!last.endsWith("..")) last += "..";
  } else if ((int)zeilen.size() < maxZeilen && zeile.length()) {
    zeilen.push_back(zeile);
  }
  if (zeilen.empty()) zeilen.push_back("");
  return zeilen;
}
// Gemeinsame Chat-Darstellung (LoRa + ESP-NOW): grosse Sprechblasen mit vollem
// Zeilenumbruch, von unten gestapelt; Meta (wer/dBm bzw. ich/Uhrzeit) daneben;
// Scroll ueber scrollOben (Fn+Pfeil), Eingabezeile + Return-Button unten.
// --- Schnelltexte (Fn+T in jedem Chat): fertige Saetze auswaehlen statt tippen ---
// Eigene Saetze: /chat/texte.txt auf der SD-Karte, einer je Zeile. Der Text kommt nur in
// die Eingabezeile, gesendet wird wie immer mit Enter.
static bool schnellAuf = false, schnellOrt = false;   // schnellOrt: erster Eintrag = eigener Standort (nur LoRa)
static int  schnellWahl = 0;
static String schnellMeldung;
static std::vector<String> schnellTexte;
static const char *schnellName(int i) { return schnellTexte[i].c_str(); }
static void schnellOeffnen(bool ort) {
  schnellTexte.clear();
  schnellOrt = ort;
  if (ort) schnellTexte.push_back(T("Mein Standort (GPS)", "My position (GPS)"));
  const size_t vorne = schnellTexte.size();
  const String d = sd.leseDatei("/chat/texte.txt");
  for (int ab = d.startsWith("\xEF\xBB\xBF") ? 3 : 0; ab < (int)d.length() && schnellTexte.size() < 21; ) {
    int e = d.indexOf('\n', ab); if (e < 0) e = d.length();
    String z = d.substring(ab, e); z.trim();
    ab = e + 1;
    if (z.length() && z.length() <= LoRaFunk::HOECHSTENS) schnellTexte.push_back(z);   // laengere passen in keine Nachricht
  }
  if (schnellTexte.size() == vorne) {
    static const char *DE[] = { "Bin unterwegs", "Bin gleich da", "Alles ok", "Wo bist du?", "Brauche Hilfe!", "Melde mich später", "Ja", "Nein" };
    static const char *EN[] = { "On my way", "Be there soon", "All good", "Where are you?", "Need help!", "Talk to you later", "Yes", "No" };
    for (int i = 0; i < 8; i++) schnellTexte.push_back(sprache ? EN[i] : DE[i]);
  }
  schnellWahl = 0; schnellMeldung = ""; schnellAuf = true;
}
static void schnellSeite() {
  rahmen(T("Schnelltexte", "Quick texts"), "", schnellMeldung.length() ? schnellMeldung.c_str()
         : T("Enter einfügen   ESC zurück", "Enter insert   ESC back"));
  // Wie liste(), aber lange Saetze zweizeilig in kleinerer Schrift statt abgeschnitten.
  const int n = schnellTexte.size();
  mit.liste(n, schnellWahl, schnellName, nullptr, nullptr);
  const Farben &F = farbe();
  const Raster r = raster(n, schnellWahl);
  const int w = r.w, th = r.th;
  for (int i = 0; i < r.sichtbar && r.erste + i < n; i++) {
    const bool akt = r.erste + i == schnellWahl;
    const int y = r.y(i);
    const uint16_t fg = akt ? F.wahlText : F.text;
    stil::kachel(r.x, y, w, th, 7, akt ? stil::GEWAEHLT : stil::NORMAL);
    const String &tx = schnellTexte[r.erste + i];
    const Schrift &gr = schrift(), &kl = schriftWahl ? SCHRIFT_MITTEL : SCHRIFT_KLEIN;
    if (textBreite(bild, gr, tx.c_str()) <= w - 16) { textLinks(bild, gr, tx.c_str(), 14, y + (th + gr.gross) / 2, fg); continue; }
    const std::vector<String> zl = chatUmbruch(tx, kl, w - 14, 2);
    if (zl.size() == 1) textLinks(bild, kl, zl[0].c_str(), 14, y + (th + kl.gross) / 2, fg);
    else for (int k = 0; k < (int)zl.size(); k++) textLinks(bild, kl, zl[k].c_str(), 14, y + th / 2 - 3 + k * (kl.gross + 3), fg);
  }
  rollbalken(r, n);
}
// Taste bei offener Auswahl. ziel = Eingabezeile des Chats.
static void schnellTippen(const Taste &t, String &ziel) {
  const int n = schnellTexte.size();
  const char z = t.art == TA_ZEICHEN ? t.grund : 0;
  schnellMeldung = "";
  if (z == '`' || z == ',' || t.art == TA_RUECK || !n) { schnellAuf = false; return; }
  if (z == ';') schnellWahl = (schnellWahl + n - 1) % n;
  if (z == '.') schnellWahl = (schnellWahl + 1) % n;
  if (t.art != TA_ENTER && z != '/') return;
  String neu = schnellTexte[schnellWahl];
  if (schnellOrt && schnellWahl == 0) {
    if (!lora.meinFix) { schnellMeldung = T("Noch kein GPS-Standort", "No GPS position yet"); return; }
    char o[48]; snprintf(o, sizeof o, T("Standort: %.5f, %.5f", "Position: %.5f, %.5f"), lora.meinLat, lora.meinLon);
    neu = o;
  }
  if (ziel.length() && !ziel.endsWith(" ")) neu = " " + neu;
  if (ziel.length() + neu.length() > LoRaFunk::HOECHSTENS) { schnellMeldung = T("Passt nicht mehr dazu", "No room for that"); return; }
  ziel += neu;
  schnellAuf = false;
}

static void chatZeichnen(const char *titel, const std::vector<String> &verlauf,
                         const String &eingabe, int &scrollOben, int letzteDbm, bool an,
                         const std::vector<uint8_t> *status = nullptr) {
  const Farben &F = farbe();
  const uint16_t f = F.text, inf = F.info;
  rahmen(titel, "", "");
  if (an) {                                   // gruener Punkt + "AN" hinter dem Titel
    const int dx = 8 + textBreite(bild, SCHRIFT_MITTEL, titel) + 10;
    stil::scheibe(dx, 12, 3, stil::GRUEN);
    textLinks(bild, SCHRIFT_KLEIN, T("AN", "ON"), dx + 7, 17, F.kopfText);
  }
  const int n = (int)verlauf.size();
  if (n == 0) textLinks(bild, SCHRIFT_MITTEL, T("Noch keine Nachrichten.", "No messages yet."), 8, 64, inf);
  scrollOben = constrain(scrollOben, 0, max(0, n - 1));
  int letzteEin = -1;                         // juengste eingehende (fuer dBm)
  for (int i = n - 1; i >= 0; i--) if (!verlauf[i].startsWith("> ")) { letzteEin = i; break; }
  tm z; char hm[8] = "";
  const bool hatZeit = uhrzeit(z);
  if (hatZeit) snprintf(hm, sizeof hm, "%02d:%02d", z.tm_hour, z.tm_min);

  const int areaTop = 28, areaBot = 106, metaB = 52, lineH = 16, maxZ = 4;
  const int maxB = 232 - 8 - metaB, innen = maxB - 16;
  int yUnten = areaBot;
  for (int idx = n - 1 - scrollOben; idx >= 0; idx--) {
    const String &roh = verlauf[idx];
    const bool eigen = roh.startsWith("> ");
    String sender, text;
    if (eigen) { sender = T("ich", "me"); text = roh.substring(2); }
    else {
      const int c = roh.indexOf(':');
      if (c > 0) { sender = roh.substring(0, c); text = roh.substring(c + 1); text.trim(); }
      else       { sender = "?"; text = roh; }
    }
    std::vector<String> zeilen = chatUmbruch(text, SCHRIFT_MITTEL, innen, maxZ);
    const int L = (int)zeilen.size();
    const int bh = L * lineH + 6;
    const int oben = yUnten - bh;
    if (oben < areaTop) break;                // passt nicht mehr -> fertig
    int bw = 28;
    for (const String &zl : zeilen) bw = max(bw, textBreite(bild, SCHRIFT_MITTEL, zl.c_str()) + 16);
    bw = min(bw, maxB);
    if (eigen) {
      const int bx = 232 - bw;
      stil::kachel(bx, oben, bw, bh, 9, stil::GEWAEHLT);
      for (int li = 0; li < L; li++)
        textLinks(bild, SCHRIFT_MITTEL, zeilen[li].c_str(), bx + 8, oben + 14 + li * lineH, F.wahlText);
      const int mr = bx - 5;                  // Meta links neben der Blase
      textRechts(bild, SCHRIFT_KLEIN, T("ich", "me"), mr, oben + 10, inf);
      if (hatZeit) textRechts(bild, SCHRIFT_KLEIN, hm, mr, oben + 21, inf);
      // Bestaetigung: grauer Haken = wartet, gruener = angekommen, rotes ! = keine
      const uint8_t st = (status && idx < (int)status->size()) ? (*status)[idx] : 0;
      if (st) {
        const int hx = mr - textBreite(bild, SCHRIFT_KLEIN, T("ich", "me")) - 13, hy = oben + 2;
        if (st == 3) {
          const uint16_t rot = stil::farbton(stil::ROT);
          bild.fillRect(hx + 3, hy, 3, 6, rot);
          bild.fillRect(hx + 3, hy + 8, 3, 2, rot);
        } else {
          const uint16_t hc = st == 2 ? stil::farbton(stil::GRUEN) : inf;
          for (int d = 0; d < 2; d++) {
            bild.drawLine(hx, hy + 4 + d, hx + 3, hy + 7 + d, hc);
            bild.drawLine(hx + 3, hy + 7 + d, hx + 9, hy + d, hc);
          }
        }
      }
    } else {
      stil::kachel(8, oben, bw, bh, 9, stil::NORMAL);
      for (int li = 0; li < L; li++)
        textLinks(bild, SCHRIFT_MITTEL, zeilen[li].c_str(), 16, oben + 14 + li * lineH, f);
      const int mx = 8 + bw + 6;              // Meta rechts neben der Blase
      textFett(SCHRIFT_KLEIN, sender.c_str(), mx, oben + 10, F.wahl);
      if (idx == letzteEin && letzteDbm) {       // dBm nur wenn bekannt (ESP-NOW hat keins)
        char dd[14];
        snprintf(dd, sizeof dd, "%d dBm", letzteDbm);
        textLinks(bild, SCHRIFT_KLEIN, dd, mx, oben + 21, inf);
      }
    }
    yUnten = oben - 5;                         // Abstand zur naechsten (aelteren)
    if (yUnten <= areaTop) break;
  }
  if (n > 1) {                                // Scrollbalken rechts (unten = neueste)
    const int bahn = areaBot - areaTop;
    const int hh = constrain(bahn / n, 10, bahn);
    const int yy = areaTop + (bahn - hh) * (n - 1 - scrollOben) / max(1, n - 1);
    stil::flaeche(236, areaTop, 3, bahn, 1, stil::FL + 1);
    stil::flaeche(236, yy, 3, hh, 1, stil::SY + 1);
  }
  stil::feld(6, 110, 198, 21, eingabe.length() > 0);   // Eingabezeile (gross)
  if (eingabe.length() == 0) {
    textLinks(bild, SCHRIFT_KLEIN, T("Fn+T: Schnelltexte", "Fn+T: quick texts"), 12, 124, inf);
  } else {
    String p = eingabe + "_";
    while (p.length() > 1 && textBreite(bild, SCHRIFT_MITTEL, p.c_str()) > 198 - 52) p.remove(0, 1);
    textLinks(bild, SCHRIFT_MITTEL, p.c_str(), 12, 125, f);
    char cnt[10];
    snprintf(cnt, sizeof cnt, "%d/60", (int)eingabe.length());
    textRechts(bild, SCHRIFT_KLEIN, cnt, 200, 125, inf);
  }
  stil::kachel(208, 110, 26, 21, 7, stil::GEWAEHLT);
  const uint16_t rc = F.wahlText;               // Return-Symbol (Pfeil mit Haken)
  bild.fillRect(226, 115, 2, 7, rc);
  bild.fillRect(214, 120, 14, 2, rc);
  bild.fillTriangle(210, 121, 216, 117, 216, 125, rc);
}

// Radar: ich in der Mitte, andere Geraete als Punkte nach Richtung + Entfernung
// aus ihrem GPS-Ort. Rotierender Sweep-Sektor; Ringmasz passt sich an.
static void loraRadar() {
  const Farben &F = farbe();
  const uint16_t KREUZ = stil::farbton(stil::FL + 1);
  rahmen("LoRa - Radar", lora.meinFix ? "GPS ok" : T("kein GPS", "no GPS"), T("Tab weiter  Back/ESC", "Tab next  Back/ESC"));
  const int cx = 120, cy = 73, rmax = 44;
  for (int k = 3; k >= 1; k--) {                    // nach innen heller, glatte Ringe
    stil::scheibe(cx, cy, rmax * k / 3, stil::LICHT);
    stil::scheibe(cx, cy, rmax * k / 3 - 1, stil::FL + 1 + 2 * k);
  }
  bild.drawFastVLine(cx, cy - rmax + 1, rmax * 2 - 1, KREUZ);
  bild.drawFastHLine(cx - rmax + 1, cy, rmax * 2 - 1, KREUZ);
  textLinks(bild, SCHRIFT_KLEIN, "N", cx - 3, cy - rmax + 9, F.info);
  { // dauernd im Uhrzeigersinn drehender Sweep (nachlaufender Sektor + helle Kante)
    const float a0 = fmod(millis() / 14.0f, 360.0f) * PI / 180.0f;
    const float a1 = a0 - 26.0f * PI / 180.0f;
    const int x0 = cx + (int)(sin(a0) * rmax), y0 = cy - (int)(cos(a0) * rmax);
    const int x1 = cx + (int)(sin(a1) * rmax), y1 = cy - (int)(cos(a1) * rmax);
    bild.fillTriangle(cx, cy, x0, y0, x1, y1, stil::farbton(stil::GLUT));
    bild.drawLine(cx, cy, x0, y0, F.wahl);
  }
  stil::scheibe(cx, cy, 3, stil::SY + 1);                              // das bin ich
  if (!lora.meinFix) {
    textLinks(bild, SCHRIFT_KLEIN, T("Warte auf", "Waiting for"), 174, 66, F.info);
    textLinks(bild, SCHRIFT_KLEIN, T("GPS-Fix", "GPS fix"), 174, 80, F.info);
    return;
  }
  double maxd = 100;
  for (const LoRaFunk::Gefunden &g : lora.geraete)
    if (g.hatOrt) {
      const double d = entfernungM(lora.meinLat, lora.meinLon, g.lat, g.lon);
      if (d > maxd) maxd = d;
    }
  const long stufen[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
  long step = 10000;
  for (long s : stufen) if (3 * s >= maxd) { step = s; break; }
  const double aussen = 3.0 * step;
  int gezeigt = 0;
  for (const LoRaFunk::Gefunden &g : lora.geraete) {
    if (!g.hatOrt) continue;
    const double d = entfernungM(lora.meinLat, lora.meinLon, g.lat, g.lon);
    const double b = peilungGrad(lora.meinLat, lora.meinLon, g.lat, g.lon);
    const double rr = min(d / aussen, 1.0) * rmax;
    const double a = b * PI / 180.0;
    const int x = cx + (int)(sin(a) * rr), y = cy - (int)(cos(a) * rr);
    bild.fillCircle(x, y, 3, F.text);
    if (x <= cx) textRechts(bild, SCHRIFT_KLEIN, g.name.c_str(), x - 5, y + 3, F.text);
    else         textLinks(bild, SCHRIFT_KLEIN, g.name.c_str(), x + 5, y + 3, F.text);
    gezeigt++;
  }
  char lab[24];
  snprintf(lab, sizeof lab, T("Ring = %s", "Ring = %s"), entfernungText((double)step).c_str());
  fussStatus(lab, F.info);
  if (!gezeigt) textLinks(bild, SCHRIFT_KLEIN, T("Keine mit Ort", "None with position"), 174, 66, F.info);
}

static int textUmbruch(const Schrift &s, const String &text, int x, int y, uint16_t f);  // Def. weiter unten

// Meshtastic-Untermenue (nach der Antennenabfrage): Chat, Nodes, Rolle.
// Der Funk laeuft im Menue weiter, Nachrichten kommen also auch hier an.
static bool loraMenue = true;
static int  loraMenueWahl = 0;
// Rolle gibt es nur bei Meshtastic (MeshCore kennt keine Rollen).
// MeshCore: Chat / Nodes / Kanal / Visitenkarte. Meshtastic: Chat / Nodes / Rolle.
static bool loraMc() { return lora.proto == LoRaFunk::P_MESHCORE; }
static int loraMenueN() { return loraMc() ? 4 : 3; }
static const char *loraMenueName(int i) {
  switch (i) {
    case 0:  return "Chat";
    case 1:  return "Nodes";
    case 2:  return loraMc() ? T("Kanal", "Channel") : T("Rolle", "Role");
    default: return T("Visitenkarte", "Advert");
  }
}
static String loraMenueWert(int i) {
  if (i < 2) return String();
  if (loraMc() && i == 3) return T("senden", "send");
  if (loraMc()) { lora.kanaeleSicher(); return lora.mcKanaele[lora.mcKanalAktiv].name; }
  static const char *K[LoRaFunk::ROLLEN] = { "Client", "Mute", "Hidden", "Tracker", "L&F" };
  return K[lora.rolle % LoRaFunk::ROLLEN];
}
static int  loraMenueStatus(int) { return 1; }                 // Rolle immer "an" (gelb)
static Icon loraMenueIcon(int i) { static const Icon I[] = { IC_NOTIZ, IC_NODES, IC_LORA, IC_SPEAKER }; return I[i]; }

// --- MeshCore-Kanaele: Liste (+ "Neuer Kanal"), Eingabe, Schluessel anzeigen ---
static bool   loraKanaele = false;            // Kanal-Liste offen
static int    loraKanalWahl = 0;
static bool   loraKanalNeu = false;           // Eingabe "Neuer Kanal"
static String loraKanalText, loraKanalFehler;
static int    loraKanalZeigen = -1;           // Schluessel dieses Kanals anzeigen (-1 = aus)
static int  kanalN() { return (int)lora.mcKanaele.size() + (lora.mcKanaele.size() < LoRaFunk::KANAELE_MAX ? 1 : 0); }
static const char *kanalName(int i) { return i < (int)lora.mcKanaele.size() ? lora.mcKanaele[i].name : T("+ Neuer Kanal", "+ New channel"); }
static String kanalWert(int i) {
  if (i >= (int)lora.mcKanaele.size()) return String();
  if (i == lora.mcKanalAktiv) return T("aktiv", "active");
  return LoRaFunk::kanalPrivat(lora.mcKanaele[i]) ? T("privat", "private") : T("offen", "public");
}
static int kanalStatus(int i) { return i == lora.mcKanalAktiv ? 1 : 0; }
static void loraKanaeleZeichnen() {
  const Farben &F = farbe();
  lora.kanaeleSicher();
  if (loraKanalZeigen >= 0 && loraKanalZeigen < (int)lora.mcKanaele.size()) {   // Schluessel zum Abtippen
    const LoRaFunk::McKanal &k = lora.mcKanaele[loraKanalZeigen];
    rahmen(k.name, "", T("Back zurück", "Back: back"));
    textLinks(bild, SCHRIFT_KLEIN, T("Am anderen Gerät eingeben:", "Type on the other device:"), 8, 46, F.info);
    const String h = LoRaFunk::kanalSchluesselHex(k);
    textLinks(bild, SCHRIFT_MITTEL, (String(k.name) + " ").c_str(), 8, 70, F.text);
    textLinks(bild, SCHRIFT_MITTEL, h.substring(0, 16).c_str(), 8, 94, F.wahl);
    textLinks(bild, SCHRIFT_MITTEL, h.substring(16).c_str(), 8, 116, F.wahl);
    return;
  }
  if (loraKanalNeu) {                                  // Eingabe
    rahmen(T("Neuer Kanal", "New channel"), "", T("Enter ok  Back/ESC", "Enter ok  Back/ESC"));
    textLinks(bild, SCHRIFT_KLEIN, T("#name  = offener Kanal", "#name  = public channel"), 8, 42, F.info);
    textLinks(bild, SCHRIFT_KLEIN, T("Name   = neue private Gruppe", "Name   = new private group"), 8, 56, F.info);
    textLinks(bild, SCHRIFT_KLEIN, T("Name Schlüssel = beitreten", "Name key = join group"), 8, 70, F.info);
    stil::feld(6, 78, W - 12, 26);
    String z = loraKanalText + "_";
    while (z.length() > 1 && textBreite(bild, SCHRIFT_MITTEL, z.c_str()) > W - 24) z.remove(0, 1);   // Ende sichtbar
    textLinks(bild, SCHRIFT_MITTEL, z.c_str(), 12, 97, F.text);
    if (loraKanalFehler.length()) textLinks(bild, SCHRIFT_KLEIN, loraKanalFehler.c_str(), 8, 118, F.wahl);
    return;
  }
  rahmen(T("MeshCore - Kanäle", "MeshCore - Channels"), "", "");
  kachelListe(kanalN(), loraKanalWahl, kanalName, kanalWert, IC_NONE, nullptr, kanalStatus);
  const bool eintrag = loraKanalWahl < (int)lora.mcKanaele.size();
  const bool priv = eintrag && LoRaFunk::kanalPrivat(lora.mcKanaele[loraKanalWahl]);
  const char *fuss = !eintrag ? T("Enter anlegen   Back", "Enter create   Back")
                   : priv ? T("Enter wählen  Tab Schlüssel  Del", "Enter use  Tab key  Del")
                   : loraKanalWahl > 0 ? T("Enter wählen   Del löschen", "Enter use   Del delete")
                   : T("Enter wählen   Back", "Enter use   Back");
  stil::fusszeile(fuss, F.text, F.info);
}
// Ein Satz je Rolle fuer die Fusszeile (was sie bewirkt).
static const char *rolleErklaerung(int r) {
  switch (r) {
    case 1:  return T("Empfängt, funkt nichts weiter", "Receives, never relays");
    case 2:  return T("Meldet sich nicht von selbst", "Stays quiet, no beacons");
    case 3:  return T("Sendet Position alle 2 Min", "Sends position every 2 min");
    case 4:  return T("Sendet alle 5 Min \"verloren\"", "Sends \"lost\" every 5 min");
    default: return T("Standard, funkt weiter", "Default, relays packets");
  }
}

// --- Node-Details: Entfernung + Richtungspfeil (mit Bewegungskompass) ---
// Markierter Node in der Liste. Gemerkt wird der Name, nicht die Zeile: die Liste sortiert sich
// bei jedem Funkpaket neu, die Markierung bleibt so auf demselben Node.
static String loraWahl = "";
static int loraWahlIndex() {
  const int anz = (int)lora.geraete.size();
  if (!anz) { loraWahl = ""; lora.geraeteOben = 0; return 0; }
  if (loraWahl.length() && loraWahl == lora.umbenanntAlt) loraWahl = lora.umbenanntNeu;
  int i = -1;
  for (int k = 0; k < anz; k++) if (lora.geraete[k].name == loraWahl) { i = k; break; }
  if (i < 0) { i = constrain(lora.geraeteOben, 0, anz - 1); loraWahl = lora.geraete[i].name; }
  if (i < lora.geraeteOben) lora.geraeteOben = i;            // Ausschnitt (3 Zeilen) mitziehen
  if (i > lora.geraeteOben + 2) lora.geraeteOben = i - 2;
  lora.geraeteOben = constrain(lora.geraeteOben, 0, max(0, anz - 3));
  return i;
}
static void loraWahlSchritt(int d) {
  if (lora.geraete.empty()) return;
  loraWahl = lora.geraete[constrain(loraWahlIndex() + d, 0, (int)lora.geraete.size() - 1)].name;
}
static String loraDetail = "";                // Name des geoeffneten Nodes ("" = Liste)
static void kompassTakt();                    // Def. bei der GPS-Seite
static void loraDetailZeichnen() {
  const Farben &F = farbe();
  const uint16_t f = F.text, inf = F.info;
  const LoRaFunk::Gefunden *g = lora.geraetFinden(loraDetail);
  if (!g && loraDetail == lora.umbenanntAlt) { loraDetail = lora.umbenanntNeu; g = lora.geraetFinden(loraDetail); }
  if (!g) { loraDetail = ""; return; }
  char kopf[12]; if (g->wann) snprintf(kopf, sizeof kopf, "%d dBm", g->dbm); else kopf[0] = 0;
  // MeshCore: sagen, ob privat schreiben geht (braucht die Visitenkarte des anderen).
  const char *fuss = lora.dmMoeglich(loraDetail)     ? T("Enter = privat schreiben", "Enter = private message")
                   : lora.kontaktBekannt(loraDetail) ? T("Kein Chat-Gerät  Back", "Not a chat device  Back")
                   : lora.proto == LoRaFunk::P_MESHCORE ? T("Noch keine Visitenkarte", "No advert yet")
                   : lora.proto == LoRaFunk::P_MESHTASTIC ? (lora.schluesselUnterwegs(loraDetail) ? T("Schlüssel angefragt ...", "Key requested ...") : T("Enter = Schlüssel holen", "Enter = get key"))
                   : T("Back/ESC zurück", "Back/ESC: back");
  rahmen(g->name.c_str(), kopf, fuss);
  const int cx = 46, cy = 77, r = 34;
  stil::rund(cx, cy, r);
  const bool ortOk = g->hatOrt && lora.meinFix;
  double d = 0, b = 0;
  if (ortOk) {
    d = entfernungM(lora.meinLat, lora.meinLon, g->lat, g->lon);
    b = peilungGrad(lora.meinLat, lora.meinLon, g->lat, g->lon);
    // Mit eingenordetem Kompass zeigt der Pfeil dorthin, wo der Node wirklich ist
    // (oben = Blickrichtung). Sonst: Norden oben, "N" am Ring.
    const float a = (float)((kompRef ? b - kompHeading : b) * PI / 180.0);
    auto P = [&](float w, float rr, int &x, int &y) { x = cx + (int)lroundf(sinf(w) * rr); y = cy - (int)lroundf(cosf(w) * rr); };
    int x0, y0, x1, y1, x2, y2, x3, y3;
    P(a, r - 6, x0, y0); P(a + 2.6f, r - 10, x1, y1); P(a - 2.6f, r - 10, x2, y2); P(a + PI, 6, x3, y3);
    bild.fillTriangle(x0, y0, x1, y1, x3, y3, F.wahl);
    bild.fillTriangle(x0, y0, x2, y2, x3, y3, F.wahl);
    if (!kompRef) textLinks(bild, SCHRIFT_KLEIN, "N", cx - 3, cy - r + 11, inf);
    if (k_grafik_t *q = mit.grafik(KB_PFEIL)) { q->a = ((int)lround(a * 180 / PI) % 360 + 360) % 360; q->b = !kompRef; }
  } else {
    textLinks(bild, SCHRIFT_MITTEL, "?", cx - 4, cy + 6, inf);
  }
  // Rechte Spalte: Werte (nur bekannte)
  int y = 44; const int x = 92;
  char t[40];
  auto zeile = [&](const char *txt) { textLinks(bild, SCHRIFT_MITTEL, txt, x, y, f); y += 18; };
  if (ortOk) {
    snprintf(t, sizeof t, "%s", entfernungText(d).c_str()); zeile(t);
    static const char *RD[8] = { "N", "NO", "O", "SO", "S", "SW", "W", "NW" };
    static const char *RE[8] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
    const int s8 = ((int)lround(b / 45.0)) % 8;
    snprintf(t, sizeof t, "%s %d°", (sprache ? RE : RD)[s8], (int)lround(b) % 360); zeile(t);
  } else {
    zeile(g->hatOrt ? T("Mein GPS fehlt", "No own GPS") : T("Kein Ort bekannt", "No position"));
  }
  const uint32_t sek = (millis() - g->wann) / 1000;
  if (!g->wann) snprintf(t, sizeof t, "%s", T("gespeichert", "saved"));   // Kontakt, noch nicht gehört
  else if (sek < 60) snprintf(t, sizeof t, T("vor %lu s", "%lu s ago"), (unsigned long)sek);
  else          snprintf(t, sizeof t, T("vor %lu Min", "%lu min ago"), (unsigned long)(sek / 60));
  zeile(t);
  if (g->hops >= 0) {
    if (g->hops == 0) snprintf(t, sizeof t, "%s", T("direkt gehört", "heard direct"));
    else snprintf(t, sizeof t, T("%d Sprünge", "%d hops"), g->hops);
    zeile(t);
  }
  const int yMax = (g->weg.length() || (ortOk && !kompRef)) ? 110 : 118;   // unten Platz fuer Weg/Hinweis
  if (g->akku >= 0 && y < yMax) { if (g->akku > 100) snprintf(t, sizeof t, "%s", T("Akku: Netz", "Batt: USB")); else snprintf(t, sizeof t, T("Akku %d%%", "Batt %d%%"), g->akku); zeile(t); }
  else if (g->art && y < yMax) {
    static const char *AD[5] = { "", "Chat", "Repeater", "Raum", "Sensor" };
    static const char *AE[5] = { "", "Chat", "Repeater", "Room", "Sensor" };
    if (g->art < 5) zeile((sprache ? AE : AD)[g->art]);
  }
  if (g->weg.length()) {                       // MeshCore: ueber welche Repeater er kam
    const String w = passtEin(SCHRIFT_KLEIN, (String(T("über ", "via ")) + g->weg).c_str(), W - 8);
    textLinks(bild, SCHRIFT_KLEIN, w.c_str(), 4, H - 19, inf);
  } else if (ortOk && !kompRef) textLinks(bild, SCHRIFT_KLEIN, T("Laufen = Kompass", "Walk = compass"), 4, H - 19, inf);
}

static void loraSeite() {
  const Farben &F = farbe();
  const uint16_t f = F.text, inf = F.info;
  // --- Protokoll-Auswahl: drei Kacheln, eine je Zeile (Balken-Stil) ---
  if (!lora.protoGewaehlt) {
    rahmen(T("LoRa - Protokoll", "LoRa - Protocol"), "", T("; . wählen  Enter  Back/ESC", "; . select  Enter  Back/ESC"));
    const char *beschr[3] = { T("Eigenes Protokoll", "Own protocol"), "Meshtastic (EU)", "MeshCore (EU)" };
    for (int i = 0; i < 3; i++) {
      const bool sel  = (i == loraProtoWahl);
      const bool verf = LoRaFunk::cfgFuer((LoRaFunk::Proto)i).verfuegbar;
      const int y = KOPF + 3 + i * 30, h = 26, x = 6, w = W - 12;
      stil::kachel(x, y, w, h, 7, sel ? stil::GEWAEHLT : stil::NORMAL);
      textLinks(bild, SCHRIFT_MITTEL, beschr[i], x + 12, y + 18, sel ? F.wahlText : f);
      if (!verf) textRechts(bild, SCHRIFT_KLEIN, T("folgt", "soon"), W - 12, y + 18, sel ? F.wahlText : inf);
    }
    return;
  }
  if (!lora.antenneOk) {
    rahmen("LoRa", "", T("J = ja   Back/ESC zurück", "Y = yes   Back/ESC back"));
    textLinks(bild, SCHRIFT_MITTEL, T("Ist die Antenne dran?", "Is the antenna on?"), 8, 56, f);
    textLinks(bild, SCHRIFT_KLEIN, T("Ohne Antenne geht das Cap", "Without antenna the cap"), 8, 88, f);
    textLinks(bild, SCHRIFT_KLEIN, T("kaputt.", "gets damaged."), 8, 102, f);
    return;
  }
  if (!lora.an) {
    rahmen("LoRa", "", T("Back/ESC zurück", "Back/ESC back"));
    textUmbruch(SCHRIFT_MITTEL, lora.meldung.length() ? lora.meldung : String(T("Kein LoRa-Cap gefunden", "No LoRa cap found")), 8, 52, f);
    textUmbruch(SCHRIFT_KLEIN, T("Cap aufstecken, Gerät vorher aus.", "Attach cap with device off."), 8, 104, inf);
    return;
  }

  const bool eigen = (lora.proto == LoRaFunk::P_EIGEN);

  if (!eigen && loraMenue && loraKanaele) { loraKanaeleZeichnen(); return; }
  if (!eigen && loraMenue) {
    const char *kopf = (lora.proto == LoRaFunk::P_MESHTASTIC && (lora.rolle == 3 || lora.rolle == 4)) ? (lora.meinFix ? "GPS ok" : T("GPS sucht", "GPS search")) : "";
    rahmen(LoRaFunk::protoName(lora.proto), kopf, "");
    kachelListe(loraMenueN(), loraMenueWahl, loraMenueName, loraMenueWert, IC_NONE, loraMenueIcon, loraMenueStatus);
    const bool mc = lora.proto == LoRaFunk::P_MESHCORE;
    const char *fuss = loraMenueWahl < 2 ? T("Enter öffnen   Back/ESC", "Enter open   Back/ESC")
                     : !mc ? rolleErklaerung(lora.rolle)
                     : loraMenueWahl == 2 ? T("Chat sendet in diesen Kanal", "Chat sends to this channel")
                     : lora.meldung.length() ? lora.meldung.c_str()
                     : T("Damit andere dich privat finden", "So others can message you");
    stil::fusszeile(fuss, farbe().text, farbe().info);
    return;
  }
  // Radar nur im Eigen-Modus (braucht GPS-Peilung). Meshtastic/MeshCore: nur Chat + Geräte.
  if (lora.ansicht == LoRaFunk::RADAR && eigen) { loraRadar(); return; }

  // --- Geraete/Nodes: Balken-Liste (Stil 1), Name links, Signal + dBm rechts ---
  if (lora.ansicht == LoRaFunk::GERAETE && loraDetail.length()) { loraDetailZeichnen(); if (loraDetail.length()) return; }
  if (lora.ansicht == LoRaFunk::GERAETE) {
    char kopf[8];
    snprintf(kopf, sizeof kopf, "%d", (int)lora.geraete.size());
    rahmen(eigen ? T("LoRa - Geräte", "LoRa - Devices") : (lora.proto == LoRaFunk::P_MESHTASTIC ? "Meshtastic - Nodes" : "MeshCore - Nodes"),
           kopf, eigen ? (lora.meinFix ? T("Enter Info  Tab  GPS ok", "Enter info  Tab  GPS ok") : T("Enter Info  Tab  GPS sucht", "Enter info  Tab  GPS search")) : T("Enter Details  Tab Chat", "Enter details  Tab chat"));
    if (lora.geraete.empty()) {
      textLinks(bild, SCHRIFT_MITTEL, T("Noch keine gehört.", "None heard yet."), 8, 60, f);
      textLinks(bild, SCHRIFT_KLEIN, eigen ? T("Andere Geräte melden sich", "Other devices check in") : T("Sobald ein Node funkt,", "As soon as a node transmits,"), 8, 86, inf);
      textLinks(bild, SCHRIFT_KLEIN, eigen ? T("von allein alle paar Sekunden.", "every few seconds.") : T("erscheint er hier.", "it shows up here."), 8, 102, inf);
      return;
    }
    const int wahl = loraWahlIndex();
    for (int k = 0; k < 3; k++) {
      const int i = lora.geraeteOben + k;
      if (i >= (int)lora.geraete.size()) break;
      const LoRaFunk::Gefunden &g = lora.geraete[i];
      const bool sel = (i == wahl);
      const int y = KOPF + 3 + k * 30, h = 26, x = 6, w = W - 12;
      stil::kachel(x, y, w, h, 7, sel ? stil::GEWAEHLT : stil::NORMAL);
      textLinks(bild, SCHRIFT_MITTEL, g.name.c_str(), x + 10, y + 18, sel ? F.wahlText : f);
      if (g.hatOrt) {                                   // GPS-Pin (Ort bekannt)
        const int px = 150, py = y + 11;
        const uint16_t pc = sel ? F.wahlText : F.wahl;
        bild.fillCircle(px, py, 4, pc);
        bild.fillTriangle(px - 3, py + 1, px + 3, py + 1, px, py + 6, pc);
        bild.fillCircle(px, py, 1, stil::farbton(sel ? stil::AN + 3 : stil::FL + 3));
      }
      const int bars = !g.wann ? 0 : g.dbm > -70 ? 4 : g.dbm > -85 ? 3 : g.dbm > -100 ? 2 : 1;
      for (int bI = 0; bI < 4; bI++) {                  // Signalbalken
        const int bh = 4 + bI * 3, bx = 170 + bI * 5, by = y + 20 - bh;
        const uint16_t bc = bI < bars ? (sel ? F.wahlText : F.wahl)
                                      : stil::farbton(sel ? stil::MADUNKEL : stil::DIMM);
        bild.fillRect(bx, by, 3, bh, bc);
      }
      char dd[10];
      if (g.wann) snprintf(dd, sizeof dd, "%d", g.dbm); else snprintf(dd, sizeof dd, "--");   // gespeichert
      textRechts(bild, SCHRIFT_KLEIN, dd, W - 8, y + 18, sel ? F.wahlText : inf);
    }
    return;
  }

  // --- Chat: gemeinsame Darstellung (Titel je Modus) ---
  if (schnellAuf) { schnellSeite(); return; }
  String ctitel = eigen ? String("LoRa - Chat") : (String("LoRa - ") + LoRaFunk::protoName(lora.proto));
  if (lora.dmZiel.length()) ctitel = String(T("Privat: ", "Private: ")) + lora.dmZiel.substring(0, 14);
  else if (lora.proto == LoRaFunk::P_MESHCORE && lora.mcKanalAktiv > 0 && lora.mcKanalAktiv < (int)lora.mcKanaele.size())
    ctitel = String("MeshCore ") + lora.mcKanaele[lora.mcKanalAktiv].name;   // Chat sendet in diesen Kanal
  chatZeichnen(ctitel.c_str(), lora.verlauf, lora.eingabe, loraChatOben, lora.letzteDbm, lora.an, &lora.verlaufStatus);
}

static int espnowChatOben = 0;

static void espnowSeite() {
  const Farben &F = farbe();
  const uint16_t f = F.text, inf = F.info;
  if (!espnow.an) {
    rahmen("ESP-NOW", "", T("ESC zurück", "ESC back"));
    textLinks(bild, SCHRIFT_MITTEL, espnow.meldung.length() ? espnow.meldung.c_str() : T("ESP-NOW aus", "ESP-NOW off"), 8, 64, f);
    return;
  }

  if (espnow.ansicht == EspNowFunk::GERAETE) {
    rahmen(T("Geräte", "Devices"), "", espnow.scanAn ? T("sucht...  ,/ Kanal", "searching...  ,/ channel") : T("Enter Chat  A alle  S Suche", "Enter chat  A all  S search"));
    if (espnow.geraete.empty()) {
      textLinks(bild, SCHRIFT_MITTEL, espnow.scanAn ? T("Suche Geräte...", "Searching devices...") : T("Noch keine gefunden.", "None found yet."), 8, 60, f);
      textLinks(bild, SCHRIFT_KLEIN, T("Alle Kanäle werden abgesucht.", "Scanning all channels."), 8, 86, inf);
      textLinks(bild, SCHRIFT_KLEIN, T("Gefundene erscheinen hier.", "Found ones appear here."), 8, 102, inf);
      return;
    }
    const int anz = (int)espnow.geraete.size();           // echter Cursor mit 3er-Fenster
    const int cur = constrain(espnow.geraeteOben, 0, anz - 1);
    const int erste = constrain(cur - 1, 0, max(0, anz - 3));
    for (int k = 0; k < 3; k++) {
      const int i = erste + k;
      if (i >= anz) break;
      const EspNowFunk::Gefunden &g = espnow.geraete[i];
      const bool sel = (i == cur);
      const int y = KOPF + 3 + k * 30, h = 26, x = 6, w = W - 12;
      stil::kachel(x, y, w, h, 7, sel ? stil::GEWAEHLT : stil::NORMAL);
      char zeile[22];                                   // Name (unser) oder MAC-Ende
      const bool ziel = espnow.zielGesetzt && !memcmp(g.mac, espnow.zielMac, 6);
      const char *pfx = ziel ? ">" : "";                // ">" = aktuelles Unicast-Ziel
      if (g.name.length()) snprintf(zeile, sizeof zeile, "%s%s", pfx, g.name.c_str());
      else                 snprintf(zeile, sizeof zeile, "%s%02X:%02X:%02X", pfx, g.mac[3], g.mac[4], g.mac[5]);
      textLinks(bild, SCHRIFT_MITTEL, zeile, x + 10, y + 18, sel ? F.wahlText : f);
      if (g.unser) {                                    // Punkt = laeuft unsere Firmware
        const uint16_t pc = sel ? F.wahlText : F.wahl;
        bild.fillCircle(150, y + 11, 4, pc);
        bild.fillCircle(150, y + 11, 1, stil::farbton(sel ? stil::AN + 3 : stil::FL + 3));
      }
      char dd[10];                                      // Kanal pro Geraet (ohne RSSI, wie Buddy)
      if (g.kanal) snprintf(dd, sizeof dd, T("Kanal %d", "Channel %d"), g.kanal);
      else         snprintf(dd, sizeof dd, T("Kanal ?", "Channel ?"));
      textRechts(bild, SCHRIFT_MITTEL, dd, W - 8, y + 18, sel ? F.wahlText : inf);
    }
    return;
  }

  static char titel[26];
  if (espnow.zielGesetzt) snprintf(titel, sizeof titel, "Chat: %s", espnow.zielName.c_str());
  else                    snprintf(titel, sizeof titel, T("Chat: alle", "Chat: all"));
  // an=false: kein grüner "AN"-Punkt (Status zeigt der ESP-NOW-Chip oben rechts)
  if (schnellAuf) { schnellSeite(); return; }
  chatZeichnen(titel, espnow.verlauf, espnow.eingabe, espnowChatOben, espnow.letzteDbm, false);
}

// ---- Firmware-Update von SD (/update/*.bin) ----
// Schreibt in den gerade NICHT laufenden App-Bereich (ota_0/ota_1 in default_8MB.csv).
// Update.end() prueft das ganze Abbild (Pruefsumme + SHA-256, das PlatformIO
// beim Bauen anhaengt). Fehler/beschaedigte Datei -> nichts umgeschaltet, alte
// Firmware laeuft weiter.
static uint8_t updZustand = 0;      // 0 normal, 1 Rueckfrage, 2 laeuft, 3 Meldung
static String  updDatei, updMeldung;
static size_t  updGroesse = 0;
static int     updProzent = 0;

static void updSuchen() {
  updDatei = ""; updGroesse = 0;
  if (mp3.belegt) { mp3.stopp(); const uint32_t t0 = millis(); while (mp3.belegt && millis() - t0 < 2000) delay(10); }
  sd.oeffnen();
  if (!sd.da) { updMeldung = T("Keine SD-Karte", "No SD card"); updZustand = 3; return; }
  sdNimm();
  if (SD.exists("/update/firmware.bin")) updDatei = "/update/firmware.bin";
  else {
    File d = SD.open("/update");
    if (d && d.isDirectory()) {
      for (File e = d.openNextFile(); e; e = d.openNextFile()) {
        String n = e.name();
        if (!e.isDirectory() && n.endsWith(".bin")) { updDatei = String("/update/") + n.substring(n.lastIndexOf('/') + 1); e.close(); break; }
        e.close();
      }
    }
    if (d) d.close();
  }
  if (updDatei.length()) { File f = SD.open(updDatei); if (f) { updGroesse = f.size(); f.close(); } }
  sdGib();
  if (!updDatei.length()) { updMeldung = T("Keine .bin in /update", "No .bin in /update"); updZustand = 3; }
  else updZustand = 1;
}

static void zeichnen();
static void updAusfuehren() {
  updZustand = 2; updProzent = 0; zeichnen();
  sdNimm();
  File f = SD.open(updDatei);
  bool ok = f && Update.begin(f.size(), U_FLASH);
  static uint8_t puf[4096];
  size_t gesamt = 0;
  while (ok && f.available()) {
    const size_t n = f.read(puf, sizeof puf);
    if (n == 0 || Update.write(puf, n) != n) { ok = false; break; }
    gesamt += n;
    const int p = (int)(gesamt * 100 / updGroesse);
    if (p != updProzent) { updProzent = p; sdGib(); zeichnen(); sdNimm(); }
  }
  if (f) f.close();
  sdGib();
  if (ok && Update.end(true)) {
    updMeldung = T("Fertig - Neustart ...", "Done - restarting ..."); updZustand = 3; zeichnen();
    einstellungenAufSd();
    delay(1500);
    ESP.restart();
  }
  if (Update.isRunning()) Update.abort();
  updMeldung = String(T("Abgebrochen: ", "Aborted: ")) + Update.errorString();
  updZustand = 3;
}

// Hinweis auf eine neue Version. Installiert wird nichts, das macht der Nutzer selbst.
static void neuVSeite() {
  const uint16_t f = farbe().text, inf = farbe().info;
  rahmen(T("Neues Update", "New update"), "v" FW_VERSION, T("Enter ok", "Enter ok"));
  textLinks(bild, SCHRIFT_GROSS, (String(FW_NAME " ") + neuV.text).c_str(), 8, 52, farbe().wahl);
  textLinks(bild, SCHRIFT_KLEIN, T("ist da. Infos und Download:", "is out. Info and download:"), 8, 72, inf);
  textLinks(bild, SCHRIFT_KLEIN, "andibcool.github.io/KruemelOS", 8, 88, f);
  textLinks(bild, SCHRIFT_KLEIN, T("Aus: Einstellungen, Updates", "Turn off: Settings, Updates"), 8, 108, inf);
}
// Von selbst: einmal nach dem Verbinden, dann hoechstens taeglich. Nur im ruhenden Hauptmenue,
// damit Funk, Musik und Zweitbildschirm nicht um den Arbeitsspeicher streiten.
static bool neuVTakt() {
  static uint32_t wlanSeit = 0;
  static uint8_t vorher = NeuVersion::NIE;
  const uint32_t jetzt = millis();
  if (!wlan.verbunden()) wlanSeit = 0;
  else if (!wlanSeit) wlanSeit = jetzt ? jetzt : 1;
  const bool ruhig = seite == S_MENUE && jetzt - letzteEingabe > 3000;
  const uint32_t pause = neuV.zustand == NeuVersion::FEHLER ? 3600000UL : 86400000UL;
  if (neuVAn && ruhig && wlanSeit && jetzt - wlanSeit > 20000 && neuV.zustand != NeuVersion::LAEUFT
      && (neuV.zustand == NeuVersion::NIE || jetzt - neuV.wann > pause)
      && !mp3.belegt && !web.laeuft && !lora.an && !wlan.beschaeftigt())
    neuV.starten(FW_VERSION);
  const uint8_t z = neuV.zustand;
  bool neu = false;
  if (z != vorher) {
    if (vorher == NeuVersion::LAEUFT && neuVText.length())
      neuVText = z == NeuVersion::AKTUELL ? T("Ist aktuell", "Up to date") : z == NeuVersion::NEU ? "" : T("Keine Antwort", "No answer");
    vorher = z; neu = true;
  }
  // Kruemel sagt Bescheid und erinnert alle 30 Minuten wieder daran, solange das Update aussteht.
  // Die Seite mit Version und Adresse kommt je Version nur beim ersten Mal von selbst dazu.
  static uint32_t gesagtAb = 0;
  static bool seiteFolgt = false;
  const bool passt = ruhig || (seite == S_BUDDY && jetzt - letzteEingabe > 3000);
  if (neuVAn && !neuVBild && z == NeuVersion::NEU && boteStufe == 0 && !nachrichtNeu) {
    if (seiteFolgt && ruhig && jetzt - gesagtAb > 6000) {
      seiteFolgt = false;
      if (speicher.getString("vgesehen", "") != neuV.text) { neuVBild = true; neu = true; }
    } else if (passt && (!gesagtAb || jetzt - gesagtAb > 30 * 60000UL)) {
      boteText = T("Neues Update!", "New update!"); boteStufe = 1;
      gesagtAb = jetzt; seiteFolgt = true; neu = true;
    }
  }
  return neu;
}

static void systemSeite() {
  if (updZustand) {
    const uint16_t f = farbe().text, inf = farbe().info;
    const bool gurke = updZustand == 2;
    rahmen(gurke ? "Update" : T("Firmware-Update", "Firmware update"), "v" FW_VERSION, gurke ? "" : updZustand == 1 ? T("Enter installieren  ESC", "Enter install  ESC") : T("ESC zurück", "ESC back"));
    if (updZustand == 1) {
      textLinks(bild, SCHRIFT_KLEIN, T("Datei:", "File:"), 8, 44, inf);
      textUmbruch(SCHRIFT_MITTEL, updDatei, 8, 62, f);
      char t[32]; snprintf(t, sizeof t, "%u KB", (unsigned)(updGroesse / 1024));
      textLinks(bild, SCHRIFT_KLEIN, t, 8, 100, inf);
      textLinks(bild, SCHRIFT_KLEIN, T("Wird vor dem Umschalten geprüft.", "Checked before switching."), 8, 114, inf);
    } else if (updZustand == 2) {
      textLinks(bild, SCHRIFT_MITTEL, T("Installiere ...", "Installing ..."), 8, 56, f);
      szene::art = szene::GURKE; szene::wert = updProzent * 10;
      const char *w = T("Nicht ausschalten!", "Do not power off!");
      textLinks(bild, SCHRIFT_KLEIN, w, (W - textBreite(bild, SCHRIFT_KLEIN, w)) / 2, H - 5, stil::farbton(stil::ROT));
      char t[8]; snprintf(t, sizeof t, "%d%%", updProzent);
      textLinks(bild, SCHRIFT_MITTEL, t, (W - textBreite(bild, SCHRIFT_MITTEL, t)) / 2, 108, f);
    } else {
      textUmbruch(SCHRIFT_MITTEL, updMeldung, 8, 56, f);
    }
    return;
  }
  rahmen("System", "v" FW_VERSION, T("N Version?  U von SD  ESC", "N version?  U from SD  ESC"));
  const uint16_t f = farbe().text, inf = farbe().info;
  const uint32_t sek = millis() / 1000;
  char t[40];
  // Rechts: QR-Code zum YouTube-Kanal. 33 Zeichen -> QR-Version 3 (29 Module),
  // 3 px je Modul = 87 px (~9 mm), 91 px Feld mit weissem Rand. Endet bei y 118,
  // die Tastenkappen der Fusszeile beginnen bei y 119.
  bild.qrcode("youtube.com/@Denoflittletreasures", W - 4 - 91, KOPF + 2, 91, 1, false);
  // Links (bis x ~137): Firmware-Name gross, darunter wofuer, dann Messwerte.
  const Schrift &ns = textBreite(bild, SCHRIFT_GROSS, FW_NAME) <= 128 ? SCHRIFT_GROSS : SCHRIFT_MITTEL;
  textLinks(bild, ns, FW_NAME, 8, 49, farbe().wahl);
  if (neuV.zustand == NeuVersion::NEU) {
    textLinks(bild, SCHRIFT_KLEIN, (String(T("Neu: v", "New: v")) + neuV.text).c_str(), 8, 67, farbe().wahl);
    textLinks(bild, SCHRIFT_KLEIN, T("N = mehr dazu", "N = details"), 8, 79, inf);
  } else {
    textLinks(bild, SCHRIFT_KLEIN, T("Firmware für", "Firmware for"), 8, 67, inf);
    textLinks(bild, SCHRIFT_KLEIN, neuVText.length() ? neuVText.c_str() : "Cardputer ADV", 8, 79, neuVText.length() ? farbe().wahl : inf);
  }
  // "Läuft" zuerst: seine Umlaut-Punkte brauchen Luft nach oben (sonst kleben sie an der Zeile darueber).
  snprintf(t, sizeof t, T("Läuft: %u:%02u min", "Uptime: %u:%02u min"), (unsigned)(sek / 60), (unsigned)(sek % 60));
  textLinks(bild, SCHRIFT_KLEIN, t, 8, 93, f);
  snprintf(t, sizeof t, T("RAM frei: %u KB", "RAM free: %u KB"), (unsigned)(ESP.getFreeHeap() / 1024));
  textLinks(bild, SCHRIFT_KLEIN, t, 8, 104, f);
  snprintf(t, sizeof t, T("Akku: %d mV", "Battery: %d mV"), akkuMillivolt());
  textLinks(bild, SCHRIFT_KLEIN, t, 8, 115, f);
}

static String sdKurz(int i) {
  const size_t hoechstens = schriftWahl ? 11 : 16;
  String s = sd.liste[i].name;
  if (s.length() > hoechstens) s = s.substring(0, hoechstens - 2) + "..";
  return s;
}
static const char *sdName(int i) { static String s; s = sdKurz(i); return s.c_str(); }
static String sdWert(int i) { return sd.liste[i].ordner ? ">" : ""; }

static void sdSeite() {
  rahmen(T("Dateiansicht", "Files"), "", sd.gekuerzt ? T("Nur 60 Einträge   ESC zurück", "Only 60 entries   ESC back") : T("; . wählen  Enter  ESC zurück", "; . select  Enter  ESC back"));
  if (!sd.da) {
    rahmen(T("Dateiansicht", "Files"), "", T("R neu prüfen   ESC zurück", "R check again   ESC back"));
    textLinks(bild, SCHRIFT_MITTEL, T("Keine Karte", "No card"), 98, 56, farbe().text);
    textLinks(bild, SCHRIFT_KLEIN, T("Karte einstecken,", "Insert a card,"), 98, 78, farbe().info);
    textLinks(bild, SCHRIFT_KLEIN, T("Format FAT32", "format FAT32"), 98, 94, farbe().info);
    szene::art = szene::OHNE_SD;
  }
  else if (sd.liste.empty()) textLinks(bild, SCHRIFT_MITTEL, T("Ordner ist leer", "Folder is empty"), 12, 74, farbe().text);
  else liste(sd.liste.size(), sd.wahl, sdName, sdWert, IC_NONE, sdIcon);
}

// Untermenue SD-Karte: Auswahl zwischen Dateibrowser und Web-Zugriff.
static void sdMenueSeite() {
  rahmen(T("SD-Karte", "SD card"), "", T("; . wählen  Enter öffnen  ESC zurück", "; . select  Enter open  ESC back"));
  kachelListe(SDMENU_N, sdMenueWahl, sdMenueName, nullptr, IC_NONE, sdMenuIcon);
  if (web.laeuft)
    fussStatus(T("Web an", "Web on"), stil::farbton(stil::BLAU));
}

// Untermenue WLAN: Netze suchen/verbinden, Netzwerk-Tools, Wardriving.
// Netzwerk-Tools brauchen eine WLAN-Verbindung; Wardriving nur GPS.
static void wlanMenueSeite() {
  rahmen(T("WLAN", "Wi-Fi"), "", T("; . wählen  Enter  ESC zurück", "; . select  Enter  ESC back"));
  kachelListe(WLANMENU_N, wlanMenueWahl, wlanMenueName, nullptr, IC_NONE, wlanMenuIcon);
  if (wlan.verbunden())
    fussStatus(T("verbunden", "connected"), stil::farbton(stil::GRUEN));
  else
    fussStatus(T("nicht verbunden", "not connected"), farbe().info);
}

static String wlanAnzeige(int i) {
  String s = wlan.liste[i].name;
  if (!s.length()) s = T("(versteckt)", "(hidden)");
  const size_t hoechstens = schriftWahl ? 8 : 13;
  if (s.length() > hoechstens) s = s.substring(0, hoechstens - 2) + "..";
  return s;
}

static String empfang(int dbm) { return String(constrain((dbm + 100) * 2, 0, 100)) + "%"; }
static const char *wlanName(int i) { static String s; s = wlanAnzeige(i); return s.c_str(); }
static String wlanWert(int i) {
  return empfang(wlan.liste[i].dbm);
}

static void wlanRadar();
static void btRadar();
// Netzliste: Schloss und Signalbalken statt der Zahl (die steht in den Details).
static void netzListe() {
  const Farben &f = farbe();
  const Schrift &s = schrift();
  const int anzahl = wlan.liste.size();
  mit.liste(anzahl, wlan.wahl, wlanName, wlanWert, nullptr);
  const Raster r = raster(anzahl, wlan.wahl);
  for (int i = 0; i < r.sichtbar && r.erste + i < anzahl; i++) {
    const int nr = r.erste + i, y = r.y(i);
    const Netz &n = wlan.liste[nr];
    const bool akt = nr == wlan.wahl;
    zeileAbgesetzt(r.x, y, r.w, r.th, akt, IC_NONE);
    const int bx = r.x + r.w - 40, unten = y + (r.th + 17) / 2;
    const int balken = n.dbm >= -58 ? 4 : n.dbm >= -68 ? 3 : n.dbm >= -78 ? 2 : 1;
    const uint16_t voll = akt ? f.wahlText : stil::farbton(n.dbm >= -65 ? stil::GRUEN : n.dbm >= -78 ? stil::SY + 1 : stil::ROT);
    for (int k = 0; k < 4; k++) {
      const int h = 5 + k * 4;
      bild.fillRect(bx + k * 8, unten - h, 6, h, k < balken ? voll : stil::farbton(akt ? stil::AR + 5 : stil::DIMM));
    }
    if (n.schutz != WIFI_AUTH_OPEN) {
      const int sx = bx - 19, sy = y + r.th / 2 - 7;
      const uint16_t c = akt ? f.wahlText : f.info;
      bild.drawRoundRect(sx + 2, sy, 8, 10, 3, c); bild.drawRoundRect(sx + 3, sy + 1, 6, 9, 2, c);
      bild.fillRoundRect(sx, sy + 6, 12, 9, 2, c);
      bild.fillRect(sx + 5, sy + 9, 2, 3, akt ? stil::farbton(stil::AN + 3) : f.hg);
    }
    laufText(0, s, n.name.length() ? n.name.c_str() : wlanName(nr), r.x + 10, bx - 24 - r.x - 10, y + (r.th + s.gross) / 2, akt ? f.wahlText : f.text, akt);
  }
  rollbalken(r, anzahl);
}

static void wlanSeite() {
  const uint16_t f = farbe().text;
  if (wlan.ansicht == WlanSuche::KENNWORT && !wlan.liste.empty()) {
    rahmen(T("Kennwort", "Password"), "", T("Tab zeigen  Enter ok  Fn+ESC zurück", "Tab show  Enter ok  Fn+ESC back"));
    String p = wlan.kennwort;
    if (!wlan.zeigen) for (size_t i = 0; i < p.length(); i++) p.setCharAt(i, '*');
    p += "_";
    while (p.length() > 1 && textBreite(bild, SCHRIFT_GROSS, p.c_str()) > W - 16) p.remove(0, 1);
    textLinks(bild, SCHRIFT_MITTEL, wlanName(wlan.wahl), 8, 48, farbe().info);
    textLinks(bild, SCHRIFT_GROSS, p.c_str(), 8, 80, f);
    textLinks(bild, SCHRIFT_KLEIN, wlan.meldung.c_str(), 8, 104, f);
    return;
  }
  if (wlan.ansicht == WlanSuche::DETAILS && !wlan.liste.empty()) {
    const Netz &z = wlan.liste[wlan.wahl];
    char t[40];
    const bool an = wlan.verbundenMit(z);
    rahmen(wlanName(wlan.wahl), "", an ? T("T trennen  L vergessen  ESC zurück", "T disconnect  L forget  ESC back")
           : wlan.istGespeichert(z.name) ? T("V verbinden  L vergessen", "V connect  L forget") : T("V verbinden   ESC zurück", "V connect   ESC back"));
    snprintf(t, sizeof t, "%s  K%d  %s", WlanSuche::schutzName(z.schutz), z.kanal, empfang(z.dbm).c_str());
    textLinks(bild, SCHRIFT_MITTEL, t, 8, 46, f);
    textLinks(bild, SCHRIFT_MITTEL, z.bssid.c_str(), 8, 74, f);
    String m = wlan.meldung;
    if (!m.length() && an) m = "IP " + WiFi.localIP().toString();
    textLinks(bild, SCHRIFT_MITTEL, m.c_str(), 8, 102, f);
    return;
  }
  if (wlan.laeuft) {
    rahmen(T("WLAN", "Wi-Fi"), "", T("Suche läuft ...   ESC zurück", "Scanning ...   ESC back"));
    wlanRadar();
    return;
  }
  char pos[8] = "";
  if (!wlan.liste.empty()) snprintf(pos, sizeof pos, "%d/%d", wlan.wahl + 1, (int)wlan.liste.size());
  rahmen(T("WLAN", "Wi-Fi"), pos, T("R neu suchen  Enter  ESC zurück", "R rescan  Enter  ESC back"));
  if (!wlan.liste.empty()) netzListe();
  else textLinks(bild, SCHRIFT_MITTEL, wlan.fehler ? T("Suche fehlgeschlagen", "Scan failed") : T("Keine Netze gefunden", "No networks found"), 12, 62, f);
  if (wlan.liste.empty()) textLinks(bild, SCHRIFT_KLEIN, wlan.diagnose.c_str(), 12, 92, f);
}

// ---- WLAN-Analyse: Belegung der Kanaele 1-13 und offene/WEP-Netze ----
static std::vector<int> wlanOffen;          // Indizes in wlan.liste
static void wlanOffenSammeln() {
  wlanOffen.clear();
  for (int i = 0; i < (int)wlan.liste.size(); i++)
    if (wlan.liste[i].schutz == WIFI_AUTH_OPEN || wlan.liste[i].schutz == WIFI_AUTH_WEP) wlanOffen.push_back(i);
  if (wlanOffenWahl >= (int)wlanOffen.size()) wlanOffenWahl = 0;
}
static const char *wlanOffenName(int i) { return wlanName(wlanOffen[i]); }
static String wlanOffenWert(int i) { return wlan.liste[wlanOffen[i]].schutz == WIFI_AUTH_WEP ? "WEP" : T("offen", "open"); }

// Empfehlung 1/6/11: am wenigsten Stoerung durch Netze auf +-4 Kanaelen,
// gewichtet nach Signalstaerke (eigene Faustregel, 20-MHz-Kanal = ~4 Kanaele breit).
static int wlanBesterKanal() {
  int best = 1; long minS = LONG_MAX;
  for (int k : { 1, 6, 11 }) {
    long st = 0;
    for (const Netz &n : wlan.liste) {
      const int d = abs((int)n.kanal - k);
      if (d <= 4) st += (long)constrain(n.dbm + 100, 0, 100) * (5 - d);
    }
    if (st < minS) { minS = st; best = k; }
  }
  return best;
}

static void wlanAnaSeite() {
  const Farben &F = farbe();
  if (wlan.laeuft || wlan.liste.empty()) {
    const bool bild3 = wlan.laeuft;
    rahmen(T("WLAN-Analyse", "Wi-Fi analysis"), "", bild3 ? T("Suche läuft ...   ESC zurück", "Scanning ...   ESC back") : T("R neu suchen  ESC zurück", "R rescan  ESC back"));
    if (bild3) { wlanRadar(); return; }
    textLinks(bild, SCHRIFT_MITTEL, T("Keine Netze gefunden", "No networks found"), 8, 62, F.text);
    return;
  }
  if (wlanAnaSicht == 1) {
    char pos[12];
    snprintf(pos, sizeof pos, T("%d offen", "%d open"), (int)wlanOffen.size());
    rahmen(T("Offene Netze", "Open networks"), pos, T(", / Ansicht  R neu  ESC", ", / view  R rescan  ESC"));
    if (wlanOffen.empty()) {
      textLinks(bild, SCHRIFT_MITTEL, T("Keine offenen Netze", "No open networks"), 8, 56, F.text);
      textLinks(bild, SCHRIFT_KLEIN, T("Alle Netze hier sind mit", "All networks here are"), 8, 82, F.info);
      textLinks(bild, SCHRIFT_KLEIN, T("WPA/WPA2/WPA3 geschützt.", "WPA/WPA2/WPA3 protected."), 8, 98, F.info);
    } else liste(wlanOffen.size(), wlanOffenWahl, wlanOffenName, wlanOffenWert, IC_WLAN);
    return;
  }
  int anz[14] = {};
  for (const Netz &n : wlan.liste) if (n.kanal >= 1 && n.kanal <= 13) anz[n.kanal]++;
  int maxA = 1;
  for (int k = 1; k <= 13; k++) maxA = max(maxA, anz[k]);
  const int best = wlanBesterKanal();
  char rechts[16];
  snprintf(rechts, sizeof rechts, T("Tipp: %d", "Tip: %d"), best);
  rahmen(T("Kanäle", "Channels"), rechts, T(", / Ansicht  R neu  ESC", ", / view  R rescan  ESC"));
  if (k_grafik_t *g = mit.grafik(KB_KANAELE, true)) {
    g->anzahl = 13; g->betont = best - 1;
    for (int k = 1; k <= 13; k++) g->w[k - 1] = min(anz[k], 255);
  }
  const int x0 = 8, bw = (W - 16) / 13, basis = 104, hMax = 56;
  for (int k = 1; k <= 13; k++) {
    const int x = x0 + (k - 1) * bw;
    const int h = anz[k] * hMax / maxA;
    if (h) stil::flaeche(x + 2, basis - h, bw - 4, h, 2, k == best ? stil::SY : stil::RA, 6);
    bild.drawFastHLine(x + 1, basis, bw - 2, F.info);
    char t[4];
    if (anz[k]) {
      snprintf(t, sizeof t, "%d", anz[k]);
      textLinks(bild, SCHRIFT_KLEIN, t, x + (bw - textBreite(bild, SCHRIFT_KLEIN, t)) / 2, basis - h - 3, F.text);
    }
    snprintf(t, sizeof t, "%d", k);
    textLinks(bild, SCHRIFT_KLEIN, t, x + (bw - textBreite(bild, SCHRIFT_KLEIN, t)) / 2, 117, k == best ? F.wahl : F.text);
  }
}

// ---- Deauth-Waechter (passiv) ----
static void deauthSeite() {
  const Farben &F = farbe();
  char r[16], t[40];
  snprintf(r, sizeof r, wache.huepfen ? T("Kanal %d", "Channel %d") : T("Kanal %d fest", "Channel %d fixed"), wache.kanal);
  rahmen(T("Deauth-Wächter", "Deauth guard"), r, T("ESC beenden", "ESC exit"));
  const bool a = wache.alarm();
  const uint16_t gruen = stil::farbton(stil::GRUEN);
  stil::kachel(8, 32, W - 16, 28, 7, stil::NORMAL);
  if (a) stil::flaeche(8, 32, W - 16, 28, 7, stil::ROT);
  else   stil::scheibe(24, 46, 4, stil::GRUEN);
  const char *st = a ? T("Deauth-Angriff!", "Deauth attack!") : T("Alles ruhig", "All quiet");
  textLinks(bild, SCHRIFT_MITTEL, st, (W - textBreite(bild, SCHRIFT_MITTEL, st)) / 2, 53, a ? (uint16_t)0xFFFF : gruen);
  snprintf(t, sizeof t, T("Letzter Durchlauf: %lu", "Last sweep: %lu"), (unsigned long)wache.rate);
  textLinks(bild, SCHRIFT_KLEIN, t, 8, 80, F.text);
  int maxK = 0; uint32_t maxN = 0;
  for (int k = 1; k <= 13; k++) if (wache.proKanal[k] > maxN) { maxN = wache.proKanal[k]; maxK = k; }
  if (maxN) snprintf(t, sizeof t, T("Gesamt %lu, meist Kanal %d", "Total %lu, mostly ch. %d"), (unsigned long)wache.gesamt, maxK);
  else      snprintf(t, sizeof t, T("Gesamt: %lu Abmelde-Rahmen", "Total: %lu deauth frames"), (unsigned long)wache.gesamt);
  textLinks(bild, SCHRIFT_KLEIN, t, 8, 96, F.text);
  textLinks(bild, SCHRIFT_KLEIN, wache.huepfen ? T("Lauscht nur, sendet nichts.", "Only listens, sends nothing.")
                                               : T("Verbunden: nur dieser Kanal.", "Connected: this channel only."), 8, 112, F.info);
}

static const char *btName(int i) {
  static String s;
  s = bt.liste[i].name.length() ? bt.liste[i].name : String(T("(ohne Namen)", "(no name)"));
  const size_t hoechstens = schriftWahl ? 8 : 13;
  if (s.length() > hoechstens) s = s.substring(0, hoechstens - 2) + "..";
  return s.c_str();
}
static String btWert(int i) { return empfang(bt.liste[i].dbm); }

// Kuerzt eine Zeile auf die Bildbreite (haengt ".." an). Fuer lange UUIDs.
static String btKuerzen(const Schrift &s, const String &t, int maxB) {
  if (textBreite(bild, s, t.c_str()) <= maxB) return t;
  String r = t;
  while (r.length() > 1 && textBreite(bild, s, (r + "..").c_str()) > maxB) r.remove(r.length() - 1);
  return r + "..";
}

static const int BT_GATT_ZEILEN = 7;

static const char *btMenuName(int i) { return sprache ? BT_MENU_TITEL_EN[i] : BT_MENU_TITEL[i]; }
static String btMenuWert(int)        { return ""; }

// Tracker-Finder: Liste der erkannten Personen-Tracker + Jagd-Modus.
static void trackerSeite() {
  const uint16_t f = farbe().text, inf = farbe().info, warn = stil::farbton(stil::ROT);

  // Jagd: einen Tracker ueber die Signalstaerke aufspueren (naeher = staerker).
  if (bt.jagd) {
    const bool da = millis() - bt.jagdWann < 8000;     // kurz stabil halten
    rahmen(T("Orten", "Locate"), da ? "Signal" : T("kein Signal", "no signal"), T("ESC zurück", "ESC back"));
    textLinks(bild, SCHRIFT_MITTEL, bt.jagdArt.c_str(), 8, 44, f);
    if (!da) {
      textLinks(bild, SCHRIFT_KLEIN, T("Gerade kein Signal - dreh dich", "No signal right now - turn"), 8, 74, inf);
      textLinks(bild, SCHRIFT_KLEIN, T("oder geh ein Stück weiter.", "around or walk a bit."), 8, 90, inf);
      return;
    }
    const int d = constrain(bt.jagdDbm, -100, -40);       // -100 weit ... -40 ganz nah
    const int proz = (d + 100) * 100 / 60;
    stil::balken(8, 62, W - 16, 22, proz * 10, proz > 66 ? stil::ROT : proz > 33 ? stil::WARN : stil::GRUEN, 1);
    char t[16];
    snprintf(t, sizeof t, "%d dBm", bt.jagdDbm);
    textLinks(bild, SCHRIFT_MITTEL, t, 8, 106, f);
    textRechts(bild, SCHRIFT_KLEIN, proz > 66 ? T("ganz nah!", "very close!") : proz > 33 ? T("wird wärmer", "getting warmer") : T("noch weit", "still far"),
               W - 8, 106, inf);
    return;
  }

  // Liste der gefundenen Tracker.
  char pos[8] = "";
  if (!bt.tracker.empty()) snprintf(pos, sizeof pos, "%d", (int)bt.tracker.size());
  const bool sf = bt.suchModus == 1;
  rahmen(sf ? "Skimmer & Flipper" : T("Tracker-Finder", "Tracker finder"), pos, bt.tracker.empty() ? T("suche ...   ESC zurück", "scanning ...   ESC back") : T("Enter orten   ESC zurück", "Enter locate   ESC back"));
  if (bt.tracker.empty()) {
    textLinks(bild, SCHRIFT_MITTEL, T("Nichts gefunden.", "Nothing found."), 8, 56, f);
    textLinks(bild, SCHRIFT_KLEIN, sf ? T("Kein Skimmer-Modul, kein Flipper", "No skimmer module, no Flipper") : T("Keine bekannten Tracker in", "No known trackers"), 8, 84, inf);
    textLinks(bild, SCHRIFT_KLEIN, T("der Nähe. Ich suche weiter ...", "nearby. Still searching ..."), 8, 100, inf);
    return;
  }
  const int oben = bt.trackerWahl < 4 ? 0 : bt.trackerWahl - 3;
  int y = 46;
  for (int i = oben; i < (int)bt.tracker.size() && i < oben + 4; i++) {
    const Bluetooth::Tracker &t = bt.tracker[i];
    if (i == bt.trackerWahl) stil::kachel(3, y - 15, W - 6, 20, 6, stil::GEWAEHLT);
    const bool akt = i == bt.trackerWahl;
    textLinks(bild, SCHRIFT_MITTEL, t.art.c_str(), 10, y, t.separiert ? (akt ? (uint16_t)(farbWahl == 1 ? 0xFB2C : 0x9000) : warn) : akt ? farbe().wahlText : f);
    char r[24];
    snprintf(r, sizeof r, T("%d dBm  vor %lus", "%d dBm  %lus ago"), t.dbm, (unsigned long)((millis() - t.wann) / 1000));
    textRechts(bild, SCHRIFT_KLEIN, r, W - 10, y, akt ? farbe().wahlText : inf);
    y += 24;
  }
}

static void btSeite() {
  const uint16_t f = farbe().text, inf = farbe().info;

  // 0) Startmenue der Bluetooth-Seite
  if (btScreen == BT_MENU) {
    rahmen("Bluetooth", "", T("Enter wählen   ESC zurück", "Enter select   ESC back"));
    liste(BT_MENU_N, btMenuWahl, btMenuName, btMenuWert, IC_NONE, btMenuIcon);
    return;
  }

  // Tracker-Finder (Anti-Stalking): sucht Personen-Tracker in der Naehe.
  if (btScreen == BT_TRACKER) {
    trackerSeite();
    return;
  }

  // Beacon-Screen
  if (btScreen == BT_BEACON) {
    rahmen(T("Beacon senden", "Send beacon"), "", T("ESC beenden", "ESC exit"));
    textLinks(bild, SCHRIFT_MITTEL, bt.beaconAn ? T("Beacon läuft", "Beacon running") : T("Aus", "Off"), 8, 52, f);
    textLinks(bild, SCHRIFT_KLEIN, "Name: Kruemel-ADV", 8, 78, inf);
    textLinks(bild, SCHRIFT_KLEIN, T("Sichtbar in BLE-Scannern,", "Visible in BLE scanners,"), 8, 96, f);
    textLinks(bild, SCHRIFT_KLEIN, T("z.B. nRF Connect am Handy.", "e.g. nRF Connect on a phone."), 8, 110, f);
    return;
  }

  // Fernbedienung (HID: Tastatur + Medien + Maus)
  if (btScreen == BT_FERN) {
    static const char *MODI_D[] = { "Präsentation", "Medien", "Maus-Wackler" };
    static const char *MODI_E[] = { "Presentation", "Media", "Mouse jiggler" };
    const char *const *MODI = sprache ? MODI_E : MODI_D;
    char r[8]; snprintf(r, sizeof r, "%d/3", fernModus + 1);
    rahmen(MODI[fernModus], r, T("Tab Modus wechseln  ESC beenden", "Tab change mode  ESC exit"));
    if (!bt.tasteVerbunden) {
      textLinks(bild, SCHRIFT_MITTEL, T("Warte auf Kopplung", "Waiting for pairing"), 8, 50, f);
      textLinks(bild, SCHRIFT_KLEIN, T("Am PC/Handy koppeln:", "Pair on PC/phone:"), 8, 76, inf);
      textLinks(bild, SCHRIFT_KLEIN, "\"Cardputer-ADV\"", 8, 92, f);
      return;
    }
    if (fernModus == 0) {
      textLinks(bild, SCHRIFT_MITTEL, T(". /  weiter", ". /  next"), 8, 48, f);
      textLinks(bild, SCHRIFT_MITTEL, T("; ,  zurück", "; ,  back"), 8, 70, f);
      textLinks(bild, SCHRIFT_KLEIN, T("Enter Start  B schwarz  E Ende", "Enter start  B black  E end"), 8, 92, inf);
    } else if (fernModus == 1) {
      textLinks(bild, SCHRIFT_MITTEL, T("Enter  Play/Pause", "Enter  play/pause"), 8, 48, f);
      textLinks(bild, SCHRIFT_KLEIN, T(", /  Titel zurück / vor", ", /  track back / next"), 8, 70, inf);
      textLinks(bild, SCHRIFT_KLEIN, T("; .  lauter / leiser   M stumm", "; .  louder / quieter   M mute"), 8, 88, inf);
    } else {
      stil::kachel(8, 33, W - 16, 28, 7, wackelAn ? stil::GEWAEHLT : stil::NORMAL);
      const char *st = wackelAn ? T("Wackelt (An)", "Jiggling (on)") : T("Aus", "Off");
      textLinks(bild, SCHRIFT_MITTEL, st, (W - textBreite(bild, SCHRIFT_MITTEL, st)) / 2, 55,
                wackelAn ? farbe().wahlText : f);
      char t[40];
      snprintf(t, sizeof t, T("Enter an/aus   %lu x bewegt", "Enter on/off   moved %lu x"), (unsigned long)wackelZahl);
      textLinks(bild, SCHRIFT_KLEIN, t, 8, 82, inf);
      textLinks(bild, SCHRIFT_KLEIN, T("1 Pixel hin und her alle 30 s.", "1 pixel back and forth every 30 s."), 8, 98, f);
    }
    if (fernLetzte.length()) textLinks(bild, SCHRIFT_KLEIN, (T("Gesendet: ", "Sent: ") + fernLetzte).c_str(), 8, 112, stil::farbton(stil::GRUEN));
    return;
  }

  // Tastatur-Screen (HID)
  if (btScreen == BT_TASTE) {
    rahmen(T("BLE-Tastatur", "BLE keyboard"), "", bt.tasteVerbunden ? T("Enter tippt   ESC beenden", "Enter types   ESC exit") : T("ESC beenden", "ESC exit"));
    if (!bt.tasteVerbunden) {
      textLinks(bild, SCHRIFT_MITTEL, T("Warte auf Kopplung", "Waiting for pairing"), 8, 50, f);
      textLinks(bild, SCHRIFT_KLEIN, T("Am PC/Handy koppeln:", "Pair on PC/phone:"), 8, 76, inf);
      textLinks(bild, SCHRIFT_KLEIN, "\"Cardputer-ADV\"", 8, 92, f);
    } else {
      textLinks(bild, SCHRIFT_MITTEL, T("Verbunden!", "Connected!"), 8, 50, f);
      textLinks(bild, SCHRIFT_KLEIN, bt.meldung.length() ? bt.meldung.c_str()
                : T("Enter = Text tippen", "Enter = type text"), 8, 78, inf);
      textLinks(bild, SCHRIFT_KLEIN, T("Text aus /badble/start.txt", "Text from /badble/start.txt"), 8, 96, f);
      textLinks(bild, SCHRIFT_KLEIN, T("(sonst Demo-Zeile).", "(else demo line)."), 8, 110, f);
    }
    return;
  }

  // ----- ab hier: btScreen == BT_SCAN -----
  // 1) GATT-Bericht (nach dem Verbinden) - scrollbar
  if (bt.zeigeGatt) {
    char pos[10] = "";
    if (!bt.gatt.empty())
      snprintf(pos, sizeof pos, "%d/%d", bt.gattOben + 1, (int)bt.gatt.size());
    rahmen(T("BT auslesen", "BT read"), pos, bt.meldung.length() ? bt.meldung.c_str()
           : T("; . blättern  S speichern  ESC", "; . scroll  S save  ESC"));
    for (int i = 0; i < BT_GATT_ZEILEN && bt.gattOben + i < (int)bt.gatt.size(); i++)
      textLinks(bild, SCHRIFT_KLEIN,
                btKuerzen(SCHRIFT_KLEIN, bt.gatt[bt.gattOben + i], W - 16).c_str(),
                8, 36 + i * 13, f);
    return;
  }

  // 2) Detail-Ansicht eines Geraets
  if (bt.details && !bt.liste.empty()) {
    const BtGeraet &g = bt.liste[bt.wahl];
    rahmen(btName(bt.wahl), "", bt.gattStart ? T("Verbinde ...", "Connecting ...") : T("C auslesen (GATT)  ESC", "C read (GATT)  ESC"));
    textLinks(bild, SCHRIFT_MITTEL, g.adresse.c_str(), 8, 50, f);
    textLinks(bild, SCHRIFT_KLEIN, (String(g.dbm) + " dBm   " + empfang(g.dbm)).c_str(), 8, 74, inf);
    if (g.herst.length())
      textLinks(bild, SCHRIFT_KLEIN, btKuerzen(SCHRIFT_KLEIN, T("Hersteller: ", "Maker: ") + g.herst, W - 16).c_str(), 8, 92, f);
    textLinks(bild, SCHRIFT_KLEIN, bt.gattStart ? T("Bitte warten ...", "Please wait ...") : T("C = verbinden & auslesen", "C = connect & read"), 8, 112, inf);
    return;
  }

  // 3) Geraeteliste
  if (bt.laeuft && !bt.dauerLog) {
    rahmen("Bluetooth", "", T("Suche läuft ...   ESC zurück", "Scanning ...   ESC back"));
    btRadar();
    return;
  }
  char pos[12] = "";
  if (bt.dauerLog) {
    snprintf(pos, sizeof pos, "%d", btLogZahl);
    rahmen("BT Wardriving", pos, gps.fix() ? T("GPS ok - speichert  ESC", "GPS ok - logging  ESC") : T("warte auf GPS-Fix  ESC", "waiting for GPS fix  ESC"));
  } else {
    if (!bt.liste.empty()) snprintf(pos, sizeof pos, "%d/%d", bt.wahl + 1, (int)bt.liste.size());
    rahmen("Bluetooth", pos, bt.laeuft ? T("Suche läuft ...", "Scanning ...") : T("R neu  Enter Details  ESC", "R rescan  Enter details  ESC"));
  }
  if (!bt.liste.empty()) liste(bt.liste.size(), bt.wahl, btName, btWert, IC_BT);
  else textLinks(bild, SCHRIFT_MITTEL, bt.laeuft ? T("Ich suche Geräte ...", "Scanning devices ...") : bt.fehler.length() ? bt.fehler.c_str()
                 : T("Nichts gefunden", "Nothing found"), 8, 74, f);
}

static void btTippen() {
  String p = sd.leseDatei("/badble/start.txt");
  if (!p.length()) p = "Hallo von KrümelOS!\n";
  bt.tippe(p);
  bt.meldung = T("Getippt.", "Typed.");
}

// ---- Wardriving im WiGLE-CSV-Format 1.6 (https://api.wigle.net/csvFormat.html) ----
// Eine Datei pro Fahrt unter /wardriving, angelegt beim ersten GPS-Fix.
// Zeit = GPS-Zeit (UTC, wie WiGLE es erwartet). Ohne Fix wird nichts
// geschrieben - das Netz wird dann beim naechsten Sehen mit Fix geloggt.
static String wigleNetzDatei, wigleBtDatei;

static bool wigleZeit(char *t, size_t n) {
  TinyGPSPlus &g = gps.daten;
  if (!g.date.isValid() || !g.time.isValid() || g.date.year() < 2025) return false;
  snprintf(t, n, "%04d-%02d-%02d %02d:%02d:%02d", g.date.year(), g.date.month(), g.date.day(),
           g.time.hour(), g.time.minute(), g.time.second());
  return true;
}

// Legt die Datei mit den zwei WiGLE-Kopfzeilen an (einmal pro Fahrt).
static bool wigleDatei(String &datei, const char *art) {
  if (datei.length()) return true;
  TinyGPSPlus &g = gps.daten;
  if (!g.date.isValid() || !g.time.isValid() || g.date.year() < 2025) return false;
  if (!sd.ordnerAnlegen("/wardriving")) return false;
  char p[64];
  snprintf(p, sizeof p, "/wardriving/%s_%04d%02d%02d_%02d%02d%02d.csv", art, g.date.year(), g.date.month(),
           g.date.day(), g.time.hour(), g.time.minute(), g.time.second());
  if (!sd.anhaengen(p, "WigleWifi-1.6,appRelease=KruemelOS " FW_VERSION ",model=Cardputer ADV,release=1.0,device=Cardputer ADV,"
                       "display=ST7789V2,board=ESP32-S3,brand=M5Stack,star=Sol,body=3,subBody=0")) return false;
  sd.anhaengen(p, "MAC,SSID,AuthMode,FirstSeen,Channel,Frequency,RSSI,CurrentLatitude,CurrentLongitude,"
                  "AltitudeMeters,AccuracyMeters,RCOIs,MfgrId,Type");
  datei = p;
  return true;
}

// CSV-Feld nach RFC 4180: in Anfuehrungszeichen, innere " verdoppelt.
static String csvFeld(const String &t) {
  String r = "\"";
  for (size_t i = 0; i < t.length(); i++) { if (t[i] == '"') r += '"'; r += t[i]; }
  return r + "\"";
}

// Breite, Laenge, Hoehe (ganze m), Genauigkeit (m). Die Genauigkeit ist eine
// Schaetzung aus HDOP x 5 m (uebliche Faustregel), das GPS liefert keine Meter.
static String wigleOrt() {
  TinyGPSPlus &g = gps.daten;
  char t[80];
  snprintf(t, sizeof t, "%.6f,%.6f,%d,%.1f", g.location.lat(), g.location.lng(),
           g.altitude.isValid() ? (int)lround(g.altitude.meters()) : 0,
           g.hdop.isValid() ? g.hdop.hdop() * 5.0 : 0.0);
  return t;
}

// AuthMode im Android-Stil wie im WiGLE-Beispiel ("[WPA2-EAP-CCMP][ESS]").
static const char *wigleSchutz(wifi_auth_mode_t s) {
  switch (s) {
    case WIFI_AUTH_OPEN:            return "[ESS]";
    case WIFI_AUTH_WEP:             return "[WEP][ESS]";
    case WIFI_AUTH_WPA_PSK:         return "[WPA-PSK][ESS]";
    case WIFI_AUTH_WPA2_PSK:        return "[WPA2-PSK][ESS]";
    case WIFI_AUTH_WPA_WPA2_PSK:    return "[WPA-PSK][WPA2-PSK][ESS]";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "[WPA2-EAP][ESS]";
    case WIFI_AUTH_WPA3_PSK:        return "[WPA3-SAE][ESS]";
    case WIFI_AUTH_WPA2_WPA3_PSK:   return "[WPA2-PSK][WPA3-SAE][ESS]";
    default:                        return "[ESS]";
  }
}

static std::vector<String> btGesehen;
static void btLogSchreiben() {
  char zeit[24];
  if (!gps.fix() || !wigleZeit(zeit, sizeof zeit) || !wigleDatei(wigleBtDatei, "bt")) return;
  const String ort = wigleOrt();
  for (const BtGeraet &g : bt.liste) {
    bool neu = true;
    for (const String &a : btGesehen) if (a == g.adresse) { neu = false; break; }
    if (!neu) continue;
    if (btGesehen.size() < 2000) btGesehen.push_back(g.adresse);
    btLogZahl++;
    String mfgr;                                          // Hersteller-ID dezimal (2 Bytes, little endian)
    if (g.herst.length() >= 4) {
      const long lo = strtol(g.herst.substring(0, 2).c_str(), nullptr, 16);
      const long hi = strtol(g.herst.substring(2, 4).c_str(), nullptr, 16);
      mfgr = String(lo | (hi << 8));
    }
    sd.anhaengen(wigleBtDatei.c_str(), g.adresse + "," + csvFeld(g.name) + ",Misc [LE]," + zeit + ",0,," +
                 String(g.dbm) + "," + ort + ",," + mfgr + ",BLE");
  }
}

static void btSpeichern() {
  const String p = sd.datei("/bt", "geraet", bt.gattText());
  bt.meldung = p.length() ? T("Gespeichert: ", "Saved: ") + p : T("SD-Karte prüfen", "Check SD card");
}

// ------------------------- Netzwerk-Tools ----------------------------
static std::vector<String> netzGesehen;   // schon geloggte APs (Wardriving)
static int netzLogZahl = 0;

static const char *netzMenuName(int i) { return sprache ? NETZ_MENU_TITEL_EN[i] : NETZ_MENU_TITEL[i]; }
static String netzMenuWert(int)        { return ""; }
static const char *netzHostName(int i) { static String s; s = netz.hosts[i]; return s.c_str(); }
static String netzHostWert(int)        { return ""; }
static const char *netzPortName(int i) {
  static String s;
  const int p = netz.offen[i];
  s = String(p);
  const char *d = WifiTools::dienst(p);
  if (d[0]) s += "  " + String(d);
  return s.c_str();
}
static String netzPortWert(int) { return ""; }

static void netzSeite() {
  const uint16_t f = farbe().text, inf = farbe().info;

  if (netzScreen == NETZ_MENU) {
    rahmen(T("Netzwerk-Tools", "Network tools"), "", T("Enter wählen   ESC zurück", "Enter select   ESC back"));
    if (wlan.verbunden()) {
      liste(2, netzMenuWahl, netzMenuName, netzMenuWert, IC_NONE, netzMenuIcon);
    } else {
      textLinks(bild, SCHRIFT_MITTEL, T("Erst mit WLAN", "Connect to Wi-Fi"), 8, 54, f);
      textLinks(bild, SCHRIFT_MITTEL, T("verbinden.", "first."), 8, 82, f);
    }
    return;
  }

  if (netzScreen == NETZ_SCAN) {
    char pos[16];
    if (netz.scanLaeuft) snprintf(pos, sizeof pos, "%d/254", netz.scanPos);
    else                 snprintf(pos, sizeof pos, "%d", (int)netz.hosts.size());
    rahmen(T("Geräte im Netz", "Network devices"), pos,
           netz.scanLaeuft ? T("Suche läuft ...", "Scanning ...") : T("Enter Ports  R neu  ESC", "Enter ports  R rescan  ESC"));
    if (!netz.hosts.empty())
      liste(netz.hosts.size(), netzWahl, netzHostName, netzHostWert, IC_NODES);
    else
      textLinks(bild, SCHRIFT_MITTEL,
                netz.scanLaeuft ? T("Ich prüfe ...", "Checking ...") : T("Niemand gefunden", "Nobody found"), 8, 62, f);
    return;
  }

  if (netzScreen == NETZ_PORT) {
    char pos[16];
    if (netz.portLaeuft) snprintf(pos, sizeof pos, "%d/%d", netz.portIdx, WifiTools::PORTE_N);
    else                 snprintf(pos, sizeof pos, T("%d offen", "%d open"), (int)netz.offen.size());
    rahmen(netz.portZiel.c_str(), pos, netz.portLaeuft ? T("Prüfe Ports ...", "Checking ports ...") : T("ESC zurück", "ESC back"));
    if (!netz.offen.empty())
      liste(netz.offen.size(), -1, netzPortName, netzPortWert, IC_NODES);
    else
      textLinks(bild, SCHRIFT_MITTEL,
                netz.portLaeuft ? T("Prüfe ...", "Checking ...") : T("Keine offen", "None open"), 8, 62, f);
    return;
  }

  // NETZ_LOG (Wardriving)
  rahmen("Wardriving", "", T("ESC beenden", "ESC exit"));
  char t[48];
  const bool fix = gps.fix();
  snprintf(t, sizeof t, T("%d Netze", "%d networks"), netzLogZahl);
  textLinks(bild, SCHRIFT_GROSS, t, 8, 54, f);
  if (fix) snprintf(t, sizeof t, "GPS ok: %.5f %.5f", gps.daten.location.lat(), gps.daten.location.lng());
  else     snprintf(t, sizeof t, T("Warte auf GPS-Fix ...", "Waiting for GPS fix ..."));
  textLinks(bild, SCHRIFT_KLEIN, t, 8, 78, fix ? stil::farbton(stil::GRUEN) : (uint16_t)0xFD20);
  textLinks(bild, SCHRIFT_KLEIN, fix ? T("Netze werden mit Ort gespeichert.", "Networks are saved with position.") : T("Ohne Fix wird nichts gespeichert.", "Without fix nothing is saved."), 8, 94, inf);
  const String d = wigleNetzDatei.length() ? wigleNetzDatei.substring(12) : String(T("(Datei beim ersten Fix)", "(file at first fix)"));
  textLinks(bild, SCHRIFT_KLEIN, d.c_str(), 8, 110, f);
}

// Wardriving: neue APs (noch nicht geloggte BSSID) im WiGLE-Format mitschreiben.
static void netzLogSchreiben() {
  char zeit[24];
  if (!gps.fix() || !wigleZeit(zeit, sizeof zeit) || !wigleDatei(wigleNetzDatei, "wlan")) return;
  const String ort = wigleOrt();
  for (const Netz &n : wlan.liste) {
    bool neu = true;
    for (const String &a : netzGesehen) if (a == n.bssid) { neu = false; break; }
    if (!neu) continue;
    if (netzGesehen.size() < 2000) netzGesehen.push_back(n.bssid);
    netzLogZahl++;
    String mac = n.bssid; mac.toLowerCase();
    const int frq = n.kanal == 14 ? 2484 : 2407 + n.kanal * 5;
    sd.anhaengen(wigleNetzDatei.c_str(), mac + "," + csvFeld(n.name) + "," + wigleSchutz(n.schutz) + "," +
                 zeit + "," + String(n.kanal) + "," + String(frq) + "," + String(n.dbm) + "," + ort + ",,,WIFI");
  }
}

static void wardrivingStarten() {
  wardriving = true; netzGesehen.clear(); netzLogZahl = 0; wigleNetzDatei = "";
  gps.starten(); wlan.starten();
  netzScreen = NETZ_LOG; seite = S_NETZ;
}

static void wardrivingBeenden() {
  wardriving = false;
  gps.beenden();
  wlan.beenden();
}

static const char *richtung8(float deg) {
  static const char *D[] = { "N", "NO", "O", "SO", "S", "SW", "W", "NW" };
  static const char *E[] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
  const int i = ((int)((deg + 22.5f) / 45.0f)) & 7;
  return T(D[i], E[i]);
}

// Schnell genug unterwegs, dass die GPS-Laufrichtung stimmt?
static bool kompFaehrt() {
  return gps.fix() && gps.daten.course.isValid() && gps.daten.course.age() < 2500 &&
         gps.daten.speed.isValid() && gps.daten.speed.kmph() >= 3.0f;
}

// Bewegungskompass: Nordreferenz kommt aus der GPS-Laufrichtung (nur in
// Bewegung), das Gyro dreht die Anzeige dazwischen und im Stehen weiter.
// Kein Magnetsensor -> im Stehen driftet es langsam. Laeuft auf der ganzen
// GPS-Seite mit, damit die Richtung beim Aufklappen mit K schon da ist.
static void kompassTakt() {
  imu.takt();                                   // ohne Sensor wirkungslos (Drehrate bleibt 0)
  const uint32_t now = millis();
  const float dt = (now - kompLetzt) / 1000.0f;
  kompLetzt = now;
  // Das Gyro zaehlt gegen den Uhrzeigersinn (von oben) positiv, der Kurs im
  // Uhrzeigersinn -> minus.
  if (kompRef && dt > 0 && dt < 1.0f) kompHeading -= imu.gierRate() * dt;
  // Nur wenn wirklich ein neuer GPS-Kurs da ist (1x je Sekunde): weich angleichen,
  // langsam zu Fuss springt der Kurs staerker als auf dem Rad.
  if (gps.daten.course.isUpdated() && kompFaehrt()) {
    const float kurs = gps.daten.course.deg();  // loescht isUpdated()
    if (!kompRef) { kompHeading = kurs; kompRef = true; }
    else {
      const float d = remainderf(kurs - kompHeading, 360.0f);      // kuerzester Weg, -180..180
      kompHeading += d * (gps.daten.speed.kmph() >= 8.0f ? 0.8f : 0.4f);
    }
  }
  while (kompHeading < 0)    kompHeading += 360.0f;
  while (kompHeading >= 360) kompHeading -= 360.0f;
}

static void gpsKompassZeichnen() {
  const uint16_t f = farbe().text;
  rahmen(T("Bewegungskompass", "Motion compass"), "", T("Back/ESC zurück", "Back/ESC: exit"));
  const int cx = 60, cy = 76, r = 38;
  stil::rund(cx, cy, r);
  // Fester Zeiger oben = Blickrichtung des Geraets, ausserhalb des Rings.
  bild.fillTriangle(cx - 5, cy - r - 9, cx + 5, cy - r - 9, cx, cy - r - 2, f);

  char t[24];
  if (!kompRef) {                               // noch nie eingenordet: sagen, woran es liegt
    const char *z1, *z2, *z3 = "";
    if (!gps.capDa()) {
      z1 = gps.wartet() ? T("Suche GPS ...", "Finding GPS ...") : T("Kein GPS", "No GPS found");
      z2 = gps.wartet() ? "" : T("Cap/Unit dran?", "Cap/unit on?");
    } else if (!gps.fix()) {
      snprintf(t, sizeof t, T("%d mit Signal", "%d with signal"), gps.mitSignal());
      z1 = T("Suche", "Searching"); z2 = T("Satelliten ...", "satellites ..."); z3 = t;
    } else {
      z1 = T("Lauf ein paar", "Walk a few"); z2 = T("Schritte zum", "steps to"); z3 = T("Einnorden.", "find north.");
    }
    textLinks(bild, SCHRIFT_KLEIN, z1, 114, 58, f);
    textLinks(bild, SCHRIFT_KLEIN, z2, 114, 76, f);
    textLinks(bild, SCHRIFT_KLEIN, z3, 114, 94, f);
    return;
  }

  // Himmelsrichtungen im Ring, nach aktueller Lage gedreht (Nord rot).
  static const char *LD[4] = { "N", "O", "S", "W" };
  static const char *LE[4] = { "N", "E", "S", "W" };
  for (int i = 0; i < 4; i++) {
    const float a = (i * 90.0f - kompHeading) * (float)PI / 180.0f;
    const char *b = T(LD[i], LE[i]);
    const int lx = cx + (int)lroundf(sinf(a) * (r - 9)) - textBreite(bild, SCHRIFT_KLEIN, b) / 2;
    const int ly = cy - (int)lroundf(cosf(a) * (r - 9)) + 4;
    textLinks(bild, SCHRIFT_KLEIN, b, lx, ly, i == 0 ? stil::farbton(stil::ROT) : f);
  }
  // Rote Nordnadel, endet vor dem N, damit der Buchstabe lesbar bleibt.
  const float an = (-kompHeading) * (float)PI / 180.0f;
  const int ex = cx + (int)lroundf(sinf(an) * 17), ey = cy - (int)lroundf(cosf(an) * 17);
  bild.drawLine(cx, cy, ex, ey, stil::farbton(stil::ROT));
  bild.fillCircle(ex, ey, 3, stil::farbton(stil::ROT));

  // Rechts: Blickrichtung + ob gerade genau (GPS) oder nur ungefaehr (Gyro).
  snprintf(t, sizeof t, "%s %d°", richtung8(kompHeading), (int)lroundf(kompHeading) % 360);
  textLinks(bild, SCHRIFT_MITTEL, t, 114, 54, f);
  if (kompFaehrt()) {
    snprintf(t, sizeof t, "%.0f km/h", gps.daten.speed.kmph());
    textLinks(bild, SCHRIFT_KLEIN, t, 114, 76, f);
    textLinks(bild, SCHRIFT_KLEIN, T("GPS: genau", "GPS: exact"), 114, 94, stil::farbton(stil::GRUEN));
  } else {
    textLinks(bild, SCHRIFT_KLEIN, imu.vorhanden ? T("Gyro: ungefähr", "Gyro: approx")
                                                 : T("letzte Richtung", "last heading"), 114, 76, stil::farbton(stil::WARN));
    textLinks(bild, SCHRIFT_KLEIN, T("kurz loslaufen", "walk to fix"), 114, 94, f);
  }
}

// Wasserwaage aus dem Beschleunigungssensor (absolut, ohne Drift).
static void waageSeite() {
  const uint16_t f = farbe().text, inf = farbe().info;
  rahmen(T("Wasserwaage", "Level"), "", T("Enter nullen  R Reset  Back/ESC", "Enter zero  R reset  Back/ESC"));
  if (!imu.vorhanden) {
    textLinks(bild, SCHRIFT_MITTEL, T("Kein Sensor", "No sensor"), 12, 52, inf);
    textLinks(bild, SCHRIFT_KLEIN, "I2C:", 12, 78, inf);
    textLinks(bild, SCHRIFT_KLEIN, imu.scanErgebnis.c_str(), 46, 78, f);
    textLinks(bild, SCHRIFT_KLEIN, "(0x68/0x69 = IMU)", 12, 98, inf);
    return;
  }
  const float nx = imu.neigungX() - waageNullX;
  const float ny = imu.neigungY() - waageNullY;
  const int cx = 60, cy = 72, r = 42;
  stil::rund(cx, cy, r);
  bild.drawCircle(cx, cy, 10, inf);                 // Mittenring (eben-Ziel)
  bild.drawFastHLine(cx - 5, cy, 11, inf);
  bild.drawFastVLine(cx, cy - 5, 11, inf);
  // Blase wandert wie bei der echten Waage zur hoeheren Seite; gruen wenn eben.
  // +Y zeigt zum oberen Rand, Display-y zaehlt nach unten -> minus.
  float px = nx * 3.0f, py = -ny * 3.0f;            // 3 Pixel je Grad
  const float weit = sqrtf(px * px + py * py), rand = r - 8;
  if (weit > rand) { px *= rand / weit; py *= rand / weit; }   // rund begrenzen, bleibt im Kreis
  const int bx = cx + (int)lroundf(px), by = cy + (int)lroundf(py);
  const bool eben = fabsf(nx) < 1.0f && fabsf(ny) < 1.0f;
  stil::scheibe(bx + 1, by + 2, 7, stil::SCHATTEN);
  if (eben) stil::scheibe(bx, by, 7, stil::GRUEN); else stil::scheibe(bx, by, 7, stil::SY, 6);
  stil::scheibe(bx - 2, by - 3, 1, stil::ANLICHT);
  if (k_grafik_t *g = mit.grafik(KB_WAAGE)) { g->a = lroundf(nx * 10); g->b = lroundf(ny * 10); g->w[0] = eben; }
  char t[16];                                       // auf 0,1 Grad, ohne "-0.0"
  snprintf(t, sizeof t, "%+.1f°", roundf(nx * 10) / 10 + 0.0f); textLinks(bild, SCHRIFT_MITTEL, t, 116, 56, f);
  snprintf(t, sizeof t, "%+.1f°", roundf(ny * 10) / 10 + 0.0f); textLinks(bild, SCHRIFT_MITTEL, t, 116, 82, f);
  if (eben) textLinks(bild, SCHRIFT_KLEIN, T("eben", "level"), 116, 104, stil::farbton(stil::GRUEN));
  if (waageNullX != 0 || waageNullY != 0)           // eigene Kalibrierung aktiv
    textRechts(bild, SCHRIFT_KLEIN, T("genullt", "zeroed"), W - 6, 104, inf);
}

static void minSek(char *t, size_t n, uint32_t sek) {
  snprintf(t, n, "%u:%02u", (unsigned)(sek / 60), (unsigned)(sek % 60));
}

// Solange noch gar keine GPS-Daten kommen: Hinweis zeichnen. true = nichts weiter zeigen.
static bool gpsFehltHinweis() {
  if (gps.capDa()) return false;
  const uint16_t f = farbe().text;
  if (gps.wartet()) textLinks(bild, SCHRIFT_MITTEL, T("Suche das GPS ...", "Finding GPS ..."), 8, 60, f);
  else {
    textLinks(bild, SCHRIFT_MITTEL, T("Kein GPS", "No GPS"), 94, 56, f);
    textLinks(bild, SCHRIFT_KLEIN, T("Cap aufstecken", "Attach the cap"), 94, 78, farbe().info);
    textLinks(bild, SCHRIFT_KLEIN, T("oder Grove-Unit", "or a Grove unit"), 94, 94, farbe().info);
    szene::art = szene::OHNE_GPS;
  }
  return true;
}

// Himmelsansicht: links der Himmel von unten gesehen (Mitte = senkrecht ueber
// dir, Rand = Horizont, Norden oben), rechts die Signalstaerke je Satellit.
static void gpsSatZeichnen() {
  const uint16_t f = farbe().text, inf = farbe().info;
  char t[32], pos[16] = "";
  const bool fix = gps.fix();
  if (!fix && gps.capDa()) minSek(pos, sizeof pos, gps.sucheSek());
  else if (fix && gps.daten.hdop.isValid() && gps.daten.hdop.hdop() > 0)
    snprintf(pos, sizeof pos, "~%d m", max(1, (int)(gps.daten.hdop.hdop() * 4 + 0.5)));
  rahmen(T("Satelliten", "Satellites"), pos, T("Back/ESC zurück", "Back/ESC: exit"));
  if (gps.fixNach) {
    char z[12]; minSek(z, sizeof z, gps.fixNach / 1000);
    snprintf(t, sizeof t, T("Fix nach %s", "Fix after %s"), z);
    fussStatus(t, inf);
  }
  if (gpsFehltHinweis()) return;

  // Farben je System: auf dem dunklen Himmel immer hell, rechts passend zum Thema.
  static const uint16_t HELL[Gps::SYS_N]   = { 0x07E0, 0x5DFF, 0xFB2C, 0xFFE0, 0xFFFF };
  static const uint16_t DUNKEL[Gps::SYS_N] = { 0x0400, 0x001F, 0xC000, 0x9A60, 0x4208 };
  const uint16_t *cb = farbWahl ? DUNKEL : HELL;

  // --- Himmel ---
  const int cx = 49, cy = 72, r = 42;
  const uint16_t linie = bild.color565(90, 110, 160);
  bild.fillCircle(cx, cy, r, 0x19CD);
  bild.drawFastHLine(cx - r, cy, 2 * r + 1, linie);
  bild.drawFastVLine(cx, cy - r, 2 * r + 1, linie);
  bild.drawCircle(cx, cy, r, f);
  bild.drawCircle(cx, cy, r * 2 / 3, linie);         // 30 Grad ueber dem Horizont
  bild.drawCircle(cx, cy, r / 3, linie);             // 60 Grad
  const char *hr[4] = { "N", T("O", "E"), "S", "W" };
  const int hx[4] = { cx, cx + r - 6, cx, cx - r + 7 }, hy[4] = { cy - r + 11, cy + 4, cy + r - 2, cy + 4 };
  for (int i = 0; i < 4; i++)
    textLinks(bild, SCHRIFT_KLEIN, hr[i], hx[i] - textBreite(bild, SCHRIFT_KLEIN, hr[i]) / 2, hy[i],
              i == 0 ? stil::farbton(stil::ROT) : (uint16_t)0xC618);

  // Nach Signal sortieren (starke zuerst), dabei nur aktuelle behalten.
  const Gps::Sat *o[Gps::SAT_MAX];
  int n = 0;
  bool hatGsa = false;
  for (int i = 0; i < gps.satZahl; i++) {
    const Gps::Sat &s = gps.sats[i];
    if (!Gps::frisch(s)) continue;
    hatGsa |= Gps::genutzt(s);
    int k = n++;
    while (k > 0 && o[k - 1]->snr < s.snr) { o[k] = o[k - 1]; k--; }
    o[k] = &s;
  }
  auto voll = [&](const Gps::Sat &s) { return hatGsa ? Gps::genutzt(s) : s.snr >= 25; };

  for (int i = n - 1; i >= 0; i--) {                 // schwache zuerst, starke liegen oben
    const Gps::Sat &s = *o[i];
    if (s.hoehe < 0 || s.azimut < 0) continue;       // Platz am Himmel noch unbekannt
    const float a = s.azimut * (float)PI / 180.0f, d = (90 - min((int)s.hoehe, 90)) / 90.0f * (r - 4);
    const int x = cx + (int)lroundf(sinf(a) * d), y = cy - (int)lroundf(cosf(a) * d);
    if (!s.snr)       bild.fillCircle(x, y, 1, 0x9D16);                                        // kein Empfang
    else if (voll(s)) { bild.fillCircle(x, y, 4, HELL[s.sys]); bild.drawCircle(x, y, 4, 0x0000); }
    else              { bild.fillCircle(x, y, 3, 0x19CD); bild.drawCircle(x, y, 3, HELL[s.sys]); }
  }

  // --- Signalbalken ---
  snprintf(t, sizeof t, T("Signal: %d von %d", "Signal: %d of %d"), gps.mitSignal(), n);
  textLinks(bild, SCHRIFT_KLEIN, t, 102, 40, f);
  const int x0 = 102, unten = 98, hoch = 50;         // 1 Pixel je dB-Hz
  for (int x = x0; x < W - 6; x += 4) bild.drawPixel(x, unten - 30, inf);   // ab hier gut (30 dB-Hz)
  for (int i = 0; i < n && i < 14 && o[i]->snr; i++) {
    const int h = constrain((int)o[i]->snr, 2, hoch), x = x0 + i * 9;
    if (voll(*o[i])) bild.fillRect(x, unten - h, 7, h, cb[o[i]->sys]);
    else             bild.drawRect(x, unten - h, 7, h, cb[o[i]->sys]);
  }
  bild.drawFastHLine(x0, unten, W - 8 - x0, inf);
  static const char *NAME[4] = { "GPS", "GAL", "GLO", "BDS" };
  int lx = x0;
  for (int i = 0; i < 4; i++) {
    textLinks(bild, SCHRIFT_KLEIN, NAME[i], lx, 112, cb[i]);
    lx += textBreite(bild, SCHRIFT_KLEIN, NAME[i]) + 5;
  }
}

static void zieleLaden() {
  if (zielGeladen) return;
  zielGeladen = true;
  for (int i = 0; i < ZIELE; i++) {
    char a[8], b[8]; snprintf(a, sizeof a, "zlat%d", i); snprintf(b, sizeof b, "zlon%d", i);
    zielLat[i] = speicher.getDouble(a, 0); zielLon[i] = speicher.getDouble(b, 0);
    zielDa[i] = zielLat[i] != 0 || zielLon[i] != 0;
  }
}
// S: aktuellen Standort als Ziel speichern (belegtes Ziel: zweimal S binnen 3 s).
static void zielSpeichern() {
  if (!gps.fix()) { gpsMeldung = T("Noch kein Standort", "No position yet"); return; }
  if (zielDa[zielWahl] && (!zielSAb || millis() - zielSAb > 3000)) {
    zielSAb = millis(); gpsMeldung = T("Nochmal S = ersetzen", "S again = replace"); return;
  }
  zielSAb = 0;
  zielLat[zielWahl] = gps.daten.location.lat(); zielLon[zielWahl] = gps.daten.location.lng();
  zielDa[zielWahl] = true; zielAngekommen = true;      // man steht ja gerade dort
  char a[8], b[8]; snprintf(a, sizeof a, "zlat%d", zielWahl); snprintf(b, sizeof b, "zlon%d", zielWahl);
  speicher.putDouble(a, zielLat[zielWahl]); speicher.putDouble(b, zielLon[zielWahl]);
  gpsMeldung = String(zielName(zielWahl)) + T(" gespeichert", " saved");
}
static void gpsZielZeichnen() {
  const Farben &F = farbe();
  zieleLaden();
  char t[32];
  snprintf(t, sizeof t, "%d/%d", zielWahl + 1, ZIELE);
  rahmen(zielName(zielWahl), t, gpsMeldung.length() ? gpsMeldung.c_str() : T("S hier speichern  Tab Ziel", "S save here  Tab target"));
  const int cx = 52, cy = 78, r = 40;
  if (!zielDa[zielWahl]) {
    textLinks(bild, SCHRIFT_MITTEL, T("Noch kein Ziel.", "No target yet."), 8, 56, F.text);
    textLinks(bild, SCHRIFT_KLEIN, T("Am Ziel (z.B. zu Hause)", "At the place (e.g. home)"), 8, 82, F.info);
    textLinks(bild, SCHRIFT_KLEIN, T("S drücken - fertig.", "press S - done."), 8, 98, F.info);
    return;
  }
  if (!gps.fix()) {
    textLinks(bild, SCHRIFT_MITTEL, T("Suche Standort ...", "Getting position ..."), 8, 60, F.text);
    textLinks(bild, SCHRIFT_KLEIN, T("Freier Himmel hilft.", "Open sky helps."), 8, 86, F.info);
    return;
  }
  const double la = gps.daten.location.lat(), lo = gps.daten.location.lng();
  const double d = entfernungM(la, lo, zielLat[zielWahl], zielLon[zielWahl]);
  const double b = peilungGrad(la, lo, zielLat[zielWahl], zielLon[zielWahl]);
  stil::rund(cx, cy, r);
  if (d < 15) {                                        // angekommen
    stil::scheibe(cx, cy, 14, stil::AN, 8);
    textLinks(bild, SCHRIFT_MITTEL, T("Da!", "Here!"), 100, 64, F.wahl);
    textLinks(bild, SCHRIFT_KLEIN, T("Du bist angekommen.", "You have arrived."), 100, 86, F.text);
    return;
  }
  // Mit eingenordetem Kompass zeigt der Pfeil in Laufrichtung relativ zum Geraet, sonst Norden oben.
  const float a = (float)((kompRef ? b - kompHeading : b) * PI / 180.0);
  auto P = [&](float w, float rr, int &x, int &y) { x = cx + (int)lroundf(sinf(w) * rr); y = cy - (int)lroundf(cosf(w) * rr); };
  int x0, y0, x1, y1, x2, y2, x3, y3;
  P(a, r - 5, x0, y0); P(a + 2.6f, r - 9, x1, y1); P(a - 2.6f, r - 9, x2, y2); P(a + PI, 8, x3, y3);
  bild.fillTriangle(x0, y0, x1, y1, x3, y3, F.wahl);
  bild.fillTriangle(x0, y0, x2, y2, x3, y3, F.wahl);
  if (!kompRef) textLinks(bild, SCHRIFT_KLEIN, "N", cx - 3, cy - r + 12, F.info);
  textLinks(bild, SCHRIFT_GROSS, entfernungText(d).c_str(), 100, 62, F.text);
  snprintf(t, sizeof t, "%s %d°", richtung8((float)b), (int)lround(b) % 360);
  textLinks(bild, SCHRIFT_MITTEL, t, 100, 88, F.text);
  textLinks(bild, SCHRIFT_KLEIN, kompRef ? T("Dem Pfeil folgen", "Follow the arrow")
                                          : T("Laufen = Kompass", "Walk = compass"), 100, 108, F.info);
}

static void gpsMenueSeite() {
  char pos[16] = "", t[24];
  if (gpsTrack) snprintf(pos, sizeof pos, "REC %d", gpsTrackN);
  rahmen("GPS", pos, "Enter  Back/ESC");
  kachelListe(GPSMENU_N, gpsMenueWahl, gpsMenueName, nullptr, IC_NONE, gpsMenuIcon);
  if (gps.fix()) fussStatus(T("Standort ok", "Position ok"), stil::farbton(stil::GRUEN));
  else if (gps.capDa()) {
    char z[12]; minSek(z, sizeof z, gps.sucheSek());
    snprintf(t, sizeof t, T("sucht %s", "searching %s"), z);
    fussStatus(t, farbe().info);
  }
}

static void gpsSeite() {
  if (gpsAnsicht == GA_MENUE)   { gpsMenueSeite(); return; }
  if (gpsAnsicht == GA_SAT)     { gpsSatZeichnen(); return; }
  if (gpsAnsicht == GA_KOMPASS) { gpsKompassZeichnen(); return; }
  if (gpsAnsicht == GA_ZIEL)    { gpsZielZeichnen(); return; }
  const uint16_t f = farbe().text;
  char t[40];
  char pos[16] = "";
  if (gpsTrack) snprintf(pos, sizeof pos, "REC %d", gpsTrackN);
  else if (gps.capDa() && !gps.fix()) minSek(pos, sizeof pos, gps.sucheSek());
  rahmen(T("Standort", "Position"), pos,
         gpsMeldung.length() ? gpsMeldung.c_str() : T("S Punkt  A Track  Back/ESC", "S point  A track  Back/ESC"));
  if (gpsFehltHinweis()) return;
  if (!gps.fix()) {
    // Fuer den Standort braucht es mindestens 4 Satelliten mit gutem Signal,
    // die blosse Zahl "in Sicht" sagt darueber nichts.
    const int gut = gps.mitSignal(30);
    textLinks(bild, SCHRIFT_MITTEL, T("Suche Standort ...", "Getting position ..."), 8, 50, f);
    snprintf(t, sizeof t, T("Signal: %d von %d", "Signal: %d of %d"), gps.mitSignal(), gps.sichtbar());
    textLinks(bild, SCHRIFT_MITTEL, t, 8, 74, f);
    snprintf(t, sizeof t, T("davon gut: %d (nötig: 4)", "good: %d (needed: 4)"), gut);
    textLinks(bild, SCHRIFT_KLEIN, t, 8, 94, f);
    textLinks(bild, SCHRIFT_KLEIN, gut < 4 ? T("Freier Himmel hilft.", "Open sky helps.")
                                           : T("Empfang gut, gleich da ...", "Good signal, almost there ..."), 8, 111, farbe().info);
    szene::art = szene::HIMMEL;
    szene::wert = min(gut, 4);
    snprintf(szene::text, sizeof szene::text, T("%d von 4 Satelliten", "%d of 4 satellites"), min(gut, 4));
    const int dran = millis() / 4000 % 3;                        // unten abwechselnd Tipp, Zahlen, Tasten
    if (gpsMeldung.length()) strlcpy(szene::klein, gpsMeldung.c_str(), sizeof szene::klein);
    else if (dran == 0) strlcpy(szene::klein, gut < 4 ? T("Freier Himmel hilft", "Open sky helps") : T("Gleich da ...", "Almost there ..."), sizeof szene::klein);
    else if (dran == 1) snprintf(szene::klein, sizeof szene::klein, T("%d von %d senden ein Signal", "%d of %d send a signal"), gps.mitSignal(), gps.sichtbar());
    else strlcpy(szene::klein, T("A Track   ESC zurück", "A track   ESC back"), sizeof szene::klein);
    return;
  }
  snprintf(t, sizeof t, T("Breite %.5f", "Lat %.5f"), gps.daten.location.lat());
  textLinks(bild, SCHRIFT_MITTEL, t, 8, 44, f);
  snprintf(t, sizeof t, T("Länge %.5f", "Lon %.5f"), gps.daten.location.lng());
  textLinks(bild, SCHRIFT_MITTEL, t, 8, 66, f);
  snprintf(t, sizeof t, "%.0f m   %.0f km/h", gps.daten.altitude.meters(), gps.daten.speed.kmph());
  textLinks(bild, SCHRIFT_MITTEL, t, 8, 88, f);
  // Satelliten + grobe Genauigkeit (HDOP * ~4 m je Satellit-Geometrie).
  if (gps.daten.hdop.isValid() && gps.daten.hdop.hdop() > 0)
    snprintf(t, sizeof t, "%u Sat   ~%d m", (unsigned)gps.daten.satellites.value(),
             (int)(gps.daten.hdop.hdop() * 4 + 0.5));
  else
    snprintf(t, sizeof t, "%u Sat", (unsigned)gps.daten.satellites.value());
  textLinks(bild, SCHRIFT_MITTEL, t, 8, 110, f);
}

static void gpsMerken() {
  if (!gps.fix()) { gpsMeldung = T("Noch kein Standort", "No position yet"); return; }
  char t[80], wann[24] = "";
  tm z;
  if (uhrzeit(z)) strftime(wann, sizeof wann, "%Y-%m-%d %H:%M:%S", &z);
  snprintf(t, sizeof t, "%s;%.6f;%.6f;%.1f", wann, gps.daten.location.lat(),
           gps.daten.location.lng(), gps.daten.altitude.meters());
  gpsMeldung = sd.anhaengen("/gps_punkte.csv", t) ? T("Gespeichert: gps_punkte.csv", "Saved: gps_punkte.csv") : T("SD-Karte fehlt oder voll", "SD card missing or full");
}

// Schliesst die laufende .gpx-Datei sauber ab (Schluss-Tags anhaengen).
static void gpsTrackBeenden() {
  if (!gpsTrack) return;
  sd.anhaengen(gpsTrackDatei.c_str(), "</trkseg></trk></gpx>");
  gpsTrack = false;
}

// Startet/stoppt die Strecken-Aufzeichnung als GPX-Datei unter /tracks.
static void gpsTrackUmschalten() {
  if (gpsTrack) {
    gpsTrackBeenden();
    gpsMeldung = T("Track gespeichert (", "Track saved (") + String(gpsTrackN) + T(" Pkt)", " pts)");
    return;
  }
  if (!gps.fix()) { gpsMeldung = T("Erst Satelliten-Fix abwarten", "Wait for satellite fix first"); return; }
  const String kopf =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    "<gpx version=\"1.1\" creator=\"KruemelOS\" xmlns=\"http://www.topografix.com/GPX/1/1\">\n"
    "<trk><name>Cardputer</name><trkseg>\n";
  gpsTrackDatei = sd.neuDatei("/tracks", "track", "gpx", kopf);
  if (!gpsTrackDatei.length()) { gpsMeldung = T("SD-Karte fehlt oder voll", "SD card missing or full"); return; }
  gpsTrack = true;
  gpsTrackN = 0;
  gpsTrackAb = 0;                              // sofort den ersten Punkt schreiben
  gpsMeldung = T("Aufnahme läuft", "Recording");
}

// Haengt (hoechstens alle 5 s) einen Trackpunkt an die laufende .gpx-Datei.
static void gpsTrackTakt() {
  if (!gpsTrack || !gps.fix() || millis() - gpsTrackAb < 5000) return;
  gpsTrackAb = millis();
  char zeile[160];
  if (gps.daten.date.isValid() && gps.daten.time.isValid())
    snprintf(zeile, sizeof zeile,
      "<trkpt lat=\"%.6f\" lon=\"%.6f\"><ele>%.1f</ele>"
      "<time>%04d-%02d-%02dT%02d:%02d:%02dZ</time></trkpt>",
      gps.daten.location.lat(), gps.daten.location.lng(), gps.daten.altitude.meters(),
      gps.daten.date.year(), gps.daten.date.month(), gps.daten.date.day(),
      gps.daten.time.hour(), gps.daten.time.minute(), gps.daten.time.second());
  else
    snprintf(zeile, sizeof zeile, "<trkpt lat=\"%.6f\" lon=\"%.6f\"><ele>%.1f</ele></trkpt>",
      gps.daten.location.lat(), gps.daten.location.lng(), gps.daten.altitude.meters());
  if (sd.anhaengen(gpsTrackDatei.c_str(), zeile)) gpsTrackN++;
}

static const Schrift RIESIG = { &fonts::DejaVu56, 41, 31, 4 };

static void uhrSeite() {
  const uint16_t f = farbe().text;
  static const char *TAGE_D[] = { "Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag" };
  static const char *TAGE_E[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
  const char *const *TAGE = sprache ? TAGE_E : TAGE_D;
  tm z;
  char t[40];
  rahmen(T("Uhr", "Clock"), "", T("ESC zurück", "ESC back"));
  if (!uhrzeit(z)) {
    textLinks(bild, SCHRIFT_MITTEL, T("Noch nicht gestellt", "Not set yet"), 8, 60, f);
    textLinks(bild, SCHRIFT_MITTEL, T("Geht per WLAN / GPS", "Set via Wi-Fi / GPS"), 8, 88, f);
    return;
  }
  strftime(t, sizeof t, "%H:%M", &z);
  textLinks(bild, RIESIG, t, (W - textBreite(bild, RIESIG, t)) / 2, 78, f);
  if (sprache) snprintf(t, sizeof t, "%s %d/%02d/%d", TAGE[z.tm_wday], z.tm_mon + 1, z.tm_mday, z.tm_year + 1900);
  else snprintf(t, sizeof t, "%s %02d.%02d.%d", TAGE[z.tm_wday], z.tm_mday, z.tm_mon + 1, z.tm_year + 1900);
  textLinks(bild, SCHRIFT_MITTEL, t, (W - textBreite(bild, SCHRIFT_MITTEL, t)) / 2, 102, f);
  if (weckerAn) {                                   // kleiner Hinweis, wenn der Wecker an ist
    snprintf(t, sizeof t, T("Wecker %02d:%02d", "Alarm %02d:%02d"), weckerH, weckerM);
    textLinks(bild, SCHRIFT_KLEIN, t, (W - textBreite(bild, SCHRIFT_KLEIN, t)) / 2, 117, farbe().info);
  }
  szene::art = szene::UHR;
  szene::tageszeit = szene::zeitVon(z.tm_mon, z.tm_hour * 60 + z.tm_min);
  strftime(szene::gross, sizeof szene::gross, "%H:%M", &z);
  if (sprache) snprintf(szene::text, sizeof szene::text, "%s %d/%02d", TAGE[z.tm_wday], z.tm_mon + 1, z.tm_mday);
  else         snprintf(szene::text, sizeof szene::text, "%s %02d.%02d.", TAGE[z.tm_wday], z.tm_mday, z.tm_mon + 1);
  if (weckerAn) snprintf(szene::klein, sizeof szene::klein, T("Wecker %02d:%02d   ESC zurück", "Alarm %02d:%02d   ESC back"), weckerH, weckerM);
  else          strlcpy(szene::klein, T("ESC zurück", "ESC back"), sizeof szene::klein);
}

static void uhrMenueSeite() {
  rahmen(T("Uhr", "Clock"), "", T("; . wählen  Enter öffnen  ESC zurück", "; . select  Enter open  ESC back"));
  kachelListe(UHRMENU_N, uhrMenueWahl, uhrMenueName, nullptr, IC_UHR);
}

// Wecker: grosse Weckzeit, beim Stellen ist das aktive Feld gelb hinterlegt.
static void weckerSeite() {
  const Farben &F = farbe();
  char t[8];
  rahmen(T("Wecker", "Alarm"), "", weckerEdit ? T("; . ändern  , / Feld  Enter ok  ESC", "; . change  , / field  Enter ok  ESC")
                                  : T("Enter stellen  W an/aus  ESC zurück", "Enter set  W on/off  ESC back"));
  const int hh = weckerEdit ? editH : weckerH, mm = weckerEdit ? editM : weckerM;
  char a[4], b[4];
  snprintf(a, sizeof a, "%02d", hh); snprintf(b, sizeof b, "%02d", mm);
  const int wa = textBreite(bild, RIESIG, a), wb = textBreite(bild, RIESIG, b), wd = textBreite(bild, RIESIG, ":");
  int x = (W - (wa + wd + wb + 8)) / 2;
  const int y = 82;
  for (int feld = 0; feld < 2; feld++) {
    const char *s = feld == 0 ? a : b;
    const int tw = feld == 0 ? wa : wb;
    const bool aktiv = weckerEdit && weckerFeld == feld;
    if (aktiv) stil::kachel(x - 4, y - 46, tw + 8, 52, 7, stil::GEWAEHLT);
    textLinks(bild, RIESIG, s, x, y, aktiv ? F.wahlText : F.text);
    x += tw + 4;
    if (feld == 0) { textLinks(bild, RIESIG, ":", x, y - 4, F.text); x += wd + 4; }
  }
  if (!weckerEdit) {                                // Status-Pille An/Aus
    const char *st = weckerAn ? T("An", "On") : T("Aus", "Off");
    statusFeld(st, W / 2 - 34, 92, 68, 22, weckerAn ? 1 : 0);
  }
  (void)t;
}

// Weltzeit: Uhrzeit anderer Staedte inkl. Sommerzeit (POSIX-TZ-Regeln der
// tz-Datenbank). Kurz die Zeitzone umstellen, umrechnen, zurueckstellen.
struct Stadt { const char *name; const char *tz; };
static const Stadt STAEDTE[] = {
  { "Los Angeles", "PST8PDT,M3.2.0,M11.1.0" },
  { "New York",    "EST5EDT,M3.2.0,M11.1.0" },
  { "Sao Paulo",   "<-03>3" },
  { "London",      "GMT0BST,M3.5.0/1,M10.5.0" },
  { "Berlin",      "CET-1CEST,M3.5.0,M10.5.0/3" },
  { "Kapstadt",    "SAST-2" },
  { "Moskau",      "MSK-3" },
  { "Dubai",       "<+04>-4" },
  { "Neu-Delhi",   "IST-5:30" },
  { "Bangkok",     "<+07>-7" },
  { "Peking",      "CST-8" },
  { "Tokio",       "JST-9" },
  { "Sydney",      "AEST-10AEDT,M10.1.0,M4.1.0/3" },
  { "Auckland",    "NZST-12NZDT,M9.5.0,M4.1.0/3" },
};
static const int STAEDTE_N = sizeof(STAEDTE) / sizeof(STAEDTE[0]);
static const char *weltName(int i) {
  if (sprache) switch (i) { case 5: return "Cape Town"; case 6: return "Moscow"; case 8: return "New Delhi";
                            case 10: return "Beijing"; case 11: return "Tokyo"; }
  return STAEDTE[i].name;
}
static String weltWert(int i) {
  const time_t jetzt = time(nullptr);
  tm hier, dort;
  localtime_r(&jetzt, &hier);
  setenv("TZ", STAEDTE[i].tz, 1); tzset();
  localtime_r(&jetzt, &dort);
  setenv("TZ", ZEITZONE, 1); tzset();
  char t[16];
  const int tag = (dort.tm_year - hier.tm_year) * 400 + (dort.tm_yday - hier.tm_yday);
  snprintf(t, sizeof t, "%02d:%02d%s", dort.tm_hour, dort.tm_min,
           tag > 0 ? " +1" : tag < 0 ? " -1" : "");
  return t;
}
static void weltzeitSeite() {
  tm z;
  char pos[8];
  snprintf(pos, sizeof pos, "%d/%d", weltWahl + 1, STAEDTE_N);
  rahmen(T("Weltzeit", "World clock"), pos, T("; . blättern  ESC zurück", "; . scroll  ESC back"));
  if (!uhrzeit(z)) {
    textLinks(bild, SCHRIFT_MITTEL, T("Uhr noch nicht gestellt", "Clock not set yet"), 8, 60, farbe().text);
    textLinks(bild, SCHRIFT_MITTEL, T("Geht per WLAN / GPS", "Set via Wi-Fi / GPS"), 8, 88, farbe().text);
    return;
  }
  liste(STAEDTE_N, weltWahl, weltName, weltWert, IC_UHR);
}

// USB-Speicher: SD-Karte haengt als Laufwerk am PC.
static String usbMeldung;
static void usbSeite() {
  const Farben &F = farbe();
  if (!usbSp.an) {
    rahmen(T("USB-Speicher", "USB drive"), "", T("ESC zurück", "ESC back"));
    textLinks(bild, SCHRIFT_MITTEL, usbMeldung.c_str(), 8, 62, F.text);
    return;
  }
  const bool ok = usbSp.verbunden();
  rahmen(T("USB-Speicher", "USB drive"), "", T("ESC beenden (startet neu)", "ESC exit (restarts)"));
  stil::mulde(8, 36, 50, 48, 10);
  stil::symbol(IC_SD, 33, 60, true);
  textLinks(bild, SCHRIFT_MITTEL, ok ? T("Verbunden", "Connected") : T("Warte auf PC ...", "Waiting for PC"), 68, 52, ok ? stil::farbton(stil::GRUEN) : F.text);
  textLinks(bild, SCHRIFT_KLEIN, T("SD-Karte = Laufwerk", "SD card = drive"), 68, 70, F.info);
  textLinks(bild, SCHRIFT_KLEIN, T("Vor dem Beenden am PC", "Before exiting, choose"), 8, 96, F.text);
  textLinks(bild, SCHRIFT_KLEIN, T("\"Auswerfen\" wählen!", "\"Eject\" on the PC!"), 8, 110, F.text);
}

// Klingel-Bild: ganzer Bildschirm, blinkt im Sekundentakt (ueber jeder Seite).
static void weckerBild() {
  const Farben &F = farbe();
  const bool an = (millis() / 500) % 2;
  const uint16_t hg = an ? F.wahl : F.hg, vg = an ? F.wahlText : F.text;
  bild.fillScreen(hg);
  char t[8];
  snprintf(t, sizeof t, "%02d:%02d", weckerH, weckerM);
  const char *titel = T("Wecker!", "Alarm!");
  textLinks(bild, SCHRIFT_GROSS, titel, (W - textBreite(bild, SCHRIFT_GROSS, titel)) / 2, 30, vg);
  textLinks(bild, RIESIG, t, (W - textBreite(bild, RIESIG, t)) / 2, 90, vg);
  const char *h = T("S schlummern 5 min   Taste aus", "S snooze 5 min   key off");
  textLinks(bild, SCHRIFT_KLEIN, h, (W - textBreite(bild, SCHRIFT_KLEIN, h)) / 2, 122, vg);
  szene::art = szene::WECKER;
  szene::wert = weckerH * 60 + weckerM;
  szene::wackelt = millis() - weckerPiep < 700;                    // ruettelt mit jedem Piepen
  // Die Stimmung folgt der Weckzeit: morgens Sonnenaufgang, sonst passend zum Tag.
  const bool frueh = weckerH >= 4 && weckerH < 11, abends = weckerH >= 17 || weckerH < 4;
  szene::tageszeit = frueh ? szene::MORGEN : !abends ? szene::TAG : weckerH >= 17 && weckerH < 21 ? szene::ABEND : szene::NACHT;
  strlcpy(szene::gross, t, sizeof szene::gross);
  strlcpy(szene::text, frueh ? T("Guten Morgen!", "Good morning!") : titel, sizeof szene::text);
  strlcpy(szene::klein, T("S 5 min schlummern   Taste aus", "S snooze 5 min   key off"), sizeof szene::klein);
}

static void weckerSpeichern() {
  speicher.putBool("wan", weckerAn);
  speicher.putInt("wh", weckerH);
  speicher.putInt("wm", weckerM);
}
static void weckerAus() {
  weckerKlingelt = false;
  ton.staerke = weckerTonVorher;
  helligkeitSetzen();
}
// Prueft jede Runde, ob es Zeit ist (oder das Schlummern vorbei), und piepst beim Klingeln.
static void weckerTakt(bool &neu) {
  if (weckerKlingelt) {
    if (millis() - weckerPiep >= 1200) { weckerPiep = millis(); ton.spielen(TON_PIEP); }
    if (millis() - weckerSeit > 5UL * 60 * 1000) weckerAus();   // nach 5 min von selbst still
    static uint32_t bildAb = 0;
    if (millis() - bildAb >= 90) { bildAb = millis(); neu = true; }  // Ruetteln bzw. Blinken
    return;
  }
  bool los = false;
  if (schlummerBis && (int32_t)(millis() - schlummerBis) >= 0) { schlummerBis = 0; los = true; }
  tm z;
  if (!los && weckerAn && uhrzeit(z) && z.tm_hour == weckerH && z.tm_min == weckerM) {
    const int k = z.tm_yday * 1440 + z.tm_hour * 60 + z.tm_min;
    if (k != weckerLetzt) { weckerLetzt = k; los = true; }
  }
  if (los) {
    weckerKlingelt = true; weckerSeit = millis(); weckerPiep = 0;
    weckerTonVorher = ton.staerke; ton.staerke = 2;              // laut, auch wenn Ton aus
    display.setBrightness(255);
    neu = true;
  }
}

// Bricht den Text einer Datei in Zeilen um (Umlaute bleiben ganz).
static void textOeffnen() {
  const String s = sd.textLesen();
  textZeilen.clear();
  textOben = 0;
  String zeile;
  int breite = 0;
  for (size_t i = 0; i < s.length();) {
    const size_t l = ((uint8_t)s[i] == 0xC3 && i + 1 < s.length()) ? 2 : 1;
    const String z = s.substring(i, i + l);
    i += l;
    if (z == "\n") { textZeilen.push_back(zeile); zeile = ""; breite = 0; continue; }
    const int b = textBreite(bild, schrift(), z.c_str());
    if (breite + b > W - 16) { textZeilen.push_back(zeile); zeile = ""; breite = 0; }
    zeile += z;
    breite += b;
  }
  if (zeile.length()) textZeilen.push_back(zeile);
  if (textZeilen.empty()) textZeilen.push_back(T("(leer)", "(empty)"));
  seite = S_TEXT;
}

static int textSichtbar() { return schriftWahl ? 3 : 4; }

static void textSeite() {
  char pos[12];
  snprintf(pos, sizeof pos, "%d/%d", textOben + 1, (int)textZeilen.size());
  rahmen("Text", pos, T("; . blättern   ESC zurück", "; . scroll   ESC back"));
  const int zeile = (H - KOPF - FUSS) / textSichtbar();
  for (int i = 0; i < textSichtbar() && textOben + i < (int)textZeilen.size(); i++)
    textLinks(bild, schrift(), textZeilen[textOben + i].c_str(), 8,
              KOPF + i * zeile + (zeile + schrift().gross) / 2, farbe().text);
}

// Bricht Text an Wortgrenzen um und zeichnet ihn mehrzeilig.
// Gibt das y der naechsten freien Zeile zurueck (nichts wird abgeschnitten).
static int textUmbruch(const Schrift &s, const String &text, int x, int y, uint16_t f) {
  const int maxB = W - x - 8;
  const int zh = s.gross + 7;
  String zeile, wort;
  for (int i = 0; i <= (int)text.length(); i++) {
    const char ch = (i < (int)text.length()) ? text[i] : ' ';
    if (ch == ' ') {
      const String test = zeile.length() ? zeile + " " + wort : wort;
      if (zeile.length() && textBreite(bild, s, test.c_str()) > maxB) {
        textLinks(bild, s, zeile.c_str(), x, y, f);
        y += zh;
        zeile = wort;
      } else {
        zeile = test;
      }
      wort = "";
    } else {
      wort += ch;
    }
  }
  if (zeile.length()) { textLinks(bild, s, zeile.c_str(), x, y, f); y += zh; }
  return y;
}

// Wie textUmbruch, zeigt aber nur die LETZTEN Zeilen, die zwischen y0 und y1
// passen (Auto-Scroll fuer lange Texte, z.B. den Morse-Mitschnitt).
static void textTail(const Schrift &s, const String &text, int x, int y0, int y1, uint16_t f) {
  const int maxB = W - x - 8;
  const int zh = s.gross + 6;
  std::vector<String> zeilen;
  String zeile, wort;
  for (int i = 0; i <= (int)text.length(); i++) {
    const char ch = (i < (int)text.length()) ? text[i] : ' ';
    if (ch == ' ') {
      const String test = zeile.length() ? zeile + " " + wort : wort;
      if (zeile.length() && textBreite(bild, s, test.c_str()) > maxB) { zeilen.push_back(zeile); zeile = wort; }
      else zeile = test;
      wort = "";
    } else wort += ch;
  }
  if (zeile.length()) zeilen.push_back(zeile);
  const int passen = max(1, (y1 - y0) / zh + 1);
  const int ab = max(0, (int)zeilen.size() - passen);
  int y = y0 + s.gross;
  for (int i = ab; i < (int)zeilen.size(); i++) { textLinks(bild, s, zeilen[i].c_str(), x, y, f); y += zh; }
}

static uint8_t nfcEmuState = 255;   // zuletzt angezeigter Emulations-Zustand
enum NfcFile : uint8_t { NF_AUS, NF_DATEI };   // Dump-Datei-Browser auf der NFC-Seite
static NfcFile nfcFile = NF_AUS;
// NFC-Startmenue: Lesen (NFC-A), Card Check, NFC-B, NFC-F, NFC-V (je eigener Eintrag).
enum NfcModus : uint8_t { NM_MENU, NM_LESEN, NM_CARD, NM_KRUEMEL, NM_B, NM_F, NM_V };   // Reihenfolge wie im Menue
static NfcModus nfcModus = NM_MENU;
static int  nfcMenuWahl = 0;
static bool nfcCcAuto = false;            // Card Check fuer die aufgelegte Karte schon gestartet
static const char *NFC_MENU_TITEL[] = { "Karte lesen", "Card Check", "Krümelfutter", "NFC-B Karten", "NFC-F FeliCa", "NFC-V ISO15693" };
static const int NFC_MENU_N = 6;
static const char *NFC_MENU_TITEL_EN[] = { "Read card", "Card Check", "Feed Krümel", "NFC-B cards", "NFC-F FeliCa", "NFC-V ISO15693" };
static const char *nfcMenuName(int i) { return sprache ? NFC_MENU_TITEL_EN[i] : NFC_MENU_TITEL[i]; }
static int nfcFileWahl = 0;
static bool nfcInfo = false;              // Detailseite offen (Anzeige eingefroren, Feld wird nicht abgefragt)
static int  nfcInfoAb = 0;
static const int NFC_INFO_ZEILEN = 2;
static bool nfcAndere() { return nfcModus >= NM_B; }
// Kruemel-Aufkleber: ein NTAG mit einem Link auf die KruemelOS-Seite, der auf #gurke oder
// #streicheln endet. So kann ihn auch jede Handy-App beschreiben, und das Handy oeffnet die Seite.
static const char *KRUEMEL_LINK = "https://andibcool.github.io/KruemelOS/#";
static const char *KRUEMEL_ART[] = { "gurke", "streicheln" };
static const char *kruemelTagName(int i) { return i == 0 ? T("Gurke", "Cucumber") : T("Streicheln", "Petting"); }
static bool nfcDumpOffen = false;         // Dump angefordert, Speichern steht noch aus
static bool nfcKMachen = false;           // Auswahl "Aufkleber machen" offen
static int  nfcKWahl = 0;
static bool nfcKGelesen = false;          // aufliegender Aufkleber wurde schon ausgewertet
static uint8_t nfcKVersuch = 0;
static String nfcKText;                   // Ergebnis zum aufliegenden Aufkleber
static bool nfcInhalt = false;            // Seite "Inhalt" offen (eingefroren wie nfcInfo)
static int  nfcInhaltAb = 0;
struct NfcZeile { bool kopf; String text; };
static std::vector<NfcZeile> nfcZeilen;
static bool nfcSchreib = false;           // Eingabe "Beschreiben" offen
static String nfcText, nfcTextMeldung;
static const int NFC_TEXT_MAX = 240;
static bool nfcPassZeigen = false;        // Seite "Inhalt": WLAN-Passwort eingeblendet
static bool nfcWlan = false;              // "Beschreiben": WLAN-Aufkleber statt Text
static bool nfcPassFeld = false, nfcOffenOk = false;
static String nfcSsid, nfcPass;
static bool nfcGespeichert = false;       // nfcPass stammt aus dem WLAN-Speicher: nur als Sternchen zeigen
static void nfcWlanVergessen() { nfcSsid = nfcPass = ""; nfcGespeichert = nfcWlan = nfcPassFeld = nfcOffenOk = false; }

// Text in Zeilen brechen: moeglichst am Leerzeichen, lange Links mitten im Wort.
static void nfcUmbrechen(const String &s, bool hart = false) {   // hart: Leerzeichen zaehlen mit (Passwort)
  String zeile;
  for (size_t i = 0; i < s.length();) {
    const size_t l = ((uint8_t)s[i] >= 0xC0 && i + 1 < s.length()) ? 2 : 1;   // Umlaute bleiben ganz
    const String z = s.substring(i, i + l);
    i += l;
    if (z == "\n") { nfcZeilen.push_back({ false, zeile }); zeile = ""; continue; }
    if (textBreite(bild, schrift(), (zeile + z).c_str()) > W - 18) {
      const int leer = z == " " || hart ? -1 : zeile.lastIndexOf(' ');
      const String rest = leer > 0 ? zeile.substring(leer + 1) : String("");
      nfcZeilen.push_back({ false, leer > 0 ? zeile.substring(0, leer) : zeile });
      zeile = rest;
      if (z == " " && !hart) continue;
    }
    zeile += z;
  }
  if (zeile.length()) nfcZeilen.push_back({ false, zeile });
}

// Ergebnis von nfc.inhalt in Zeilen umsetzen und die Seite oeffnen.
static void nfcInhaltZeilen() {
  nfcZeilen.clear();
  for (const auto &e : nfc.inhalt) {
    const char *k = T("Unbekannte Daten", "Unknown data");
    switch (e.art) {
      case ndeftext::LINK:    k = "Link"; break;
      case ndeftext::TELEFON: k = T("Telefon", "Phone"); break;
      case ndeftext::MAIL:    k = T("E-Mail", "Email"); break;
      case ndeftext::TEXT:    k = "Text"; break;
      case ndeftext::WLAN:    k = T("WLAN-Zugang, Netzname", "Wi-Fi access, network name"); break;
      case ndeftext::KONTAKT: k = T("Kontakt", "Contact"); break;
      case ndeftext::APP:     k = "App"; break;
      default: break;
    }
    nfcZeilen.push_back({ true, k });
    nfcUmbrechen(e.wert.empty() ? String(T("(leer)", "(empty)")) : String(e.wert.c_str()));
    if (e.art == ndeftext::WLAN) {
      nfcZeilen.push_back({ true, T("Passwort", "Password") });
      if (e.geheim.empty())   nfcUmbrechen(T("(ohne Passwort)", "(no password)"));
      else if (nfcPassZeigen) nfcUmbrechen(e.geheim.c_str(), true);
      else                    nfcUmbrechen("********");
    }
  }
  const char *h = nfc.inhaltErg == 2  ? T("Rest unlesbar oder beschädigt", "Rest unreadable or damaged")
                : nfc.inhaltErg == 0  ? T("Aufkleber ist leer.", "Sticker is empty.")
                : nfc.inhaltErg == -1 ? T("Nur NTAG/Ultralight lesbar.", "Only NTAG/Ultralight readable.")
                : nfc.inhaltErg == -2 ? T("Kein lesbarer Inhalt (kein NDEF).", "No readable content (no NDEF).")
                : nfc.inhaltErg == -3 ? T("Lesen fehlgeschlagen. Ruhig auflegen und nochmal I.", "Read failed. Hold still and press I again.")
                : nullptr;
  if (h) nfcUmbrechen(h);
}
static void nfcInhaltZeigen() {
  nfcPassZeigen = false; nfcInhaltAb = 0;
  nfcInhaltZeilen();
  nfcInhalt = true;
}
static bool nfcPassDa() {
  for (const auto &e : nfc.inhalt) if (!e.geheim.empty()) return true;
  return false;
}

static int nfcSichtbar() { return schriftWahl ? 3 : 4; }

static void nfcInhaltSeite() {
  const int n = nfcZeilen.size(), sicht = nfcSichtbar();
  rahmen(T("Inhalt", "Content"), "", nfcPassDa() ? (nfcPassZeigen ? T("P Passwort verbergen   ESC", "P hide password   ESC") : T("P Passwort zeigen   ESC", "P show password   ESC"))
         : n > sicht ? T("Hoch/Runter blättern   ESC", "Up/Down scroll   ESC") : T("ESC zurück", "ESC back"));
  const int zeile = (H - KOPF - FUSS) / sicht;
  for (int i = 0; i < sicht && nfcInhaltAb + i < n; i++) {
    const NfcZeile &e = nfcZeilen[nfcInhaltAb + i];
    const Schrift &s = e.kopf ? SCHRIFT_KLEIN : schrift();
    textLinks(bild, s, e.text.c_str(), 8, KOPF + i * zeile + (zeile + s.gross) / 2, e.kopf ? farbe().info : farbe().text);
  }
  stil::rollbalken(KOPF + 4, H - KOPF - FUSS - 7, nfcInhaltAb, sicht, n);
}

// Netzname und Passwort fuer einen WLAN-Aufkleber.
static void nfcWlanSeite() {
  rahmen(T("WLAN-Aufkleber", "Wi-Fi sticker"), "", nfcTextMeldung.length() ? nfcTextMeldung.c_str()
         : nfcPassFeld ? T("Enter schr.  Tab Text  Fn+ESC", "Enter write  Tab text  Fn+ESC")
                       : T("Enter weiter  Tab Text  Fn+ESC", "Enter next  Tab text  Fn+ESC"));
  auto feld = [](const char *name, String w, bool akt, int y) {
    if (akt) w += "_";
    while (w.length() > 1 && textBreite(bild, SCHRIFT_MITTEL, w.c_str()) > W - 16)
      do w.remove(0, 1); while (w.length() && ((uint8_t)w[0] & 0xC0) == 0x80);   // Umlaute bleiben ganz
    textLinks(bild, SCHRIFT_KLEIN, name, 8, y, akt ? farbe().wahl : farbe().info);
    textLinks(bild, SCHRIFT_MITTEL, w.c_str(), 8, y + 20, farbe().text);
  };
  feld(T("Netzname", "Network name"), nfcSsid, !nfcPassFeld, 42);
  feld(nfcGespeichert ? T("Passwort (gespeichert)", "Password (saved)") : T("Passwort", "Password"),
       nfcGespeichert ? String("********") : nfcPass, nfcPassFeld, 86);
}

static void nfcSchreibSeite() {
  if (nfcWlan) { nfcWlanSeite(); return; }
  char pos[12];
  snprintf(pos, sizeof pos, "%d/%d", (int)nfcText.length(), NFC_TEXT_MAX);
  rahmen(T("Schreiben", "Write"), pos, nfcTextMeldung.length() ? nfcTextMeldung.c_str()
         : T("Enter schr.  Tab WLAN  Fn+ESC", "Enter write  Tab Wi-Fi  Fn+ESC"));
  if (nfcText.length()) { textFeld(nfcText); return; }
  textLinks(bild, SCHRIFT_MITTEL, T("Link oder Text_", "Link or text_"), 8, 50, farbe().info);
  textUmbruch(SCHRIFT_KLEIN, T("Beispiele: www.beispiel.de, tel:0123456, mailto:name@beispiel.de",
                              "Examples: www.example.com, tel:0123456, mailto:name@example.com"), 8, 74, farbe().info);
}

// Alle Karteninfos: Bezeichnung klein, Wert gross darunter, 2 je Seite (lesbar).
static void nfcInfoSeite() {
  const int n = nfc.infos.size();
  char pos[12];
  snprintf(pos, sizeof pos, "%d/%d", nfcInfoAb / NFC_INFO_ZEILEN + 1, (n + NFC_INFO_ZEILEN - 1) / NFC_INFO_ZEILEN);
  rahmen(T("Karteninfo", "Card info"), pos, nfc.meldung.length() ? nfc.meldung.c_str()
         : T("Hoch/Runter  S sich.  ESC", "Up/Down  S save  ESC"));
  const int zeile = (H - KOPF - FUSS) / NFC_INFO_ZEILEN;
  for (int i = 0; i < NFC_INFO_ZEILEN && nfcInfoAb + i < n; i++) {
    const Nfc::Info &e = nfc.infos[nfcInfoAb + i];
    const int y = KOPF + i * zeile;
    textLinks(bild, SCHRIFT_KLEIN, e.name.c_str(), 8, y + 15, farbe().info);
    const Schrift &s = textBreite(bild, SCHRIFT_MITTEL, e.wert.c_str()) <= W - 18 ? SCHRIFT_MITTEL : SCHRIFT_KLEIN;
    textLinks(bild, s, e.wert.c_str(), 8, y + 35, farbe().text);
  }
  stil::rollbalken(KOPF + 4, H - KOPF - FUSS - 7, nfcInfoAb, NFC_INFO_ZEILEN, n);
}

// NFC-B / NFC-F / NFC-V: erkannte Karte (nur lesen).
static void nfcAndereSeite() {
  const uint16_t f = farbe().text, inf = farbe().info;
  const char *titel = nfcModus == NM_B ? "NFC-B" : nfcModus == NM_F ? "NFC-F" : "NFC-V";
  rahmen(titel, "", nfc.meldung.length() ? nfc.meldung.c_str()
         : nfc.andereDa ? T("Enter Infos  S sich.  ESC", "Enter info  S save  ESC") : T("ESC zurück", "ESC back"));
  if (!nfc.andereDa) {
    textLinks(bild, SCHRIFT_MITTEL, T("Karte dranhalten", "Hold card close"), 8, 50, f);
    textUmbruch(SCHRIFT_KLEIN,
      nfcModus == NM_B ? T("ISO 14443-B: manche Ausweise und Fahrkarten.", "ISO 14443-B: some ID cards and tickets.")
      : nfcModus == NM_F ? T("FeliCa: vor allem Karten aus Japan.", "FeliCa: mostly cards from Japan.")
      : T("ISO 15693: Bücherei, Skipass, Etiketten.", "ISO 15693: library, ski pass, labels."), 8, 76, inf);
    return;
  }
  textLinks(bild, SCHRIFT_KLEIN, nfcModus == NM_B ? T("Nummer (PUPI)", "Number (PUPI)")
            : nfcModus == NM_F ? T("Nummer (IDm)", "Number (IDm)") : T("Nummer (UID)", "Number (UID)"), 8, 42, inf);
  const Schrift &uf = textBreite(bild, SCHRIFT_GROSS, nfc.andereNr.c_str()) <= W - 16 ? SCHRIFT_GROSS
                    : textBreite(bild, SCHRIFT_MITTEL, nfc.andereNr.c_str()) <= W - 16 ? SCHRIFT_MITTEL : SCHRIFT_KLEIN;
  textLinks(bild, uf, nfc.andereNr.c_str(), 8, 64, f);
  textLinks(bild, SCHRIFT_KLEIN, T("Typ", "Type"), 8, 84, inf);
  const Schrift &tf = textBreite(bild, SCHRIFT_MITTEL, nfc.andereTyp.c_str()) <= W - 16 ? SCHRIFT_MITTEL : SCHRIFT_KLEIN;
  textLinks(bild, tf, nfc.andereTyp.c_str(), 8, 104, f);
}

// Kruemel mit Aufklebern fuettern und streicheln. W macht einen neuen Aufkleber.
static void nfcKruemelSeite() {
  const uint16_t f = farbe().text, inf = farbe().info;
  if (nfcKMachen) {
    rahmen(T("Aufkleber machen", "Make a sticker"), "", nfcTextMeldung.length() ? nfcTextMeldung.c_str()
           : T("Enter überschreibt ihn   ESC", "Enter overwrites it   ESC"));
    liste(2, nfcKWahl, kruemelTagName, nullptr, IC_BUDDY);
    return;
  }
  rahmen(T("Krümelfutter", "Feed Krümel"), "", nfc.meldung.length() ? nfc.meldung.c_str()
         : T("W Aufkleber machen   ESC", "W make a sticker   ESC"));
  if (nfcKText.length()) { textUmbruch(SCHRIFT_MITTEL, nfcKText, 8, 52, f); return; }
  textLinks(bild, SCHRIFT_MITTEL, T("Aufkleber auflegen", "Place a sticker"), 8, 52, f);
  textUmbruch(SCHRIFT_KLEIN, T("Krümel frisst die Gurke oder lässt sich streicheln. Noch keinen Aufkleber? Mit W aus einem NTAG machen.",
                              "Krümel eats the cucumber or enjoys being petted. No sticker yet? Press W to make one from an NTAG."), 8, 74, inf);
}
// Inhalt eines aufgelegten Aufklebers auswerten.
static void nfcKruemelInhalt() {
  if (nfc.inhaltErg == -3 && nfcKVersuch < 3) { nfcKVersuch++; nfcKGelesen = false; return; }   // verwackelt: nochmal
  int art = -1;
  for (const auto &e : nfc.inhalt)
    if (e.art == ndeftext::LINK)
      for (int i = 0; i < 2; i++) if (String(KRUEMEL_LINK) + KRUEMEL_ART[i] == e.wert.c_str()) art = i;
  nfc.inhalt.clear();
  if (art < 0) {
    nfcKText = nfc.inhaltErg == -3 ? T("Lesen fehlgeschlagen. Nochmal auflegen.", "Read failed. Place it again.")
                                   : T("Das ist kein Krümel-Aufkleber. Mit W kannst du einen machen.", "Not a Krümel sticker. Press W to make one.");
    return;
  }
  // Ab zu Kruemel: dort sieht man ihn fressen. Es gelten dieselben Grenzen wie bei den Tasten F und S.
  nfc.beenden(); nfcDumpOffen = false; nfcModus = NM_MENU;
  buddyRaum = raumFragen = false; kammer = K_AUS;
  seite = S_BUDDY;
  if (art == 0) buddy.fuettern(); else buddy.streicheln();
}

static void nfcSeite() {
  const uint16_t f = farbe().text, inf = farbe().info;
  if (!nfc.bereit) {
    rahmen("NFC", "", T("ESC zurück", "ESC back"));
    textUmbruch(SCHRIFT_MITTEL, nfc.meldung.length() ? nfc.meldung : String(T("Kein NFC-Cap gefunden", "No NFC cap found")), 8, 42, f);
    textUmbruch(SCHRIFT_KLEIN, T("Cap aufstecken, Gerät vorher aus.", "Attach cap with device off."), 8, 100, inf);
    return;
  }
  // Dump-Datei-Browser: gespeicherten Dump zum Schreiben (Taste K) auswaehlen.
  if (nfcFile == NF_DATEI) {
    char pos[12] = "";
    if (!flip.eintraege.empty()) snprintf(pos, sizeof pos, "%d/%d", nfcFileWahl + 1, (int)flip.eintraege.size());
    rahmen("NFC: /nfc", pos, flip.eintraege.empty() ? T("Keine Dateien  ESC", "No files  ESC")
                                                     : T("Enter laden  ESC hoch", "Enter load  ESC up"));
    if (!flip.eintraege.empty()) liste(flip.eintraege.size(), nfcFileWahl, flipEintragName, nullptr, IC_NONE, flipIcon);
    else textLinks(bild, SCHRIFT_KLEIN, T("Erst eine Karte mit D auslesen.", "First dump a card with D."), 8, 46, inf);
    return;
  }
  // Emulations-Modus: NTAG/Ultralight nachstellen, Lesegeraet dranhalten.
  if (nfc.emuAktiv) {
    rahmen("NFC Emulation", "", "ESC stop");
    textLinks(bild, SCHRIFT_MITTEL, nfc.dumpDatei ? T("Dump aus Datei", "Dump from file") : T("Emuliere Tag", "Emulating tag"), 8, 40, f);
    const Schrift &ue = textBreite(bild, SCHRIFT_MITTEL, nfc.emuUid.c_str()) <= W - 16
                        ? SCHRIFT_MITTEL : SCHRIFT_KLEIN;
    textLinks(bild, ue, nfc.emuUid.c_str(), 8, 62, f);
    textUmbruch(SCHRIFT_KLEIN, T("Typ: ", "Type: ") + nfc.emuTyp, 8, 84, inf);
    if (nfc.emuLeer()) textLinks(bild, SCHRIFT_KLEIN, T("Inhalt leer: Handy zeigt nichts", "Empty: phone shows nothing"), 8, 98, farbe().wahl);
    const char *zust = nfcEmuState == 4 ? T("Lesegerät hat Kontakt!", "Reader has contact!")
                     : nfc.emuGelesen   ? T("Wartet. Kontakt war da.", "Waiting. Contact was made.")
                     : T("Wartet auf Lesegerät", "Waiting for reader");
    textLinks(bild, SCHRIFT_KLEIN, zust, 8, 112, f);
    return;
  }
  // Startmenue: Karte lesen / Card Check
  if (nfcModus == NM_MENU) {
    rahmen("NFC", "", T("Enter wählen   ESC zurück", "Enter select   ESC back"));
    liste(NFC_MENU_N, nfcMenuWahl, nfcMenuName, nullptr, IC_NFC);
    return;
  }
  if (nfcSchreib) { nfcSchreibSeite(); return; }
  if (nfcInhalt) { nfcInhaltSeite(); return; }
  if (nfcInfo) { nfcInfoSeite(); return; }
  if (nfcModus == NM_KRUEMEL) { nfcKruemelSeite(); return; }
  if (nfcAndere()) { nfcAndereSeite(); return; }
  // Card Check: eigene Bankkarte - nur Netz, Name, letzte 4 Ziffern, Ablauf.
  // Nichts davon wird gespeichert; Karte weg = Anzeige weg.
  if (nfcModus == NM_CARD) {
    rahmen("Card Check", "", nfc.ccFertig ? T("C neu lesen  ESC zurück", "C read again  ESC back") : T("ESC zurück", "ESC back"));
    if (!nfc.karteDa || (!nfc.ccFertig && !nfc.ccStart && !(nfc.sak & 0x20))) {
      textLinks(bild, SCHRIFT_MITTEL, nfc.karteDa ? T("Keine Bankkarte", "No bank card") : T("Bankkarte auflegen", "Place bank card"), 8, 52, f);
      textLinks(bild, SCHRIFT_KLEIN, T("Zeigt Kartennetz, letzte 4 Ziffern", "Shows network, last 4 digits"), 8, 78, inf);
      textLinks(bild, SCHRIFT_KLEIN, T("und Ablaufdatum. Nichts wird", "and expiry date. Nothing is"), 8, 92, inf);
      textLinks(bild, SCHRIFT_KLEIN, T("gespeichert.", "saved."), 8, 106, inf);
      return;
    }
    if (!nfc.ccFertig) { textLinks(bild, SCHRIFT_MITTEL, T("Lese Karte ...", "Reading card ..."), 8, 60, f); return; }
    if (nfc.ccFehler.length() && !nfc.ccEnde4.length()) {
      textUmbruch(SCHRIFT_MITTEL, nfc.ccFehler, 8, 52, f);
      textUmbruch(SCHRIFT_KLEIN, T("Karte ruhig mittig auflegen, C drücken.", "Hold card centered, press C."), 8, 92, inf);
      return;
    }
    textLinks(bild, SCHRIFT_GROSS, nfc.ccNetz.c_str(), 8, KOPF + 22, farbe().wahl);
    if (nfc.ccLabel.length() && nfc.ccLabel != nfc.ccNetz)
      textLinks(bild, SCHRIFT_KLEIN, nfc.ccLabel.c_str(), 8, KOPF + 37, inf);
    textRechts(bild, SCHRIFT_KLEIN, T("nichts gespeichert", "nothing saved"), W - 8, KOPF + 37, inf);
    const String nr = "**** **** **** " + nfc.ccEnde4;
    textLinks(bild, SCHRIFT_MITTEL, nr.c_str(), 8, KOPF + 58, f);
    if (nfc.ccGueltig.length()) {
      textLinks(bild, SCHRIFT_KLEIN, T("gültig bis", "valid until"), 8, KOPF + 78, inf);
      textLinks(bild, SCHRIFT_MITTEL, nfc.ccGueltig.c_str(), 8 + textBreite(bild, SCHRIFT_KLEIN, T("gültig bis ", "valid until ")) + 4, KOPF + 79, f);
    }
    return;
  }
  const bool dumpDa = nfc.dumpSeiten > 4;   // haben wir etwas zum Klonen?
  const bool ntag   = nfc.karteDa && nfc.sak == 0;
  rahmen(T("NFC lesen", "NFC read"), "", nfc.meldung.length() ? nfc.meldung.c_str()
         : !nfc.karteDa ? T("ESC zurück", "ESC back")
         : nfc.sak != 0 ? T("Enter Infos  S sich.  ESC", "Enter info  S save  ESC")
         : dumpDa ? T("D ausl.  K klon.  E emul.  ESC", "D dump  K clone  E emul.  ESC") : T("S sich.  D ausl.  E emul.  ESC", "S save  D dump  E emul.  ESC"));
  if (!nfc.karteDa && nfc.dumpDatei) {       // geladener Dump: Herkunft klar zeigen
    const bool ok = !nfc.dumpFehler.length();
    textLinks(bild, SCHRIFT_MITTEL, T("Dump aus Datei", "Dump from file"), 8, 44, farbe().wahl);
    textLinks(bild, SCHRIFT_KLEIN, ok ? nfc.dumpUid.c_str() : nfc.dumpFehler.c_str(), 8, 62, f);
    textLinks(bild, SCHRIFT_KLEIN, ((ok ? nfc.dumpTyp + ", " : String("")) + nfc.dumpSeiten + T(" Seiten", " pages")).c_str(), 8, 76, f);
    textLinks(bild, SCHRIFT_KLEIN, ok ? T("E Emul.  I Inhalt  L andere", "E emul.  I content  L other") : T("I Inhalt   L andere Datei", "I content   L other file"), 8, 90, f);
    textLinks(bild, SCHRIFT_KLEIN, T("Karte auflegen: D oder K", "Place card: D or K"), 8, 104, f);
    return;
  }
  if (!nfc.karteDa) {
    textLinks(bild, SCHRIFT_MITTEL, T("Karte dranhalten", "Hold card close"), 8, 44, f);
    textLinks(bild, SCHRIFT_KLEIN, T("S Speichern    D Auslesen", "S save    D dump"), 8, 62, f);
    textLinks(bild, SCHRIFT_KLEIN, T("K Klonen    E Emulieren", "K clone    E emulate"), 8, 76, f);
    textLinks(bild, SCHRIFT_KLEIN, T("L Dump aus Datei laden", "L load dump from file"), 8, 90, f);
    textLinks(bild, SCHRIFT_KLEIN, T("I Inhalt zeigen    W Beschreiben", "I show content    W write"), 8, 104, f);
    return;
  }
  // Beginnt die UID mit 08, ist es eine Zufalls-Nummer (Ausweis/Bankkarte):
  // die wechselt bei jedem Lesen absichtlich - kein Fehler.
  const bool zufall = nfc.uid.startsWith("08");
  textLinks(bild, SCHRIFT_KLEIN, zufall ? T("Nummer (wechselt)", "Number (changes)") : T("Nummer (UID)", "Number (UID)"), 8, 38, inf);
  const Schrift &uf = textBreite(bild, SCHRIFT_GROSS, nfc.uid.c_str()) <= W - 16 ? SCHRIFT_GROSS
                    : textBreite(bild, SCHRIFT_MITTEL, nfc.uid.c_str()) <= W - 16 ? SCHRIFT_MITTEL : SCHRIFT_KLEIN;
  textLinks(bild, uf, nfc.uid.c_str(), 8, 59, f);
  const int y = textUmbruch(SCHRIFT_KLEIN, T("Typ: ", "Type: ") + nfc.typ, 8, 76, f);
  char t[32];
  snprintf(t, sizeof t, "ATQA %04X   SAK %02X", nfc.atqa, nfc.sak);
  // Letzte Zeile: Ergebnis von D/K/W, sonst ein Hinweis. Braucht der Typ zwei Zeilen,
  // hat das Ergebnis Vorrang vor der ATQA-Zeile.
  const bool platz = y + 16 + 3 <= H - FUSS;
  const bool ergebnis = nfc.klonFertig || nfc.dumpFertig || nfc.schreibFertig || nfc.emuMeldung.length();
  if (platz || !ergebnis) textLinks(bild, SCHRIFT_KLEIN, t, 8, y, inf);
  const int yh = platz ? y + 16 : y;
  if (!platz && !ergebnis) {
    /* kein Platz fuer den Hinweis */
  } else if (nfc.klonFertig) {
    String m = nfc.klonSeiten > 0 && nfc.klonSeiten < nfc.klonSoll
             ? String(T("Nur ", "Only ")) + nfc.klonSeiten + T(" von ", " of ") + nfc.klonSoll + T(" Seiten!", " pages!")
             : nfc.klonSeiten > 0 ? String(nfc.klonSeiten) + T(" Seiten geschrieben", " pages written")
             : nfc.klonSeiten == -1 ? T("Erst D auslesen", "Dump with D first")
             : nfc.klonSeiten == -2 ? T("Ziel kein NTAG", "Target not NTAG")
             : nfc.klonSeiten == -4 ? T("Ziel zu klein oder kein NTAG", "Target too small or not NTAG")
             : T("Schreiben fehlgeschlagen", "Write failed");
    textLinks(bild, SCHRIFT_KLEIN, m.c_str(), 8, yh, f);
  } else if (nfc.dumpFertig) {
    String m = nfc.dumpSeiten > 0 ? String(nfc.dumpSeiten) + T(" Seiten gelesen", " pages read")
             : nfc.dumpSeiten == -1 ? T("Nur NTAG/Ultralight lesbar", "Only NTAG/Ultralight readable")
             : T("Lesen fehlgeschlagen", "Read failed");
    textLinks(bild, SCHRIFT_KLEIN, m.c_str(), 8, yh, f);
  } else if (nfc.schreibFertig) {
    String m = nfc.schreibErg == 1 ? T("Geschrieben. I zeigt den Inhalt", "Written. I shows the content")
             : nfc.schreibErg == -4 ? T("Zu lang für diesen Aufkleber", "Too long for this sticker")
             : nfc.schreibErg == -1 ? T("Nur NTAG/Ultralight", "Only NTAG/Ultralight")
             : nfc.schreibErg == -2 ? T("Tag nicht NDEF-fähig", "Tag not NDEF capable")
             : T("Schreiben fehlgeschlagen", "Write failed");
    textLinks(bild, SCHRIFT_KLEIN, m.c_str(), 8, yh, f);
  } else if (nfc.emuMeldung.length()) {
    textLinks(bild, SCHRIFT_KLEIN, nfc.emuMeldung.c_str(), 8, yh, inf);
  } else if (nfc.dumpDatei && !nfc.dumpFehler.length()) {
    textLinks(bild, SCHRIFT_KLEIN, T("E emuliert Dump aus Datei", "E emulates dump from file"), 8, yh, farbe().wahl);
  } else if (zufall) {
    textLinks(bild, SCHRIFT_KLEIN, T("Bankkarte? -> Card Check", "Bank card? -> Card Check"), 8, yh, inf);
  } else if (nfc.sak != 0) {
    textLinks(bild, SCHRIFT_KLEIN, T("Klonen/Emul. nur bei NTAG", "Dump/clone/emul. NTAG only"), 8, yh, inf);
  } else {
    textLinks(bild, SCHRIFT_KLEIN, T("I Inhalt  W schr.  Enter Infos", "I content  W write  Enter info"), 8, yh, inf);
  }
}

static const char *funkBandName(int i) { return FUNK_BAND_TITEL[i]; }
static String funkBandWert(int)        { return ""; }
static const char *funkMenuName(int i) { return sprache ? FUNK_MENU_TITEL_EN[i] : FUNK_MENU_TITEL[i]; }
static String funkMenuWert(int)        { return ""; }

static void funkSeite() {
  const uint16_t f = farbe().text, inf = farbe().info;

  // 1) Band-Auswahl (passend zur Antenne) - vor dem Einschalten des Funks
  if (funkScreen == FUNK_BAND) {
    rahmen(T("Sub-GHz: Band", "Sub-GHz: band"), "", T("Enter wählen   ESC zurück", "Enter select   ESC back"));
    liste(3, funkBandWahl, funkBandName, funkBandWert, IC_SUBGHZ);
    return;
  }

  // 1b) Antenne-Abfrage vor dem Einschalten (schuetzt das Cap).
  if (funkScreen == FUNK_ANTENNE) {
    rahmen("Sub-GHz", FUNK_BAND_TITEL[funkBandWahl], T("J = ja   ESC zurück", "Y = yes   ESC back"));
    textLinks(bild, SCHRIFT_MITTEL, T("Ist die Antenne dran?", "Is the antenna on?"), 8, 56, f);
    char w[44];
    snprintf(w, sizeof w, T("Passende Antenne für %s!", "Matching antenna for %s!"), FUNK_BAND_TITEL[funkBandWahl]);
    textLinks(bild, SCHRIFT_KLEIN, w, 8, 84, f);
    textLinks(bild, SCHRIFT_KLEIN, T("Ohne Antenne geht das Cap", "Without antenna the cap"), 8, 104, inf);
    textLinks(bild, SCHRIFT_KLEIN, T("kaputt.", "gets damaged."), 8, 118, inf);
    return;
  }

  // Cap nicht gefunden
  if (!funk.bereit) {
    rahmen("Sub-GHz", "", T("ESC zurück", "ESC back"));
    textUmbruch(SCHRIFT_MITTEL, funk.meldung.length() ? funk.meldung : String(T("Kein CC1101-Cap", "No CC1101 cap")), 8, 52, f);
    textUmbruch(SCHRIFT_KLEIN, T("Cap aufstecken, Gerät vorher aus.", "Attach cap with device off."), 8, 104, inf);
    return;
  }

  // 2) Aktionsmenue (nach Bandwahl)
  if (funkScreen == FUNK_MENU) {
    rahmen("Sub-GHz", SubGhz::bandName(funk.band), T("Enter wählen   ESC Band", "Enter select   ESC band"));
    liste(FUNK_MENU_N, funkMenuWahl, funkMenuName, funkMenuWert, IC_NONE, funkMenuIcon);
    return;
  }

  // 2b) Datei-Browser (.sub von SD, mit Unterordnern)
  if (funkScreen == FUNK_FILE) {
    char pos[12] = "";
    if (!flip.eintraege.empty()) snprintf(pos, sizeof pos, "%d/%d", funkFileWahl + 1, (int)flip.eintraege.size());
    rahmen("Sub: /subghz", pos, funk.meldung.length() ? funk.meldung.c_str() : T("Enter senden  ESC hoch", "Enter send  ESC up"));
    if (!flip.eintraege.empty()) liste(flip.eintraege.size(), funkFileWahl, flipEintragName, nullptr, IC_NONE, flipIcon);
    else textLinks(bild, SCHRIFT_MITTEL, T("Leer (.sub in /subghz)", "Empty (.sub in /subghz)"), 8, 62, f);
    return;
  }

  // 3) Signalstärke (RSSI an fester Frequenz)
  if (funkScreen == FUNK_RSSI) {
    rahmen(T("Signalstärke", "Signal strength"), SubGhz::bandName(funk.band), T("R Peak zurück   ESC", "R reset peak   ESC"));
    char t[24];
    snprintf(t, sizeof t, "%.2f MHz", funk.freq);
    textLinks(bild, SCHRIFT_MITTEL, t, 8, 46, f);
    snprintf(t, sizeof t, "%d dBm", (int)funk.rssi);
    textRechts(bild, SCHRIFT_MITTEL, t, W - 8, 46, f);
    snprintf(t, sizeof t, T("Stärkstes: %d dBm", "Strongest: %d dBm"), (int)funk.rssiMax);
    textLinks(bild, SCHRIFT_KLEIN, t, 8, 61, inf);
    // Verlauf der letzten ~3 s (links alt, rechts jetzt). Skala RELATIV zum
    // Grundrauschen: Rauschen = flach unten, ein Sender ragt deutlich heraus.
    int lo = 0, hi = -200;
    for (int i = 0; i < SubGhz::VERLAUF; i++) {
      const int v = funk.verlauf[i];
      if (v <= -120) continue;                       // noch nicht gemessen
      if (v < lo) lo = v;
      if (v > hi) hi = v;
    }
    if (hi < lo) { lo = -110; hi = -80; }
    const int boden = lo - 2, decke = max(hi + 2, boden + 25);   // mind. 25 dB Hoehe
    const int x0 = 8, yb = 104, hmax = 36, bw = (W - 16) / SubGhz::VERLAUF;
    for (int i = 0; i < SubGhz::VERLAUF; i++) {
      if (funk.verlauf[i] <= -120) continue;
      const int h = constrain((funk.verlauf[i] - boden) * hmax / (decke - boden), 1, hmax);
      bild.fillRect(x0 + i * bw, yb - h, max(1, bw - 1), h, funk.verlauf[i] >= lo + 10 ? farbe().wahl : f);
    }
    bild.drawFastHLine(x0, yb, SubGhz::VERLAUF * bw, inf);
    snprintf(t, sizeof t, T("Rauschen %d dBm", "Noise %d dBm"), lo);
    textRechts(bild, SCHRIFT_KLEIN, t, W - 8, 61, inf);
    return;
  }

  // 4) Frequenz-Scanner (Spektrum ueber das Band)
  if (funkScreen == FUNK_SCAN) {
    char titel[24];
    snprintf(titel, sizeof titel, "%.0f-%.0f MHz", funk.scanStart, funk.scanEnd);
    rahmen("Scanner", titel, T("ESC zurück", "ESC back"));
    // Spektrum-Balken, Skala RELATIV zum Grundrauschen (leise = flach unten,
    // ein Sender = deutliche gelbe Spitze an seiner Frequenz).
    int lo = 0, hi = -200;
    for (int i = 0; i < SubGhz::BINS; i++) { lo = min(lo, (int)funk.spektrum[i]); hi = max(hi, (int)funk.spektrum[i]); }
    const int boden = lo - 2, decke = max(hi + 2, boden + 25);
    const int x0 = 6, yb = 100, hmax = 40;
    const int bw = (W - 12) / SubGhz::BINS;
    for (int i = 0; i < SubGhz::BINS; i++) {
      const int h = constrain((int)((funk.spektrum[i] - boden) * hmax / (decke - boden)), 1, hmax);
      bild.fillRect(x0 + i * bw, yb - h, bw - 1 > 0 ? bw - 1 : 1, h, funk.spektrum[i] >= lo + 10 ? farbe().wahl : f);
    }
    if (k_grafik_t *g = mit.grafik(KB_BALKEN)) {
      g->anzahl = SubGhz::BINS;
      for (int i = 0; i < SubGhz::BINS; i++) {
        g->w[i] = constrain((int)((funk.spektrum[i] - boden) * 100 / (decke - boden)), 0, 100);
        if (funk.spektrum[i] == hi && hi >= lo + 10) g->betont = i;
      }
    }
    bild.drawFastHLine(x0, yb, W - 12, inf);
    char pk[40];
    if (hi >= lo + 10) snprintf(pk, sizeof pk, T("Sender: %.2f MHz", "Signal: %.2f MHz"), funk.scanPeakF);
    else               snprintf(pk, sizeof pk, T("Kein Sender aktiv", "No signal active"));
    textLinks(bild, SCHRIFT_MITTEL, pk, 8, 46, f);
    snprintf(pk, sizeof pk, T("Spitze %d  Rauschen %d dBm", "Peak %d  Noise %d dBm"), funk.scanPeak, lo);
    textLinks(bild, SCHRIFT_KLEIN, pk, 8, 112, inf);
    return;
  }

  // 5) Aufnehmen & Senden
  if (funkScreen == FUNK_REC) {
    rahmen("Record & Send", SubGhz::bandName(funk.band),
           funk.kanten > 0 ? T("A neu  S senden  ESC", "A again  S send  ESC") : T("A aufnehmen  ESC", "A record  ESC"));
    char fr[20];
    snprintf(fr, sizeof fr, "%.2f MHz", funk.freq);
    textLinks(bild, SCHRIFT_KLEIN, fr, 8, 40, inf);
    if (funk.meldung.length())
      textLinks(bild, SCHRIFT_MITTEL, funk.meldung.c_str(), 8, 68, f);
    else if (funk.kanten > 0) {
      char m[28];
      snprintf(m, sizeof m, T("%d Flanken gespeichert", "%d edges stored"), funk.kanten);
      textLinks(bild, SCHRIFT_MITTEL, T("Aufnahme bereit", "Recording ready"), 8, 64, f);
      textLinks(bild, SCHRIFT_KLEIN, m, 8, 90, inf);
      textLinks(bild, SCHRIFT_KLEIN, T("S sendet sie (eigene Geräte!)", "S sends it (own devices!)"), 8, 108, inf);
    } else {
      textLinks(bild, SCHRIFT_MITTEL, T("A = aufnehmen", "A = record"), 8, 64, f);
      textLinks(bild, SCHRIFT_KLEIN, T("Sender dranhalten & drücken", "Hold remote close & press"), 8, 90, inf);
    }
    return;
  }
}

// Kleiner Kruemel aus einfachen Formen (fuers Menue, spart Sprite-RAM).
// x = linke Kante, y = obere Kante; rechts = Blickrichtung; schritt = Beinphase.
static void kruemelMini(int x, int y, bool rechts, int schritt) {
  const uint16_t koerper = 0xAB67;   // warmes Braun
  const uint16_t creme   = 0xF759;   // heller Bauchfleck
  const uint16_t dunkel  = 0x4142;   // Auge/Ohr/Beine

  // Beine (zwei Phasen, leichtes Trippeln)
  const int b = schritt & 1;
  bild.fillRect(x + 3,  y + 8, 2, 2 + b,       dunkel);
  bild.fillRect(x + 10, y + 8, 2, 2 + (1 - b), dunkel);
  // Koerper
  bild.fillRoundRect(x, y, 16, 9, 4, koerper);
  bild.fillRect(x + 6, y + 2, 5, 3, creme);     // Fellfleck
  // Kopf vorne in Laufrichtung
  const int kx = rechts ? x + 12 : x - 1;
  bild.fillRoundRect(kx, y + 1, 5, 7, 2, koerper);
  bild.fillRect(rechts ? x + 10 : x + 5, y - 1, 2, 2, dunkel);        // Ohr
  bild.fillRect(rechts ? kx + 3 : kx + 1, y + 3, 1, 1, dunkel);       // Auge
}

// Kuerzt einen Text, bis er in die Breite passt (mit ".." am Ende).
static String passend(const Schrift &s, const String &text, int breite) {
  if (textBreite(bild, s, text.c_str()) <= breite) return text;
  String t = text;
  while (t.length() > 1 && textBreite(bild, s, (t + "..").c_str()) > breite) t.remove(t.length() - 1);
  return t + "..";
}

// --- MP3-Player -------------------------------------------------------
// Oben unsere Statusleiste, darunter drei gerahmte Kaesten:
// links die Titelliste (scrollende Namen), rechts oben Equalizer + Zeit,
// rechts unten die Bedientasten grafisch. Zeichnet sich ~10x/s neu (loop()).
static void zweitMusik();
static void mp3Seite() {
  const Farben &f = farbe();
  const uint16_t PAN   = stil::farbton(stil::SCHWARZ);                 // schwarze Panels
  const uint16_t GRUEN = 0x07E0, GELB = 0xFFE0, ORANGE = 0xFD20;
  const uint16_t WEISS = 0xFFFF;
  const uint16_t GRAU  = bild.color565(150, 150, 190);
  const uint16_t GRAUD = bild.color565(40, 40, 78);

  // Statusleiste oben (Akku/WLAN/Uhr wie ueberall).
  char uhr[12] = ""; tm zt;
  if (uhrzeit(zt)) strftime(uhr, sizeof uhr, "%H:%M", &zt);
  rahmen(T("Musik", "Music"), uhr, "");
  if (!mp3.dateien.empty()) {                              // Zweitbildschirm: Titelliste + Player
    mit.liste(mp3.dateien.size(), mp3Wahl, [](int i) { return mp3.dateien[i].c_str(); }, nullptr, nullptr);
    if (mit.listeDa()) zweitMusik();
  }

  // === Linker Kasten: Titelliste ===
  // Breite der Titelliste ergibt sich aus dem Tastenkasten rechts: dessen
  // Beschriftungen (je Sprache verschieden lang) muessen ganz hineinpassen.
  const int kw = 18;                                        // Breite einer Tastenkappe
  const char *tListe = T("Liste", "List"), *tTitel = T("Titel", "Track");
  const char *tEnter = "Enter", *tLeer = T("Leer", "Space");
  const int bLinks  = max(textBreite(bild, SCHRIFT_KLEIN, tListe), textBreite(bild, SCHRIFT_KLEIN, tTitel));
  const int bRechts = max(textBreite(bild, SCHRIFT_KLEIN, tEnter), textBreite(bild, SCHRIFT_KLEIN, tLeer));
  const int rwSoll = 4 + kw + 2 + bLinks + 4 + kw + 2 + bRechts + 3;
  const int LX = 2, LY = KOPF + 2, LW = min(126, W - 6 - rwSoll), LH = H - LY - 2;
  bild.fillRect(LX, LY, LW, LH, PAN);
  bild.drawRect(LX, LY, LW, LH, ORANGE);
  const int innenX = LX + 4, innenW = LW - 8 - 4;   // 4 px fuer Scrollbalken rechts
  if (mp3.dateien.empty()) {
    textLinks(bild, SCHRIFT_MITTEL, T("Keine Musik", "No music"), LX + 6, LY + 24, GRUEN);
    textLinks(bild, SCHRIFT_KLEIN, T("Ordner /Musik auf", "Create folder /Musik"), LX + 6, LY + 46, GRAU);
    textLinks(bild, SCHRIFT_KLEIN, T("der SD anlegen.", "on the SD card."),   LX + 6, LY + 60, GRAU);
  } else {
    const int anzahl = mp3.dateien.size();
    const int zh = 16, zeilen = (LH - 6) / zh;        // groessere Schrift
    const int erste = constrain(mp3Wahl - zeilen / 2, 0, max(0, anzahl - zeilen));
    static int rollX = 0, rollWahl = -1;
    if (mp3Wahl != rollWahl) { rollWahl = mp3Wahl; rollX = 0; }   // Auswahl gewechselt: zuruecksetzen
    for (int i = 0; i < zeilen && erste + i < anzahl; i++) {
      const int nr = erste + i, ry = LY + 3 + i * zh;
      const bool gewaehlt = (nr == mp3Wahl);
      const bool spielt = mp3.belegt && nr == mp3.aktuell;
      if (gewaehlt) bild.fillRect(LX + 2, ry, LW - 4, zh - 1, GRAUD);
      const uint16_t tf = gewaehlt ? WEISS : GRUEN;
      const String voll = (spielt ? ">" : " ") + mp3.dateien[nr];
      const int breite = textBreite(bild, SCHRIFT_MITTEL, voll.c_str());
      if (gewaehlt && breite > innenW) {              // ausgewaehlten langen Namen scrollen
        rollX += 2;
        if (rollX > breite - innenW + 20) rollX = -10;
        bild.setClipRect(innenX, ry, innenW, zh);
        textLinks(bild, SCHRIFT_MITTEL, voll.c_str(), innenX - max(0, rollX), ry + zh - 4, tf);
        bild.clearClipRect();
      } else {
        textLinks(bild, SCHRIFT_MITTEL, passend(SCHRIFT_MITTEL, voll, innenW).c_str(), innenX, ry + zh - 4, tf);
      }
    }
    // Scrollbalken rechts im Kasten.
    bild.fillRect(LX + LW - 5, LY + 2, 3, LH - 4, GRAUD);
    if (anzahl > zeilen) {
      const int th = max(10, (LH - 4) * zeilen / anzahl);
      const int ty = LY + 2 + (LH - 4 - th) * erste / max(1, anzahl - zeilen);
      bild.fillRect(LX + LW - 5, ty, 3, th, GRAU);
    }
  }

  // === Rechter Kasten oben: Equalizer + Zeit ===
  const int RX = LX + LW + 2, RW = W - RX - 2;
  const int EY = KOPF + 2, EH = 48;
  bild.fillRect(RX, EY, RW, EH, PAN);
  bild.drawRect(RX, EY, RW, EH, GRUEN);
  // Zeit gross.
  const uint32_t sek = mp3.belegt ? mp3.posMs / 1000 : 0;
  char zeit[8]; snprintf(zeit, sizeof zeit, "%lu:%02lu", (unsigned long)(sek / 60), (unsigned long)(sek % 60));
  textLinks(bild, SCHRIFT_GROSS, zeit, RX + 5, EY + 20, GRUEN);
  const char *zust = !mp3.belegt ? (mp3.nichtSpielbar ? T("FEHLER", "ERROR") : "STOP") : mp3.pause ? "PAUSE" : "PLAY";
  textRechts(bild, SCHRIFT_KLEIN, zust, RX + RW - 4, EY + 12, GELB);
  // Spektrum (Winamp-Flackern; kein echtes FFT).
  static uint8_t spec[16];
  const bool laeuft = mp3.belegt && !mp3.pause;
  const int balken = (RW - 10) / 6;
  for (int i = 0; i < balken && i < 16; i++) {
    if (laeuft) spec[i] = random(1, 6);
    else if (!mp3.belegt) spec[i] = 0;
    for (int j = 0; j < spec[i]; j++)
      bild.fillRect(RX + 5 + i * 6, EY + EH - 4 - j * 4, 4, 3, j >= 4 ? ORANGE : GRUEN);
  }

  // === Rechter Kasten unten: Bedientasten grafisch ===
  // Pfeiltasten: Pfeile auf der Kappe, daneben die Funktion (Liste/Titel).
  // Play/Stop/Lautstaerke: Symbol auf der Kappe, daneben die Taste.
  const int CY = EY + EH + 2, CH = H - CY - 2;
  bild.fillRect(RX, CY, RW, CH, PAN);
  bild.drawRect(RX, CY, RW, CH, GELB);
  const int khh = 14, rh = CH / 3;
  const int sp0 = RX + 4, sp1 = sp0 + kw + 2 + bLinks + 4;

  // Graue Tastenkappe mit Text rechts daneben.
  auto kappe = [&](int x, int y, const char *taste) {
    bild.fillRoundRect(x, y, kw, khh, 3, GRAU);
    textLinks(bild, SCHRIFT_KLEIN, taste, x + kw + 2, y + khh - 3, WEISS);
  };
  auto listeSym = [&](int x, int y) {              // Liste hoch/runter
    bild.fillTriangle(x + kw/2, y + 2, x + kw/2 - 3, y + 6, x + kw/2 + 3, y + 6, PAN);
    bild.fillTriangle(x + kw/2, y + khh - 2, x + kw/2 - 3, y + khh - 6, x + kw/2 + 3, y + khh - 6, PAN);
  };
  auto titelSym = [&](int x, int y) {              // voriger/naechster Titel
    bild.fillTriangle(x + 2, y + khh/2, x + 6, y + khh/2 - 4, x + 6, y + khh/2 + 4, PAN);
    bild.fillTriangle(x + kw - 3, y + khh/2, x + kw - 7, y + khh/2 - 4, x + kw - 7, y + khh/2 + 4, PAN);
  };
  auto playSym = [&](int x, int y) {               // Play/Pause: Dreieck + zwei Balken
    bild.fillTriangle(x + 3, y + 3, x + 3, y + khh - 4, x + 8, y + khh/2, PAN);
    bild.fillRect(x + 10, y + 3, 2, khh - 6, PAN);
    bild.fillRect(x + 13, y + 3, 2, khh - 6, PAN);
  };
  auto stopSym  = [&](int x, int y) { bild.fillRect(x + kw/2 - 3, y + khh/2 - 3, 6, 6, PAN); };
  auto minusSym = [&](int x, int y) { bild.fillRect(x + kw/2 - 4, y + khh/2 - 1, 8, 3, PAN); };
  auto plusSym  = [&](int x, int y) { minusSym(x, y); bild.fillRect(x + kw/2 - 1, y + khh/2 - 4, 3, 9, PAN); };

  int ry = CY + 3;
  kappe(sp0, ry, tListe);  listeSym(sp0, ry);       // Pfeile hoch/runter: Liste
  kappe(sp1, ry, tEnter);  playSym(sp1, ry);        // Enter: Abspielen / Pause
  ry += rh;
  kappe(sp0, ry, tTitel);  titelSym(sp0, ry);       // Pfeile links/rechts: Titel
  kappe(sp1, ry, tLeer);   stopSym(sp1, ry);        // Leertaste: Stop
  ry += rh;
  kappe(sp0, ry, "]");     minusSym(sp0, ry);       // leiser
  kappe(sp1, ry, "\\");    plusSym(sp1, ry);        // lauter
}

// --- Datei-Transfer per Web-GUI --------------------------------------
// Zwei Aktionen, die sich je nach Zustand umschalten: Laeuft der Server im
// jeweiligen Modus, steht dort "stoppen" - sonst "starten".
static const int WEB_AKTION_N = 2;
static const char *webAktion(int i) {
  static String s;
  if (i == 0) s = (web.laeuft && web.modus == WebDatei::NETZWERK) ? T("Netzwerk: stoppen", "Network: stop") : T("Im Netzwerk starten", "Start on network");
  else        s = (web.laeuft && web.modus == WebDatei::HOTSPOT)  ? T("Hotspot: stoppen", "Hotspot: stop")  : T("Hotspot starten", "Start hotspot");
  return s.c_str();
}

static void webSeite() {
  const Farben &f = farbe();
  rahmen(T("Dateien (Web)", "Files (web)"), web.laeuft ? T("an", "on") : T("aus", "off"), T("; . wählen  Enter  ESC zurück", "; . select  Enter  ESC back"));

  // Aktionsliste oben (kompakt).
  const int zh = 15;
  for (int i = 0; i < WEB_AKTION_N; i++) {
    const int y = KOPF + 2 + i * zh;
    const bool gewaehlt = (i == webWahl);
    if (gewaehlt) stil::kachel(3, y, W - 6, zh - 1, 5, stil::GEWAEHLT);
    textLinks(bild, SCHRIFT_KLEIN, webAktion(i), 10, y + zh - 4, gewaehlt ? f.wahlText : f.text);
  }

  // Statusfeld unten.
  const int sy = KOPF + 2 + WEB_AKTION_N * zh + 4;
  if (web.laeuft) {
    const char *art = web.modus == WebDatei::HOTSPOT ? "Hotspot" : T("Netzwerk", "Network");
    textLinks(bild, SCHRIFT_KLEIN, (String(art) + T(" aktiv:", " active:")).c_str(), 8, sy + 10, stil::farbton(stil::GRUEN));
    textLinks(bild, SCHRIFT_MITTEL, web.meldung.c_str(), 8, sy + 26, f.text);
    if (web.modus == WebDatei::HOTSPOT)
      textLinks(bild, SCHRIFT_KLEIN, (String("WLAN ") + web.apName + "  Pw " + web.apPass).c_str(), 8, sy + 40, f.info);
    textLinks(bild, SCHRIFT_KLEIN, (String("Login: ") + web.webBenutzer + " / " + web.apPass).c_str(),
              8, web.modus == WebDatei::HOTSPOT ? sy + 52 : sy + 42, f.info);
  } else {
    textLinks(bild, SCHRIFT_KLEIN, T("Aus. Startet nur, wenn du es einschaltest.", "Off. Only starts when you turn it on."), 8, sy + 10, f.info);
    textLinks(bild, SCHRIFT_KLEIN, T("Netzwerk: erst im WLAN-Menü verbinden.", "Network: connect in Wi-Fi menu first."), 8, sy + 24, f.info);
  }
}

// --- Audio Lab -------------------------------------------------------
// Untermenue + Analyzer (Schritt 1). Weitere Werkzeuge folgen als eigene
// alScreen-Faelle. Das Mikro liefert die Daten (audioLab), hier nur Anzeige.
static void analyzerZeichnen() {
  const Farben &f = farbe();
  if (!audioLab.aktiv) {                       // waehrend MP3-Stopp + Warmup
    textLinks(bild, SCHRIFT_MITTEL, T("Mikrofon startet ...", "Microphone starting ..."), 8, KOPF + 36, f.info);
    return;
  }
  // Kopfzeile: Pegel + gleitender Mittelwert + Frequenzspitze (numerisch).
  char z[48];
  const int proz = (int)lroundf(audioLab.pegel * 100);
  const int mproz = (int)lroundf(audioLab.mittel * 100);
  snprintf(z, sizeof z, T("Pegel %d%%  O %d%%", "Level %d%%  Ø %d%%"), proz, mproz);
  textLinks(bild, SCHRIFT_KLEIN, z, 6, KOPF + 10, f.text);
  if (audioLab.spitzeMag > 0.0008f) {
    snprintf(z, sizeof z, T("Spitze %d Hz", "Peak %d Hz"), (int)lroundf(audioLab.spitzeHz()));
    textRechts(bild, SCHRIFT_KLEIN, z, W - 6, KOPF + 10, f.wahl);
  } else {
    textRechts(bild, SCHRIFT_KLEIN, T("leise", "quiet"), W - 6, KOPF + 10, f.info);
  }

  // Wellenform (auto-skaliert auf den Spitzenwert, damit immer sichtbar).
  const int wy = KOPF + 30, wh = 26, mid = wy + wh / 2;
  bild.drawFastHLine(6, mid, W - 12, f.info);
  const float sp = audioLab.peak > 0.002f ? audioLab.peak * 32768.0f : 32768.0f;
  int px = 6, py = mid;
  for (int i = 0; i < AudioLab::N; i++) {
    const int x = 6 + i * (W - 12) / AudioLab::N;
    int y = mid - (int)lroundf(audioLab.roh[i] / sp * (wh / 2 - 1));
    y = constrain(y, wy, wy + wh - 1);
    if (i) bild.drawLine(px, py, x, y, f.wahl);
    px = x; py = y;
  }

  // Spektrum (Balken, Bin 2..127). Peak-Bin hervorgehoben.
  const int sybas = H - FUSS - 2, sh = 42;
  bild.drawFastHLine(6, sybas + 1, W - 12, f.info);
  const float norm = audioLab.spitzeMag > 0.0005f ? audioLab.spitzeMag : 0.0005f;
  const int bins = AudioLab::N / 2 - 2;
  // Zweitbildschirm: Spektrum (je Balken der hoechste Wert seiner Gruppe) und dahinter die Wellenform
  k_grafik_t *gr = mit.grafik(KB_ANALYSE);
  const int je = (bins + K_SPEKTRUM - 1) / K_SPEKTRUM;
  if (gr) {
    gr->anzahl = K_SPEKTRUM + K_WELLE;
    for (int i = 0; i < K_WELLE; i++)
      gr->w[K_SPEKTRUM + i] = constrain(100 + (int)lroundf(audioLab.roh[i * AudioLab::N / K_WELLE] / sp * 100), 0, 200);
  }
  for (int k = 2; k < AudioLab::N / 2; k++) {
    const int x = 8 + (k - 2) * (W - 16) / bins;
    int h = (int)lroundf(audioLab.mag[k] / norm * sh);
    h = constrain(h, 0, sh);
    if (gr) {
      uint8_t &q = gr->w[(k - 2) / je];
      q = max((int)q, h * 100 / sh);
      if (k == audioLab.spitzeBin) gr->betont = (k - 2) / je;
    }
    bild.drawFastVLine(x, sybas - h, h, k == audioLab.spitzeBin ? f.text : f.wahl);
  }
}

static void morseZeichnen() {
  const Farben &f = farbe();
  char titel[16]; snprintf(titel, sizeof titel, "%d Hz", morseFreq);
  rahmen("Morse (slow)", titel, T(", / Ton  A auto  ; . Empf.  C leeren", ", / tone  A auto  ; . sens.  C clear"));
  if (!audioLab.aktiv) {
    textLinks(bild, SCHRIFT_MITTEL, T("Mikrofon startet ...", "Microphone starting ..."), 8, KOPF + 36, f.info);
    return;
  }
  // Statuszeile: Ton-Anzeige, Tempo (WpM), erkannte Tonhoehe (zum Tunen), Empfindlichkeit.
  stil::leuchte(14, KOPF + 11, morse.ton);   // Ton-LED
  char z[48];
  snprintf(z, sizeof z, "%d WpM", morse.wpm());
  textLinks(bild, SCHRIFT_KLEIN, z, 26, KOPF + 15, f.text);
  if (audioLab.spitzeMag > 0.0008f) {                                // erkannter Hauptton -> zum Einstellen
    snprintf(z, sizeof z, T("Ton ~%d Hz", "Tone ~%d Hz"), (int)lroundf(audioLab.spitzeHz()));
    textLinks(bild, SCHRIFT_KLEIN, z, 86, KOPF + 15, f.wahl);
  }
  snprintf(z, sizeof z, T("Empf %d%%", "Sens %d%%"), (int)lroundf((0.85f - morse.schwelleFaktor) / 0.65f * 100));
  textRechts(bild, SCHRIFT_KLEIN, z, W - 6, KOPF + 15, f.info);

  // Gerade aufgebautes Zeichen (dots/dashes) + dekodierter Text darunter (Auto-Scroll).
  textLinks(bild, SCHRIFT_MITTEL, morse.symbol(), 8, KOPF + 34, f.wahl);
  const String t = morse.text.length() ? morse.text : String("...");
  textTail(SCHRIFT_GROSS, t, 8, KOPF + 42, H - FUSS - 2, morse.text.length() ? f.text : f.info);
}

static void dtmfZeichnen() {
  const Farben &f = farbe();
  char rechts[8] = "";
  if (dtmf.aktuell) snprintf(rechts, sizeof rechts, "%c", dtmf.aktuell);
  rahmen("DTMF", rechts, T("C leeren   ESC zurück", "C clear   ESC back"));
  if (!audioLab.aktiv) {
    textLinks(bild, SCHRIFT_MITTEL, T("Mikrofon startet ...", "Microphone starting ..."), 8, KOPF + 36, f.info);
    return;
  }
  // Aktuelle Taste gross links, erkannte Folge rechts/darunter (Auto-Scroll).
  stil::leuchte(14, KOPF + 11, dtmf.aktuell);   // Ton-LED
  if (dtmf.aktuell) {
    char c[2] = { dtmf.aktuell, 0 };
    textLinks(bild, SCHRIFT_KLEIN, T("erkannt:", "detected:"), 26, KOPF + 15, f.text);
    textLinks(bild, SCHRIFT_GROSS, c, 86, KOPF + 17, f.wahl);
  } else {
    textLinks(bild, SCHRIFT_KLEIN, T("Warte auf Tastentöne ...", "Waiting for key tones ..."), 26, KOPF + 15, f.info);
  }
  const String t = dtmf.text.length() ? dtmf.text : String("...");
  textTail(SCHRIFT_GROSS, t, 8, KOPF + 34, H - FUSS - 2, dtmf.text.length() ? f.text : f.info);
}

static void freqZeichnen() {
  const Farben &f = farbe();
  char titel[16]; snprintf(titel, sizeof titel, "%d Hz", freqZiel);
  rahmen(T("Frequenz", "Frequency"), titel, T(", / Ziel  A auto  ; . Schwelle", ", / target  A auto  ; . thresh."));
  if (!audioLab.aktiv) {
    textLinks(bild, SCHRIFT_MITTEL, T("Mikrofon startet ...", "Microphone starting ..."), 8, KOPF + 36, f.info);
    return;
  }
  // Hauptton-Hinweis (zum Einstellen).
  if (audioLab.spitzeMag > 0.0008f) {
    char z[32]; snprintf(z, sizeof z, T("Hauptton ~%d Hz", "Main tone ~%d Hz"), (int)lroundf(audioLab.spitzeHz()));
    textLinks(bild, SCHRIFT_KLEIN, z, 8, KOPF + 13, f.info);
  }
  // Grosse Erkannt-Anzeige.
  if (freqErkannt) {
    const int w = textBreite(bild, SCHRIFT_GROSS, T("ERKANNT", "DETECTED"));
    textLinks(bild, SCHRIFT_GROSS, T("ERKANNT", "DETECTED"), (W - w) / 2, KOPF + 42, f.wahl);
  } else {
    const int w = textBreite(bild, SCHRIFT_MITTEL, T("kein Signal", "no signal"));
    textLinks(bild, SCHRIFT_MITTEL, T("kein Signal", "no signal"), (W - w) / 2, KOPF + 40, f.info);
  }
  // Zahlenwerte (Verhaeltnis / Schwelle) rechts oben.
  char z[32]; snprintf(z, sizeof z, "x%.1f / %.0f", freqStaerke, freqSchwelle);
  textRechts(bild, SCHRIFT_KLEIN, z, W - 6, KOPF + 13, f.info);
  // Staerkebalken mit Schwellenmarke (Skala 0..25).
  const int bx = 8, by = H - FUSS - 14, bw = W - 16, bh = 10;
  stil::balken(bx, by - 1, bw, bh + 2, (int)(freqStaerke * 40), freqErkannt ? stil::SY : stil::RA);
  if (k_grafik_t *g = mit.grafik(KB_PEGEL)) { g->w[0] = constrain((int)(freqStaerke * 4), 0, 100); g->w[1] = constrain((int)(freqSchwelle * 4), 0, 100); }
  const int sx = bx + constrain((int)(freqSchwelle / 25.0f * bw), 0, bw);
  bild.drawFastVLine(sx, by - 3, bh + 6, f.text);     // Schwelle
}

static void geraeuscheZeichnen() {
  const Farben &f = farbe();
  char titel[16]; snprintf(titel, sizeof titel, "x%.0f", geraeusch.faktor);
  rahmen(T("Klatsch-Licht", "Clap light"), titel, T("; . Empfindl.  1x=AN 2x=AUS  C", "; . sens.  1x=ON 2x=OFF  C"));
  if (!audioLab.aktiv) {
    textLinks(bild, SCHRIFT_MITTEL, T("Mikrofon startet ...", "Microphone starting ..."), 8, KOPF + 36, f.info);
    return;
  }
  // Peak-Zaehler klein links, kurzer "Klatsch!"-Hinweis rechts bei frischem Treffer.
  char z[24]; snprintf(z, sizeof z, "Peaks: %lu", (unsigned long)geraeusch.anzahl);
  textLinks(bild, SCHRIFT_KLEIN, z, 8, KOPF + 13, f.info);
  if ((millis() - geraeusch.letzteMs < 250) && geraeusch.anzahl > 0)
    textRechts(bild, SCHRIFT_KLEIN, T("Klatsch!", "Clap!"), W - 6, KOPF + 13, f.wahl);
  // Grosse Lampenanzeige (Clapper-Zustand).
  const char *txt = lampeAn ? T("LICHT AN", "LIGHT ON") : T("LICHT AUS", "LIGHT OFF");
  const int w = textBreite(bild, SCHRIFT_GROSS, txt);
  textLinks(bild, SCHRIFT_GROSS, txt, (W - w) / 2, KOPF + 42, lampeAn ? f.wahl : f.info);
  // Pegelbalken mit Schwellenmarke (Skala 0..1): aktueller Peak vs Ausloeseschwelle.
  const int bx = 8, by = H - FUSS - 14, bw = W - 16, bh = 10;
  stil::balken(bx, by - 1, bw, bh + 2, (int)(audioLab.peak * 1000), stil::RA);
  const int sx = bx + constrain((int)(geraeusch.schwelle() * bw), 0, bw);
  if (k_grafik_t *g = mit.grafik(KB_PEGEL)) { g->w[0] = constrain((int)(audioLab.peak * 100), 0, 100); g->w[1] = constrain((int)(geraeusch.schwelle() * 100), 0, 100); }
  bild.drawFastVLine(sx, by - 3, bh + 6, f.text);     // Schwelle
}

// 44-Byte-WAV-Kopf (PCM, 16 kHz, 16 Bit, Mono) mit gegebener Datenlaenge bauen.
static void wavKopf(uint8_t *h, uint32_t datenBytes) {
  const uint32_t rate = AudioLab::RATE, byteRate = rate * 2;   // 2 Byte/Sample, Mono
  const uint32_t riff = 36 + datenBytes;
  auto le32 = [](uint8_t *d, uint32_t v) {                     // 32 Bit little-endian ablegen
    d[0] = v & 0xFF; d[1] = (v >> 8) & 0xFF; d[2] = (v >> 16) & 0xFF; d[3] = (v >> 24) & 0xFF;
  };
  memcpy(h, "RIFF", 4);          le32(h + 4, riff);
  memcpy(h + 8, "WAVEfmt ", 8);
  h[16] = 16; h[17] = 0; h[18] = 0; h[19] = 0;                 // fmt-Laenge = 16
  h[20] = 1;  h[21] = 0;                                        // PCM
  h[22] = 1;  h[23] = 0;                                        // 1 Kanal
  le32(h + 24, rate);
  le32(h + 28, byteRate);
  h[32] = 2;  h[33] = 0;                                        // Block-Align = 2
  h[34] = 16; h[35] = 0;                                        // 16 Bit/Sample
  memcpy(h + 36, "data", 4);     le32(h + 40, datenBytes);
}

static void recStart() {
  if (recAktiv) return;
  if (!sd.da) sd.oeffnen();
  if (!sd.da) { recInfo = T("Keine SD-Karte", "No SD card"); return; }
  sdNimm();
  if (!SD.exists("/REC")) SD.mkdir("/REC");
  recName = "";
  char p[32];
  for (int i = 1; i <= 9999; i++) {                            // erste freie Nummer suchen
    snprintf(p, sizeof p, "/REC/REC_%04d.wav", i);
    if (!SD.exists(p)) { recName = p; break; }
  }
  if (recName.length()) {
    recDatei = SD.open(recName.c_str(), FILE_WRITE);
    if (recDatei) {
      uint8_t h[44]; wavKopf(h, 0);                            // Platzhalter-Kopf
      recDatei.write(h, 44);
      recSamples = 0; recAktiv = true; recInfo = "";
    } else recInfo = T("Datei-Fehler", "File error");
  } else recInfo = T("SD voll?", "SD full?");
  sdGib();
}

static void recStop() {
  if (!recAktiv) return;
  recAktiv = false;
  sdNimm();
  uint8_t h[44]; wavKopf(h, recSamples * 2);                   // echte Laenge nachtragen
  recDatei.seek(0);
  recDatei.write(h, 44);
  recDatei.close();
  sdGib();
  const uint32_t sek = recSamples / AudioLab::RATE;
  recInfo = recName.substring(recName.lastIndexOf('/') + 1) + "  " + String(sek) + "s";
}

static void recZeichnen() {
  const Farben &f = farbe();
  const uint16_t rot = stil::farbton(stil::ROT);
  rahmen(T("WAV-Recorder", "WAV recorder"), recAktiv ? "REC" : "", T("Enter Start/Stopp  ESC", "Enter start/stop  ESC"));
  if (!audioLab.aktiv) {
    textLinks(bild, SCHRIFT_MITTEL, T("Mikrofon startet ...", "Microphone starting ..."), 8, KOPF + 36, f.info);
    return;
  }
  if (recAktiv) {
    const uint32_t sek = recSamples / AudioLab::RATE;
    char z[16]; snprintf(z, sizeof z, "%02u:%02u", (unsigned)(sek / 60), (unsigned)(sek % 60));
    const int w = textBreite(bild, SCHRIFT_GROSS, z);
    textLinks(bild, SCHRIFT_GROSS, z, (W - w) / 2, KOPF + 40, f.text);
    if ((millis() / 500) & 1) stil::scheibe(16, KOPF + 11, 5, stil::ROT);   // blinkender REC-Punkt
    textLinks(bild, SCHRIFT_KLEIN, T("Aufnahme laeuft", "Recording"), 28, KOPF + 15, rot);
    if (recName.length())
      textLinks(bild, SCHRIFT_KLEIN, recName.substring(recName.lastIndexOf('/') + 1).c_str(), 8, H - FUSS - 2, f.info);
  } else {
    const int w = textBreite(bild, SCHRIFT_MITTEL, T("Bereit", "Ready"));
    textLinks(bild, SCHRIFT_MITTEL, T("Bereit", "Ready"), (W - w) / 2, KOPF + 30, f.text);
    if (recInfo.length())
      textLinks(bild, SCHRIFT_KLEIN, recInfo.c_str(), 8, H - FUSS - 2, f.info);
    // Pegelbalken als Aussteuerungsanzeige.
    const int bx = 8, by = KOPF + 48, bw = W - 16, bh = 8;
    stil::balken(bx, by - 1, bw, bh + 2, (int)(audioLab.peak * 1000), stil::SY);
  }
}

static void audioLabSeite() {
  if (alScreen == AL_MENU) {
    rahmen("Audio Lab", "", T("; . wählen  Enter  ESC zurück", "; . select  Enter  ESC back"));
    kachelListe(AUDIO_MENU_N, alWahl, audioMenueName, nullptr, IC_NONE, audioMenuIcon);
    return;
  }
  if (alScreen == AL_ANALYZER) {
    rahmen("Analyzer", "", T("ESC zurück", "ESC back"));
    analyzerZeichnen();
    return;
  }
  if (alScreen == AL_MORSE) { morseZeichnen(); return; }
  if (alScreen == AL_DTMF)  { dtmfZeichnen();  return; }
  if (alScreen == AL_FREQ)  { freqZeichnen();  return; }
  if (alScreen == AL_NOISE) { geraeuscheZeichnen(); return; }
  if (alScreen == AL_REC)   { recZeichnen();       return; }
}

// Sprechblase ueber dem stehenden Boten-Kruemel (weiss, dunkler Rand, wie im Menue).
static void boteBlase(M5Canvas &c, int y0) {
  const char *t = boteText ? boteText : T("Neue Nachricht!", "New message!");
  const int bw = textBreite(c, SCHRIFT_MITTEL, t) + 16, bh = 22;
  const int mitte = gagX + buddy.laufBreite() / 2;
  int bx = constrain(mitte - bw / 2, 4, W - bw - 4);
  int by = H - buddy.laufHoehe() - bh - 6;
  if (by < KOPF + 2) by = KOPF + 2;
  by -= y0;
  const uint16_t rand = c.color565(43, 47, 56);
  c.fillTriangle(mitte - 6, by + bh - 1, mitte + 6, by + bh - 1, mitte, by + bh + 6, 0xFFFF);
  c.drawLine(mitte - 6, by + bh, mitte, by + bh + 6, rand);
  c.drawLine(mitte + 6, by + bh, mitte, by + bh + 6, rand);
  c.fillRoundRect(bx, by, bw, bh, 5, 0xFFFF);
  c.drawRoundRect(bx, by, bw, bh, 5, rand);
  textLinks(c, SCHRIFT_MITTEL, t, bx + 8, by + 16, 0x1906);
}

// --- Zweitbildschirm --------------------------------------------------
static void espMenueSeite() {
  rahmen("ESP-NOW", "", T("Enter öffnen   ESC zurück", "Enter open   ESC back"));
  static Icon (*icon)(int) = [](int i) { return i == 0 ? IC_NODES : IC_TV; };
  kachelListe(ESPMENU_N, espMenueWahl, espMenueName, nullptr, IC_NONE, icon);
}

static void zweitEin() { if (zweit.einschalten()) speicher.putBool("zweit", true); }
// Verbindungsart umschalten. An bleibt an, nur der Weg wechselt.
static void zweitWeg() {
  const bool war = zweit.an;
  if (war) { zweit.ausschalten(); mit.aufraeumen(); }
  zweit.kabel = !zweit.kabel;
  speicher.putBool("zkabel", zweit.kabel);
  if (war) zweit.einschalten();
}
static void zweitAus() { zweit.ausschalten(); mit.aufraeumen(); speicher.putBool("zweit", false); }
// Zwei Kaesten rechts unten: An | Aus, der gueltige ist gefuellt. Links daneben Akku und RAM.
static void zweitSchalter() {
  const Farben &F = farbe();
  const int bw = 54, bh = 26, y = H - FUSS - bh - 2, x0 = W - 6 - 2 * bw - 4;
  for (int i = 0; i < 2; i++) {
    const int x = x0 + i * (bw + 4);
    const bool gilt = zweit.an == (i == 0);
    const char *t = i == 0 ? T("An", "On") : T("Aus", "Off");
    stil::kachel(x, y, bw, bh, 7, !gilt ? stil::AUS : i == 0 ? stil::GEWAEHLT : stil::NORMAL);
    textLinks(bild, SCHRIFT_MITTEL, t, x + (bw - textBreite(bild, SCHRIFT_MITTEL, t)) / 2, y + 19, !gilt ? F.info : i == 0 ? F.wahlText : F.text);
  }
  char t[32];
  snprintf(t, sizeof t, T("Akku %d%%", "Battery %d%%"), max(akku, 0));
  textLinks(bild, SCHRIFT_KLEIN, t, 8, y + 11, akku >= 0 && akku <= 15 ? stil::farbton(stil::ROT) : F.text);
  snprintf(t, sizeof t, "RAM %u KB", (unsigned)(ESP.getFreeHeap() / 1000));
  textLinks(bild, SCHRIFT_KLEIN, t, 8, y + 25, F.info);
}

static void zweitSeite() {
  const Farben &F = farbe();
  const char *gross = "", *klein = "", *fuss = "";
  char ram[72];
  switch (zweit.lage()) {
    case ZweitSchirm::AUS:
      gross = zweit.kabel ? T("Aus (Kabel)", "Off (cable)") : T("Aus (Funk)", "Off (radio)");
      klein = T("Zeigt GPS, Chat und Menüs groß auf einem ESP32-Display.", "Shows GPS, chat and menus large on an ESP32 display.");
      fuss  = T("Enter an   K Funk/Kabel   ESC", "Enter on   K radio/cable   ESC"); break;
    case ZweitSchirm::KEIN_RAM:
      gross = T("RAM ist knapp", "Low on RAM");
      snprintf(ram, sizeof ram, T("Frei: %u KB, nötig: %u KB. Startet dann von allein.", "Free: %u KB, needed: %u KB. Then it starts by itself."),
               (unsigned)(ESP.getFreeHeap() / 1000), (unsigned)(ZweitSchirm::ramNoetig(zweit.kabel) / 1000));
      klein = ram;
      fuss  = T("A aus   ESC", "A off   ESC"); break;
    case ZweitSchirm::PAUSE:
      gross = T("Startet ...", "Starting ...");
      klein = zweit.kabel ? T("Einen Moment.", "One moment.") : T("Wartet, bis das WLAN frei ist.", "Waiting for Wi-Fi to be free.");
      fuss  = T("A aus   ESC", "A off   ESC"); break;
    case ZweitSchirm::SUCHT:
      gross = T("Suche Display ...", "Searching ...");
      klein = zweit.displayBelegt() ? T("Display ist noch gekoppelt. Dort \"Neu koppeln\" antippen.", "Display is still paired. Tap \"Pair again\" there.")
                                    : T("Display einschalten und in die Nähe legen.", "Switch on the display and place it nearby.");
      fuss  = T("K Funk/Kabel   A aus   ESC", "K radio/cable   A off   ESC"); break;
    case ZweitSchirm::GEFUNDEN:
      gross = T("Display gefunden", "Display found");
      klein = T("Enter drücken, dann erscheint auf beiden Geräten eine Zahl.", "Press Enter, then both devices show a number.");
      fuss  = T("Enter koppeln   A aus   ESC", "Enter pair   A off   ESC"); break;
    case ZweitSchirm::KOPPELT:
      gross = T("Koppelt ...", "Pairing ...");
      klein = T("Einen Moment.", "One moment.");
      fuss  = T("ESC abbrechen", "ESC cancel"); break;
    case ZweitSchirm::CODE: {
      rahmen(T("Koppeln", "Pairing"), "", T("Enter ja   ESC nein", "Enter yes   ESC no"));
      char t[12];
      snprintf(t, sizeof t, "%03u %03u", (unsigned)(zweit.code() / 1000), (unsigned)(zweit.code() % 1000));
      const Schrift riesig = { &fonts::DejaVu40, 29, 22, 3 };
      textLinks(bild, riesig, t, (W - textBreite(bild, riesig, t)) / 2, 70, F.wahl);
      textUmbruch(SCHRIFT_KLEIN, T("Dieselbe Zahl am Display? Dann an beiden bestätigen.", "Same number on the display? Then confirm on both."), 8, 92, F.text);
      return;
    }
    case ZweitSchirm::WARTET:
      if (zweit.kabel) {
        gross = T("Wartet ...", "Waiting ...");
        klein = T("Grove an Display-UART: G2 an RX, G1 an TX, GND an GND.", "Grove to display UART: G2 to RX, G1 to TX, GND to GND.");
        fuss  = T("K Funk/Kabel   A aus   ESC", "K radio/cable   A off   ESC"); break;
      }
      gross = zweit.displayNeu ? T("Neu koppeln?", "Pair again?") : T("Wartet ...", "Waiting ...");
      klein = zweit.displayNeu ? T("Das Display ist nicht mehr gekoppelt. N drücken.", "The display is no longer paired. Press N.")
                               : T("Verbindet sich von allein, sobald das Display an ist.", "Connects by itself once the display is on.");
      fuss  = T("N neu koppeln   A aus   ESC", "N pair again   A off   ESC"); break;
    case ZweitSchirm::SPART: case ZweitSchirm::DA:
      gross = T("Verbunden", "Connected");
      if (zweit.kabel) {
        klein = T("Über Kabel. WLAN und Bluetooth bleiben frei.", "By cable. Wi-Fi and Bluetooth stay free.");
        fuss  = T("K Funk/Kabel   A aus   ESC", "K radio/cable   A off   ESC"); break;
      }
      klein = T("Läuft weiter und spart Strom, wenn nichts passiert.", "Keeps running, saves power when nothing happens.");
      fuss  = T("N neu koppeln   A aus   ESC", "N pair again   A off   ESC"); break;
  }
  if (zweitVergessen) fuss = T("Wirklich? N = ja   ESC nein", "Sure? N = yes   ESC no");
  rahmen(T("Zweitbildschirm", "Second screen"), "", fuss);
  textUmbruch(SCHRIFT_GROSS, gross, 8, 49, zweit.verbunden() ? F.wahl : F.text);
  textUmbruch(SCHRIFT_KLEIN, klein, 8, 65, F.info);
  zweitSchalter();
}

// Welche Ansicht gehoert auf dem Zweitbildschirm zur aktuellen Seite?
static uint8_t zweitAnsicht() {
  if (weckerKlingelt) return KS_LISTE;
  if (seite == S_BUDDY) return KS_KRUEMEL;
  if (schnellAuf) return KS_LISTE;
  if (seite == S_GPS && gpsAnsicht != GA_MENUE) return KS_GPS;
  if (seite == S_LORA && lora.an && lora.ansicht == LoRaFunk::CHAT && (lora.proto == LoRaFunk::P_EIGEN || !loraMenue)) return KS_CHAT;
  if (seite == S_SUBGHZ && funk.bereit && funkScreen == FUNK_RSSI) return KS_PEGEL;
  return KS_LISTE;
}
// Kennwoerter, Schluessel und Bankkarten bleiben auf dem Cardputer.
static bool zweitGeheim() {
  return (seite == S_WLAN && wlan.ansicht == WlanSuche::KENNWORT) || seite == S_WEB || seite == S_TASTEN
      || (seite == S_LORA && loraKanaele && (loraKanalZeigen >= 0 || loraKanalNeu))
      || (seite == S_NFC && (nfcModus == NM_CARD || (nfcInhalt && nfcPassZeigen) || (nfcSchreib && nfcWlan)));
}
static bool zweitChatzeile(uint32_t nr, k_chat_t *c) {
  const uint32_t erste = lora.ersteNummer();
  if (nr < erste || nr - erste >= lora.verlauf.size()) return false;
  const String &roh = lora.verlauf[nr - erste];
  c->eigen = roh.startsWith("> ");
  const int p = c->eigen ? -1 : roh.indexOf(':');
  if (p > 0) ZweitSchirm::kopie(c->name, sizeof c->name, roh.substring(0, p).c_str());
  else       ZweitSchirm::kopie(c->name, sizeof c->name, "?");
  String text = roh.substring(c->eigen ? 2 : p + 1);
  text.trim();
  ZweitSchirm::kopie(c->text, sizeof c->text, text.c_str());
  return true;
}
static void zweitGps() {
  k_gps_t g = {};
  const bool fix = gps.fix();
  if (gps.capDa()) g.merker |= KG_EMPFAENGER;
  g.sichtbar = gps.sichtbar();
  if (seite == S_GPS)
    g.ansicht = gpsAnsicht == GA_SAT ? KA_SATS : gpsAnsicht == GA_KOMPASS ? KA_KOMPASS : gpsAnsicht == GA_ZIEL ? KA_ZIEL : KA_ORT;
  if (kompRef) { g.merker |= KG_KURS; g.kurs = ((int)lroundf(kompHeading) % 360 + 360) % 360; }
  if (kompFaehrt()) g.merker |= KG_GENAU;
  if (imu.vorhanden) g.merker |= KG_SENSOR;
  if (g.ansicht == KA_ZIEL) {
    if (zielDa[zielWahl]) g.merker |= KG_ZIELDA;
    ZweitSchirm::kopie(g.ziel_name, sizeof g.ziel_name, zielName(zielWahl));
  }
  if (fix) {
    const double la = gps.daten.location.lat(), lo = gps.daten.location.lng();
    g.merker |= KG_FIX;
    g.benutzt = min((int)gps.daten.satellites.value(), 99);
    g.lat = (int32_t)lround(la * 1e7); g.lon = (int32_t)lround(lo * 1e7);
    if (gps.daten.altitude.isValid()) { g.merker |= KG_HOEHE; g.hoehe = constrain((int)gps.daten.altitude.meters(), -999, 32000); }
    g.tempo = constrain((int)lround(gps.daten.speed.kmph() * 10), 0, 60000);
    if (gpsAnsicht == GA_ZIEL && zielDa[zielWahl]) {
      g.merker |= KG_ZIEL;
      g.ziel_m = (uint32_t)entfernungM(la, lo, zielLat[zielWahl], zielLon[zielWahl]);
      g.ziel_grad = ((int)lround(peilungGrad(la, lo, zielLat[zielWahl], zielLon[zielWahl])) % 360 + 360) % 360;
    }
  }
  if (!zweit.willSats()) { zweit.gps(g, -1); return; }
  k_sat_t *s = zweit.satPlatz();
  int n = 0;
  for (int i = 0; i < gps.satZahl && n < K_SATS_MAX; i++) {
    const Gps::Sat &q = gps.sats[i];
    if (!Gps::frisch(q)) continue;
    s[n].sys = q.sys; s[n].nr = q.nr; s[n].snr = q.snr;
    s[n].hoehe = q.azimut < 0 ? -1 : constrain((int)q.hoehe, -1, 90);
    s[n].azimut = max(0, (int)q.azimut) | (Gps::genutzt(q) ? 0x8000 : 0);
    n++;
  }
  zweit.gps(g, n);
}
// Bei jedem Durchlauf: Werte bereitstellen, verschickt wird nur, was sich geaendert hat.
// Hauptmenue auf dem Zweitbildschirm: gleiches Aussehen, gleicher Kruemel.
static_assert(MENUE_N <= K_SYMBOLE_MAX, "Symbole passen nicht ins Paket");
static void zweitMenue() {
  const Farben &f = farbe();
  k_menue_t m = {};
  m.stil = menuStil;
  m.sichtbar = menuStil == 2 && schriftWahl ? 2 : 3;
  m.merker = (punkteAn ? KM_PUNKTE : 0) | (akkuStil == 1 ? KM_AKKUBILD : 0) | (mp3.belegt ? KM_MUSIK : 0)
           | (mp3.belegt && mp3.pause ? KM_MUSIKPAUSE : 0) | (web.laeuft ? KM_WEB : 0) | (wlan.verbunden() ? KM_WLAN : 0);
  const uint16_t fa[KF_ANZAHL] = { f.hg, f.text, f.info, f.kopf, f.kopfText, f.wahl, f.wahlText };
  memcpy(m.farbe, fa, sizeof fa);
  for (int i = 0; i < MENUE_N; i++) m.symbol[i] = iconFuer(MENUE[i].ziel);
  zweit.menue(m);
}
static void zweitMusik() {
  k_musik_t m = {};
  const bool da = mp3.belegt;
  m.zustand = !da ? (mp3.nichtSpielbar ? MZ_FEHLER : MZ_STOP) : mp3.pause ? MZ_PAUSE : MZ_SPIELT;
  m.laut = mp3.lautst;
  m.zeile = 255;
  const int nr = da || mp3.nichtSpielbar ? mp3.aktuell : mp3Wahl;
  if (da) {
    m.pos_ms = mp3.posMs; m.dauer_ms = mp3.dauerMs;
    const int z = nr - mit.ausschnittAb;
    if (z >= 0 && z < ZweitSchirm::ZEILEN) m.zeile = z;
  }
  if (nr >= 0 && nr < (int)mp3.dateien.size()) {
    String s = mp3.dateien[nr];
    const int p = s.lastIndexOf('.');                      // ohne Endung
    if (p > 0) s.remove(p);
    ZweitSchirm::kopie(m.titel, sizeof m.titel, s.c_str());
  }
  zweit.musik(m);
}
static void zweitFigur() {
  k_figur_t f = {};
  f.da = menuKruemel && !buddy.istWeg();
  f.art = buddy.figurArt(); f.rechts = buddy.figurRechts(); f.x = buddy.figurX(); f.alter = buddy.figurAlter();
  f.mini_x = wandX; f.mini_dir = wandDir;
  if (menuKruemel) ZweitSchirm::kopie(f.spruch, sizeof f.spruch, buddy.spruchText());
  zweit.figur(f);
}

static void zweitWerte() {
  zweit.seite = zweitAnsicht();
  zweit.wach = seite == S_ZWEIT;
  zweit.gpsSchnell = seite == S_GPS && (gpsAnsicht == GA_KOMPASS || gpsAnsicht == GA_ZIEL);
  tm l, g;
  const bool uhr = uhrzeit(l);
  uint32_t ort = 0;
  if (uhr) {
    const time_t t = time(nullptr);
    localtime_r(&t, &l); gmtime_r(&t, &g);
    int tage = l.tm_yday - g.tm_yday;
    if (tage > 1) tage = -1; else if (tage < -1) tage = 1;               // Jahreswechsel
    ort = (uint32_t)t + tage * 86400 + (l.tm_hour - g.tm_hour) * 3600 + (l.tm_min - g.tm_min) * 60;
  }
  zweit.akkuZeit(akku, uhr, ort, sprache == 1);
  zweit.kruemel(buddy.level(), buddy.expProzent(), buddy.sattWert(), buddy.launeWert(), buddy.schlaeft(), buddy.spruchText(), buddy.spruchNummer());
  if ((seite == S_GPS || seite == S_LORA) && zweit.willGps()) zweitGps();
  if (seite == S_MENUE) zweitFigur();
  if (seite == S_SUBGHZ && funk.bereit && funkScreen == FUNK_RSSI && zweit.willPegel()) {
    k_pegel_t p = {};
    p.khz = (uint32_t)lroundf(funk.freq * 1000);
    p.rssi = constrain((int)funk.rssi, -127, 0); p.spitze = constrain((int)funk.rssiMax, -127, 0);
    p.anzahl = min(SubGhz::VERLAUF + 0, K_PEGEL_MAX);
    memcpy(p.verlauf, funk.verlauf + SubGhz::VERLAUF - p.anzahl, p.anzahl);
    zweit.pegel(p);
  }
  if (lora.protoGewaehlt || !lora.verlauf.empty())
    zweit.chat(lora.dmZiel.length() ? lora.dmZiel.c_str() : LoRaFunk::protoName(lora.proto), lora.ersteNummer(), lora.verlauf.size(),
               lora.verlaufStatus.data(), uhr ? l.tm_hour * 60 + l.tm_min : -1, lora.letzteDbm);
}

// Auf diesen (ruhigen) Seiten darf der grosse Lauf-Gag erscheinen. Aktive
// Funk-/NFC-/Scan-Seiten und die Buddy-Seite bleiben aussen vor.
static bool gagErlaubt() {
  switch (seite) {
    case S_MENUE: case S_SYSTEM: case S_UHR: case S_SD: case S_SDMENU:
    case S_UHRMENU: case S_WECKER: case S_WELTZEIT:
    case S_WLANMENU: case S_NOTIZ: case S_EINST: case S_TASTEN: case S_LEER:
    case S_GPS: case S_LORA: case S_ESPNOW: case S_BT: case S_IR:
    case S_NFC: case S_SUBGHZ:
      return true;
    default:
      return false;
  }
}

// "Name: Text" -> "von Name"
static String vonWem(const std::vector<String> &v) {
  if (v.empty()) return "";
  const int p = v.back().indexOf(": ");
  return p > 0 ? T("von ", "from ") + v.back().substring(0, p) : String("");
}
// Neuigkeiten fuer die grosse Menuekachel. Nur Werte, die ohnehin da sind; leer = Kachel wie immer.
static MenueInfo menueInfo(Seite s) {
  const uint16_t gut = stil::farbton(stil::GRUEN), wichtig = stil::farbton(stil::SY + 1), rot = stil::farbton(stil::ROT);
  MenueInfo i;
  char t[32];
  switch (s) {
    case S_WLANMENU:
      if (wlan.verbunden())      { i.z1 = T("verbunden", "connected"); i.z2 = WiFi.SSID(); i.farbe = gut; }
      else if (wlan.verbindet)   { i.z1 = T("verbinde ...", "connecting ..."); i.farbe = wichtig; }
      break;
    case S_LORA: case S_ESPMENU: {
      const int n = s == S_LORA ? loraNeu : espNeu;
      if (!n) break;
      if (n == 1) i.z1 = T("1 neuer Text", "1 new text");
      else { snprintf(t, sizeof t, T("%d neue Texte", "%d new texts"), n); i.z1 = t; }
      i.z2 = vonWem(s == S_LORA ? lora.verlauf : espnow.verlauf); i.farbe = wichtig; i.marke = n;
      break;
    }
    case S_UHRMENU: {
      tm z;
      if (schlummerBis) { i.z1 = T("schlummert", "snoozing"); i.farbe = wichtig; break; }
      if (!weckerAn) break;
      snprintf(t, sizeof t, T("Wecker %02d:%02d", "Alarm %02d:%02d"), weckerH, weckerM);
      i.z1 = t; i.farbe = wichtig;
      if (!uhrzeit(z)) break;
      int min = (weckerH * 60 + weckerM - z.tm_hour * 60 - z.tm_min + 1440) % 1440;
      if (!min) min = 1440;
      if (min >= 60) snprintf(t, sizeof t, "in %d h %d min", min / 60, min % 60);
      else           snprintf(t, sizeof t, "in %d min", min);
      i.z2 = t;
      break;
    }
    case S_SDMENU:
      if (web.laeuft)  { i.z1 = T("Web-Daten an", "Web data on"); i.farbe = gut; }
      else if (!sd.da) { i.z1 = T("keine Karte", "no card"); i.z2 = T("bitte einlegen", "please insert"); i.farbe = rot; }
      break;
    case S_MP3:
      if (mp3.belegt) { i.z1 = mp3.pause ? T("Pause", "paused") : T("spielt", "playing"); i.z2 = mp3.titel; i.farbe = gut; }
      break;
    case S_BUDDY:
      if (buddy.sattWert() < 30) { i.z1 = T("hat Hunger", "is hungry"); i.z2 = T("bitte füttern", "please feed"); i.farbe = wichtig; }
      break;
    case S_EINST:
      if (neuV.zustand == NeuVersion::NEU) { i.z1 = T("Neues Update", "New update"); i.z2 = String("Version ") + neuV.text; i.farbe = wichtig; }
      break;
    default: break;
  }
  return i;
}
// Suchscheibe mit den Funden, rechts Zahl und Namen.
static void radarText(int anzahl, const char *was, const String *namen, int n) {
  char t[24];
  snprintf(t, sizeof t, "%d %s", anzahl, was);
  textLinks(bild, SCHRIFT_MITTEL, t, 106, 50, farbe().text);
  for (int i = 0; i < n && i < 3; i++)
    textLinks(bild, SCHRIFT_KLEIN, passtEin(SCHRIFT_KLEIN, namen[i].c_str(), W - 112).c_str(), 106, 70 + i * 16, farbe().info);
  szene::art = szene::RADAR;
}
static void wlanRadar() {
  const std::vector<Netz> &g = wlan.gefunden();
  String namen[3];
  int n = 0;
  szene::trefferN = 0; szene::blau = false;
  for (int i = (int)g.size() - 1; i >= 0; i--) {                 // neueste zuerst
    if (n < 3 && g[i].name.length()) namen[n++] = g[i].name;
    if (szene::trefferN < 24) szene::treffer[szene::trefferN++] = { WlanSuche::kennung(g[i].bssid), (int8_t)g[i].dbm };
  }
  radarText(g.size(), T("gefunden", "found"), namen, n);
}
static void btRadar() {
  const int zahl = bt.suche.zahl, da = min(zahl, 24);
  String namen[3];
  int n = 0;
  szene::trefferN = 0; szene::blau = true;
  for (int i = da - 1; i >= 0; i--) {
    if (n < 3 && bt.suche.fund[i].name[0]) namen[n++] = bt.suche.fund[i].name;
    szene::treffer[szene::trefferN++] = { bt.suche.fund[i].kennung, bt.suche.fund[i].dbm };
  }
  radarText(zahl, zahl == 1 ? T("Gerät", "device") : T("Geräte", "devices"), namen, n);
}
// Liegt ueber der fertigen Seite: Szene und die Sprechblase des Boten.
static void ueberSeite(M5Canvas &c, int y0) {
  szene::malen(c, y0);
  if (gagLaeuft && boteStufe == 3) boteBlase(c, y0);
}

static void zeichnen() {
  char pos[12];
  tm zeit;
  const bool geheim = zweitGeheim();
  auswahlDunkel(false);
  istFlach = false;
  if (zweit.an) mit.beginn(zweit, &bild, KOPF, H, farbe().wahlText, zweit.verbunden() && !geheim && zweitAnsicht() == KS_LISTE);
  if (zweit.an && geheim) mit.geheim(zweit, "KrümelOS", T("Diese Seite zeigt nur der Cardputer.", "Only the Cardputer shows this page."));
  stil::normal();
  titelLaeuft = false;                         // setzen rahmen() und laufText() bei Bedarf neu
  szene::art = szene::KEINE;                   // setzt die Seite, wenn sie ein Bild hat
  if (weckerKlingelt) { weckerBild(); mit.ende(); if (szene::art) buddy.seiteZeigen(display); else stil::ausgeben(display); return; }
  if (neuVBild) { neuVSeite(); mit.ende(); stil::ausgeben(display); return; }
  switch (seite) {
    case S_MENUE:
      if (uhrzeit(zeit)) strftime(pos, sizeof pos, "%H:%M", &zeit);
      else snprintf(pos, sizeof pos, "%d/%d", menueWahl + 1, MENUE_N);
      if (menuStil == 0 || farbWahl) riesenFarben();   // das Hellgrau fehlt in der normalen Tabelle
      rahmen(T("Menü", "Menu"), pos, tastaturOk ? "" : T("Tastatur nicht gefunden!", "Keyboard not found!"), true);
      if (menuStil == 0)      menueRiesen();
      else if (menuStil == 1) menueKacheln();
      else                    liste(MENUE_N, menueWahl, menueName, nullptr, IC_NONE, menueListIcon);
      if (mit.listeDa()) zweitMenue();
      if (tastaturOk) {
        textRechts(bild, SCHRIFT_KLEIN, T("Enter öffnen", "Enter open"), W - 8, H - 5, farbe().info);
        kruemelMini(wandX, H - 13, wandDir > 0, wandStep);   // laeuft unten entlang
      }
      if (mp3.belegt)                                        // Musik laeuft im Hintergrund
        textLinks(bild, SCHRIFT_KLEIN, mp3.pause ? T("|| Musik", "|| Music") : T("> Musik", "> Music"), 8, H - 5, farbWahl ? stil::farbton(stil::GRUEN) : (uint16_t)0x07E0);
      if (web.laeuft)                                         // Web-GUI aktiv
        textLinks(bild, SCHRIFT_KLEIN, "Web", mp3.belegt ? 70 : 8, H - 5, farbWahl ? stil::farbton(stil::BLAU) : (uint16_t)0x5D7F);
      break;
    case S_EINST:
      if (nameEdit) {                                  // LoRa-Name tippen
        rahmen(T("LoRa-Name", "LoRa name"), "", T("Enter speichern  ESC abbrechen", "Enter save  ESC cancel"));
        String z = nameNeu + "_";
        while (z.length() > 1 && textBreite(bild, SCHRIFT_GROSS, z.c_str()) > W - 16) z.remove(0, 1);
        textLinks(bild, SCHRIFT_GROSS, z.c_str(), 8, 64, farbe().text);
        char k[40];
        snprintf(k, sizeof k, T("%d/24 Zeichen", "%d/24 chars"), (int)nameNeu.length());
        textLinks(bild, SCHRIFT_KLEIN, k, 8, 88, farbe().info);
        textLinks(bild, SCHRIFT_KLEIN, nameNeu.length() ? T("Für Eigen, Meshtastic, MeshCore.", "For own, Meshtastic, MeshCore.")
                                                        : T("Leer = Standard (ADVxx).", "Empty = default (ADVxx)."), 8, 104, farbe().info);
        break;
      }
      rahmen(T("Einstellungen", "Settings"), "",
             T("; . wählen  , / ändern  ESC zurück", "; . select  , / change  ESC back"));
      kachelListe(EINST_N, einstWahl, einstName, einstWert, IC_NONE, einstIcon, einstStatus);
      break;
    case S_TASTEN: tastenSeite();  break;
    case S_SYSTEM: systemSeite();  break;
    case S_SDMENU: sdMenueSeite(); break;
    case S_WLANMENU: wlanMenueSeite(); break;
    case S_WLANANA: wlanAnaSeite(); break;
    case S_DEAUTH: deauthSeite(); break;
    case S_AUDIO:  audioLabSeite(); break;
    case S_SD:     sdSeite();      break;
    case S_WLAN:   wlanSeite();    break;
    case S_NETZ:   netzSeite();    break;
    case S_GPS:    gpsSeite();     break;
    case S_WAAGE:  waageSeite();   break;
    case S_BT:     btSeite();      break;
    case S_UHR:    uhrSeite();     break;
    case S_UHRMENU: uhrMenueSeite(); break;
    case S_WECKER: weckerSeite();  break;
    case S_WELTZEIT: weltzeitSeite(); break;
    case S_USB:    usbSeite();     break;
    case S_TEXT:   textSeite();    break;
    case S_LORA:   loraSeite();    break;
    case S_ESPNOW: espnowSeite();  break;
    case S_ESPMENU: espMenueSeite(); break;
    case S_ZWEIT:  zweitSeite();   break;
    case S_IR:     irSeite();      break;
    case S_NOTIZ:  notizSeite();   break;
    case S_NFC:    nfcSeite();     break;
    case S_SUBGHZ: funkSeite();    break;
    case S_MP3:    mp3Seite();     break;
    case S_WEB:    webSeite();     break;
    case S_BUDDY:
      if (kammer == K_MENUE) { buddy.kammerZeichnen(kammerWahl); return; }   // der Raum selbst
      if (kammer == K_SPIEL) { spielSeite(); break; }
      if (kammer != K_AUS) { kammerSeite(); return; }
      {
        const Farben &R = FARBEN[0];   // Kruemels Raeume sind immer dunkel
        if (buddyRaum && raumFragen) buddy.fragenZeichnen(R.hg, R.text, R.info, raumWahl);
        else if (buddyRaum)          buddy.raumZeichnen(R.hg, R.text, R.info, raumWahl);
        else                         buddy.zeichnen(R.hg, R.text, R.info);
      }
      return;
    case S_LEER:
      rahmen(menueName(menueWahl), "", T("ESC zurück", "ESC back"));
      textLinks(bild, SCHRIFT_GROSS, T("Kommt noch", "Coming soon"), 12, 78, farbe().text);
      break;
  }
  mit.ende();                                  // ab hier nur noch Kruemels Auftritte
  // Hauptmenue-Modus: Kruemel direkt ins fertige Menue-Bild zeichnen (flackerfrei,
  // da alles in EINEM Canvas), mit kleiner Sprechblase. Sonst Leerlauf-Gag bzw. normal.
  if (seite == S_MENUE && menuKruemel) {
    buddy.menuEinblenden(bild, display, buddy.spruchText(), 0xFFFF, 0x1906);  // weisse Blase, dunkle Schrift
  } else if (gagLaeuft && gagErlaubt()) {
    buddy.laufEinblenden(bild, display, gagX, gagFrame);
  }
  else if (szene::art != szene::KEINE)
    buddy.seiteZeigen(display);
  else
    stil::ausgeben(display);
}

// --- Bedienung --------------------------------------------------------
static void einstellungAendern(int richtung) {
  switch (einstWahl) {
    case 0:
      helligkeit = constrain(helligkeit + richtung * 20, 20, 100);
      helligkeitSetzen();
      speicher.putInt("hell", helligkeit);
      break;
    case 1:
      schriftWahl = 1 - schriftWahl;
      speicher.putInt("schrift", schriftWahl);
      break;
    case 2:
      farbWahl = (farbWahl + richtung + FARBEN_N) % FARBEN_N;
      speicher.putInt("farbe", farbWahl);
      break;
    case 3:
      menuStil = (menuStil + richtung + 3) % 3;    // 0 Einzeln, 1 Kacheln, 2 Liste
      speicher.putInt("mstil", menuStil);
      break;
    case 4:
      ton.staerke = (ton.staerke + richtung + 3) % 3;
      speicher.putInt("ton", ton.staerke);
      ton.spielen(TON_FREUDE);
      break;
    case 5:
      kruemelTon = !kruemelTon;
      speicher.putInt("kton", kruemelTon ? 1 : 0);
      if (kruemelTon) ton.spielen(TON_PIEP);
      break;
    case 6:
      akkuStil = 1 - akkuStil;                // Kopfzeile: Prozent <-> Batterie
      speicher.putInt("akku", akkuStil);
      break;
    case 7:
      punkteAn = !punkteAn;                   // Positionspunkte an/aus
      speicher.putInt("punkte", punkteAn ? 1 : 0);
      break;
    case 10:
      sprache = 1 - sprache;                  // Deutsch <-> English, sofort wirksam
      speicher.putInt("sprache", sprache);
      break;
    case 11:
      neuVAn = !neuVAn;                       // nach neuen Versionen schauen
      speicher.putInt("vinfo", neuVAn ? 1 : 0);
      break;
    default: break;                           // 8 = System: nichts aendern
  }
}

static void tasteTippen(const Taste &t) {
  if (fnAn && t.art == TA_ZEICHEN && t.grund == '`') { seite = S_MENUE; return; }
  switch (t.art) {
    case TA_ZEICHEN: eingabe += shiftAn ? t.shift : t.grund; break;
    case TA_LEER:    eingabe += ' ';  break;
    case TA_TAB:     eingabe += "  "; break;
    case TA_ENTER:   eingabe += '\n'; break;
    case TA_RUECK:   if (eingabe.length()) eingabe.remove(eingabe.length() - 1); break;
    default: break;
  }
  if (eingabe.length() > 120) eingabe.remove(0, eingabe.length() - 120);
}

// LoRa-Name: nur druckbares ASCII (Meshtastic long_name max. 24 Byte).
static void nameTippen(const Taste &t) {
  if (t.art == TA_ZEICHEN && t.grund == '`' && !shiftAn) { nameEdit = false; return; }   // ESC
  switch (t.art) {
    case TA_ZEICHEN: {
      const char c = shiftAn ? t.shift : t.grund;
      if (nameNeu.length() < 24 && c >= 32 && c < 127) nameNeu += c;
      break;
    }
    case TA_LEER:  if (nameNeu.length() < 24 && nameNeu.length()) nameNeu += ' '; break;
    case TA_RUECK: if (nameNeu.length()) nameNeu.remove(nameNeu.length() - 1); break;
    case TA_ENTER:
      nameNeu.trim();
      lora.geraetName = nameNeu;
      speicher.putString("lname", nameNeu);
      nameEdit = false;
      break;
    default: break;
  }
}

static void kennwortTippen(const Taste &t) {
  if (fnAn && t.art == TA_ZEICHEN && t.grund == '`') {
    wlan.kennwort = "";
    wlan.ansicht = WlanSuche::DETAILS;
    return;
  }
  wlan.meldung = "";
  switch (t.art) {
    case TA_ZEICHEN: if (wlan.kennwort.length() < 63) wlan.kennwort += shiftAn ? t.shift : t.grund; break;
    case TA_LEER:    if (wlan.kennwort.length() < 63) wlan.kennwort += ' '; break;
    case TA_TAB:     wlan.zeigen = !wlan.zeigen; break;
    case TA_RUECK:   if (wlan.kennwort.length()) wlan.kennwort.remove(wlan.kennwort.length() - 1); break;
    case TA_ENTER:   wlan.kennwortFertig(); break;
    default: break;
  }
}

static void irLernen() {
  if (groveBelegt) { ir.meldung = T("Grove ist mit Display belegt", "Grove is used by the display"); return; }
  ir.meldung = T("Halt die Fernbedienung ran ...", "Hold the remote close ...");
  zeichnen();
  const bool ok = ir.lernen();
  ir.meldung = ok ? String(T("Code gelernt", "Code learned")) : String(T("Nichts empfangen", "Nothing received"));
  if (ok) buddy.finden(7);
}
static void irSpeichern() {               // als Flipper-.ir, damit "SD: .ir abspielen" sie zeigt
  const String s = "Filetype: IR signals file\nVersion: 1\n#\nname: Gelernt\n" + ir.dateiBlock();
  const String p = sd.neuDatei("/ir", "gelernt", "ir", s);
  ir.meldung = p.length() ? T("Gespeichert: ", "Saved: ") + p : T("SD-Karte prüfen", "Check SD card");
}


static void nfcSpeichern() {
  String inhalt;
  if (!nfcAndere()) {                       // NFC-A: Kopf wie bisher
    char k[48];
    snprintf(k, sizeof k, "ATQA: %04X\nSAK: %02X\n", nfc.atqa, nfc.sak);
    inhalt = "UID: " + nfc.uid + "\nTyp: " + nfc.typ + "\n" + k + "\n";
  }
  for (const auto &e : nfc.infos) inhalt += e.name + ": " + e.wert + "\n";
  const String p = sd.datei("/nfc", "karte", inhalt);
  nfc.meldung = p.length() ? T("Gespeichert: ", "Saved: ") + p : T("SD-Karte prüfen", "Check SD card");
}

// Kompletten Dump (alle Seiten) als eigene Datei auf SD ablegen.
static void nfcDumpSpeichern() {
  if (nfc.dumpSeiten <= 0 || nfc.dumpText.length() == 0) {
    nfc.meldung = nfc.dumpSeiten == -1 ? T("Nur NTAG/Ultralight", "Only NTAG/Ultralight") : T("Nichts gelesen", "Nothing read");
    return;
  }
  const String kopf = "UID: " + nfc.uid + "\nTyp: " + nfc.typ + "\n"
                    + "Seiten: " + String(nfc.dumpSeiten) + "\n\n";
  const String p = sd.datei("/nfc", "dump", kopf + nfc.dumpText);
  nfc.meldung = p.length() ? "Dump: " + p : T("SD-Karte prüfen", "Check SD card");
}

static void nfcLetztesWeg(String &s) {
  int n = s.length();
  while (n > 1 && ((uint8_t)s[n - 1] & 0xC0) == 0x80) n--;    // Umlaut ganz loeschen
  if (n > 0) s.remove(n - 1);
}
static bool nfcAufkleberDa() {
  if (nfc.karteDa && nfc.sak == 0) return true;
  nfcTextMeldung = T("Erst NTAG-Aufkleber auflegen", "Place an NTAG sticker first");
  return false;
}
static void nfcSchreibStart() {
  nfc.auftrag(nfc.schreibStart);
  nfc.schreibFertig = nfc.dumpFertig = nfc.klonFertig = false; nfc.emuMeldung = "";
  nfc.meldung = T("Schreibe...", "Writing...");
  nfcSchreib = false;
}

// Netzname und Passwort tippen. Das Passwort bleibt nur im Speicher, bis geschrieben ist
// oder die Seite "Karte lesen" verlassen wird.
static void nfcPassHolen() {                // gespeichertes Passwort zum Netznamen uebernehmen
  if (nfcPass.length()) return;
  nfcPass = wlan.kennwortVon(nfcSsid);
  nfcGespeichert = nfcPass.length() > 0;
}
static void nfcWlanTippen(const Taste &t) {
  String &s = nfcPassFeld ? nfcPass : nfcSsid;
  const bool offenOk = nfcOffenOk;
  nfcOffenOk = false;
  // Wird am Namen oder am Passwort etwas geaendert, gilt das gespeicherte Passwort nicht mehr.
  if (nfcGespeichert && (t.art == TA_RUECK || t.art == TA_LEER || (t.art == TA_ZEICHEN && !fnAn))) {
    nfcPass = ""; nfcGespeichert = false;
    if (t.art == TA_RUECK && nfcPassFeld) return;
  }
  if (t.art == TA_RUECK) {
    if (s.length()) nfcLetztesWeg(s); else nfcPassFeld = false;
  } else if (t.art == TA_ENTER) {
    if (!nfcSsid.length()) { nfcPassFeld = false; nfcTextMeldung = T("Netzname fehlt", "Network name missing"); return; }
    if (!nfcPassFeld) { nfcPassHolen(); nfcPassFeld = true; return; }
    const int n = nfcPass.length();
    bool hex = n == 64;
    for (int i = 0; hex && i < n; i++) hex = isxdigit((uint8_t)nfcPass[i]);
    if (n && (n < 8 || (n > 63 && !hex))) { nfcTextMeldung = T("Passwort: 8 bis 63 Zeichen", "Password: 8 to 63 characters"); return; }
    if (!nfcAufkleberDa()) { nfcOffenOk = offenOk; return; }
    if (!n && !offenOk) { nfcOffenOk = true; nfcTextMeldung = T("Ohne Passwort? Nochmal Enter", "No password? Enter again"); return; }
    nfcSchreibStart();
    nfc.schreibWlan = true; nfc.schreibInhalt = nfcSsid; nfc.schreibPass = nfcPass;   // erst nach auftrag()
  } else if ((t.art == TA_ZEICHEN && !fnAn) || t.art == TA_LEER) {
    if ((int)s.length() >= (nfcPassFeld ? 64 : 32)) { nfcTextMeldung = T("Mehr passt nicht", "No more room"); return; }
    s += t.art == TA_LEER ? ' ' : shiftAn ? t.shift : t.grund;
  }
}

// Text fuer den Aufkleber tippen, Enter schreibt ihn. Tab: WLAN-Aufkleber.
static void nfcTippen(const Taste &t) {
  nfcTextMeldung = "";
  if (fnAn && t.art == TA_ZEICHEN && t.grund == '`') { nfcSchreib = false; return; }
  if (t.art == TA_TAB) {
    nfcWlan = !nfcWlan; nfcOffenOk = false;
    if (nfcWlan && !nfcSsid.length()) {          // verbundenes WLAN samt Passwort vorschlagen
      if (wlan.verbunden()) { nfcSsid = WiFi.SSID(); nfcPassHolen(); }
      else nfcTextMeldung = T("Kein WLAN verbunden", "No Wi-Fi connected");
    }
    nfcPassFeld = nfcGespeichert;                // alles da: Enter schreibt sofort
    return;
  }
  if (nfcWlan) { nfcWlanTippen(t); return; }
  if (t.art == TA_RUECK) { nfcLetztesWeg(nfcText); return; }
  if (t.art == TA_ENTER) {
    String s = nfcText; s.trim();
    if (!s.length()) nfcTextMeldung = T("Noch kein Text", "No text yet");
    else if (nfcAufkleberDa()) { nfc.schreibInhalt = s; nfcSchreibStart(); }
    return;
  }
  if ((t.art == TA_ZEICHEN && !fnAn) || t.art == TA_LEER) {
    if (nfcText.length() >= NFC_TEXT_MAX) { nfcTextMeldung = T("Text ist voll", "Text is full"); return; }
    nfcText += t.art == TA_LEER ? ' ' : shiftAn ? t.shift : t.grund;
  }
}

static void notizTippen(const Taste &t) {
  notizMeldung = "";
  if (fnAn && t.art == TA_ZEICHEN && t.grund == '`') { seite = S_MENUE; return; }
  if (fnAn && t.art == TA_ZEICHEN && t.grund == 's') {
    if (!notizText.length()) { notizMeldung = T("Noch kein Text", "No text yet"); return; }
    const String n = sd.notiz(notizText);
    if (n.length()) { notizMeldung = T("Gespeichert: ", "Saved: ") + n; notizText = ""; }
    else notizMeldung = T("Nicht gespeichert, SD prüfen", "Not saved, check SD");
    return;
  }
  if (t.art == TA_RUECK) { if (notizText.length()) notizText.remove(notizText.length() - 1); return; }
  if (notizText.length() >= 1000) { notizMeldung = T("Notiz ist voll", "Note is full"); return; }
  if (t.art == TA_ZEICHEN && !fnAn) notizText += shiftAn ? t.shift : t.grund;
  if (t.art == TA_LEER)    notizText += ' ';
  if (t.art == TA_TAB)     notizText += "  ";
  if (t.art == TA_ENTER)   notizText += '\n';
}

static void loraTippen(const Taste &t) {
  const bool esc = (t.art == TA_ZEICHEN && t.grund == '`');
  // Back verlaesst ueberall wie ESC - ausser im Chat, dort loescht es Zeichen.
  const bool zurueck = esc || t.art == TA_RUECK;
  // --- Protokoll-Auswahl ---
  if (!lora.protoGewaehlt) {
    if (zurueck) { lora.beenden(); gps.beenden(); seite = S_MENUE; return; }
    if (t.art == TA_ZEICHEN && t.grund == ';') loraProtoWahl = (loraProtoWahl + 2) % 3;
    if (t.art == TA_ZEICHEN && t.grund == '.') loraProtoWahl = (loraProtoWahl + 1) % 3;
    if (t.art == TA_ENTER) {
      lora.proto = (LoRaFunk::Proto)loraProtoWahl;
      lora.meldung = "";
      if (LoRaFunk::cfgFuer(lora.proto).verfuegbar) {   // weiter zur Antennenabfrage
        lora.protoGewaehlt = true; lora.antenneOk = false;
      } else {                                          // noch nicht verfuegbar (MeshCore)
        lora.meldung = String(LoRaFunk::protoName(lora.proto)) + T(" folgt bald", " coming soon");
      }
    }
    return;
  }
  // --- Antennenabfrage (ESC zurueck zur Auswahl) ---
  if (!lora.antenneOk) {
    if (zurueck) { lora.protoGewaehlt = false; lora.meldung = ""; return; }
    if (t.art == TA_ZEICHEN && t.grund == 'j') { lora.antenneOk = true; lora.starten(sd.spi()); loraChatOben = 0; loraMenue = true; loraMenueWahl = 0; loraDetail = ""; loraKanaele = false; }
    return;
  }
  // --- Meshtastic/MeshCore: Text-Chat (kein Geräte/Radar), ESC zurueck zur Auswahl ---
  if (lora.proto != LoRaFunk::P_EIGEN) {
    if (!lora.an) {                     // Start fehlgeschlagen: ESC zurueck zur Auswahl
      if (zurueck) { lora.beenden(); lora.protoGewaehlt = false; lora.antenneOk = false; lora.meldung = ""; }
      return;
    }
    if (loraMenue && loraKanaele) {     // MeshCore-Kanaele
      lora.kanaeleSicher();
      if (loraKanalZeigen >= 0) { if (zurueck || t.art == TA_ENTER || t.art == TA_TAB) loraKanalZeigen = -1; return; }
      if (loraKanalNeu) {               // Texteingabe "Neuer Kanal"
        loraKanalFehler = "";
        if (esc) { loraKanalNeu = false; return; }
        switch (t.art) {
          case TA_ZEICHEN: if (!fnAn && loraKanalText.length() < 60) loraKanalText += shiftAn ? t.shift : t.grund; break;
          case TA_LEER:    if (loraKanalText.length() < 60) loraKanalText += ' '; break;
          case TA_RUECK:   if (loraKanalText.length()) loraKanalText.remove(loraKanalText.length() - 1); else loraKanalNeu = false; break;
          case TA_ENTER: {
            loraKanalFehler = lora.kanalHinzufuegen(loraKanalText);
            if (!loraKanalFehler.length()) {
              loraKanalNeu = false; loraKanalWahl = lora.mcKanalAktiv;
              if (LoRaFunk::kanalPrivat(lora.mcKanaele[loraKanalWahl])) loraKanalZeigen = loraKanalWahl;   // Schluessel gleich zeigen
            }
            break;
          }
          default: break;
        }
        return;
      }
      const int n = kanalN(), anz = (int)lora.mcKanaele.size();
      if (zurueck && !(t.art == TA_RUECK && loraKanalWahl > 0 && loraKanalWahl < anz)) { loraKanaele = false; return; }
      if (t.art == TA_ZEICHEN && t.grund == ';') loraKanalWahl = (loraKanalWahl + n - 1) % n;
      if (t.art == TA_ZEICHEN && t.grund == '.') loraKanalWahl = (loraKanalWahl + 1) % n;
      if (t.art == TA_RUECK && loraKanalWahl > 0 && loraKanalWahl < anz) {   // Del: Kanal loeschen
        lora.kanalLoeschen(loraKanalWahl); loraKanalWahl = min(loraKanalWahl, kanalN() - 1); return;
      }
      if (t.art == TA_TAB && loraKanalWahl < anz && LoRaFunk::kanalPrivat(lora.mcKanaele[loraKanalWahl])) { loraKanalZeigen = loraKanalWahl; return; }
      if (t.art == TA_ENTER) {
        if (loraKanalWahl >= anz) { loraKanalNeu = true; loraKanalText = ""; loraKanalFehler = ""; }
        else { lora.kanalWaehlen(loraKanalWahl); loraKanaele = false; }
      }
      return;
    }
    if (loraMenue) {                    // Untermenue: Chat / Nodes / Rolle bzw. Kanal + Visitenkarte
      if (zurueck) { lora.beenden(); lora.protoGewaehlt = false; lora.antenneOk = false; lora.meldung = ""; return; }
      if (t.art == TA_ZEICHEN && t.grund == ';') loraMenueWahl = (loraMenueWahl + loraMenueN() - 1) % loraMenueN();
      if (t.art == TA_ZEICHEN && t.grund == '.') loraMenueWahl = (loraMenueWahl + 1) % loraMenueN();
      const bool links  = t.art == TA_ZEICHEN && t.grund == ',';
      const bool rechts = t.art == TA_ZEICHEN && t.grund == '/';
      if (t.art == TA_ZEICHEN && (t.grund == ';' || t.grund == '.')) lora.meldung = "";
      if (loraMenueWahl == 3 && loraMc()) {                              // Visitenkarte senden
        if (t.art == TA_ENTER || rechts) lora.visitenkarteJetzt();
        return;
      }
      if (loraMenueWahl == 2 && loraMc()) {                              // Kanal-Liste oeffnen
        if (t.art == TA_ENTER || rechts) {
          lora.kanaeleSicher(); loraKanaele = true; loraKanalWahl = lora.mcKanalAktiv;
          loraKanalNeu = false; loraKanalZeigen = -1;
        }
        return;
      }
      if (loraMenueWahl == 2 && (t.art == TA_ENTER || links || rechts)) {   // Rolle wechseln
        lora.rolle = (lora.rolle + (links ? LoRaFunk::ROLLEN - 1 : 1)) % LoRaFunk::ROLLEN;
        speicher.putInt("mrolle", lora.rolle);
        lora.posGesendetAb = 0;           // Tracker / Lost & Found: gleich (nach GPS-Fix) senden
        return;
      }
      if (t.art == TA_ENTER || rechts) {
        loraMenue = false; lora.meldung = ""; lora.dmZiel = "";
        lora.ansicht = loraMenueWahl == 1 ? LoRaFunk::GERAETE : LoRaFunk::CHAT;
        lora.geraeteOben = 0; loraWahl = ""; loraChatOben = 0;
      }
      return;
    }
    if (loraDetail.length()) {          // Node-Details offen
      if (zurueck) loraDetail = "";
      else if (t.art == TA_ENTER && lora.dmMoeglich(loraDetail)) {   // MeshCore: privat schreiben
        lora.dmZiel = loraDetail; loraDetail = "";
        lora.ansicht = LoRaFunk::CHAT; loraChatOben = 0; lora.meldung = "";
      } else if (t.art == TA_ENTER) lora.schluesselHolen(loraDetail);   // Meshtastic: Schluessel fehlt noch
      return;
    }
    if (esc && lora.dmZiel.length()) {  // Privat-Chat verlassen -> zurueck zur Node-Liste
      lora.dmZiel = ""; lora.ansicht = LoRaFunk::GERAETE; lora.meldung = ""; return;
    }
    if (esc || (zurueck && lora.ansicht == LoRaFunk::GERAETE)) { loraMenue = true; lora.meldung = ""; return; }
    if (t.art == TA_TAB) {              // zwischen Chat und Node-Liste wechseln
      lora.dmZiel = "";
      lora.ansicht = (lora.ansicht == LoRaFunk::GERAETE) ? LoRaFunk::CHAT : LoRaFunk::GERAETE;
      lora.geraeteOben = 0; loraWahl = ""; loraChatOben = 0; return;
    }
    if (lora.ansicht == LoRaFunk::GERAETE) {   // Node-Liste blaettern
      if (t.art == TA_ENTER && !lora.geraete.empty()) { loraDetail = lora.geraete[loraWahlIndex()].name; return; }
      if (t.art == TA_ZEICHEN && t.grund == ';') loraWahlSchritt(-1);
      if (t.art == TA_ZEICHEN && t.grund == '.') loraWahlSchritt(1);
      return;
    }
    if (schnellAuf) { schnellTippen(t, lora.eingabe); return; }
    if (fnAn && t.art == TA_ZEICHEN && t.grund == 't') { schnellOeffnen(true); return; }
    if (fnAn && t.art == TA_ZEICHEN) {  // Chat blaettern
      if (t.grund == ';') { loraChatOben++;                          return; }
      if (t.grund == '.') { loraChatOben = max(0, loraChatOben - 1);  return; }
    }
    lora.meldung = "";
    switch (t.art) {
      case TA_ZEICHEN: if (!fnAn && lora.eingabe.length() < LoRaFunk::HOECHSTENS) lora.eingabe += shiftAn ? t.shift : t.grund; break;
      case TA_LEER:    if (lora.eingabe.length() < LoRaFunk::HOECHSTENS) lora.eingabe += ' '; break;
      case TA_RUECK:   if (lora.eingabe.length()) lora.eingabe.remove(lora.eingabe.length() - 1); break;
      case TA_ENTER:   lora.senden(); loraChatOben = 0; break;
      default: break;
    }
    return;
  }
  // --- Eigen-Modus ab hier ---
  if (!lora.an) {                       // Start fehlgeschlagen (kein Cap): ESC zurueck zur Auswahl
    if (zurueck) { lora.beenden(); lora.protoGewaehlt = false; lora.antenneOk = false; lora.meldung = ""; }
    return;
  }
  if (loraDetail.length()) { if (zurueck) loraDetail = ""; return; }     // Geraete-Details offen
  if (lora.ansicht == LoRaFunk::CHAT) {                                  // Schnelltexte
    if (schnellAuf) { schnellTippen(t, lora.eingabe); return; }
    if (fnAn && t.art == TA_ZEICHEN && t.grund == 't') { schnellOeffnen(true); return; }
  }
  if ((esc && fnAn) || (zurueck && lora.ansicht != LoRaFunk::CHAT)) { lora.beenden(); gps.beenden(); seite = S_MENUE; return; }
  if (t.art == TA_TAB) { lora.ansicht = (LoRaFunk::Ansicht)((lora.ansicht + 1) % 3); lora.geraeteOben = 0; loraWahl = ""; loraChatOben = 0; return; }
  if (lora.ansicht == LoRaFunk::GERAETE) {
    if (t.art == TA_ENTER && !lora.geraete.empty()) { loraDetail = lora.geraete[loraWahlIndex()].name; return; }
    if (t.art == TA_ZEICHEN && t.grund == ';') loraWahlSchritt(-1);
    if (t.art == TA_ZEICHEN && t.grund == '.') loraWahlSchritt(1);
    return;
  }
  // Chat: Fn + Pfeil-hoch/runter blaettert durch aeltere Nachrichten.
  if (lora.ansicht == LoRaFunk::CHAT && fnAn && t.art == TA_ZEICHEN) {
    if (t.grund == ';') { loraChatOben++;                               return; }
    if (t.grund == '.') { loraChatOben = max(0, loraChatOben - 1);      return; }
  }
  lora.meldung = "";
  switch (t.art) {
    case TA_ZEICHEN: if (!fnAn && lora.eingabe.length() < LoRaFunk::HOECHSTENS) lora.eingabe += shiftAn ? t.shift : t.grund; break;
    case TA_LEER:    if (lora.eingabe.length() < LoRaFunk::HOECHSTENS) lora.eingabe += ' '; break;
    case TA_RUECK:   if (lora.eingabe.length()) lora.eingabe.remove(lora.eingabe.length() - 1); break;
    case TA_ENTER:   lora.senden(); loraChatOben = 0; break;
    default: break;
  }
}

static void espnowTippen(const Taste &t) {
  // ESC: im Chat zurück zur Geräteliste, in der Geräteliste raus ins Hauptmenü.
  const bool escDa = (t.art == TA_ZEICHEN && t.grund == '`');
  if (espnow.an && espnow.ansicht == EspNowFunk::CHAT) {               // Schnelltexte
    if (schnellAuf) { schnellTippen(t, espnow.eingabe); return; }
    if (fnAn && t.art == TA_ZEICHEN && t.grund == 't') { schnellOeffnen(false); return; }
  }
  if (escDa) {
    if (!espnow.an) { espnow.beenden(); seite = S_ESPMENU; return; }
    if (espnow.ansicht == EspNowFunk::CHAT) {        // Chat -> Geräteliste (sucht wieder)
      espnow.ansicht = EspNowFunk::GERAETE; espnow.geraeteOben = 0; espnowChatOben = 0;
      espnow.scanStart();
    } else {                                          // Geräteliste -> Hauptmenü
      espnow.beenden(); seite = S_ESPMENU;
    }
    return;
  }
  if (!espnow.an) return;
  if (t.art == TA_TAB) {                                               // Ansicht wechseln
    espnow.ansicht = (EspNowFunk::Ansicht)((espnow.ansicht + 1) % 2);
    espnow.geraeteOben = 0; espnowChatOben = 0;
    if (espnow.ansicht == EspNowFunk::GERAETE) espnow.scanStart();     // Liste -> wieder suchen
    // Chat: Suche NICHT stoppen - sie läuft weiter, bis automatisch eingerastet
    // (sonst friert man vor dem Einrasten auf einem falschen Kanal ein).
    return;
  }
  if (espnow.ansicht == EspNowFunk::GERAETE) {
    const int anz = (int)espnow.geraete.size();
    if (t.art == TA_ZEICHEN && t.grund == ';') espnow.geraeteOben = max(0, espnow.geraeteOben - 1);          // Cursor hoch
    if (t.art == TA_ZEICHEN && t.grund == '.') espnow.geraeteOben = min(max(0, anz - 1), espnow.geraeteOben + 1); // Cursor runter
    if (t.art == TA_ZEICHEN && t.grund == ',') { espnow.scanStop(); espnow.kanalWeiter(-1); }  // Kanal runter, Suche stoppt
    if (t.art == TA_ZEICHEN && t.grund == '/') { espnow.scanStop(); espnow.kanalWeiter(+1); }  // Kanal hoch, Suche stoppt
    if (t.art == TA_ZEICHEN && (t.grund == 's' || t.grund == 'S')) espnow.scanStart();          // erneut suchen
    if (t.art == TA_ZEICHEN && (t.grund == 'a' || t.grund == 'A')) {     // Chat an ALLE (Broadcast)
      espnow.zielBroadcast();
      espnow.ansicht = EspNowFunk::CHAT; espnowChatOben = 0;             // Suche läuft weiter bis eingerastet
    }
    if (t.art == TA_ENTER && anz > 0) {                                  // markiertes Geraet -> Chat
      const int i = constrain(espnow.geraeteOben, 0, anz - 1);
      espnow.zielWaehlen(espnow.geraete[i]);                             // rastet auf dessen Kanal ein
      espnow.ansicht = EspNowFunk::CHAT; espnowChatOben = 0;
    }
    return;
  }
  // Chat: Fn + Pfeil-hoch/runter blaettert durch aeltere Nachrichten.
  if (fnAn && t.art == TA_ZEICHEN) {
    if (t.grund == ';') { espnowChatOben++;                              return; }
    if (t.grund == '.') { espnowChatOben = max(0, espnowChatOben - 1);   return; }
  }
  espnow.meldung = "";
  switch (t.art) {
    case TA_ZEICHEN: if (!fnAn && espnow.eingabe.length() < EspNowFunk::HOECHSTENS) espnow.eingabe += shiftAn ? t.shift : t.grund; break;
    case TA_LEER:    if (espnow.eingabe.length() < EspNowFunk::HOECHSTENS) espnow.eingabe += ' '; break;
    case TA_RUECK:   if (espnow.eingabe.length()) espnow.eingabe.remove(espnow.eingabe.length() - 1); break;
    case TA_ENTER:   espnow.senden(); espnowChatOben = 0; break;
    default: break;
  }
}

static void tasteVerarbeiten(const Taste &t) {
  if (seite == S_NOTIZ) { notizTippen(t); return; }
  if (seite == S_NFC && nfcSchreib) { nfcTippen(t); return; }
  if (seite == S_LORA)  { loraTippen(t); return; }
  if (seite == S_ESPNOW) { espnowTippen(t); return; }
  if (seite == S_WLAN && wlan.ansicht == WlanSuche::KENNWORT) { kennwortTippen(t); return; }
  if (seite == S_TASTEN) { tasteTippen(t); return; }
  if (seite == S_EINST && nameEdit) { nameTippen(t); return; }

  if (seite == S_IR && irFile == IRF_FERN) { fernTippen(t); return; }
  if (seite == S_BUDDY && kammer != K_AUS) { buddy.taste(); kammerTippen(t); return; }
  if (seite == S_IR && irFile == IRF_NEU)  { fernNeuTippen(t); return; }

  const char z = (t.art == TA_ZEICHEN) ? t.grund : 0;
  const bool hoch = (z == ';'), runter = (z == '.');
  const bool links = (z == ','), rechts = (z == '/');
  const bool enter = (t.art == TA_ENTER);
  const bool zurueck = (z == '`' || t.art == TA_RUECK);

  if (seite == S_MENUE) {
    // Navigieren mit links/rechts UND hoch/runter; Auswahl nur mit Enter.
    if (hoch || links)    menueWahl = (menueWahl + MENUE_N - 1) % MENUE_N;
    if (runter || rechts) menueWahl = (menueWahl + 1) % MENUE_N;
    if (z >= '1' && z <= '9' && z - '1' < MENUE_N) menueWahl = z - '1';
    if (enter) {
      seite = MENUE[menueWahl].ziel;
      if (seite == S_BUDDY) buddy.taste();
      if (seite == S_SDMENU) sdMenueWahl = 0;
      if (seite == S_UHRMENU) uhrMenueWahl = 0;
      if (seite == S_WLANMENU) wlanMenueWahl = 0;
      if (seite == S_AUDIO) { alScreen = AL_MENU; alWahl = 0; }
      if (seite == S_WLAN) wlan.starten();
      if (seite == S_GPS) { gpsMeldung = ""; gpsAnsicht = GA_MENUE; gpsMenueWahl = 0; kompRef = false; kompLetzt = millis(); gps.starten(); }
      if (seite == S_BT) { btScreen = BT_MENU; btMenuWahl = 0; }
      if (seite == S_NETZ) { netzScreen = NETZ_MENU; netzMenuWahl = 0; netz.meldung = ""; }
      if (seite == S_NOTIZ) notizMeldung = "";
      if (seite == S_LORA) { lora.protoGewaehlt = false; loraProtoWahl = 0; lora.fremdPakete = 0; lora.antenneOk = false; lora.meldung = ""; lora.ansicht = LoRaFunk::CHAT; lora.meinFix = false; gps.starten(); }
      if (seite == S_ESPMENU) espMenueWahl = 0;
      if (seite == S_NFC) { nfc.busExtern = &sd.spi(); nfc.starten(); nfcFile = NF_AUS; nfc.meldung = ""; nfcModus = NM_MENU; nfcMenuWahl = 0; nfcInfo = nfcInhalt = nfcSchreib = nfc.inhaltFertig = false; nfcWlanVergessen(); }
      if (seite == S_SUBGHZ) { funkScreen = FUNK_BAND; }
      if (seite == S_IR) { ir.bgoneStop(); ir.bgoneIdx = 0; ir.modus = Infrarot::HAUPT; ir.haupt = 0; ir.markeOffen = false; ir.lernBereit = false; ir.meldung = ""; irFile = IRF_AUS; flip.meldung = ""; }
      // Spielt schon etwas: Liste steht bereits - NICHT neu einlesen (sonst
      // rangeln Haupt-Task und Audio-Task um die SD -> Ruckler/Einfrieren).
      if (seite == S_MP3) {
        if (!mp3.belegt) { sd.oeffnen(); mp3.einlesen(); mp3Wahl = 0; }
        else mp3Wahl = mp3.aktuell;
      }
    }
  } else if (seite == S_ESPMENU) {
    if (hoch || runter) espMenueWahl = (espMenueWahl + 1) % ESPMENU_N;
    if (zurueck || links) seite = S_MENUE;
    else if (enter || rechts) {
      if (espMenueWahl == 0) {                 // startet in der Geraeteliste mit laufender Suche
        seite = S_ESPNOW;
        espnow.ansicht = EspNowFunk::GERAETE; espnow.geraeteOben = 0; espnowChatOben = 0;
        if (espnow.starten()) espnow.scanStart();
      } else { seite = S_ZWEIT; zweitVergessen = false; }
    }
  } else if (seite == S_ZWEIT) {
    const ZweitSchirm::Lage l = zweit.lage();
    const bool frage = zweitVergessen;
    zweitVergessen = false;
    if (l == ZweitSchirm::CODE) {
      if (enter) zweit.codeOk();
      else if (zurueck) zweit.codeNein();
    } else if (l == ZweitSchirm::KOPPELT) {
      if (zurueck) zweit.codeNein();
    } else if (zurueck) { if (!frage) seite = S_ESPMENU; }
    else if (z == 'k') zweitWeg();
    else if (l == ZweitSchirm::AUS) { if (enter || links || z == 'a') zweitEin(); }     // Pfeile: linker/rechter Kasten
    else if (enter && l == ZweitSchirm::GEFUNDEN) zweit.koppeln();
    else if (z == 'a' || rechts) zweitAus();
    else if (z == 'n' && !zweit.kabel && (l == ZweitSchirm::DA || l == ZweitSchirm::WARTET)) { if (frage) zweit.vergessen(); else zweitVergessen = true; }
  } else if (seite == S_SDMENU) {
    if (hoch)   sdMenueWahl = (sdMenueWahl + SDMENU_N - 1) % SDMENU_N;
    if (runter) sdMenueWahl = (sdMenueWahl + 1) % SDMENU_N;
    if (enter || rechts) {
      if (sdMenueWahl == 0) { sd.oeffnen(); seite = S_SD; }       // Dateiansicht
      else if (sdMenueWahl == 1) { webWahl = 0; if (!mp3.belegt) sd.oeffnen(); seite = S_WEB; }  // Web-Daten
      else {                                       // USB-Speicher: SD ganz an den PC geben
        if (mp3.belegt) mp3.stopp();
        if (web.laeuft) web.stoppen();
        gpsTrackBeenden();
        sd.oeffnen();
        usbMeldung = sd.da ? (usbSp.starten() ? "" : T("USB-Start fehlgeschlagen", "USB start failed")) : T("Keine SD-Karte", "No SD card");
        seite = S_USB;
      }
    }
    if (zurueck || links) seite = S_MENUE;
  } else if (seite == S_WLANMENU) {
    if (hoch)   wlanMenueWahl = (wlanMenueWahl + WLANMENU_N - 1) % WLANMENU_N;
    if (runter) wlanMenueWahl = (wlanMenueWahl + 1) % WLANMENU_N;
    if (zurueck || links) { seite = S_MENUE; }
    else if (enter || rechts) {
      if (wlanMenueWahl == 0) {                 // Netze suchen & verbinden
        wlan.starten();
        seite = S_WLAN;
      } else if (wlanMenueWahl == 1) {          // WLAN-Analyse
        wlanAnaSicht = 0; wlanOffenWahl = 0; wlanOffen.clear();
        wlan.starten();
        seite = S_WLANANA;
      } else if (wlanMenueWahl == 2) {          // Deauth-Waechter
        wache.starten(wlan.verbunden());
        seite = S_DEAUTH;
      } else if (wlanMenueWahl == 4) {          // Wardriving: braucht GPS, keine Verbindung
        wardrivingStarten();
      } else if (wlan.verbunden()) {
        if (wlanMenueWahl == 3) {               // Netzwerk-Tools: Geraete im Netz
          netz.netzScanStart(); netzWahl = 0; netz.meldung = "";
          netzScreen = NETZ_SCAN; seite = S_NETZ;
        }
      }
      // Netzwerk-Tools ohne Verbindung: nichts tun, der Hinweis unten zeigt den Status.
    }
  } else if (seite == S_AUDIO) {
    if (alScreen == AL_MENU) {
      if (hoch)   alWahl = (alWahl + AUDIO_MENU_N - 1) % AUDIO_MENU_N;
      if (runter) alWahl = (alWahl + 1) % AUDIO_MENU_N;
      if (zurueck || links) seite = S_MENUE;
      else if (enter || rechts) {
        alScreen = (AudioScreen)(AL_ANALYZER + alWahl);
        if (alScreen >= AL_ANALYZER && alScreen <= AL_REC) { mp3.stopp(); alMicWunsch = true; }
        if (alScreen == AL_MORSE) morse.reset();
        if (alScreen == AL_DTMF)  dtmf.reset();
        if (alScreen == AL_NOISE) { geraeusch.reset(); lampeAn = false; klatschN = 0; }
      }
    } else {                                    // in einem Werkzeug
      // Links verlaesst das Werkzeug ueberall ausser im Morse-Screen (dort = Ton tiefer).
      if (zurueck || (links && alScreen != AL_MORSE && alScreen != AL_FREQ)) {
        if (recAktiv) recStop();                 // laufende Aufnahme sauber abschliessen
        audioLab.beenden(); alMicWunsch = false; alScreen = AL_MENU;
      } else if (alScreen == AL_REC) {
        if (enter) { if (recAktiv) recStop(); else recStart(); }
      } else if (alScreen == AL_FREQ) {
        if (links)  { freqZiel = max(100, freqZiel - 50);  speicher.putInt("ffreq", freqZiel); }
        if (rechts) { freqZiel = min(6000, freqZiel + 50); speicher.putInt("ffreq", freqZiel); }
        if (hoch)   { freqSchwelle = constrain(freqSchwelle - 1.0f, 2.0f, 25.0f); speicher.putFloat("fsens2", freqSchwelle); }
        if (runter) { freqSchwelle = constrain(freqSchwelle + 1.0f, 2.0f, 25.0f); speicher.putFloat("fsens2", freqSchwelle); }
        if ((z == 'a' || z == 'A') && audioLab.spitzeMag > 0.0008f) {
          freqZiel = constrain((int)lroundf(audioLab.spitzeHz() / 50) * 50, 100, 6000);
          speicher.putInt("ffreq", freqZiel);
        }
      } else if (alScreen == AL_MORSE) {
        if (links)  { morseFreq = max(300, morseFreq - 50);  speicher.putInt("mfreq", morseFreq); }
        if (rechts) { morseFreq = min(1500, morseFreq + 50); speicher.putInt("mfreq", morseFreq); }
        if (hoch)   { morse.schwelleFaktor = constrain(morse.schwelleFaktor - 0.05f, 0.2f, 0.85f); speicher.putFloat("msens", morse.schwelleFaktor); }
        if (runter) { morse.schwelleFaktor = constrain(morse.schwelleFaktor + 0.05f, 0.2f, 0.85f); speicher.putFloat("msens", morse.schwelleFaktor); }
        if ((z == 'a' || z == 'A') && audioLab.spitzeMag > 0.0008f) {   // Auto-Tune auf staerksten Ton
          morseFreq = constrain((int)lroundf(audioLab.spitzeHz() / 50) * 50, 300, 1500);
          speicher.putInt("mfreq", morseFreq);
        }
        if (z == 'c' || z == 'C') morse.reset();
      } else if (alScreen == AL_DTMF) {
        if (z == 'c' || z == 'C') dtmf.reset();
      } else if (alScreen == AL_NOISE) {
        if (hoch)   { geraeusch.faktor = constrain(geraeusch.faktor - 1.0f, 2.0f, 12.0f); speicher.putFloat("gsens", geraeusch.faktor); }
        if (runter) { geraeusch.faktor = constrain(geraeusch.faktor + 1.0f, 2.0f, 12.0f); speicher.putFloat("gsens", geraeusch.faktor); }
        if (z == 'c' || z == 'C') { geraeusch.reset(); lampeAn = false; klatschN = 0; }
      }
    }
  } else if (seite == S_SD) {
    const int anzahl = sd.liste.size();
    if (z == 'r' && !sd.da && !mp3.belegt) { sd.oeffnen(); return; }
    if (hoch && anzahl)   sd.wahl = (sd.wahl + anzahl - 1) % anzahl;
    if (runter && anzahl) sd.wahl = (sd.wahl + 1) % anzahl;
    if ((enter || rechts) && anzahl) {
      if (sd.liste[sd.wahl].ordner) sd.hinein();
      else textOeffnen();
      return;
    }
    if ((zurueck || links) && !sd.zurueck()) seite = S_SDMENU;
  } else if (seite == S_WLAN) {
    const int anzahl = wlan.liste.size();
    if (wlan.verbindet) return;          // erst fertig verbinden
    if (zurueck || links) {
      if (wlan.ansicht == WlanSuche::DETAILS) wlan.ansicht = WlanSuche::LISTE;
      else { wlan.beenden(); seite = S_WLANMENU; }
    } else if (wlan.ansicht == WlanSuche::DETAILS) {
      if (z == 'v' && !wlan.verbundenMit(wlan.liste[wlan.wahl])) wlan.verbindenWollen();
      if (z == 't' && wlan.verbundenMit(wlan.liste[wlan.wahl]))  wlan.trennen();
      if (z == 'l') wlan.vergessen(wlan.liste[wlan.wahl].name);
    } else {
      if (hoch && anzahl)   wlan.wahl = (wlan.wahl + anzahl - 1) % anzahl;
      if (runter && anzahl) wlan.wahl = (wlan.wahl + 1) % anzahl;
      if ((enter || rechts) && anzahl && !wlan.laeuft) { wlan.meldung = ""; wlan.ansicht = WlanSuche::DETAILS; }
      if (z == 'r') wlan.starten();
    }
  } else if (seite == S_NETZ) {
    if (netzScreen == NETZ_MENU) {
      if (zurueck || links) { seite = S_MENUE; }
      else if (wlan.verbunden()) {
        if (hoch)   netzMenuWahl = (netzMenuWahl + 1) % 2;
        if (runter) netzMenuWahl = (netzMenuWahl + 1) % 2;
        if (enter || rechts) {
          if (netzMenuWahl == 0) { netz.netzScanStart(); netzWahl = 0; netzScreen = NETZ_SCAN; }
          else {
            wardrivingStarten();
          }
        }
      }
    } else if (netzScreen == NETZ_SCAN) {
      const int anzahl = netz.hosts.size();
      if (zurueck || links) { netz.netzScanStop(); seite = S_WLANMENU; }
      else if (z == 'r') { netz.netzScanStart(); netzWahl = 0; }
      else if (!netz.scanLaeuft && anzahl) {
        if (hoch)   netzWahl = (netzWahl + anzahl - 1) % anzahl;
        if (runter) netzWahl = (netzWahl + 1) % anzahl;
        if (enter || rechts) { netz.portScanStart(netz.hosts[netzWahl]); netzScreen = NETZ_PORT; }
      }
    } else if (netzScreen == NETZ_PORT) {
      if (zurueck || links) { netz.portScanStop(); netzScreen = NETZ_SCAN; }
    } else {  // NETZ_LOG
      if (zurueck || links) { wardrivingBeenden(); seite = S_WLANMENU; }
    }
  } else if (seite == S_BT) {
    const int anzahl = bt.liste.size();
    if (btScreen == BT_MENU) {
      if (hoch)   btMenuWahl = (btMenuWahl + BT_MENU_N - 1) % BT_MENU_N;
      if (runter) btMenuWahl = (btMenuWahl + 1) % BT_MENU_N;
      if (zurueck || links) { bt.beenden(); gps.beenden(); seite = S_MENUE; }
      if (enter || rechts) {
        if (btMenuWahl == 0) { bt.dauerLog = false; btScreen = BT_SCAN; bt.starten(); }
        else if (btMenuWahl == 1) { bt.dauerLog = true; btScreen = BT_SCAN; btGesehen.clear(); btLogZahl = 0; wigleBtDatei = ""; gps.starten(); bt.starten(); }
        else if (btMenuWahl == 2) { btScreen = BT_BEACON; bt.beaconStart(); }
        else if (btMenuWahl == 3) { btScreen = BT_TASTE; bt.meldung = ""; bt.tasteStart(); }
        else if (btMenuWahl == 4) { btScreen = BT_TRACKER; bt.trackerStart(0); }
        else if (btMenuWahl == 5) { btScreen = BT_TRACKER; bt.trackerStart(1); }
        else { btScreen = BT_FERN; fernModus = 0; wackelAn = false; wackelZahl = 0; fernLetzte = ""; bt.tasteStart(); }
      }
    } else if (btScreen == BT_TRACKER) {
      const int n = bt.tracker.size();
      if (bt.jagd) {
        if (zurueck || links) bt.jagd = false;        // zurück zur Liste
      } else {
        if (hoch && n)   bt.trackerWahl = (bt.trackerWahl + n - 1) % n;
        if (runter && n) bt.trackerWahl = (bt.trackerWahl + 1) % n;
        if ((enter || rechts) && n) {                 // ausgewählten Tracker orten
          const Bluetooth::Tracker &t = bt.tracker[bt.trackerWahl];
          bt.jagdAdresse = t.adresse; bt.jagdArt = t.art;
          bt.jagdDbm = t.dbm; bt.jagdWann = millis(); bt.jagd = true;
        }
        if (zurueck || links) { bt.trackerStop(); btScreen = BT_MENU; }
      }
    } else if (btScreen == BT_BEACON) {
      if (zurueck || links) { bt.beaconStop(); btScreen = BT_MENU; }
    } else if (btScreen == BT_FERN) {
      // HID-Codes: USB HID Usage Tables (Keyboard 0x07, Consumer 0x0C).
      if (t.art == TA_TAB) { fernModus = (fernModus + 1) % 3; fernLetzte = ""; }
      else if (zurueck) { wackelAn = false; bt.tasteStop(); btScreen = BT_MENU; }
      else if (fernModus == 0) {
        if (rechts || runter) { bt.taste(0x4F); fernLetzte = T("weiter", "next"); }        // Pfeil rechts
        if (links || hoch)    { bt.taste(0x50); fernLetzte = T("zurück", "back"); }        // Pfeil links
        if (enter)            { bt.taste(0x3E); fernLetzte = T("Start (F5)", "Start (F5)"); }    // F5
        if (z == 'b')         { bt.taste(0x05); fernLetzte = T("schwarz (B)", "black (B)"); }   // B
        if (z == 'e')         { bt.taste(0x29); fernLetzte = T("Ende (Esc)", "End (Esc)"); }    // Escape
      } else if (fernModus == 1) {
        if (enter)  { bt.medienTaste(0xCD); fernLetzte = "Play/Pause"; }
        if (rechts) { bt.medienTaste(0xB5); fernLetzte = T("nächster Titel", "next track"); }
        if (links)  { bt.medienTaste(0xB6); fernLetzte = T("voriger Titel", "previous track"); }
        if (hoch)   { bt.medienTaste(0xE9); fernLetzte = T("lauter", "louder"); }
        if (runter) { bt.medienTaste(0xEA); fernLetzte = T("leiser", "quieter"); }
        if (z == 'm') { bt.medienTaste(0xE2); fernLetzte = T("stumm", "mute"); }
      } else {
        if (enter) { wackelAn = !wackelAn; wackelAb = millis(); fernLetzte = ""; }
      }
    } else if (btScreen == BT_TASTE) {
      if (enter && bt.tasteVerbunden) btTippen();
      if (zurueck || links) { bt.tasteStop(); btScreen = BT_MENU; }
    } else if (bt.zeigeGatt) {
      // GATT-Bericht: blättern, speichern, zurück zur Detailansicht
      const int letzte = max(0, (int)bt.gatt.size() - BT_GATT_ZEILEN);
      if (hoch)   bt.gattOben = max(0, bt.gattOben - 1);
      if (runter) bt.gattOben = min(letzte, bt.gattOben + 1);
      if (z == 's' && !bt.gatt.empty()) btSpeichern();
      if (zurueck || links) { bt.zeigeGatt = false; bt.meldung = ""; }
    } else if (bt.details) {
      if (z == 'c' && !bt.gattStart) { bt.gattStart = true; bt.meldung = T("Verbinde ...", "Connecting ..."); }
      if (zurueck || links) bt.details = false;
    } else {
      if (zurueck || links) { bt.scanStop(); gps.beenden(); btScreen = BT_MENU; }
      if (hoch && anzahl)   bt.wahl = (bt.wahl + anzahl - 1) % anzahl;
      if (runter && anzahl) bt.wahl = (bt.wahl + 1) % anzahl;
      if ((enter || rechts) && anzahl && !bt.laeuft) bt.details = true;
      if (z == 'r') bt.starten();
    }
  } else if (seite == S_IR) {
    if (irFile != IRF_AUS) {                 // Datei-Browser offen
      if (irFile == IRF_FLISTE) {            // eigene Fernbedienungen
        const int n = sd.da ? (int)flip.eintraege.size() + 1 : 0;
        if (zurueck || links) { irFile = IRF_AUS; flip.meldung = ""; }
        else if (n) {
          if (hoch)   irFileWahl = (irFileWahl + n - 1) % n;
          if (runter) irFileWahl = (irFileWahl + 1) % n;
          if (enter || rechts) {
            if (irFileWahl == 0) { fernNeuName = ""; flip.meldung = ""; irFile = IRF_NEU; }
            else if (flip.eintraege[irFileWahl - 1].ordner) { flip.hinein(irFileWahl - 1); irFileWahl = 0; }
            else fernOeffnen(flip.pfadVon(irFileWahl - 1), IRF_FLISTE, false);
          }
        }
        return;
      }
      if (irFile == IRF_DATEI) {
        const int n = flip.eintraege.size();
        if (zurueck || links) { if (!flip.hoch()) irFile = IRF_AUS; else irFileWahl = 0; }
        else if (n) {
          if (hoch)   irFileWahl = (irFileWahl + n - 1) % n;
          if (runter) irFileWahl = (irFileWahl + 1) % n;
          if (enter || rechts) {
            flip.meldung = "";
            if (flip.eintraege[irFileWahl].ordner) { flip.hinein(irFileWahl); irFileWahl = 0; }
            else if (flip.irOeffnen(flip.pfadVon(irFileWahl))) { irFile = IRF_KNOPF; irFileWahl = 0; }
            else flip.meldung = T("Leer / kein IR", "Empty / no IR");
          }
        }
      } else {                               // IRF_KNOPF
        const int n = flip.irKnopf.size();
        if (zurueck || links) { irFile = IRF_DATEI; irFileWahl = 0; flip.meldung = ""; }
        else if (n) {
          if (hoch)   irFileWahl = (irFileWahl + n - 1) % n;
          if (runter) irFileWahl = (irFileWahl + 1) % n;
          if (enter || rechts) { irFileSend = irFileWahl; flip.meldung = T("Sende ...", "Sending ..."); }
          if (t.art == TA_TAB) fernOeffnen(flip.irPfad, IRF_KNOPF, false);   // als Fernbedienung zeigen
        }
      }
      return;
    }
    if (ir.modus == Infrarot::HAUPT) {
      if (hoch)   ir.haupt = (ir.haupt + IR_HAUPT_N - 1) % IR_HAUPT_N;
      if (runter) ir.haupt = (ir.haupt + 1) % IR_HAUPT_N;
      if (enter || rechts) {
        ir.markeOffen = false; ir.lernBereit = false; ir.meldung = "";
        switch (ir.haupt) {                  // Menue -> Modus (Reihenfolge in irHaupt)
          case 0: fernListeStart(); break;   // eigene Fernbedienungen
          case 1: ir.modus = Infrarot::FERNSEHER; break;
          case 2: ir.modus = Infrarot::BGONE; ir.bgoneLaeuft = false; ir.bgoneIdx = 0; break;
          case 3: ir.modus = Infrarot::LERNEN; break;
          case 4: ir.modus = Infrarot::STOEREN; break;
          case 5:                            // SD: .ir abspielen (auch alte gelernte .txt)
            sd.oeffnen();
            flip.meldung = sd.da ? "" : T("Keine SD-Karte", "No SD card");
            if (sd.da) flip.browserStart("/ir", ".ir|.txt");
            irFile = IRF_DATEI; irFileWahl = 0;
            break;
        }
      }
      if (zurueck || links) seite = S_MENUE;
    } else if (ir.modus == Infrarot::FERNSEHER) {
      ir.meldung = "";
      const int anzahl = ir.markeOffen ? IR_BEFEHLE : IR_MARKEN_N;
      int &w = ir.markeOffen ? ir.befehl : ir.marke;
      if (hoch)   w = (w + anzahl - 1) % anzahl;
      if (runter) w = (w + 1) % anzahl;
      if (enter || rechts) { if (ir.markeOffen) ir.senden(); else { ir.markeOffen = true; ir.befehl = 0; } }
      if (zurueck || links) { if (ir.markeOffen) ir.markeOffen = false; else ir.modus = Infrarot::HAUPT; }
    } else if (ir.modus == Infrarot::LERNEN) {
      if (enter) irLernen();
      if (z == 't' && ir.lernBereit) { ir.gelerntSenden(); ir.meldung = T("Gesendet", "Sent"); }
      if (z == 's' && ir.lernBereit) irSpeichern();
      if (zurueck || links) ir.modus = Infrarot::HAUPT;
    } else if (ir.modus == Infrarot::STOEREN) {
      if (enter && !ir.stoert) ir.stoerStart();
      if (zurueck || links) { if (ir.stoert) ir.stoerStop(); else ir.modus = Infrarot::HAUPT; }
    } else {  // BGONE "Alle TV aus"
      if (enter && !ir.bgoneLaeuft) ir.bgoneStart();
      if (zurueck || links) {
        if (ir.bgoneLaeuft) ir.bgoneStop();
        else { ir.bgoneIdx = 0; ir.modus = Infrarot::HAUPT; }
      }
    }
  } else if (seite == S_GPS) {
    if (gpsAnsicht == GA_MENUE) {
      if (hoch)   gpsMenueWahl = (gpsMenueWahl + GPSMENU_N - 1) % GPSMENU_N;
      if (runter) gpsMenueWahl = (gpsMenueWahl + 1) % GPSMENU_N;
      if (enter || rechts) { gpsMeldung = ""; gpsAnsicht = (GpsAnsicht)(GA_ORT + gpsMenueWahl); }
      if (zurueck || links) { gpsTrackBeenden(); gps.beenden(); seite = S_MENUE; }
    } else {
      if (gpsAnsicht == GA_ORT && z == 's') gpsMerken();
      if (gpsAnsicht == GA_ORT && z == 'a') gpsTrackUmschalten();
      if (gpsAnsicht == GA_ZIEL) {
        zieleLaden();
        if (z == 's') zielSpeichern();
        if (t.art == TA_TAB) { zielWahl = (zielWahl + 1) % ZIELE; gpsMeldung = ""; zielSAb = 0; zielAngekommen = false; }
      }
      if (zurueck || links) gpsAnsicht = GA_MENUE;
    }
  } else if (seite == S_WAAGE) {
    if (zurueck || links) seite = S_MENUE;
    const bool reset = (z == 'r' || z == 'R');
    if (imu.vorhanden && (enter || reset)) {        // Enter: aktuelle Lage = eben, R: echte Waagerechte
      waageNullX = reset ? 0 : imu.neigungX();
      waageNullY = reset ? 0 : imu.neigungY();
      speicher.putFloat("wnx", waageNullX);
      speicher.putFloat("wny", waageNullY);
    }
  } else if (seite == S_TEXT) {
    const int letzte = max(0, (int)textZeilen.size() - textSichtbar());
    if (hoch)   textOben = max(0, textOben - 1);
    if (runter) textOben = min(letzte, textOben + 1);
    if (zurueck || links) { textZeilen.clear(); textZeilen.shrink_to_fit(); seite = S_SD; }
  } else if (seite == S_NFC) {
    if (nfcFile == NF_DATEI) {
      // Dump-Datei-Browser: auswaehlen -> laden -> spaeter mit K schreiben.
      const int n = flip.eintraege.size();
      if (hoch && n)   nfcFileWahl = (nfcFileWahl - 1 + n) % n;
      if (runter && n) nfcFileWahl = (nfcFileWahl + 1) % n;
      if ((enter || rechts) && n) {
        if (flip.eintraege[nfcFileWahl].ordner) { flip.hinein(nfcFileWahl); nfcFileWahl = 0; }
        else {
          const String t = sd.leseDatei(flip.pfadVon(nfcFileWahl).c_str());
          const int s = nfc.dateiLaden(t);
          nfc.meldung = s <= 4 ? String(T("Datei unlesbar", "File unreadable"))
                      : nfc.dumpFehler.length() ? nfc.dumpFehler + T(" - kein E", " - no E")
                      : String(T("Geladen: E emulieren, K klonen", "Loaded: E emulate, K clone"));
          nfcFile = NF_AUS;
        }
      }
      if (zurueck || links) { if (!flip.hoch()) nfcFile = NF_AUS; else nfcFileWahl = 0; }
    } else if (nfc.emuAktiv) {
      // Im Emulations-Modus: ESC beendet die Emulation, zurueck zum Leser.
      if (zurueck || links) { nfc.emuStop(); nfcEmuState = 255; }
    } else {
    if (nfcModus == NM_MENU) {
      if (hoch)   nfcMenuWahl = (nfcMenuWahl - 1 + NFC_MENU_N) % NFC_MENU_N;
      if (runter) nfcMenuWahl = (nfcMenuWahl + 1) % NFC_MENU_N;
      if (enter || rechts) { nfcModus = (NfcModus)(NM_LESEN + nfcMenuWahl); nfcInfo = false; nfc.ccLoeschen(); nfcCcAuto = false; nfc.meldung = ""; nfcKMachen = nfcKGelesen = nfc.schreibFertig = false; nfcKVersuch = 0; nfcKText = nfcTextMeldung = ""; }
      if (zurueck || links) { nfc.beenden(); nfcDumpOffen = false; seite = S_MENUE; }
      return;
    }
    if (nfcModus == NM_CARD) {
      if ((z == 'c' || z == 'C') && nfc.karteDa && (nfc.sak & 0x20)) { nfc.ccLoeschen(); nfc.ccStart = true; }
      if (zurueck || links) { nfc.ccStart = false; nfc.ccLoeschen(); nfcModus = NM_MENU; }
      return;
    }
    if (nfcModus == NM_KRUEMEL) {
      nfcTextMeldung = "";
      if (!nfcKMachen) {
        if (z == 'w') { nfc.auftraegeLoeschen(); nfcKMachen = true; nfcKText = ""; }
        if (zurueck || links) { nfc.auftraegeLoeschen(); nfcModus = NM_MENU; nfc.meldung = ""; }
        return;
      }
      if (hoch || runter) nfcKWahl = 1 - nfcKWahl;
      if (enter && nfcAufkleberDa()) {
        nfc.schreibInhalt = String(KRUEMEL_LINK) + KRUEMEL_ART[nfcKWahl];
        nfcSchreibStart();
        nfcKMachen = false;
      }
      if (zurueck || links) nfcKMachen = false;
      nfcKGelesen = nfc.karteDa;                      // erst nach neuem Auflegen auswerten
      return;
    }
    if (nfcInhalt) {                        // lesbarer Inhalt: blaettern, zurueck
      if (hoch)   nfcInhaltAb = max(0, nfcInhaltAb - 1);
      if (runter) nfcInhaltAb = min(max(0, (int)nfcZeilen.size() - nfcSichtbar()), nfcInhaltAb + 1);
      if (z == 'p' && nfcPassDa()) { nfcPassZeigen = !nfcPassZeigen; nfcInhaltZeilen(); nfcInhaltAb = min(nfcInhaltAb, max(0, (int)nfcZeilen.size() - nfcSichtbar())); }
      if (zurueck || links) { nfcInhalt = nfcPassZeigen = false; nfcZeilen.clear(); nfcZeilen.shrink_to_fit(); nfc.inhalt.clear(); }
      return;
    }
    if (nfcInfo) {                          // Detailseite: blaettern, sichern, zurueck
      const int letzte = ((int)nfc.infos.size() - 1) / NFC_INFO_ZEILEN * NFC_INFO_ZEILEN;   // seitenweise
      if (hoch)   nfcInfoAb = max(0, nfcInfoAb - NFC_INFO_ZEILEN);
      if (runter) nfcInfoAb = min(letzte, nfcInfoAb + NFC_INFO_ZEILEN);
      if (z == 's') nfcSpeichern();
      if (zurueck || links) { nfcInfo = false; nfc.meldung = ""; }
      return;
    }
    if (enter && (nfcAndere() ? nfc.andereDa : nfc.karteDa) && !nfc.infos.empty()) {
      nfc.auftraegeLoeschen();
      nfcInfo = true; nfcInfoAb = 0; nfc.meldung = "";
      return;
    }
    if (nfcAndere()) {                      // NFC-B/F/V: nur ansehen und sichern
      if (z == 's' && nfc.andereDa) nfcSpeichern();
      if (zurueck || links) { nfcModus = NM_MENU; nfc.meldung = ""; }
      return;
    }
    if (z == 's' && nfc.karteDa) nfcSpeichern();
    if (z == 'd' && nfc.karteDa && nfc.sak == 0) {
      nfc.auftrag(nfc.dumpStart); nfc.dumpFertig = false; nfc.klonFertig = false;
      nfcDumpOffen = true; nfc.meldung = T("Lese alle Seiten...", "Reading all pages...");
    }
    if (z == 'k' && nfc.karteDa && nfc.sak == 0 && nfc.dumpSeiten > 4) {
      nfc.auftrag(nfc.klonStart); nfc.klonFertig = false; nfc.dumpFertig = false;
      nfc.meldung = T("Schreibe auf Tag...", "Writing to tag...");
    }
    if (z == 'e' && (nfc.dumpDatei || nfc.sak == 0)) {   // Emulieren (nur NTAG/Ultralight)
      if (!nfc.emuStart()) { nfc.meldung = nfc.emuMeldung; nfc.emuMeldung = ""; }   // Grund immer sichtbar in der Fusszeile
      nfcEmuState = 255;
    }
    if (z == 'i') {                         // Inhalt lesbar zeigen: Karte, sonst geladener Dump
      if (nfc.karteDa && nfc.sak == 0) { nfc.auftrag(nfc.inhaltStart); nfc.meldung = T("Lese Inhalt...", "Reading content..."); }
      else if (nfc.karteDa)     nfc.meldung = T("Nur NTAG/Ultralight", "Only NTAG/Ultralight");
      else if (nfc.dumpDatei) { nfc.inhaltAusDump(); nfcInhaltZeigen(); }
      else                      nfc.meldung = T("Erst Aufkleber auflegen", "Place a sticker first");
      return;
    }
    if (z == 'w') {                         // Aufkleber beschreiben: Text tippen (Vorschlag von SD)
      nfc.auftraegeLoeschen();
      if (!nfcText.length()) {
        String inh = sd.leseDatei("/nfc/schreib.txt");
        const int nl = inh.indexOf('\n'); if (nl >= 0) inh = inh.substring(0, nl);
        inh.trim();
        if (inh.length() <= NFC_TEXT_MAX) nfcText = inh;
      }
      nfcSchreib = true; nfcTextMeldung = ""; nfc.schreibFertig = false;
      return;
    }
    if (z == 'l') {                         // Dump aus Datei laden (dann K schreibt)
      nfc.auftraegeLoeschen();
      flip.browserStart("/nfc", ".txt"); nfcFile = NF_DATEI; nfcFileWahl = 0;
    }
    if (zurueck || links) { nfc.auftraegeLoeschen(); nfcWlanVergessen(); nfcModus = NM_MENU; nfc.meldung = ""; }
    }
  } else if (seite == S_SUBGHZ) {
    if (funkScreen == FUNK_BAND) {
      if (hoch)   funkBandWahl = (funkBandWahl + 2) % 3;
      if (runter) funkBandWahl = (funkBandWahl + 1) % 3;
      if (zurueck || links) seite = S_MENUE;
      if (enter || rechts) {
        funk.band = funkBandWahl;
        funkScreen = FUNK_ANTENNE;              // erst Antenne-Abfrage, dann einschalten
      }
    } else if (funkScreen == FUNK_ANTENNE) {
      if (zurueck || links) funkScreen = FUNK_BAND;
      if (z == 'j') {
        funk.busExtern = &sd.spi();
        funk.starten();
        funkScreen = FUNK_MENU; funkMenuWahl = 0;
      }
    } else if (funkScreen == FUNK_MENU) {
      if (hoch)   funkMenuWahl = (funkMenuWahl + FUNK_MENU_N - 1) % FUNK_MENU_N;
      if (runter) funkMenuWahl = (funkMenuWahl + 1) % FUNK_MENU_N;
      // Zurueck zur Band-Auswahl: Funk aus, dann ist Antennenwechsel sicher.
      if (zurueck || links) { funk.beenden(); funkScreen = FUNK_BAND; }
      if (enter || rechts) {
        if (funkMenuWahl == 0)      { funk.empfangZuruecksetzen(); funk.peakReset(); funkScreen = FUNK_RSSI; }
        else if (funkMenuWahl == 1) { funk.scanBereich(); funkScreen = FUNK_SCAN; }
        else if (funkMenuWahl == 2) { funk.meldung = ""; funk.empfangZuruecksetzen(); funkScreen = FUNK_REC; }
        else {                        // SD: .sub abspielen
          sd.oeffnen();
          funk.meldung = sd.da ? "" : T("Keine SD-Karte", "No SD card");
          if (sd.da) flip.browserStart("/subghz", ".sub");
          funkFileWahl = 0; funkScreen = FUNK_FILE;
        }
      }
    } else if (funkScreen == FUNK_FILE) {
      const int n = flip.eintraege.size();
      if (zurueck || links) { if (!flip.hoch()) { funk.meldung = ""; funkScreen = FUNK_MENU; } else funkFileWahl = 0; }
      else if (n) {
        if (hoch)   funkFileWahl = (funkFileWahl + n - 1) % n;
        if (runter) funkFileWahl = (funkFileWahl + 1) % n;
        if (enter || rechts) {
          if (flip.eintraege[funkFileWahl].ordner) { flip.hinein(funkFileWahl); funkFileWahl = 0; }
          else { funkFilePfad = flip.pfadVon(funkFileWahl); funk.meldung = T("Sende ...", "Sending ..."); }
        }
      }
    } else if (funkScreen == FUNK_RSSI) {
      if (z == 'r') funk.peakReset();
      if (zurueck || links) funkScreen = FUNK_MENU;
    } else if (funkScreen == FUNK_SCAN) {
      if (zurueck || links) { funk.empfangZuruecksetzen(); funkScreen = FUNK_MENU; }
    } else {  // FUNK_REC
      if (z == 'a') { funkAktion = 1; funk.meldung = T("Höre zu (3s)...", "Listening (3s)..."); }
      if (z == 's' && funk.kanten > 0) { funkAktion = 2; funk.meldung = T("Sende...", "Sending..."); }
      if (zurueck || links) { funk.empfangZuruecksetzen(); funk.meldung = ""; funkScreen = FUNK_MENU; }
    }
  } else if (seite == S_USB) {
    if (!usbSp.an) { if (zurueck || links || enter) seite = S_SDMENU; }
    else if (zurueck || UsbSpeicher::ausgeworfen) usbSp.beendenUndNeustart();
  } else if (seite == S_WLANANA) {
    if (links || rechts) wlanAnaSicht = 1 - wlanAnaSicht;
    if (z == 'r' && !wlan.laeuft) { wlanOffen.clear(); wlan.starten(); }
    if (wlanAnaSicht == 1 && !wlanOffen.empty()) {
      const int n = wlanOffen.size();
      if (hoch)   wlanOffenWahl = (wlanOffenWahl + n - 1) % n;
      if (runter) wlanOffenWahl = (wlanOffenWahl + 1) % n;
    }
    if (zurueck) { wlan.beenden(); seite = S_WLANMENU; }
  } else if (seite == S_DEAUTH) {
    if (zurueck || links) {
      wache.stoppen();
      if (!wlan.verbunden()) WiFi.mode(WIFI_OFF);
      seite = S_WLANMENU;
    }
  } else if (seite == S_UHRMENU) {
    if (hoch)   uhrMenueWahl = (uhrMenueWahl + UHRMENU_N - 1) % UHRMENU_N;
    if (runter) uhrMenueWahl = (uhrMenueWahl + 1) % UHRMENU_N;
    if (enter || rechts) {
      if (uhrMenueWahl == 0) seite = S_UHR;
      else if (uhrMenueWahl == 1) { weckerEdit = false; seite = S_WECKER; }
      else { weltWahl = 4; seite = S_WELTZEIT; }        // startet bei Berlin
    }
    if (zurueck || links) seite = S_MENUE;
  } else if (seite == S_UHR) {
    if (zurueck || links) seite = S_UHRMENU;
  } else if (seite == S_WELTZEIT) {
    if (hoch)   weltWahl = (weltWahl + STAEDTE_N - 1) % STAEDTE_N;
    if (runter) weltWahl = (weltWahl + 1) % STAEDTE_N;
    if (zurueck || links) seite = S_UHRMENU;
  } else if (seite == S_WECKER) {
    if (weckerEdit) {
      int &w = weckerFeld == 0 ? editH : editM;
      const int n = weckerFeld == 0 ? 24 : 60;
      if (hoch)   w = (w + 1) % n;
      if (runter) w = (w + n - 1) % n;
      if (links || rechts) weckerFeld = 1 - weckerFeld;
      if (enter)  { weckerH = editH; weckerM = editM; weckerAn = true; weckerEdit = false; weckerLetzt = -1; weckerSpeichern(); }
      if (zurueck) weckerEdit = false;
    } else {
      if (enter)  { editH = weckerH; editM = weckerM; weckerFeld = 0; weckerEdit = true; }
      if (z == 'w') { weckerAn = !weckerAn; weckerSpeichern(); }
      if (zurueck || links) seite = S_UHRMENU;
    }
  } else if (zurueck) {
    if (seite == S_BUDDY && buddyRaum && raumFragen) raumFragen = false;   // Detail -> Uebersicht
    else if (seite == S_BUDDY && buddyRaum)          buddyRaum = false;     // Raum -> Kruemel
    else seite = S_MENUE;
  } else if (seite == S_BUDDY) {
    buddy.taste();
    if (buddyRaum && raumFragen) {            // Detailseite: scrollen, ESC (oben) schliesst
      if (hoch)   buddy.fragenBlaettern(-1);
      if (runter) buddy.fragenBlaettern(1);
    } else if (buddyRaum) {                   // Uebersicht: Trophaee mit Pfeilen waehlen
      if (links)  raumWahl = (raumWahl + B_ANZ - 1) % B_ANZ;
      if (rechts) raumWahl = (raumWahl + 1) % B_ANZ;
      if (hoch || runter) raumWahl = (raumWahl + 4) % B_ANZ;
      if (enter)  { raumFragen = true; buddy.fragenReset(); }   // Enter -> Kruemel fragen
      if (t.art == TA_TAB && buddy.kammerOffen()) { kammer = K_MENUE; kammerWahl = 0; }   // Geheimraum
    } else {
      if (z == 'f') buddy.fuettern();
      if (z == 's') buddy.streicheln();
      if (enter)  { buddyRaum = true; raumFragen = false; }   // Enter oeffnet den Raum
      if (links)  seite = S_MENUE;
    }
  } else if (seite == S_EINST) {
    if (zurueck) { seite = S_MENUE; einstellungenAufSd(); }
    else {
      if (hoch)   einstWahl = (einstWahl + EINST_N - 1) % EINST_N;
      if (runter) einstWahl = (einstWahl + 1) % EINST_N;
      if (einstWahl == 8) {                     // System: eigene Seite oeffnen
        if (rechts || enter) seite = S_SYSTEM;
      } else if (einstWahl == 9) {              // LoRa-Name tippen
        if (rechts || enter) { nameNeu = lora.geraetName; nameEdit = true; }
      } else {
        if (links)  einstellungAendern(-1);
        if (rechts || enter) einstellungAendern(1);
      }
    }
  } else if (seite == S_SYSTEM) {
    if (updZustand == 1) {
      if (enter) updAusfuehren();
      else if (zurueck || links) updZustand = 0;
    } else if (updZustand == 3) {
      if (zurueck || links || enter) updZustand = 0;
    } else if (updZustand == 0) {
      if (z == 'u' || z == 'U') updSuchen();
      else if (z == 'n') {                          // nach neuer Version schauen
        if (neuV.zustand == NeuVersion::NEU) neuVBild = true;
        else if (neuV.zustand == NeuVersion::LAEUFT) {}
        else if (!wlan.verbunden()) neuVText = T("Kein WLAN", "No Wi-Fi");
        else neuVText = neuV.starten(FW_VERSION) ? T("Suche ...", "Checking ...") : T("RAM ist knapp", "Low on RAM");
      }
      else if (zurueck || links) { neuVText = ""; seite = S_EINST; }   // System sitzt unter Einstellungen
    }
  } else if (seite == S_MP3) {
    const int n = mp3.dateien.size();
    if (zurueck) { seite = S_MENUE; }                 // Menue - Musik laeuft weiter
    else if (hoch && n)   mp3Wahl = (mp3Wahl + n - 1) % n;   // Pfeil hoch: Liste
    else if (runter && n) mp3Wahl = (mp3Wahl + 1) % n;       // Pfeil runter: Liste
    else if (enter && n) {                                   // Enter: Abspielen / Pause
      if (mp3.belegt && mp3.aktuell == mp3Wahl) mp3.pauseUmschalten();
      else { mp3.abspielen(mp3Wahl); buddy.finden(9); }
    }
    else if (links)  mp3.voriger();                   // Pfeil links: voriger Titel
    else if (rechts) mp3.naechster();                 // Pfeil rechts: naechster Titel
    else if (t.art == TA_LEER) { Serial.printf("[KEY] stop @%lu\n", (unsigned long)millis()); mp3.stopp(); }  // Leertaste: Stop
    else if (z == ']')  mp3.leiser();                 // ] leiser
    else if (z == '\\') mp3.lauter();                 // \ lauter
    else if (z == 'p')  mp3.pauseUmschalten();        // Komforttaste
  } else if (seite == S_WEB) {
    if (zurueck || links) { seite = S_SDMENU; }   // zurueck - Server laeuft ggf. weiter
    else if (hoch)   webWahl = (webWahl + WEB_AKTION_N - 1) % WEB_AKTION_N;
    else if (runter) webWahl = (webWahl + 1) % WEB_AKTION_N;
    else if (enter || rechts) {
      if (webWahl == 0) {                        // Netzwerk: an <-> aus
        if (web.laeuft && web.modus == WebDatei::NETZWERK) web.stoppen();
        else if (wlan.verbunden()) web.starteNetzwerk(WiFi.localIP());
        else web.meldung = T("Erst im WLAN-Menü verbinden!", "Connect in Wi-Fi menu first!");
      } else {                                   // Hotspot: an <-> aus
        if (web.laeuft && web.modus == WebDatei::HOTSPOT) web.stoppen();
        else web.starteHotspot();
      }
    }
  } else if (links) {
    seite = S_MENUE;
  }
}

// Einstellungen + Kruemel-Stand auf SD sichern (nur wenn Karte da, nur bei Aenderung).
// Nicht waehrend USB-Speicher (dann gehoert die Karte dem PC).
static void einstellungenAufSd() {
  if (usbSp.an) return;
  if (!sd.da) sd.oeffnen();
  sdNimm();
  einstSicherung::sichern(sd.da);
  sdGib();
}

// Ein Tastendruck, von der Tastatur oder vom Zweitbildschirm.
static void tasteDruck(const Taste &t) {
  letzteEingabe = millis();              // fuer den Leerlauf-Gag
  if (weckerKlingelt) {                  // beim Klingeln: S = schlummern, sonst aus
    if (t.art == TA_ZEICHEN && t.grund == 's') schlummerBis = millis() + 5UL * 60 * 1000;
    weckerAus();
    return;
  }
  if (neuVBild) {                        // Hinweis auf neue Version gelesen
    neuVBild = false;
    speicher.putString("vgesehen", neuV.text);
    return;
  }
  tasteVerarbeiten(t);
  letzteEingabe = millis();
  if (zweit.an) zweit.aktivitaet();
  nachrichtNeu = false; boteStufe = 0;   // Taste = Nachricht gesehen (LED aus, kein Bote)
  if (gagLaeuft) { gagLaeuft = false; gagNaechste = millis() + 30000; }  // Gag bei Eingabe abbrechen
  if (menuKruemel) { menuKruemel = false; menuNaechste = millis() + random(12000, 30000); }  // Menue-Kruemel weg bei Eingabe
  if (raumAuto) raumAuto = false;        // Auto-Besuch wird bei Eingabe zum normalen (manuellen) Raum
}

// --- Bedienung vom Zweitbildschirm ------------------------------------
// Das Display meldet nur, was angetippt wurde (krdp.h). Hier werden daraus dieselben Tasten
// wie auf der Tastatur, deshalb verhaelt sich jede Seite wie gewohnt.
// Senden, Loeschen und alles, was nach aussen wirkt, bleibt der Enter-Taste am Cardputer vorbehalten.
static bool tippNurHier() {
  switch (seite) {
    case S_IR:     return irFile == IRF_KNOPF || (irFile == IRF_AUS && ir.modus != Infrarot::HAUPT && ir.markeOffen);
    case S_SUBGHZ: return funkScreen == FUNK_FILE && funkFileWahl < (int)flip.eintraege.size() && !flip.eintraege[funkFileWahl].ordner;
    case S_LORA:   return lora.proto != LoRaFunk::P_EIGEN && loraMenue && !loraKanaele && loraMenueWahl >= 2 && !(loraMc() && loraMenueWahl == 2);   // Rolle, Visitenkarte
    case S_NFC:    return nfcModus == NM_KRUEMEL && nfcKMachen;          // beschreibt den Aufkleber
    case S_BT:     return btScreen == BT_MENU && btMenuWahl == 2;        // Beacon sendet sofort
    case S_SDMENU: return sdMenueWahl == 2;                              // USB-Speicher: danach folgt ein Neustart
    default:       return false;
  }
}
// Auf diesen Seiten tun die Pfeiltasten mehr als blaettern (Text tippen, senden, verstellen).
static bool tippKeinePfeile() {
  switch (seite) {
    case S_NOTIZ: case S_TASTEN: case S_WECKER: case S_ZWEIT: return true;
    case S_WLAN:   return wlan.ansicht == WlanSuche::KENNWORT;
    case S_NFC:    return nfcSchreib;
    case S_EINST:  return nameEdit;
    case S_IR:     return irFile == IRF_NEU || irFile == IRF_FERN;
    case S_BT:     return btScreen == BT_FERN || btScreen == BT_TASTE;
    case S_LORA:   return loraKanaele && (loraKanalNeu || loraKanalZeigen >= 0);
    case S_AUDIO:  return alScreen != AL_MENU;
    default:       return false;
  }
}
static void tippTaste(TastenArt art, char z) {
  const bool fn = fnAn, sh = shiftAn;
  fnAn = art == TA_ZEICHEN; shiftAn = false;         // Fn+ESC verlaesst auch Textfelder, Fn+Pfeil blaettert im Chat
  tasteDruck({ art, z, z, MOD_KEINE });
  fnAn = fn; shiftAn = sh;
}
// Tasten des Musikplayers
static uint8_t tippMusik(uint8_t taste) {
  if (seite != S_MP3 || mp3.dateien.empty()) return KTE_ALT;
  switch (taste) {
    case MT_VORIGER:   tippTaste(TA_ZEICHEN, ','); break;
    case MT_SPIELEN:   if (mp3.belegt) tippTaste(TA_ZEICHEN, 'p'); else tippTaste(TA_ENTER, 0); break;
    case MT_STOP:      tippTaste(TA_LEER, ' '); break;
    case MT_NAECHSTER: tippTaste(TA_ZEICHEN, '/'); break;
    case MT_LEISER:    tippTaste(TA_ZEICHEN, ']'); break;
    case MT_LAUTER:    tippTaste(TA_ZEICHEN, '\\'); break;
    default: return KTE_NEIN;
  }
  return KTE_OK;
}
static uint8_t tippAusfuehren(const k_tipp_t &t) {
  if (weckerKlingelt) { if (t.art != KT_ZURUECK) return KTE_NEIN; tippTaste(TA_ZEICHEN, '`'); return KTE_OK; }
  if (seite == S_USB && usbSp.an) return KTE_NEIN;   // Verlassen startet neu
  switch (t.art) {
    case KT_ZURUECK: tippTaste(TA_ZEICHEN, '`'); return KTE_OK;
    case KT_HOCH:
    case KT_RUNTER:
      if (zweitGeheim() || tippKeinePfeile()) return KTE_NEIN;
      tippTaste(TA_ZEICHEN, t.art == KT_HOCH ? ';' : '.');
      return KTE_OK;
    case KT_MUSIK: return t.stand == zweit.listenStand() ? tippMusik(t.zeile) : KTE_ALT;
    case KT_OEFFNEN:
    case KT_WAEHLEN: break;
    default: return KTE_NEIN;
  }
  if (zweitGeheim() || tippKeinePfeile()) return KTE_NEIN;
  zeichnen();                                        // aktueller Stand des Menues
  const int ziel = mit.ausschnittAb + t.zeile;
  if (!mit.menueN || ziel >= mit.menueN || t.stand != zweit.listenStand()) return KTE_ALT;
  const Seite vorher = seite;
  const int weg = ziel - mit.menueWahl;
  for (int i = abs(weg); i > 0; i--) tippTaste(TA_ZEICHEN, weg > 0 ? '.' : ';');
  if (weg) zeichnen();
  // Steht die Auswahl jetzt wirklich auf dem, was angetippt wurde?
  if (seite != vorher || !mit.menueN || mit.menueWahl != ziel || mit.menuePruef != t.pruef) return KTE_ALT;
  if (t.art == KT_WAEHLEN) return KTE_OK;
  if (tippNurHier()) return KTE_HIER;
  tippTaste(TA_ENTER, 0);
  return KTE_OK;
}

// Startbild: Kruemel vor seinem Haeuschen, unten melden sich die Teile fertig.
static bool startTeil[4] = {};
static void startZeigen(int ab) {
  const char *const NAMEN[4] = { T("Tasten", "Keys"), "SD", T("Ton", "Sound"), T("WLAN", "Wi-Fi") };
  buddy.streifenweise(display, ab, [&](M5Canvas &c, int y0) {
    szene::startHimmel(c, y0, FW_NAME, "Version " FW_VERSION);
    Buddy::sitzend(c, 2, 30, y0);
    szene::startLeiste(c, y0, NAMEN, startTeil, 4);
  });
}
static void startFertig(int teil, bool ok) { startTeil[teil] = ok; startZeigen(Buddy::LETZTER_STREIFEN); }

void setup() {
  Serial.begin(115200);
  // NVS leer (Flash komplett geloescht / andere Firmware dazwischen)? Dann die
  // Sicherung von der SD-Karte zurueckholen, BEVOR irgendetwas geladen wird.
  if (einstSicherung::anzahl() == 0) {
    sd.oeffnen();
    sdNimm();
    const int n = einstSicherung::laden(sd.da);
    sdGib();
    Serial.printf("[ADV] Einstellungen von SD geladen: %d\n", n);
  }
  einstellungenLaden();
  setenv("TZ", ZEITZONE, 1);
  tzset();
  wlan.beginnen();
  // autoVerbinden() macht einen blockierenden WLAN-Scan (~1-2s) - erst NACH dem
  // ersten Zeichnen aufrufen, damit das Menue sofort da ist (siehe Ende setup()).

  display.init();
  display.setRotation(ROTATION);
  helligkeitSetzen();
  W = display.width();
  H = display.height();

  bild.setColorDepth(8);             // 8 Bit: nur rund 32 KB RAM
  if (!bild.createSprite(W, H)) {
    display.fillScreen(0xF800);
    display.drawString(T("Zu wenig RAM", "Not enough RAM"), 8, 8);
    while (true) delay(1000);
  }
  stil::beginnen(bild);

  if (!buddy.beginnen(display, speicher)) Serial.println("[ADV] Buddy: zu wenig RAM");
  buddy.ueber = ueberSeite;
  const uint32_t startAb = millis();
  startZeigen(0);
  tastaturOk = tastatur.beginnen();
  startFertig(0, tastaturOk);
  Serial.printf("[ADV] IMU BMI270: %s\n", imu.beginnen() ? "ok" : "nicht gefunden");
  ton.beginnen();
  sdSchlossErzeugen();               // SD-Zugriff zwischen MP3-Task und Hauptablauf absichern
  mp3.starten();                     // Hintergrund-Audio-Task (Core 0)
  if (!usbSp.an && !sd.da) sd.oeffnen();
  startFertig(1, sd.da);
  startFertig(2, true);
  buddy.piepst = [] { if (seite == S_BUDDY && kruemelTon) ton.spielen(TON_PIEP); };
  zweit.chatHolen = zweitChatzeile;
  funkFreigeben = [](bool wlanAus) { if (zweit.kabel) return; zweit.pauseMelden(wlanAus ? KW_BLUETOOTH : KW_FUNK); zweit.stoppen(wlanAus); if (wlanAus) mit.aufraeumen(); };
  zweit.kabel = speicher.getBool("zkabel", false);
  if (speicher.getBool("zweit", false)) zweit.einschalten();   // war beim Ausschalten an
  buddy.stunde = [] { tm z; return uhrzeit(z) ? z.tm_hour : -1; };
  neopixelWrite(21, 0, 0, 0);        // RGB-LED aus
  Serial.printf("[ADV] Board=%d %dx%d Tastatur=%d RAM frei=%u\n",
                (int)display.getBoard(), W, H, (int)tastaturOk, (unsigned)ESP.getFreeHeap());
  akku = akkuProzent();
  lora.meinAkku = akku;                 // fuer die Meshtastic-Akkumeldung
  wlan.autoVerbindenStart();   // WLAN-Suche laeuft im Hintergrund (nicht blockierend)
  startFertig(3, true);
  const uint32_t gezeigt = millis() - startAb;
  if (gezeigt < 1500) delay(1500 - gezeigt);   // das Startbild kurz stehen lassen
  zeichnen();
  // Beim Start NICHT auf die SD schreiben: Aenderungen liegen im Flash (NVS), die
  // Sicherung erfolgt beim Verlassen der Einstellungen bzw. alle 30 Min bei Aenderung.
  // Hier nur die Karte oeffnen und den vorhandenen Stand als Vergleichsbasis merken.
  if (!usbSp.an) {
    sdNimm();
    einstSicherung::grundstand(sd.da);
    sdGib();
  }
}

void loop() {
  // MESSPUNKT: erkennt, wenn der Hauptablauf laenger als 300 ms haengt.
  {
    static uint32_t letzterLoop = 0;
    const uint32_t nun = millis();
    if (letzterLoop && nun - letzterLoop > 300)
      Serial.printf("[LOOP] stall %lu ms\n", (unsigned long)(nun - letzterLoop));
    letzterLoop = nun;
  }

  // MP3-Player belegt den I2S-Bus und haelt eine SD-Datei offen:
  // Toene sperren und SD nicht neu einhaengen, solange etwas geladen ist.
  ton.gesperrt  = mp3.belegt;
  sd.behalten   = mp3.belegt;
  if (audioLab.aktiv) ton.gesperrt = true;   // Mic (I2S0) + Ton (I2S1) teilen BCK/WS -> kein TX nebenbei
  web.takt();                        // Web-GUI bedienen, falls eingeschaltet

  // Sicherung: Mikro aus, falls man das Audio Lab auf anderem Weg verlassen hat.
  if (audioLab.aktiv && seite != S_AUDIO) { if (recAktiv) recStop(); audioLab.beenden(); alMicWunsch = false; }
  if (schnellAuf && seite != S_LORA && seite != S_ESPNOW) schnellAuf = false;
  if (espnow.an && seite != S_ESPNOW) espnow.beenden();   // Sicherung: ESP-NOW/WLAN aus

  bool neu = false;
  if (mp3.ramKnapp) {                            // Musik geht vor: Funk zum Display kurz abgeben, Titel noch einmal starten
    mp3.ramKnapp = false;
    if (zweit.an && zweit.ramAbgeben()) mp3.abspielen(mp3.aktuell);
  }
  if (zweit.an) {                                // Zweitbildschirm: laeuft im Hintergrund, Funkteil nur, wenn es frei ist
    zweitWerte();
    const bool frei = !espnow.an && !wache.an && !bt.aktiv() && !usbSp.an && !wlan.beschaeftigt() && !wardriving
                   && !(web.laeuft && web.modus == WebDatei::HOTSPOT);
    if (zweit.takt(frei, wlan.verbunden())) neu = true;
    if (mit.nachholen && millis() - mit.zuletzt >= Mitschnitt::TAKT) { mit.nachholen = false; neu = true; }
    static uint32_t zweitAb = 0;                 // "gefunden" kann auch ohne Taste wieder verfallen
    if (seite == S_ZWEIT && millis() - zweitAb >= 1000) { zweitAb = millis(); neu = true; }
  }

  uint8_t nummer;
  bool gedrueckt;
  weckerTakt(neu);
  k_tipp_t tipp;
  if (zweit.an && zweit.tippHolen(tipp)) { zweit.tippAntwort(tippAusfuehren(tipp)); neu = true; }
  while (tastaturOk && tastatur.ereignis(nummer, gedrueckt)) {
    const Taste t = taste_aus_nummer(nummer);
    if (t.art == TA_MOD) {
      if (t.mod == MOD_SHIFT) shiftAn = gedrueckt;
      if (t.mod == MOD_FN)    fnAn = gedrueckt;
      continue;
    }
    if (!gedrueckt || t.art == TA_NICHTS) continue;
    tasteDruck(t);
    neu = true;
  }

  // Ab Level 10 kommentiert Kruemel, wo man zuletzt war (einmal pro Besuch).
  static Seite zuletztBesucht = S_MENUE;
  static uint32_t zuletztAb = 0;
  if (seite != S_MENUE && seite != S_BUDDY) { zuletztBesucht = seite; zuletztAb = millis(); }

  // Hauptmenue-Modus: nach ein paar Sekunden Leerlauf kommt Kruemel ins Menue und
  // lebt sein Eigenleben (wandern, fragen, schlafen, aufwachen, wieder rauslaufen).
  if (seite == S_MENUE) {
    if (!menuKruemel && millis() - letzteEingabe > 6000 && millis() > menuNaechste) {
      menuKruemel = true; buddy.menuBetreten(); menuAb = millis(); neu = true;
      if (zuletztBesucht != S_MENUE && millis() - zuletztAb < 180000 && random(100) < 70)
        buddy.kommentar(seitenKommentar(zuletztBesucht));
      zuletztBesucht = S_MENUE;
    }
    if (menuKruemel) {
      if (buddy.istWeg()) {               // rausgelaufen -> Auftritt beendet, spaeter wieder
        menuKruemel = false; menuNaechste = millis() + random(8000, 20000);
      } else if (millis() - menuAb >= 500) {  // Rueckfall; sonst im Takt der Animation (unten)
        menuAb = millis(); neu = true;
      }
    }
  } else if (menuKruemel) {
    menuKruemel = false; menuNaechste = millis() + random(12000, 30000);
  }
  if (seite != S_MENUE) buddy.menuFreigeben();   // grossen Menue-Canvas nur im Menue halten

  // Leerlauf-Gag: wenn eine Weile nichts passiert, laeuft der grosse Kruemel
  // einmal unten durchs Bild (nur auf ruhigen Seiten, NICHT im Hauptmenue).
  if (!gagLaeuft && gagErlaubt() && seite != S_MENUE && millis() - letzteEingabe > 12000 && millis() > gagNaechste) {
    gagLaeuft = true; gagX = -buddy.laufBreite(); gagFrame = 0; gagAb = millis(); neu = true;
    if (kruemelTon) ton.spielen(TON_PIEP);   // Kruemel piepst, wenn er loslaeuft
  }
  // Zweitbildschirm kostet Akku: Kruemel erinnert daran, und bei fast leerem Akku geht er aus.
  static uint32_t zweitErinnertAb = 0, zweitDaAb = 0, zweitLeerAb = 0;
  static bool zweitWarAn = false, zweitLeerAus = false;
  if (zweit.an != zweitWarAn) { zweitWarAn = zweit.an; zweitErinnertAb = zweitDaAb = millis(); }
  if (akku > 20) zweitLeerAus = false;
  if (!zweit.an || zweit.kabel || akku < 0 || akku > 15 || zweitLeerAus) zweitLeerAb = millis();
  if (zweit.an && !zweit.kabel) {
    const uint32_t t = millis();
    if (zweit.verbunden()) zweitDaAb = t;
    const char *hinweis = nullptr;
    if (t - zweitLeerAb >= 60000) {                // eine Minute lang hoechstens 15 %; danach darf man ihn wieder einschalten
      zweitAus(); zweitLeerAus = true; hinweis = "Akku leer, Funk aus!";
    } else if (zweit.verbunden() ? t - zweitErinnertAb >= 30 * 60000UL : t - zweitDaAb >= 5 * 60000UL && t - zweitErinnertAb >= 10 * 60000UL)
      hinweis = zweit.verbunden() ? "Display ist noch an!" : "Display-Funk ist an!";
    if (hinweis && boteStufe == 0 && !nachrichtNeu) { boteText = hinweis; boteStufe = 1; zweitErinnertAb = t; neu = true; }
  }
  // Bote: nach dem Nachrichten-Ton (und ohne Tastendruck) kommt Kruemel vorbei.
  if (boteStufe == 1 && !ton.spielt && millis() - nachrichtAb > 400 && !weckerKlingelt) {
    if (!nachrichtNeu && !boteText) boteStufe = 0;
    else if (seite == S_MENUE) {               // im Menue: sein Menue-Auftritt mit Blase
      menuKruemel = true; buddy.menuBetreten(); menuAb = millis();
      buddy.ereignis(0, boteText ? boteText : T("Neue Nachricht!", "New message!"));
      if (kruemelTon) ton.spielen(TON_PIEP);
      boteStufe = 0; neu = true;
    } else if (seite == S_BUDDY) {             // auf seiner Seite ist er ja schon
      buddy.ereignis(0, boteText ? boteText : T("Neue Nachricht!", "New message!"));
      if (kruemelTon) ton.spielen(TON_PIEP);
      boteStufe = 0; neu = true;
    } else if (gagErlaubt()) {                 // sonst: unten reinlaufen
      gagLaeuft = true; gagX = -buddy.laufBreite(); gagFrame = 0; gagAb = millis();
      boteStufe = 2; neu = true;
    }                                          // andere Seiten: warten, bis eine passende offen ist
  }
  if (gagLaeuft) {
    if (!gagErlaubt()) { gagLaeuft = false; gagNaechste = millis() + 30000; if (boteStufe > 1) boteStufe = 0; }
    else if (boteStufe == 3) {                 // steht in der Mitte, Sprechblase
      if (millis() - boteAb >= 4500) { boteStufe = 4; neu = true; }
    } else if (millis() - gagAb >= 90) {
      gagAb = millis();
      gagFrame = (gagFrame + 1) % buddy.laufBilder();
      gagX += 7;
      if (boteStufe == 2 && gagX >= (W - buddy.laufBreite()) / 2) {
        boteStufe = 3; boteAb = millis(); gagFrame = 0;
        if (kruemelTon) ton.spielen(TON_PIEP);
      }
      if (gagX > W) {
        gagLaeuft = false; gagNaechste = millis() + random(20000, 50000); buddy.vorbeiGeschaut(bereichVonSeite(seite));  // einmal durch -> XP (global + Bereich)
        if (boteStufe) boteStufe = 0;
      }
      neu = true;
    }
  }

  // Suchscheibe dreht sich, solange gesucht wird.
  static uint32_t suchAb = 0;
  if (((wlan.laeuft && (seite == S_WLAN || seite == S_WLANANA)) || (seite == S_BT && btScreen == BT_SCAN && bt.laeuft && !bt.dauerLog))
      && millis() - suchAb >= 60) { suchAb = millis(); neu = true; }

  // Die System-Seite zaehlt mit:
  static uint32_t letzte = 0;
  const bool zaehlt = seite == S_SYSTEM || seite == S_UHR || seite == S_GPS || seite == S_MENUE || seite == S_USB || seite == S_WELTZEIT;
  // USB-Speicher: hat der PC ausgeworfen, sauber zurueck (Neustart).
  if (seite == S_USB && usbSp.an && UsbSpeicher::ausgeworfen) usbSp.beendenUndNeustart();
  if (zaehlt && millis() - letzte >= 1000) { letzte = millis(); neu = true; }

  // MP3-Seite laeuft lebendig: ~10x/s neu zeichnen (Lauftext, Spektrum, Zeit,
  // und damit Titelwechsel/ID3 ohne Tastendruck erscheinen).
  static uint32_t mp3Ab = 0;
  if (seite == S_MP3 && millis() - mp3Ab >= 90) { mp3Ab = millis(); neu = true; }
  static uint32_t fernAb = 0;              // Fernbedienung: Taste kurz gelb, Hilfe wechselt, Cursor blinkt
  if (seite == S_IR && (irFile == IRF_FERN || irFile == IRF_NEU) && millis() - fernAb >= 150) { fernAb = millis(); neu = true; }

  // Radar-Sweep dauernd drehen: LoRa-Seite im Radar ~16x/s neu zeichnen.
  static uint32_t loraAb = 0;
  if (seite == S_LORA && lora.an && lora.ansicht == LoRaFunk::RADAR && millis() - loraAb >= 60) {
    loraAb = millis(); neu = true;
  }
  // Meshtastic/MeshCore-Mithoerstatus ~2x/s neu zeichnen, damit der Paketzaehler laeuft.
  static uint32_t loraMitAb = 0;
  if (seite == S_LORA && lora.an && lora.proto != LoRaFunk::P_EIGEN && millis() - loraMitAb >= 500) {
    loraMitAb = millis(); neu = true;
  }

  static uint32_t akkuAb = 0;
  if (millis() - akkuAb >= 5000) {
    akkuAb = millis();
    const int p = akkuProzent();
    if (abs(p - akku) >= 2) { akku = p; neu = true; }
  }

  if (neuVTakt()) neu = true;
  wlan.autoTakt();             // Start-Autoconnect im Hintergrund abwickeln (nicht blockierend)
  if (wlan.takt()) {
    if (seite == S_WLANANA) wlanOffenSammeln();
    if (wlan.neue) {
      buddy.ereignis(wlan.neue, "Neue Netze!"); buddy.imBereich(B_WLAN, 4); buddy.finden(10); wlan.neue = 0;
      if (!wardriving) ton.spielen(TON_FREUDE);      // beim Wardriving nicht dauernd piepsen
    }
    // Wardriving: neue APs mit GPS-Ort mitschreiben und sofort weiter suchen.
    if (seite == S_NETZ && netzScreen == NETZ_LOG && wardriving) {
      netzLogSchreiben();
      wlan.starten();
    }
    neu = true;
  }

  // Netzwerk-Scan / Port-Scan Schritt fuer Schritt (haelt die Anzeige fluessig).
  if (seite == S_NETZ) {
    if (netzScreen == NETZ_SCAN && netz.scanLaeuft) { netz.netzScanSchritt(); neu = true; }
    if (netzScreen == NETZ_PORT && netz.portLaeuft) { netz.portScanSchritt(); neu = true; }
    if (wardriving) gps.takt();
  }

  if (seite == S_DEAUTH && wache.takt()) {
    if (wache.rate >= WlanWache::SCHWELLE) ton.spielen(TON_PIEP);
    neu = true;
  }

  // BLE-Tastatur/Fernbedienung: Kopplung hat sich geaendert -> neu zeichnen.
  static bool hidVorher = false;
  if (bt.tasteVerbunden != hidVorher) { hidVorher = bt.tasteVerbunden; neu = true; }
  // Maus-Wackler: alle 30 s 1 Pixel hin und zurueck (haelt den PC wach).
  if (seite == S_BT && btScreen == BT_FERN && wackelAn && bt.tasteVerbunden && millis() - wackelAb >= 30000) {
    wackelAb = millis();
    bt.mausBewegen(1, 0); bt.mausBewegen(-1, 0);
    wackelZahl++; neu = true;
  }

  if (bt.takt()) {
    neu = true;
    // Dauer-Log: neue Geraete mitschreiben und sofort weiter suchen.
    if (seite == S_BT && btScreen == BT_SCAN && bt.dauerLog) {
      btLogSchreiben();
      bt.starten();
    }
    // Tracker-Finder: laufend weitersuchen; beim Orten piepsen, wenn ganz nah.
    if (seite == S_BT && btScreen == BT_TRACKER) {
      if (bt.jagd && millis() - bt.jagdWann < 8000 && bt.jagdDbm > -55) ton.spielen(TON_PIEP);
      bt.starten();
    }
  }
  // Mit Zweitbildschirm: Bluetooth nach der Suche abschalten, damit er die Liste zeigen kann.
  if (zweit.an && !zweit.kabel && seite == S_BT && bt.aktiv() && !bt.laeuft && !bt.gattStart && (btScreen == BT_MENU || (btScreen == BT_SCAN && !bt.dauerLog)))
    bt.funkAus();
  if (seite == S_IR && ir.stoert) ir.stoerTakt();
  if (seite == S_IR && ir.bgoneLaeuft) { ir.bgoneTakt(); neu = true; }
  if (seite == S_NFC) {
    if (nfcFile != NF_AUS) {
      /* im Dump-Datei-Browser: NFC-Feld nicht abfragen (SD teilt sich den Bus) */
    } else if (nfc.emuAktiv) {
      uint8_t st = nfc.emuTakt();
      if (st != nfcEmuState) { nfcEmuState = st; neu = true; }
    } else if (nfcInfo || nfcInhalt) {
      /* Detailseite: Anzeige bleibt stehen, auch wenn die Karte weg ist */
    } else if (nfcAndere()) {
      if (nfc.taktAndere(nfcModus == NM_B ? m5::nfc::NFC::B : nfcModus == NM_F ? m5::nfc::NFC::F : m5::nfc::NFC::V)) neu = true;
    } else if (nfc.takt()) neu = true;
    static bool nfcWar = false;                   // Fundstueck "Schluessel": erste gelesene Karte
    const bool nfcDa = nfc.karteDa || nfc.andereDa;
    if (nfcDa && !nfcWar) buddy.finden(8);
    nfcWar = nfcDa;
    // Kruemel-Aufkleber: aufgelegten NTAG einmal lesen.
    if (nfcModus == NM_KRUEMEL && !nfcKMachen) {
      if (!nfc.karteDa) { if (nfcKGelesen) nfcKVersuch = 0; nfcKGelesen = false; }
      else if (!nfcKGelesen && !nfc.auftragOffen()) {
        nfcKGelesen = true; nfcKText = nfc.meldung = ""; neu = true;
        if (nfc.sak == 0) nfc.auftrag(nfc.inhaltStart);
        else nfcKText = T("Nur NTAG-Aufkleber gehen hier.", "Only NTAG stickers work here.");
      }
      if (nfc.schreibFertig) {
        nfc.schreibFertig = false; neu = true;
        nfcKText = nfc.schreibErg == 1  ? T("Fertig! Aufkleber wegnehmen und wieder auflegen.", "Done! Lift the sticker and place it again.")
                 : nfc.schreibErg == -3 ? T("Schreiben fehlgeschlagen. Ruhig auflegen, nochmal W.", "Write failed. Hold still and press W again.")
                 : T("Dieser Aufkleber geht nicht (NTAG nötig).", "This sticker won't work (NTAG needed).");
      }
    }
    // Card Check: aufgelegte Bankkarte einmal automatisch pruefen.
    if (nfcModus == NM_CARD) {
      if (!nfc.karteDa) nfcCcAuto = false;
      else if (!nfcCcAuto && (nfc.sak & 0x20)) { nfcCcAuto = true; nfc.ccLoeschen(); nfc.ccStart = true; neu = true; }
    }
  }
  if (seite == S_SUBGHZ && funk.bereit) {
    if (funkScreen == FUNK_RSSI) { funk.takt(); neu = true; }
    if (funkScreen == FUNK_SCAN) { funk.scanSchritt(); neu = true; }
  }
  if (nfc.schreibFertig && nfc.schreibErg == 1 && nfcPass.length()) nfcWlanVergessen();   // geschrieben: Passwort nicht behalten
  if (nfc.inhaltFertig) { nfc.inhaltFertig = false; if (seite == S_NFC && nfcModus == NM_LESEN) nfcInhaltZeigen(); else if (seite == S_NFC && nfcModus == NM_KRUEMEL && !nfcKMachen) nfcKruemelInhalt(); neu = true; }
  if (nfcDumpOffen && nfc.dumpFertig) { nfcDumpOffen = false; nfcDumpSpeichern(); neu = true; }
  if (seite == S_GPS) {
    gps.takt();
    if (!gpsGefeiert && gps.fix()) { gpsGefeiert = true; buddy.ereignis(10, "GPS gefunden!"); buddy.imBereich(B_GPS, 8); buddy.finden(0); ton.spielen(TON_FREUDE); }
    gpsTrackTakt();
    kompassTakt();                        // laeuft immer mit, Richtung bleibt beim Wechseln erhalten
    if (gpsAnsicht == GA_ZIEL && gps.fix() && zielDa[zielWahl]) {   // am Ziel angekommen: Kruemel freut sich
      const double d = entfernungM(gps.daten.location.lat(), gps.daten.location.lng(), zielLat[zielWahl], zielLon[zielWahl]);
      if (d < 15 && !zielAngekommen) { zielAngekommen = true; buddy.ereignis(10, T("Angekommen!", "Arrived!")); buddy.imBereich(B_GPS, 6); buddy.finden(4); ton.spielen(TON_FREUDE); }
      if (d > 50) zielAngekommen = false;                          // erst wieder weg, dann zaehlt es neu
    }
  }
  if (seite == S_WAAGE) imu.takt();
  // Kompass und Wasserwaage messen staendig, zeichnen aber nur ~25x/s.
  static uint32_t lageAb = 0;
  if ((seite == S_WAAGE || (seite == S_GPS && (gpsAnsicht == GA_KOMPASS || gpsAnsicht == GA_ZIEL))) && millis() - lageAb >= 40) { lageAb = millis(); neu = true; }
  if (seite == S_LORA) {                 // GPS liefert hier den eigenen Standort fuer LoRa
    gps.takt();
    const bool fix = gps.fix();
    if (fix != lora.meinFix) neu = true;
    lora.meinFix = fix;
    if (fix) { lora.meinLat = gps.daten.location.lat(); lora.meinLon = gps.daten.location.lng(); }
    if (loraDetail.length() && lora.ansicht == LoRaFunk::GERAETE) {   // Node-Details: Pfeil dreht mit
      kompassTakt();
      static uint32_t detAb = 0;
      if (millis() - detAb >= 80) { detAb = millis(); neu = true; }
    }
  }
  if (seite == S_BT && btScreen == BT_SCAN && bt.dauerLog) gps.takt();   // Position fuers Wardriving
  if (lora.statusNeu) { lora.statusNeu = false; if (seite == S_LORA) neu = true; }   // Haken geaendert
  if (lora.takt()) {
    buddy.ereignis(5, "Nachricht!"); buddy.imBereich(B_LORA, 4);
    neueNachricht();
    loraNeu++;
    loraChatOben = 0;                 // neue Nachricht -> zurueck nach unten
    neu = true;
  }
  // Kruemel freut sich ueber Funk: neuer Node, Privatnachricht zugestellt, Repeater hat weitergefunkt.
  // (Spruch wird als Zeiger gemerkt -> fester Puffer.)
  if (lora.neueNodes) {
    static char nodeSpruch[40];
    if (lora.neueNodes == 1) snprintf(nodeSpruch, sizeof nodeSpruch, T("Neu: %s!", "New: %s!"), lora.neuerNode.substring(0, 16).c_str());
    else snprintf(nodeSpruch, sizeof nodeSpruch, T("%d neue Nodes!", "%d new nodes!"), lora.neueNodes);
    buddy.ereignis(3 * min((int)lora.neueNodes, 5), nodeSpruch); buddy.imBereich(B_LORA, 3); buddy.finden(1);
    lora.neueNodes = 0;
  }
  if (lora.zugestellt)    { buddy.ereignis(4, T("Zugestellt!", "Delivered!")); buddy.imBereich(B_LORA, 3); buddy.finden(2); lora.zugestellt = 0; }
  if (lora.weitergefunkt) { buddy.ereignis(2, T("Weitergefunkt!", "Relayed!"));  buddy.imBereich(B_LORA, 1); buddy.finden(3); lora.weitergefunkt = 0; }
  if (seite == S_LORA && lora.an && lora.ansicht == LoRaFunk::CHAT && (lora.proto == LoRaFunk::P_EIGEN || !loraMenue)) loraNeu = 0;   // gelesen
  if (seite == S_ESPNOW && espnow.an && espnow.ansicht == EspNowFunk::CHAT) espNeu = 0;
  if (seite == S_ESPNOW && espnow.an) {
    if (espnow.takt()) {              // neue Chat-Nachricht
      buddy.ereignis(5, "Nachricht!"); buddy.imBereich(B_ESPNOW, 4);
      neueNachricht();
      espNeu++;
      espnowChatOben = 0;
      neu = true;
    }
    static uint32_t enAb = 0;         // lebendig halten: im Chat schnell (Lauftext), sonst gemächlich
    const uint32_t enTakt = (espnow.ansicht == EspNowFunk::CHAT) ? 90 : (espnow.scanAn ? 300 : 1000);
    if (millis() - enAb >= enTakt) { enAb = millis(); neu = true; }
  }

  // Audio Lab: Mic erst starten, wenn MP3 den I2S-Bus (BCK/WS) frei gegeben hat.
  if (seite == S_AUDIO && alMicWunsch && !mp3.belegt) {
    alMicWunsch = false;
    if (!audioLab.starten()) alScreen = AL_MENU;   // Fehler -> zurueck ins Menue
    neu = true;
  }
  if (seite == S_AUDIO && audioLab.aktiv) {        // laufende Analyse: Block lesen + neu zeichnen
    if (audioLab.block()) {
      if (alScreen == AL_MORSE) {   // feines Timing: Block in 4 Viertel je 4 ms werten
        const int q = AudioLab::N / 4;  // (bei 8 ms gingen schnelle Punkte von 8-16 ms verloren)
        const float dt = audioLab.blockMs() / 4;
        for (int k = 0; k < 4; k++) morse.block(audioLab.goertzelBandRange(morseFreq, k * q, q), dt);
      } else if (alScreen == AL_DTMF) {   // 8 DTMF-Frequenzen messen, Paar dekodieren
        static const float LO[4] = { 697, 770, 852, 941 };
        static const float HI[4] = { 1209, 1336, 1477, 1633 };
        float lo[4], hi[4];
        for (int i = 0; i < 4; i++) { lo[i] = audioLab.goertzel(LO[i]); hi[i] = audioLab.goertzel(HI[i]); }
        dtmf.block(lo, hi);
      } else if (alScreen == AL_FREQ) {   // Zielfrequenz: pegelunabhaengiges Verhaeltnis vs Schwelle
        freqStaerke = audioLab.binRatio(freqZiel);
        freqErkannt = freqStaerke > freqSchwelle;
      } else if (alScreen == AL_REC) {    // WAV-Aufnahme: Mic-Block auf SD schreiben
        if (recAktiv && recDatei) {
          sdNimm();
          recDatei.write((const uint8_t *)audioLab.roh, AudioLab::N * 2);
          sdGib();
          recSamples += AudioLab::N;
        }
      } else if (alScreen == AL_NOISE) {  // Transienten (Klatschen/Klopfen) ueber dem Hintergrund
        geraeusch.block(audioLab.peak, audioLab.blockMs(), millis());
        // Clapper: Klatscher zu einer Serie zusammenfassen und auswerten.
        const uint32_t jetzt = millis();
        if (geraeusch.treffer) {
          if (klatschN > 0 && jetzt - klatschZeit <= KLATSCH_FENSTER) klatschN++;
          else klatschN = 1;
          klatschZeit = jetzt;
        }
        // Serie zu Ende (Fenster abgelaufen)? 1x = Licht an, 2x = Licht aus.
        if (klatschN > 0 && jetzt - klatschZeit > KLATSCH_FENSTER) {
          if      (klatschN == 1) lampeAn = true;
          else if (klatschN == 2) lampeAn = false;
          klatschN = 0;
        }
      }
      neu = true;
    }
  }

  // Echte RGB-LED: WS2812 auf G21 (StampS3A-Datenpin, per M5/Rust-BSP bestaetigt),
  // Strom liegt am Backlight-Rail (G38, von M5GFX verwaltet - NICHT selbst schalten).
  // neopixelWrite() nutzt die RMT-Hardware (timing-robust). Trotzdem kann ein
  // einzelner Schreibvorgang mal daneben gehen -> den aktuellen Zustand nicht nur
  // bei Wechsel, sondern zusaetzlich alle 150 ms auffrischen (gleicher Wert =
  // kein sichtbares Flackern, heilt verlorene Schreibvorgaenge).
  {
    static int ledStand = -2;             // zuletzt geschriebener Zustand
    static uint32_t ledAb = 0;            // letzter Schreibzeitpunkt (ms)
    const bool imMorse = (seite == S_AUDIO && alScreen == AL_MORSE && audioLab.aktiv);
    const bool imDtmf  = (seite == S_AUDIO && alScreen == AL_DTMF  && audioLab.aktiv);
    const bool imFreq  = (seite == S_AUDIO && alScreen == AL_FREQ  && audioLab.aktiv);
    const bool imNoise = (seite == S_AUDIO && alScreen == AL_NOISE && audioLab.aktiv);
    // Clapper: LED leuchtet DAUERHAFT nach dem Lampenzustand. Signalanzeiger
    // (Morse/DTMF/Freq): bernstein bei Ton/Treffer.
    const bool tonAn = (imMorse && morse.ton) || (imDtmf && dtmf.aktuell) || (imFreq && freqErkannt) || (imNoise && lampeAn);
    int soll = (imMorse || imDtmf || imFreq || imNoise) ? (tonAn ? 1 : 0) : -1;
    // Neue Nachricht: kurz gruen blinken (hoechstens 10 Minuten), bis eine Taste kommt.
    if (soll < 0 && nachrichtNeu && millis() - nachrichtAb < 600000UL)
      soll = ((millis() - nachrichtAb) % 1600 < 160) ? 2 : 3;
    uint8_t r = 0, g = 0, b = 0;
    if (soll == 2) { g = 90; b = 30; }
    if (soll == 1) {
      if (imNoise) { r = 100; g = 80; b = 35; }   // warmweisses "Licht" (Clapper)
      else         { r = 60;  g = 40; b = 0;  }   // bernstein (Signalanzeiger)
    }
    if (soll != ledStand || (soll >= 0 && millis() - ledAb > 150)) {
      ledStand = soll; ledAb = millis();
      neopixelWrite(21, r, g, b);
    }
    // HARDWARE: die RGB-LED haengt am Backlight-Rail (G38, PWM von M5GFX). Steady
    // leuchtet sie nur bei ~100% Helligkeit (Dauer-HIGH); bei weniger zerhackt die
    // PWM den LED-Strom -> Flackern. Darum beim Clapper-"Licht an" das Backlight aufs
    // Maximum ziehen und bei "aus" / Verlassen die eingestellte Helligkeit zuruecksetzen.
    static bool lampeBoost = false;
    const bool wunschBoost = imNoise && lampeAn;
    if (wunschBoost != lampeBoost) {
      lampeBoost = wunschBoost;
      if (lampeBoost) display.setBrightness(255);
      else            helligkeitSetzen();
    }
  }

  // Neu zeichnen genau dann, wenn Kruemel ein neues Bild/einen Schritt hat (Buddy-Seite UND
  // Menue). Vorher lief das Menue in einem eigenen 80-ms-Takt neben dem 90-ms-Lauftakt her:
  // Schritte kamen mal doppelt, mal verspaetet an -> leichtes Ruckeln.
  if (buddy.takt() && (seite == S_BUDDY || (seite == S_MENUE && menuKruemel))) { neu = true; menuAb = millis(); }
  if (seite != S_BUDDY) kammer = K_AUS;          // Schatzkammer schliesst beim Verlassen
  if (seite == S_BUDDY && kammer == K_SPIEL) {   // Gurkenfangen: ~33 Bilder/s
    static uint32_t spielBild = 0;
    spielTakt();
    if (millis() - spielBild >= 30) { spielBild = millis(); neu = true; }
  }

  // Einstellungen/Kruemel-Stand auf SD sichern: alle 30 Minuten und bei jedem
  // Level-Aufstieg (schreibt nur bei Aenderung).
  {
    static uint32_t sdSicherAb = 0;
    static int sdLevel = buddy.level();
    const bool aufstieg = buddy.level() > sdLevel;
    if (aufstieg) { sdLevel = buddy.level(); buddy.jetztSpeichern(); }
    if (aufstieg || millis() - sdSicherAb >= 30UL * 60UL * 1000UL) {
      sdSicherAb = millis();
      if (sd.da && !usbSp.an) { sdNimm(); einstSicherung::sichern(true); sdGib(); }
    }
  }

  // Auto-Besuch: laeuft Kruemel auf der Buddy-Seite nach LINKS aus dem Bild, besucht
  // er seinen Trophaeenraum (bis er zurueckkommt). Nach rechts raus zeigt buddy.h
  // kurz "Kruemel sieht sich das Menue an". Nicht beim manuellen Raum.
  if (seite == S_BUDDY && !raumFragen) {
    static bool warWeg = false;
    const bool jetztWeg = buddy.istWeg();
    if (jetztWeg && !warWeg && !buddyRaum && buddy.wegNachLinks()) {
      raumAuto = true; buddyRaum = true; raumFragen = false; raumWahl = random(B_ANZ); neu = true;
    }
    if (!jetztWeg && raumAuto) { raumAuto = false; buddyRaum = false; neu = true; }   // zurueck -> Raum zu
    warWeg = jetztWeg;
  } else if (raumAuto && seite != S_BUDDY) {
    raumAuto = false; buddyRaum = false;   // Seite verlassen -> Auto-Besuch beenden
  }

  // Kleiner Kruemel schlendert unten durchs Hauptmenue.
  if (seite == S_MENUE && tastaturOk && millis() - wandAb >= 150) {
    wandAb = millis();
    wandX += wandDir * 3;
    if (wandX > W - 100) { wandX = W - 100; wandDir = -1; }
    if (wandX < 6)       { wandX = 6;       wandDir =  1; }
    wandStep++;
    neu = true;
  }

  // Lauftext-Titel weiterbewegen, auch auf Seiten, die sonst nur bei Tasten neu zeichnen.
  {
    static uint32_t laufAb = 0;
    if (titelLaeuft && millis() - laufAb >= 40) { laufAb = millis(); neu = true; }
  }
  if (neu) zeichnen();
  // Verbinden blockiert einige Sekunden: erst "Verbinde..." zeichnen (oben),
  // dann hier die GATT-Daten holen und erneut zeichnen.
  if (seite == S_BT && bt.gattStart) {
    bt.gattStart = false;
    bt.gattAuslesen();
    zeichnen();
  }
  // Sub-GHz Aufnehmen/Senden blockiert kurz: erst Hinweis zeichnen (oben),
  // dann hier ausfuehren und Ergebnis zeichnen.
  if (seite == S_SUBGHZ && funkAktion) {
    const int a = funkAktion; funkAktion = 0;
    if (a == 1) {
      int n = funk.aufnehmen();
      funk.meldung = n > 0 ? "" : T("Nichts empfangen", "Nothing received");
    } else {
      funk.senden();
      funk.meldung = T("Gesendet", "Sent");
    }
    zeichnen();
  }
  // IR aus Flipper-Datei senden (erst "Sende..." zeigen, dann ausfuehren).
  if (seite == S_IR && irFileSend >= 0) {
    const int i = irFileSend; irFileSend = -1;
    const String r = flip.irSenden(i);
    if (irFile == IRF_FERN && r.startsWith(T("Gesendet", "Sent")) && flip.meldung.startsWith(T("Sende ", "Sending ")))
      flip.meldung = flip.meldung.substring(strlen(T("Sende ", "Sending "))) + T(" gesendet", " sent");   // "Lauter gesendet"
    else flip.meldung = r;
    fernMeldAb = millis();
    zeichnen();
  }
  // Sub-GHz aus Flipper-.sub senden (RAW), passend zur Frequenz/Antenne.
  if (seite == S_SUBGHZ && funkFilePfad.length()) {
    const String pfad = funkFilePfad; funkFilePfad = "";
    const String err = flip.subOeffnen(pfad);
    if (err.length()) funk.meldung = err;
    else {
      const float mhz = flip.subFreqHz / 1000000.0f;
      funk.scanBereich();                        // setzt scanStart/scanEnd je Band
      if (mhz < funk.scanStart || mhz > funk.scanEnd) {
        char m[40]; snprintf(m, sizeof m, T("Falsche Antenne? %.2f MHz", "Wrong antenna? %.2f MHz"), mhz);
        funk.meldung = m;
      } else {
        funk.sendenSigned(mhz, flip.subZeiten.data(), (int)flip.subZeiten.size());
        funk.meldung = T("Gesendet (", "Sent (") + String((int)flip.subZeiten.size()) + ")";
      }
    }
    zeichnen();
  }
  delay(5);
}
