/* jsoncpp as text, as a file and as json-c: master-server 1.1.8.0's Base/jsoncpp/jsoncpp_utility.cpp. Names are ours
 * (stock is stripped). GPLv3. */
#ifndef JSONCPP_UTILITY_HPP
#define JSONCPP_UTILITY_HPP

#include <string>

#include <json/json.h>

struct json_object;

/* Holds nothing; its callers make one and use the static calls. */
class JsonCppUtility {
public:
    JsonCppUtility();                                                           /* 0x12ab1c */
    ~JsonCppUtility();                                                          /* 0x12ab40 */
    static bool writeJsonToString(const Json::Value &root, std::string &text);  /* 0x12a0f0: on one line */
    static bool readJsonFromString(const std::string &text, Json::Value &root); /* 0x12a378 */
    static bool readJsonFromFile(const std::string &path, Json::Value &root);   /* 0x12a4f4 */
    static bool writeJsonToFile(const Json::Value &root, const std::string &path, bool indent); /* 0x12a6c0 */
    static Json::Value fromJsonC(json_object *object);                          /* 0x12a988: uncalled */
    static json_object *toJsonC(const Json::Value &value);                      /* 0x12aa68: uncalled */
};

#endif
