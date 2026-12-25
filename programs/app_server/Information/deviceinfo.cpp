/* Information/deviceinfo.cpp of stock 1.1.8.0's app-server, 0x54cf0-0x5910c: temperatures, fans, position, network and the state of
 * the print as the cloud sees them. GPLv3. */
#include "deviceinfo.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <iostream>
#include <string>
#include <vector>

/* The order of the includes is stock's: the constants and the inline functions of the headers lie in it. */
#include "crealityCloud.h"
#include "ServerMessage.h"
#include "Function/multiColor/materialInfo.h"
#include "multiColor.h"
#include "Information/printIdProc.h"
#include "MsgFrame.h"
#include "ShareStatePicture.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "logc.h"
#include "systemconfig.h"

#define MODEL_TWO_BEDS 1002

static struct {
    char sdPath[256];
    char udiskPath[256];
    int autoLeveling;
    int state; /* the cloud's number */
    int bedTemp;
    int nozzleTemp;
    int boxTemp;
    int consumables;
    int ethernetExists;
    int wifiState;
    int error;
    int deviceStatus;
} info;

int GetFilamentWeight(int length)
{
    double radius = filamentDiameter / 20;
    double weight = radius * 3.14 * radius * (length / 10) * filamentDensity;
    return weight;
}

static int ToCloudState(int printState)
{
    int state = 0;
    switch (printState) {
    case 0:
        state = 0;
        if (state == info.state) {
            break;
        }
        if (printIdProc::isFromCloud() != 2) {
            std::string printId = "";
            crealitycloud_updateattr(ATTR_STATE, "printId", &printId);
            crealitycloud_set_printid(printId);
        }
        break;
    case 10:
        state = 9;
        break;
    case 1:
        state = 1;
        break;
    case 11:
        state = 6;
        break;
    case 2:
        state = 5;
        break;
    case 12:
        state = 8;
        break;
    case 30:
        state = 1;
        break;
    case 3:
        state = 2;
        break;
    case 4:
        state = 3;
        break;
    case 13:
        state = 7;
        break;
    case 5:
        state = 4;
        break;
    case 6:
        state = 0;
        if (state == info.state) {
            break;
        }
        if (printIdProc::isFromCloud() == 0) {
            std::string printId = "";
            crealitycloud_updateattr(ATTR_STATE, "printId", &printId);
            crealitycloud_set_printid(printId);
        }
        break;
    }
    if (state != info.state && state != 0) {
        std::string printId = printIdProc::getPrintId();
        crealitycloud_updateattr(ATTR_STATE, "printId", &printId);
    }
    if (printState == 3 || printState == 4 || printState == 5) {
        std::string printId = "";
        printIdProc::setPrintId(printId, false);
        printIdProc::setPrintFile("");
        printIdProc::setFromCloud(0);
    }
    return state;
}

static int ToFeedState(int load, int quit)
{
    int state = 0;
    switch (load) {
    case 11:
        state = 1;
        break;
    case 12:
        state = 2;
        break;
    case 13:
        state = 3;
        break;
    case 31:
        state = 101;
        break;
    case 32:
        state = 103;
        break;
    case 33:
        state = 104;
        break;
    case 34:
        state = 105;
        break;
    case 35:
        state = 107;
        break;
    case 36:
        state = 3;
        break;
    }
    switch (quit) {
    case 11:
        state = 11;
        break;
    case 12:
        state = 12;
        break;
    case 13:
        state = 13;
        break;
    case 14:
        state = 14;
        break;
    case 31:
        state = 111;
        break;
    case 32:
        state = 112;
        break;
    case 33:
        state = 113;
        break;
    case 34:
        state = 14;
        break;
    }
    return state;
}

static int ToSelfTest(int stage)
{
    int state = 0;
    if (GetEnableSelfTest() == 1) {
        if (stage > 0 && stage <= 99) {
            state = 2;
        } else if (stage == 100) {
            state = 3;
        }
    }
    return state;
}

