/* The json-c setters by std::string key of master-server 1.1.7.0's C++ parts, header-inline as stock's: each copy is
 * kept in its first user (0x12e128-0x12e328 in detect's key-builder unit, 0x17b2a8 in materialManager.cpp). Names are
 * ours, stock is stripped. GPLv3. */
#ifndef JSONSET_HPP
#define JSONSET_HPP

#include <json-c/json.h>
#include <stdint.h>
#include <string>

inline int set_int(json_object *obj, std::string key, int value)
{
    return json_object_object_add(obj, key.c_str(), json_object_new_int(value));
}

inline int set_int64(json_object *obj, std::string key, int64_t value)
{
    return json_object_object_add(obj, key.c_str(), json_object_new_int64(value));
}

inline int set_uint64(json_object *obj, std::string key, uint64_t value)
{
    return json_object_object_add(obj, key.c_str(), json_object_new_uint64(value));
}

inline int set_double(json_object *obj, std::string key, double value)
{
    return json_object_object_add(obj, key.c_str(), json_object_new_double(value));
}

inline int set_string(json_object *obj, std::string key, const char *value)
{
    if (value == NULL)
        return 1;
    return json_object_object_add(obj, key.c_str(), json_object_new_string(value));
}

inline int set_bool(json_object *obj, std::string key, bool value)
{
    return json_object_object_add(obj, key.c_str(), json_object_new_boolean(value));
}

inline int set_object(json_object *obj, std::string key, json_object *value)
{
    return json_object_object_add(obj, key.c_str(), value);
}

inline int jsonAddInt(json_object *obj, std::string key, unsigned int value)
{
    return json_object_object_add(obj, key.c_str(), json_object_new_int(value));
}

inline int set_string(json_object *obj, std::string key, std::string value)
{
    return json_object_object_add(obj, key.c_str(), json_object_new_string(value.c_str()));
}

#endif
