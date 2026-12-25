/* Which slot of the CFS boxes prints which colour of a G-code file. Tool numbers are "T1A" to "T4D".
 * web-server 1.1.8.0's DataManager/multiColor/idConversion.h, inline from 0x9a614. Names are ours. GPLv3. */
#ifndef ID_CONVERSION_H
#define ID_CONVERSION_H

#include <json-c/json.h>

#include <map>
#include <string>
#include <vector>

#include "DataManager/multiColor/materialInfo.h"
#include "JsonUtil.hpp"
#include "logc.h"

class IdConversion {
public:
    std::vector<std::string> split(std::string text, std::string separator, bool skipEmpty)
    {
        int start = 0;
        std::vector<std::string> result;
        if (text.size() == 0) {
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
        return (id[1] - '1') * slots + id[2] - 'A';
    }

    /* The list of files has folders in it: true when the file was found. */
    bool getInfoFromFile(const std::string &path, json_object *list)
    {
        if (!list) {
            return false;
        }
        for (size_t i = 0; i < json_object_array_length(list); i++) {
            json_object *entry = json_object_array_get_idx(list, i);
            if (get_int(entry, "type", 0) == 4) {
                if (getInfoFromFile(path, get_array(entry, "file"))) {
                    return true;
                }
            } else {
                if (get_string(entry, "path") == path) {
                    colors = get_string(entry, "materialColors");
                    types = get_string(entry, "material");
                    if (json_object_object_get(entry, "match")) {
                        match = get_string(entry, "match");
                        parsed = entry;
                        logcImpl(1, "DataManager/multiColor/idConversion.h:118", "getInfoFromFile color:%s,type:%s,match:%s.", colors.c_str(), types.c_str(),
                                 match.c_str());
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

    /* Nothing calls it, so its text is unknown: the order of the library's functions in the program shows what it used. */
    void add(std::vector<std::string> &list, const std::string &filament)
    {
        ids[list[0]] = filament;
        list.erase(list.begin());
    }

    IdConversion(const std::string &path, const std::string &infoPath)
    {
        info = NULL;
        parsed = NULL;
        infoFile = infoPath;
        if (path.size() && infoPath.size()) {
            load(path, infoPath);
        }
    }

    ~IdConversion()
    {
        if (info) {
            json_object_put(info);
        }
    }

    /* The page's choice as master-server wants it: "T1A=T2C T1B=T1A". */
    std::string toMatch(json_object *list)
    {
        std::string result;
        for (size_t i = 0; i < json_object_array_length(list); i++) {
            json_object *entry = json_object_array_get_idx(list, i);
            std::string id = get_string(entry, "id");
            std::string type = get_string(entry, "type");
            std::string color = toPrinterColor(get_string(entry, "color"));
            int boxId = get_int(entry, "boxId", -1);
            int materialId = get_int(entry, "materialId", -1);
            std::string slot = BoxInfo::toText(boxId) + Reel::toLetter(materialId);
            if (id.size() && slot.size()) {
                if (result.size()) {
                    result += " ";
                }
                result += id + "=" + slot;
            }
        }
        return result;
    }

    json_object *getFilaments()
    {
        std::vector<std::string> colorList = split(colors, ";", false);
        std::vector<std::string> typeList = split(types, ";", false);
        std::vector<std::string> matches = split(match, " ", true);
        if (!colorList.size() || colorList.size() != typeList.size()) {
            logcImpl(1, "DataManager/multiColor/idConversion.h:197", "no color list or types size not match");
            return NULL;
        }
        if (!matches.size()) {
            logcImpl(1, "DataManager/multiColor/idConversion.h:203", "no matchs");
            return NULL;
        }
        json_object *result = json_object_new_array();
        for (size_t i = 0; i < matches.size(); i++) {
            std::vector<std::string> pair = split(matches[i], "=", false);
            if (pair.size() == 2) {
                int tool = toTool(pair[0]);
                if (tool != -1 && tool < (int)colorList.size()) {
                    json_object *filament = json_object_new_object();
                    addJson(filament, "id", pair[0]);
                    addJson(filament, "type", typeList[tool]);
                    addJson(filament, "color", toPrinterColor(colorList[tool]));
                    if (pair[1].size() == 3) {
                        int boxId = BoxInfo::toId(pair[1].substr(0, 2));
                        int materialId = Reel::toId(pair[1].substr(2));
                        addJson(filament, "boxId", boxId);
                        addJson(filament, "materialId", materialId);
                    }
                    json_object_array_add(result, filament);
                }
            }
        }
        if (!json_object_array_length(result)) {
            json_object_put(result);
            result = NULL;
        }
        return result;
    }

private:
    int slots = 4;                                /* of a box */
    std::map<std::string, std::string> ids;       /* never used */
    std::map<std::string, std::string> filaments; /* never used */
    std::string colors;                           /* one for each tool, with ; between them */
    std::string types;
    std::string match;
    json_object *info;
    json_object *parsed; /* the file's entry in info */
    std::string infoFile;
};

#endif
