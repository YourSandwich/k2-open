/* Information/systemconfig.cpp of stock 1.1.8.0's app-server, 0x59b98-0x5bf38: the printer's settings, versions and names as the
 * cloud sees them. GPLv3. */
#include "systemconfig.h"

#include <json-c/json.h>
#include <string.h>

#include <iostream>
#include <string>

#include "FileManager.h"
#include "MsgFrame.h"
#include "SaveFile.h"
#include "ServerMessage.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "aiSetting.h"
#include "crealityCloud.h"
#include "deviceinfo.h"
#include "logc.h"
#include "upgrade.h"

struct SystemInfo {
    int model;
    std::string modelName;
    std::string deviceName;
    std::string deviceMac;
    std::string sysVersion;
    std::string hwVersion;
    std::string stVersion;
    int deploySetting;
    std::string osVersion;
    int agreePrivacy;
    int enableSelfTest;
    int totalTime;
    int language;
    std::string productionSn;
    int totalMaterial;
    int darkUpgradeSw;
    int cloudState;
};

static SystemInfo info;

static std::string ReadProductionSn()
{
    logcImpl(1, "Information/systemconfig.cpp:32", "get production info");
    std::string productionSn = "none";
    json_object *production = json_object_from_file(FileManagerGetMachineProductionInfoPath());
    if (production == NULL) {
        logcImpl(2, "Information/systemconfig.cpp:37", "no production info\n");
        return productionSn;
    }
    json_object *value = json_object_object_get(production, "productionSn");
    if (value != NULL && json_object_is_type(value, json_type_string)) {
        productionSn = json_object_get_string(value);
    }
    json_object_put(production);
    logcImpl(1, "Information/systemconfig.cpp:47", "production sn = %s\n", productionSn.c_str());
    return productionSn;
}

static void RegisterFeatures()
{
    json_object *features = json_object_new_array();
    json_object_array_add(features, json_object_new_string("videoInfo.videoEncryption"));
    std::string text = json_object_to_json_string(features);
    crealitycloud_registorattr(ATTR_STATE, "features", text, 4);
    json_object_put(features);
}

void RegisterSystemConfig()
{
    info.model = 0;
    info.deploySetting = 0;
    info.agreePrivacy = 0;
    info.enableSelfTest = 0;
    info.totalTime = 0;
    info.language = 0;
    info.productionSn = ReadProductionSn();
    crealitycloud_registorattr(ATTR_STATE, "printerVersion", "", 4);
    crealitycloud_registorattr(ATTR_STATE, "model", "", 4);
    crealitycloud_registorattr(ATTR_STATE, "hostname", "", 0);
    crealitycloud_registorattr(ATTR_STATE, "led_state", 0, 0);
    crealitycloud_registorattr(ATTR_STATE, "enableSelfTest", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "modelVersion", "", 4);
    crealitycloud_registorattr(ATTR_STATE, "enableAITest", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "enableFaultStop", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "firstFaultReminder", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "productionSn", info.productionSn, 4);
    crealitycloud_registorattr(ATTR_STATE, "darkUpgrade", 0, 3);
    crealitycloud_registorattr(ATTR_STATE, "multicolor", 0, 4);
    crealitycloud_registorattr(ATTR_STATE, "support3mf", 1, 4);
    crealitycloud_registorattr(ATTR_STATE, "webrtcV2", 0, 3);
    RegisterFeatures();
}

