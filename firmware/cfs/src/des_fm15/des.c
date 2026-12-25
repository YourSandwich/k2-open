/* CFS main board reference: DES and triple DES as cfs0_153 runs them (0x080133d8-0x08014319): key schedules, ECB and
 * CBC, eight buffer wrappers and a self test. The tables follow FIPS 46-3 (tests/firmware/cfs0_des_check.py derives them); both
 * halves run rotated left by one bit, so a round reads its eight S-box inputs as byte lanes. Follows library/des.c of
 * mbed TLS, Copyright The Mbed TLS Contributors, Apache-2.0 OR GPL-2.0-or-later. GPLv3. */
#include "des_fm15.h"

/* S1-S8, each output put through P and rotated left by one; index: the 6-bit group with its first bit high */
const uint32_t des_sb[8][64] = {
    {
        0x01010400, 0x00000000, 0x00010000, 0x01010404, 0x01010004, 0x00010404,
        0x00000004, 0x00010000, 0x00000400, 0x01010400, 0x01010404, 0x00000400,
        0x01000404, 0x01010004, 0x01000000, 0x00000004, 0x00000404, 0x01000400,
        0x01000400, 0x00010400, 0x00010400, 0x01010000, 0x01010000, 0x01000404,
        0x00010004, 0x01000004, 0x01000004, 0x00010004, 0x00000000, 0x00000404,
        0x00010404, 0x01000000, 0x00010000, 0x01010404, 0x00000004, 0x01010000,
        0x01010400, 0x01000000, 0x01000000, 0x00000400, 0x01010004, 0x00010000,
        0x00010400, 0x01000004, 0x00000400, 0x00000004, 0x01000404, 0x00010404,
        0x01010404, 0x00010004, 0x01010000, 0x01000404, 0x01000004, 0x00000404,
        0x00010404, 0x01010400, 0x00000404, 0x01000400, 0x01000400, 0x00000000,
        0x00010004, 0x00010400, 0x00000000, 0x01010004,
    },
    {
        0x80108020, 0x80008000, 0x00008000, 0x00108020, 0x00100000, 0x00000020,
        0x80100020, 0x80008020, 0x80000020, 0x80108020, 0x80108000, 0x80000000,
        0x80008000, 0x00100000, 0x00000020, 0x80100020, 0x00108000, 0x00100020,
        0x80008020, 0x00000000, 0x80000000, 0x00008000, 0x00108020, 0x80100000,
        0x00100020, 0x80000020, 0x00000000, 0x00108000, 0x00008020, 0x80108000,
        0x80100000, 0x00008020, 0x00000000, 0x00108020, 0x80100020, 0x00100000,
        0x80008020, 0x80100000, 0x80108000, 0x00008000, 0x80100000, 0x80008000,
        0x00000020, 0x80108020, 0x00108020, 0x00000020, 0x00008000, 0x80000000,
        0x00008020, 0x80108000, 0x00100000, 0x80000020, 0x00100020, 0x80008020,
        0x80000020, 0x00100020, 0x00108000, 0x00000000, 0x80008000, 0x00008020,
        0x80000000, 0x80100020, 0x80108020, 0x00108000,
    },
    {
        0x00000208, 0x08020200, 0x00000000, 0x08020008, 0x08000200, 0x00000000,
        0x00020208, 0x08000200, 0x00020008, 0x08000008, 0x08000008, 0x00020000,
        0x08020208, 0x00020008, 0x08020000, 0x00000208, 0x08000000, 0x00000008,
        0x08020200, 0x00000200, 0x00020200, 0x08020000, 0x08020008, 0x00020208,
        0x08000208, 0x00020200, 0x00020000, 0x08000208, 0x00000008, 0x08020208,
        0x00000200, 0x08000000, 0x08020200, 0x08000000, 0x00020008, 0x00000208,
        0x00020000, 0x08020200, 0x08000200, 0x00000000, 0x00000200, 0x00020008,
        0x08020208, 0x08000200, 0x08000008, 0x00000200, 0x00000000, 0x08020008,
        0x08000208, 0x00020000, 0x08000000, 0x08020208, 0x00000008, 0x00020208,
        0x00020200, 0x08000008, 0x08020000, 0x08000208, 0x00000208, 0x08020000,
        0x00020208, 0x00000008, 0x08020008, 0x00020200,
    },
    {
        0x00802001, 0x00002081, 0x00002081, 0x00000080, 0x00802080, 0x00800081,
        0x00800001, 0x00002001, 0x00000000, 0x00802000, 0x00802000, 0x00802081,
        0x00000081, 0x00000000, 0x00800080, 0x00800001, 0x00000001, 0x00002000,
        0x00800000, 0x00802001, 0x00000080, 0x00800000, 0x00002001, 0x00002080,
        0x00800081, 0x00000001, 0x00002080, 0x00800080, 0x00002000, 0x00802080,
        0x00802081, 0x00000081, 0x00800080, 0x00800001, 0x00802000, 0x00802081,
        0x00000081, 0x00000000, 0x00000000, 0x00802000, 0x00002080, 0x00800080,
        0x00800081, 0x00000001, 0x00802001, 0x00002081, 0x00002081, 0x00000080,
        0x00802081, 0x00000081, 0x00000001, 0x00002000, 0x00800001, 0x00002001,
        0x00802080, 0x00800081, 0x00002001, 0x00002080, 0x00800000, 0x00802001,
        0x00000080, 0x00800000, 0x00002000, 0x00802080,
    },
    {
        0x00000100, 0x02080100, 0x02080000, 0x42000100, 0x00080000, 0x00000100,
        0x40000000, 0x02080000, 0x40080100, 0x00080000, 0x02000100, 0x40080100,
        0x42000100, 0x42080000, 0x00080100, 0x40000000, 0x02000000, 0x40080000,
        0x40080000, 0x00000000, 0x40000100, 0x42080100, 0x42080100, 0x02000100,
        0x42080000, 0x40000100, 0x00000000, 0x42000000, 0x02080100, 0x02000000,
        0x42000000, 0x00080100, 0x00080000, 0x42000100, 0x00000100, 0x02000000,
        0x40000000, 0x02080000, 0x42000100, 0x40080100, 0x02000100, 0x40000000,
        0x42080000, 0x02080100, 0x40080100, 0x00000100, 0x02000000, 0x42080000,
        0x42080100, 0x00080100, 0x42000000, 0x42080100, 0x02080000, 0x00000000,
        0x40080000, 0x42000000, 0x00080100, 0x02000100, 0x40000100, 0x00080000,
        0x00000000, 0x40080000, 0x02080100, 0x40000100,
    },
    {
        0x20000010, 0x20400000, 0x00004000, 0x20404010, 0x20400000, 0x00000010,
        0x20404010, 0x00400000, 0x20004000, 0x00404010, 0x00400000, 0x20000010,
        0x00400010, 0x20004000, 0x20000000, 0x00004010, 0x00000000, 0x00400010,
        0x20004010, 0x00004000, 0x00404000, 0x20004010, 0x00000010, 0x20400010,
        0x20400010, 0x00000000, 0x00404010, 0x20404000, 0x00004010, 0x00404000,
        0x20404000, 0x20000000, 0x20004000, 0x00000010, 0x20400010, 0x00404000,
        0x20404010, 0x00400000, 0x00004010, 0x20000010, 0x00400000, 0x20004000,
        0x20000000, 0x00004010, 0x20000010, 0x20404010, 0x00404000, 0x20400000,
        0x00404010, 0x20404000, 0x00000000, 0x20400010, 0x00000010, 0x00004000,
        0x20400000, 0x00404010, 0x00004000, 0x00400010, 0x20004010, 0x00000000,
        0x20404000, 0x20000000, 0x00400010, 0x20004010,
    },
    {
        0x00200000, 0x04200002, 0x04000802, 0x00000000, 0x00000800, 0x04000802,
        0x00200802, 0x04200800, 0x04200802, 0x00200000, 0x00000000, 0x04000002,
        0x00000002, 0x04000000, 0x04200002, 0x00000802, 0x04000800, 0x00200802,
        0x00200002, 0x04000800, 0x04000002, 0x04200000, 0x04200800, 0x00200002,
        0x04200000, 0x00000800, 0x00000802, 0x04200802, 0x00200800, 0x00000002,
        0x04000000, 0x00200800, 0x04000000, 0x00200800, 0x00200000, 0x04000802,
        0x04000802, 0x04200002, 0x04200002, 0x00000002, 0x00200002, 0x04000000,
        0x04000800, 0x00200000, 0x04200800, 0x00000802, 0x00200802, 0x04200800,
        0x00000802, 0x04000002, 0x04200802, 0x04200000, 0x00200800, 0x00000000,
        0x00000002, 0x04200802, 0x00000000, 0x00200802, 0x04200000, 0x00000800,
        0x04000002, 0x04000800, 0x00000800, 0x00200002,
    },
    {
        0x10001040, 0x00001000, 0x00040000, 0x10041040, 0x10000000, 0x10001040,
        0x00000040, 0x10000000, 0x00040040, 0x10040000, 0x10041040, 0x00041000,
        0x10041000, 0x00041040, 0x00001000, 0x00000040, 0x10040000, 0x10000040,
        0x10001000, 0x00001040, 0x00041000, 0x00040040, 0x10040040, 0x10041000,
        0x00001040, 0x00000000, 0x00000000, 0x10040040, 0x10000040, 0x10001000,
        0x00041040, 0x00040000, 0x00041040, 0x00040000, 0x10041000, 0x00001000,
        0x00000040, 0x10040040, 0x00001000, 0x00041040, 0x10001000, 0x00000040,
        0x10000040, 0x10040000, 0x10040040, 0x10000000, 0x00040000, 0x10001040,
        0x00000000, 0x10041040, 0x00040040, 0x10000040, 0x10040000, 0x10001000,
        0x10001040, 0x00000000, 0x10041040, 0x00041000, 0x00041000, 0x00001040,
        0x00001040, 0x00040040, 0x10000000, 0x10041000,
    },
};

