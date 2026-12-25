/* Before a print goes on after a power cut: is the CFS of every colour still there? The print start calls it. It reads
 * three JSON files (the file list, the colour map, the material boxes) and keeps nothing. GPLv3. */
#include "powerLossPrepare.h"

#include <string>
#include <vector>
#include <iostream>

#include "JsonGet.hpp"
#include "logc.h"

#define FILE_LIST_FOLDER 4

static std::vector<std::string> SplitText(std::string text, std::string separator, bool skipEmpty)
{
    int at = 0;
    std::vector<std::string> parts;
    if (text.size() == 0)
        return parts;
    while (true) {
        size_t next = text.find(separator, at);
        if (next == std::string::npos) {
            std::string part = text.substr(at);
            if (!skipEmpty || part.size())
                parts.push_back(part);
            break;
        }
        std::string part = text.substr(at, next - at);
        if (!skipEmpty || part.size())
            parts.push_back(part);
        at = next + separator.size();
    }
    return parts;
}

static const int SLOTS = 4; /* in one CFS unit */

/* 0 is "T1A", 4 is "T2A" */
static std::string SlotName(int index)
{
    return "T" + std::to_string(index / SLOTS + 1) + std::string(1, 'A' + index % SLOTS);
}

/* "red;;blue" gives the names of the used colours, T1A and T1C. */
static std::vector<std::string> SlotsOfColors(const std::string &colors)
{
    std::vector<std::string> names = SplitText(colors, ";", false);
    std::vector<std::string> slots;
    for (size_t i = 0; i < names.size(); i++) {
        if (names[i].size() == 0)
            continue;
        slots.push_back(SlotName(i));
    }
    return slots;
}

std::string PowerLossColorsInList(const std::string &filePath, json_object *list)
{
    std::string colors;
    if (list == NULL)
        return colors;
    for (unsigned int i = 0; i < json_object_array_length(list); i++) {
        json_object *item = json_object_array_get_idx(list, i);
        if (get_int(item, "type", 0) == FILE_LIST_FOLDER) {
            colors = PowerLossColorsInList(filePath, get_array(item, "file"));
            if (colors.length())
                return colors;
        } else if (get_string(item, "path") == filePath) {
            colors = get_string(item, "materialColors");
            break;
        }
    }
    return colors;
}

std::string PowerLossColorsOfFile(const std::string &filePath, const std::string &fileInfoPath)
{
    std::string colors;
    json_object *list = json_object_from_file(fileInfoPath.c_str());
    if (list == NULL)
        return colors;
    if (json_object_is_type(list, json_type_array))
        colors = PowerLossColorsInList(filePath, list);
    json_object_put(list);
    return colors;
}

/* Stock carries it with no caller. */
bool PowerLossGetSlotMap(json_object **map, const std::string &tnDataPath)
{
    bool enabled = false;
    json_object *data = json_object_from_file(tnDataPath.c_str());
    if (data == NULL)
        return enabled;
    int enable = get_int(data, "enable", -1);
    if (enable == 1) {
        enabled = true;
        json_object *found = get_object(data, "tnn_map");
        if (found != NULL)
            *map = json_object_get(found);
        else
            logcImpl(1, "Control/powerLossPrepare.cpp:107", "not find tnn_map\n");
    }
    json_object_put(data);
    return enabled;
}

/* Stock carries it with no caller. */
bool PowerLossSlotHasRfid(const std::string &slot, json_object *boxes)
{
    bool hasRfid = false;
    if (slot.size() != 3)
        return hasRfid;
    std::string boxId = slot.substr(0, 2);
    std::string materialId = slot.substr(2, 1);
    for (unsigned int i = 0; i < json_object_array_length(boxes); i++) {
        json_object *box = json_object_array_get_idx(boxes, i);
        if (get_string(box, "boxID") == boxId) {
            if (get_string(box, "state") == "connect") {
                json_object *list = get_array(box, "list");
                if (list != NULL) {
                    for (unsigned int j = 0; j < json_object_array_length(list); j++) {
                        json_object *material = json_object_array_get_idx(list, j);
                        if (get_string(material, "materialId") == materialId) {
                            int rfid = get_int(material, "rfid", 0);
                            logcImpl(1, "Control/powerLossPrepare.cpp:135", "find %s,rfid:%d\n", slot.c_str(), rfid);
                            if (rfid > 0)
                                hasRfid = true;
                            break;
                        }
                    }
                }
            }
            break;
        }
    }
    return hasRfid;
}

bool PowerLossBoxIsConnected(const std::string &slot, json_object *boxes)
{
    bool connected = false;
    if (slot.size() != 3)
        return connected;
    std::string boxId = slot.substr(0, 2);
    for (unsigned int i = 0; i < json_object_array_length(boxes); i++) {
        json_object *box = json_object_array_get_idx(boxes, i);
        if (get_string(box, "boxID") == boxId && get_string(box, "state") == "connect") {
            connected = true;
            break;
        }
    }
    return connected;
}

int PowerLossCheckMaterials(const char *filePath, const char *fileInfoPath, const char *tnDataPath,
                            const char *materialPath)
{
    int ret = 0;
    json_object *data = json_object_from_file(tnDataPath);
    if (data == NULL)
        return ret;
    int enable = get_int(data, "enable", -1);
    logcImpl(1, "Control/powerLossPrepare.cpp:173", "enable:%d\n", enable);
    if (enable == 1) {
        json_object *material = json_object_from_file(materialPath);
        json_object *boxes = get_array(get_object(material, "Material"), "info");
        json_object *map = get_object(data, "tnn_map");
        if (map != NULL && boxes != NULL) {
            ret = 1;
            std::string colors = PowerLossColorsOfFile(filePath, fileInfoPath);
            logcImpl(1, "Control/powerLossPrepare.cpp:183", "color:%s\n", colors.c_str());
            std::vector<std::string> slots = SlotsOfColors(colors);
            if (slots.size() == 0)
                slots.push_back("T1A");
            for (std::string &color : slots) {
                std::string slot = get_string(map, color.c_str());
                if (slot.size()) {
                    if (!PowerLossBoxIsConnected(slot, boxes)) {
                        ret = -1;
                        logcImpl(1, "Control/powerLossPrepare.cpp:194", "not find color:%s ,material:%s, in basedata\n",
                                 color.c_str(), slot.c_str());
                        break;
                    }
                } else {
                    ret = -1;
                    logcImpl(1, "Control/powerLossPrepare.cpp:201", "not find color index:%s\n", color.c_str());
                    break;
                }
            }
        } else {
            ret = -1;
            logcImpl(1, "Control/powerLossPrepare.cpp:209", "not find tnn_map\n");
        }
        if (material != NULL)
            json_object_put(material);
    }
    json_object_put(data);
    return ret;
}
