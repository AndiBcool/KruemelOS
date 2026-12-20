/* x25519.c - siehe x25519.h. Leiter 1:1 aus key_exchange.c (orlp/ed25519, zlib-Lizenz). */
#include "x25519.h"
#include "fe.h"

int x25519(unsigned char out[32], const unsigned char scalar[32], const unsigned char u[32]) {
    unsigned char e[32];
    unsigned int i;
    fe x1, x2, z2, x3, z3, tmp0, tmp1;
    int pos;
    unsigned int swap, b;
    unsigned char ueber = 0;

    for (i = 0; i < 32; ++i) e[i] = scalar[i];
    e[0] &= 248;            /* Klemmen wie RFC 7748 */
    e[31] &= 127;
    e[31] |= 64;

    fe_frombytes(x1, u);    /* ignoriert das oberste Bit (RFC 7748) */
    fe_1(x2);
    fe_0(z2);
    fe_copy(x3, x1);
    fe_1(z3);

    swap = 0;
    for (pos = 254; pos >= 0; --pos) {
        b = e[pos / 8] >> (pos & 7);
        b &= 1;
        swap ^= b;
        fe_cswap(x2, x3, swap);
        fe_cswap(z2, z3, swap);
        swap = b;

        fe_sub(tmp0, x3, z3);
        fe_sub(tmp1, x2, z2);
        fe_add(x2, x2, z2);
        fe_add(z2, x3, z3);
        fe_mul(z3, tmp0, x2);
        fe_mul(z2, z2, tmp1);
        fe_sq(tmp0, tmp1);
        fe_sq(tmp1, x2);
        fe_add(x3, z3, z2);
        fe_sub(z2, z3, z2);
        fe_mul(x2, tmp1, tmp0);
        fe_sub(tmp1, tmp1, tmp0);
        fe_sq(z2, z2);
        fe_mul121666(z3, tmp1);
        fe_sq(x3, x3);
        fe_add(tmp0, tmp0, z3);
        fe_mul(z3, x1, z2);
        fe_mul(z2, tmp1, tmp0);
    }
    fe_cswap(x2, x3, swap);
    fe_cswap(z2, z3, swap);
    fe_invert(z2, z2);
    fe_mul(x2, x2, z2);
    fe_tobytes(out, x2);

    for (i = 0; i < 32; ++i) ueber |= out[i];
    return ueber != 0;
}

void x25519_public(unsigned char pub[32], const unsigned char priv[32]) {
    unsigned char basis[32] = { 9 };
    x25519(pub, priv, basis);
}
