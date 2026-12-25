/* cfs0 app: the rs485 frames' crc side: a received frame's check, and the reply frame's send that the command
 * replies in rs485.c end with. */
#include "app_l3up.h"

#define FRAME_HEAD 0xf7
#define FRAME_HEAD_BYTES 5

int frame_crc_ok(const uint8_t *frame)
{
    uint8_t len = frame[1];
    uint8_t *buf = malloc(len);
    int ok;

    buf[0] = frame[1];
    buf[1] = frame[2];
    buf[2] = frame[3];
    for (int i = 0; i < len - 3; i++)
        buf[3 + i] = frame[4 + i];
    ok = crc8(buf, len) == frame[RX_FRAME_CRC];
    free(buf);
    return ok;
}

void reply_frame_send(uint8_t cmd, uint8_t sub, const uint8_t *data, int len)
{
    uint8_t *frame;

    if (g_cmd_flags.reply_off) {
        g_cmd_flags.reply_off = 0;
        return;
    }
    frame = malloc((uint32_t)(len + FRAME_HEAD_BYTES + 1));
    frame[0] = FRAME_HEAD;
    frame[1] = *g_rs485_addr;
    frame[2] = (uint8_t)(len + 3);
    frame[3] = sub;
    frame[4] = cmd;
    for (int i = 0; i < len; i++)
        frame[FRAME_HEAD_BYTES + i] = data[i];
    frame[FRAME_HEAD_BYTES + len] = crc8(&frame[2], (uint32_t)(len + 3));
    rt_device_write(g_rs485_device, 0, frame, (uint32_t)(len + FRAME_HEAD_BYTES + 1));
    free(frame);
}
