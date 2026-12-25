/* One CFS box and its slots: master-server 1.1.8.0's Control/MultiColor/box.cpp, 1:1 reference. GPLv3. */
#include "box.hpp"

#include <stdio.h>
#include <string.h>
#include <json-c/json.h>

#include "JsonSet.hpp"
#include "colorMatch.hpp"
#include "logc.h"
#include "stringUtil.hpp"
#include "binMaterial.hpp"
#include "modifyFile.hpp"
#include "open_contracts.hpp"
#include "rfidMaterial.hpp"

static void copyString(char *dst, size_t size, const std::string &src)
{
    if (dst == NULL || size == 0)
        return;
    if (src.empty())
        *dst = '\0';
    else
        snprintf(dst, size, "%s", src.c_str());
}

static int toRfid(filament::rfidState rfid)
{
    switch (rfid) {
    case filament::RFID_STATE_0:
        return 0;
    case filament::RFID_STATE_1:
        return 1;
    case filament::RFID_STATE_2:
        return 2;
    case filament::RFID_STATE_3:
        return 3;
    case filament::RFID_STATE_4:
        return 4;
    default:
        return 0;
    }
}

static int toEditStatus(filament::editState status)
{
    switch (status) {
    case filament::EDIT_STATE_0:
        return 0;
    case filament::EDIT_STATE_1:
        return 1;
    case filament::EDIT_STATE_2:
        return 2;
    default:
        return 2;
    }
}

static void fillSlotInfo(const filament &f, BoxSlotInfo *info, int selected)
{
    if (info == NULL)
        return;
    memset(info, 0, sizeof(BoxSlotInfo));
    info->selected = selected;
    info->editStatus = toEditStatus(f.editStatus);
    copyString(info->filamentId, sizeof(info->filamentId), f.filamentId);
    copyString(info->name, sizeof(info->name), f.name);
    copyString(info->materialType, sizeof(info->materialType), f.materialType);
    copyString(info->brand, sizeof(info->brand), f.brand);
    copyString(info->color, sizeof(info->color), f.color);
    copyString(info->pressure, sizeof(info->pressure), f.pressure);
    copyString(info->maxVSpeed, sizeof(info->maxVSpeed), f.maxVSpeed);
    info->minTemp = f.minTemp;
    info->maxTemp = f.maxTemp;
    info->rfid = toRfid(f.rfid);
    copyString(info->remainLen, sizeof(info->remainLen), f.remainLen);
}

static void uuidToString(json_object *uuid, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    *out = '\0';
    if (uuid == NULL || !json_object_is_type(uuid, json_type_array))
        return;
    size_t len = snprintf(out, size, "uuid_");
    int count = json_object_array_length(uuid);
    for (int i = 0; i < count; i++) {
        json_object *item = json_object_array_get_idx(uuid, i);
        if (item == NULL || !json_object_is_type(item, json_type_int))
            continue;
        if (size <= len + 2)
            break;
        int n = snprintf(out + len, size - len, "%02X", json_object_get_int(item) & 0xff);
        if (n < 1)
            break;
        len += n;
    }
    if (len < 6)
        *out = '\0';
}

box::box(const std::string &id)
{
    name = id;
    measuringWheel = 0;
    uuid = NULL;
    materialBinStatus = NULL;
    ac = 0;
    refresh = false;
}

box::~box()
{
    if (uuid != NULL)
        json_object_put(uuid);
    uuid = NULL;
    if (materialBinStatus != NULL)
        json_object_put(materialBinStatus);
    materialBinStatus = NULL;
    for (std::map<std::string, slot *>::iterator it = slots.begin(); it != slots.end(); it++)
        delete it->second;
}

