/* ai_engine of stock 1.1.8.0, 0x27a8c-0x27c7c: two check sums. Nothing in the program calls them. All names were chosen here. GPLv3. */
#include "checksum.h"

namespace util {

uint8_t checksum8(const void* data, size_t size)
{
    const uint8_t* bytes = (const uint8_t*)data;
    uint16_t sum = 0;
    for (size_t i = 0; i < size; i++) {
        sum += bytes[i];
        while (sum & 0xff00)
            sum = (sum & 0xff) + (sum >> 8);
    }
    return ~sum;
}

uint16_t checksum16(const void* data, size_t size)
{
    uint32_t sum = 0;
    if (size != 0) {
        const uint8_t* bytes = (const uint8_t*)data;
        while (size > 1) {
            sum += bytes[0] << 8 | bytes[1];
            while (sum & 0xffff0000)
                sum = (sum >> 16) + (sum & 0xffff);
            bytes += 2;
            size -= 2;
        }
        if (size != 0) {
            sum += bytes[0] << 8;
            while (sum & 0xffff0000)
                sum = (sum >> 16) + (sum & 0xffff);
        }
    }
    uint16_t result = sum;
    return ~result;
}

}