static void SendAutoLeveling(int progress, int deviceStatus)
{
    int state = 0;
    if (progress == 100) {
        state = 2;
    } else if (progress == 0 && deviceStatus == 3) {
        state = 1;
    }
    crealitycloud_updateattr(ATTR_STATE, "autoLeveling", &state);
}

void RegisterDeviceInfo()
{
    memset(&info, 0, sizeof(info));
    crealitycloud_registorattr(ATTR_STATE, "connect", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "tfCard", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "video", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "video1", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "machineStatus", 0, 0);
    crealitycloud_registorattr(ATTR_STATE, "state", 0, 0);
    crealitycloud_registorattr(ATTR_STATE, "printId", "", 4);
    std::vector<std::string> others = {"printId"};
    crealitycloud_addtogethor("state", others);
    crealitycloud_registorattr(ATTR_STATE, "modelFan", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "caseFan", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "auxiliaryFan", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "modelFanPct", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "caseFanPct", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "auxiliaryFanPct", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "report_consumables", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "nozzleTemp2", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "bedTemp2", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "boxTemp2", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "TotalLayer", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "err", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "errSubType", "", 3);
    others = {"errSubType"};
    crealitycloud_addtogethor("err", others);
    crealitycloud_registorattr(ATTR_STATE, "repoPlrStatus", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "autoLeveling", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "withSelfTest", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "feedState", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "speedMode", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "selfTestStep", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "zOffset", "", 3);
    crealitycloud_registorattr(ATTR_STATE, "netIP", "", 3);
    crealitycloud_registorattr(ATTR_STATE, "chatteringOpt", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "nozzleMaterailStatus", 0, 3);
    crealitycloud_registorattr(ATTR_TELEMETRY, "curFeedratePct", 0, 3);
    crealitycloud_registorattr(ATTR_TELEMETRY, "curFlowratePct", 0, 3);
    crealitycloud_registorattr(ATTR_TELEMETRY, "printProgress", 0, 3);
    crealitycloud_registorattr(ATTR_TELEMETRY, "nozzleTemp", 0, 3);
    crealitycloud_registorattr(ATTR_TELEMETRY, "bedTemp", 0, 3);
    crealitycloud_registorattr(ATTR_TELEMETRY, "boxTemp", 0, 3);
    crealitycloud_registorattr(ATTR_TELEMETRY, "printJobTime", 0, 3);
    crealitycloud_registorattr(ATTR_TELEMETRY, "printLeftTime", 0, 3);
    crealitycloud_registorattr(ATTR_TELEMETRY, "ConsumablesLen", 0, 3);
    crealitycloud_registorattr(ATTR_TELEMETRY, "ConsumablesWeight", 0, 3);
    crealitycloud_registorattr(ATTR_TELEMETRY, "layer", 0, 3);
    crealitycloud_registorattr(ATTR_TELEMETRY, "curPosition", "", 3);
    crealitycloud_registorattr(ATTR_TELEMETRY, "curHome", "", 3);
}

/* The cable's link and the WLAN share a gateway: the one that is left asks for its address again. */
static void RenewAddress(int wifiChanged)
{
    if (!wifiChanged) {
        if (info.ethernetExists == 0 && info.wifiState == 1) {
            logcImpl(1, "Information/deviceinfo.cpp:222", "set wlan0 default");
            system("udhcpc -i wlan0 -q");
        }
    } else {
        if (info.ethernetExists == 1 && info.wifiState == 0) {
            logcImpl(1, "Information/deviceinfo.cpp:229", "set eth0 default");
            system("udhcpc -i eth0 -q");
        }
    }
}

