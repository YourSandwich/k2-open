/* A tag as the FM15L013 driver and the app hold it, on the CFS boards; a header of its own because des_fm15.h and
 * app_l3up.h, which both use it, exclude each other. GPLv3. */
#ifndef FM15_TAG_H
#define FM15_TAG_H

#include <stdint.h>

/* What the tag detect (INS 0x77) returns: ATQA, UID (4 or 7 bytes), SAK. The gap before SAK is 5 bytes on cfs0 and 1
 * on cfs6, whose FM15 file sets FM15_TAG_INFO_PAD before including this header. */
#ifndef FM15_TAG_INFO_PAD
#define FM15_TAG_INFO_PAD 5
#endif
struct fm15_tag_info {
    uint8_t atqa[2];
    uint8_t uid[7];
    uint8_t unused[FM15_TAG_INFO_PAD];
    uint8_t sak;
    uint8_t uid_len;
};

/* The app's per-reader tag record as the driver reads and writes it (the app owns it). */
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

/* What the app and the driver call of each other: 0 is good. */
extern uint8_t rfid_key_cached;
extern uint8_t fm15_key[16];
int fm15_init(void);
void fm15_detect(void);
int rfid_detect_tag(struct fm15_tag *tag);
int fm15_tag_read(struct fm15_tag *tag);
int fm15_life_update(struct fm15_tag *tag, uint32_t used);
int rfid_key_read(uint8_t *key);
void rfid_derive_key(const uint8_t uid[4], uint8_t key[6]);
void rfid_block_decrypt(const uint8_t in[16], uint8_t out[16]);

#endif
