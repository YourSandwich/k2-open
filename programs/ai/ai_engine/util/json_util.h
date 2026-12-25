/* ai_engine of stock 1.1.8.0, 0x27c7c-0x49978: reads values out of json. The names of the two exceptions are stock's. GPLv3. */
#pragma once

#include <stdexcept>
#include <string>

#include <nlohmann/json_fwd.hpp>

namespace util {
namespace json {

class OpenFileError : public std::runtime_error {
public:
    explicit OpenFileError(const std::string& path)
        : std::runtime_error("open file " + path + " fail")
    {
    }
};

class ParseJsonFileError : public std::runtime_error {
public:
    ParseJsonFileError(const std::string& path, const std::string& detail)
        : std::runtime_error("parse json file " + path + " fail, detail:" + detail)
    {
    }
};

bool get(const nlohmann::json& value, bool& out);
bool get(const nlohmann::json& value, unsigned int& out);
bool get(const nlohmann::json& value, double& out);
bool get(const nlohmann::json& value, std::string& out);
bool get(const nlohmann::json& value, int& out);

bool get(const nlohmann::json& object, const std::string& key, bool& out);
bool get(const nlohmann::json& object, const std::string& key, unsigned int& out);
bool get(const nlohmann::json& object, const std::string& key, int& out);
bool get(const nlohmann::json& object, const std::string& key, double& out);
bool get(const nlohmann::json& object, const std::string& key, std::string& out);

bool is_object(const nlohmann::json& object, const std::string& key);
bool is_array(const nlohmann::json& object, const std::string& key);
bool is_boolean(const nlohmann::json& object, const std::string& key);
bool is_number(const nlohmann::json& object, const std::string& key);
bool is_float(const nlohmann::json& object, const std::string& key);
bool is_integer(const nlohmann::json& object, const std::string& key);
bool is_unsigned(const nlohmann::json& object, const std::string& key);
bool is_string(const nlohmann::json& object, const std::string& key);

nlohmann::json parse_file(const std::string& path);
// The length of the first whole object or array in a text; 0 when its end is missing, -1 when the brackets do not fit.
int whole_length(const char* text, size_t size);

}
}
