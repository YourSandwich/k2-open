// The orders that reach the printer over MQTT, and the functions that app-server registers for them.
#pragma once
#include <json-c/json.h>

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>

#include "crealityCloud.h"

struct CMD_INTERFACE {
    void *user;
    std::function<int(int, json_object *, void *)> callback;
};

class commondProc {
public:
    commondProc();
    ~commondProc() {}
    static std::shared_ptr<commondProc> getInstance() { return m_instance; }
    int AppParseMethod(std::string &text, int &id);
    void RegistorCmd(const CMD_TYPE &type, const std::string &name, std::function<int(int, json_object *, void *)> callback, void *user);

    bool isForceUpgrade;
    std::map<std::string, CMD_INTERFACE> commands[2];
    std::mutex mutex;

    static std::shared_ptr<commondProc> m_instance;

private:
    int CmdProc(const CMD_TYPE &type, int &id, const std::string &name, json_object *value);
    void ResponseCmd(int id, int ret, const std::string &message);
    void appToken_proc(const std::string &name, json_object *value);
    int jwtToken_proc(int id, json_object *value);
};
