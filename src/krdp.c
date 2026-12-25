// Kopplung und Verschlüsselung, Beschreibung in krdp.h
#include "krdp.h"
#include <string.h>
#include "mbedtls/ecp.h"
#include "mbedtls/gcm.h"
#include "mbedtls/md.h"
#include "mbedtls/platform_util.h"

// Kopf: "KRDP", Version, Typ, 2 Bytes frei, Zähler (4)
static void kopf(uint8_t *p, uint8_t typ, uint32_t zaehler)
{
    memcpy(p, "KRDP", 4);
    p[4] = KRDP_VERSION; p[5] = typ; p[6] = p[7] = 0;
    p[8] = zaehler; p[9] = zaehler >> 8; p[10] = zaehler >> 16; p[11] = zaehler >> 24;
}

static bool gleich(const uint8_t *a, const uint8_t *b, int n)   // ohne vorzeitigen Abbruch
{
    uint8_t x = 0;
    for (int i = 0; i < n; i++) x |= a[i] ^ b[i];
    return x == 0;
}

// HMAC-SHA256 über drei Teile
static void hmac(const uint8_t s[32], const char *zweck, const uint8_t *a, int an, const uint8_t *b, int bn, uint8_t aus[32])
{
    uint8_t puffer[96];
    int n = strlen(zweck);
    memcpy(puffer, zweck, n);
    memcpy(puffer + n, a, an); n += an;
    if (bn) { memcpy(puffer + n, b, bn); n += bn; }
    mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), s, 32, puffer, n, aus);
}

static int rng(void *ctx, unsigned char *p, size_t n) { ((krdp_t *)ctx)->zufall(p, n); return 0; }
static int rng_fest(void *ctx, unsigned char *p, size_t n)       // nur zum Verschleiern der Rechnung
{
    uint8_t *s = ctx;
    for (size_t i = 0; i < n; i++) p[i] = s[i % 32] ^ (uint8_t)(i * 29 + 7);
    return 0;
}

static bool x25519(const uint8_t geheim[32], const uint8_t *fremd, uint8_t aus[32], int (*f)(void *, unsigned char *, size_t), void *ctx)
{
    uint8_t g[32], u[32];
    memcpy(g, geheim, 32);
    g[0] &= 248; g[31] = (g[31] & 127) | 64;                     // wie in RFC 7748
    if (fremd) memcpy(u, fremd, 32); else { memset(u, 0, 32); u[0] = 9; }
    u[31] &= 127;
    mbedtls_ecp_group gr; mbedtls_ecp_point P, R; mbedtls_mpi d;
    mbedtls_ecp_group_init(&gr); mbedtls_ecp_point_init(&P); mbedtls_ecp_point_init(&R); mbedtls_mpi_init(&d);
    size_t n = 0;
    bool ok = mbedtls_ecp_group_load(&gr, MBEDTLS_ECP_DP_CURVE25519) == 0
           && mbedtls_mpi_read_binary_le(&d, g, 32) == 0
           && mbedtls_ecp_point_read_binary(&gr, &P, u, 32) == 0
           && mbedtls_ecp_mul(&gr, &R, &d, &P, f, ctx) == 0
           && mbedtls_ecp_point_write_binary(&gr, &R, MBEDTLS_ECP_PF_UNCOMPRESSED, &n, aus, 32) == 0 && n == 32;
    mbedtls_mpi_free(&d); mbedtls_ecp_point_free(&R); mbedtls_ecp_point_free(&P); mbedtls_ecp_group_free(&gr);
    mbedtls_platform_zeroize(g, 32);
    uint8_t x = 0;
    for (int i = 0; i < 32; i++) x |= aus[i];
    return ok && x;                                              // lauter Nullen = ungültiger Schlüssel
}

bool krdp_x25519(const uint8_t geheim[32], const uint8_t fremd[32], uint8_t aus[32])
{
    uint8_t s[32]; memcpy(s, geheim, 32);
    return x25519(geheim, fremd, aus, rng_fest, s);
}

static void neues_paar(krdp_t *k)
{
    uint8_t h[32];
    k->zufall(k->geheim, 32);
    if (!x25519(k->geheim, NULL, k->oeffentlich, rng, k)) memset(k->oeffentlich, 0, 32);
    mbedtls_md(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), k->oeffentlich, 32, h);
    memcpy(k->pruefwert, h, 16);
}

void krdp_start(krdp_t *k, int rolle, const char *name, const uint8_t *schluessel, void (*zufall)(void *, size_t))
{
    memset(k, 0, sizeof *k);
    k->rolle = rolle;
    k->zufall = zufall;
    strncpy(k->name, name, sizeof k->name - 1);
    if (schluessel) { memcpy(k->schluessel, schluessel, 32); k->gekoppelt = true; }
    zufall(k->zufall_d, 8);
    if (rolle == KRDP_DISPLAY) neues_paar(k);
}

