/* Function/multiColor/multiColor.cpp of stock 1.1.8.0's app-server, 0x2f234-0x36adc: the CFS boxes and their filaments. It reads
 * master-server's JSON from shared memory, answers the phone app and passes its orders on. GPLv3. */
/* The order of the includes is stock's: the constants and the inline functions of the headers lie in it. */
#include "JsonInter.h"
#include "crealityCloud.h"

#include <map>

#include "ServerMessage.h"

#include <ctype.h>
#include <json-c/json.h>
#include <semaphore.h>
#include <string.h>
#include <time.h>

#include <algorithm>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>

#include "FileManager.h"
#include "Function/multiColor/cloudGcode.h"
#include "Function/multiColor/materialInfo.h"
#include "idConversion.h"
#include "Function/multiColor/reqMaterials.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "deviceinfo.h"
#include "logc.h"
#include "multiColor.h"

#define BOX_TEXT (1024 * 1024)

double filamentDensity = 1.24;
double filamentDiameter = 1.75;
json_object *sameMaterial;
static SystemCmdShm boxShm;
static std::map<std::string, appBoxInfo> boxes;
static std::mutex boxMutex;
static rackMaterial rack;
static cloudGcode gcode;
static boxConfig config;
static int boxesThere; /* 1 or 0 */
static bool requesting;

void RegisterMaterialBoxes()
{
    crealitycloud_registorattr(ATTR_STATE, "cfsInsert", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "cfsUpdateTime", "", 3);
    crealitycloud_registorattr(ATTR_STATE, "cfsProgresstUpdateTime", "", 3);
    crealitycloud_registorattr(ATTR_STATE, "cfsName", "", 3);
    json_object *names = json_object_new_array();
    JsonObject value(names);
    crealitycloud_registorattr(ATTR_STATE, "cfsNameList", value, 3);
    if (names != NULL) {
        json_object_put(names);
    }
}

int ReleaseMaterialBoxes()
{
    if (boxShm.status != 1) {
        logcImpl(2, "Function/multiColor/multiColor.cpp:32", "shm no read\n");
        return -1;
    }
    if (boxShm.held) {
        sem_post(boxShm.sem);
        boxShm.held = 0;
    }
    return 0;
}

static void UpdateBox(json_object *info)
{
    if (!info) {
        return;
    }
    std::string boxId = JsonInter::getstring(info, "boxID");
    std::map<std::string, appBoxInfo>::iterator box = boxes.find(boxId);
    if (box != boxes.end()) {
        if (!box->second.set(info)) {
            boxes.erase(box);
        }
    } else {
        appBoxInfo added;
        if (added.set(info)) {
            boxes[added.boxId] = std::move(added);
        }
    }
}

static int ParseMaterialBoxes(const char *text)
{
    std::lock_guard<std::mutex> lock(boxMutex);
    json_object *all = json_tokener_parse(text);
    if (all == NULL) {
        return -1;
    }
    rack.set(JsonInter::getobject(all, "rackMaterial"));
    json_object *material = JsonInter::getobject(all, "Material");
    if (sameMaterial) {
        json_object_put(sameMaterial);
    }
    sameMaterial = JsonInter::getarray(material, "same_material");
    if (sameMaterial) {
        sameMaterial = json_object_get(sameMaterial);
    }
    std::string type = JsonInter::getstring(material, "type");
    appBoxInfo::toModel(type);
    config.cfsName = type;
    if (type.size()) {
        crealitycloud_updateattr(ATTR_STATE, "cfsName", &config.cfsName);
    }
    json_object *list = JsonInter::getarray(material, "info");
    int count = 0;
    if (list) {
        count = json_object_array_length(list);
        for (size_t i = 0; i < (size_t)count; i++) {
            json_object *info = json_object_array_get_idx(list, i);
            UpdateBox(info);
        }
    }
    if (count == 0) {
        boxes.clear();
    }
    json_object_put(all);
    json_object *names = json_object_new_array();
    if (boxes.size()) {
        for (std::map<std::string, appBoxInfo>::iterator box = boxes.begin(); box != boxes.end(); ++box) {
            if (box->second.type.size()) {
                json_object *name = json_object_new_object();
                JsonInter::add(name, "boxId", box->first);
                JsonInter::add(name, "cfsName", box->second.type);
                json_object_array_add(names, name);
            }
        }
    }
    JsonObject value(names);
    crealitycloud_updateattr(ATTR_STATE, "cfsNameList", &value);
    if (names != NULL) {
        json_object_put(names);
    }
    return 0;
}

