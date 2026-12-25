/* Function/multiColor/idConversion.h of stock 1.1.8.0's app-server: which slot of the CFS boxes prints which colour of a G-code
 * file. Tool numbers become "T1A" to "T4D". GPLv3. */
#ifndef IDCONVERSION_H
#define IDCONVERSION_H

#include <json-c/json.h>

#include <map>
#include <string>
#include <vector>

#include "Function/multiColor/materialInfo.h"
#include "JsonInter.h"
#include "logc.h"
#include "multiColor.h"

class idConversion
{
public:
    void addColor(const std::string &filament, int tool)
    {
        std::string id = toId(tool);
        ids[filament] = id;
        filaments[id] = filament;
    }
    void addColors(std::vector<std::string> &list)
    {
        for (size_t i = 0; i < list.size(); i++) {
            addColor(list[i], i);
        }
    }
    /* Nothing calls it. The order of the library's functions in stock's program shows that its class erases from a list here. */
    void removeColor(std::vector<std::string> &list, int tool) { list.erase(list.begin() + tool); }
    std::string getId(const std::string &filament) { return ids[filament]; }
    int toTool(std::string &id)
    {
        if (id.size() != 3) {
            return -1;
        }
        if (id[1] > '9' || id[1] <= '0') {
            return -1;
        }
        if (id[2] > 'D' || id[2] < 'A') {
            return -1;
        }
        return (id[1] - '1') * SLOTS_PER_BOX + id[2] - 'A';
    }
    /* The list of files has folders in it: true when the file was found. */
    bool getInfoFromFile(const std::string &path, json_object *list)
    {
        if (!list) {
            return false;
        }
        for (size_t i = 0; i < json_object_array_length(list); i++) {
            json_object *entry = json_object_array_get_idx(list, i);
            if (JsonInter::getint(entry, "type", 0) == 4) {
                if (getInfoFromFile(path, JsonInter::getarray(entry, "file"))) {
                    return true;
                }
            } else {
                if (JsonInter::getstring(entry, "path") == path) {
                    colors = JsonInter::getstring(entry, "materialColors");
                    types = JsonInter::getstring(entry, "material");
                    used = JsonInter::getstring(entry, "materialUsed");
                    if (!colors.size() || json_object_object_get(entry, "match") != NULL) {
                        match = JsonInter::getstring(entry, "match");
                        parsed = entry;
                        logcImpl(1, __FILE__ ":87", "getInfoFromFile color:%s,type:%s,match:%s.", colors.c_str(),
                                 types.c_str(), match.c_str());
                    }
                    return true;
                }
            }
        }
        return false;
    }
    void load(const std::string &path, const std::string &infoPath)
    {
        info = json_object_from_file(infoPath.c_str());
        if (!info) {
            return;
        }
        if (json_object_is_type(info, json_type_array)) {
            getInfoFromFile(path, info);
        }
    }
    bool addFile()
    {
        std::vector<std::string> colorList = split(colors, ";");
        std::vector<std::string> typeList = split(types, ";");
        if (colorList.size() && colorList.size() == typeList.size()) {
            for (size_t i = 0; i < colorList.size(); i++) {
                colorList[i] = toCloudColor(colorList[i]) + "&&" + typeList[i];
            }
            addColors(colorList);
            return true;
        }
        return false;
    }
    idConversion(const std::string &path, const std::string &infoPath)
    {
        info = NULL;
        parsed = NULL;
        infoFile = infoPath;
        if (path.size()) {
            load(path, infoPath);
        }
    }
    ~idConversion()
    {
        if (info) {
            json_object_put(info);
        }
    }
    static std::string toId(int tool)
    {
        return "T" + std::to_string(tool / SLOTS_PER_BOX + 1) + std::string(1, 'A' + tool % SLOTS_PER_BOX);
    }
    static std::vector<std::string> split(std::string text, std::string separator, bool skipEmpty = false)
    {
        int start = 0;
        std::vector<std::string> result;
        if (!text.size()) {
            return result;
        }
        while (true) {
            size_t end = text.find(separator, start);
            if (end == std::string::npos) {
                std::string last = text.substr(start);
                if (!skipEmpty || last.size()) {
                    result.push_back(last);
                }
                return result;
            }
            std::string part = text.substr(start, end - start);
            if (!skipEmpty || part.size()) {
                result.push_back(part);
            }
            start = end + separator.size();
        }
    }
    bool isParsed() { return parsed != NULL; }
    bool hasNoColors() { return !split(colors, ";").size(); }
    json_object *getFilaments()
    {
        std::vector<std::string> colorList = split(colors, ";");
        std::vector<std::string> typeList = split(types, ";");
        std::vector<std::string> matches = split(match, " ", true);
        if (!colorList.size() || colorList.size() != typeList.size()) {
            logcImpl(1, __FILE__ ":182", "no color list or types size not match");
            return NULL;
        }
        if (!matches.size()) {
            logcImpl(1, __FILE__ ":188", "no matchs");
            return NULL;
        }
        json_object *result = json_object_new_array();
        for (size_t i = 0; i < matches.size(); i++) {
            std::vector<std::string> pair = split(matches[i], "=");
            if (pair.size() == 2) {
                int tool = toTool(pair[0]);
                if (tool != -1 && tool < (int)colorList.size()) {
                    json_object *filament = json_object_new_object();
                    JsonInter::add(filament, "filamentId", pair[0]);
                    JsonInter::add(filament, "filamentType", typeList[tool]);
                    JsonInter::add(filament, "filamentsColor", toCloudColor(colorList[tool]));
                    JsonInter::add(filament, "cId", pair[1]);
                    json_object_array_add(result, filament);
                }
            }
        }
        if (json_object_array_length(result) == 0) {
            json_object_put(result);
            result = NULL;
        }
        return result;
    }
    json_object *getUsed()
    {
        if (!used.size()) {
            return NULL;
        }
        json_object *result = json_object_new_array();
        std::vector<std::string> list = split(used, ",");
        for (size_t i = 0; i < list.size(); i++) {
            json_object_array_add(result, json_object_new_double(std::stod(list[i])));
        }
        return result;
    }
    /* The user's choice as master-server wants it: "T1A=T2C T1B=T1A". */
    std::string toMatch(json_object *list)
    {
        std::string result;
        if (addFile()) {
            for (size_t i = 0; i < json_object_array_length(list); i++) {
                json_object *entry = json_object_array_get_idx(list, i);
                std::string filamentId = JsonInter::getstring(entry, "filamentId");
                std::string type = JsonInter::getstring(entry, "filamentType");
                std::string color = toCloudColor(JsonInter::getstring(entry, "filamentsColor"));
                std::string cId = JsonInter::getstring(entry, "cId");
                if (type.size() && color.size() && cId.size()) {
                    if (result.size()) {
                        result += " ";
                    }
                    if (filamentId.size()) {
                        result += filamentId + "=" + cId;
                    } else {
                        result += getId(color + "&&" + type) + "=" + cId;
                    }
                }
            }
        } else if (hasNoColors()) {
            size_t count = json_object_array_length(list);
            if (count == 1) {
                result = "T1A=" + JsonInter::getstring(json_object_array_get_idx(list, 0), "cId");
            }
        }
        return result;
    }
    static std::string toMatchWithoutFile(json_object *list)
    {
        std::string result;
        for (size_t i = 0; i < json_object_array_length(list); i++) {
            json_object *entry = json_object_array_get_idx(list, i);
            std::string filamentId = JsonInter::getstring(entry, "filamentId");
            std::string cId = JsonInter::getstring(entry, "cId");
            if (filamentId.size() && cId.size()) {
                if (result.size()) {
                    result += " ";
                }
                result += filamentId + "=" + cId;
            }
        }
        return result;
    }

private:
    std::map<std::string, std::string> ids;       /* by filament: "#FFRRGGBB&&type" */
    std::map<std::string, std::string> filaments; /* by id */
    std::string colors;                           /* one per tool, with ; between them */
    std::string types;
    std::string match;
    json_object *info;
    json_object *parsed; /* the file's entry in info */
    std::string infoFile;
    std::string used; /* mm per tool, with , between them */
};

#endif
