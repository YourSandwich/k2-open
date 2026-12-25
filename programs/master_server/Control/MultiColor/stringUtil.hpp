/* String helpers the cfs C++ parts share, header-inline (stock keeps one copy each in its first user by link order:
 * stringToInt 0x1988fc in box.cpp's object, split 0x189074 in rfidMaterial.cpp's). Names are ours. GPLv3. */
#ifndef STRINGUTIL_HPP
#define STRINGUTIL_HPP

#include <exception>
#include <string>
#include <vector>

inline int stringToInt(const std::string &str, int value)
{
    try {
        return std::stoi(str, 0, 10);
    } catch (const std::exception &e) {
        return value;
    }
}

inline std::vector<std::string> split(std::string str, std::string delim, bool skipEmpty)
{
    int start = 0;
    std::vector<std::string> result;
    if (str.size() == 0)
        return result;
    size_t pos;
    while (true) {
        pos = str.find(delim, start);
        if (pos == std::string::npos) {
            std::string last = str.substr(start);
            if (!skipEmpty || last.size() != 0)
                result.push_back(last);
            return result;
        }
        std::string item = str.substr(start, pos - start);
        if (!skipEmpty || item.size() != 0)
            result.push_back(item);
        start = delim.size() + pos;
    }
}

#endif
