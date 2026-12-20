// Implementierungen der frei lizenzierten Header-Decoder (je genau einmal):
//   minimp3  (lieff/minimp3)          - CC0 1.0
//   dr_flac  (mackron/dr_libs 0.13.5) - Public Domain (Unlicense) oder MIT-0
//   dr_wav   (mackron/dr_libs 0.14.7) - Public Domain (Unlicense) oder MIT-0
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3          // nur MPEG-1/2 Layer 3, spart Flash
#define MINIMP3_NO_SIMD
#include "minimp3.h"

#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#define DR_FLAC_NO_CRC            // CRC-Pruefung aus: schneller, SD liefert ohnehin geprueft
#define DR_FLAC_BUFFER_SIZE 512   // Lese-Cache klein halten (Standard 4 KB): FLAC braucht
                                  // sonst ~37 KB am Stueck, ohne PSRAM zu viel
#include "dr_flac.h"

#define DR_WAV_IMPLEMENTATION
#define DR_WAV_NO_STDIO
#include "dr_wav.h"
