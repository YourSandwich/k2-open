/* The way of changing colours that a gcode file asks for, searched in its first and last 512 KiB. Only the C handle in
 * tnDataBridge.cpp uses it. GPLv3. */
#include "gcode_parser.hpp"

#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>

#include "logc.h"
#include "sscanf_c99.hpp"
#include "time_utils.hpp"

GCodeParser::GCodeParser()
{
}

GCodeParser::~GCodeParser()
{
}

bool GCodeParser::match(const std::string &text, int *method)
{
    std::regex pattern("\n; multicolor_method = ([0-9]+)");
    std::smatch found;
    if (std::regex_search(text, found, pattern) && found.size() > 1) {
        *method = std::stoi(found[1].str());
        return true;
    }
    return false;
}

void GCodeParser::searchLines(const std::string &text, void *out)
{
    GcodeParams *params = (GcodeParams *)out;
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        if (line.find("; multicolor_method = ") != std::string::npos) {
            if (SscanfC99(line.c_str(), "; multicolor_method = %d", &params->multicolorMethod) == 1) {
                logcImpl(1, "Control/CppModule/gcode_parser.cpp:38", "; multicolor_method = %d\n", params->multicolorMethod);
            }
        }
    }
}

void GCodeParser::searchPattern(const std::string &text, void *out)
{
    GcodeParams *params = (GcodeParams *)out;
    if (match(text, &params->multicolorMethod)) {
        logcImpl(1, "Control/CppModule/gcode_parser.cpp:51", "; multicolor_method = %d\n", params->multicolorMethod);
    }
}

int GCodeParser::ReadAndProcessFile(const std::string &path, size_t front, size_t back, Take take, void *out)
{
    std::ifstream file(path);
    if (!file.is_open()) {
        logcImpl(1, "Control/CppModule/gcode_parser.cpp:72", "ReadAndProcessFile Failed to open file: %s\n", path.c_str());
        return -1;
    }
    std::string text;
    text.reserve(front);
    file.seekg(0, std::ios::end);
    std::streampos size = file.tellg();
    logcImpl(1, "Control/CppModule/gcode_parser.cpp:81", "ReadAndProcessFile file_size=%lld", size);
    if (size < (long long)front) {
        front = size;
    }
    logcImpl(1, "Control/CppModule/gcode_parser.cpp:86", "ReadAndProcessFile=>front_size=%ld", front);
    if (front > 0) {
        file.seekg(0, std::ios::beg);
        char *data = new char[front];
        file.read(data, front);
        size_t count = file.gcount();
        text.append(data, count);
        delete[] data;
    }
    if (size < (long long)back) {
        back = size;
    }
    logcImpl(1, "Control/CppModule/gcode_parser.cpp:100", "ReadAndProcessFile=>back_size=%ld", back);
    if (back > 0) {
        if ((long long)(front + back) <= size) {
            file.seekg(-static_cast<std::streampos>(back), std::ios::end);
            logcImpl(1, "Control/CppModule/gcode_parser.cpp:105", "front_size+back_size<=file_size");
        } else {
            file.seekg(0, std::ios::cur);
            logcImpl(1, "Control/CppModule/gcode_parser.cpp:108", "front_size+back_size>file_size");
        }
        std::streampos position = file.tellg();
        logcImpl(1, "Control/CppModule/gcode_parser.cpp:111", "ReadAndProcessFile=>back_size current_position=%lld", position);
        back = size - position;
        logcImpl(1, "Control/CppModule/gcode_parser.cpp:113", "ReadAndProcessFile=>new back_size=%ld", back);
        char *data = new char[back];
        file.read(data, back);
        size_t count = file.gcount();
        text.append(data, count);
        delete[] data;
    }
    if (!text.empty()) {
        take(text, out);
    }
    file.close();
    return 0;
}

int GCodeParser::parse(const std::string &path, int mode)
{
    params.multicolorMethod = 0;
    params.multicolorMethod = 0;
    Take take;
    if (mode == 0) {
        take = std::bind(&GCodeParser::searchLines, this, std::placeholders::_1, std::placeholders::_2);
    } else {
        take = std::bind(&GCodeParser::searchPattern, this, std::placeholders::_1, std::placeholders::_2);
    }
    long long start = TimeTool::steadyMs();
    int error = ReadAndProcessFile(path, READ_SIZE, READ_SIZE, take, &params);
    long long end = TimeTool::steadyMs();
    logcImpl(1, "Control/CppModule/gcode_parser.cpp:150", "ReadAndProcessFile mode[%d], cost_time = %lld ms", mode, end - start);
    if (error != 0) {
        logcImpl(1, "Control/CppModule/gcode_parser.cpp:153", "Failed to extract and set G-code parameters from file: %s\n",
                 path.c_str());
        return error;
    }
    return 0;
}

int GCodeParser::method() const
{
    return params.multicolorMethod;
}

int GCodeParser::getMulticolorMethod() const
{
    return params.multicolorMethod;
}