/* PC-1's spread of a key nibble: bit b to the low bit of byte b (lhs) or of byte 3 - b (rhs) */
const uint32_t des_lhs[16] = {
    0x00000000, 0x00000001, 0x00000100, 0x00000101, 0x00010000, 0x00010001, 0x00010100, 0x00010101,
    0x01000000, 0x01000001, 0x01000100, 0x01000101, 0x01010000, 0x01010001, 0x01010100, 0x01010101,
};

const uint32_t des_rhs[16] = {
    0x00000000, 0x01000000, 0x00010000, 0x01010000, 0x00000100, 0x01000100, 0x00010100, 0x01010100,
    0x00000001, 0x01000001, 0x00010001, 0x01010001, 0x00000101, 0x01000101, 0x00010101, 0x01010101,
};

/* The 4 weak and 12 semi-weak keys: C and D each all zeros, all ones or alternating, odd parity; stock's order */
const uint8_t des_weak_keys[16][8] = {
    {0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01},
    {0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE},
    {0x1F, 0x1F, 0x1F, 0x1F, 0x0E, 0x0E, 0x0E, 0x0E},
    {0xE0, 0xE0, 0xE0, 0xE0, 0xF1, 0xF1, 0xF1, 0xF1},
    {0x01, 0x1F, 0x01, 0x1F, 0x01, 0x0E, 0x01, 0x0E},
    {0x1F, 0x01, 0x1F, 0x01, 0x0E, 0x01, 0x0E, 0x01},
    {0x01, 0xE0, 0x01, 0xE0, 0x01, 0xF1, 0x01, 0xF1},
    {0xE0, 0x01, 0xE0, 0x01, 0xF1, 0x01, 0xF1, 0x01},
    {0x01, 0xFE, 0x01, 0xFE, 0x01, 0xFE, 0x01, 0xFE},
    {0xFE, 0x01, 0xFE, 0x01, 0xFE, 0x01, 0xFE, 0x01},
    {0x1F, 0xE0, 0x1F, 0xE0, 0x0E, 0xF1, 0x0E, 0xF1},
    {0xE0, 0x1F, 0xE0, 0x1F, 0xF1, 0x0E, 0xF1, 0x0E},
    {0x1F, 0xFE, 0x1F, 0xFE, 0x0E, 0xFE, 0x0E, 0xFE},
    {0xFE, 0x1F, 0xFE, 0x1F, 0xFE, 0x0E, 0xFE, 0x0E},
    {0xE0, 0xFE, 0xE0, 0xFE, 0xF1, 0xFE, 0xF1, 0xFE},
    {0xFE, 0xE0, 0xFE, 0xE0, 0xFE, 0xF1, 0xFE, 0xF1},
};

