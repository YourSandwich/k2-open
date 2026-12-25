// CRC64 of Alibaba Cloud's OSS C++ SDK, sdk/src/utils/Crc64.h of version 1.9.0 (Apache-2.0), with GetFileCRC64 added.
#pragma once
#include <stdint.h>

#include <cstddef>
#include <string>

namespace AlibabaCloud
{
namespace OSS
{
class CRC64 {
public:
    static uint64_t CalcCRC(uint64_t crc, void *buf, size_t len);
    static uint64_t CombineCRC(uint64_t crc1, uint64_t crc2, uintmax_t len2);
    static uint64_t CalcCRC(uint64_t crc, void *buf, size_t len, bool little);
    static uint64_t GetFileCRC64(std::string path);
};
}  // namespace OSS
}  // namespace AlibabaCloud
