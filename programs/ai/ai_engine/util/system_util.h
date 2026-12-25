/* ai_engine of stock 1.1.8.0, 0x255e0-0x2582c: runs shell commands. All names were chosen here. GPLv3. */
#pragma once

#include <string>

namespace util {
namespace system {

bool run(const std::string& command);
bool run(const std::string& command, int& code);
bool run(const std::string& command, std::string& output);
bool run(const std::string& command, std::string& output, int& code);

}
}
