/* Information/printinfo.cpp of stock 1.1.8.0's app-server, 0x53378-0x54784: tells the cloud which print runs and which filament
 * it lacks. GPLv3. */
#include "printinfo.h"

#include <json-c/json.h>
#include <string.h>

#include <iostream>
#include <string>

/* The order of the includes is stock's: the constants and the inline functions of the headers lie in it. */
#include "JsonInter.h"
#include "crealityCloud.h"
#include "ServerMessage.h"
#include "Information/printIdProc.h"
#include "Function/multiColor/idConversion.h"
#include "FileManager.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "SystemServer.pb-c.h"
#include "logc.h"

/* PrintWorkInfo's startWay, as in master-server's Controller.c */
enum { START_SCREEN_POWER_LOSS = 2, START_APP, START_APP_POWER_LOSS, START_WEB_POWER_LOSS = 6 };

std::string printIdProc::printId = "";
int printIdProc::workId = 0;
std::string printIdProc::printFile = "";
int printIdProc::fromCloud;

static bool localFile;

void SetPrintLocalFile(bool local) { localFile = local; }

void RegisterPrintInfo()
{
    crealitycloud_registorattr(ATTR_STATE, "print", "", 3);
    crealitycloud_registorattr(ATTR_STATE, "printStartTime", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "videoElapse", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "nozzleMoveSnapshot", 0, 3);
    crealitycloud_registorattr(ATTR_TELEMETRY, "FilamentLen", 0, 3);
    crealitycloud_registorattr(ATTR_TELEMETRY, "dProgress", 0, 3);
    printIdProc::init();
}

static void RequestPrintId(std::string &workId, std::string &name, const std::string &photo)
{
    std::string printId = crealitycloud_local_print(workId, name, photo);
    if (printId.size()) {
        printIdProc::setPrintId(printId, true);
    }
}

static void SendInsufficientConsumables(const std::string &path, const std::string &printId)
{
    idConversion conversion(path, FileManagerGetLocalGcodeFileInfoPath());
    json_object *used = conversion.getUsed();
    if (used == NULL || json_object_array_length(used) == 0) {
        return;
    }
    json_object *consumables = GetInsufficientConsumables(used);
    if (consumables) {
        if (json_object_array_length(consumables) != 0) {
            json_object *all = json_object_new_object();
            json_object *insufficient = json_object_new_object();
            JsonInter::add(all, "insufficientConsumables", insufficient);
            JsonInter::add(insufficient, "printId", printId);
            JsonInter::add(insufficient, "Consumables", consumables);
            std::string text = json_object_to_json_string(all);
            logcImpl(1, "Information/printinfo.cpp:56", "insufficientConsumables: %s", text.c_str());
            crealitycloud_sendattr(text);
            json_object_put(all);
        } else {
            json_object_put(consumables);
        }
    }
    json_object_put(used);
}

void HandlePrintWork(MsgFrame *msg)
{
    PrintWorkInfo *info = print_work_info__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Information/printinfo.cpp:69", "unpack failed\n");
        return;
    }
    logcImpl(1, "Information/printinfo.cpp:74", "print work start id = %d", info->id);
    logcImpl(1, "Information/printinfo.cpp:75", "print work file name = %s", info->filename.data);
    logcImpl(1, "Information/printinfo.cpp:76", "print work photo = %s", info->photo.data);
    logcImpl(1, "Information/printinfo.cpp:77", "print work start time = %d", info->starttime);
    logcImpl(1, "Information/printinfo.cpp:78", "print work total time = %d", info->totaltime);
    std::string path((char *)info->filename.data, info->filename.len);
    path = path.c_str();
    std::string name = path.substr(path.rfind("/") + 1);
    crealitycloud_updateattr(ATTR_STATE, "print", &name);
    crealitycloud_updateattr(ATTR_STATE, "printStartTime", &info->starttime);
    crealitycloud_updateattr(ATTR_TELEMETRY, "FilamentLen", &info->consumables);
    if (info->startway != START_APP) {
        if (info->startway == START_APP_POWER_LOSS || info->startway == START_SCREEN_POWER_LOSS ||
            info->startway == START_WEB_POWER_LOSS) {
            if (info->printid.len != 0 && info->printid.data != NULL) {
                std::string printId((char *)info->printid.data, info->printid.len);
                printIdProc::setPrintId(printId, true);
            }
            std::string printId = printIdProc::getPrintId();
            crealitycloud_updateattr(ATTR_STATE, "printId", &printId);
        } else if (info->id != printIdProc::getWorkId()) {
            std::string workId;
            logcImpl(1, "Information/printinfo.cpp:104", "print work printid = %d:%s", info->printid.len, info->printid.data);
            if (info->printid.len != 0) {
                std::string printId((char *)info->printid.data, info->printid.len);
                printIdProc::setPrintId(printId, true);
            } else {
                workId = std::to_string(info->id);
            }
            std::string photo((char *)info->photo.data, info->photo.len);
            RequestPrintId(workId, name, photo);
        }
    } else {
        if (localFile) {
            std::string workId;
            std::string photo((char *)info->photo.data, info->photo.len);
            RequestPrintId(workId, name, photo);
        }
    }
    printIdProc::setWork(info->id, path);
    localFile = false;
    logcImpl(1, "Information/printinfo.cpp:126", "print work start way = %d", info->startway);
    std::string printId = printIdProc::getPrintId();
    SendInsufficientConsumables(path, printId);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_APP_SERVER, 1155, printId.c_str(), printId.length());
    size_t size = printId.length() + offsetof(MsgFrame, data);
    SendToManager(&frame, size);
    print_work_info__free_unpacked(info, NULL);
}

void HandleDelayImage(MsgFrame *msg)
{
    DelayImagePrefer *prefer = delay_image_prefer__unpack(NULL, msg->len, msg->data);
    if (prefer == NULL) {
        logcImpl(2, "Information/printinfo.cpp:138", "unpack failed\n");
        return;
    }
    if (prefer->has_sw) {
        logcImpl(1, "Information/printinfo.cpp:143", "delay image prefer sw = %d", prefer->sw);
        crealitycloud_updateattr(ATTR_STATE, "videoElapse", &prefer->sw);
    }
    if (prefer->has_location) {
        logcImpl(1, "Information/printinfo.cpp:147", "delay image prefer location = %d", prefer->location);
        crealitycloud_updateattr(ATTR_STATE, "nozzleMoveSnapshot", &prefer->sw);
    }
    delay_image_prefer__free_unpacked(prefer, NULL);
}
