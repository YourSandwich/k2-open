/* The JSON helpers most files of stock 1.1.8.0's app-server share. The class and its functions have stock's names. GPLv3. */
#ifndef JSONINTER_H
#define JSONINTER_H

#include <json-c/json.h>

#include <string>

#include "JsonObject.h"

class JsonInter
{
public:
    static int add(json_object *obj, std::string key, int value)
    {
        return json_object_object_add(obj, key.c_str(), json_object_new_int(value));
    }
    static int add(json_object *obj, std::string key, std::string value)
    {
        return json_object_object_add(obj, key.c_str(), json_object_new_string(value.c_str()));
    }
    static int add(json_object *obj, std::string key, const char *value)
    {
        if (value == NULL) {
            return 1;
        }
        return json_object_object_add(obj, key.c_str(), json_object_new_string(value));
    }
    static int add(json_object *obj, std::string key, json_object *value) { return json_object_object_add(obj, key.c_str(), value); }
    static int add(json_object *obj, std::string key, bool value)
    {
        return json_object_object_add(obj, key.c_str(), json_object_new_boolean(value));
    }
    static int add(json_object *obj, std::string key, int64_t value)
    {
        return json_object_object_add(obj, key.c_str(), json_object_new_int64(value));
    }
    static int toint(json_object *value, int fallback)
    {
        if (value && json_object_is_type(value, json_type_int)) {
            return json_object_get_int(value);
        }
        return fallback;
    }
    static std::string tostring(json_object *value)
    {
        if (value && json_object_is_type(value, json_type_string)) {
            return json_object_get_string(value);
        }
        return "";
    }
    static double todouble(json_object *value, double fallback)
    {
        if (value && json_object_is_type(value, json_type_double)) {
            return json_object_get_double(value);
        }
        return fallback;
    }
    static int getint(json_object *obj, std::string key, int fallback)
    {
        if (obj == NULL) {
            return fallback;
        }
        json_object *value = json_object_object_get(obj, key.c_str());
        if (value && json_object_is_type(value, json_type_int)) {
            return json_object_get_int(value);
        }
        return fallback;
    }
    static int64_t getint64(json_object *obj, std::string key, int64_t fallback)
    {
        if (obj == NULL) {
            return fallback;
        }
        json_object *value = json_object_object_get(obj, key.c_str());
        if (value && json_object_is_type(value, json_type_int)) {
            return json_object_get_int64(value);
        }
        return fallback;
    }
    static std::string getstring(json_object *obj, std::string key)
    {
        if (obj == NULL) {
            return "";
        }
        json_object *value = json_object_object_get(obj, key.c_str());
        if (value && json_object_is_type(value, json_type_string)) {
            return json_object_get_string(value);
        }
        return "";
    }
    static bool getbool(json_object *obj, std::string key, bool fallback)
    {
        if (obj == NULL) {
            return fallback;
        }
        json_object *value = json_object_object_get(obj, key.c_str());
        if (value && json_object_is_type(value, json_type_boolean)) {
            return json_object_get_boolean(value);
        }
        return fallback;
    }
    static double getdouble(json_object *obj, std::string key, double fallback)
    {
        if (obj == NULL) {
            return fallback;
        }
        json_object *value = json_object_object_get(obj, key.c_str());
        if (value && json_object_is_type(value, json_type_double)) {
            return json_object_get_double(value);
        }
        return fallback;
    }
    static json_object *getobject(json_object *obj, std::string key)
    {
        if (obj == NULL) {
            return NULL;
        }
        json_object *value = json_object_object_get(obj, key.c_str());
        if (value && json_object_is_type(value, json_type_object)) {
            return value;
        }
        return NULL;
    }
    static json_object *getarray(json_object *obj, std::string key)
    {
        if (obj == NULL) {
            return NULL;
        }
        json_object *value = json_object_object_get(obj, key.c_str());
        if (value && json_object_is_type(value, json_type_array)) {
            return value;
        }
        return NULL;
    }
};

#endif
