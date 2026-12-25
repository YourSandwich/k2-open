/* CFS Pro main board: the buses' checksum and the clock in ms, 0x080155f0-0x08015623 of cfs6_236. GPLv3. */
#include "bus.h"

/* CRC-8, polynomial 0x07. */
uint8_t crc8(const uint8_t *data, uint32_t length)
{
    uint8_t crc = 0;

    for (uint32_t n = 0; n < length; n++) {
        crc ^= data[n];
        for (uint16_t i = 0; i < 8; i++) {
            if (crc & 0x80)
                crc = (crc << 1) ^ 0x07;
            else
                crc <<= 1;
        }
    }
    return crc;
}

rt_tick_t rt_tick_get_millisecond(void)
{
    return rt_tick_get();
}
