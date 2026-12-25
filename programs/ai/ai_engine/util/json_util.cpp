/* ai_engine of stock 1.1.8.0, 0x27c7c-0x49978: reads values out of json. All names were chosen here. GPLv3. */
#include "json_util.h"

#include <cctype>
#include <fstream>

#include <nlohmann/json.hpp>

namespace util {
namespace json {

bool get(const nlohmann::json& value, bool& out)
{
    if (!value.is_boolean())
        return false;
    out = value.get<bool>();
    return true;
}

bool get(const nlohmann::json& value, unsigned int& out)
{
    if (!value.is_number_unsigned())
        return false;
    out = value.get<unsigned int>();
    return true;
}

bool get(const nlohmann::json& value, double& out)
{
    if (!value.is_number())
        return false;
    out = value.get<double>();
    return true;
}

bool get(const nlohmann::json& value, std::string& out)
{
    if (!value.is_string())
        return false;
    out = value.get<std::string>();
    return true;
}

bool get(const nlohmann::json& value, int& out)
{
    if (!value.is_number_integer())
        return false;
    out = value.get<int>();
    return true;
}

bool get(const nlohmann::json& object, const std::string& key, bool& out)
{
    if (!object.contains(key))
        return false;
    return get(object.at(key), out);
}

bool get(const nlohmann::json& object, const std::string& key, unsigned int& out)
{
    if (!object.contains(key))
        return false;
    return get(object.at(key), out);
}

bool get(const nlohmann::json& object, const std::string& key, int& out)
{
    if (!object.contains(key))
        return false;
    return get(object.at(key), out);
}

bool get(const nlohmann::json& object, const std::string& key, double& out)
{
    if (!object.contains(key))
        return false;
    return get(object.at(key), out);
}

bool get(const nlohmann::json& object, const std::string& key, std::string& out)
{
    if (!object.contains(key))
        return false;
    return get(object.at(key), out);
}

bool is_object(const nlohmann::json& object, const std::string& key)
{
    if (!object.contains(key))
        return false;
    const nlohmann::json& value = object.at(key);
    return value.is_object();
}

bool is_array(const nlohmann::json& object, const std::string& key)
{
    if (!object.contains(key))
        return false;
    const nlohmann::json& value = object.at(key);
    return value.is_array();
}

bool is_boolean(const nlohmann::json& object, const std::string& key)
{
    if (!object.contains(key))
        return false;
    const nlohmann::json& value = object.at(key);
    return value.is_boolean();
}

bool is_number(const nlohmann::json& object, const std::string& key)
{
    if (!object.contains(key))
        return false;
    const nlohmann::json& value = object.at(key);
    return value.is_number();
}

bool is_float(const nlohmann::json& object, const std::string& key)
{
    if (!object.contains(key))
        return false;
    const nlohmann::json& value = object.at(key);
    return value.is_number_float();
}

bool is_integer(const nlohmann::json& object, const std::string& key)
{
    if (!object.contains(key))
        return false;
    const nlohmann::json& value = object.at(key);
    return value.is_number_integer();
}

bool is_unsigned(const nlohmann::json& object, const std::string& key)
{
    if (!object.contains(key))
        return false;
    const nlohmann::json& value = object.at(key);
    return value.is_number_unsigned();
}

bool is_string(const nlohmann::json& object, const std::string& key)
{
    if (!object.contains(key))
        return false;
    const nlohmann::json& value = object.at(key);
    return value.is_string();
}

nlohmann::json parse_file(const std::string& path)
{
    nlohmann::json value;
    std::ifstream file(path);
    if (file.is_open())
        try {
            file >> value;
        } catch (const std::exception& error) {
            throw ParseJsonFileError(path, error.what());
        }
    else
        throw OpenFileError(path);
    return value;
}

int whole_length(const char* text, size_t size)
{
    bool started = false;
    int braces = 0;
    int brackets = 0;
    bool quoted = false;
    for (size_t i = 0; i < size; i++) {
        char c = text[i];
        if (!started && isgraph(c))
            started = true;
        if (c == '"') {
            if (quoted) {
                quoted = false;
                for (size_t before = i - 1; before > 0 && text[before] == '\\'; before--)
                    quoted = !quoted;
            } else {
                quoted = true;
            }
        } else {
            if (quoted)
                continue;
            switch (c) {
            case '[':
                brackets++;
                break;
            case ']':
                brackets--;
                break;
            case '{':
                braces++;
                break;
            case '}':
                braces--;
                break;
            }
        }
        if (braces == 0 && brackets == 0 && !quoted && started)
            return i + 1;
        if (braces < 0 || brackets < 0)
            return -1;
    }
    return 0;
}

}
}
