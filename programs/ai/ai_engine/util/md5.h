/* ai_engine of stock 1.1.8.0, 0x25f28-0x27a8c: the MD5 of RFC 1321. GPLv3. */
#pragma once

#include <cstddef>
#include <cstdint>

namespace util {

class Md5 {
public:
    Md5();
    void update(const void* data, size_t size);
    void finish(uint8_t* digest);

private:
    uint32_t count_[2];
    uint32_t state_[4];
    uint8_t buffer_[64];
    bool finished_;
};

}