static inline uint32_t get_be32(const uint8_t *b)
{
    return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | (uint32_t)b[3];
}

static inline void put_be32(uint8_t *b, uint32_t v)
{
    b[0] = (uint8_t)(v >> 24);
    b[1] = (uint8_t)(v >> 16);
    b[2] = (uint8_t)(v >> 8);
    b[3] = (uint8_t)v;
}

static inline uint32_t rol32(uint32_t v, unsigned n)
{
    return v << n | v >> (32 - n);
}

/* FIPS 46-3's IP as swaps of bit groups; it leaves L in *x and R in *y, each rotated left by one bit. */
static inline void des_ip(uint32_t *x, uint32_t *y)
{
    uint32_t t;

    t = ((*x >> 4) ^ *y) & 0x0F0F0F0F;
    *y ^= t;
    *x ^= t << 4;
    t = ((*x >> 16) ^ *y) & 0x0000FFFF;
    *y ^= t;
    *x ^= t << 16;
    t = ((*y >> 2) ^ *x) & 0x33333333;
    *x ^= t;
    *y ^= t << 2;
    t = ((*y >> 8) ^ *x) & 0x00FF00FF;
    *x ^= t;
    *y ^= t << 8;
    *y = rol32(*y, 1);
    t = (*x ^ *y) & 0xAAAAAAAA;
    *y ^= t;
    *x ^= t;
    *x = rol32(*x, 1);
}