// Gemeinsamen (noch unbestätigten) Schlüssel und die Vergleichszahl berechnen
static bool rechne_code(krdp_t *k, const uint8_t *pub_c, const uint8_t *pub_d)
{
    uint8_t z[32], h[32];
    if (!x25519(k->geheim, k->fremd, z, rng, k)) return false;
    hmac(z, "KRDP-Kopplung", pub_c, 32, pub_d, 32, k->neu);
    hmac(k->neu, "KRDP-Zahl", pub_c, 32, NULL, 0, h);
    k->code = (((uint32_t)h[0] << 24) | (h[1] << 16) | (h[2] << 8) | h[3]) % 1000000;
    mbedtls_platform_zeroize(z, 32);
    k->code_da = true;
    return true;
}

static void sitzung(krdp_t *k, const uint8_t *zd, const uint8_t *zc)
{
    uint8_t h[32];
    hmac(k->schluessel, "KRDP-Sitzung", zd, 8, zc, 8, h);        // vorne C->D, hinten D->C
    memcpy(k->rolle == KRDP_CARDPUTER ? k->s_raus : k->s_rein, h, 16);
    memcpy(k->rolle == KRDP_CARDPUTER ? k->s_rein : k->s_raus, h + 16, 16);
    k->n_raus = k->n_rein = 0;
    k->verbunden = true;
}

int krdp_hallo(krdp_t *k, uint8_t *aus)
{
    kopf(aus, KP_HALLO, 0);
    uint8_t *p = aus + KRDP_KOPF;
    p[0] = k->gekoppelt;
    memcpy(p + 1, k->name, 16);
    memcpy(p + 17, k->zufall_d, 8);
    memcpy(p + 25, k->pruefwert, 16);
    return KRDP_KOPF + 41;
}

int krdp_koppeln(krdp_t *k, const uint8_t mac[6], uint8_t *aus)
{
    uint8_t merk[16];
    if (memcmp(mac, k->partner, 6)) return 0;                    // nur das zuletzt gehörte Display
    memcpy(merk, k->pruefwert, 16);                              // Prüfwert des Displays behalten
    neues_paar(k);
    memcpy(k->pruefwert, merk, 16);
    k->code_da = false;
    kopf(aus, KP_KOPPELN, 0);
    memcpy(aus + KRDP_KOPF, k->oeffentlich, 32);
    memcpy(aus + KRDP_KOPF + 32, k->name, 16);
    return KRDP_KOPF + 48;
}

void krdp_bestaetigen(krdp_t *k)
{
    if (!k->code_da) return;
    memcpy(k->schluessel, k->neu, 32);
    k->gekoppelt = true;
    krdp_abbrechen(k);
}

void krdp_abbrechen(krdp_t *k)
{
    k->code_da = false;
    mbedtls_platform_zeroize(k->neu, 32);
    if (k->rolle == KRDP_DISPLAY) neues_paar(k);                 // jeder Versuch mit frischem Schlüssel
}

void krdp_vergessen(krdp_t *k)
{
    k->gekoppelt = false;
    mbedtls_platform_zeroize(k->schluessel, 32);
    krdp_trennen(k);
}

void krdp_trennen(krdp_t *k)
{
    k->verbunden = false;
    k->zufall(k->zufall_d, 8);
}

static krdp_ereignis_t als_display(krdp_t *k, const uint8_t *mac, int typ, const uint8_t *p, int n, uint8_t *aus, int *aus_n)
{
    if (typ == KP_KOPPELN && n >= 48 && !k->gekoppelt) {
        // Während eine Zahl gezeigt wird, nur Wiederholungen desselben Geräts beantworten
        if (k->code_da && (memcmp(mac, k->partner, 6) || memcmp(p, k->fremd, 32))) return KE_NICHTS;
        const bool wiederholt = k->code_da;
        if (!wiederholt) {
            memcpy(k->fremd, p, 32);
            if (!rechne_code(k, k->fremd, k->oeffentlich)) return KE_NICHTS;
            memcpy(k->partner, mac, 6);
            memcpy(k->partner_name, p + 32, 15);
        }
        kopf(aus, KP_SCHLUESSEL, 0);
        memcpy(aus + KRDP_KOPF, k->oeffentlich, 32);
        *aus_n = KRDP_KOPF + 32;
        return wiederholt ? KE_NICHTS : KE_CODE;
    }
    if (typ == KP_VERBINDEN && n >= 48 && k->gekoppelt) {
        uint8_t h[32];
        hmac(k->schluessel, "KRDP-Verbinden", p, 32, NULL, 0, h);   // Zufall D, Zufall C, Name
        if (!gleich(h, p + 32, 16) || memcmp(p, k->zufall_d, 8)) return KE_NICHTS;
        sitzung(k, p, p + 8);
        k->zufall(k->zufall_d, 8);                               // derselbe Zufall gilt nie zweimal
        memcpy(k->partner, mac, 6);
        memcpy(k->partner_name, p + 16, 15);
        return KE_VERBUNDEN;
    }
    return KE_NICHTS;
}

