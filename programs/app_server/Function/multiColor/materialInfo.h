/* Function/multiColor/materialInfo.h of stock 1.1.8.0's app-server: the filament on the rack and in the slots of the CFS boxes,
 * read from master-server's JSON and written as the cloud wants it. GPLv3. */
#ifndef MATERIALINFO_H
#define MATERIALINFO_H

#include <ctype.h>
#include <json-c/json.h>

#include <algorithm>
#include <iomanip>
#include <map>
#include <memory>
#include <sstream>
#include <string>

#include "JsonInter.h"
#include "logc.h"

#define RFID_READ 2 /* the reel's own tag was read */

/* of the filament that prints */
extern double filamentDensity;  /* g/cm3 */
extern double filamentDiameter; /* mm */

inline void setFilament(double density, double diameter)
{
    if (density > 0.1) {
        filamentDensity = density;
    }
    if (diameter > 0.1) {
        filamentDiameter = diameter;
    }
}

/* #RRGGBB or #0RRGGBB to #FFRRGGBB */
inline std::string toCloudColor(const std::string &color)
{
    std::string result(color);
    int length = result.size();
    switch (length) {
    case 7:
        result.insert(1, "FF");
        break;
    case 8:
        result.erase(1, 1);
        result.insert(1, "FF");
        break;
    default:
        break;
    }
    std::transform(result.begin(), result.end(), result.begin(), ::toupper);
    return result;
}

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

/* The filament on the rack beside the printer, cId "R1A". */
class rackMaterial
{
public:
    rackMaterial()
    {
        known = false;
        attached = false;
        selected = false;
        editStatus = 0;
        rfid = 0;
        progress = 1;
        density = 0;
        diameter = 0;
        remaining = 0;
    }
    static json_object *newDouble(double value, int digits)
    {
        std::stringstream text;
        text << std::fixed << std::setprecision(digits) << value;
        return json_object_new_double_s(value, text.str().c_str());
    }
    void set(json_object *info)
    {
        if (!info) {
            return;
        }
        cId = "R1A";
        known = true;
        attached = JsonInter::getbool(info, "attach", false);
        selected = JsonInter::getbool(info, "selected", false);
        editStatus = JsonInter::getint(info, "editStatus", 0);
        rfid = JsonInter::getint(info, "rfid", 0);
        progress = 1;
        if (rfid == RFID_READ) {
            std::string remainLen = JsonInter::getstring(info, "remainLen");
            if (remainLen.size() && isdigit(remainLen[0])) {
                double percent = std::stod(remainLen);
                if (percent >= 0 && percent <= 100) {
                    progress = percent / 100;
                    std::string filamentLen = JsonInter::getstring(info, "filamentLen");
                    if (filamentLen.size() && isdigit(filamentLen[0])) {
                        remaining = std::stod(filamentLen) * progress * 1000;
                    }
                }
            }
        }
        density = JsonInter::getdouble(info, "density", 0);
        std::string text = JsonInter::getstring(info, "diameter");
        if (text.size() && isdigit(text[0])) {
            diameter = std::stod(text);
        }
        filamentId = JsonInter::getstring(info, "filamentId");
        state = JsonInter::getint(info, "state", 0);
        type = JsonInter::getstring(info, "materialType");
        color = toCloudColor(JsonInter::getstring(info, "color"));
        brand = JsonInter::getstring(info, "brand");
        if (brand == "None") {
            brand = "";
        }
        name = JsonInter::getstring(info, "name");
        if (name == "None") {
            name = "";
        }
        minTemp = std::to_string(JsonInter::getint(info, "minTemp", 0));
        maxTemp = std::to_string(JsonInter::getint(info, "maxTemp", 0));
        pressure = JsonInter::getstring(info, "pressure");
        if (pressure == "None") {
            pressure = "";
        }
    }
    void modify(json_object *info)
    {
        if (!info) {
            return;
        }
        filamentId = JsonInter::getstring(info, "filamentId");
        type = JsonInter::getstring(info, "materialType");
        rfid = JsonInter::getint(info, "rfid", 0);
        editStatus = JsonInter::getint(info, "editStatus", 0);
        color = toCloudColor(JsonInter::getstring(info, "color"));
        brand = JsonInter::getstring(info, "brand");
        if (brand == "None") {
            brand = "";
        }
        name = JsonInter::getstring(info, "name");
        if (name == "None") {
            name = "";
        }
        minTemp = std::to_string(JsonInter::getint(info, "minTemp", 0));
        maxTemp = std::to_string(JsonInter::getint(info, "maxTemp", 0));
        pressure = JsonInter::getstring(info, "pressure");
        if (pressure == "None") {
            pressure = "";
        }
    }
    json_object *getState()
    {
        json_object *result = json_object_new_object();
        if (known) {
            JsonInter::add(result, "cId", cId);
            JsonInter::add(result, "attach", attached);
            JsonInter::add(result, "filamentType", type);
            JsonInter::add(result, "filamentsColor", color);
            JsonInter::add(result, "selected", selected);
            JsonInter::add(result, "editStatus", editStatus);
            JsonInter::add(result, "rfid", filamentId);
            JsonInter::add(result, "state", state);
            JsonInter::add(result, "rfidState", rfid);
            JsonInter::add(result, "filamentProgress", newDouble(progress, 2));
            if (remaining > 0.1) {
                JsonInter::add(result, "remaining_length", newDouble(remaining, 2));
            }
        }
        return result;
    }
    json_object *getDetail()
    {
        json_object *result = json_object_new_object();
        if (known) {
            JsonInter::add(result, "cId", cId);
            JsonInter::add(result, "cBrandName", brand);
            JsonInter::add(result, "name", name);
            JsonInter::add(result, "filamentType", type);
            JsonInter::add(result, "filamentsColor", color);
            JsonInter::add(result, "nozzleTempMin", minTemp);
            JsonInter::add(result, "nozzleTempMax", maxTemp);
            JsonInter::add(result, "cPressureAdvance", pressure);
            JsonInter::add(result, "editStatus", editStatus);
        }
        return result;
    }
    int getRfid() { return rfid; }
    double getDensity() { return density; }
    double getDiameter() { return diameter; }

private:
    std::string cId;
    bool known;
    bool attached;
    std::string type;
    std::string color;
    std::string brand;
    std::string name;
    std::string minTemp;
    std::string maxTemp;
    std::string pressure;
    bool selected;
    int editStatus;
    std::string filamentId;
    int state;
    double progress; /* of a full reel, 0 to 1 */
    int rfid;
    double density;
    double diameter;
    double remaining; /* mm */
};