void UpdateDeviceState(DeviceState state)
{
    int bed = 0;
    if (GetModel() == MODEL_TWO_BEDS) {
        bed = 1;
    }
    crealitycloud_updateattr(ATTR_STATE, "connect", &state.klipperReady);
    crealitycloud_updateattr(ATTR_STATE, "tfCard", &state.configReady);
    crealitycloud_updateattr(ATTR_STATE, "video", &state.cameraIsExist[0]);
    crealitycloud_updateattr(ATTR_STATE, "video1", &state.cameraIsExist[1]);
    crealitycloud_updateattr(ATTR_STATE, "machineStatus", &state.deviceStatus);
    int cloudState = ToCloudState(state.printState);
    crealitycloud_updateattr(ATTR_STATE, "state", &cloudState);
    crealitycloud_updateattr(ATTR_STATE, "modelFan", &state.fanState[0]);
    crealitycloud_updateattr(ATTR_STATE, "caseFan", &state.fanState[1]);
    crealitycloud_updateattr(ATTR_STATE, "auxiliaryFan", &state.fanState[2]);
    crealitycloud_updateattr(ATTR_STATE, "modelFanPct", &state.fanPercentage[0]);
    crealitycloud_updateattr(ATTR_STATE, "caseFanPct", &state.fanPercentage[1]);
    crealitycloud_updateattr(ATTR_STATE, "auxiliaryFanPct", &state.fanPercentage[2]);
    int nozzleMaterial = 0;
    if (!state.materialDetector[0] && !state.materialDetector[1]) {
        nozzleMaterial = 0;
    } else {
        nozzleMaterial = 1;
    }
    crealitycloud_updateattr(ATTR_STATE, "nozzleMaterailStatus", &nozzleMaterial);
    crealitycloud_updateattr(ATTR_STATE, "report_consumables", &state.materialDetect);
    int nozzleTarget = state.nozzleTarget[0] / 100;
    crealitycloud_updateattr(ATTR_STATE, "nozzleTemp2", &nozzleTarget);
    int bedTarget = state.bedTarget[bed] / 100;
    crealitycloud_updateattr(ATTR_STATE, "bedTemp2", &bedTarget);
    int boxTarget = state.chamberTarget[0] / 100;
    crealitycloud_updateattr(ATTR_STATE, "boxTemp2", &boxTarget);
    crealitycloud_updateattr(ATTR_STATE, "TotalLayer", &state.layerCount);
    std::string errSubType = state.fault.value;
    crealitycloud_updateattr(ATTR_STATE, "errSubType", &errSubType);
    info.error = state.fault.code;
    crealitycloud_updateattr(ATTR_STATE, "err", &state.fault.code);
    crealitycloud_updateattr(ATTR_STATE, "repoPlrStatus", &state.repoPlrStatus);
    SendAutoLeveling(state.autoLevelProgress, state.deviceStatus);
    int selfTest = ToSelfTest(state.prepareStage);
    crealitycloud_updateattr(ATTR_STATE, "withSelfTest", &selfTest);
    int feedState = ToFeedState(state.loadMaterial, state.quitMaterial);
    if (feedState != -1) {
        crealitycloud_updateattr(ATTR_STATE, "feedState", &feedState);
    }
    crealitycloud_updateattr(ATTR_STATE, "speedMode", &state.qmodeFlag);
    crealitycloud_updateattr(ATTR_STATE, "selfTestStep", &state.prepareStage);
    crealitycloud_updateattr(ATTR_TELEMETRY, "curFeedratePct", &state.printSpeed);
    crealitycloud_updateattr(ATTR_TELEMETRY, "curFlowratePct", &state.printFlow);
    int progress = state.printProgress / 100;
    crealitycloud_updateattr(ATTR_TELEMETRY, "printProgress", &progress);
    int nozzleTemp = state.nozzleTemp[0] / 100;
    if (abs(info.nozzleTemp - nozzleTemp) > 1) {
        crealitycloud_updateattr(ATTR_TELEMETRY, "nozzleTemp", &nozzleTemp);
        info.nozzleTemp = nozzleTemp;
    }
    int bedTemp = state.bedTemp[bed] / 100;
    if (abs(info.bedTemp - bedTemp) > 1) {
        crealitycloud_updateattr(ATTR_TELEMETRY, "bedTemp", &bedTemp);
        info.bedTemp = bedTemp;
    }
    int boxTemp = state.chamberTemp[0] / 100;
    if (abs(info.boxTemp - boxTemp) > 1) {
        crealitycloud_updateattr(ATTR_TELEMETRY, "boxTemp", &boxTemp);
        info.boxTemp = boxTemp;
    }
    crealitycloud_updateattr(ATTR_TELEMETRY, "printJobTime", &state.printTime);
    crealitycloud_updateattr(ATTR_TELEMETRY, "printLeftTime", &state.remainTime);
    if ((unsigned int)info.consumables != state.filamentUsed) {
        info.consumables = state.filamentUsed;
        int weight = GetFilamentWeight(state.filamentUsed / 100);
        crealitycloud_updateattr(ATTR_TELEMETRY, "ConsumablesWeight", &weight);
        int length = state.filamentUsed / 100;
        crealitycloud_updateattr(ATTR_TELEMETRY, "ConsumablesLen", &length);
    }
    crealitycloud_updateattr(ATTR_TELEMETRY, "layer", &state.currentLayer);
    char position[32] = {0};
    snprintf(position, sizeof(position), "X:%.2f Y:%.2f Z:%.2f", state.livePosition.x / 1000.0,
             state.livePosition.y / 1000.0, state.livePosition.z / 1000.0);
    std::string curPosition = position;
    crealitycloud_updateattr(ATTR_TELEMETRY, "curPosition", &curPosition);
    char homed[32] = {0};
    snprintf(homed, sizeof(homed), "X:%d Y:%d Z:%d", state.homed.x, state.homed.y, state.homed.z);
    std::string curHome = homed;
    crealitycloud_updateattr(ATTR_TELEMETRY, "curHome", &curHome);
    info.state = cloudState;
    info.deviceStatus = state.deviceStatus;
    info.autoLeveling = state.autoLevelProgress;
    bzero(info.sdPath, sizeof(info.sdPath));
    strcat(info.sdPath, state.gcodePath);
    bzero(info.udiskPath, sizeof(info.udiskPath));
    strcat(info.udiskPath, state.udiskPath);
    if (info.ethernetExists != state.ethernetPlugged) {
        info.ethernetExists = state.ethernetPlugged;
        logcImpl(1, "Information/deviceinfo.cpp:348", "ethernetExists : %d", info.ethernetExists);
        RenewAddress(0);
    }
}