void UpdateSystemConfig(SystemConfig config)
{
    std::string printerVersion = config.sysVersion;
    std::string model = config.modelStr;
    std::string hostname = config.deviceName;
    std::string modelVersion = "printer hw ver:" + std::string(config.hwVersion) + ";printer sw ver:" + std::string(config.sysVersion) +
                               ";DWIN hw ver:" + std::string(config.hw1Version) + ";DWIN sw ver:" + std::string(config.fwVersion) + ";";
    crealitycloud_updateattr(ATTR_STATE, "printerVersion", &printerVersion);
    crealitycloud_updateattr(ATTR_STATE, "model", &model);
    crealitycloud_updateattr(ATTR_STATE, "hostname", &hostname);
    crealitycloud_updateattr(ATTR_STATE, "led_state", &config.lightSw);
    crealitycloud_updateattr(ATTR_STATE, "enableSelfTest", &config.enableSelfTest);
    crealitycloud_updateattr(ATTR_STATE, "modelVersion", &modelVersion);
    crealitycloud_updateattr(ATTR_STATE, "darkUpgrade", &config.darkUpgradeSw);
    logcImpl(1, "Information/systemconfig.cpp:114", "Manager Sync System Config model %d:%d", info.model, config.model);
    info.sysVersion = std::string(config.sysVersion);
    info.hwVersion = std::string(config.hwVersion);
    info.stVersion = std::string(config.stVersion);
    if (info.model != config.model) {
        info.model = config.model;
        if (config.model == 1013 || config.model == 1014 || config.model == 1015 || config.model == 1016 || config.model == 1017 ||
            config.model == 1018) {
            int multicolor = 1;
            crealitycloud_updateattr(ATTR_STATE, "multicolor", &multicolor);
        }
        aiSetting_Init();
    }
    if (info.darkUpgradeSw != config.darkUpgradeSw) {
        info.darkUpgradeSw = config.darkUpgradeSw;
        if (info.darkUpgradeSw) {
            StartDarkUpgrade();
        } else {
            StopDarkUpgrade();
        }
    }
    info.modelName = std::string(config.modelStr);
    info.deviceName = std::string(config.dn);
    info.deviceMac = std::string(config.deviceMac);
    info.deploySetting = config.deploySetting;
    if (info.language != config.language) {
        info.language = config.language;
        logcImpl(1, "Information/systemconfig.cpp:150", "set system language %d", info.language);
        crealitycloud_change_language(GetCloudLanguage());
    }
    info.totalTime = config.totalTime;
    info.totalMaterial = config.totalMaterial;
    info.enableSelfTest = config.enableSelfTest;
    info.agreePrivacy = config.agreePrivacy;
    logcImpl(1, "Information/systemconfig.cpp:160", "version; sys = %s, hw = %s, model = %d, str = %s, deploy = %d",
             info.sysVersion.c_str(), info.hwVersion.c_str(), info.model, info.modelName.c_str(), info.deploySetting);
}

int GetModel() { return info.model; }

std::string GetModelName() { return info.modelName; }

std::string GetDeviceName() { return info.deviceName; }

std::string GetDeviceMac() { return info.deviceMac; }

std::string GetSystemVersion() { return info.sysVersion; }

std::string GetStVersion() { return info.stVersion; }

std::string GetHardwareVersion() { return info.hwVersion; }

std::string GetServerCode()
{
    std::string code;
    switch (info.deploySetting) {
    case 0:
        code = "1";
        break;
    case 1:
        code = "2";
        break;
    case 2:
        code = "3";
        break;
    case 3:
        code = "4";
        break;
    case 4:
        code = "5";
        break;
    case 5:
        code = "1";
        break;
    case 6:
        code = "1";
        break;
    default:
        code = "2";
        break;
    }
    return code;
}

CLOUD_SERVER_TYPE GetCloudServer()
{
    int server;
    switch (info.deploySetting) {
    case 0:
        server = 6;
        break;
    case 1:
        server = 0;
        break;
    case 2:
        server = 1;
        break;
    case 3:
        server = 2;
        break;
    case 4:
        server = 3;
        break;
    case 5:
        server = 4;
        break;
    case 6:
        server = 5;
        break;
    default:
        server = 0;
        break;
    }
    return (CLOUD_SERVER_TYPE)server;
}

std::string GetOsVersion()
{
    if (info.osVersion.size()) {
        return info.osVersion;
    }
    char version[100] = {0};
    char text[64] = {0};
    SystemCmdMatch words[5];
    SystemCmdGetOutput("uname -a", text, sizeof(text));
    int count = SystemCmdRegexMatch(text, "[^ ]+", words, 5);
    if (count > 2) {
        memcpy(version, &text[words[2].start], words[2].end - words[2].start);
    }
    logcImpl(1, "Information/systemconfig.cpp:275", "get os version = %s", version);
    info.osVersion = version;
    return info.osVersion;
}

