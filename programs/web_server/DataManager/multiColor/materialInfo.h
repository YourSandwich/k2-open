/* The filament on the rack and in the slots of the CFS boxes: read from master-server's JSON, written for the page.
 * web-server 1.1.8.0's DataManager/multiColor/materialInfo.h, inline from 0x91880. Names are ours. GPLv3. */
#ifndef MATERIAL_INFO_H
#define MATERIAL_INFO_H

#include <ctype.h>
#include <json-c/json.h>

#include <algorithm>
#include <map>
#include <memory>
#include <string>

#include "JsonUtil.hpp"

#include <mutex>

#include "DataManager/AttributeProc.h"
#include "Server/WebSocket.h"
#include "common.h"
#include "logc.h"

#define RFID_READ 2 /* the reel's own tag was read */

/* A JSON value with its count kept; empty without one. */
class JsonRef {
public:
    JsonRef(json_object *value)
    {
        m_json = NULL;
        if (value) {
            m_json = json_object_get(value);
        }
    }

    ~JsonRef()
    {
        if (m_json) {
            json_object_put(m_json);
        }
    }

    JsonRef &operator=(JsonRef &&other)
    {
        if (this == &other) {
            return *this;
        }
        if (m_json) {
            json_object_put(m_json);
        }
        m_json = other.m_json;
        other.m_json = NULL;
        return *this;
    }

    void set(json_object *value)
    {
        *this = JsonRef(value);
    }

    operator bool() const
    {
        return m_json != NULL;
    }

    json_object *get() const
    {
        return m_json;
    }

private:
    json_object *m_json;
};

/* #RRGGBB or #FFRRGGBB to #0rrggbb */
inline std::string toPrinterColor(const std::string &color)
{
    std::string result(color);
    int length = result.size();
    switch (length) {
    case 7:
        result.insert(1, "0");
        break;
    case 9:
        result.erase(1, 2);
        result.insert(1, "0");
        break;
    default:
        break;
    }
    std::transform(result.begin(), result.end(), result.begin(), ::tolower);
    return result;
}

/* One reel. */
class Reel {
public:
    Reel()
    {
        boxId = 0;
        id = 0;
        percent = 0;
        rfid = 0;
        selected = 0;
        minTemp = 0;
        maxTemp = 0;
        editStatus = 0;
        remaining = 0;
        scrap = 0;
    }

    /* A slot's letter: "A" is 0. */
    static int toId(const std::string &letter)
    {
        if (letter.size() != 1) {
            return 0;
        }
        return letter[0] - 'A';
    }

    static std::string toLetter(const int &id)
    {
        return std::string(1, id + 'A');
    }

    /* The filament left on a reel with a tag, in percent. */
    int readPercent(json_object *info)
    {
        int left = 100;
        std::string remainLen = get_string(info, "remainLen");
        if (remainLen.size() && isdigit(remainLen[0])) {
            left = std::stod(remainLen);
            if (left > 100) {
                left = 100;
            }
            if (left < 0) {
                left = 0;
            }
            std::string filamentLen = get_string(info, "filamentLen");
            if (filamentLen.size() && isdigit(filamentLen[0])) {
                remaining = std::stod(filamentLen) * 1000.0 * left / 100.0;
            }
        }
        return left;
    }

    /* Takes what changes during a print and sends it to the page when it differs. */
    void updateState(int isSelected, json_object *info)
    {
        json_object *state = NULL;
        int left = 100;
        int newRfid = get_int(info, "rfid", 0);
        scrap = get_int(info, "scrap", 0);
        if (newRfid == RFID_READ) {
            left = readPercent(info);
        }
        int newEditStatus = get_int(info, "editStatus", 0);
        if (isSelected != selected || newRfid != rfid || left != percent || newEditStatus != editStatus) {
            selected = isSelected;
            rfid = newRfid;
            percent = left;
            editStatus = newEditStatus;
            json_object *root = json_object_new_object();
            state = json_object_new_object();
            addJson(state, "boxId", boxId);
            addJson(state, "materialId", id);
            addJson(state, "percent", percent);
            if (remaining > 0.1) {
                addJson(state, "remaining_length", remaining);
            }
            addJson(state, "state", rfid);
            addJson(state, "scrap", scrap);
            addJson(state, "selected", selected);
            addJson(state, "editStatus", editStatus);
            addJson(root, "materialState", state);
            std::string text = json_object_to_json_string(root);
            WebSocket::GetInstance()->sendAll(text);
            logcImpl(1, "DataManager/multiColor/materialInfo.h:142", "materialState:%s", text.c_str());
            json_object_put(root);
        }
    }

