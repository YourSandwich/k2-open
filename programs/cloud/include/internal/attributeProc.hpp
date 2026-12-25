// The values of the printer that go up to the cloud: each has a name, a last value and an interval, and is sent when it changed.
#pragma once
#include <json-c/json.h>
#include <stdint.h>
#include <time.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "crealityCloud.h"
#include "internal/JsonInter.hpp"

class attribute {
public:
    attribute(const std::string &name, int interval)
    {
        this->name = name;
        this->interval = interval;
    }
    virtual int getObj(json_object *object) = 0;
    virtual int setToObj(json_object *object, void *value) = 0;
    virtual int getTimeoutObj(json_object *object) = 0;

    std::string name;
    int64_t changeTime = 0;  // 0: sent
    int interval;            // 0: at once; 1 and 3: every sixth and third round; 2 and from 6 on: after so many seconds; 65535: never by itself
};

template <typename T>
class attrAll : public attribute {
public:
    attrAll(const std::string &name, const T &value, int interval) : attribute(name, interval) { this->value = value; }
    ~attrAll() {}

    int getObj(json_object *object) override
    {
        changeTime = 0;
        return JsonInter::add(object, name, value);
    }
    int setToObj(json_object *object, void *newValue) override
    {
        T &now = *(T *)newValue;
        if (value != now) {
            value = now;
            if (interval == 0) {
                if (!object)
                    return 2;
                return JsonInter::add(object, name, value);
            }
            if (interval != 65535 && changeTime == 0)
                changeTime = time(NULL);
        }
        return 1;
    }
    int getTimeoutObj(json_object *object) override
    {
        if (interval == 65535 || changeTime == 0)
            return -1;
        if ((uint64_t)(time(NULL) - changeTime) > (uint64_t)interval)
            return getObj(object);
        return -1;
    }

    T value;
};

class attributeProc {
public:
    attributeProc();
    ~attributeProc() {}
    void registorAttr(ATTR_TYPE type, const std::string &name, int value, int interval);
    void registorAttr(ATTR_TYPE type, const std::string &name, std::string value, int interval);
    void registorAttr(ATTR_TYPE type, const std::string &name, double value, int interval);
    void registorAttr(ATTR_TYPE type, const std::string &name, const JsonObject &value, int interval);
    void setAttr(ATTR_TYPE type, const std::string &name, void *value);
    void changInterval(const std::string &name, int interval);
    void addTogethor(const std::string &name, std::vector<std::string> &others);
    std::string detectAllAttr(ATTR_TYPE type);
    std::string detectTimeoutAttr(ATTR_TYPE type);

    std::map<std::string, std::shared_ptr<attribute>> states;
    std::map<std::string, std::shared_ptr<attribute>> telemetries;
    std::map<std::string, std::vector<std::string>> togethers;  // values that go up together with a changed one

    static std::shared_ptr<attributeProc> m_Instance;

private:
    std::shared_ptr<attribute> findAttr(ATTR_TYPE type, const std::string &name);
    void setTogethor(ATTR_TYPE type, const std::string &name, json_object *object);
    void sendAttr(ATTR_TYPE type, std::string text);
    static unsigned int getTick()
    {
        static unsigned int tick = 0;
        if (tick == 0xffffffff)
            tick = 0;
        return tick++;
    }
};