static void ReadMaterialBoxes()
{
    if (boxShm.status != 1) {
        boxShm = SystemCmdShmOpen("/materail_box_sem", "/materail_box_shm", 0, 0);
    }
    char text[BOX_TEXT] = {0};
    SystemCmdShmRead(&boxShm, text, sizeof(text));
    ParseMaterialBoxes(text);
}

/* The slot of each tool of the running print. */
static json_object *ReadTnnMap()
{
    if (boxShm.status != 1) {
        boxShm = SystemCmdShmOpen("/materail_box_sem", "/materail_box_shm", 0, 0);
    }
    char text[BOX_TEXT] = {0};
    SystemCmdShmRead(&boxShm, text, sizeof(text));
    json_object *all = json_tokener_parse(text);
    if (all == NULL) {
        return NULL;
    }
    json_object *material = JsonInter::getobject(all, "Material");
    json_object *tnnMap = JsonInter::getobject(material, "tnn_map");
    if (tnnMap) {
        json_object_get(tnnMap);
    }
    json_object_put(all);
    return tnnMap;
}

/* mm of filament the file needs from each slot */
static std::map<std::string, double> GetNeeded(json_object *used)
{
    std::map<std::string, double> needed;
    json_object *tnnMap = ReadTnnMap();
    if (!tnnMap) {
        return needed;
    }
    std::string tnnStr = json_object_to_json_string(tnnMap);
    logcImpl(1, "Function/multiColor/multiColor.cpp:148", "insufficientConsumables tnnStr: %s", tnnStr.c_str());
    if (tnnStr.size() <= 5) {
        return needed;
    }
    auto getSlot = [tnnMap](int tool) -> std::string {
        std::string id = idConversion::toId(tool);
        json_object_object_foreach(tnnMap, key, val)
        {
            if (key == id) {
                return JsonInter::tostring(val);
            }
        }
        return "";
    };
    for (size_t i = 0; i < json_object_array_length(used); i++) {
        json_object *entry = json_object_array_get_idx(used, i);
        double length = JsonInter::todouble(entry, 0);
        if (length < 0.01) {
            continue;
        }
        std::string slot = getSlot(i);
        if (slot.size() != 3) {
            continue;
        }
        std::map<std::string, double>::iterator found = needed.find(slot);
        if (found == needed.end()) {
            needed[slot] = length;
        } else {
            needed[slot] += length;
        }
    }
    json_object_put(tnnMap);
    return needed;
}

json_object *GetInsufficientConsumables(json_object *used)
{
    std::map<std::string, double> needed = GetNeeded(used);
    if (needed.empty()) {
        return NULL;
    }
    boxMutex.lock();
    std::map<std::string, appBoxInfo> known = boxes;
    boxMutex.unlock();
    json_object *result = json_object_new_array();
    for (auto &need : needed) {
        std::string materialId = need.first;
        double useLenVal = need.second;
        std::string boxId = materialId.substr(0, 2);
        std::map<std::string, appBoxInfo>::iterator box = known.find(boxId);
        if (box == known.end()) {
            continue;
        }
        double remaining = 0;
        if (box->second.has(materialId)) {
            appMaterialInfo *material = box->second.get(materialId);
            if (!material || material->remaining < 0.01) {
                continue;
            }
            logcImpl(1, "Function/multiColor/multiColor.cpp:208",
                     "test insufficientConsumables materialId: %s, remaining_length: %f, useLenVal: %f", materialId.c_str(),
                     material->remaining, useLenVal);
            if (useLenVal > material->remaining) {
                remaining = material->remaining;
            }
        }
        if (remaining > 0) {
            json_object *entry = json_object_new_object();
            JsonInter::add(entry, "cId", materialId);
            JsonInter::add(entry, "remainLen", rackMaterial::newDouble(remaining, 2));
            JsonInter::add(entry, "filamentLen", rackMaterial::newDouble(useLenVal, 2));
            json_object_array_add(result, entry);
        }
    }
    return result;
}

