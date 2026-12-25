/* The CFS material model: master-server 1.1.8.0's Control/MultiColor/boxList.cpp, 1:1 reference. GPLv3. */
#include "boxList.hpp"

#include <stdio.h>
#include <string.h>
#include <json-c/json.h>
#include <vector>

#include "JsonSet.hpp"
#include "MaterialDetect.h"
#include "colorMatch.hpp"
#include "logc.h"
#include "modifyFile.hpp"
#include "open_contracts.hpp"
#include "stringUtil.hpp"

int getJsonInt(json_object *obj, int value);

inline json_object *filterMap(const std::string &names, json_object *map)
{
    json_object *result = json_object_new_object();
    if (map == NULL)
        return result;
    std::vector<std::string> list = split(names, ";", false);
    for (int i = 0; (size_t)i < list.size(); i++) {
        if (list[i].size() == 0)
            continue;
        std::string key = slotName(i);
        json_object *value = json_object_object_get(map, key.c_str());
        if (value == NULL)
            continue;
        set_object(result, key, json_object_get(value));
    }
    return result;
}

boxList::boxList()
{
    filament = 0;
    state = "";
    autoRefill = 0;
    enable = 0;
    filamentUseup = 0;
    sameMaterial = NULL;
    tnnMap = NULL;
    map = NULL;
}

boxList::~boxList()
{
    for (std::map<std::string, box *>::iterator it = boxes.begin(); it != boxes.end(); it++)
        delete it->second;
    if (tnnMap != NULL) {
        json_object_put(tnnMap);
        tnnMap = NULL;
    }
    if (sameMaterial != NULL) {
        json_object_put(sameMaterial);
        sameMaterial = NULL;
    }
    if (map != NULL) {
        json_object_put(map);
        map = NULL;
    }
}

void boxList::parseBox(const std::string &id, json_object *obj)
{
    if (obj == NULL)
        return;
    std::string boxState = get_string(obj, "state");
    if (boxState == "")
        return;
    std::lock_guard<std::mutex> lock(mutex);
    std::map<std::string, box *>::iterator it = boxes.find(id);
    if (it == boxes.end()) {
        boxes[id] = new box(id);
        boxes[id]->parse(obj);
    } else {
        it->second->parse(obj);
    }
}

void boxList::parse(json_object *obj)
{
    if (obj == NULL)
        return;
    int useup = -1;
    json_object_object_foreach(obj, key, val) {
        if (strcmp(key, "filament") == 0) {
            filament = getJsonInt(val, 1);
            logcImpl(1, "Control/MultiColor/boxList.cpp:87", "box_object; filament = %d", filament);
            if (filament == 1)
                MaterialDetectSetBoxStatus(1);
            else
                MaterialDetectSetBoxStatus(0);
        } else if (strcmp(key, "state") == 0) {
            state = jsonToString(val);
            logcImpl(1, "Control/MultiColor/boxList.cpp:94", "box_object; state = %s\n", state.c_str());
        } else if (strcmp(key, "auto_refill") == 0) {
            autoRefill = getJsonInt(val, 0);
            logcImpl(1, "Control/MultiColor/boxList.cpp:99", "box_object; auto_refill = %d\n", autoRefill);
        } else if (strcmp(key, "same_material") == 0) {
            if (sameMaterial != NULL)
                json_object_put(sameMaterial);
            sameMaterial = json_object_get(val);
        } else if (strcmp(key, "enable") == 0) {
            enable = getJsonInt(val, 0);
            logcImpl(1, "Control/MultiColor/boxList.cpp:112", "box_object; enable = %d\n", enable);
            if (enable != 0)
                MaterialDetectSetBoxEnable(true);
            else
                MaterialDetectSetBoxEnable(false);
        } else if (strcmp(key, "map") == 0) {
            if (map != NULL)
                json_object_put(map);
            map = json_object_get(val);
            if (tnnMap != NULL)
                json_object_put(tnnMap);
            std::string names((char *)ShareStateGetPrintInfo() + 0x3644);
            tnnMap = filterMap(names, val);
        } else if (strcmp(key, "filament_useup") == 0) {
            filamentUseup = getJsonInt(val, 0);
            EmptyPrintDetectSetUseUp(filamentUseup == 1);
            useup = filamentUseup;
            logcImpl(1, "Control/MultiColor/boxList.cpp:141", "box_object; filament_useup = %d\n", filamentUseup);
        } else if (strstr(key, "T") != NULL) {
            parseBox(std::string(key), val);
        }
    }
    if (useup == 1)
        cfs_slots_report_all();
}