/* One slot of a box: cId is the box and the slot's letter, "T1A". */
class appMaterialInfo
{
public:
    appMaterialInfo()
    {
        attached = false;
        progress = 1;
        selected = false;
        state = 0;
        editStatus = 0;
        rfid = 0;
        density = 0;
        diameter = 0;
        remaining = 0;
        scrap = 0;
    }
    json_object *getDetail()
    {
        json_object *result = json_object_new_object();
        JsonInter::add(result, "cId", cId);
        JsonInter::add(result, "cBrandName", brand);
        JsonInter::add(result, "name", name);
        JsonInter::add(result, "filamentType", type);
        JsonInter::add(result, "filamentsColor", color);
        JsonInter::add(result, "nozzleTempMin", minTemp);
        JsonInter::add(result, "nozzleTempMax", maxTemp);
        JsonInter::add(result, "cPressureAdvance", pressure);
        JsonInter::add(result, "editStatus", editStatus);
        return result;
    }
    json_object *getState()
    {
        json_object *result = json_object_new_object();
        JsonInter::add(result, "cId", cId);
        JsonInter::add(result, "attach", attached);
        JsonInter::add(result, "filamentProgress", rackMaterial::newDouble(progress, 2));
        JsonInter::add(result, "filamentType", type);
        JsonInter::add(result, "filamentsColor", color);
        JsonInter::add(result, "rfid", filamentId);
        JsonInter::add(result, "selected", selected);
        JsonInter::add(result, "state", state);
        JsonInter::add(result, "editStatus", editStatus);
        JsonInter::add(result, "rfidState", rfid);
        JsonInter::add(result, "scrap", scrap);
        if (remaining > 0.1) {
            JsonInter::add(result, "remaining_length", rackMaterial::newDouble(remaining, 2));
        }
        return result;
    }
    void set(const std::string &box, const std::string &selectedId, json_object *info)
    {
        boxId = box;
        std::string materialId = JsonInter::getstring(info, "materialId");
        cId = box + materialId;
        rfid = JsonInter::getint(info, "rfid", 0);
        editStatus = JsonInter::getint(info, "editStatus", 0);
        switch (rfid) {
        case 0:
            attached = false;
            break;
        case 1:
        case 2:
        case 3:
        case 4:
            attached = true;
            break;
        }
        density = JsonInter::getdouble(info, "density", 0);
        std::string text = JsonInter::getstring(info, "diameter");
        if (text.size() && isdigit(text[0])) {
            diameter = std::stod(text);
        }
        filamentId = JsonInter::getstring(info, "filamentId");
        state = JsonInter::getint(info, "state", 0);
        progress = 1;
        scrap = JsonInter::getint(info, "scrap", 0);
        if (rfid == RFID_READ) {
            std::string remainLen = JsonInter::getstring(info, "remainLen");
            if (remainLen.size() && isdigit(remainLen[0])) {
                double percent = std::stod(remainLen);
                if (percent >= 0 && percent <= 100) {
                    progress = percent / 100;
                    std::string filamentLen = JsonInter::getstring(info, "filamentLen");
                    if (filamentLen.size() && isdigit(filamentLen[0])) {
                        remaining = std::stod(filamentLen) * progress * 1000;
                    }
                }
            }
        }
        selected = materialId == selectedId;
        if (selected) {
            setFilament(density, diameter);
        }
        type = JsonInter::getstring(info, "materialType");
        if (type == "None") {
            type = "";
        }
        color = toCloudColor(JsonInter::getstring(info, "color"));
        if (color == "None") {
            color = "";
        }
        brand = JsonInter::getstring(info, "brand");
        if (brand == "None") {
            brand = "";
        }
        name = JsonInter::getstring(info, "name");
        if (name == "None") {
            name = "";
        }
        minTemp = std::to_string(JsonInter::getint(info, "minTemp", 0));
        maxTemp = std::to_string(JsonInter::getint(info, "maxTemp", 0));
        pressure = JsonInter::getstring(info, "pressure");
        if (pressure == "None") {
            pressure = "";
        }
    }
    void modify(json_object *info)
    {
        if (!info) {
            return;
        }
        filamentId = JsonInter::getstring(info, "filamentId");
        rfid = JsonInter::getint(info, "rfid", 0);
        editStatus = JsonInter::getint(info, "editStatus", 0);
        type = JsonInter::getstring(info, "materialType");
        if (type == "None") {
            type = "";
        }
        color = toCloudColor(JsonInter::getstring(info, "color"));
        if (color == "None") {
            color = "";
        }
        brand = JsonInter::getstring(info, "brand");
        if (brand == "None") {
            brand = "";
        }
        name = JsonInter::getstring(info, "name");
        if (name == "None") {
            name = "";
        }
        minTemp = std::to_string(JsonInter::getint(info, "minTemp", 0));
        maxTemp = std::to_string(JsonInter::getint(info, "maxTemp", 0));
        pressure = JsonInter::getstring(info, "pressure");
        if (pressure == "None") {
            pressure = "";
        }
        logcImpl(1, "Function/multiColor/materialInfo.h:396", "modifyappMaterialInfo:%s", cId.c_str());
    }

