// src/cloudManager/commondProc.cpp of stock libcrealitycloud.so 1.1.8.0, 0x21154-0x2223c.

// This order gives the functions stock's places.
#include "internal/JsonInter.hpp"
#include "internal/cloudMqttServer.hpp"
#include "internal/commondProc.hpp"

#include <iostream>

#include "internal/userInfo.hpp"
#include "logc.h"

std::shared_ptr<commondProc> commondProc::m_instance(new commondProc);

int commondProc::CmdProc(const CMD_TYPE &type, int &id, const std::string &name, json_object *value)
{
    if (!value)
        return -1;
    int ret = 0;
    std::unique_lock<std::mutex> lock(mutex);
    auto it = commands[type].find(name);
    if (it != commands[type].end()) {
        CMD_INTERFACE command = it->second;
        ret = command.callback(id, value, command.user);
        if (ret != 0)
            ResponseCmd(id, ret, "");
    } else {
        ResponseCmd(id, 0, "not support the key");
        logcImpl(2, "src/cloudManager/commondProc.cpp:25", "CmdProc no support key: %s", name.c_str());
    }
    return ret;
}

void commondProc::ResponseCmd(int id, int ret, const std::string &message)
{
    json_object *root = json_object_new_object();
    if (ret == 1) {
        json_object_object_add(root, "code", json_object_new_int(0));
        if (message.empty())
            json_object_object_add(root, "msg", json_object_new_string("success"));
    } else {
        json_object_object_add(root, "code", json_object_new_int(-1));
    }
    if (!message.empty())
        json_object_object_add(root, "msg", json_object_new_string(message.c_str()));
    std::string text = json_object_to_json_string(root);
    json_object_put(root);
    cloudMqttServer::getInstance()->ResponseRpc(text, id);
}

int commondProc::AppParseMethod(std::string &text, int &id)
{
    logcImpl(1, "src/cloudManager/commondProc.cpp:59", "parse method: %s", text.c_str());
    json_object *root = json_tokener_parse(text.c_str());
    std::string method = JsonInter::getstring(root, "method");
    json_object *params = JsonInter::getobject(root, "params");
    if (isForceUpgrade && JsonInter::getstring(params, "upgrade") == "" && method == "set") {
        if (CmdProc(CMD_GET, id, "isOtaForce", params) != 0) {
            ResponseCmd(id, -1, "Received a force upgrade that prohibits any operation.");
            json_object_put(root);
            return 0;
        }
    }
    if (!method.empty() && params) {
        json_object_object_foreach(params, key, value) {
            (void)value;
            if (method == "get") {
                return CmdProc(CMD_GET, id, key, params);
            } else if (method == "set") {
                appToken_proc(key, params);
                return CmdProc(CMD_SET, id, key, params);
            }
        }
    } else {
        logcImpl(3, "src/cloudManager/commondProc.cpp:87", "ignore:%s \n", text.c_str());
    }
    json_object_put(root);
    return 0;
}

void commondProc::appToken_proc(const std::string &name, json_object *value)
{
    if (name == "token" || name == "exportLog") {
        std::string token = JsonInter::getstring(value, "token");
        int exportLog = JsonInter::getint(value, "exportLog", -1);
        logcImpl(1, "src/cloudManager/commondProc.cpp:116", "apptoken:%s \n", token.c_str());
        if (exportLog != -1 && !token.empty())
            userInfo::getInstance()->appToken = token;
    }
}

int commondProc::jwtToken_proc(int id, json_object *value)
{
    std::string token = JsonInter::getstring(value, "jwtToken");
    if (!token.empty()) {
        userInfo::getInstance()->setToken(token);
        auto it = commands[CMD_SET].find("updateUserInfo");
        if (it != commands[CMD_SET].end()) {
            CMD_INTERFACE command = it->second;
            command.callback(id, NULL, command.user);
        }
        return 1;
    }
    return -1;
}

void commondProc::RegistorCmd(const CMD_TYPE &type, const std::string &name, std::function<int(int, json_object *, void *)> callback,
                              void *user)
{
    if (!callback)
        return;
    CMD_INTERFACE command;
    command.callback = callback;
    command.user = user;
    std::unique_lock<std::mutex> lock(mutex);
    commands[type][name] = command;
}

commondProc::commondProc()
{
    isForceUpgrade = false;
    RegistorCmd(CMD_SET, "jwtToken", [this](int id, json_object *value, void *) { return jwtToken_proc(id, value); }, NULL);
}
