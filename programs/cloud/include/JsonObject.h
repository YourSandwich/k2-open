// The class JsonObject of Creality's cloud library, libcrealitycloud.so of 1.1.8.0. app-server's JsonInter.h uses this header without the rest.
#pragma once
#include <json-c/json.h>

#include <string>

// Owns one reference to a json-c object.
class JsonObject {
public:
    JsonObject() { object = json_object_new_object(); }
    explicit JsonObject(json_object *value)
    {
        object = NULL;
        if (value)
            object = json_object_get(value);
    }
    JsonObject(const JsonObject &other) { object = json_object_get(other.object); }
    ~JsonObject()
    {
        if (object)
            json_object_put(object);
    }
    JsonObject &operator=(const JsonObject &other)
    {
        if (this != &other) {
            if (object)
                json_object_put(object);
            object = json_object_get(other.object);
        }
        return *this;
    }
    bool operator!=(JsonObject &other)
    {
        std::string mine;
        if (object)
            mine = json_object_to_json_string(object);
        std::string others;
        if (other.object)
            others = json_object_to_json_string(other.object);
        return !(mine == others);
    }
    json_object *get() const { return object; }

    json_object *object;
};
