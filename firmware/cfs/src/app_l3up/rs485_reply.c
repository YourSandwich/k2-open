/* cfs0 app: the rs485 reply frame: its crc over the length byte, sub, cmd and data, its build (head 0xf7, address,
 * length, 0, cmd, data, crc at +0x69) and a built frame's write to the device from a stack copy. */
#include "app_l3up.h"

#define FRAME_HEAD 0xf7
#define FRAME_HEAD_BYTES 5
#define FRAME_CRC_AT (REPLY_FRAME_SIZE - 1)
#define CRC_BUF_BYTES 264
#define WRITE_BUF_BYTES 112

uint8_t frame_crc(const uint8_t *frame)
{
    uint8_t buf[CRC_BUF_BYTES];

    buf[0] = frame[2];
    buf[1] = frame[3];
    buf[2] = frame[4];
    __aeabi_memcpy(&buf[3], &frame[FRAME_HEAD_BYTES], (size_t)(frame[2] - 3));
    return crc8(buf, frame[2]);
}

void reply_frame_build(uint8_t *frame, uint8_t addr, uint8_t cmd, const uint8_t *data, int len)
{
    frame[0] = FRAME_HEAD;
    frame[1] = addr;
    frame[2] = (uint8_t)(len + 3);
    frame[3] = 0;
    frame[4] = cmd;
    __aeabi_memcpy(&frame[FRAME_HEAD_BYTES], data, (size_t)len);
    frame[FRAME_CRC_AT] = frame_crc(frame);
}

void frame_write(void *dev, const uint8_t *frame)
{
    uint8_t buf[WRITE_BUF_BYTES];
    uint8_t n = (uint8_t)(frame[2] - 3);
    uint8_t size = (uint8_t)(frame[2] + 3);

    for (int i = 0; i < FRAME_HEAD_BYTES; i++)
        buf[i] = frame[i];
    __aeabi_memcpy(&buf[FRAME_HEAD_BYTES], &frame[FRAME_HEAD_BYTES], n);
    buf[FRAME_HEAD_BYTES + n] = frame[FRAME_CRC_AT];
    rt_device_write(dev, 0, buf, size);
}
