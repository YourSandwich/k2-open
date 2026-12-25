/* jsoncpp as text, as a file and as json-c, for the C++ parts. Runs in its caller's thread and keeps nothing. Names are
 * ours where no log text gives them. GPLv3. */
#include "jsoncpp_utility.hpp"

#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>

#include <json-c/json.h>

#include "logc.h"

bool JsonCppUtility::writeJsonToString(const Json::Value &root, std::string &text)
{
    std::ostringstream stream;
    Json::StreamWriterBuilder builder;
    builder["commentStyle"] = "None";
    builder["indentation"] = "";
    std::unique_ptr<Json::StreamWriter> writer(builder.newStreamWriter());
    __attribute__((unused)) int result = writer->write(root, &stream);
    text.clear();
    text = stream.str();
    return true;
}

bool JsonCppUtility::readJsonFromString(const std::string &text, Json::Value &root)
{
    root.isNull();
    std::istringstream stream(text);
    Json::CharReaderBuilder builder;
    builder["collectComments"] = false;
    std::string errors;
    bool good = Json::parseFromStream(builder, stream, &root, &errors);
    return good;
}

bool JsonCppUtility::readJsonFromFile(const std::string &path, Json::Value &root)
{
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        logcImpl(3, "Base/jsoncpp/jsoncpp_utility.cpp:46", "Error opening file %s\n", path.c_str());
        return false;
    }
    Json::CharReaderBuilder builder;
    builder["collectComments"] = false;
    std::string errors;
    bool good = Json::parseFromStream(builder, file, &root, &errors);
    file.close();
    return good;
}

bool JsonCppUtility::writeJsonToFile(const Json::Value &root, const std::string &path, bool indent)
{
    std::ofstream file(path, std::ios::binary);
    if (!file.is_open()) {
        logcImpl(3, "Base/jsoncpp/jsoncpp_utility.cpp:62", "Error opening file %s for writing\n", path.c_str());
        return false;
    }
    Json::StreamWriterBuilder builder;
    builder["commentStyle"] = "None";
    builder["indentation"] = indent ? "    " : "";
    std::unique_ptr<Json::StreamWriter> writer(builder.newStreamWriter());
    writer->write(root, &file);
    file.close();
    return true;
}

/* Stock takes jsoncpp's old reader and writer for these two. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
Json::Value JsonCppUtility::fromJsonC(json_object *object)
{
    const char *text = json_object_to_json_string(object);
    Json::Reader reader;
    Json::Value value;
    reader.parse(text, value);
    return value;
}

json_object *JsonCppUtility::toJsonC(const Json::Value &value)
{
    Json::StyledWriter writer;
    std::string text = writer.write(value);
    json_object *object = json_tokener_parse(text.c_str());
    if (object == NULL)
        return NULL;
    return object;
}

#pragma GCC diagnostic pop

JsonCppUtility::JsonCppUtility()
{
}

JsonCppUtility::~JsonCppUtility()
{
}
