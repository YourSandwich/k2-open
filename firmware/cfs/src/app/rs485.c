/* cfs0 app: the RS485 frame helpers: the CRC-8 and the slot-mask index of the dispatcher (cfs_feed.decode.md). */
#include "app.h"

uint8_t crc8(const uint8_t *data, uint32_t len)
{
    uint8_t crc = 0;

    for (uint32_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint32_t bit = 0; bit < 8; bit++)
            crc = crc & 0x80 ? (uint8_t)(crc << 1 ^ 7) : (uint8_t)(crc << 1);
    }
    return crc;
}

uint8_t slot_mask_index(uint32_t mask, uint8_t *index, uint8_t no_all)
{
    uint8_t value;

    switch (mask) {
    case 0:
        if (no_all)
            return 1;
        value = 4;
        break;
    case 1:
        value = 0;
        break;
    case 2:
        value = 1;
        break;
    case 4:
        value = 2;
        break;
    case 8:
        value = 3;
        break;
    default:
        return 1;
    }
    *index = value;
    g_slot_sel.fed = g_slot_sel.index;
    return 0;
}

uint8_t prints_to_uart(void)
{
    return g_slot_sel.to_uart;
}
