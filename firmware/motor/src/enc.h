/* The motor app's encoder object, stock's `enc` (sys+0xc): fields and methods at stock's offsets, added as the
 * functions that use them are written (notes/boards/mot_023.md). The encoder sits on SPI1, reached through
 * the HAL's spi_xfer. GPLv3. */
#ifndef ENC_H
#define ENC_H

#include <stdint.h>
#include "mcu.h"

#define ENC_CMD_READ 0x30
#define ENC_CMD_WRITE 0x60
#define ENC_SPI_TIMEOUT 100

typedef struct Enc Enc;

struct Enc {
    Mcu *mcu;
    uint8_t *rx;
    uint16_t single_turn;
    uint16_t simulate;
    uint16_t fresh;
    uint8_t reg_113;
    uint8_t unread_0f;
    uint32_t bits;
    int32_t counts_per_turn;
    int32_t dir;
    int32_t raw_read;
    int32_t raw_mod;
    int32_t raw;
    int32_t raw_last;
    int32_t position;
    int32_t turns;
    float sim_step;
    float sim_angle;
    void (*construct)(Enc *self);
    uint8_t (*init)(Enc *self);
    uint8_t (*read_113)(Enc *self);
    uint8_t (*write_reg)(Enc *self, uint16_t reg, uint8_t *data, uint8_t n);
    uint8_t (*read_reg)(Enc *self, uint16_t reg, uint8_t *out, uint8_t n);
    uint8_t (*cmd_c0)(Enc *self);
    int32_t (*unwrap)(Enc *self);
    int32_t (*update)(Enc *self);
    uint16_t (*read_angle)(Enc *self);
    void (*read_raw)(Enc *self);
    int32_t (*direction)(Enc *self);
};

int32_t enc_unwrap(Enc *self);
int32_t enc_update(Enc *self);
void enc_read_raw(Enc *self);
int32_t enc_direction(Enc *self);
uint8_t enc_read_113(Enc *self);
uint8_t enc_write_reg(Enc *self, uint16_t reg, uint8_t *data, uint8_t n);
uint8_t enc_cmd_c0(Enc *self);
uint16_t enc_read_angle(Enc *self);
uint8_t enc_read_reg(Enc *self, uint16_t reg, uint8_t *out, uint8_t n);
uint8_t enc_init(Enc *self);
void enc_construct(Enc *self);

#endif
