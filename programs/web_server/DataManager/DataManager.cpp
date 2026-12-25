/* web-server 1.1.8.0's DataManager/DataManager.cpp (0x73288-0x73f88). GPLv3. */
#include "DataManager.h"

#include <stdio.h>
#include <string.h>

#include <memory>
#include <iostream>

#include "mini/ini.h"
#include "Server/WebSocket.h"
#include "CommondProc.h"
#include "JsonUtil.hpp"
#include "logc.h"

DataManager *DataManager::m_instance = NULL;

DataManager::DataManager()
{
}

DataManager::~DataManager()
{
}

int DataManager::setResonanceResult(int result)
{
    json_object *json = json_object_new_object();
    json_object_object_add(json, "code", json_object_new_int(result));
    std::string text = json_object_to_json_string(json);
    sendJson(text);
    json_object_put(json);
    return 0;
}

int DataManager::setPrintObjects(std::string text, bool excludable)
{
    std::string objects;
    std::string excluded;
    std::string current;
    json_object *json = json_tokener_parse(text.c_str());
    json_object *list = get_array(json, "excluded_objects");
    if (list) {
        excluded = json_object_to_json_string(list);
    }
    current = get_string(json, "current_object");
    json_object *answer = json_object_new_object();
    addJson(answer, "current_object", current);
    addJson(answer, "excluded_objects", excluded);
    if (excludable) {
        list = get_array(json, "objects");
        if (list) {
            objects = json_object_to_json_string(list);
        }
        addJson(answer, "objects", objects);
    }
    std::string answerText = json_object_to_json_string(answer);
    if (json) {
        json_object_put(json);
    }
    json_object_put(answer);
    sendJson(answerText);
    return 0;
}

int DataManager::sumFile(std::string path)
{
    FILE *file = fopen(path.c_str(), "r");
    if (file == NULL) {
        logcImpl(3, "DataManager/DataManager.cpp:90", "open %s error", path.c_str());
        return -1;
    }
    std::string text;
    int sum = 0;
    int size = 1024;
    char line[size];
    memset(line, 0, size);
    while (fgets(line, size, file) != NULL) {
        json_object *json = json_tokener_parse(line);
        memset(line, 0, size);
        json_object *value = json_object_object_get(json, "fileSum");
        if (value) {
            sum = json_object_get_int(value);
            json_object_put(json);
            break;
        }
    }
    fclose(file);
    return sum;
}

int DataManager::setOtaInfo(const UpgradeInfoList *list)
{
    logcImpl(1, "DataManager/DataManager.cpp:123", "get ota info");
    if (list) {
        json_object *json = json_object_new_object();
        for (size_t i = 0; i < list->n_ota; i++) {
            UpgradeInfo *info = list->ota[i];
            if (info == NULL) {
                continue;
            }
            logcImpl(1, "DataManager/DataManager.cpp:131", "devicetype = %d", info->devicetype);
            std::string name = "linuxOtaInfo";
            switch (info->devicetype) {
            case 0:
                name = "linuxOtaInfo";
                break;
            case 1:
                name = "mcuOtaInfo";
                break;
            default:
                break;
            }
            json_object *item = json_object_new_object();
            json_object_object_add(item, "version", json_object_new_string_len((char *)info->version.data, info->version.len));
            json_object_object_add(item, "url", json_object_new_string_len((char *)info->url.data, info->url.len));
            json_object_object_add(item, "name", json_object_new_string_len((char *)info->name.data, info->name.len));
            json_object_object_add(item, "size", json_object_new_int(info->size));
            json_object_object_add(item, "force", json_object_new_int(info->force));
            if (info->devicetype == 0) {
                logcImpl(1, "DataManager/DataManager.cpp:148", "FORCE %d seturl = %s", info->force, info->url.data);
                CommondProc::GetInstance()->setForce(info->force);
            }
            json_object_object_add(json, name.c_str(), item);
        }
        std::string text = json_object_to_json_string(json);
        sendJson(text);
        json_object_put(json);
        return 1;
    }
    return 0;
}

void DataManager::sendJson(std::string text)
{
    WebSocket::GetInstance()->sendAll(text);
}