void box::parse(json_object *obj)
{
    if (obj == NULL)
        return;
    bool matchDirty = false;
    int index = stringToInt(name.substr(1), 0);
    std::string prevState = state;
    std::string newState = get_string(obj, "state");
    if (newState != state) {
        state = newState;
        refresh = true;
    }
    bool refreshed = false;
    filamentName = get_string(obj, "filament");
    temperature = get_string(obj, "temperature");
    dryAndHumidity = get_string(obj, "dry_and_humidity");
    filamentDetected = get_string(obj, "filament_detected");
    measuringWheel = get_double(obj, "measuring_wheel", 0);
    version = get_string(obj, "version");
    sn = get_string(obj, "sn");
    type = get_string(obj, "type");
    ac = get_int(obj, "ac", 0);
    if (materialBinStatus != NULL)
        json_object_put(materialBinStatus);
    materialBinStatus = get_array(obj, "material_bin_status");
    if (materialBinStatus != NULL)
        json_object_get(binMaterialMap::getInstance()->apply(name, materialBinStatus));
    if (uuid != NULL)
        json_object_put(uuid);
    uuid = get_array(obj, "uuid");
    if (uuid != NULL)
        uuid = json_object_get(uuid);
    char uuidText[0x30] = {0};
    uuidToString(uuid, uuidText, sizeof(uuidText));
    if (0 < index && index < 5)
        cfs_box_status_changed(index, prevState.c_str(), state.c_str(), sn.c_str(), version.c_str(), type.c_str(),
                               uuidText[0] == '\0' ? NULL : uuidText);
    if (materialBinStatus != NULL && state == "connect") {
        if (0 < index && index < 5) {
            cfs_box_info_set(index, sn.c_str(), version.c_str(), type.c_str(), uuidText[0] == '\0' ? NULL : uuidText);
            int count = json_object_array_length(materialBinStatus);
            for (int i = 0; i < count; i++) {
                json_object *bin = json_object_array_get_idx(materialBinStatus, i);
                if (bin == NULL)
                    continue;
                int num = get_int(bin, "num", 0);
                if (num != 1 && num != 2)
                    continue;
                int report[12];
                memset(report, 0, sizeof(report));
                report[0] = num;
                report[1] = get_int(bin, "mode", 0);
                report[2] = get_int(bin, "target_temp", 0);
                report[3] = get_int(bin, "temperature", 0);
                report[4] = get_int(bin, "dry_and_humidity", 0);
                report[5] = get_int(bin, "total_time", 0);
                report[6] = get_int(bin, "left_time", 0);
                report[7] = get_int(bin, "progress", 0);
                report[8] = get_int(bin, "auto_dry_enable", 0);
                report[9] = get_int(bin, "auto_humidity_enable", 0);
                report[10] = get_int(bin, "humidity_fan_on", 0);
                report[11] = get_int(bin, "reason", 0);
                cfs_drying_report(index, report);
            }
        }
    }
    if (state == "connect") {
        if (filamentName != "None")
            EmptyPrintDetectSetBoxId(index);
        else if (EmptyPrintDetectGetBoxId() == -1)
            EmptyPrintDetectSetBoxId(index);
        json_object *venders = get_array(obj, "vender");
        json_object *remains = get_array(obj, "remain_len");
        json_object *changes = get_array(obj, "change_color_num");
        slotRfidScrap = get_string(obj, "slot_rfid_scrap");
        int scrapBits = 0;
        if (slotRfidScrap.size() != 0)
            scrapBits = stringToInt(slotRfidScrap, 0);
        if (venders != NULL && remains != NULL && changes != NULL) {
            int count = json_object_array_length(venders);
            if (count != 0 && json_object_array_length(remains) == (size_t)count &&
                json_object_array_length(changes) == (size_t)count) {
                for (int i = 0; i < count; i++) {
                    std::string letter(1, (char)i + 'A');
                    std::map<std::string, slot *>::iterator it = slots.find(letter);
                    if (it == slots.end())
                        slots[letter] = new slot(letter, name);
                    BoxSlotInfo before;
                    memset(&before, 0, sizeof(before));
                    int selected = filamentName.size() == 1 && filamentName[0] == letter[0];
                    fillSlotInfo(slots[letter]->material, &before, selected);
                    std::string vender = jsonToString(json_object_array_get_idx(venders, i));
                    std::string remain = jsonToString(json_object_array_get_idx(remains, i));
                    std::string change = jsonToString(json_object_array_get_idx(changes, i));
                    int changed = slots[letter]->update(vender, remain, change, (1 << i) & scrapBits, "", "");
                    if (0 < index && index < 5) {
                        BoxSlotInfo after;
                        fillSlotInfo(slots[letter]->material, &after, selected);
                        cfs_slot_changed(index, i, &before, &after);
                    }
                    if (refresh) {
                        matchDirty = true;
                        filament f = slots[letter]->material;
                        if (f.rfid == filament::RFID_STATE_2 ||
                            (f.rfid == filament::RFID_STATE_1 && f.editStatus == filament::EDIT_STATE_1))
                            colorMatch::getInstance()->add(name + letter, f.color, f.materialType, false);
                        else
                            colorMatch::getInstance()->remove(name + letter);
                        refreshed = true;
                    } else if (changed == 1) {
                        matchDirty = true;
                        filament f = slots[letter]->material;
                        colorMatch::getInstance()->add(name + letter, f.color, f.materialType, false);
                    } else if (changed == 2) {
                        if (colorMatch::getInstance()->remove(name + letter))
                            matchDirty = true;
                    }
                }
            }
        }
    } else if (colorMatch::getInstance()->removeBox(name)) {
        matchDirty = true;
    }
    if (matchDirty)
        colorMatch::getInstance()->setDirty();
    EmptyPrintDetectSetMileage(index, measuringWheel);
    if (refreshed)
        refresh = false;
}

