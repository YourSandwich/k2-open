/* The json-c getters by std::string key of master-server 1.1.8.0's C++ parts, header-inline as stock's: each copy is
 * kept in its first user (0x12db84-0x12deb4 in powerLossPrepare.cpp). A missing key or another type gives the fallback.
 * Names are ours, stock is stripped. GPLv3. */
#ifndef JSONGET_HPP
#define JSONGET_HPP

#include <json-c/json.h>
#include <string>

inline int get_int(json_object *obj, const std::string &key, int fallback)
{
    if (obj == NULL)
        return fallback;
    json_object *value = json_object_object_get(obj, key.c_str());
    if (value && json_object_is_type(value, json_type_int))
        return json_object_get_int(value);
    return fallback;
}

inline std::string get_string(json_object *obj, const std::string &key)
{
    if (obj == NULL)
        return "";
    json_object *value = json_object_object_get(obj, key.c_str());
    if (value && json_object_is_type(value, json_type_string))
        return json_object_get_string(value);
    return "";
}

/* Nothing calls it. Stock has some such function here: its compiler met the comparison of two strings in this header, as
 * the place of that operator in the program shows (0x12e0d8, before what powerLossPrepare.cpp uses first). */
inline bool is_string(json_object *obj, const std::string &key, const std::string &value)
{
    return get_string(obj, key) == value;
}

inline json_object *get_object(json_object *obj, const std::string &key)
{
    if (obj == NULL)
        return NULL;
    json_object *value = json_object_object_get(obj, key.c_str());
    if (value && json_object_is_type(value, json_type_object))
        return value;
    return NULL;
}

inline json_object *get_array(json_object *obj, const std::string &key)
{
    if (obj == NULL)
        return NULL;
    json_object *value = json_object_object_get(obj, key.c_str());
    if (value && json_object_is_type(value, json_type_array))
        return value;
    return NULL;
}

inline double get_double(json_object *obj, std::string key, double value)
{
    if (obj == NULL)
        return value;
    json_object *item = json_object_object_get(obj, key.c_str());
    if (item != NULL && json_object_is_type(item, json_type_double))
        return json_object_get_double(item);
    return value;
}

inline std::string jsonToString(json_object *obj)
{
    if (obj != NULL && json_object_is_type(obj, json_type_string))
        return std::string(json_object_get_string(obj));
    return std::string("");
}

#endif
