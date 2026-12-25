/* ai_engine of stock 1.1.8.0, 0x1ff00-0x21a58: base64 both ways, in the form of WEI Zhicheng's base64, which is in the public domain
   (docs/origins.md). All names were chosen here. GPLv3. */
#include "base64.h"

#include <cstring>

namespace util {
namespace base64 {

static const char letters[64] = {
    'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P',
    'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z', 'a', 'b', 'c', 'd', 'e', 'f',
    'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v',
    'w', 'x', 'y', 'z', '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '+', '/',
};

static const unsigned char values[128] = {
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
    255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 62, 255, 255, 255, 63,
    52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 255, 255, 255, 255, 255, 255,
    255, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14,
    15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 255, 255, 255, 255, 255,
    255, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
    41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 255, 255, 255, 255, 255,
};

size_t decoded_size(const char* text, size_t size)
{
    if (size == 0 || size % 4 != 0)
        return 0;
    size_t count = size / 4 * 3;
    if (text[size - 1] == '=')
        count--;
    if (text[size - 2] == '=')
        count--;
    return count;
}

size_t decoded_size(const char* text)
{
    return decoded_size(text, strlen(text));
}

size_t decoded_size(const std::string& text)
{
    return decoded_size(text.data(), text.length());
}

size_t encode(const void* data, size_t size, char* out, size_t room)
{
    if (room < encoded_size(size))
        return 0;
    int state = 0;
    unsigned char last = 0;
    size_t count = 0;
    const unsigned char* bytes = (const unsigned char*)data;
    for (size_t i = 0; i < size; i++) {
        unsigned char byte = bytes[i];
        switch (state) {
        case 0:
            state = 1;
            out[count++] = letters[(byte >> 2) & 0x3f];
            break;
        case 1:
            state = 2;
            out[count++] = letters[(last & 3) << 4 | (byte >> 4 & 0xf)];
            break;
        case 2:
            state = 0;
            out[count++] = letters[(last & 0xf) << 2 | (byte >> 6 & 3)];
            out[count++] = letters[byte & 0x3f];
            break;
        }
        last = byte;
    }
    switch (state) {
    case 1:
        out[count++] = letters[(last & 3) << 4];
        out[count++] = '=';
        out[count++] = '=';
        break;
    case 2:
        out[count++] = letters[(last & 0xf) << 2];
        out[count++] = '=';
        break;
    }
    return count;
}

std::string encode(const void* data, size_t size)
{
    std::string out;
    size_t count = encoded_size(size);
    out.reserve(count);
    unsigned char last = 0;
    unsigned char state = 0;
    const unsigned char* bytes = (const unsigned char*)data;
    for (size_t i = 0; i < size; i++) {
        unsigned char byte = bytes[i];
        switch (state) {
        case 0:
            state = 1;
            out.push_back(letters[(byte >> 2) & 0x3f]);
            break;
        case 1:
            state = 2;
            out.push_back(letters[(last & 3) << 4 | (byte >> 4 & 0xf)]);
            break;
        case 2:
            state = 0;
            out.push_back(letters[(last & 0xf) << 2 | (byte >> 6 & 3)]);
            out.push_back(letters[byte & 0x3f]);
            break;
        }
        last = byte;
    }
    switch (state) {
    case 1:
        out.push_back(letters[(last & 3) << 4]);
        out.push_back('=');
        out.push_back('=');
        break;
    case 2:
        out.push_back(letters[(last & 0xf) << 2]);
        out.push_back('=');
        break;
    }
    return out;
}

std::string encode(const std::vector<unsigned char>& data)
{
    return encode(data.data(), data.size());
}

size_t decode(const char* text, size_t size, void* out, size_t room)
{
    if (size % 4 != 0)
        return 0;
    if (room < decoded_size(text, size))
        return 0;
    size_t count = 0;
    unsigned char* bytes = (unsigned char*)out;
    for (size_t i = 0; i < size; i++) {
        unsigned char c = text[i];
        if (c == '=')
            break;
        unsigned char value = values[c];
        if (value == 0xff)
            return 0;
        switch (i & 3) {
        case 0:
            bytes[count] = value << 2;
            break;
        case 1:
            bytes[count++] |= value >> 4;
            bytes[count] = value << 4;
            break;
        case 2:
            bytes[count++] |= value >> 2;
            bytes[count] = value << 6;
            break;
        case 3:
            bytes[count++] |= value;
            break;
        }
    }
    return count;
}

size_t decode(const char* text, void* out, size_t room)
{
    return decode(text, strlen(text), out, room);
}

size_t decode(const std::string& text, std::vector<unsigned char>& out)
{
    size_t size = decoded_size(text);
    if (size == 0)
        return 0;
    out.reserve(out.size() + size);
    unsigned char byte = 0;
    unsigned char state = 0;
    for (unsigned char c : text) {
        if (c == '=')
            break;
        unsigned char value = values[c];
        if (value == 0xff)
            return 0;
        switch (state) {
        case 0:
            byte = value << 2;
            break;
        case 1:
            byte |= value >> 4;
            out.push_back(byte);
            byte = value << 4;
            break;
        case 2:
            byte |= value >> 2;
            out.push_back(byte);
            byte = value << 6;
            break;
        case 3:
            byte |= value;
            out.push_back(byte);
            break;
        }
        state++;
        state &= 3;
    }
    return size;
}

}
}
