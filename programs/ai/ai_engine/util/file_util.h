/* ai_engine of stock 1.1.8.0, 0x21a58-0x236b8: files and folders. All names were chosen here. GPLv3. */
#pragma once

#include <functional>
#include <string>

namespace util {
namespace file {

bool exists(const std::string& path);
bool read_text(const std::string& path, std::string& text);
// Calls take with each line of the file.
bool read_lines(const std::string& path, const std::function<void(const std::string&)>& take);
bool write_text(const std::string& path, const std::string& text, bool sync);
bool append_text(const std::string& path, const std::string& text, bool sync);
bool read_binary(const std::string& path, std::string& data);
bool write_binary(const std::string& path, const std::string& data, bool sync);
bool write(const char* path, const void* data, size_t size, bool sync);
bool append(const char* path, const void* data, size_t size, bool sync);
bool remove(const std::string& path, bool log);
bool create_symbolic_link(const std::string& target, const std::string& path, bool log);
bool create_hard_link(const std::string& target, const std::string& path, bool log);
bool is_directory(const std::string& path);
bool create_directories(const std::string& path, bool log);
bool remove_directory(const std::string& path, bool keep);
std::string file_name(const std::string& path);
std::string directory_name(const std::string& path);

}
}