void HandleMaterialBoxes(MsgFrame *)
{
    ReadMaterialBoxes();
    boxesThere = boxes.size() ? 1 : 0;
    crealitycloud_updateattr(ATTR_STATE, "cfsInsert", &boxesThere);
    std::string now = std::to_string(time(NULL));
    crealitycloud_updateattr(ATTR_STATE, "cfsUpdateTime", &now);
}

void UserGetMaterialList(MsgFrame *)
{
    if (requesting) {
        return;
    }
    std::thread([] {
        requesting = true;
        reqMaterials request;
        request.getMaterialList();
        requesting = false;
    }).detach();
}

void HandleModifyMaterial(MsgFrame *msg)
{
    MutableTypeData *data = mutable_type_data__unpack(NULL, msg->len, msg->data);
    if (data == NULL) {
        logcImpl(2, "Function/multiColor/multiColor.cpp:255", "unpack failed\n");
        return;
    }
    logcImpl(1, "Function/multiColor/multiColor.cpp:259", "sync modify material info");
    if (data->has_bytes_v) {
        std::lock_guard<std::mutex> lock(boxMutex);
        std::string text((char *)data->bytes_v.data, data->bytes_v.len);
        logcImpl(1, "Function/multiColor/multiColor.cpp:264", "modify material: %s\n", text.c_str());
        json_object *all = json_tokener_parse(text.c_str());
        if (all == NULL) {
            return;
        }
        rack.modify(JsonInter::getobject(all, "rackMaterial"));
        json_object *material = JsonInter::getobject(all, "Material");
        if (material) {
            std::string boxId = JsonInter::getstring(material, "boxID");
            std::string cId = boxId + JsonInter::getstring(material, "materialId");
            std::map<std::string, appBoxInfo>::iterator box = boxes.find(boxId);
            if (box != boxes.end()) {
                if (box->second.has(cId)) {
                    box->second.get(cId)->modify(material);
                }
            }
        }
        std::string now = std::to_string(time(NULL));
        logcImpl(1, "Function/multiColor/multiColor.cpp:283", "modify material cfsUpdateTime %s", now.c_str());
        crealitycloud_updateattr(ATTR_STATE, "cfsUpdateTime", &now);
        json_object_put(all);
    } else {
        logcImpl(2, "Function/multiColor/multiColor.cpp:287", "Error control instruction\n");
    }
    mutable_type_data__free_unpacked(data, NULL);
}

int AskMaterialBoxes()
{
    MSG_FRAME_EMPTY(MSG_ORIGIN_APP_SERVER, 1147);
    SendToManager(&frame, size);
    return 0;
}

int get_cfsList(int id, json_object *value, void *)
{
    int cfsList = JsonInter::getint(value, "cfsList", 0);
    if (cfsList == 1) {
        json_object *result = json_object_new_object();
        JsonInter::add(result, "autoRefill", config.autoRefill);
        boxMutex.lock();
        if (sameMaterial) {
            JsonInter::add(result, "same_material", json_object_get(sameMaterial));
        }
        if (config.cfsName.size()) {
            JsonInter::add(result, "cfsName", config.cfsName);
        }
        JsonInter::add(result, "rackFilament", rack.getState());
        json_object *list = json_object_new_array();
        if (boxes.size()) {
            for (std::map<std::string, appBoxInfo>::iterator box = boxes.begin(); box != boxes.end(); ++box) {
                json_object_array_add(list, box->second.getState());
            }
        }
        JsonInter::add(result, "cfsList", list);
        std::string text = json_object_to_json_string(result);
        boxMutex.unlock();
        crealitycloud_responsecmd(id, text);
        json_object_put(result);
        return 0;
    }
    return -1;
}

