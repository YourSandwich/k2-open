/* mot_023 0x7b46: the frame CRC-8: polynomial 0x07, MSB first, initial value 0, no final xor. GPLv3. */
#include <stdint.h>

uint8_t crc8(const uint8_t *data, uint32_t len)
{
    uint8_t crc = 0;
    uint32_t i;
    uint8_t bit;

    for (i = 0; i < len; i++) {
        crc ^= data[i];
        for (bit = 0; bit < 8; bit++) {
            if (crc & 0x80) {
                crc = (crc << 1) ^ 0x07;
            } else {
                crc <<= 1;
            }
        }
    }
    return crc;
}
