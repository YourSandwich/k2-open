/* CFS main board reference: AES-128 (FIPS-197) and the RFID key derivation as cfs0_153 runs them
 * (0x0802607e-0x0802649d): one static round-key schedule, Rcon kept as a local word doubled by xtime, and the inverse
 * transforms behind flags (aes_mix_columns takes only 1 as inverse, the others any non-zero value). GPLv3. */
#include "aes.h"

void rfid_sector_trailer(const uint8_t *key, uint8_t *out)
{
    uint8_t i;

    out[6] = 0xFF;
    out[7] = 0x07;
    out[8] = 0x80;
    out[9] = 0x69;
    for (i = 0; i < 6; i++) {
        out[i] = key[i];
        out[10 + i] = key[i];
    }
}

void rfid_derive_key(const uint8_t *uid, uint8_t *out)
{
    uint8_t key[16], block[16], i, j;

    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            key[4 * i + j] = rfid_aes_keys[i][j];
    for (i = 0; i < 4; i++) {
        block[i] = uid[i];
        block[i + 4] = uid[i];
        block[i + 8] = uid[i];
        block[i + 12] = uid[i];
    }
    aes_encrypt_block(block, key);
    for (i = 0; i < 6; i++)
        out[i] = block[i];
}

void rfid_trailer_from_uid(const uint8_t *uid, uint8_t *out)
{
    uint8_t key[6];

    rfid_derive_key(uid, key);
    rfid_sector_trailer(key, out);
}

void rfid_block_encrypt(const uint8_t *in, uint8_t *out)
{
    uint8_t key[16];

    rfid_block_key(key);
    __aeabi_memcpy(out, in, 16);
    aes_encrypt_block(out, key);
}

void rfid_block_decrypt(const uint8_t *in, uint8_t *out)
{
    uint8_t key[16];

    rfid_block_key(key);
    __aeabi_memcpy(out, in, 16);
    aes_decrypt_block(out, key);
}

void rfid_block_key(uint8_t *key)
{
    uint8_t i, j;

    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            key[4 * i + j] = rfid_aes_keys[i][4 + j];
}

void aes_key_expansion(const uint8_t *key)
{
    uint8_t rcon[4] = {0x01, 0x00, 0x00, 0x00};
    uint8_t *w = aes_round_keys + 16;
    uint8_t i, j, t;

    for (i = 0; i < 16; i++)
        aes_round_keys[i] = key[i];
    for (i = 4; i < 44; i++, w += 4) {
        for (j = 0; j < 4; j++)
            w[j] = w[j - 4];
        if (i % 4 == 0) {
            t = w[0];
            w[0] = w[1];
            w[1] = w[2];
            w[2] = w[3];
            w[3] = t;
            for (j = 0; j < 4; j++)
                w[j] = aes_sbox[w[j]];
            aes_xor_bytes(w, rcon, 4);
            rcon[0] = xtime(rcon[0]);
        }
        aes_xor_bytes(w, w - 16, 4);
    }
}

void aes_shift_rows(uint8_t *s, int inverse)
{
    const uint8_t a1 = s[1], a5 = s[5], a9 = s[9], a13 = s[13];
    const uint8_t b2 = s[2], b6 = s[6], b10 = s[10], b14 = s[14];
    const uint8_t c3 = s[3], c7 = s[7], c11 = s[11], c15 = s[15];

    s[2] = b10;
    s[6] = b14;
    s[10] = b2;
    s[14] = b6;
    if (inverse) {
        s[1] = a13;
        s[5] = a1;
        s[9] = a5;
        s[13] = a9;
        s[3] = c7;
        s[7] = c11;
        s[11] = c15;
        s[15] = c3;
    } else {
        s[1] = a5;
        s[5] = a9;
        s[9] = a13;
        s[13] = a1;
        s[3] = c15;
        s[7] = c3;
        s[11] = c7;
        s[15] = c11;
    }
}

void aes_mix_columns(uint8_t *s, int inverse)
{
    uint8_t c, a0, a1, a2, a3, t, b0, b1, b2, b3, u, v, w;

    for (c = 0; c < 4; c++, s += 4) {
        a0 = s[0];
        a1 = s[1];
        a2 = s[2];
        a3 = s[3];
        t = a0 ^ a1 ^ a2 ^ a3;
        b0 = xtime(a0 ^ a1) ^ t ^ a0;
        b1 = xtime(a1 ^ a2) ^ t ^ a1;
        b2 = xtime(a2 ^ a3) ^ t ^ a2;
        b3 = xtime(a3 ^ a0) ^ t ^ a3;
        if (inverse == 1) {
            /* InvMixColumns as MixColumns of (a0 ^ u, a1 ^ v, a2 ^ u, a3 ^ v): the column times {04}x^2 + {05} */
            u = xtime(xtime(a0 ^ a2));
            v = xtime(xtime(a1 ^ a3));
            w = xtime(u ^ v);
            b0 ^= u ^ w;
            b1 ^= v ^ w;
            b2 ^= u ^ w;
            b3 ^= v ^ w;
        }
        s[0] = b0;
        s[1] = b1;
        s[2] = b2;
        s[3] = b3;
    }
}

void aes_encrypt_block(uint8_t *state, const uint8_t *key)
{
    uint8_t round;

    aes_key_expansion(key);
    aes_add_round_key(state, aes_round_keys);
    for (round = 1; round < 10; round++) {
        aes_sub_bytes(state, 0);
        aes_shift_rows(state, 0);
        aes_mix_columns(state, 0);
        aes_add_round_key(state, aes_round_keys + 16 * round);
    }
    aes_sub_bytes(state, 0);
    aes_shift_rows(state, 0);
    aes_add_round_key(state, aes_round_keys + 160);
}

void aes_decrypt_block(uint8_t *state, const uint8_t *key)
{
    uint8_t round;

    aes_key_expansion(key);
    aes_add_round_key(state, aes_round_keys + 160);
    for (round = 10; round > 1; round--) {
        aes_shift_rows(state, 1);
        aes_sub_bytes(state, 1);
        aes_add_round_key(state, aes_round_keys + 16 * round - 16);
        aes_mix_columns(state, 1);
    }
    aes_shift_rows(state, 1);
    aes_sub_bytes(state, 1);
    aes_add_round_key(state, aes_round_keys);
}

uint8_t xtime(uint8_t x)
{
    return (uint8_t)(x << 1) ^ (x & 0x80 ? 0x1B : 0x00);
}

void aes_xor_bytes(uint8_t *dst, const uint8_t *src, uint8_t n)
{
    uint8_t i;

    for (i = 0; i < n; i++)
        dst[i] ^= src[i];
}

void aes_sub_bytes(uint8_t *state, int inverse)
{
    const uint8_t *table = inverse ? aes_inv_sbox : aes_sbox;
    uint8_t i;

    for (i = 0; i < 16; i++)
        state[i] = table[state[i]];
}

void aes_add_round_key(uint8_t *state, const uint8_t *round_key)
{
    aes_xor_bytes(state, round_key, 16);
}