json_object *box::toJson()
{
    json_object *obj = json_object_new_object();
    set_string(obj, "boxID", name);
    set_string(obj, "state", state);
    set_string(obj, "filament", filamentName);
    set_string(obj, "version", version);
    set_string(obj, "sn", sn);
    if (state == "connect") {
        set_string(obj, "temperature", temperature);
        set_string(obj, "dry_and_humidity", dryAndHumidity);
        set_string(obj, "type", type);
        set_int(obj, "ac", ac);
        if (uuid != NULL)
            set_object(obj, "uuid", json_object_get(uuid));
        if (materialBinStatus != NULL)
            set_object(obj, "material_bin_status", json_object_get(materialBinStatus));
        json_object *list = json_object_new_array();
        set_object(obj, "list", list);
        for (std::map<std::string, slot *>::iterator it = slots.begin(); it != slots.end(); it++)
            json_object_array_add(list, it->second->toJson());
    }
    return obj;
}

bool box::modifySlot(const std::string &letter, json_object *obj)
{
    if (obj == NULL)
        return false;
    std::map<std::string, slot *>::iterator it = slots.find(letter);
    if (it != slots.end()) {
        int index = stringToInt(name.substr(1), 0);
        int slotIndex = letter.size() == 1 && letter[0] > '@' && letter[0] < 'E' ? letter[0] - 'A' : -1;
        BoxSlotInfo before;
        memset(&before, 0, sizeof(before));
        if (0 < index && index < 5 && slotIndex >= 0) {
            int selected = filamentName.size() == 1 && filamentName[0] == letter[0];
            fillSlotInfo(it->second->material, &before, selected);
        }
        it->second->modify(obj);
        saveModifyFile(name, letter, it->second->material);
        filament f = it->second->material;
        colorMatch::getInstance()->add(name + letter, f.color, f.materialType, false);
        colorMatch::getInstance()->setDirty();
        if (0 < index && index < 5 && slotIndex >= 0) {
            int selected = filamentName.size() == 1 && filamentName[0] == letter[0];
            BoxSlotInfo after;
            fillSlotInfo(f, &after, selected);
            cfs_slot_changed(index, slotIndex, &before, &after);
        }
        return true;
    }
    return false;
}

bool box::getSlotInfo(const std::string &letter, BoxSlotInfo *info)
{
    if (info == NULL)
        return false;
    std::map<std::string, slot *>::iterator it = slots.find(letter);
    if (it == slots.end())
        return false;
    int selected = filamentName.size() == 1 && filamentName[0] == letter[0];
    fillSlotInfo(it->second->material, info, selected);
    return info->materialType[0] != '\0' || info->color[0] != '\0' || info->filamentId[0] != '\0';
}

void box::loadSlots(json_object *list)
{
    if (list == NULL)
        return;
    bool matchDirty = false;
    int index = stringToInt(name.substr(1), 0);
    int count = json_object_array_length(list);
    for (int i = 0; i < count; i++) {
        json_object *item = json_object_array_get_idx(list, i);
        if (item != NULL) {
            std::string id = get_string(item, "materialID");
            if (id.empty())
                id = std::string(1, (char)i + 'A');
            slots[id] = new slot(id, name);
            slots[id]->material.parse(item);
            if (0 < index && index < 5 && id.size() == 1 && id[0] >= 'A' && id[0] <= 'D') {
                BoxSlotInfo before;
                memset(&before, 0, sizeof(before));
                int selected = filamentName.size() == 1 && filamentName[0] == id[0];
                BoxSlotInfo after;
                fillSlotInfo(slots[id]->material, &after, selected);
                cfs_slot_changed(index, id[0] - 'A', &before, &after);
            }
            filament f = slots[id]->material;
            if (f.color.size() != 0 && f.materialType.size() != 0 &&
                (f.rfid == filament::RFID_STATE_1 || f.rfid == filament::RFID_STATE_2)) {
                matchDirty = true;
                colorMatch::getInstance()->add(name + id, f.color, f.materialType, false);
            }
        }
    }
    if (matchDirty)
        colorMatch::getInstance()->setDirty();
}

void box::dump()
{
    logcImpl(1, "Control/MultiColor/box.cpp:388",
             "boxId: %s, state: %s, filament: %s, temperature: %s, dry_and_humidity: %s, filament_detected: %s, "
             "measuring_wheel: %f, version: %s, sn: %s\n",
             name.c_str(), state.c_str(), filamentName.c_str(), temperature.c_str(), dryAndHumidity.c_str(),
             filamentDetected.c_str(), measuringWheel, version.c_str(), sn.c_str());
    for (std::map<std::string, slot *>::iterator it = slots.begin(); it != slots.end(); it++)
        it->second->dump();
}
