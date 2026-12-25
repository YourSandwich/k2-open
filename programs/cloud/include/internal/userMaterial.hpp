// include/internal/userMaterial.hpp of stock libcrealitycloud.so 1.1.8.0, its functions within 0x1e34c-0x2016c.
// The user's own filament profiles: the cloud's list is compared with the files here, and what is new is downloaded.
#pragma once
#include <json-c/json.h>
#include <sys/stat.h>
#include <unistd.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "internal/JsonInter.hpp"
#include "internal/cloudParam.hpp"
#include "internal/httpServer.hpp"
#include "internal/userInfo.hpp"
#include "logc.h"

class userMaterial {
public:
    userMaterial(const std::string &path)
    {
        param = cloudParam::getInstance();
        dirPath = path;
        if (access(path.c_str(), R_OK) != 0)
            mkdir(path.c_str(), 0700);
        listFile = path + "/" + "userMaterial.json";
        materials = json_object_new_array();
        logcImpl(1, "include/internal/userMaterial.hpp:33", "oldMap matrialFile:%s\n", listFile.c_str());
        oldList = json_object_from_file(listFile.c_str());
        if (oldList && json_object_is_type(oldList, json_type_array)) {
            logcImpl(1, "include/internal/userMaterial.hpp:37", "oldMap con:%s\n", json_object_to_json_string(oldList));
            for (size_t i = 0; i < json_object_array_length(oldList); i++) {
                json_object *material = json_object_array_get_idx(oldList, i);
                oldMap[JsonInter::getstring(material, "zipUrl")] = material;
            }
        }
        logcImpl(1, "include/internal/userMaterial.hpp:44", "oldMap size:%d\n", oldMap.size());
    }
    ~userMaterial()
    {
        logcImpl(1, "include/internal/userMaterial.hpp:49", "userMaterials matList:%x file:%s\n", materials, listFile.c_str());
        if (materials) {
            json_object_to_file_ext(listFile.c_str(), materials, JSON_C_TO_STRING_PRETTY | JSON_C_TO_STRING_NOSLASHESCAPE | JSON_C_TO_STRING_NOZERO);
            json_object_put(materials);
        }
        if (oldList)
            json_object_put(oldList);
    }

private:
    void deleteNoExsitMats(std::map<std::string, json_object *> &materials)
    {
        logcImpl(1, "include/internal/userMaterial.hpp:59", "no exsit size:%d\n", materials.size());
        for (auto it = materials.begin(); it != materials.end(); it++) {
            std::string path = JsonInter::getstring(it->second, "path");
            changes.push_back("delfile:" + path);
        }
    }
    void parseUserMaterials(json_object *result)
    {
        httpServer http;
        int count = JsonInter::getint(result, "count", 0);
        logcImpl(1, "include/internal/userMaterial.hpp:71", "userMaterials count:%d\n", count);
        json_object *list = JsonInter::getarray(result, "list");
        if (list) {
            for (size_t i = 0; i < json_object_array_length(list); i++) {
                json_object *one = json_object_array_get_idx(list, i);
                std::string printer = JsonInter::getstring(one, "printerIntName");
                std::string url = JsonInter::getstring(one, "zipUrl");
                std::string version = JsonInter::getstring(one, "version");
                std::string type = JsonInter::getstring(one, "type");
                logcImpl(1, "include/internal/userMaterial.hpp:81", "printerIntName:%s,version:%s,type:%s\n", printer.c_str(), version.c_str(),
                         type.c_str());
                logcImpl(1, "include/internal/userMaterial.hpp:82", "zipUrl:%s\n", url.c_str());
                bool isNew = true;
                auto it = oldMap.find(url);
                if (it != oldMap.end()) {
                    std::string oldVersion = JsonInter::getstring(it->second, "version");
                    logcImpl(1, "include/internal/userMaterial.hpp:89", "oldVer:%s,version:%s\n", oldVersion.c_str(), version.c_str());
                    if (oldVersion == version) {
                        json_object_array_add(materials, json_object_get(it->second));
                        isNew = false;
                    }
                    oldMap.erase(it);
                }
                if (isNew) {
                    unsigned short slash = url.rfind("/");
                    std::string name = "noname";
                    name = url.substr(slash + 1);
                    std::string path = materialPath + "/" + name;
                    if (http.HttpDownloadFile(url, path, nullptr) == 0) {
                        logcImpl(1, "include/internal/userMaterial.hpp:108", "download material suc file = %s", path.c_str());
                        changes.push_back("newfile:" + path);
                        json_object *material = json_object_new_object();
                        JsonInter::add(material, "zipUrl", url);
                        JsonInter::add(material, "version", version);
                        JsonInter::add(material, "path", path);
                        json_object_array_add(materials, material);
                    }
                }
            }
        }
        deleteNoExsitMats(oldMap);
    }

public:
    std::vector<std::string> getUserMaterials()
    {
        uint64_t userId = userInfo::getInstance()->userId;
        logcImpl(1, "include/internal/userMaterial.hpp:125", "userMaterials userId:%llu\n", userId);
        if (userId == 0) {
            deleteNoExsitMats(oldMap);
            return changes;
        }
        getPrinterType();
        materialPath = dirPath + "/" + std::to_string(userId);
        if (access(materialPath.c_str(), R_OK) != 0)
            mkdir(materialPath.c_str(), 0700);
        logcImpl(1, "include/internal/userMaterial.hpp:135", "userMaterials matPath:%s\n", materialPath.c_str());
        httpServer http;
        std::string answer = http.HttpGetUserMaterials(userInfo::getInstance()->token, "materia", "");
        logcImpl(1, "include/internal/userMaterial.hpp:138", "userMaterials:%s\n", answer.c_str());
        json_object *root = json_tokener_parse(answer.c_str());
        if (!root) {
            logcImpl(3, "include/internal/userMaterial.hpp:141", "contex NULL or json parse error!\n");
            return changes;
        }
        int code = JsonInter::getint(root, "code", -1);
        json_object *result = json_object_object_get(root, "result");
        if (code != 0 || !result)
            logcImpl(3, "include/internal/userMaterial.hpp:148", "result error!: %s\n", answer.c_str());
        else
            parseUserMaterials(result);
        json_object_put(root);
        logcImpl(1, "include/internal/userMaterial.hpp:154", "result size: %d\n", changes.size());
        for (auto change : changes)
            logcImpl(1, "include/internal/userMaterial.hpp:157", "result : %s\n", change.c_str());
        return changes;
    }

private:
    std::string getPrinterTypeFromFile()
    {
        std::string file = param->filePath + printerTypeFile;
        json_object *root = json_object_from_file(file.c_str());
        std::string name = JsonInter::getstring(root, "name");
        if (root)
            json_object_put(root);
        return name;
    }
    std::string getPrinterType()
    {
        std::string type = getPrinterTypeFromFile();
        if (type.empty()) {
            httpServer http;
            std::string answer = http.HttpGetPrinterTypeList();
            json_object *root = json_tokener_parse(answer.c_str());
            json_object *list = JsonInter::getarray(JsonInter::getobject(root, "result"), "list");
            if (list) {
                for (size_t i = 0; i < json_object_array_length(list); i++) {
                    json_object *one = json_object_array_get_idx(list, i);
                    std::string name = JsonInter::getstring(one, "name");
                    std::string internalName = JsonInter::getstring(one, "internalName");
                    if (internalName == param->model) {
                        type = name;
                        std::string file = param->filePath + printerTypeFile;
                        json_object_to_file_ext(file.c_str(), one, JSON_C_TO_STRING_PRETTY | JSON_C_TO_STRING_NOSLASHESCAPE | JSON_C_TO_STRING_NOZERO);
                        logcImpl(1, "include/internal/userMaterial.hpp:195", "%d name:%s,internalName:%s", i, name.c_str(), internalName.c_str());
                        break;
                    }
                }
            }
            if (root)
                json_object_put(root);
        }
        return type;
    }

    std::string dirPath;
    std::string listFile;
    std::vector<std::string> changes;  // "newfile:" or "delfile:" and a path
    std::string materialPath;
    json_object *materials;
    std::map<std::string, json_object *> oldMap;  // by address
    json_object *oldList;
    std::shared_ptr<cloudParam> param;
    std::string printerTypeFile = "/printer_info.json";
};