int get_cfsInfo(int id, json_object *value, void *)
{
    int cfsInfo = JsonInter::getint(value, "cfsInfo", -1);
    if (cfsInfo == 1) {
        json_object *result = json_object_new_object();
        JsonInter::add(result, "autoRefill", config.autoRefill);
        JsonInter::add(result, "cAutoFeed", config.autoFeed);
        JsonInter::add(result, "cSelfTest", config.selfTest);
        JsonInter::add(result, "cAutoUpdateFilament", config.autoUpdate);
        if (config.cfsName.size()) {
            JsonInter::add(result, "cfsName", config.cfsName);
        }
        std::string text = json_object_to_json_string(result);
        crealitycloud_responsecmd(id, text);
        json_object_put(result);
        return 0;
    }
    return -1;
}

int get_cfsDetail(int id, json_object *value, void *)
{
    std::string cId = JsonInter::getstring(value, "cId");
    logcImpl(1, "Function/multiColor/multiColor.cpp:353", "get_cfsDetail cId:%s ", cId.c_str());
    if (cId.size() == 3) {
        json_object *result = NULL;
        std::string text;
        boxMutex.lock();
        if (cId == "R1A") {
            result = rack.getDetail();
            text = json_object_to_json_string(result);
        } else {
            std::string boxId = cId.substr(0, 2);
            std::string materialId = cId.substr(2);
            std::map<std::string, appBoxInfo>::iterator box = boxes.find(boxId);
            if (box != boxes.end()) {
                if (box->second.has(cId)) {
                    result = box->second.get(cId)->getDetail();
                    text = json_object_to_json_string(result);
                }
            }
        }
        boxMutex.unlock();
        if (result) {
            json_object_put(result);
        }
        if (text.size()) {
            crealitycloud_responsecmd(id, text);
            return 0;
        }
    }
    return -1;
}

int get_queryParseGCode(int id, json_object *value, void *)
{
    std::string url = JsonInter::getstring(value, "queryParseGCode");
    if (url.size()) {
        std::string filePath = url;
        std::string sdPath = GetSdPath();
        std::string infoPath = FileManagerGetUdiskGcodeFileInfoPath();
        bool fromCloud = false;
        bool failed = false;
        logcImpl(1, "Function/multiColor/multiColor.cpp:399", "ParseGCode url:%s ,sdpath:%s", url.c_str(), sdPath.c_str());
        json_object *result = json_object_new_object();
        if (url.compare(0, 4, "http") == 0) {
            filePath = gcode.getFile(url);
            infoPath = FileManagerGetLocalGcodeFileInfoPath();
            fromCloud = true;
            int progress = gcode.getProgress();
            JsonInter::add(result, "progress", progress);
            failed = gcode.failed();
        } else if (url.compare(0, sdPath.size(), sdPath) == 0) {
            infoPath = FileManagerGetLocalGcodeFileInfoPath();
        }
        JsonInter::add(result, "url", url);
        if (failed) {
            JsonInter::add(result, "state", 3);
            JsonInter::add(result, "error", 1);
        } else {
            JsonInter::add(result, "state", 1);
            logcImpl(1, "Function/multiColor/multiColor.cpp:422", "ParseGCode filePath:%s ,localInfoPath:%s", filePath.c_str(),
                     infoPath.c_str());
            idConversion conversion(filePath, infoPath);
            json_object *filaments = conversion.getFilaments();
            if (filaments) {
                JsonInter::add(result, "state", 2);
                JsonInter::add(result, "filamentsList", filaments);
            } else if (fromCloud) {
                if (conversion.isParsed()) {
                    JsonInter::add(result, "state", 2);
                    json_object *empty = json_object_new_array();
                    JsonInter::add(result, "filamentsList", empty);
                }
            } else {
                if (conversion.hasNoColors()) {
                    JsonInter::add(result, "state", 2);
                    json_object *empty = json_object_new_array();
                    JsonInter::add(result, "filamentsList", empty);
                } else {
                    JsonInter::add(result, "state", 3);
                    JsonInter::add(result, "error", 1);
                }
            }
            json_object *used = conversion.getUsed();
            if (used) {
                JsonInter::add(result, "filamentColorUsedList", used);
            }
        }
        std::string text = json_object_to_json_string(result);
        crealitycloud_responsecmd(id, text);
        json_object_put(result);
        return 0;
    }
    return -1;
}

