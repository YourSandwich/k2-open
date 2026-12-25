/* ai_engine of stock 1.1.8.0, 0x236b8-0x255e0: cutting, joining and hex texts. The names of the two exceptions are stock's. GPLv3. */
#pragma once

#include <cstdint>
#include <exception>
#include <string>
#include <vector>

namespace util {
namespace string {

class NotAZaz09Exception : public std::exception {
    const char* what() const noexcept override { return "character not a-z A-Z 0-9"; }
};

class MoreThan2CharException : public std::exception {
    const char* what() const noexcept override { return "more than 2 characters"; }
};

size_t split(const std::string& text, const std::string& separator, std::vector<std::string>& parts);
size_t split_at_blanks(const std::string& text, std::vector<std::string>& parts);
std::string trim_left(const std::string& text);
std::string trim_right(const std::string& text);
std::string trim(const std::string& text);
std::string unquote(const std::string& text);
std::string to_hex(const uint8_t* data, uint16_t size, bool upper, const std::string& separator);
char hex_value(char c);
size_t from_hex(const std::string& text, void* out, uint16_t size);
void from_hex_with_separator(const std::string& text, std::vector<uint8_t>& out, const std::string& separator);
void from_hex_without_separator(const std::string& text, std::vector<uint8_t>& out);
size_t from_hex(const std::string& text, std::vector<uint8_t>& out, const std::string& separator);
void replace(std::string& text, const std::string& from, const std::string& to, size_t start, int count);

}
}
