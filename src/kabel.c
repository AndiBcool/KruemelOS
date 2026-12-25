#include "kabel.h"
#include <string.h>

static uint16_t crc16(uint16_t c, uint8_t b)              // CCITT, Start 0xFFFF
{
    c ^= (uint16_t)(b << 8);
    for (int i = 0; i < 8; i++) c = c & 0x8000 ? (uint16_t)(c << 1 ^ 0x1021) : (uint16_t)(c << 1);
    return c;
}

int kabel_packen(uint8_t typ, uint8_t nr, const void *daten, int n, uint8_t *aus)
{
    if (n < 0 || n > KRDP_NUTZ) return 0;
    aus[0] = 0xA5; aus[1] = 0x5A; aus[2] = (uint8_t)n; aus[3] = typ; aus[4] = nr;
    if (n) memcpy(aus + 5, daten, n);
    uint16_t c = 0xFFFF;
    for (int i = 2; i < n + 5; i++) c = crc16(c, aus[i]);
    aus[n + 5] = (uint8_t)(c >> 8); aus[n + 6] = (uint8_t)c;
    return n + 7;
}

bool kabel_byte(kabel_t *k, uint8_t b)
{
    switch (k->schritt) {
    case 0: if (b == 0xA5) k->schritt = 1; return false;
    case 1: k->schritt = b == 0x5A ? 2 : b == 0xA5 ? 1 : 0; return false;
    case 2:
        if (b > KRDP_NUTZ) { k->schritt = 0; return false; }
        k->n = b; k->pos = 0; k->crc = crc16(0xFFFF, b); k->schritt = 3; return false;
    case 3: k->typ = b; k->crc = crc16(k->crc, b); k->schritt = 4; return false;
    case 4: k->nr = b; k->crc = crc16(k->crc, b); k->schritt = k->n ? 5 : 6; return false;
    case 5:
        k->nutz[k->pos++] = b; k->crc = crc16(k->crc, b);
        if (k->pos == k->n) k->schritt = 6;
        return false;
    case 6: k->schritt = b == k->crc >> 8 ? 7 : 0; return false;
    default:
        k->schritt = 0;
        if (b != (k->crc & 0xFF)) return false;
        k->nutz[k->n] = 0;
        return true;
    }
}