    std::string boxId;
    std::string cId;
    bool attached;
    double progress; /* of a full reel, 0 to 1 */
    std::string type;
    std::string color;
    std::string filamentId;
    bool selected;
    int state;
    std::string brand;
    std::string name;
    std::string minTemp;
    std::string maxTemp;
    std::string pressure;
    int editStatus;
    int rfid;
    double density;
    double diameter;
    double remaining; /* mm */
    int scrap;
};

/* One CFS box with its slots by cId. */
class appBoxInfo
{
public:
    appBoxInfo() { ac = 0; }
    bool has(const std::string &cId)
    {
        std::map<std::string, appMaterialInfo>::iterator slot = slots.find(cId);
        return slot != slots.end();
    }
    appMaterialInfo *get(const std::string &cId) { return &slots[cId]; }
    json_object *getState()
    {
        json_object *result = json_object_new_object();
        json_object *ports = json_object_new_array();
        for (std::map<std::string, appMaterialInfo>::iterator slot = slots.begin(); slot != slots.end(); ++slot) {
            json_object_array_add(ports, slot->second.getState());
        }
        JsonInter::add(result, "portList", ports);
        JsonInter::add(result, "humidity", humidity);
        JsonInter::add(result, "drierState", drierState);
        JsonInter::add(result, "sn", sn);
        JsonInter::add(result, "ac", ac);
        JsonInter::add(result, "type", type);
        if (bins) {
            json_object *list = json_object_new_array();
            JsonInter::add(result, "materialBinStatus", list);
            int count = json_object_array_length(bins.get());
            int addr = 0;
            if (boxId.size() > 1) {
                addr = boxId[1] - '0';
            }
            for (size_t i = 0; i < (size_t)count; i++) {
                json_object *entry = json_object_new_object();
                json_object_array_add(list, entry);
                json_object *bin = json_object_array_get_idx(bins.get(), i);
                JsonInter::add(entry, "addr", addr);
                JsonInter::add(entry, "num", JsonInter::getint(bin, "num", 0));
                JsonInter::add(entry, "targetTemp", JsonInter::getint(bin, "target_temp", 0));
                JsonInter::add(entry, "temperature", JsonInter::getint(bin, "temperature", 0));
                JsonInter::add(entry, "dryAndHumidity", JsonInter::getint(bin, "dry_and_humidity", 0));
                JsonInter::add(entry, "totalTime", JsonInter::getint(bin, "total_time", 0));
                JsonInter::add(entry, "leftTime", JsonInter::getint(bin, "left_time", 0));
                JsonInter::add(entry, "mode", JsonInter::getint(bin, "mode", 0));
                JsonInter::add(entry, "autoDryEnable", JsonInter::getint(bin, "auto_dry_enable", 0));
                JsonInter::add(entry, "autoHumidityEnable", JsonInter::getint(bin, "auto_humidity_enable", 0));
                JsonInter::add(entry, "progress", JsonInter::getint(bin, "progress", 0));
                JsonInter::add(entry, "humidityFanOn", JsonInter::getint(bin, "humidity_fan_on", 0));
                json_object *types = JsonInter::getarray(bin, "materialType");
                if (types) {
                    JsonInter::add(entry, "materialType", json_object_get(types));
                }
            }
        }
        return result;
    }
    /* false: the box is not connected */
    bool set(json_object *info)
    {
        boxId = JsonInter::getstring(info, "boxID");
        if (JsonInter::getstring(info, "state") != "connect") {
            return false;
        }
        std::string text = JsonInter::getstring(info, "dry_and_humidity");
        humidity = 0;
        if (text.size() && isdigit(text[0])) {
            humidity = std::stoi(text);
        }
        version = JsonInter::getstring(info, "version");
        sn = JsonInter::getstring(info, "sn");
        ac = JsonInter::getint(info, "ac", 0);
        type = JsonInter::getstring(info, "type");
        if (type.size()) {
            toModel(type);
        }
        bins = adopt_material_bin_status(JsonInter::getarray(info, "material_bin_status"));
        std::string selected = JsonInter::getstring(info, "filament");
        json_object *list = JsonInter::getarray(info, "list");
        if (!list) {
            return true;
        }
        for (size_t i = 0; i < json_object_array_length(list); i++) {
            json_object *entry = json_object_array_get_idx(list, i);
            std::string cId = boxId + JsonInter::getstring(entry, "materialId");
            std::map<std::string, appMaterialInfo>::iterator slot = slots.find(cId);
            if (slot != slots.end()) {
                slot->second.set(boxId, selected, entry);
            } else {
                appMaterialInfo material;
                material.set(boxId, selected, entry);
                slots[material.cId] = std::move(material);
            }
        }
        return true;
    }
    static void toModel(std::string &name)
    {
        if (name == "CFS") {
            name = "MF003";
        } else if (name == "CFS-lite") {
            name = "MF040";
        } else if (name == "CFS-mini") {
            name = "MF046";
        } else if (name == "CFS-Pro") {
            name = "MF042";
        } else {
            name = "";
        }
    }
    static std::shared_ptr<json_object> adopt_material_bin_status(json_object *value)
    {
        if (value == NULL) {
            return std::shared_ptr<json_object>();
        }
        json_object_get(value);
        return std::shared_ptr<json_object>(value, [](json_object *obj) {
            if (obj) {
                json_object_put(obj);
            }
        });
    }

    std::map<std::string, appMaterialInfo> slots;
    std::string boxId;
    unsigned short humidity;
    unsigned short drierState; /* never set */
    std::string version;
    std::string sn;
    int ac;
    std::string type; /* Creality's model number */
    std::shared_ptr<json_object> bins;
};

/* The switches of the screen's CFS page. */
struct boxConfig {
    boxConfig()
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
    std::string cfsName;
};

#endif