static krdp_ereignis_t als_cardputer(krdp_t *k, const uint8_t *mac, int typ, const uint8_t *p, int n, uint8_t *aus, int *aus_n)
{
    if (typ == KP_HALLO && n >= 41) {
        if (k->code_da) return KE_NICHTS;
        if (!p[0]) {                                             // freies Display
            if (k->verbunden) return KE_NICHTS;                  // ein fremdes darf die Verbindung nicht stören
            if (k->gekoppelt) return KE_DISPLAY_DA;              // nur melden; neu koppeln erst nach krdp_vergessen
            memcpy(k->partner, mac, 6);
            memcpy(k->partner_name, p + 1, 15);
            memcpy(k->pruefwert, p + 25, 16);
            return KE_DISPLAY_DA;
        }
        if (!k->gekoppelt || k->verbunden) return KE_NICHTS;     // Verbindung erst aufgeben, wenn sie still ist
        uint8_t *q = aus + KRDP_KOPF, h[32];
        kopf(aus, KP_VERBINDEN, 0);
        memcpy(q, p + 17, 8);
        k->zufall(q + 8, 8);
        memset(q + 16, 0, 16);
        memcpy(q + 16, k->name, 15);
        hmac(k->schluessel, "KRDP-Verbinden", q, 32, NULL, 0, h);
        memcpy(q + 32, h, 16);
        *aus_n = KRDP_KOPF + 48;
        sitzung(k, q, q + 8);
        k->verbunden = false;                                    // gilt erst mit der ersten echten Antwort
        memcpy(k->partner, mac, 6);
        memcpy(k->partner_name, p + 1, 15);
        return KE_NICHTS;
    }
    if (typ == KP_SCHLUESSEL && n >= 32 && !k->code_da && !memcmp(mac, k->partner, 6)) {
        uint8_t h[32];
        mbedtls_md(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), p, 32, h);
        if (!gleich(h, k->pruefwert, 16)) return KE_NICHTS;      // Schlüssel wurde unterwegs getauscht
        memcpy(k->fremd, p, 32);
        return rechne_code(k, k->oeffentlich, k->fremd) ? KE_CODE : KE_NICHTS;
    }
    return KE_NICHTS;
}

krdp_ereignis_t krdp_empfangen(krdp_t *k, const uint8_t mac[6], const uint8_t *d, int n, uint8_t *antwort, int *antwort_n)
{
    *antwort_n = 0;
    if (n < KRDP_KOPF || n > KRDP_MAX || memcmp(d, "KRDP", 4)) return KE_NICHTS;
    if (d[4] != KRDP_VERSION) { k->version_fremd = d[4]; return KE_VERSION; }
    const int typ = d[5];
    if (typ < 0x10) {
        return k->rolle == KRDP_DISPLAY ? als_display(k, mac, typ, d + KRDP_KOPF, n - KRDP_KOPF, antwort, antwort_n)
                                        : als_cardputer(k, mac, typ, d + KRDP_KOPF, n - KRDP_KOPF, antwort, antwort_n);
    }
    if (!k->gekoppelt || memcmp(mac, k->partner, 6) || n < KRDP_KOPF + KRDP_SIEGEL) return KE_NICHTS;
    const uint32_t nr = d[8] | (d[9] << 8) | (d[10] << 16) | ((uint32_t)d[11] << 24);
    if (nr <= k->n_rein) return KE_NICHTS;                       // alt oder wiederholt
    const int laenge = n - KRDP_KOPF - KRDP_SIEGEL;
    uint8_t iv[12] = {0};
    memcpy(iv, d + 8, 4);
    mbedtls_gcm_context g;
    mbedtls_gcm_init(&g);
    int e = mbedtls_gcm_setkey(&g, MBEDTLS_CIPHER_ID_AES, k->s_rein, 128);
    if (!e) e = mbedtls_gcm_auth_decrypt(&g, laenge, iv, 12, d, KRDP_KOPF, d + n - KRDP_SIEGEL, KRDP_SIEGEL, d + KRDP_KOPF, k->nutz);
    mbedtls_gcm_free(&g);
    if (e) return KE_NICHTS;
    k->n_rein = nr;
    k->verbunden = true;
    k->nutz_typ = typ;
    k->nutz_n = laenge;
    k->nutz[laenge] = 0;
    return KE_DATEN;
}

int krdp_packen(krdp_t *k, uint8_t typ, const void *daten, int n, uint8_t *aus)
{
    if (!k->verbunden || typ < 0x10 || n < 0 || n > KRDP_NUTZ || k->n_raus == 0xFFFFFFFF) return 0;
    k->n_raus++;
    kopf(aus, typ, k->n_raus);
    uint8_t iv[12] = {0};
    memcpy(iv, aus + 8, 4);
    mbedtls_gcm_context g;
    mbedtls_gcm_init(&g);
    int e = mbedtls_gcm_setkey(&g, MBEDTLS_CIPHER_ID_AES, k->s_raus, 128);
    if (!e) e = mbedtls_gcm_crypt_and_tag(&g, MBEDTLS_GCM_ENCRYPT, n, iv, 12, aus, KRDP_KOPF, daten, aus + KRDP_KOPF, KRDP_SIEGEL, aus + KRDP_KOPF + n);
    mbedtls_gcm_free(&g);
    return e ? 0 : KRDP_KOPF + n + KRDP_SIEGEL;
}
