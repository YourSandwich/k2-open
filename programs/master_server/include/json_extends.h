/* Read a value out of a jsoncpp object whatever type it was written with: master-server's Base/jsoncpp/json_extends.h.
 * Names are ours (stock is stripped), the file's own is stock's. GPLv3. */
#ifndef JSON_EXTENDS_H
#define JSON_EXTENDS_H

#include <cstdlib>
#include <string>

#include <json/json.h>

#include "logc.h"

template <typename T> bool GetJsonNumber(Json::Value object, std::string key, T &number)
{
    if (object.empty() || object.isNull() || !object.isMember(key)) {
        logcImpl(0, "Base/jsoncpp/json_extends.h:16", "json empty or have no member %s", key.c_str());
        return false;
    }
    if (object[key].isString()) {
        number = atoi(object[key].asString().c_str());
    } else if (object[key].isInt()) {
        number = object[key].asInt();
    } else if (object[key].asInt64()) {
        number = object[key].asInt64();
    } else if (object[key].asUInt()) {
        number = object[key].asUInt();
    } else if (object[key].asUInt64()) {
        number = object[key].asUInt64();
    } else {
        logcImpl(0, "Base/jsoncpp/json_extends.h:43", "json value can not be converted");
        return false;
    }
    return true;
}

#endif