static void SendBoxConfig(MaterialBoxConfig *boxes)
{
    AppControlPrint control = APP_CONTROL_PRINT__INIT;
    control.materialboxconfig = boxes;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
    SendToManager(&frame, size);
}

int set_autoRefill(int, json_object *value, void *)
{
    int autoRefill = JsonInter::getint(value, "autoRefill", -1);
    logcImpl(0, "Function/multiColor/multiColor.cpp:480", "property id: autoRefill: %d\n", autoRefill);
    if (autoRefill != -1) {
        config.autoRefill = autoRefill;
        MaterialBoxConfig change = MATERIAL_BOX_CONFIG__INIT;
        change.has_filament_auto_refill = 1;
        change.filament_auto_refill = config.autoRefill;
        SendBoxConfig(&change);
        return 1;
    }
    return -1;
}

int set_cAutoFeed(int, json_object *value, void *)
{
    int cAutoFeed = JsonInter::getint(value, "cAutoFeed", -1);
    logcImpl(0, "Function/multiColor/multiColor.cpp:496", "property id: cAutoFeed: %d\n", cAutoFeed);
    if (cAutoFeed != -1) {
        config.autoFeed = cAutoFeed;
        MaterialBoxConfig change = MATERIAL_BOX_CONFIG__INIT;
        change.has_filament_detect = 1;
        change.filament_detect = cAutoFeed;
        SendBoxConfig(&change);
        return 1;
    }
    return -1;
}

int set_cSelfTest(int, json_object *value, void *)
{
    int cSelfTest = JsonInter::getint(value, "cSelfTest", -1);
    logcImpl(0, "Function/multiColor/multiColor.cpp:512", "property id: cSelfTest: %d\n", cSelfTest);
    if (cSelfTest != -1) {
        config.selfTest = cSelfTest;
        MaterialBoxConfig change = MATERIAL_BOX_CONFIG__INIT;
        change.has_filament_check_on_start = 1;
        change.filament_check_on_start = cSelfTest;
        SendBoxConfig(&change);
        return 1;
    }
    return -1;
}

int set_cAutoUpdateFilament(int, json_object *value, void *)
{
    int cAutoUpdateFilament = JsonInter::getint(value, "cAutoUpdateFilament", -1);
    logcImpl(0, "Function/multiColor/multiColor.cpp:528", "property id: cAutoUpdateFilament: %d\n", cAutoUpdateFilament);
    if (cAutoUpdateFilament != -1) {
        config.autoUpdate = cAutoUpdateFilament;
        MaterialBoxConfig change = MATERIAL_BOX_CONFIG__INIT;
        change.has_filament_capacity_update = 1;
        change.filament_capacity_update = cAutoUpdateFilament;
        SendBoxConfig(&change);
        return 1;
    }
    return -1;
}

int set_sendFile(int, json_object *value, void *)
{
    std::string sendFile = JsonInter::getstring(value, "sendFile");
    logcImpl(0, "Function/multiColor/multiColor.cpp:544", "property id: sendFile: %s\n", sendFile.c_str());
    if (sendFile.size()) {
        cloudDownloadOptions_t options;
        options.url = sendFile;
        options.path = GetSdPath();
        options.onState = [](int state, std::string path) {
            logcImpl(1, "Function/multiColor/multiColor.cpp:550", "sendFile state = %d", state);
            if (state == CLOUD_DOWNLOAD_DONE) {
                std::string name = path;
                std::string end = ".gz";
                if (name.size() > end.size() && std::equal(end.rbegin(), end.rend(), name.rbegin())) {
                    name.erase(name.end() - 3, name.end());
                    std::string systemCmd = "gzip -df '" + path + "' > '" + name + "'";
                    logcImpl(0, "Function/multiColor/multiColor.cpp:558", "systemCmd = %s\n", systemCmd.c_str());
                    char res[1024] = {0};
                    if (!SystemCmdGetOutput(systemCmd.c_str(), res, sizeof(res))) {
                        logcImpl(2, "Function/multiColor/multiColor.cpp:561", "system fail! res = %s\n", res);
                    }
                }
                logcImpl(1, "Function/multiColor/multiColor.cpp:563", "sendFile Name = %s", name.c_str());
            }
            return 0;
        };
        options.onProgress = [](int) { return 0; };
        if (crealitycloud_download_file(options)) {
            logcImpl(3, "Function/multiColor/multiColor.cpp:570", "downloading gcode file fail!");
            return -1;
        }
        return 1;
    }
    return -1;
}

