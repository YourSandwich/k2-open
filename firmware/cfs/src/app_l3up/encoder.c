/* cfs0 app: the MT6826 angle encoder over its SPI bus: registers, the angle as a 15-bit count, and the object's set-up.
 * With simulated set, a position that turns by sim_step a reading stands in for the chip. */
#include "app_l3up.h"
#include "clib.h"

#define REG_READ 0x30
#define REG_WRITE 0x60
#define REG_BYTES_MAX 4
#define SPI_TIMEOUT_MS 100
#define SIM_STEP_SHARE 0.1f

/* Command bytes as they leave the pins. By encoder_reg_read's form the first reads register 0x113 and the last 0x003,
 * the angle; no code of the image calls the first two. */
const union encoder_cmd encoder_cmds[ENCODER_CMDS] = {
    [ENCODER_CMD_31] = {.b = {0x31, 0x13}}, [ENCODER_CMD_C0] = {.b = {0xc0}}, [ENCODER_CMD_ANGLE] = {.b = {0x30, 0x03}}};

static uint8_t command_send(const struct encoder *e, int command)
{
    union encoder_cmd out;
    union encoder_cmd in = {.word = 0};

    out = encoder_cmds[command];
    e->bus->transfer(out.b, in.b, 3, SPI_TIMEOUT_MS);
    return in.b[0];
}

uint8_t encoder_cmd_c0(const struct encoder *e)
{
    return command_send(e, ENCODER_CMD_C0);
}

uint8_t encoder_reg_read(const struct encoder *e, uint16_t reg, uint8_t *data, uint32_t len)
{
    uint32_t out[2] = {0, 0}, in[2] = {0, 0};
    uint8_t *bytes = (uint8_t *)out;

    if (len > REG_BYTES_MAX)
        return 0;
    bytes[0] = (uint8_t)(REG_READ | reg >> 8);
    bytes[1] = (uint8_t)reg;
    e->bus->transfer(bytes, (uint8_t *)in, len + 2, SPI_TIMEOUT_MS);
    __aeabi_memcpy(data, (uint8_t *)in + 2, len);
    return 1;
}

uint8_t encoder_reg_write(const struct encoder *e, uint16_t reg, const uint8_t *data, uint32_t len)
{
    uint32_t out[2] = {0, 0}, in[2] = {0, 0};
    uint8_t *bytes = (uint8_t *)out;

    if (len > REG_BYTES_MAX)
        return 0;
    bytes[0] = (uint8_t)(REG_WRITE | reg >> 8);
    bytes[1] = (uint8_t)reg;
    for (uint32_t i = 0; i < len; i++)
        bytes[2 + i] = data[i];
    e->bus->transfer(bytes, (uint8_t *)in, len + 2, SPI_TIMEOUT_MS);
    return 1;
}

uint8_t encoder_cmd_31(const struct encoder *e)
{
    return command_send(e, ENCODER_CMD_31);
}

void encoder_read(struct encoder *e)
{
    e->count = e->read_count(e);
    e->raw = e->count % e->full;
}

static float simulated_position(struct encoder *e)
{
    float before = e->sim_position;

    e->sim_position = fmodf(before + e->sim_step, (float)e->full);
    int now = (int)e->sim_position;
    if (now != (int)before) {
        float whole = (float)now;
        if (__builtin_fabsf(whole - before) < __builtin_fabsf(e->sim_step * SIM_STEP_SHARE))
            whole += e->sim_step;
        e->sim_position = whole;
    }
    return e->sim_position >= 0.0f ? e->sim_position : (float)e->full + e->sim_position;
}

/* The angle's two bytes, high first, stand in the reply's bytes 2 and 3; their lowest bit is no part of it. */
int32_t encoder_read_count(struct encoder *e)
{
    uint8_t *reply = e->reply;
    union encoder_cmd out = encoder_cmds[ENCODER_CMD_ANGLE];
    uint16_t angle;

    if (e->simulated) {
        angle = (uint16_t)(uint32_t)simulated_position(e);
        reply[2] = (uint8_t)(angle >> 8);
        reply[3] = (uint8_t)angle;
    } else {
        e->bus->transfer(out.b, reply, sizeof out, SPI_TIMEOUT_MS);
        angle = (uint16_t)(reply[2] << 8 | reply[3]);
    }
    return angle >> 1;
}

int32_t encoder_step(struct encoder *e)
{
    e->read(e);
    e->angle(e);
    e->unwrap(e);
    return e->total - e->zero;
}

void encoder_zero(struct encoder *e)
{
    e->zero = 0;
    e->total = 0;
    e->zero = e->step(e);
}

uint8_t encoder_setup(struct encoder *e, const struct encoder_bus *bus, uint8_t *reply)
{
    __aeabi_memclr4(e, sizeof *e);
    e->init = encoder_init;
    e->unwrap = encoder_unwrap;
    e->step = encoder_step;
    e->read_count = encoder_read_count;
    e->read = encoder_read;
    e->angle = encoder_angle;
    e->cmd_31 = encoder_cmd_31;
    e->reg_write = encoder_reg_write;
    e->reg_read = encoder_reg_read;
    e->reply = reply;
    e->bus = bus;
    e->cmd_c0 = encoder_cmd_c0;
    e->bus->init();
    encoder_init(e);
    e->read(e);
    e->angle(e);
    e->angle(e);
    e->zero = e->step(e);
    return 1;
}