    void setFilamentId(json_object *info)
    {
        filamentId = get_string(info, "filamentId");
        if (filamentId == "None") {
            filamentId = "";
        } else if (filamentId.size() == 6) {
            filamentId.erase(0, 1);
        }
    }

    void set(json_object *info)
    {
        rfid = get_int(info, "rfid", 0);
        percent = 100;
        scrap = get_int(info, "scrap", 0);
        if (rfid == RFID_READ) {
            percent = readPercent(info);
        }
        editStatus = get_int(info, "editStatus", 0);
        setFilamentId(info);
        type = get_string(info, "materialType");
        if (type == "None") {
            type = "";
        }
        color = toPrinterColor(get_string(info, "color"));
        if (color == "None") {
            color = "";
        }
        brand = get_string(info, "brand");
        if (brand == "None") {
            brand = "";
        }
        name = get_string(info, "name");
        if (name == "None") {
            name = "";
        }
        pressure = get_string(info, "pressure");
        if (pressure == "None") {
            pressure = "";
        }
        diameter = get_string(info, "diameter");
        if (diameter == "None") {
            diameter = "";
        }
        minTemp = get_int(info, "minTemp", 0);
        maxTemp = get_int(info, "maxTemp", 0);
    }

    void setRack(int box, json_object *info)
    {
        boxId = box;
        id = 0;
        selected = get_bool(info, "selected", false);
        set(info);
    }

    json_object *rackToJson()
    {
        json_object *result = json_object_new_object();
        addJson(result, "id", id);
        addJson(result, "vendor", brand);
        addJson(result, "type", type);
        addJson(result, "color", color);
        addJson(result, "name", name);
        addJson(result, "minTemp", minTemp);
        addJson(result, "maxTemp", maxTemp);
        addJson(result, "selected", selected);
        if (pressure.size() && isdigit(pressure[0])) {
            addJson(result, "pressure", std::stod(pressure));
        }
        addJson(result, "percent", percent);
        addJson(result, "editStatus", editStatus);
        addJson(result, "rfid", filamentId);
        addJson(result, "state", rfid);
        if (remaining > 0.1) {
            addJson(result, "remaining_length", remaining);
        }
        return result;
    }

    void setSlot(std::string selectedId, int box, json_object *info)
    {
        boxId = box;
        std::string materialId = get_string(info, "materialId");
        selected = selectedId == materialId;
        id = toId(materialId);
        set(info);
    }

    json_object *toJson()
    {
        json_object *result = json_object_new_object();
        addJson(result, "id", id);
        addJson(result, "vendor", brand);
        addJson(result, "type", type);
        addJson(result, "name", name);
        addJson(result, "rfid", filamentId);
        addJson(result, "color", color);
        if (diameter.size() && isdigit(diameter[0])) {
            addJson(result, "diameter", std::stod(diameter));
        }
        if (length.size() && isdigit(length[0])) {
            addJson(result, "length", std::stoi(length));
        }
        addJson(result, "minTemp", minTemp);
        addJson(result, "maxTemp", maxTemp);
        if (pressure.size() && isdigit(pressure[0])) {
            addJson(result, "pressure", std::stod(pressure));
        }
        addJson(result, "percent", percent);
        addJson(result, "state", rfid);
        addJson(result, "selected", selected);
        addJson(result, "editStatus", editStatus);
        addJson(result, "scrap", scrap);
        if (remaining > 0.1) {
            addJson(result, "remaining_length", remaining);
        }
        return result;
    }

