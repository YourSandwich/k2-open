// src/cloudManager/attributeProc.cpp of stock libcrealitycloud.so 1.1.8.0, 0x2223c-0x24358. The file's name is a guess.
#include "internal/attributeProc.hpp"

#include <iostream>

#include "internal/cloudMqttServer.hpp"

std::shared_ptr<attributeProc> attributeProc::m_Instance(new attributeProc);

attributeProc::attributeProc()
{
}

void attributeProc::addTogethor(const std::string &name, std::vector<std::string> &others)
{
    togethers[name] = others;
}

void attributeProc::registorAttr(ATTR_TYPE type, const std::string &name, int value, int interval)
{
    if (type == ATTR_STATE)
        states[name] = std::shared_ptr<attribute>(new attrAll<int>(name, value, interval));
    else
        telemetries[name] = std::shared_ptr<attribute>(new attrAll<int>(name, value, interval));
}

void attributeProc::registorAttr(ATTR_TYPE type, const std::string &name, std::string value, int interval)
{
    if (type == ATTR_STATE)
        states[name] = std::shared_ptr<attribute>(new attrAll<std::string>(name, value, interval));
    else
        telemetries[name] = std::shared_ptr<attribute>(new attrAll<std::string>(name, value, interval));
}

void attributeProc::registorAttr(ATTR_TYPE type, const std::string &name, double value, int interval)
{
    if (type == ATTR_STATE)
        states[name] = std::shared_ptr<attribute>(new attrAll<double>(name, value, interval));
    else
        telemetries[name] = std::shared_ptr<attribute>(new attrAll<double>(name, value, interval));
}

void attributeProc::registorAttr(ATTR_TYPE type, const std::string &name, const JsonObject &value, int interval)
{
    if (type == ATTR_STATE)
        states[name] = std::shared_ptr<attribute>(new attrAll<JsonObject>(name, value, interval));
    else
        telemetries[name] = std::shared_ptr<attribute>(new attrAll<JsonObject>(name, value, interval));
}

std::shared_ptr<attribute> attributeProc::findAttr(ATTR_TYPE type, const std::string &name)
{
    auto &attributes = type == ATTR_STATE ? states : telemetries;
    auto it = attributes.find(name);
    if (it != attributes.end())
        return it->second;
    return nullptr;
}

void attributeProc::changInterval(const std::string &name, int interval)
{
    for (int type = ATTR_TELEMETRY; type <= ATTR_STATE; type++) {
        std::shared_ptr<attribute> found = findAttr((ATTR_TYPE)type, name);
        if (found) {
            found->interval = interval;
            return;
        }
    }
}

void attributeProc::setAttr(ATTR_TYPE type, const std::string &name, void *value)
{
    std::shared_ptr<attribute> found = findAttr(type, name);
    if (found && found->setToObj(NULL, value) == 2) {
        json_object *object = json_object_new_object();
        found->getObj(object);
        setTogethor(type, name, object);
        std::string text = json_object_to_json_string(object);
        json_object_put(object);
        sendAttr(type, text);
    }
}

void attributeProc::setTogethor(ATTR_TYPE type, const std::string &name, json_object *object)
{
    auto it = togethers.find(name);
    if (it != togethers.end()) {
        for (uint16_t i = 0; i < (unsigned int)it->second.size(); i++) {
            std::shared_ptr<attribute> found = findAttr(type, it->second.at(i));
            if (found)
                found->getObj(object);
        }
    }
}

std::string attributeProc::detectAllAttr(ATTR_TYPE type)
{
    std::string text;
    json_object *object = json_object_new_object();
    auto &attributes = type == ATTR_STATE ? states : telemetries;
    for (auto it = attributes.begin(); it != attributes.end(); it++)
        it->second->getObj(object);
    if (json_object_object_length(object) != 0)
        text = json_object_to_json_string(object);
    json_object_put(object);
    sendAttr(type, text);
    return text;
}

std::string attributeProc::detectTimeoutAttr(ATTR_TYPE type)
{
    std::string text;
    json_object *object = json_object_new_object();
    auto &attributes = type == ATTR_STATE ? states : telemetries;
    auto it = attributes.begin();
    unsigned int tick = getTick();
    unsigned int third = tick % 3, sixth = tick % 6;
    for (; it != attributes.end(); it++) {
        switch (it->second->interval) {
        case 1:
            if (sixth != 0)
                continue;
            break;
        case 2:
            break;
        case 3:
            if (third != 0)
                continue;
            break;
        default:
            if (it->second->interval <= 5)
                continue;
            break;
        }
        if (it->second->getTimeoutObj(object) == 0)
            setTogethor(type, it->first, object);
    }
    if (json_object_object_length(object) != 0)
        text = json_object_to_json_string(object);
    json_object_put(object);
    if (!text.empty())
        sendAttr(type, text);
    return text;
}

void attributeProc::sendAttr(ATTR_TYPE type, std::string text)
{
    if (text.empty())
        return;
    if (type == ATTR_TELEMETRY)
        cloudMqttServer::getInstance()->SendTelemetry(text);
    else
        cloudMqttServer::getInstance()->SendAttributes(text);
}
