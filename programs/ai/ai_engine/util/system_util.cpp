/* ai_engine of stock 1.1.8.0, 0x255e0-0x2582c: runs shell commands. All names were chosen here. GPLv3. */
#include "system_util.h"

#include <cstdio>
#include <cstdlib>

namespace util {
namespace system {

bool run(const std::string& command)
{
    int code = 0;
    return run(command, code);
}

bool run(const std::string& command, int& code)
{
    code = ::system(command.c_str());
    if (code != 0) {
        printf("system(\"%s\") = %d", command.c_str(), code);
        return false;
    }
    return true;
}

bool run(const std::string& command, std::string& output)
{
    int code = 0;
    return run(command, output, code);
}

bool run(const std::string& command, std::string& output, int& code)
{
    FILE* pipe = popen(command.c_str(), "r");
    if (pipe == nullptr) {
        printf("popen(\"%s\") fail\n", command.c_str());
        return false;
    }
    while (true) {
        char part[1025];
        size_t size = fread(part, 1, 1024, pipe);
        if (size == 0) {
            code = pclose(pipe);
            break;
        }
        part[size] = '\0';
        output += part;
    }
    if (code != 0) {
        printf("pclose ret:%d\n", code);
        return false;
    }
    return true;
}

}
}