    void modify(json_object *info)
    {
        if (!info) {
            return;
        }
        setFilamentId(info);
        editStatus = get_int(info, "editStatus", 0);
        type = get_string(info, "materialType");
        if (type == "None") {
            type = "";
        }
        color = toPrinterColor(get_string(info, "color"));
        if (color == "None") {
            color = "";
        }
        brand = get_string(info, "brand");
        if (brand == "None") {
            brand = "";
        }
        name = get_string(info, "name");
        if (name == "None") {
            name = "";
        }
        minTemp = get_int(info, "minTemp", 0);
        maxTemp = get_int(info, "maxTemp", 0);
        pressure = get_string(info, "pressure");
        if (pressure == "None") {
            pressure = "";
        }
    }

    int boxId;
    int id;
    int percent;
    int rfid; /* the page's "state" */
    int selected;
    int editStatus;
    double remaining; /* mm */
    std::string filamentId;
    std::string type;
    std::string color;
    std::string brand;
    std::string name;
    std::string pressure;
    std::string diameter;
    std::string length; /* never set */
    int minTemp;
    int maxTemp;
    int scrap;
};

/* A CFS box with its reels by slot, or the rack with one. */
class BoxInfo {
public:
    void log()
    {
        logcImpl(1, "DataManager/multiColor/materialInfo.h:295", "boxId:%d,state:%d,type:%d", id, state, type);
        logcImpl(1, "DataManager/multiColor/materialInfo.h:296", "temp:%lf,humidity:%lf,dryPercent:%d", temp, humidity, dryPercent);
    }

    BoxInfo() : binStatus(NULL)
    {
        id = 0;
        state = 0;
        type = 0;
        temp = 0;
        humidity = 0;
        dryPercent = 0;
    }

    /* "T1" is 1. */
    static int toId(const std::string &text)
    {
        if (text.size() == 2) {
            return text[1] - '0';
        }
        return 0;
    }

    static std::string toText(int id)
    {
        return "T" + std::to_string(id);
    }

    void setRack(json_object *info)
    {
        id = 0;
        type = 1;
        state = get_bool(info, "selected", false) ? 1 : 0;
        if (materials.find(0) != materials.end()) {
            materials[0].setRack(id, info);
        } else {
            Reel material;
            material.setRack(id, info);
            materials[material.id] = std::move(material);
        }
    }

    /* true when the rack holds another reel than before */
    bool updateRack(json_object *info)
    {
        int isNew = 0;
        int rfid = get_int(info, "rfid", 0);
        int slot = 0;
        auto material = materials.find(slot);
        if (material != materials.end() && rfid == material->second.rfid) {
            int selected = get_bool(info, "selected", false) ? 1 : 0;
            materials[slot].updateState(selected, info);
        } else {
            Reel added;
            added.setRack(id, info);
            materials[added.id] = std::move(added);
            isNew = 1;
        }
        return isNew;
    }

    json_object *rackToJson()
    {
        json_object *result = json_object_new_object();
        addJson(result, "id", id);
        addJson(result, "state", state);
        addJson(result, "type", type);
        json_object *list = json_object_new_array();
        addJson(result, "materials", list);
        if (materials.find(0) != materials.end()) {
            json_object *material = materials[0].rackToJson();
            json_object_array_add(list, material);
        }
        return result;
    }

    void set(json_object *info)
    {
        id = toId(get_string(info, "boxID"));
        name = CfsTypeToModel(get_string(info, "type").c_str());
        ac = get_int(info, "ac", 0);
        std::string humidityText = get_string(info, "dry_and_humidity");
        if (humidityText.size() && isdigit(humidityText[0])) {
            humidity = std::stoi(humidityText);
        }
        sn = get_string(info, "sn");
        std::string tempText = get_string(info, "temperature");
        if (tempText.size() && isdigit(tempText[0])) {
            temp = std::stoi(tempText);
        }
        type = 0;
        state = get_string(info, "state") == "connect" ? 1 : 0;
        std::string selectedId = get_string(info, "filament");
        json_object *bins = get_array(info, "material_bin_status");
        if (bins) {
            binStatus.set(bins);
        }
        json_object *list = get_array(info, "list");
        if (!list) {
            return;
        }
        for (size_t i = 0; i < json_object_array_length(list); i++) {
            json_object *entry = json_object_array_get_idx(list, i);
            std::string letter = get_string(entry, "materialId");
            int slot = Reel::toId(letter);
            if (materials.find(slot) != materials.end()) {
                materials[slot].setSlot(selectedId, id, entry);
            } else {
                Reel added;
                added.setSlot(selectedId, id, entry);
                materials[added.id] = std::move(added);
            }
        }
        log();
    }

