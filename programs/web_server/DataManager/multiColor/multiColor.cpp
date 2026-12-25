/* The page's commands for the CFS boxes and the reel on the rack. web-server 1.1.8.0's DataManager/multiColor/multiColor.cpp
 * (0x8b630-0x917e4). Its commands heat, feed filament and print. GPLv3. */
#include "materialInfo.h"

#include <semaphore.h>
#include <stdio.h>
#include <string.h>

#include <iostream>

#include "DataManager/AttributeProc.h"
#include "FileManager.h"
#include "JsonUtil.hpp"
#include "MsgFrame.h"
#include "Message/ServerMessage.h"
#include "MsgSend.h"
#include "Server/WebSocket.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "idConversion.h"
#include "logc.h"
#include "multiColor.h"

#define BOX_TEXT (1024 * 1024)
#define NOT_GIVEN -1

BoxList boxList;
static SystemCmdShm boxShm;

void multiColorInit()
{
    AttributeProc::GetInstance()->addAttribute("cfsConnect", 0, 0);
    askBoxConfig();
}

int multiColorRelease()
{
    if (boxShm.status != 1) {
        logcImpl(2, "DataManager/multiColor/multiColor.cpp:18", "shm no read\n");
        return -1;
    }
    if (boxShm.held) {
        sem_post(boxShm.sem);
        boxShm.held = 0;
    }
    return 0;
}

void UserGetMaterialBoxsResult(MsgFrame *)
{
    if (boxShm.status != 1) {
        boxShm = SystemCmdShmOpen("/materail_box_sem", "/materail_box_shm", 0, 0);
    }
    char text[BOX_TEXT] = {0};
    SystemCmdShmRead(&boxShm, text, sizeof(text));
    bool binStatusChanged = false;
    if (boxList.updateBoxs(text, &binStatusChanged)) {
        json_object *info = boxList.toJson();
        if (info) {
            std::string message = json_object_to_json_string(info);
            json_object_put(info);
            logcImpl(1, "DataManager/multiColor/multiColor.cpp:45", "boxinfo to web:%s", message.c_str());
            WebSocket::GetInstance()->sendAll(message);
        }
    }
    if (binStatusChanged) {
        logcImpl(1, "DataManager/multiColor/multiColor.cpp:50", "%s binStatusChanged", __func__);
        json_object *status = boxList.getMaterialBinStatus(-1);
        if (status) {
            json_object *root = json_object_new_object();
            if (root) {
                json_object_object_add(root, "materialBinStatus", status);
                std::string message = json_object_to_json_string(root);
                json_object_put(root);
                WebSocket::GetInstance()->sendAll(message);
                return;
            }
        }
    }
}

void procModifyMaterial(MsgFrame *msg)
{
    MutableTypeData *data = mutable_type_data__unpack(NULL, msg->len, msg->data);
    if (data == NULL) {
        logcImpl(2, "DataManager/multiColor/multiColor.cpp:66", "unpack failed\n");
        return;
    }
    logcImpl(1, "DataManager/multiColor/multiColor.cpp:70", "sync modify material info");
    if (data->has_bytes_v) {
        std::string text((char *)data->bytes_v.data, data->bytes_v.len);
        boxList.modify(text.c_str());
        json_object *info = boxList.toJson();
        if (info) {
            std::string message = json_object_to_json_string(info);
            json_object_put(info);
            logcImpl(1, "DataManager/multiColor/multiColor.cpp:80", "modify boxinfo to web:%s", message.c_str());
            WebSocket::GetInstance()->sendAll(message);
        }
    } else {
        logcImpl(2, "DataManager/multiColor/multiColor.cpp:84", "Error control instruction\n");
    }
    mutable_type_data__free_unpacked(data, NULL);
}