/* IP-1, the inverse of des_ip, on the preoutput's halves *a (R16) and *b (L16). */
static inline void des_fp(uint32_t *a, uint32_t *b)
{
    uint32_t t;

    *a = rol32(*a, 31);
    t = (*a ^ *b) & 0xAAAAAAAA;
    *a ^= t;
    *b = rol32(*b ^ t, 31);
    t = ((*b >> 8) ^ *a) & 0x00FF00FF;
    *a ^= t;
    *b ^= t << 8;
    t = ((*b >> 2) ^ *a) & 0x33333333;
    *a ^= t;
    *b ^= t << 2;
    t = ((*a >> 16) ^ *b) & 0x0000FFFF;
    *b ^= t;
    *a ^= t << 16;
    t = ((*a >> 4) ^ *b) & 0x0F0F0F0F;
    *b ^= t;
    *a ^= t << 4;
}

/* One round: b ^ f(a, K) with K in sk[0] (S-boxes 2, 4, 6, 8) and sk[1] (S-boxes 1, 3, 5, 7). */
static inline uint32_t des_round(const uint32_t *sk, uint32_t a, uint32_t b)
{
    uint32_t t = sk[0] ^ a;

    b ^= des_sb[7][t & 0x3F] ^ des_sb[5][(t >> 8) & 0x3F] ^ des_sb[3][(t >> 16) & 0x3F] ^
         des_sb[1][(t >> 24) & 0x3F];
    t = sk[1] ^ rol32(a, 28);
    b ^= des_sb[6][t & 0x3F] ^ des_sb[4][(t >> 8) & 0x3F] ^ des_sb[2][(t >> 16) & 0x3F] ^
         des_sb[0][(t >> 24) & 0x3F];
    return b;
}

void des_init(des_context *ctx)
{
    __aeabi_memclr4(ctx, sizeof *ctx);
}

void des_free(des_context *ctx)
{
    if (ctx != NULL)
        des_zeroize(ctx, sizeof *ctx);
}

void des3_init(des3_context *ctx)
{
    __aeabi_memclr4(ctx, sizeof *ctx);
}

void des3_free(des3_context *ctx)
{
    if (ctx != NULL)
        des_zeroize(ctx, sizeof *ctx);
}