    json_object *toJson()
    {
        json_object *result = json_object_new_object();
        addJson(result, "id", id);
        addJson(result, "materialBoxName", name);
        addJson(result, "ac", ac);
        addJson(result, "state", state);
        addJson(result, "type", type);
        addJson(result, "temp", temp);
        addJson(result, "humidity", humidity);
        addJson(result, "sn", sn);
        json_object *list = json_object_new_array();
        addJson(result, "materials", list);
        for (auto material = materials.begin(); material != materials.end(); ++material) {
            json_object_array_add(list, material->second.toJson());
        }
        return result;
    }

    /* true when a slot holds another reel than before */
    bool update(json_object *info)
    {
        bool isNew = false;
        int newHumidity = 0;
        int newTemp = 0;
        int newState = 0;
        std::string humidityText = get_string(info, "dry_and_humidity");
        if (humidityText.size() && isdigit(humidityText[0])) {
            newHumidity = std::stoi(humidityText);
        }
        std::string tempText = get_string(info, "temperature");
        if (tempText.size() && isdigit(tempText[0])) {
            newTemp = std::stoi(tempText);
        }
        newState = get_string(info, "state") == "connect" ? 1 : 0;
        std::string selectedId = get_string(info, "filament");
        if (humidity != newHumidity || temp != newTemp || newState != state) {
            humidity = newHumidity;
            temp = newTemp;
            state = newState;
            json_object *root = json_object_new_object();
            json_object *box = json_object_new_object();
            addJson(box, "id", id);
            addJson(box, "state", state);
            addJson(box, "humidity", humidity);
            addJson(box, "temp", temp);
            addJson(root, "boxState", box);
            std::string text = json_object_to_json_string(root);
            WebSocket::GetInstance()->sendAll(text);
            json_object_put(root);
        }
        json_object *list = get_array(info, "list");
        if (!list) {
            return isNew;
        }
        for (size_t i = 0; i < json_object_array_length(list); i++) {
            json_object *entry = json_object_array_get_idx(list, i);
            std::string letter = get_string(entry, "materialId");
            int rfid = get_int(entry, "rfid", 0);
            int slot = Reel::toId(letter);
            auto material = materials.find(slot);
            if (material != materials.end() && rfid == material->second.rfid) {
                int selected = selectedId == letter ? 1 : 0;
                materials[slot].updateState(selected, entry);
            } else {
                Reel added;
                added.setSlot(selectedId, id, entry);
                materials[added.id] = std::move(added);
                isNew = true;
            }
        }
        return isNew;
    }

    void modify(int slot, json_object *info)
    {
        auto material = materials.find(slot);
        if (material != materials.end()) {
            materials[slot].modify(info);
        }
    }

    bool checkMaterialBinStatusUpdate(json_object *info)
    {
        if (!info) {
            return false;
        }
        json_object *bins = get_array(info, "material_bin_status");
        if (!bins) {
            logcImpl(1, "DataManager/multiColor/materialInfo.h:503", " %s no material_bin_status in input", __func__);
            return false;
        }
        if (!binStatus || !json_object_equal(binStatus.get(), bins)) {
            binStatus.set(bins);
            return true;
        }
        logcImpl(1, "DataManager/multiColor/materialInfo.h:510", " %s material_bin_status no change", __func__);
        return false;
    }

    std::map<int, Reel> materials;
    int id; /* 0 is the rack, 1 to 4 the boxes */
    std::string name;
    int ac;
    unsigned short state; /* 1: connected */
    unsigned short type;  /* 1: the rack */
    double temp;
    double humidity;
    unsigned short dryPercent; /* never set */
    std::string sn;
    JsonRef binStatus;
};