void boxList::parseRack(json_object *obj)
{
    if (obj == NULL)
        return;
    rack.parse(obj);
}

json_object *boxList::toJson()
{
    std::lock_guard<std::mutex> lock(mutex);
    json_object *root = json_object_new_object();
    set_object(root, "rackMaterial", rack.toJson());
    json_object *material = json_object_new_object();
    set_object(root, "Material", material);
    set_string(material, "state", state);
    set_int(material, "filament", filament);
    set_int(material, "auto_refill", autoRefill);
    if (sameMaterial != NULL)
        set_object(material, "same_material", json_object_get(sameMaterial));
    set_int(material, "enable", enable);
    if (tnnMap != NULL)
        set_object(material, "tnn_map", json_object_get(tnnMap));
    json_object *info = json_object_new_array();
    set_object(material, "info", info);
    for (std::map<std::string, box *>::iterator it = boxes.begin(); it != boxes.end(); it++)
        json_object_array_add(info, it->second->toJson());
    return root;
}

void boxList::modify(json_object *param)
{
    logcImpl(1, "Control/MultiColor/boxList.cpp:188", "boxList: modify param = %s\n", json_object_to_json_string(param));
    std::lock_guard<std::mutex> lock(mutex);
    if (param == NULL)
        return;
    json_object *rackObj = get_object(param, "rackMaterial");
    if (rackObj != NULL) {
        rack.modify(rackObj);
        getRackInfo();
    }
    json_object *material = get_object(param, "Material");
    if (material != NULL) {
        std::string boxID = get_string(material, "boxID");
        std::string materialId = get_string(material, "materialId");
        std::map<std::string, box *>::iterator it = boxes.find(boxID);
        if (it != boxes.end()) {
            if (it->second->modifySlot(materialId, material)) {
                int index = stringToInt(boxID.substr(1), 0);
                std::string color = get_string(material, "color");
                if (color.empty() != true)
                    color = color.substr(1);
                std::string filamentId = get_string(material, "filamentId");
                sendModifyScript(index, materialId, color, filamentId);
            }
        }
    }
}

void boxList::loadModifyFile()
{
    std::lock_guard<std::mutex> lock(mutex);
    json_object *root = readModifyFile();
    if (root == NULL)
        return;
    logcImpl(1, "Control/MultiColor/boxList.cpp:222", "loadModifyFile %s", json_object_to_json_string(root));
    json_object *rackObj = get_object(root, "rackMaterial");
    if (rackObj != NULL)
        rack.filament::parse(rackObj);
    json_object *list = get_array(root, "Material");
    if (list != NULL) {
        for (int i = 0; (size_t)i < json_object_array_length(list); i++) {
            json_object *item = json_object_array_get_idx(list, i);
            if (item != NULL) {
                std::string boxID = get_string(item, "boxID");
                boxes[boxID] = new box(boxID);
                json_object *slots = get_array(item, "list");
                if (slots != NULL)
                    boxes[boxID]->loadSlots(slots);
            }
        }
    }
    json_object_put(root);
    logcImpl(1, "Control/MultiColor/boxList.cpp:245", "loadModifyFile end\n");
}

