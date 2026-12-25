/* ai_engine of stock 1.1.8.0, 0x236b8-0x255e0: cutting, joining and hex texts. All names were chosen here. GPLv3. */
#include "string_util.h"

#include <iomanip>
#include <sstream>

namespace util {
namespace string {

size_t split(const std::string& text, const std::string& separator, std::vector<std::string>& parts)
{
    size_t start = 0;
    size_t end = 0;
    parts.clear();
    while (true) {
        end = text.find(separator, start);
        const std::string& part = text.substr(start, end - start);
        parts.push_back(part);
        if (end == std::string::npos)
            break;
        start = end + separator.size();
    }
    return parts.size();
}

size_t split_at_blanks(const std::string& text, std::vector<std::string>& parts)
{
    size_t start = 0;
    size_t end = 0;
    parts.clear();
    while (true) {
        start = text.find_first_not_of(" \t", end);
        if (start == std::string::npos)
            break;
        end = text.find_first_of(" \t", start);
        const std::string& part = text.substr(start, end - start);
        parts.push_back(part);
        if (end == std::string::npos)
            break;
    }
    return parts.size();
}

std::string trim_left(const std::string& text)
{
    size_t start = text.find_first_not_of(' ');
    if (start == std::string::npos)
        return std::string();
    return text.substr(start);
}

std::string trim_right(const std::string& text)
{
    size_t end = text.find_last_not_of(' ', text.size() - 1);
    if (end == std::string::npos)
        return std::string();
    return text.substr(0, end + 1);
}

std::string trim(const std::string& text)
{
    size_t start = text.find_first_not_of(' ');
    if (start == std::string::npos)
        return std::string();
    size_t end = text.find_last_not_of(' ');
    if (end == std::string::npos)
        return std::string();
    return text.substr(start, end - start + 1);
}

std::string unquote(const std::string& text)
{
    char first = text.front();
    char last = text.back();
    if (first == last && (first == '\'' || first == '"'))
        return text.substr(1, text.length() - 2);
    return text;
}

std::string to_hex(const uint8_t* data, uint16_t size, bool upper, const std::string& separator)
{
    if (data == nullptr || size == 0)
        return std::string();
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    if (upper)
        out << std::uppercase;
    const uint8_t* bytes = data;
    for (uint16_t i = 0; i < size; i++) {
        out << std::setw(2) << (int)bytes[i];
        if (i < size - 1)
            out << separator;
    }
    return out.str();
}

char hex_value(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    throw NotAZaz09Exception();
}

size_t from_hex(const std::string& text, void* out, uint16_t size)
{
    if (out == nullptr || size == 0)
        return 0;
    uint8_t* bytes = (uint8_t*)out;
    size_t count = 0;
    for (size_t i = 0; i < size && i * 2 + 1 < text.size(); i++) {
        char high = text[i * 2];
        char low = text[i * 2 + 1];
        bytes[i] = hex_value(high) << 4 | (hex_value(low) & 0xf);
        count++;
    }
    return count;
}

void from_hex_with_separator(const std::string& text, std::vector<uint8_t>& out, const std::string& separator)
{
    size_t start = text.find_first_not_of(separator);
    while (start != std::string::npos) {
        size_t end = text.find_first_of(separator, start);
        if (end == std::string::npos)
            end = text.size();
        size_t size = end - start;
        uint8_t byte = 0;
        if (size == 1) {
            byte = hex_value(text.at(start));
        } else if (size == 2) {
            byte = hex_value(text.at(start)) << 4;
            byte |= hex_value(text.at(start + 1));
        } else {
            throw MoreThan2CharException();
        }
        out.push_back(byte);
        start = text.find_first_not_of(separator, end);
    }
}

void from_hex_without_separator(const std::string& text, std::vector<uint8_t>& out)
{
    size_t start = text.find_first_not_of(" \t");
    size_t end = text.find_last_not_of(" \t") + 1;
    for (size_t i = 0; i * 2 < end - start; i++) {
        char high = text.at(i * 2 + start);
        char low = text.at(i * 2 + start + 1);
        uint8_t byte = hex_value(high) << 4 | (hex_value(low) & 0xf);
        out.push_back(byte);
    }
}

size_t from_hex(const std::string& text, std::vector<uint8_t>& out, const std::string& separator)
{
    out.clear();
    if (separator.empty())
        from_hex_without_separator(text, out);
    else
        from_hex_with_separator(text, out, separator);
    return out.size();
}

void replace(std::string& text, const std::string& from, const std::string& to, size_t start, int count)
{
    if (count == 0)
        count = -1;
    size_t place = start;
    size_t from_size = from.size();
    size_t to_size = to.size();
    while (count != 0 && (place = text.find(from, place)) != std::string::npos) {
        text.replace(place, from_size, to);
        place += to_size;
        count--;
    }
}

}
}