/* The switches of the page's CFS settings. */
struct BoxConfig {
    BoxConfig()
    {
        autoFeed = 0;
        selfTest = 0;
        autoUpdate = 0;
        autoRefill = 0;
    }
    unsigned char autoFeed;
    unsigned char selfTest;
    unsigned char autoUpdate;
    unsigned char autoRefill;
};

/* The rack and all boxes. */
class BoxList {
public:
    BoxList()
    {
        isConnected = 0;
        enable = 0;
        colorMatch = NULL;
    }

    /* Which slot prints which tool, from {"T1A": "T2C"}. */
    json_object *readColorMatch(json_object *tnnMap)
    {
        if (!tnnMap) {
            return NULL;
        }
        json_object *result = json_object_new_array();
        json_object_object_foreach(tnnMap, tool, value)
        {
            json_object *entry = json_object_new_object();
            add_string(entry, "id", tool);
            std::string slot = get_string(value);
            if (slot.size() == 3) {
                int boxId = BoxInfo::toId(slot.substr(0, 2));
                int materialId = Reel::toId(slot.substr(2));
                addJson(entry, "boxId", boxId);
                addJson(entry, "materialId", materialId);
                json_object_array_add(result, entry);
            } else {
                json_object_put(entry);
            }
        }
        if (!json_object_array_length(result)) {
            json_object_put(result);
            result = NULL;
        }
        return result;
    }

    void setConnected(int connected)
    {
        logcImpl(1, "DataManager/multiColor/materialInfo.h:585", "box is connect: %d\n", connected);
        if (connected != isConnected) {
            isConnected = connected;
            AttributeProc::GetInstance()->setAttribute("cfsConnect", &isConnected);
        }
    }