void UpdateUpdataPara(UpdataPara para)
{
    double offset = para.axisOffset.z / 1000.0;
    char text[16] = {0};
    snprintf(text, sizeof(text), "%.3f", offset);
    std::string zOffset = text;
    crealitycloud_updateattr(ATTR_STATE, "zOffset", &zOffset);
}

void HandleNetworks(MsgFrame *msg)
{
    NetworksInfo *networks = networks_info__unpack(NULL, msg->len, msg->data);
    if (networks == NULL) {
        logcImpl(2, "Information/deviceinfo.cpp:366", "unpack failed\n");
        return;
    }
    int wifiState = 0;
    if ((networks->status == 3 || networks->status == 1) && networks->has_ssid && networks->has_ip) {
        std::string netIP((char *)networks->ip.data, networks->ip.len);
        crealitycloud_updateattr(ATTR_STATE, "netIP", &netIP);
        wifiState = 1;
    }
    if (wifiState != info.wifiState) {
        info.wifiState = wifiState;
        logcImpl(1, "Information/deviceinfo.cpp:381", "wifiState : %d", wifiState);
        RenewAddress(1);
    }
    SystemCmdNetInfo net;
    memset(&net, 0, sizeof(net));
    if (SystemCmdGetNetInfo(&net)) {
        std::string lanIP = net.ip;
        crealitycloud_updateattr(ATTR_STATE, "lanIP", &lanIP);
    }
    networks_info__free_unpacked(networks, NULL);
}

char *GetUdiskPath() { return info.udiskPath; }

char *GetSdPath() { return info.sdPath; }

int GetAutoLeveling() { return info.autoLeveling; }

int GetError() { return info.error; }

void SetAutoLeveling(int state)
{
    crealitycloud_updateattr(ATTR_STATE, "autoLeveling", &state);
    info.autoLeveling = state;
}

void SetChatteringOpt(int state) { crealitycloud_updateattr(ATTR_STATE, "chatteringOpt", &state); }

int GetDeviceState() { return info.deviceStatus; }