void boxList::getRackInfo()
{
    char script[256];
    memset(script, 0, sizeof(script));
    if (rack.brand.empty() || rack.name.empty() || rack.color.empty())
        strcat(script, "FILAMENT_RACK_MODIFY");
    else
        snprintf(script, sizeof(script), "FILAMENT_RACK_MODIFY COLOR_VALUE=%s MATERIAL_TYPE=%s",
                 rack.color.substr(1).c_str(), rack.filamentId.c_str());
    logcImpl(1, "Control/MultiColor/boxList.cpp:258", "klipperGetRackInfo %s\n", script);
    json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(script));
    /* PrintControl.h takes char *; 0xa9e0c only copies it (json_object_new_string). */
    PrintControlQueueRequest(const_cast<char *>("gcode/script"), params, 0x7f2, 0);
}

void boxList::sendModifyScript(int addr, const std::string &num, const std::string &color,
                               const std::string &filamentId)
{
    char script[256];
    memset(script, 0, sizeof(script));
    snprintf(script, sizeof(script), "BOX_MODIFY_TN_DATA ADDR=%d NUM=%s PART=color_value DATA=%s\n", addr,
             num.c_str(), color.c_str());
    snprintf(script + strlen(script), sizeof(script) - strlen(script),
             "BOX_MODIFY_TN_DATA ADDR=%d NUM=%s PART=material_type DATA=%s", addr, num.c_str(), filamentId.c_str());
    strcat(script, "\nBOX_UPDATE_SAME_MATERIAL_LIST");
    logcImpl(1, "Control/MultiColor/boxList.cpp:272", "klipperGetModifyInfo %s\n", script);
    json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(script));
    PrintControlQueueRequest(const_cast<char *>("gcode/script"), params, 0x7f2, 0);
}

void boxList::updateTnnMap()
{
    if (tnnMap != NULL) {
        json_object *filtered = filterMap(std::string((char *)ShareStateGetPrintInfo() + 0x3644), map);
        json_object_put(tnnMap);
        tnnMap = filtered;
    }
}

bool boxList::setSelected(bool selected)
{
    logcImpl(1, "Control/MultiColor/boxList.cpp:290", "setSelected %d\n", selected);
    return rack.setSelected(selected);
}

bool boxList::getSlotInfo(unsigned char boxIndex, int slotIndex, BoxSlotInfo *info)
{
    if (info == NULL || boxIndex == 0 || boxIndex > 4 || slotIndex < 0 || slotIndex > 3)
        return false;
    std::lock_guard<std::mutex> lock(mutex);
    char name[4];
    snprintf(name, sizeof(name), "T%u", boxIndex);
    std::map<std::string, box *>::iterator it = boxes.find(std::string(name));
    if (it == boxes.end())
        return false;
    char letter[2] = {(char)(slotIndex + 'A'), '\0'};
    return it->second->getSlotInfo(letter, info);
}

void boxList::dump()
{
    logcImpl(1, "Control/MultiColor/boxList.cpp:313", "boxList: start >>>>>>>>>>>>>\n");
    logcImpl(1, "Control/MultiColor/boxList.cpp:315",
             "boxList: flagment = %d, state = %s, autofill = %d, enable = %d, useup = %d\n", filament, state.c_str(),
             autoRefill, enable, filamentUseup);
    if (sameMaterial != NULL)
        logcImpl(1, "Control/MultiColor/boxList.cpp:316", "sameMaterial = %s\n", json_object_to_json_string(sameMaterial));
    if (tnnMap != NULL)
        logcImpl(1, "Control/MultiColor/boxList.cpp:317", "materialMap = %s\n", json_object_to_json_string(tnnMap));
    for (std::map<std::string, box *>::iterator it = boxes.begin(); it != boxes.end(); it++)
        it->second->dump();
    logcImpl(1, "Control/MultiColor/boxList.cpp:323", "boxList: end >>>>>>>>>>>>>\n");
}

int getJsonInt(json_object *obj, int value)
{
    if (obj != NULL && json_object_is_type(obj, json_type_int))
        return json_object_get_int(obj);
    return value;
}
