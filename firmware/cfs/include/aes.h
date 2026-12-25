/* CFS main board reference: AES-128 and the RFID key derivation of cfs0_153 (0x0802607e-0x0802649d;
 * firmware/cfs/functions_aes.tsv). The state is 16 bytes, column-major; the key object comes per build. GPLv3. */
#ifndef AES_H
#define AES_H

#include <stddef.h>
#include <stdint.h>

/* gen_aes_tables.py's FIPS-197 tables (src/aes/aes_tables.c) */
extern const uint8_t aes_sbox[256];
extern const uint8_t aes_inv_sbox[256];
/* 4 records of 12 bytes; words 0 and 1 are keys. Written per build by gen_aes_keys.py, never committed. */
extern const uint8_t rfid_aes_keys[4][12];
/* the round-key schedule, 44 words (src/aes/aes_data.c) */
extern uint8_t aes_round_keys[176];

void __aeabi_memcpy(void *dest, const void *src, size_t n);

/* out = key at 0-5 and 10-15, the default access bits ff 07 80 69 at 6-9 */
void rfid_sector_trailer(const uint8_t *key, uint8_t *out);
/* out[0..5] = the first 6 bytes of aes_encrypt_block(uid repeated 4 times, word 0 of each key record) */
void rfid_derive_key(const uint8_t *uid, uint8_t *out);
/* rfid_derive_key, then rfid_sector_trailer */
void rfid_trailer_from_uid(const uint8_t *uid, uint8_t *out);
/* out = in, encrypted under rfid_block_key */
void rfid_block_encrypt(const uint8_t *in, uint8_t *out);
/* out = in, decrypted under rfid_block_key */
void rfid_block_decrypt(const uint8_t *in, uint8_t *out);
/* key = word 1 of each key record */
void rfid_block_key(uint8_t *key);
void aes_key_expansion(const uint8_t *key);
/* InvShiftRows when inverse is not 0 */
void aes_shift_rows(uint8_t *state, int inverse);
/* InvMixColumns when inverse is 1, MixColumns otherwise */
void aes_mix_columns(uint8_t *state, int inverse);
void aes_encrypt_block(uint8_t *state, const uint8_t *key);
void aes_decrypt_block(uint8_t *state, const uint8_t *key);
uint8_t xtime(uint8_t x);
void aes_xor_bytes(uint8_t *dst, const uint8_t *src, uint8_t n);
/* through aes_inv_sbox when inverse is not 0 */
void aes_sub_bytes(uint8_t *state, int inverse);
void aes_add_round_key(uint8_t *state, const uint8_t *round_key);

#endif