int des_key_check_weak(const uint8_t key[8])
{
    int i;

    for (i = 0; i < 16; i++)
        if (memcmp(des_weak_keys[i], key, 8) == 0)
            return 1;
    return 0;
}

/* FIPS 46-3's key schedule: PC-1 into C (x) and D (y), then per round the shifts and PC-2 into the round's two
 * words, each holding four 6-bit groups of Kn in the byte lanes des_round reads. */
void des_setkey(uint32_t sk[32], const uint8_t key[8])
{
    uint32_t x = get_be32(key), y = get_be32(key + 4), t;
    int i;

    t = ((y >> 4) ^ x) & 0x0F0F0F0F;
    x ^= t;
    y ^= t << 4;
    /* x's bits 4, 12, 20 and 28 are never read below, so only y takes this swap */
    y ^= (y ^ x) & 0x10101010;
    x = (des_lhs[x & 0xF] << 3) | (des_lhs[(x >> 8) & 0xF] << 2) | (des_lhs[(x >> 16) & 0xF] << 1) |
        des_lhs[(x >> 24) & 0xF] | (des_lhs[(x >> 5) & 0xF] << 7) | (des_lhs[(x >> 13) & 0xF] << 6) |
        (des_lhs[(x >> 21) & 0xF] << 5) | (des_lhs[(x >> 29) & 0xF] << 4);
    y = (des_rhs[(y >> 1) & 0xF] << 3) | (des_rhs[(y >> 9) & 0xF] << 2) | (des_rhs[(y >> 17) & 0xF] << 1) |
        des_rhs[(y >> 25) & 0xF] | (des_rhs[(y >> 4) & 0xF] << 7) | (des_rhs[(y >> 12) & 0xF] << 6) |
        (des_rhs[(y >> 20) & 0xF] << 5) | (des_rhs[(y >> 28) & 0xF] << 4);
    x &= 0x0FFFFFFF;
    y &= 0x0FFFFFFF;
    for (i = 0; i < 16; i++) {
        unsigned shift = (i < 2 || i == 8 || i == 15) ? 1 : 2;

        x = ((x << shift) | (x >> (28 - shift))) & 0x0FFFFFFF;
        y = ((y << shift) | (y >> (28 - shift))) & 0x0FFFFFFF;
        *sk++ = ((x << 4) & 0x24000000) | ((x << 28) & 0x10000000) | ((x << 14) & 0x08000000) |
                ((x << 18) & 0x02080000) | ((x << 6) & 0x01000000) | ((x << 9) & 0x00200000) |
                ((x >> 1) & 0x00100000) | ((x << 10) & 0x00040000) | ((x << 2) & 0x00020000) |
                ((x >> 10) & 0x00010000) | ((y >> 13) & 0x00002000) | ((y >> 4) & 0x00001000) |
                ((y << 6) & 0x00000800) | ((y >> 1) & 0x00000400) | ((y >> 14) & 0x00000200) |
                (y & 0x00000100) | ((y >> 5) & 0x00000020) | ((y >> 10) & 0x00000010) |
                ((y >> 3) & 0x00000008) | ((y >> 18) & 0x00000004) | ((y >> 26) & 0x00000002) |
                ((y >> 24) & 0x00000001);
        *sk++ = ((x << 15) & 0x20020000) | ((x << 17) & 0x10000000) | ((x << 10) & 0x08000000) |
                ((x << 22) & 0x04000000) | ((x >> 2) & 0x02000000) | ((x << 1) & 0x01000000) |
                ((x << 16) & 0x00200000) | ((x << 11) & 0x00100000) | ((x << 3) & 0x00080000) |
                ((x >> 6) & 0x00040000) | ((x >> 4) & 0x00010000) | ((y >> 2) & 0x00002000) |
                ((y << 8) & 0x00001000) | ((y >> 14) & 0x00000808) | ((y >> 9) & 0x00000400) |
                (y & 0x00000200) | ((y << 7) & 0x00000100) | ((y >> 7) & 0x00000020) |
                ((y >> 3) & 0x00000011) | ((y << 2) & 0x00000004) | ((y >> 21) & 0x00000002);
    }
}

