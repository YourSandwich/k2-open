/* mot_023 0xd596, sys+0xa00: runs comm's input: a binary frame (notes/protocol/msgblock_485.md) is checked step by
 * step in parse_state and run by its command byte; a text line is split at spaces into words and run by the first
 * word's name. Each handler gets the words or the frame as its argument. GPLv3. */
#include <stddef.h>
#include <string.h>
#include "sys.h"

uint8_t crc8(const uint8_t *data, uint32_t len);

/* words[w][c] at stock's offset in sys's bytes, unbounded as stock's index: past the 5 words it runs on through the
 * rest of sys and past sys's end. */
static void text_put(unsigned char *rep, uint8_t w, uint8_t c, unsigned char ch)
{
    rep[offsetof(Sys, comm.words) + 50u * w + c] = ch;
}

void sys_parse_frame(Sys *self)
{
    char (*words)[50] = self->comm.words;
    unsigned char *rep = (unsigned char *)self;
    uint8_t k, w, c, i;
    int n;

    for (k = 0; k < 5; k++) {
        words[k][0] = 0;
    }
    if (self->comm.rx[0] == 0xf7) {
        self->comm.parse_state = 1;
        self->comm.rx_addr = self->comm.rx[1];
        if (self->comm.rx_addr != 0xff && self->comm.rx_addr != self->bus_addr) {
            self->comm.parse_state = 7;
            return;
        }
        self->comm.parse_state = 2;
        self->comm.frame_len = self->comm.rx[2];
        if (self->comm.frame_len + 2 >= self->comm.rx_len) {
            self->comm.parse_state = 7;
            return;
        }
        self->comm.parse_state = 3;
        self->comm.frame_state = self->comm.rx[3];
        self->comm.parse_state = 4;
        self->comm.func = self->comm.rx[4];
        self->comm.parse_state = 5;
        self->comm.data_len = self->comm.frame_len - 3;
        self->comm.data = &self->comm.rx[5];
        self->comm.parse_state = 6;
        self->comm.crc_rx = self->comm.rx[self->comm.frame_len + 2];
        self->comm.crc_calc = crc8(&self->comm.rx[2], self->comm.frame_len);
        if (self->comm.crc_rx != self->comm.crc_calc) {
            self->comm.parse_state = 7;
            return;
        }
        self->comm.from_frame = 1;
        for (n = 0; n < self->cmd_count; n++) {
            if (self->cmds[n].code == self->comm.func && (self->cmds[n].flag != 0 || self->comm.rx_addr != 0xff)) {
                self->cmds[n].handler(self, self->comm.rx);
                break;
            }
        }
        self->comm.from_frame = 0;
        self->comm.parse_state = 7;
        return;
    }
    if (self->comm.text_on == 0) {
        return;
    }
    w = 0;
    c = 0;
    /* A constant condition: with rx_len above 255 stock's u8 index never ends, and C11 may assume a loop with a
     * non-constant condition and no I/O does. */
    for (i = 0;; i++) {
        if (i >= self->comm.rx_len) {
            break;
        }
        if (self->comm.rx[i] == ' ') {
            text_put(rep, w, c, 0);
            w++;
            c = 0;
        } else {
            text_put(rep, w, c, self->comm.rx[i]);
            c++;
        }
    }
    text_put(rep, w, c, 0);
    for (n = 0; n < self->cmd_count; n++) {
        if (strcmp((const char *)rep + offsetof(Sys, comm.words), self->cmds[n].name) == 0) {
            self->cmds[n].handler(self, words);
            return;
        }
    }
}
