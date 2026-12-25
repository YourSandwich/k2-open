/* Short ways into json-c objects. web-server 1.1.8.0 has them inline, from 0x225dc. Names are ours. GPLv3. */
#ifndef JSONUTIL_HPP
#define JSONUTIL_HPP

#include <json-c/json.h>

#include <string>

/* A json-c object with its count kept. */
class JsonObject {
public:
    JsonObject()
    {
        m_object = json_object_new_object();
    }

    JsonObject(json_object *object)
    {
        m_object = NULL;
        if (object) {
            m_object = json_object_get(object);
        }
    }

    JsonObject &operator=(const JsonObject &other)
    {
        if (this == &other) {
            return *this;
        }
        if (m_object) {
            json_object_put(m_object);
        }
        m_object = json_object_get(other.m_object);
        return *this;
    }

    ~JsonObject()
    {
        if (m_object) {
            json_object_put(m_object);
        }
    }

    json_object *get() const
    {
        return m_object;
    }

    bool operator!=(const JsonObject &other) const
    {
        std::string mine;
        if (m_object) {
            mine = json_object_to_json_string(m_object);
        }
        std::string theirs;
        if (other.get()) {
            theirs = json_object_to_json_string(other.get());
        }
        if (mine == theirs) {
            return false;
        }
        return true;
    }

private:
    json_object *m_object;
};

/* A parsed text or file, freed at the end of its block. */
class JsonText {
public:
    JsonText(const std::string &text, bool isFile = false)
    {
        if (isFile) {
            m_json = json_object_from_file(text.c_str());
        } else {
            m_json = json_tokener_parse(text.c_str());
        }
    }

    ~JsonText()
    {
        if (m_json) {
            json_object_put(m_json);
        }
    }

    json_object *get() const
    {
        return m_json;
    }

private:
    json_object *m_json;
};

inline int addJson(json_object *object, std::string name, int value)
{
    return json_object_object_add(object, name.c_str(), json_object_new_int(value));
}

inline int addJson(json_object *object, std::string name, std::string value)
{
    return json_object_object_add(object, name.c_str(), json_object_new_string(value.c_str()));
}

inline int addJson(json_object *object, std::string name, const JsonObject &value)
{
    return json_object_object_add(object, name.c_str(), json_object_get(value.get()));
}

inline int addJson(json_object *object, std::string name, double value)
{
    return json_object_object_add(object, name.c_str(), json_object_new_double(value));
}

inline int addJson(json_object *object, std::string name, json_object *value)
{
    return json_object_object_add(object, name.c_str(), value);
}

inline int add_string(json_object *obj, const std::string &key, const char *value)
{
    if (value == NULL)
        return 1;
    return json_object_object_add(obj, key.c_str(), json_object_new_string(value));
}

inline int get_int(json_object *obj, int fallback)
{
    if (obj && json_object_is_type(obj, json_type_int)) {
        return json_object_get_int(obj);
    }
    return fallback;
}

inline std::string get_string(json_object *obj)
{
    if (obj && json_object_is_type(obj, json_type_string)) {
        return json_object_get_string(obj);
    }
    return "";
}

inline int get_int(json_object *obj, const std::string &key, int fallback)
{
    if (obj == NULL)
        return fallback;
    json_object *value = json_object_object_get(obj, key.c_str());
    if (value && json_object_is_type(value, json_type_int))
        return json_object_get_int(value);
    return fallback;
}

inline double get_double(json_object *obj, const std::string &key, double fallback)
{
    if (obj == NULL)
        return fallback;
    json_object *value = json_object_object_get(obj, key.c_str());
    if (value && json_object_is_type(value, json_type_double))
        return json_object_get_double(value);
    return fallback;
}

inline bool get_bool(json_object *obj, const std::string &key, bool fallback)
{
    if (obj == NULL)
        return fallback;
    json_object *value = json_object_object_get(obj, key.c_str());
    if (value && json_object_is_type(value, json_type_boolean))
        return json_object_get_boolean(value);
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

#endif
