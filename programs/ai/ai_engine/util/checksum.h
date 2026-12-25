/* ai_engine of stock 1.1.8.0, 0x27a8c-0x27c7c: two check sums. All names were chosen here. GPLv3. */
#pragma once

#include <cstddef>
#include <cstdint>

namespace util {

// The complement of the sum of all bytes, each carry added again.
uint8_t checksum8(const void* data, size_t size);
// The same over big endian 16 bit words, as in the head of an IP packet.
uint16_t checksum16(const void* data, size_t size);

}