int des_setkey_enc(des_context *ctx, const uint8_t key[8])
{
    des_setkey(ctx->sk, key);
    return 0;
}

int des_setkey_dec(des_context *ctx, const uint8_t key[8])
{
    uint32_t t;
    int i;

    des_setkey(ctx->sk, key);
    for (i = 0; i < 16; i += 2) {
        t = ctx->sk[i];
        ctx->sk[i] = ctx->sk[30 - i];
        ctx->sk[30 - i] = t;
        t = ctx->sk[i + 1];
        ctx->sk[i + 1] = ctx->sk[31 - i];
        ctx->sk[31 - i] = t;
    }
    return 0;
}

/* Two-key triple DES: esk runs K1 forward, K2 backward, K1 forward; dsk the reverse. */
void des3_set2key(uint32_t esk[96], uint32_t dsk[96], const uint8_t key[16])
{
    int i;

    des_setkey(esk, key);
    des_setkey(dsk + 32, key + 8);
    for (i = 0; i < 32; i += 2) {
        dsk[i] = esk[30 - i];
        dsk[i + 1] = esk[31 - i];
        esk[i + 32] = dsk[62 - i];
        esk[i + 33] = dsk[63 - i];
        esk[i + 64] = esk[i];
        esk[i + 65] = esk[i + 1];
        dsk[i + 64] = dsk[i];
        dsk[i + 65] = dsk[i + 1];
    }
}

int des3_set2key_enc(des3_context *ctx, const uint8_t key[16])
{
    uint32_t sk[96];

    des3_set2key(ctx->sk, sk, key);
    des_zeroize(sk, sizeof sk);
    return 0;
}

int des3_set2key_dec(des3_context *ctx, const uint8_t key[16])
{
    uint32_t sk[96];

    des3_set2key(sk, ctx->sk, key);
    des_zeroize(sk, sizeof sk);
    return 0;
}

/* Three-key triple DES: esk runs K1 forward, K2 backward, K3 forward; dsk the reverse. */
void des3_set3key(uint32_t esk[96], uint32_t dsk[96], const uint8_t key[24])
{
    int i;

    des_setkey(esk, key);
    des_setkey(dsk + 32, key + 8);
    des_setkey(esk + 64, key + 16);
    for (i = 0; i < 32; i += 2) {
        dsk[i] = esk[94 - i];
        dsk[i + 1] = esk[95 - i];
        esk[i + 32] = dsk[62 - i];
        esk[i + 33] = dsk[63 - i];
        dsk[i + 64] = esk[30 - i];
        dsk[i + 65] = esk[31 - i];
    }
}

int des3_set3key_enc(des3_context *ctx, const uint8_t key[24])
{
    uint32_t sk[96];

    des3_set3key(ctx->sk, sk, key);
    des_zeroize(sk, sizeof sk);
    return 0;
}

int des3_set3key_dec(des3_context *ctx, const uint8_t key[24])
{
    uint32_t sk[96];

    des3_set3key(sk, ctx->sk, key);
    des_zeroize(sk, sizeof sk);
    return 0;
}

int des_crypt_ecb(des_context *ctx, const uint8_t in[8], uint8_t out[8])
{
    const uint32_t *sk = ctx->sk;
    uint32_t x = get_be32(in), y = get_be32(in + 4);
    int i;

    des_ip(&x, &y);
    for (i = 0; i < 8; i++, sk += 4) {
        x = des_round(sk, y, x);
        y = des_round(sk + 2, x, y);
    }
    des_fp(&y, &x);
    put_be32(out, y);
    put_be32(out + 4, x);
    return 0;
}