int set_parseGCode(int, json_object *value, void *)
{
    std::string url = JsonInter::getstring(value, "parseGCode");
    std::string name = JsonInter::getstring(value, "gcodeName");
    int isOnlySend = JsonInter::getint(value, "isOnlySend", 0);
    logcImpl(0, "Function/multiColor/multiColor.cpp:584", "property id: parseGCode: %s\n", url.c_str());
    if (url.size()) {
        if (!gcode.download(url, name, isOnlySend)) {
            return 1;
        }
    }
    return -1;
}

int set_parseLocalGCodeFile(int, json_object *value, void *)
{
    std::string path = JsonInter::getstring(value, "parseLocalGCodeFile");
    logcImpl(0, "Function/multiColor/multiColor.cpp:596", "property id: parseLocalGCodeFile: %s\n", path.c_str());
    if (path.size()) {
        return 1;
    }
    return -1;
}

int set_cancelParseGCode(int, json_object *value, void *)
{
    std::string url = JsonInter::getstring(value, "cancelParseGCode");
    logcImpl(0, "Function/multiColor/multiColor.cpp:607", "property id: cancelParseGCode: %s\n", url.c_str());
    if (url.size()) {
        gcode.cancel(url);
        return 1;
    }
    return -1;
}

static std::string getFilamentId(const std::string &type, const std::string &brand, std::string name)
{
    std::string id;
    json_object *database = json_object_from_file(FileManagerGetMaterialDatabasePath());
    if (database == NULL) {
        return "";
    }
    json_object *list = JsonInter::getarray(JsonInter::getobject(database, "result"), "list");
    if (list) {
        for (size_t i = 0; i < json_object_array_length(list); i++) {
            json_object *material = json_object_array_get_idx(list, i);
            json_object *base = JsonInter::getobject(material, "base");
            std::string baseType = JsonInter::getstring(base, "meterialType");
            std::string baseBrand = JsonInter::getstring(base, "brand");
            std::string baseName = JsonInter::getstring(base, "name");
            if (baseType == type && baseBrand == brand && baseName == name) {
                id = JsonInter::getstring(base, "id");
                break;
            }
        }
    }
    json_object_put(database);
    logcImpl(1, "Function/multiColor/multiColor.cpp:638", "getFilamentId id:%s\n", id.c_str());
    return id;
}

