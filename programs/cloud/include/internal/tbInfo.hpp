// The printer's account at the MQTT server (ThingsBoard): its token and id, kept in tb_info.json.
#pragma once
#include <json-c/json.h>

#include <memory>
#include <string>

#include "internal/cloudParam.hpp"
#include "internal/serverInfo.hpp"

class tbInfo {
public:
    tbInfo();
    static std::shared_ptr<tbInfo> getInstance() { return m_instance; }
    void init();
    bool tbIsValid();
    void reset();
    void getTbFromFile();
    void saveTbToFile();
    int parseTbInfo(std::string &text);

    std::string fileName = "/tb_info.json";
    std::string token;
    std::string id;
    std::string deviceName;
    int code;
    std::shared_ptr<cloudParam> param;
    std::shared_ptr<serverInfo> server;

    static std::shared_ptr<tbInfo> m_instance;

private:
    void setObject(json_object *object, const char *key, std::string value);
};