/* Mode 1 encrypts, any other decrypts; iv ends as the last ciphertext block. -2: len is not a multiple of 8. */
int des_crypt_cbc(des_context *ctx, int mode, uint32_t len, uint8_t iv[8], const uint8_t *in, uint8_t *out)
{
    uint8_t prev[8];
    int i;

    if (len % 8 != 0)
        return -2;
    for (; len != 0; len -= 8, in += 8, out += 8) {
        if (mode == 1) {
            for (i = 0; i < 8; i++)
                out[i] = in[i] ^ iv[i];
            des_crypt_ecb(ctx, out, out);
            __aeabi_memcpy(iv, out, 8);
        } else {
            __aeabi_memcpy(prev, in, 8);
            des_crypt_ecb(ctx, in, out);
            for (i = 0; i < 8; i++)
                out[i] ^= iv[i];
            __aeabi_memcpy(iv, prev, 8);
        }
    }
    return 0;
}

int des3_crypt_ecb(des3_context *ctx, const uint8_t in[8], uint8_t out[8])
{
    const uint32_t *sk = ctx->sk;
    uint32_t x = get_be32(in), y = get_be32(in + 4);
    int i;

    des_ip(&x, &y);
    for (i = 0; i < 8; i++, sk += 4) {
        x = des_round(sk, y, x);
        y = des_round(sk + 2, x, y);
    }
    for (i = 0; i < 8; i++, sk += 4) {
        y = des_round(sk, x, y);
        x = des_round(sk + 2, y, x);
    }
    for (i = 0; i < 8; i++, sk += 4) {
        x = des_round(sk, y, x);
        y = des_round(sk + 2, x, y);
    }
    des_fp(&y, &x);
    put_be32(out, y);
    put_be32(out + 4, x);
    return 0;
}

/* As des_crypt_cbc, with triple DES. */
int des3_crypt_cbc(des3_context *ctx, int mode, uint32_t len, uint8_t iv[8], const uint8_t *in, uint8_t *out)
{
    uint8_t prev[8];
    int i;

    if (len % 8 != 0)
        return -2;
    for (; len != 0; len -= 8, in += 8, out += 8) {
        if (mode == 1) {
            for (i = 0; i < 8; i++)
                out[i] = in[i] ^ iv[i];
            des3_crypt_ecb(ctx, out, out);
            __aeabi_memcpy(iv, out, 8);
        } else {
            __aeabi_memcpy(prev, in, 8);
            des3_crypt_ecb(ctx, in, out);
            for (i = 0; i < 8; i++)
                out[i] ^= iv[i];
            __aeabi_memcpy(iv, prev, 8);
        }
    }
    return 0;
}

/* Returns len, or 0 without a block written when len is not a multiple of 8 (the key schedule is then not wiped). */
uint32_t des_ecb_encrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t key[8])
{
    des_context ctx;
    uint32_t padded = (len / 8 + (len % 8 != 0)) * 8;
    uint32_t i;

    des_setkey_enc(&ctx, key);
    if (padded != len)
        return 0;
    for (i = 0; i < len; i += 8)
        des_crypt_ecb(&ctx, in + i, out + i);
    des_free(&ctx);
    return padded;
}

/* Returns 0, or 1 without a block written when len is not a multiple of 8. */
int des_ecb_decrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t key[8])
{
    des_context ctx;
    uint32_t i;

    if (len % 8 != 0)
        return 1;
    des_setkey_dec(&ctx, key);
    for (i = 0; i < len; i += 8)
        des_crypt_ecb(&ctx, in + i, out + i);
    des_free(&ctx);
    return 0;
}

/* A NULL iv means a zero one. Returns len, also when des_crypt_cbc refused the length and wrote nothing. */
uint32_t des_cbc_encrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t key[8], uint8_t *iv)
{
    des_context ctx;
    uint8_t zero_iv[8] = {0};

    if (iv == NULL)
        iv = zero_iv;
    des_setkey_enc(&ctx, key);
    des_crypt_cbc(&ctx, 1, len, iv, in, out);
    des_free(&ctx);
    return len;
}

/* A NULL iv means a zero one. Returns 0, also when des_crypt_cbc refused the length and wrote nothing. */
int des_cbc_decrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t key[8], uint8_t *iv)
{
    des_context ctx;
    uint8_t zero_iv[8] = {0};

    if (iv == NULL)
        iv = zero_iv;
    des_setkey_dec(&ctx, key);
    des_crypt_cbc(&ctx, 0, len, iv, in, out);
    des_free(&ctx);
    return 0;
}