static int ModifyMaterial(json_object *value)
{
    std::string cId = JsonInter::getstring(value, "cId");
    if (cId.size() != 3) {
        return -1;
    }
    std::string color = toPrinterColor(JsonInter::getstring(value, "filamentsColor"));
    std::string type = JsonInter::getstring(value, "filamentType");
    std::string minTemp = JsonInter::getstring(value, "nozzleTempMin");
    std::string maxTemp = JsonInter::getstring(value, "nozzleTempMax");
    std::string pressure = JsonInter::getstring(value, "cPressureAdvance");
    std::string brand = JsonInter::getstring(value, "cBrandName");
    std::string name = JsonInter::getstring(value, "name");
    if (color.size() || type.size() || minTemp.size() || maxTemp.size() || pressure.size() || brand.size() || name.size()) {
        json_object *all = json_object_new_object();
        json_object *material = json_object_new_object();
        std::string filamentId = getFilamentId(type, brand, name);
        if (cId == "R1A") {
            JsonInter::add(all, "rackMaterial", material);
            if (rack.getRfid() == RFID_READ) {
                filamentId = "1" + filamentId;
            } else {
                filamentId = "0" + filamentId;
            }
        } else {
            std::string boxId = cId.substr(0, 2);
            std::string materialId = cId.substr(2);
            JsonInter::add(all, "Material", material);
            JsonInter::add(material, "boxID", boxId);
            JsonInter::add(material, "materialId", materialId);
            filamentId = "0" + filamentId;
        }
        JsonInter::add(material, "filamentId", filamentId);
        JsonInter::add(material, "color", color);
        JsonInter::add(material, "materialType", type);
        if (minTemp.size() && isdigit(minTemp[0])) {
            JsonInter::add(material, "minTemp", std::stoi(minTemp));
        }
        if (maxTemp.size() && isdigit(maxTemp[0])) {
            JsonInter::add(material, "maxTemp", std::stoi(maxTemp));
        }
        if (pressure.size()) {
            JsonInter::add(material, "pressure", pressure);
        }
        JsonInter::add(material, "brand", brand);
        JsonInter::add(material, "name", name);
        std::string text = json_object_to_json_string(all);
        json_object_put(all);
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        MutableTypeData data = MUTABLE_TYPE_DATA__INIT;
        data.has_bytes_v = 1;
        data.bytes_v.data = (uint8_t *)text.c_str();
        data.bytes_v.len = text.size();
        control.modifymaterial = &data;
        logcImpl(1, "Function/multiColor/multiColor.cpp:697", "set to master: %s\n", text.c_str());
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int refreshBox(std::string &cId)
{
    if (cId.size() != 3) {
        return -1;
    }
    int boxId = cId[1] - '0';
    std::string materialId = cId.substr(2);
    logcImpl(0, "Function/multiColor/multiColor.cpp:712", "refreshBox boxid : %d ,materailId: %s\n", boxId, materialId.c_str());
    AppControlPrint control = APP_CONTROL_PRINT__INIT;
    RefreshRfidMaterial refresh = REFRESH_RFID_MATERIAL__INIT;
    refresh.has_boxid = 1;
    refresh.boxid = boxId;
    refresh.has_materialid = 1;
    refresh.materialid.data = (uint8_t *)materialId.c_str();
    refresh.materialid.len = materialId.size();
    control.refreshmaterial = &refresh;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
    SendToManager(&frame, size);
    return 1;
}

int set_cId(int, json_object *value, void *)
{
    std::string cId = JsonInter::getstring(value, "cId");
    logcImpl(0, "Function/multiColor/multiColor.cpp:732", "property id: cId: %s\n", cId.c_str());
    if (cId.size()) {
        int cRFIDRefresh = JsonInter::getint(value, "cRFIDRefresh", 0);
        if (cRFIDRefresh == 1) {
            return refreshBox(cId);
        }
        return ModifyMaterial(value);
    }
    return -1;
}

int set_cRFIDRefresh(int, json_object *value, void *)
{
    std::string cId = JsonInter::getstring(value, "cId");
    if (cId.size()) {
        return refreshBox(cId);
    }
    return -1;
}

int set_feed(int, json_object *value, void *)
{
    int feed = JsonInter::getint(value, "feed", -1);
    int feedStateTemp2 = JsonInter::getint(value, "feedStateTemp2", -1);
    std::string cId = JsonInter::getstring(value, "cId");
    if (feed != -1) {
        logcImpl(0, "Function/multiColor/multiColor.cpp:763", "property id: feed, cId: %s\n", cId.c_str());
        logcImpl(0, "Function/multiColor/multiColor.cpp:764", "property id: feed, value: %d\n", feed);
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        LoadQuitMaterial material = LOAD_QUIT_MATERIAL__INIT;
        material.has_targettemp = 1;
        material.targettemp = feedStateTemp2;
        if (cId.size()) {
            material.has_materiaid = 1;
            material.materiaid.data = (uint8_t *)cId.c_str();
            material.materiaid.len = cId.size();
        }
        crealitycloud_updateattr(ATTR_STATE, "feedStateTemp2", &feedStateTemp2);
        if (feed == 1) {
            if (cId == "R1A" || !cId.size()) {
                control.loadmaterial = &material;
            } else {
                control.loadmulticolormaterial = &material;
            }
        } else if (feed == 0) {
            if (cId == "R1A" || !cId.size()) {
                control.quitmaterial = &material;
            } else {
                control.quitmulticolormaterial = &material;
            }
        }
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

/* Nothing calls it. */
int GetFeedState(int load, int quit)
{
    int state = 0;
    switch (load) {
    case 1:
        state = 101;
        break;
    case 2:
        state = 102;
        break;
    case 3:
        state = 103;
        break;
    case 4:
        state = 104;
        break;
    case 5:
        state = 105;
        break;
    case 6:
        state = 106;
        break;
    case 7:
        state = 107;
        break;
    default:
        break;
    }
    switch (quit) {
    case 1:
        state = 101;
        break;
    case 2:
        state = 111;
        break;
    case 3:
        state = 112;
        break;
    case 4:
        state = 113;
        break;
    case 5:
        state = 114;
        break;
    default:
        break;
    }
    return state;
}

int set_print_colorList(const std::string &gcodePath, json_object *list)
{
    if (!list) {
        return -1;
    }
    std::string colors;
    if (gcodePath.size()) {
        logcImpl(0, "Function/multiColor/multiColor.cpp:856", "set_print_colorList gcodePath: %s\n", gcodePath.c_str());
        idConversion conversion(gcodePath, FileManagerGetLocalGcodeFileInfoPath());
        colors = conversion.toMatch(list);
    } else {
        colors = idConversion::toMatchWithoutFile(list);
    }
    logcImpl(0, "Function/multiColor/multiColor.cpp:864", "set_print_colorList colors: %s\n", colors.c_str());
    if (colors.size()) {
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.has_multicolorautomatch = 1;
        control.multicolorautomatch.data = (uint8_t *)colors.c_str();
        control.multicolorautomatch.len = colors.size();
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
    }
    return 0;
}

void AskMaterialBoxConfig()
{
    MSG_FRAME_EMPTY(MSG_ORIGIN_APP_SERVER, 1150);
    SendToManager(&frame, size);
}

void HandleMaterialBoxConfig(MsgFrame *msg)
{
    MaterialBoxConfig *change = material_box_config__unpack(NULL, msg->len, msg->data);
    if (change == NULL) {
        logcImpl(2, "Function/multiColor/multiColor.cpp:891", "unpack failed\n");
        return;
    }
    if (change->has_filament_detect) {
        config.autoFeed = change->filament_detect;
    }
    if (change->has_filament_check_on_start) {
        config.selfTest = change->filament_check_on_start;
    }
    if (change->has_filament_auto_refill && config.autoRefill != change->filament_auto_refill) {
        config.autoRefill = change->filament_auto_refill;
        std::string now = std::to_string(time(NULL));
        logcImpl(1, "Function/multiColor/multiColor.cpp:905", "auto_refill cfsUpdateTime %s", now.c_str());
        crealitycloud_updateattr(ATTR_STATE, "cfsUpdateTime", &now);
    }
    if (change->has_filament_capacity_update) {
        config.autoUpdate = change->filament_capacity_update;
    }
    material_box_config__free_unpacked(change, NULL);
}

std::string GetParsedFile(const std::string &url) { return gcode.getFile(url); }

void SetEnableCfs(int enable)
{
    AppControlPrint control = APP_CONTROL_PRINT__INIT;
    control.has_enablecfs = 1;
    control.enablecfs = enable;
    if (!enable) {
        setFilament(rack.getDensity(), rack.getDiameter());
    }
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
    SendToManager(&frame, size);
}

std::string GetBoxVersion(unsigned int box)
{
    std::string boxId;
    switch (box) {
    case 4:
        boxId = "T1";
        break;
    case 5:
        boxId = "T2";
        break;
    case 6:
        boxId = "T3";
        break;
    case 7:
        boxId = "T4";
        break;
    default:
        break;
    }
    std::lock_guard<std::mutex> lock(boxMutex);
    std::map<std::string, appBoxInfo>::iterator found = boxes.find(boxId);
    if (found != boxes.end()) {
        return found->second.version;
    }
    return "";
}

int AreBoxesThere() { return boxesThere; }