    void set(const char *text)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        logcImpl(1, "DataManager/multiColor/materialInfo.h:596", "now get multicolor info: %s\n", text);
        json_object *root = json_tokener_parse(text);
        if (!root) {
            return;
        }
        json_object *rack = get_object(root, "rackMaterial");
        if (rack) {
            if (boxes.find(0) != boxes.end()) {
                boxes[0].setRack(rack);
            } else {
                BoxInfo added;
                added.setRack(rack);
                boxes[0] = std::move(added);
            }
        }
        json_object *material = get_object(root, "Material");
        json_object *same = get_array(material, "same_material");
        if (same) {
            sameMaterial = json_object_to_json_string(same);
        }
        name = CfsTypeToModel(get_string(material, "type").c_str());
        enable = get_int(material, "enable", 0);
        if (colorMatch) {
            json_object_put(colorMatch);
        }
        colorMatch = readColorMatch(get_object(material, "tnn_map"));
        json_object *list = get_array(material, "info");
        int connected = 0;
        if (list) {
            for (size_t i = 0; i < json_object_array_length(list); i++) {
                json_object *entry = json_object_array_get_idx(list, i);
                int id = BoxInfo::toId(get_string(entry, "boxID"));
                auto box = boxes.find(id);
                if (box != boxes.end()) {
                    box->second.set(entry);
                    if (!box->second.state) {
                        boxes.erase(box);
                    } else {
                        connected = 1;
                    }
                } else {
                    BoxInfo added;
                    added.set(entry);
                    if (added.state == 1) {
                        boxes[added.id] = std::move(added);
                        connected = 1;
                    }
                }
            }
        }
        json_object_put(root);
        setConnected(connected);
    }

    /* The third entry of each group is a list of slots: "T1A" becomes {"boxId": 1, "materialId": 0}. */
    void addSameMaterial(json_object *result)
    {
        if (sameMaterial.size()) {
            json_object *groups = json_tokener_parse(sameMaterial.c_str());
            if (groups && json_object_is_type(groups, json_type_array)) {
                for (size_t i = 0; i < json_object_array_length(groups); i++) {
                    json_object *group = json_object_array_get_idx(groups, i);
                    if (json_object_is_type(group, json_type_array)) {
                        json_object *slots = json_object_array_get_idx(group, 2);
                        if (slots && json_object_is_type(slots, json_type_array)) {
                            int count = json_object_array_length(slots);
                            for (size_t j = 0; j < (size_t)count; j++) {
                                json_object *entry = json_object_array_get_idx(slots, j);
                                std::string slot = get_string(entry);
                                if (slot.size() == 3) {
                                    int boxId = slot[1] - '0';
                                    int materialId = slot[2] - 'A';
                                    json_object *added = json_object_new_object();
                                    addJson(added, "boxId", boxId);
                                    addJson(added, "materialId", materialId);
                                    json_object_array_add(slots, added);
                                }
                            }
                            json_object_array_del_idx(slots, 0, count);
                        }
                    }
                }
            }
            addJson(result, "same_material", groups);
        }
    }

    json_object *toJson()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        json_object *root = json_object_new_object();
        json_object *info = json_object_new_object();
        json_object *list = json_object_new_array();
        addJson(root, "boxsInfo", info);
        addSameMaterial(info);
        if (name.size()) {
            addJson(info, "name", name);
        }
        addJson(info, "materialBoxs", list);
        if (colorMatch) {
            addJson(info, "colorMatch", json_object_get(colorMatch));
        }
        addJson(info, "enable", enable);
        if (boxes.find(0) != boxes.end()) {
            json_object *rack = boxes[0].rackToJson();
            if (rack) {
                json_object_array_add(list, rack);
            }
        }
        for (auto box = boxes.begin(); box != boxes.end(); ++box) {
            if (box->second.state == 1 && box->second.id) {
                json_object *entry = box->second.toJson();
                if (entry) {
                    json_object_array_add(list, entry);
                }
            }
        }
        return root;
    }

    /* true when the page needs the whole list again */
    bool updateBoxs(const char *text, bool *binStatusChanged)
    {
        bool isNew = false;
        if (binStatusChanged) {
            *binStatusChanged = false;
        }
        std::lock_guard<std::mutex> lock(m_mutex);
        logcImpl(1, "DataManager/multiColor/materialInfo.h:723", "%s now get multicolor info: %s\n", __func__, text);
        json_object *root = json_tokener_parse(text);
        if (!root) {
            return isNew;
        }
        json_object *rack = get_object(root, "rackMaterial");
        if (rack) {
            if (boxes.find(0) != boxes.end()) {
                isNew = boxes[0].updateRack(rack);
            } else {
                BoxInfo added;
                added.setRack(rack);
                boxes[0] = std::move(added);
            }
        }
        json_object *material = get_object(root, "Material");
        json_object *same = get_array(material, "same_material");
        if (same) {
            std::string sameText = json_object_to_json_string(same);
            if (sameMaterial != sameText) {
                sameMaterial = sameText;
                isNew = true;
            }
        } else if (sameMaterial.size()) {
            sameMaterial = "";
            isNew = true;
        }
        enable = get_int(material, "enable", 0);
        if (colorMatch) {
            json_object_put(colorMatch);
        }
        colorMatch = readColorMatch(get_object(material, "tnn_map"));
        json_object *list = get_array(material, "info");
        int connected = 0;
        if (list) {
            for (size_t i = 0; i < json_object_array_length(list); i++) {
                json_object *entry = json_object_array_get_idx(list, i);
                int id = BoxInfo::toId(get_string(entry, "boxID"));
                auto box = boxes.find(id);
                if (box != boxes.end()) {
                    if (box->second.update(entry)) {
                        isNew = true;
                    }
                    if (!box->second.state) {
                        boxes.erase(box);
                    } else {
                        connected = 1;
                    }
                    if (box->second.checkMaterialBinStatusUpdate(entry)) {
                        logcImpl(1, "DataManager/multiColor/materialInfo.h:780", "%s box %d bin status changed", __func__, box->second.id);
                        if (binStatusChanged) {
                            *binStatusChanged = true;
                        }
                    }
                } else {
                    BoxInfo added;
                    added.set(entry);
                    if (added.state == 1) {
                        boxes[added.id] = std::move(added);
                        connected = 1;
                        isNew = true;
                        logcImpl(1, "DataManager/multiColor/materialInfo.h:793", "%s new box %d", __func__, box->second.id);
                        if (binStatusChanged) {
                            *binStatusChanged = true;
                        }
                    }
                }
            }
        }
        json_object_put(root);
        setConnected(connected);
        return isNew;
    }

    void modify(const char *text)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        json_object *root = json_tokener_parse(text);
        if (!root) {
            return;
        }
        json_object *rack = get_object(root, "rackMaterial");
        json_object *material = get_object(root, "Material");
        if (rack) {
            if (boxes.find(0) != boxes.end()) {
                boxes[0].modify(0, rack);
            }
        }
        if (material) {
            int boxId = BoxInfo::toId(get_string(material, "boxID"));
            int materialId = Reel::toId(get_string(material, "materialId"));
            if (boxes.find(boxId) != boxes.end()) {
                boxes[boxId].modify(materialId, material);
            }
        }
        json_object_put(root);
    }

    int getRfid(int boxId, int materialId)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto box = boxes.find(boxId);
        if (box != boxes.end()) {
            auto material = box->second.materials.find(materialId);
            if (material != box->second.materials.end()) {
                return material->second.rfid;
            }
        }
        return 0;
    }

    void convertAndAppendMaterialBinStatus(json_object *materialBinStatus, int boxId, json_object *result)
    {
        size_t count = json_object_array_length(materialBinStatus);
        logcImpl(1, "DataManager/multiColor/materialInfo.h:846", "%s entry, materialBinStatus %p, boxId %d, bin count %d", __func__, materialBinStatus,
                 boxId, count);
        for (int i = 0; count != (size_t)i; i++) {
            json_object *bin = json_object_array_get_idx(materialBinStatus, i);
            json_object *entry = json_object_new_object();
            json_object_array_add(result, entry);
            addJson(entry, "addr", boxId);
            addJson(entry, "num", get_int(bin, "num", -1));
            addJson(entry, "targetTemp", get_int(bin, "target_temp", -1));
            addJson(entry, "temperature", get_int(bin, "temperature", -1));
            addJson(entry, "dryAndHumidity", get_int(bin, "dry_and_humidity", -1));
            addJson(entry, "totalTime", get_int(bin, "total_time", -1));
            addJson(entry, "leftTime", get_int(bin, "left_time", -1));
            addJson(entry, "mode", get_int(bin, "mode", -1));
            addJson(entry, "autoDryEnable", get_int(bin, "auto_dry_enable", -1));
            addJson(entry, "autoHumidityEnable", get_int(bin, "auto_humidity_enable", -1));
            addJson(entry, "progress", get_int(bin, "progress", -1));
            json_object *types = get_array(bin, "materialType");
            if (types) {
                addJson(entry, "materialType", json_object_get(types));
            }
        }
    }

    /* Of one box, or of all with -1. */
    json_object *getMaterialBinStatus(int boxId)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto first = boxes.cbegin();
        auto last = boxes.cend();
        if (boxId != -1) {
            first = boxes.find(boxId);
            if (first == boxes.end()) {
                return NULL;
            }
            last = first;
            ++last;
        }
        json_object *result = json_object_new_array();
        if (!result) {
            logcImpl(3, "DataManager/multiColor/materialInfo.h:897", "%s new array failed", __func__);
            return NULL;
        }
        logcImpl(1, "DataManager/multiColor/materialInfo.h:900", "%s box count %d", __func__, std::distance(first, last));
        for (auto box = first; box != last; ++box) {
            if (!box->second.binStatus) {
                logcImpl(1, "DataManager/multiColor/materialInfo.h:903", "%s no bin status for box %d", __func__, box->second.id);
                continue;
            }
            convertAndAppendMaterialBinStatus(box->second.binStatus.get(), box->second.id, result);
        }
        return result;
    }

private:
    std::map<int, BoxInfo> boxes;
    std::mutex m_mutex;
    std::string sameMaterial; /* JSON */
    std::string name;
    int enable;
    json_object *colorMatch;

public:
    int isConnected;
    BoxConfig config;
};

extern BoxList boxList;

#endif
