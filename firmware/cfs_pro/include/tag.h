/* CFS Pro main board: triple DES, the FM15L013 secure element and the filament tags (src/rfid/). Names are ours where
 * the image has none. GPLv3. */
#ifndef CFS_PRO_TAG_H
#define CFS_PRO_TAG_H

#include "hal.h"

/* des.c */
typedef struct {
    uint32_t sk[96];
} des3_context;
uint32_t des3_ecb_encrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t *key, int keylen);
int des3_ecb_decrypt(uint8_t *out, const uint8_t *in, uint32_t len, const uint8_t *key, int keylen);

/* What the tag detect (INS 0x77) returns: ATQA, UID (4 or 7 bytes), SAK. */
struct fm15_tag_info {
    uint8_t atqa[2];
    uint8_t uid[8];
    uint8_t sak;
    uint8_t uid_len;
};

struct fm15_tag {
    uint16_t reader;
    uint16_t index;
    uint32_t total;
    uint32_t unused_pct;
    uint32_t used;
    uint32_t life;
    uint8_t data[40];
    struct fm15_tag_info info;
};

/* fm15l013.c: 0 is good */
uint8_t fm15_power_up(void);
uint8_t rfid_detect_tag(struct fm15_tag *tag);
uint8_t fm15_tag_read(struct fm15_tag *tag);
uint8_t fm15_life_update(struct fm15_tag *tag, uint32_t used);

int rfid_reader_select(uint8_t ch);
void rfid_data_show(const uint8_t *data);

/* tag.c */
int tag_init(void);
uint8_t tag_uid(uint8_t ch, uint8_t *uid);
uint8_t tag_find(uint8_t ch, uint8_t tries);
uint8_t tag_read(uint8_t ch, uint8_t tries);
void rfid_key_write(const uint8_t *key);
int rfid_key_read(uint8_t *key);
uint8_t tag_track_start(uint8_t ch);
uint8_t tag_track_stop(uint8_t ch);
uint8_t tag_save(uint8_t ch, uint8_t percent);
uint8_t tag_clear(uint8_t ch);
void tag_track_step(void);
uint8_t tag_data(uint8_t ch, uint8_t *out);
uint8_t tag_percent(uint8_t ch);
uint8_t tag_worn_out(uint8_t ch);
uint8_t tag_is_creality(uint8_t ch);
uint8_t tag_is_tracked(uint8_t ch);

/* aes.c: the keys of the MIFARE tags */
void rfid_derive_key(const uint8_t *uid, uint8_t *key);
void rfid_block_decrypt(const uint8_t *in, uint8_t *out);

#endif
