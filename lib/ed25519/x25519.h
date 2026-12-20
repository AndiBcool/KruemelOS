/* x25519.h - reines X25519 (RFC 7748) fuer Meshtastic-PKI.
 * Eigene Ergaenzung: gleiche Montgomery-Leiter wie key_exchange.c (orlp, zlib),
 * nur ohne die Edwards->Montgomery-Umrechnung. */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
/* out = X25519(scalar, u). Rueckgabe 0, wenn das Ergebnis nur Nullen ist (schwacher Punkt). */
int x25519(unsigned char out[32], const unsigned char scalar[32], const unsigned char u[32]);
/* Oeffentlicher Schluessel zum (beliebigen 32-Byte-) privaten Schluessel: X25519(priv, 9). */
void x25519_public(unsigned char pub[32], const unsigned char priv[32]);
#ifdef __cplusplus
}
#endif
