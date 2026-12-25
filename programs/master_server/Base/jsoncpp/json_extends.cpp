/* One whole number out of a jsoncpp object, INT_MAX where there is none; nothing in stock calls it. Names are ours,
 * stock names neither the function nor the file. GPLv3. */
#include "json_extends.h"

#include <climits>
#include <iostream>

int JsonGetInt(const Json::Value &object, const std::string &key)
{
    int number = INT_MAX;
    bool good = GetJsonNumber(object, key, number);
    if (good)
        return number;
    return INT_MAX;
}