std::string refreshBoxProc(json_object *obj, int)
{
    int boxId = get_int(obj, "boxId", -1);
    int materialId = get_int(obj, "materialId", -1);
    logcImpl(1, "DataManager/multiColor/multiColor.cpp:93", "refreshBoxProc, boxid: %d\n", boxId);
    logcImpl(1, "DataManager/multiColor/multiColor.cpp:94", "refreshBoxProc, materialId: %d\n", materialId);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    RefreshRfidMaterial refresh = REFRESH_RFID_MATERIAL__INIT;
    if (boxId != -1 && materialId != -1) {
        refresh.has_boxid = 1;
        refresh.boxid = boxId;
        refresh.has_materialid = 1;
        std::string letter = Reel::toLetter(materialId);
        refresh.materialid.data = (uint8_t *)letter.c_str();
        refresh.materialid.len = letter.size();
    } else {
        refresh.has_allrefresh = 1;
        refresh.allrefresh = 1;
    }
    print.refreshmaterial = &refresh;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string colorMatchProc(json_object *obj, int)
{
    std::string path = get_string(obj, "path");
    json_object *list = get_array(obj, "list");
    if (!list) {
        return "";
    }
    logcImpl(0, "DataManager/multiColor/multiColor.cpp:125", "colorMatchProc gcodePath: %s\n", path.c_str());
    IdConversion conversion(path, "");
    std::string colors = conversion.toMatch(list);
    logcImpl(0, "DataManager/multiColor/multiColor.cpp:128", "colorMatchProc colors: %s\n", colors.c_str());
    if (colors.size()) {
        WebControlPrint print = WEB_CONTROL_PRINT__INIT;
        print.has_multicolorautomatch = 1;
        print.multicolorautomatch.data = (uint8_t *)colors.c_str();
        print.multicolorautomatch.len = colors.size();
        MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
        sendToMaster(&frame, size);
    }
    return "";
}

std::string reqColorMatchProc(json_object *obj, int)
{
    std::string path = get_string(obj);
    IdConversion conversion(path, FileManagerGetLocalGcodeFileInfoPath());
    json_object *root = json_object_new_object();
    json_object *match = json_object_new_object();
    addJson(root, "colorMatch", match);
    addJson(match, "path", path);
    json_object *list = conversion.getFilaments();
    if (list) {
        addJson(match, "list", list);
    } else {
        addJson(match, "list", json_object_new_array());
    }
    std::string text = json_object_to_json_string(root);
    json_object_put(root);
    return text;
}

static std::string getFilamentId(const std::string &type, const std::string &brand, std::string name)
{
    std::string id;
    json_object *database = json_object_from_file(FileManagerGetMaterialDatabasePath());
    if (!database) {
        return "";
    }
    json_object *list = get_array(get_object(database, "result"), "list");
    if (list) {
        for (size_t i = 0; i < json_object_array_length(list); i++) {
            json_object *material = json_object_array_get_idx(list, i);
            json_object *base = get_object(material, "base");
            std::string baseType = get_string(base, "meterialType");
            std::string baseBrand = get_string(base, "brand");
            std::string baseName = get_string(base, "name");
            if (baseType == type && baseBrand == brand && baseName == name) {
                id = get_string(base, "id");
                break;
            }
        }
    }
    json_object_put(database);
    logcImpl(1, "DataManager/multiColor/multiColor.cpp:189", "getFilamentId id:%s\n", id.c_str());
    return id;
}

std::string modifyMaterialProc(json_object *obj, int)
{
    int boxId = get_int(obj, "boxId", -1);
    int materialId = get_int(obj, "id", -1);
    if (boxId == -1 || materialId == -1) {
        return "";
    }
    std::string color = toPrinterColor(get_string(obj, "color"));
    std::string type = get_string(obj, "type");
    double minTemp = get_double(obj, "minTemp", NOT_GIVEN);
    double maxTemp = get_double(obj, "maxTemp", NOT_GIVEN);
    double pressure = get_double(obj, "pressure", NOT_GIVEN);
    std::string vendor = get_string(obj, "vendor");
    std::string name = get_string(obj, "name");
    std::string filamentId = getFilamentId(type, vendor, name);
    json_object *root = json_object_new_object();
    json_object *material = json_object_new_object();
    if (boxId == 0) {
        addJson(root, "rackMaterial", material);
        if (boxList.getRfid(0, 0) == RFID_READ) {
            filamentId = "1" + filamentId;
        } else {
            filamentId = "0" + filamentId;
        }
    } else {
        std::string box = BoxInfo::toText(boxId);
        std::string letter = Reel::toLetter(materialId);
        addJson(root, "Material", material);
        addJson(material, "boxID", box);
        addJson(material, "materialId", letter);
        filamentId = "0" + filamentId;
    }
    addJson(material, "filamentId", filamentId);
    addJson(material, "color", color);
    addJson(material, "materialType", type);
    if (minTemp != NOT_GIVEN) {
        addJson(material, "minTemp", (int)minTemp);
    }
    if (maxTemp != NOT_GIVEN) {
        addJson(material, "maxTemp", (int)static_cast<const double &>(maxTemp));
    }
    if (pressure != NOT_GIVEN) {
        addJson(material, "pressure", std::to_string(pressure));
    }
    addJson(material, "brand", vendor);
    addJson(material, "name", name);
    std::string text = json_object_to_json_string(root);
    json_object_put(root);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    MutableTypeData data = MUTABLE_TYPE_DATA__INIT;
    data.has_bytes_v = 1;
    data.bytes_v.data = (uint8_t *)text.c_str();
    data.bytes_v.len = text.size();
    print.modifymaterial = &data;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    logcImpl(1, "DataManager/multiColor/multiColor.cpp:253", "set to master: %s\n", text.c_str());
    return "";
}

std::string dryBoxProc(json_object *obj, int)
{
    if (!obj) {
        return "param error";
    }
    int addr = get_int(obj, "addr", -1);
    if (addr == -1) {
        return "param error";
    }
    int num = get_int(obj, "num", -1);
    if (num == -1) {
        return "param error";
    }
    int dryMode = get_int(obj, "dryMode", -1);
    if (dryMode == -1) {
        return "param error";
    }
    int targetTemp = get_int(obj, "targetTemp", -1);
    if (targetTemp == -1) {
        return "param error";
    }
    int totalTime = get_int(obj, "totalTime", -1);
    if (totalTime == -1) {
        return "param error";
    }
    json_object *types = get_array(obj, "materialType");
    DryBox dryBox = DRY_BOX__INIT;
    dryBox.boxid = addr;
    dryBox.has_storeid = 1;
    dryBox.storeid = num;
    dryBox.mode = dryMode;
    dryBox.has_temp = 1;
    dryBox.temp = targetTemp;
    dryBox.has_time = 1;
    dryBox.time = totalTime;
    std::string text;
    if (types) {
        int count = json_object_array_length(types);
        if (count > 0) {
            for (int i = 0; i < count; i++) {
                json_object *type = json_object_array_get_idx(types, i);
                text += get_string(type);
                if (i < count - 1) {
                    text += ",";
                }
            }
            dryBox.has_materialtype = 1;
            dryBox.materialtype.data = (uint8_t *)text.c_str();
            dryBox.materialtype.len = text.size();
        }
    }
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.dryboxproc = &dryBox;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string autoDryProc(json_object *obj, int)
{
    if (!obj) {
        return "param error";
    }
    int addr = get_int(obj, "addr", -1);
    if (addr == -1) {
        return "param error";
    }
    int choice = get_int(obj, "keepDryBinChoice", -1);
    if (choice == -1) {
        return "param error";
    }
    int enable = get_int(obj, "enable", -1);
    if (enable == -1) {
        return "param error";
    }
    DryBox dryBox = DRY_BOX__INIT;
    dryBox.boxid = addr;
    dryBox.has_storeid = 1;
    dryBox.storeid = choice;
    dryBox.mode = 5;
    dryBox.has_autosw = 1;
    dryBox.autosw = enable;
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.dryboxproc = &dryBox;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string dryPauseProc(json_object *obj, int)
{
    if (!obj) {
        return "param error";
    }
    int addr = get_int(obj, "addr", -1);
    if (addr == -1) {
        return "param error";
    }
    int num = get_int(obj, "num", -1);
    if (num == -1) {
        return "param error";
    }
    int isContinue = get_int(obj, "dryPauseContinue", -1);
    if (isContinue == -1) {
        return "param error";
    }
    DryBox dryBox = DRY_BOX__INIT;
    dryBox.boxid = addr;
    dryBox.has_storeid = 1;
    dryBox.storeid = num;
    dryBox.mode = isContinue == 0 ? 7 : 8;
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.dryboxproc = &dryBox;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string autoHumProc(json_object *obj, int)
{
    if (!obj) {
        return "param error";
    }
    int addr = get_int(obj, "addr", -1);
    if (addr == -1) {
        return "param error";
    }
    int choice = get_int(obj, "keepHumidityBinChoice", -1);
    if (choice == -1) {
        return "param error";
    }
    int enable = get_int(obj, "enable", -1);
    if (enable == -1) {
        return "param error";
    }
    DryBox dryBox = DRY_BOX__INIT;
    dryBox.boxid = addr;
    dryBox.has_storeid = 1;
    dryBox.storeid = choice;
    dryBox.mode = 6;
    dryBox.has_autodehumidifysw = 1;
    dryBox.autodehumidifysw = enable;
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.dryboxproc = &dryBox;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string feedProc(json_object *obj, int)
{
    int boxId = get_int(obj, "boxId", -1);
    int materialId = get_int(obj, "materialId", -1);
    int isFeed = get_int(obj, "isFeed", -1);
    logcImpl(1, "DataManager/multiColor/multiColor.cpp:385", "feedProc isFeed:%d,boxid:%d,materialId:%d\n", isFeed, boxId, materialId);
    if (boxId != -1 && materialId != -1 && isFeed != -1) {
        std::string cId = BoxInfo::toText(boxId) + Reel::toLetter(materialId);
        logcImpl(0, "DataManager/multiColor/multiColor.cpp:390", "property id: feed, cId: %s\n", cId.c_str());
        logcImpl(0, "DataManager/multiColor/multiColor.cpp:391", "property id: feed, isFeed: %d\n", isFeed);
        WebControlPrint print = WEB_CONTROL_PRINT__INIT;
        LoadQuitMaterial material = LOAD_QUIT_MATERIAL__INIT;
        material.has_materiaid = 1;
        material.materiaid.data = (uint8_t *)cId.c_str();
        material.materiaid.len = cId.size();
        if (isFeed == 1) {
            if (boxId == 0) {
                print.loadmaterial = &material;
            } else {
                print.loadmulticolormaterial = &material;
            }
        } else {
            if (boxId == 0) {
                print.quitmaterial = &material;
            } else {
                print.quitmulticolormaterial = &material;
            }
        }
        MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
        sendToMaster(&frame, size);
    }
    return "";
}

std::string multiColorPrintProc(json_object *obj, int)
{
    std::string gcode = get_string(obj, "gcode");
    std::string printId = get_string(obj, "printId");
    logcImpl(1, "DataManager/multiColor/multiColor.cpp:419", "multiColorPrintProc gcodepath: %s", gcode.c_str());
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_print = 1;
    print.print.data = (uint8_t *)gcode.c_str();
    print.print.len = gcode.size();
    if (printId.size()) {
        print.has_printid = 1;
        print.printid.data = (uint8_t *)printId.c_str();
        print.printid.len = printId.size();
    }
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string reqMaterialBoxsInfoProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/multiColor/multiColor.cpp:441", "property id: reqMaterialBoxsInfoProc, value: %d\n", value);
    if (value == 1 && AttributeProc::GetInstance()->getState().hasCfs) {
        if (boxShm.status != 1) {
            boxShm = SystemCmdShmOpen("/materail_box_sem", "/materail_box_shm", 0, 0);
        }
        char text[BOX_TEXT] = {0};
        SystemCmdShmRead(&boxShm, text, sizeof(text));
        boxList.set(text);
        json_object *info = boxList.toJson();
        if (info) {
            std::string message = json_object_to_json_string(info);
            json_object_put(info);
            return message;
        }
    }
    return "";
}

static std::string boxConfigToJson()
{
    json_object *root = json_object_new_object();
    json_object *config = json_object_new_object();
    addJson(root, "boxConfig", config);
    addJson(config, "autoRefill", boxList.config.autoRefill);
    addJson(config, "cAutoFeed", boxList.config.autoFeed);
    addJson(config, "cSelfTest", boxList.config.selfTest);
    addJson(config, "cAutoUpdateFilament", boxList.config.autoUpdate);
    std::string text = json_object_to_json_string(root);
    json_object_put(root);
    return text;
}

void askBoxConfig()
{
    MSG_FRAME_EMPTY(MSG_ORIGIN_WEB_SERVER, 1841);
    sendToMaster(&frame, size);
}

void procBoxConfig(MsgFrame *msg)
{
    MaterialBoxConfig *change = material_box_config__unpack(NULL, msg->len, msg->data);
    if (change == NULL) {
        logcImpl(2, "DataManager/multiColor/multiColor.cpp:486", "unpack failed\n");
        return;
    }
    if (change->has_filament_detect) {
        boxList.config.autoFeed = change->filament_detect;
    }
    if (change->has_filament_check_on_start) {
        boxList.config.selfTest = change->filament_check_on_start;
    }
    if (change->has_filament_auto_refill) {
        boxList.config.autoRefill = change->filament_auto_refill;
    }
    if (change->has_filament_capacity_update) {
        boxList.config.autoUpdate = change->filament_capacity_update;
    }
    logcImpl(1, "DataManager/multiColor/multiColor.cpp:505", "BoxConfig detect:%d check_on_start:%d auto_refill:%d capacity_update:%d\n",
             boxList.config.autoFeed, boxList.config.selfTest, boxList.config.autoRefill, boxList.config.autoUpdate);
    material_box_config__free_unpacked(change, NULL);
    std::string text = boxConfigToJson();
    logcImpl(1, "DataManager/multiColor/multiColor.cpp:508", "boxconfig to web:%s", text.c_str());
    WebSocket::GetInstance()->sendAll(text);
}

std::string reqBoxConfigProc(json_object *, int)
{
    return boxConfigToJson();
}

std::string boxConfigProc(json_object *obj, int)
{
    int autoFeed = get_int(obj, "cAutoFeed", -1);
    int autoRefill = get_int(obj, "autoRefill", -1);
    int selfTest = get_int(obj, "cSelfTest", -1);
    int autoUpdate = get_int(obj, "cAutoUpdateFilament", -1);
    MaterialBoxConfig config = MATERIAL_BOX_CONFIG__INIT;
    if (autoFeed != -1) {
        boxList.config.autoFeed = autoFeed;
        config.has_filament_detect = 1;
        config.filament_detect = autoFeed;
    }
    if (autoRefill != -1) {
        boxList.config.autoRefill = autoRefill;
        config.has_filament_auto_refill = 1;
        config.filament_auto_refill = autoRefill;
    }
    if (selfTest != -1) {
        boxList.config.selfTest = selfTest;
        config.has_filament_check_on_start = 1;
        config.filament_check_on_start = selfTest;
    }
    if (autoUpdate != -1) {
        boxList.config.autoUpdate = autoUpdate;
        config.has_filament_capacity_update = 1;
        config.filament_capacity_update = autoUpdate;
    }
    logcImpl(1, "DataManager/multiColor/multiColor.cpp:551", "set BoxConfig detect:%d check_on_start:%d auto_refill:%d capacity_update:%d\n",
             boxList.config.autoFeed, boxList.config.selfTest, boxList.config.autoRefill, boxList.config.autoUpdate);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.materialboxconfig = &config;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

/* Nothing calls it. */
int getFeedState(int load, int quit)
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

void setPrintFrom(int from)
{
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_enablecfs = 1;
    print.enablecfs = from;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
}

/* The answer to a fault of a print or of the CFS: 0 tries again, 1 gives up. */
std::string errorHandlingProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_clearfaultcode = 1;
    int faultCode = AttributeProc::GetInstance()->getState().faultCode;
    if (faultCode == 101 || faultCode == 103 || faultCode == 104) {
        if (value == 0) {
            print.has_pause = 1;
            print.pause = 0;
        }
    } else {
        switch (value) {
        case 0:
            print.has_retrymaterialbox = 1;
            break;
        case 1:
            print.has_clearmaterialbox = 1;
            break;
        case 2:
            print.has_retrymotor = 1;
            break;
        }
    }
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

/* Nothing calls it. */
int multiColorIsConnected()
{
    return boxList.isConnected;
}

std::string getMaterialBinStatus(json_object *obj, int)
{
    static const char *const noStatus = " { \"materialBinStatus\":[] } ";
    if (!obj) {
        logcImpl(3, "DataManager/multiColor/multiColor.cpp:676", "%s null input json object", __func__);
        return noStatus;
    }
    int addr = get_int(obj, "addr", -2);
    if (addr == -2) {
        logcImpl(3, "DataManager/multiColor/multiColor.cpp:681", "%s input attribute missing: addr", __func__);
        return noStatus;
    }
    json_object *status = boxList.getMaterialBinStatus(addr);
    if (!status) {
        return noStatus;
    }
    json_object *root = json_object_new_object();
    if (!root) {
        return noStatus;
    }
    json_object_object_add(root, "materialBinStatus", status);
    std::string text = json_object_to_json_string(root);
    json_object_put(root);
    return text;
}
