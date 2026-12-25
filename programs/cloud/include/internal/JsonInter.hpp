// Reads and writes members of json-c objects; a member that is missing or of another type gives the default.
#pragma once
#include <json-c/json.h>
#include <stdint.h>

#include <string>

#include "JsonObject.h"

class JsonInter {
public:
    explicit JsonInter(json_object *object) : object(object) {}
    ~JsonInter()
    {
        if (object)
            json_object_put(object);
    }

    static std::string getstring(json_object *object, std::string key)
    {
        if (!object)
            return "";
        json_object *member = json_object_object_get(object, key.c_str());
        if (!member || !json_object_is_type(member, json_type_string))
            return "";
        return json_object_get_string(member);
    }
    static json_object *getobject(json_object *object, std::string key)
    {
        if (object) {
            json_object *member = json_object_object_get(object, key.c_str());
            if (member && json_object_is_type(member, json_type_object))
                return member;
        }
        return NULL;
    }
    static int getint(json_object *object, std::string key, int fallback)
    {
        if (!object)
            return fallback;
        json_object *member = json_object_object_get(object, key.c_str());
        if (!member || !json_object_is_type(member, json_type_int))
            return fallback;
        return json_object_get_int(member);
    }
    static json_object *getarray(json_object *object, std::string key)
    {
        if (object) {
            json_object *member = json_object_object_get(object, key.c_str());
            if (member && json_object_is_type(member, json_type_array))
                return member;
        }
        return NULL;
    }
    static uint64_t getuint64(json_object *object, std::string key, uint64_t fallback)
    {
        if (!object)
            return fallback;
        json_object *member = json_object_object_get(object, key.c_str());
        if (!member || !json_object_is_type(member, json_type_int))
            return fallback;
        return json_object_get_uint64(member);
    }
    static int add(json_object *object, std::string key, std::string value)
    {
        return json_object_object_add(object, key.c_str(), json_object_new_string(value.c_str()));
    }
    static int add(json_object *object, std::string key, int value)
    {
        return json_object_object_add(object, key.c_str(), json_object_new_int(value));
    }
    static int add(json_object *object, std::string key, uint64_t value)
    {
        return json_object_object_add(object, key.c_str(), json_object_new_uint64(value));
    }
    static int add(json_object *object, std::string key, double value)
    {
        return json_object_object_add(object, key.c_str(), json_object_new_double(value));
    }
    static int add(json_object *object, std::string key, const JsonObject &value)
    {
        return json_object_object_add(object, key.c_str(), json_object_get(value.get()));
    }
    static int add(json_object *object, std::string key, json_object *value)
    {
        return json_object_object_add(object, key.c_str(), value);
    }
    static bool getbool(json_object *object, std::string key)
    {
        if (!object)
            return false;
        json_object *member = json_object_object_get(object, key.c_str());
        if (!member || !json_object_is_type(member, json_type_boolean))
            return false;
        return json_object_get_boolean(member);
    }

    json_object *object;
};
