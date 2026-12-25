/* A byte buffer object of the motor app (our name; fields at stock's offsets, named by their use in 0x8826-0x883a).
 * GPLv3. */
#ifndef BYTES_H
#define BYTES_H

#include <stdint.h>

typedef struct Bytes Bytes;

struct Bytes {
    uint16_t u16_000;
    uint8_t from_frame; /* 1: the command came as a binary frame, else from the text shell */
    uint8_t unread_003[0x006 - 0x003];
    uint8_t rx_ok;
    uint8_t parse_state;
    uint8_t buf[0x102 - 0x008];
    char words[5][50];
    uint16_t text_on;
    uint16_t bus_addr;
    uint16_t len;
    uint8_t unread_202[0x204 - 0x202];
    uint8_t *rx_buf;
    float f_208;
    uint8_t *rx;
    uint16_t rx_len;
    uint8_t unread_212;
    uint8_t rx_frames;
    uint8_t *data; /* the frame's data bytes (0xd596 sets it to frame + 5) */
    uint8_t rx_addr;
    uint8_t frame_len;
    uint8_t frame_state;
    uint8_t func;
    uint8_t crc_rx;
    uint8_t data_len;
    uint8_t crc_calc;
    uint8_t crc_tx;
    uint16_t version;
    uint8_t unread_222[0x224 - 0x222];
    const char *build_date;
    uint8_t (*init)(Bytes *self);
    uint8_t unread_22c[0x238 - 0x22c];
    void (*report)(uint8_t ok, uint8_t verbose, const char *ok_text, const char *fail_text);
    uint8_t unread_23c[0x240 - 0x23c];
    void (*put)(Bytes *self, uint8_t c);
    uint8_t unread_244[0x248 - 0x244];
};

void bytes_report(uint8_t ok, uint8_t verbose, const char *ok_text, const char *fail_text);
void bytes_put(Bytes *self, uint8_t c);
uint8_t bytes_init(Bytes *self);

#endif
