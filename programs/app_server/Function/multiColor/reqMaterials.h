/* Function/multiColor/reqMaterials.h of stock 1.1.8.0's app-server: asks the cloud for its list of filaments and for the user's
 * own ones, and writes them into the material database. GPLv3. */
#ifndef REQMATERIALS_H
#define REQMATERIALS_H

#include <json-c/json.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <map>
#include <string>
#include <vector>

#include "FileManager.h"
#include "JsonInter.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "ServerMessage.h"
#include "crealityCloud.h"
#include "logc.h"
#include "systemconfig.h"

#define DATABASE_FLAGS (JSON_C_TO_STRING_PRETTY | JSON_C_TO_STRING_NOZERO | JSON_C_TO_STRING_NOSLASHESCAPE)

class reqMaterials
{
public:
    reqMaterials()
    {
        totalPage = 0;
        page = 1;
        materials = NULL;
    }
    ~reqMaterials()
    {
        if (materials) {
            json_object_put(materials);
        }
    }
    void getMaterialList()
    {
        bool changed = false;
        requestPage();
        if (saveMaterials()) {
            changed = true;
        }
        if (updateUserMaterials()) {
            changed = true;
        }
        if (changed) {
            logcImpl(1, "Function/multiColor/reqMaterials.h:36", "getMaterialList change");
            MSG_FRAME_EMPTY(MSG_ORIGIN_APP_SERVER, 1152);
            SendToManager(&frame, size);
        }
    }

private:
    std::string toModelName(const std::string &model)
    {
        if (model == "F008") {
            return "K2 Plus";
        }
        if (model == "F021") {
            return "K2";
        }
        if (model == "F012") {
            return "K2 Pro";
        }
        if (model == "GS-04") {
            return "GS-04";
        }
        if (model == "Z2") {
            return "Z2";
        }
        return "";
    }
    std::string getPrinterName()
    {
        if (printerName.size()) {
            return printerName;
        }
        json_object *info = json_object_from_file(FileManagerGetCloudPrinterInfoPath());
        std::string name = JsonInter::getstring(info, "name");
        if (info != NULL) {
            json_object_put(info);
        }
        logcImpl(1, "Function/multiColor/reqMaterials.h:59", "printer external:%s\n", name.c_str());
        return name;
    }
    /* The name by which a user's filament inherits from this one. */
    std::string getInheritName(json_object *material)
    {
        std::string result;
        std::string model = getPrinterName();
        if (!model.size()) {
            model = toModelName(JsonInter::getstring(material, "printerIntName"));
        }
        std::string name = JsonInter::getstring(JsonInter::getobject(material, "base"), "name");
        std::string nozzle;
        json_object *diameters = JsonInter::getarray(material, "nozzleDiameter");
        if (diameters) {
            for (size_t i = 0; i < json_object_array_length(diameters); i++) {
                json_object *diameter = json_object_array_get_idx(diameters, i);
                nozzle = JsonInter::tostring(diameter);
            }
        }
        if (model.size() && name.size() && nozzle.size()) {
            result = name + " @Creality " + model + " " + nozzle + " nozzle";
        }
        if (!result.size()) {
            logcImpl(2, "Function/multiColor/reqMaterials.h:84", "model:%s ,name:%s ,nozzle:%s\n", model.c_str(), name.c_str(),
                     nozzle.c_str());
        }
        return result;
    }
    void setBase(json_object *base, const std::string &key, const std::string &val, const std::string &name)
    {
        logcImpl(1, "Function/multiColor/reqMaterials.h:91", "setBase key:%s,val:%s\n", key.c_str(), val.c_str());
        json_object *obj = NULL;
        if (name.size()) {
            obj = json_object_object_get(base, "name");
            if (obj != NULL && json_object_is_type(obj, json_type_string)) {
                json_object_set_string(obj, name.c_str());
            }
        }
        if (key == "filament_density") {
            obj = json_object_object_get(base, "density");
            if (obj != NULL && json_object_is_type(obj, json_type_double)) {
                json_object_set_double(obj, std::stod(val));
            }
        } else if (key == "filament_diameter") {
            obj = json_object_object_get(base, "diameter");
            if (obj != NULL && json_object_is_type(obj, json_type_string)) {
                json_object_set_string(obj, val.c_str());
            }
        } else if (key == "nozzle_temperature_range_low") {
            obj = json_object_object_get(base, "minTemp");
            if (obj != NULL && json_object_is_type(obj, json_type_int)) {
                json_object_set_int(obj, std::stoi(val));
            }
        } else if (key == "nozzle_temperature_range_high") {
            obj = json_object_object_get(base, "maxTemp");
            if (obj != NULL && json_object_is_type(obj, json_type_int)) {
                json_object_set_int(obj, std::stoi(val));
            }
        } else if (key == "filament_type") {
            obj = json_object_object_get(base, "meterialType");
            if (obj != NULL && json_object_is_type(obj, json_type_string)) {
                json_object_set_string(obj, val.c_str());
            }
        }
    }
    void setkvParam(json_object *kvParam, const std::string &key, const std::string &val)
    {
        logcImpl(1, "Function/multiColor/reqMaterials.h:125", "setkvParam key:%s,val:%s\n", key.c_str(), val.c_str());
        json_object *obj = json_object_object_get(kvParam, key.c_str());
        if (obj != NULL && json_object_is_type(obj, json_type_string)) {
            json_object_set_string(obj, val.c_str());
        }
    }
    json_object *generateNewMaterial(json_object *material, json_object *user, const std::string &file)
    {
        logcImpl(1, "Function/multiColor/reqMaterials.h:134", "generateNewMaterial file:%s\n", file.c_str());
        JsonInter::add(material, "userMaterial", file);
        json_object *kvParam = JsonInter::getobject(material, "kvParam");
        json_object *base = JsonInter::getobject(material, "base");
        std::string name = JsonInter::getstring(user, "name");
        json_object_object_foreach(user, key, val)
        {
            /* compares addresses: none of these keys is ever skipped */
            if (key != (const char *)"base_id" && key != (const char *)"filament_settings_id" && key != (const char *)"inherits" &&
                key != (const char *)"is_custom_defined" && key != (const char *)"name" && key != (const char *)"version") {
                std::string text;
                if (json_object_is_type(val, json_type_array)) {
                    for (size_t i = 0; i < json_object_array_length(val); i++) {
                        json_object *entry = json_object_array_get_idx(val, i);
                        text = JsonInter::tostring(entry);
                    }
                }
                if (text.size()) {
                    setkvParam(kvParam, key, text);
                    setBase(base, key, text, name);
                }
            } else {
                continue;
            }
        }
        return material;
    }
    int addUserMaterials(std::vector<std::string> &files, json_object *list)
    {
        int count = 0;
        std::map<std::string, json_object *> known;
        for (size_t i = 0; i < json_object_array_length(list); i++) {
            json_object *material = json_object_array_get_idx(list, i);
            if (!JsonInter::getstring(material, "userMaterial").size()) {
                std::string name = getInheritName(material);
                if (name.size()) {
                    known[name] = material;
                }
            }
        }
        for (std::string file : files) {
            json_object *user = json_object_from_file(file.c_str());
            std::string inherits = JsonInter::getstring(user, "inherits");
            if (inherits.size()) {
                std::map<std::string, json_object *>::iterator found = known.find(inherits);
                if (found != known.end()) {
                    json_object *copy = NULL;
                    json_object_deep_copy(found->second, &copy, NULL);
                    logcImpl(1, "Function/multiColor/reqMaterials.h:191", "generate new material ,user inherits:%s,file:%s\n",
                             inherits.c_str(), file.c_str());
                    json_object *material = generateNewMaterial(copy, user, file);
                    count++;
                    json_object_array_add(list, material);
                } else {
                    logcImpl(1, "Function/multiColor/reqMaterials.h:197", "user inherits nofind in system materials:%s\n",
                             inherits.c_str());
                }
            } else {
                logcImpl(1, "Function/multiColor/reqMaterials.h:200", "get user inherits null file:%s\n", file.c_str());
            }
            if (user != NULL) {
                json_object_put(user);
            }
        }
        return count;
    }
    int deleteUserMaterials(std::vector<std::string> &files, json_object *list)
    {
        int count = 0;
        for (std::string file : files) {
            logcImpl(1, "Function/multiColor/reqMaterials.h:213", "delete user material:%s\n", file.c_str());
            for (size_t i = 0; i < json_object_array_length(list); i++) {
                json_object *material = json_object_array_get_idx(list, i);
                std::string userMaterial = JsonInter::getstring(material, "userMaterial");
                if (userMaterial.size() && userMaterial == file) {
                    logcImpl(1, "Function/multiColor/reqMaterials.h:220", "delete success id:%d\n", i);
                    json_object_array_del_idx(list, i, 1);
                    count++;
                    break;
                }
            }
            if (access(file.c_str(), R_OK) == 0) {
                remove(file.c_str());
            }
        }
        return count;
    }
    bool updateUserMaterials()
    {
        std::vector<std::string> files;
        files = crealitycloud_get_user_materials(FileManagerGetBoxUsrMaterialPath());
        getPrinterName();
        if (!files.size()) {
            return false;
        }
        std::vector<std::string> newFiles;
        std::vector<std::string> oldFiles;
        for (std::string file : files) {
            if (!file.find("newfile")) {
                newFiles.push_back(file.substr(8));
            } else {
                oldFiles.push_back(file.substr(8));
            }
        }
        for (std::string file : newFiles) {
            logcImpl(1, "Function/multiColor/reqMaterials.h:251", "userMaterial newfile: %s\n", file.c_str());
        }
        for (std::string file : oldFiles) {
            logcImpl(1, "Function/multiColor/reqMaterials.h:253", "userMaterial delfile: %s\n", file.c_str());
        }
        json_object *database = json_object_from_file(FileManagerGetMaterialDatabasePath());
        json_object *list = JsonInter::getarray(JsonInter::getobject(database, "result"), "list");
        int added = 0;
        int deleted = 0;
        if (list) {
            if (oldFiles.size()) {
                deleted = deleteUserMaterials(oldFiles, list);
            }
            if (newFiles.size()) {
                added = addUserMaterials(newFiles, list);
            }
        }
        if (deleted || added) {
            json_object *result = JsonInter::getobject(database, "result");
            if (result) {
                json_object *count = json_object_object_get(result, "count");
                if (count != NULL && json_object_is_type(count, json_type_int)) {
                    int before = JsonInter::toint(count, 0);
                    logcImpl(1, "Function/multiColor/reqMaterials.h:271", "userMaterial origcount: %d,addcount:%d,delcount:%d\n", before,
                             added, deleted);
                    json_object_set_int(count, before + added - deleted);
                }
            }
        }
        saveDatabase(database);
        json_object_put(database);
        return true;
    }
    void addPage(json_object *answer)
    {
        if (materials) {
            json_object *all = JsonInter::getarray(JsonInter::getobject(materials, "result"), "list");
            json_object *more = JsonInter::getarray(JsonInter::getobject(answer, "result"), "list");
            if (!all || !more) {
                return;
            }
            for (size_t i = 0; i < json_object_array_length(more); i++) {
                json_object *material = json_object_array_get_idx(more, i);
                json_object_array_add(all, json_object_get(material));
            }
        } else {
            materials = json_object_get(answer);
        }
    }
    void requestPage()
    {
        json_object *question = json_object_new_object();
        JsonInter::add(question, "printerIntName", GetModelName());
        JsonInter::add(question, "page", page);
        JsonInter::add(question, "pageSize", pageSize);
        JsonInter::add(question, "version", getVersion());
        std::string text = json_object_to_json_string(question);
        json_object_put(question);
        std::string ret = crealitycloud_get_materials(text);
        logcImpl(1, "Function/multiColor/reqMaterials.h:309", "MaterialList ret: %s\n", ret.c_str());
        json_object *answer = json_tokener_parse(ret.c_str());
        if (answer == NULL) {
            logcImpl(3, "Function/multiColor/reqMaterials.h:313", "MaterialList: error");
            return;
        }
        int count = JsonInter::getint(JsonInter::getobject(answer, "result"), "count", 0);
        logcImpl(1, "Function/multiColor/reqMaterials.h:318", "MaterialList page: %d count:%d\n", page, count);
        if (!JsonInter::getint(answer, "code", -1) && count) {
            addPage(answer);
            if (!totalPage && count > pageSize) {
                totalPage = count / pageSize + (count % pageSize != 0);
                logcImpl(1, "Function/multiColor/reqMaterials.h:325", "MaterialList totalPage: %d \n", totalPage);
            }
        }
        json_object_put(answer);
        if (page < totalPage) {
            page++;
            requestPage();
        }
    }
    std::string getVersion()
    {
        json_object *database = json_object_from_file(FileManagerGetMaterialDatabasePath());
        std::string version = JsonInter::getstring(JsonInter::getobject(database, "result"), "version");
        json_object_put(database);
        logcImpl(1, "Function/multiColor/reqMaterials.h:341", "MaterialList version:%s\n", version.c_str());
        return version;
    }
    void mergeUserMaterials()
    {
        json_object *database = json_object_from_file(FileManagerGetMaterialDatabasePath());
        if (database != NULL) {
            json_object *list = JsonInter::getarray(JsonInter::getobject(materials, "result"), "list");
            json_object *old = JsonInter::getarray(JsonInter::getobject(database, "result"), "list");
            if (list && old) {
                int added = 0;
                for (size_t i = 0; i < json_object_array_length(old); i++) {
                    json_object *material = json_object_array_get_idx(old, i);
                    std::string userMaterial = JsonInter::getstring(material, "userMaterial");
                    if (userMaterial.size()) {
                        json_object_array_add(list, json_object_get(material));
                        added++;
                    }
                }
                if (added > 0) {
                    json_object *count = json_object_object_get(JsonInter::getobject(materials, "result"), "count");
                    if (count != NULL && json_object_is_type(count, json_type_int)) {
                        int before = JsonInter::toint(count, 0);
                        logcImpl(1, "Function/multiColor/reqMaterials.h:367", "merge userMaterial origcount: %d,addcount:%d\n", before,
                                 added);
                        json_object_set_int(count, before + added);
                    }
                }
            }
            json_object_put(database);
        }
    }
    bool saveMaterials()
    {
        if (!materials) {
            return false;
        }
        mergeUserMaterials();
        json_object_to_file_ext(FileManagerGetMaterialDatabasePath(), materials, DATABASE_FLAGS);
        return true;
    }
    void saveDatabase(json_object *database) { json_object_to_file_ext(FileManagerGetMaterialDatabasePath(), database, DATABASE_FLAGS); }

    const unsigned short pageSize = 100;
    unsigned short page;
    unsigned short totalPage;
    json_object *materials;
    std::string printerName; /* never set */
};

#endif