int GetAgreePrivacy() { return info.agreePrivacy; }

int GetEnableSelfTest() { return info.enableSelfTest; }

int GetTotalTime() { return info.totalTime; }

int GetTotalWeight() { return GetFilamentWeight(info.totalMaterial); }

CloudLang_t GetCloudLanguage()
{
    switch (info.language) {
    case 0:
        return (CloudLang_t)1;
    case 1:
        return (CloudLang_t)0;
    case 2:
        return (CloudLang_t)8;
    case 3:
        return (CloudLang_t)7;
    case 4:
        return (CloudLang_t)9;
    case 5:
        return (CloudLang_t)14;
    case 6:
        return (CloudLang_t)11;
    case 7:
        return (CloudLang_t)4;
    case 8:
        return (CloudLang_t)16;
    case 9:
        return (CloudLang_t)10;
    default:
        return (CloudLang_t)0;
    }
}

int GetLanguage() { return info.language; }

void HandleAiControl(MsgFrame *msg)
{
    AiControlPrefer *prefer = ai_control_prefer__unpack(NULL, msg->len, msg->data);
    if (prefer == NULL) {
        logcImpl(2, "Information/systemconfig.cpp:326", "unpack failed\n");
        return;
    }
    if (prefer->has_sw) {
        logcImpl(1, "Information/systemconfig.cpp:332", "ai control prefer sw = %d", prefer->sw);
        crealitycloud_updateattr(ATTR_STATE, "enableAITest", &prefer->sw);
        aiState::setAiTest(std::to_string(prefer->sw));
    }
    if (prefer->has_detection) {
        logcImpl(1, "Information/systemconfig.cpp:337", "ai control prefer detection = %d", prefer->detection);
        crealitycloud_updateattr(ATTR_STATE, "faultReminder", &prefer->detection);
    }
    if (prefer->has_pauseprint) {
        logcImpl(1, "Information/systemconfig.cpp:341", "ai control prefer pause print = %d", prefer->pauseprint);
        crealitycloud_updateattr(ATTR_STATE, "enableFaultStop", &prefer->pauseprint);
        aiState::setFaultStop(std::to_string(prefer->pauseprint));
    }
    if (prefer->has_firstfloor) {
        logcImpl(1, "Information/systemconfig.cpp:346", "ai control prefer first floor = %d", prefer->firstfloor);
        crealitycloud_updateattr(ATTR_STATE, "firstFaultReminder", &prefer->firstfloor);
        aiState::setFirstLayer(std::to_string(prefer->firstfloor));
    }
    if (prefer->has_flowdetect) {
        logcImpl(1, "Information/systemconfig.cpp:351", "ai control prefer flow detection = %d", prefer->flowdetect);
        aiState::setFlow(std::to_string(prefer->flowdetect));
    }
    if (prefer->has_flow_em_detect) {
        logcImpl(1, "Information/systemconfig.cpp:355", "ai control prefer flow_em_detect = %d", prefer->flow_em_detect);
        aiState::setFlowRate(std::to_string(prefer->flow_em_detect));
    }
    if (prefer->has_aimode) {
        logcImpl(1, "Information/systemconfig.cpp:360", "ai control prefer aimode = %d", prefer->aimode);
        std::string mode;
        if (prefer->aimode == 1) {
            mode = "normal";
        } else if (prefer->aimode == 2) {
            mode = "vocational";
        }
        aiState::setSensitivity(mode);
    }
    ai_control_prefer__free_unpacked(prefer, NULL);
}

std::string GetProductionSn()
{
    if (!info.productionSn.size() || info.productionSn == "none") {
        info.productionSn = ReadProductionSn();
    }
    return info.productionSn;
}

int GetDarkUpgradeSw() { return info.darkUpgradeSw; }

int GetCloudState() { return info.cloudState; }

void SetCloudState(int state) { info.cloudState = state; }
