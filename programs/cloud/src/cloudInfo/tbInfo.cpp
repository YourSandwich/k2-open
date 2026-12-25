// src/cloudInfo/tbInfo.cpp of stock libcrealitycloud.so 1.1.8.0, 0x1b550-0x1c5c4.
#include "internal/tbInfo.hpp"

#include <sys/stat.h>
#include <unistd.h>

#include <iostream>

#include "internal/JsonInter.hpp"
#include "internal/fileCoding.hpp"
#include "logc.h"

std::shared_ptr<tbInfo> tbInfo::m_instance(new tbInfo);

bool tbInfo::tbIsValid()
{
    return token.length() > 1 && id.length() > 1 && deviceName.length() > 1;
}

void tbInfo::reset()
{
    std::string path = param->filePath + fileName;
    if (access(path.c_str(), R_OK) == 0)
        remove(path.c_str());
    token = "";
    id = "";
    deviceName = "";
}

void tbInfo::init()
{
    param = cloudParam::getInstance();
    server = serverInfo::getInstance();
}

tbInfo::tbInfo()
{
    code = 0;
}

void tbInfo::setObject(json_object *object, const char *key, std::string value)
{
    json_object *member = json_object_object_get(object, key);
    if (member)
        json_object_set_string(member, value.c_str());
    else
        JsonInter::add(object, key, value);
}

void tbInfo::getTbFromFile()
{
    std::string path = param->filePath + fileName;
    json_object *root = fileCoding::decryptJsonFromFile(path);
    if (root) {
        json_object *info = json_object_object_get(root, "cxy_tb_info");
        token = JsonInter::getstring(info, "tbToken");
        id = JsonInter::getstring(info, "tbId");
        deviceName = JsonInter::getstring(info, "deviceName");
        std::string saved = JsonInter::getstring(info, "server");
        logcImpl(1, "src/cloudInfo/tbInfo.cpp:67", "now server :%d ,save server:%s", server->curServer, saved.c_str());
        if (std::to_string(server->curServer) != saved)
            reset();
    } else {
        logcImpl(2, "src/cloudInfo/tbInfo.cpp:73", "no tb info file\n");
    }
    json_object_put(root);
}

void tbInfo::saveTbToFile()
{
    std::string path = param->filePath + fileName;
    if (!tbIsValid())
        return;
    if (access(param->filePath.c_str(), R_OK) != 0)
        mkdir(param->filePath.c_str(), 0700);
    if (access(path.c_str(), R_OK) == 0)
        remove(path.c_str());
    json_object *root = json_object_new_object();
    json_object *info = json_object_new_object();
    json_object_object_add(root, "cxy_tb_info", info);
    std::string current = std::to_string(server->curServer);
    setObject(info, "server", current);
    setObject(info, "tbToken", token);
    setObject(info, "tbId", id);
    setObject(info, "deviceName", deviceName);
    fileCoding::encryptJsonToFile(path, root);
    json_object_put(root);
}

int tbInfo::parseTbInfo(std::string &text)
{
    int ret = -1;
    json_object *root = json_tokener_parse(text.c_str());
    if (!root) {
        logcImpl(3, "src/cloudInfo/tbInfo.cpp:23", "contex NULL or json parse error!\n");
        return -1;
    }
    int code = JsonInter::getint(root, "code", -1);
    json_object *result = json_object_object_get(root, "result");
    if (code != 0 || !result) {
        logcImpl(3, "src/cloudInfo/tbInfo.cpp:29", "result error!: %s\n", text.c_str());
        this->code = code;
    } else {
        this->code = 0;
        token = JsonInter::getstring(result, "tbToken");
        id = JsonInter::getstring(result, "tbId");
        deviceName = JsonInter::getstring(result, "deviceName");
        ret = 0;
    }
    json_object_put(root);
    if (!tbIsValid()) {
        logcImpl(3, "src/cloudInfo/tbInfo.cpp:41", "parseTbInfo tbIs not Valid\n");
        ret = -1;
    }
    saveTbToFile();
    return ret;
}
