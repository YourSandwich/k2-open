/* ai_engine of stock 1.1.8.0, 0x1ff00-0x21a58: base64 both ways, in the form of WEI Zhicheng's base64, which is in the public domain
   (docs/origins.md). All names were chosen here. GPLv3. */
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace util {
namespace base64 {

inline size_t encoded_size(size_t size)
{
    return (size + 2) / 3 * 4;
}

size_t decoded_size(const char* text, size_t size);
size_t decoded_size(const char* text);
size_t decoded_size(const std::string& text);

size_t encode(const void* data, size_t size, char* out, size_t room);
std::string encode(const void* data, size_t size);
std::string encode(const std::vector<unsigned char>& data);

size_t decode(const char* text, size_t size, void* out, size_t room);
size_t decode(const char* text, void* out, size_t room);
size_t decode(const std::string& text, std::vector<unsigned char>& out);

}
}