/* keylen 16 or 24; any other leaves the key schedule unset. Returns as des_ecb_encrypt. */
uint32_t des3_ecb_encrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t *key, int keylen)
{
    des3_context ctx;
    uint32_t padded = (len / 8 + (len % 8 != 0)) * 8;
    uint32_t i;

    if (keylen == 16)
        des3_set2key_enc(&ctx, key);
    else if (keylen == 24)
        des3_set3key_enc(&ctx, key);
    if (padded != len)
        return 0;
    for (i = 0; i < len; i += 8)
        des3_crypt_ecb(&ctx, in + i, out + i);
    des3_free(&ctx);
    return padded;
}

/* keylen 16 or 24; any other leaves the key schedule unset. Returns as des_ecb_decrypt. */
int des3_ecb_decrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t *key, int keylen)
{
    des3_context ctx;
    uint32_t i;

    if (len % 8 != 0)
        return 1;
    if (keylen == 16)
        des3_set2key_dec(&ctx, key);
    else if (keylen == 24)
        des3_set3key_dec(&ctx, key);
    for (i = 0; i < len; i += 8)
        des3_crypt_ecb(&ctx, in + i, out + i);
    des3_free(&ctx);
    return 0;
}

/* A len that is not a multiple of 8 is padded with zero bytes: out then takes len rounded up. Returns len. */
uint32_t des3_cbc_encrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t *key, int keylen,
                          uint8_t *iv)
{
    des3_context ctx;
    uint8_t zero_iv[8] = {0};
    uint32_t padded;
    uint8_t *buf;

    if (iv == NULL)
        iv = zero_iv;
    if (keylen == 16)
        des3_set2key_enc(&ctx, key);
    else if (keylen == 24)
        des3_set3key_enc(&ctx, key);
    if (len % 8 == 0) {
        des3_crypt_cbc(&ctx, 1, len, iv, in, out);
    } else {
        padded = len - len % 8 + 8;
        buf = calloc(1, padded);
        __aeabi_memcpy(buf, in, len);
        des3_crypt_cbc(&ctx, 1, padded, iv, buf, out);
        free(buf);
    }
    des3_free(&ctx);
    return len;
}

/* Returns 0, or 1 without a block written when len is not a multiple of 8. */
int des3_cbc_decrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t *key, int keylen, uint8_t *iv)
{
    des3_context ctx;
    uint8_t zero_iv[8] = {0};

    if (len % 8 != 0)
        return 1;
    if (iv == NULL)
        iv = zero_iv;
    if (keylen == 16)
        des3_set2key_dec(&ctx, key);
    else if (keylen == 24)
        des3_set3key_dec(&ctx, key);
    des3_crypt_cbc(&ctx, 0, len, iv, in, out);
    des3_free(&ctx);
    return 0;
}

/* Two-key triple DES on the image's vectors; the decryption's line also says "enc", as stock's does. */
void des_self_test(void)
{
    /* word-aligned, as stock copies them: __aeabi_memcpy4 for the vectors, one ldmia/stmia for the key */
    uint8_t out[32], plain[32] __attribute__((aligned(4))), cipher[32] __attribute__((aligned(4)));
    uint8_t key[16] __attribute__((aligned(4)));

    __aeabi_memcpy4(plain, des_test_plain, sizeof plain);
    __builtin_memcpy(key, des_test_key, sizeof key);
    __aeabi_memcpy4(cipher, des_test_cipher, sizeof cipher);
    printf("DES Algorithm Test\n");
    des3_ecb_encrypt(out, plain, sizeof plain, key, sizeof key);
    printf(memcmp(out, cipher, sizeof out) == 0 ? "ecb enc model passed\n" : "ecb enc model failed\n");
    des3_ecb_decrypt(out, cipher, sizeof cipher, key, sizeof key);
    printf(memcmp(out, plain, sizeof out) == 0 ? "ecb enc model passed\n" : "ecb enc model failed\n");
}

void des_zeroize(void *buf, size_t n)
{
    /* volatile: the stores must stay, and must not become a memset call */
    volatile uint8_t *p = buf;

    while (n--)
        *p++ = 0;
}
