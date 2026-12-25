/* Keeps what master-server reports and sends the page what changed. web-server 1.1.8.0's DataManager/AttributeProc.cpp
 * (0x66388-0x6f0b4). GPLv3. */
#include "AttributeProc.h"

#include <stdio.h>
#include <unistd.h>

#include <iostream>

#include "CommondProc.h"
#include "Server/WebSocket.h"
#include "Client/factoryData.h"
#include "logc.h"

std::shared_ptr<AttributeProc> AttributeProc::m_instance(new AttributeProc());

void AttributeProc::initState()
{
    m_state.model = 0;
    m_state.printSpeed = 0;
    m_state.flow = 0;
    m_state.faultCode = 0;
    m_state.hasCfs = false;
    m_state.printState = 0;
    memset(&m_state.position, 0, sizeof(m_state.position));
    memset(&m_state.homed, 0, sizeof(m_state.homed));
    memset(&m_state.axisOffset, 0, sizeof(m_state.axisOffset));
}

void AttributeProc::addFeatures()
{
    json_object *list = json_object_new_array();
    json_object_array_add(list, json_object_new_string("videoInfo.videoEncryption"));
    json_object_array_add(list, json_object_new_string("printSettings.filamentRemaining"));
    JsonObject features(list);
    addAttribute("features", features, Attribute::NEVER);
    json_object_put(list);
}

AttributeProc::AttributeProc()
{
    addFeatures();
    addAttribute("connect", 0, 0);
    addAttribute("tfCard", 0, 0);
    addAttribute("modelVersion", "", 0);
    addAttribute("model", "", 0);
    addAttribute("deviceState", 0, 0);
    addAttribute("state", 0, 0);
    addAttribute("printId", "", 0);
    addAttribute("fan", 0, 0);
    addAttribute("fanCase", 0, 0);
    addAttribute("fanAuxiliary", 0, 0);
    addAttribute("targetNozzleTemp", 0, 0);
    addAttribute("targetBedTemp0", 0, 0);
    addAttribute("targetBedTemp1", 0, 0);
    addAttribute("targetBedTemp2", 0, 0);
    addAttribute("boxTemp", 0, 0);
    addAttribute("targetBoxTemp", 0, 0);
    addAttribute("maxBoxTemp", 0, 0);
    addAttribute("maxNozzleTemp", 0, 0);
    addAttribute("maxBedTemp", 0, 0);
    addAttribute("layer", 0, 0);
    addAttribute("TotalLayer", 0, 0);
    addAttribute("printStartTime", 0, 0);
    addAttribute("repoPlrStatus", 0, 0);
    addAttribute("upgradeStatus", 0, 0);
    addAttribute("videoElapse", 0, 0);
    addAttribute("nozzleMoveSnapshot", 0, 0);
    addAttribute("videoElapseFrame", 0, 0);
    addAttribute("videoElapseInterval", 0, 0);
    addAttribute("powerLoss", 0, 0);
    addAttribute("materialDetect", 0, 0);
    addAttribute("velocityLimits", 0, 0);
    addAttribute("accelerationLimits", 0, 0);
    addAttribute("cornerVelocityLimits", 0, 0);
    addAttribute("accelToDecelLimits", 0, 0);
    addAttribute("pressureAdvance", "", 0);
    addAttribute("smoothTime", "", 0);
    addAttribute("bedTempAutoPid", 0, 0);
    addAttribute("nozzleTempAutoPid", 0, 0);
    addAttribute("autoLevelResult", "", 0);
    addAttribute("printFileName", "", 0);
    addAttribute("lightSw", 0, 0);
    addAttribute("withSelfTest", 0, 0);
    JsonObject error(json_object_new_object());
    addAttribute("err", error, 0);
    addAttribute("aiSw", 0, 0);
    addAttribute("aiDetection", 0, 0);
    addAttribute("aiPausePrint", 0, 0);
    addAttribute("aiFirstFloor", 0, 0);
    addAttribute("video", 0, 0);
    addAttribute("video1", 0, 0);
    addAttribute("materialStatus", 0, 0);
    addAttribute("enableSelfTest", 0, 0);
    addAttribute("modelFanPct", 0, 0);
    addAttribute("caseFanPct", 0, 0);
    addAttribute("auxiliaryFanPct", 0, 0);
    addAttribute("nozzleTemp", "", 0);
    addAttribute("bedTemp0", "", 0);
    addAttribute("bedTemp1", "", 0);
    addAttribute("bedTemp2", "", 0);
    addAttribute("printProgress", 0, 0);
    addAttribute("printJobTime", 0, 0);
    addAttribute("printLeftTime", 0, 0);
    addAttribute("dProgress", 0, 0);
    addAttribute("curFeedratePct", 0, 0);
    addAttribute("curFlowratePct", 0, 0);
    addAttribute("usedMaterialLength", 0, 0);
    addAttribute("realTimeSpeed", "", 0);
    addAttribute("realTimeFlow", "", 0);
    addAttribute("curPosition", "", 0);
    addAttribute("autohome", "", 0);
    addAttribute("hostname", "", 0);
    addAttribute("connectionCount", 0, 0);
    addAttribute("materialDetector1", 0, 0);
    addAttribute("speedMode", 0, 0);
    addAttribute("deviceName", "", 0);
    int webrtc = access("/usr/bin/webrtc_local", F_OK) == 0 ? 1 : 0;
    addAttribute("webrtcSupport", webrtc, 0);
    addAttribute("feedState", 0, 0);
    addAttribute("printFileType", 1, Attribute::NEVER);
    initState();
}

void AttributeProc::addAttribute(const std::string &name, int value, int delay)
{
    m_attributes[name] = std::shared_ptr<Attribute>(new AttrAll<int>(name, value, delay));
}

void AttributeProc::addAttribute(const std::string &name, const std::string &value, int delay)
{
    m_attributes[name] = std::shared_ptr<Attribute>(new AttrAll<std::string>(name, value, delay));
}

void AttributeProc::addAttribute(const std::string &name, const JsonObject &value, int delay)
{
    m_attributes[name] = std::shared_ptr<Attribute>(new AttrAll<JsonObject>(name, value, delay));
}

void AttributeProc::setAttribute(const std::string &name, const void *value)
{
    auto it = m_attributes.find(name);
    if (it != m_attributes.end()) {
        json_object *changes = newChanges();
        it->second->set(changes, value);
        sendChanges(changes);
    }
}

std::shared_ptr<Attribute> AttributeProc::findAttribute(const std::string &name)
{
    auto it = m_attributes.find(name);
    if (it != m_attributes.end()) {
        return it->second;
    }
    return NULL;
}

json_object *AttributeProc::newChanges()
{
    if (WebSocket::GetInstance()->getClientNum() > 0) {
        return json_object_new_object();
    }
    return NULL;
}

std::string AttributeProc::getChanged()
{
    std::string text;
    json_object *json = json_object_new_object();
    for (auto it = m_attributes.begin(); it != m_attributes.end(); ++it) {
        it->second->getChanged(json);
    }
    if (json_object_object_length(json) != 0) {
        text = json_object_to_json_string(json);
    }
    json_object_put(json);
    return text;
}

std::string AttributeProc::getAll()
{
    std::string text;
    json_object *json = json_object_new_object();
    for (auto it = m_attributes.begin(); it != m_attributes.end(); ++it) {
        it->second->get(json);
    }
    if (json_object_object_length(json) != 0) {
        text = json_object_to_json_string(json);
    }
    json_object_put(json);
    logcImpl(1, "DataManager/AttributeProc.cpp:198", "send all attribute = %s", text.c_str());
    return text;
}

void AttributeProc::setSystemConfig(SystemConfig config)
{
    if (m_state.model != config.model) {
        m_state.model = config.model;
        if (config.model == 1013 || config.model == 1014 || config.model == 1015 || config.model == 1016 || config.model == 1017 || config.model == 1018) {
            m_state.hasCfs = true;
        }
    }
    json_object *changes = newChanges();
    std::string boardHw = config.hw1Version;
    std::string screenHw = config.hwVersion;
    std::string boardSw = config.fwVersion;
    std::string screenSw = config.sysVersion;
    auto version = "printer hw ver:" + boardHw + ";printer sw ver:" + boardSw + ";DWIN hw ver:" + screenHw + ";DWIN sw ver:" + screenSw + ";";
    std::string model = config.modelStr;
    m_state.modelStr = model;
    m_state.deviceName = config.dn;
    if (model == "CR-K1 Max") {
        model = "K1 Max";
    }
    if (model == "CR-K1") {
        model = "K1";
    }
    if (model == "F008") {
        model = "F008";
    }
    logcImpl(1, "DataManager/AttributeProc.cpp:230", "version; modelversion = %s, model = %s", version.c_str(), model.c_str());
    std::string hostname = config.deviceName;
    m_attributes["hostname"]->set(changes, &hostname);
    m_attributes["modelVersion"]->set(changes, &version);
    m_attributes["model"]->set(changes, &model);
    m_attributes["lightSw"]->set(changes, &config.lightSw);
    m_attributes["enableSelfTest"]->set(changes, &config.enableSelfTest);
    FactoryData::GetInstance()->setType(config.factoryTestType);
    sendChanges(changes);
}

void AttributeProc::setUpdataPara(UpdataPara para)
{
    m_state.axisOffset = para.axisOffset;
    int materialDetect = para.filamentSensorEnabled;
    int velocity = para.maxVelocity / 1000;
    int acceleration = para.maxAccel / 1000;
    int cornerVelocity = para.squareCornerVelocity / 1000;
    int accelToDecel = para.maxAccelToDecel / 1000;
    double pressureAdvance = (double)para.pressureAdvance / 1000.0;
    std::string pressureAdvanceText = std::to_string(pressureAdvance);
    double smoothTime = (double)para.smoothTime / 1000.0;
    std::string smoothTimeText = std::to_string(smoothTime);
    logcImpl(1, "DataManager/AttributeProc.cpp:258", "k_Speed = %d, k_Acceleration = %d, k_Corner = %d, k_Jerk = %d, pressureAdvance = %d, SmoothTime = %d, nozzlehwmaxtemp = %d, bedhwmaxtemp = %d", velocity, acceleration, cornerVelocity, accelToDecel, para.pressureAdvance, para.smoothTime, para.nozzleTemp, para.bedTemp);
    json_object *changes = newChanges();
    m_attributes["materialDetect"]->set(changes, &materialDetect);
    m_attributes["velocityLimits"]->set(changes, &velocity);
    m_attributes["accelerationLimits"]->set(changes, &acceleration);
    m_attributes["cornerVelocityLimits"]->set(changes, &cornerVelocity);
    m_attributes["accelToDecelLimits"]->set(changes, &accelToDecel);
    m_attributes["pressureAdvance"]->set(changes, &pressureAdvanceText);
    m_attributes["smoothTime"]->set(changes, &smoothTimeText);
    m_attributes["maxNozzleTemp"]->set(changes, &para.nozzleTemp);
    m_attributes["maxBedTemp"]->set(changes, &para.bedTemp);
    m_attributes["maxBoxTemp"]->set(changes, &para.chamberTemp);
    sendChanges(changes);
}

void AttributeProc::setFault(int code, const char *text)
{
    if (code == 0) {
        return;
    }
    m_state.faultCode = code;
    m_state.faultText = text ? text : "";
    FactoryData *factory = FactoryData::GetInstance();
    switch (m_state.printState) {
    case 1:
    case 2:
    case 11:
        if (m_state.deviceStatus == 1) {
            factory->fault();
        }
        break;
    case 4:
    case 5:
        factory->printEnd(false);
        break;
    default:
        break;
    }
}

void AttributeProc::setDeviceState(DeviceState state)
{
    int printState = 0;
    m_state.gcodePath = std::string(state.gcodePath);
    m_state.udiskPath = std::string(state.udiskPath);
    m_state.printSpeed = state.printSpeed;
    m_state.flow = state.printFlow;
    m_state.position = state.livePosition;
    m_state.homed = state.homed;
    m_state.deviceStatus = state.deviceStatus;
    m_state.prepareStage = state.prepareStage;
    int lastState = m_state.printState;
    m_state.printState = state.printState;
    if (m_state.faultCode != state.fault.code) {
        m_state.faultText.clear();
    }
    m_state.faultCode = state.fault.code;
    switch (state.printState) {
    case 0:
        printState = 0;
        break;
    case 10:
        printState = 9;
        break;
    case 1:
        printState = 1;
        break;
    case 11:
        printState = 6;
        break;
    case 2:
        printState = 5;
        break;
    case 12:
        printState = 8;
        break;
    case 30:
        printState = 1;
        break;
    case 3:
        if (lastState != 3) {
            FactoryData::GetInstance()->printEnd(true);
        }
        printState = 2;
        break;
    case 4:
        printState = 3;
        break;
    case 13:
        printState = 7;
        break;
    case 5:
        if (lastState != 5) {
            FactoryData::GetInstance()->printEnd(m_state.faultCode == 0);
        }
        printState = 4;
        break;
    }
    int fan = state.fanState[0] ? 1 : 0;
    int fanCase = state.fanState[1] ? 1 : 0;
    int fanAuxiliary = state.fanState[2] ? 1 : 0;
    auto nozzleTemp = std::to_string((double)state.nozzleTemp[0] / 100.0);
    int targetNozzleTemp = state.nozzleTarget[0] / 100;
    std::string bedTemp;
    int targetBedTemp;
    if (m_state.model == 1002) {
        bedTemp = std::to_string((double)state.bedTemp[1] / 100.0);
        targetBedTemp = state.bedTarget[1] / 100;
    } else {
        bedTemp = std::to_string((double)state.bedTemp[0] / 100.0);
        targetBedTemp = state.bedTarget[0] / 100;
    }
    int targetBedTemp1 = state.bedTarget[2] / 100;
    int targetBedTemp2 = state.bedTarget[3] / 100;
    int boxTemp = state.chamberTemp[0] / 100;
    int targetBoxTemp = state.chamberTarget[0] / 100;
    auto bedTemp1 = std::to_string((double)state.bedTemp[2] / 100.0);
    auto bedTemp2 = std::to_string((double)state.bedTemp[3] / 100.0);
    int progress = state.printProgress / 100;
    int usedLength = state.filamentUsed / 100;
    auto speed = std::to_string((double)state.realTimeSpeed / 100.0);
    auto flow = std::to_string((double)state.realTimeFlow / 100.0);
    char position[32] = {0};
    snprintf(position, sizeof(position), "X:%.2f Y:%.2f Z:%.2f", state.livePosition.x / 1000.0,
             state.livePosition.y / 1000.0, state.livePosition.z / 1000.0);
    std::string positionText = position;
    char homed[16] = {0};
    snprintf(homed, sizeof(homed), "X:%d Y:%d Z:%d", state.homed.x, state.homed.y, state.homed.z);
    std::string homedText = homed;
    json_object *changes = newChanges();
    m_attributes["nozzleTemp"]->set(changes, &nozzleTemp);
    m_attributes["bedTemp0"]->set(changes, &bedTemp);
    m_attributes["bedTemp1"]->set(changes, &bedTemp1);
    m_attributes["bedTemp2"]->set(changes, &bedTemp2);
    m_attributes["printProgress"]->set(changes, &progress);
    m_attributes["printJobTime"]->set(changes, &state.printTime);
    m_attributes["printLeftTime"]->set(changes, &state.remainTime);
    m_attributes["curFeedratePct"]->set(changes, &state.printSpeed);
    m_attributes["curFlowratePct"]->set(changes, &state.printFlow);
    m_attributes["usedMaterialLength"]->set(changes, &usedLength);
    m_attributes["realTimeSpeed"]->set(changes, &speed);
    m_attributes["realTimeFlow"]->set(changes, &flow);
    m_attributes["curPosition"]->set(changes, &positionText);
    m_attributes["autohome"]->set(changes, &homedText);
    m_attributes["connect"]->set(changes, &state);
    m_attributes["tfCard"]->set(changes, &state.configReady);
    m_attributes["deviceState"]->set(changes, &state.deviceStatus);
    m_attributes["state"]->set(changes, &printState);
    m_attributes["fan"]->set(changes, &fan);
    m_attributes["fanCase"]->set(changes, &fanCase);
    m_attributes["fanAuxiliary"]->set(changes, &fanAuxiliary);
    m_attributes["targetNozzleTemp"]->set(changes, &targetNozzleTemp);
    m_attributes["targetBedTemp0"]->set(changes, &targetBedTemp);
    m_attributes["targetBedTemp1"]->set(changes, &targetBedTemp1);
    m_attributes["targetBedTemp2"]->set(changes, &targetBedTemp2);
    m_attributes["boxTemp"]->set(changes, &boxTemp);
    m_attributes["targetBoxTemp"]->set(changes, &targetBoxTemp);
    m_attributes["layer"]->set(changes, &state.currentLayer);
    m_attributes["TotalLayer"]->set(changes, &state.layerCount);
    m_attributes["repoPlrStatus"]->set(changes, &state.repoPlrStatus);
    m_attributes["withSelfTest"]->set(changes, &state.prepareStage);
    m_attributes["speedMode"]->set(changes, &state.qmodeFlag);
    json_object *fault = json_object_new_object();
    json_object_object_add(fault, "errcode", json_object_new_int(state.fault.error));
    json_object_object_add(fault, "key", json_object_new_int(state.fault.code));
    json_object_object_add(fault, "value", json_object_new_string(state.fault.value));
    JsonObject error(fault);
    m_attributes["err"]->set(changes, &error);
    json_object_put(fault);
    m_attributes["video"]->set(changes, state.cameraIsExist);
    m_attributes["video1"]->set(changes, &state.cameraIsExist[1]);
    m_attributes["materialStatus"]->set(changes, &state.materialDetect);
    int materialDetector = 0;
    if (!state.materialDetector[0] && !state.materialDetector[1]) {
        materialDetector = 0;
    } else {
        materialDetector = 1;
    }
    m_attributes["materialDetector1"]->set(changes, &materialDetector);
    m_attributes["modelFanPct"]->set(changes, state.fanPercentage);
    m_attributes["caseFanPct"]->set(changes, &state.fanPercentage[1]);
    m_attributes["auxiliaryFanPct"]->set(changes, &state.fanPercentage[2]);
    int feedState = getFeedState(state.loadMaterial, state.quitMaterial);
    if (feedState != -1) {
        m_attributes["feedState"]->set(changes, &feedState);
    }
    sendChanges(changes);
}

void AttributeProc::setPrintId(const std::string &id)
{
    json_object *changes = newChanges();
    m_attributes["printId"]->set(changes, &id);
    sendChanges(changes);
}

void AttributeProc::setClientNum(int num)
{
    json_object *changes = newChanges();
    m_attributes["connectionCount"]->set(changes, &num);
    sendChanges(changes);
}

void AttributeProc::setPrintWork(const PrintWorkInfo *info)
{
    json_object *changes = newChanges();
    std::string fileName((char *)info->filename.data, info->filename.len);
    logcImpl(1, "DataManager/AttributeProc.cpp:473", "printStartTime = %d,printFileName=%s", info->starttime, fileName.c_str());
    m_attributes["printStartTime"]->set(changes, &info->starttime);
    m_attributes["printFileName"]->set(changes, &fileName);
    m_state.deviceStatus = 1;
    m_state.prepareStage = 0;
    m_state.printState = 0;
    FactoryData::GetInstance()->printStart(fileName);
    sendChanges(changes);
}

void AttributeProc::setDelayImagePrefer(const DelayImagePrefer *prefer)
{
    json_object *changes = newChanges();
    if (prefer->has_sw) {
        logcImpl(1, "DataManager/AttributeProc.cpp:490", "delay image prefer sw = %d", prefer->sw);
        m_attributes["videoElapse"]->set(changes, &prefer->sw);
    }
    if (prefer->has_location) {
        logcImpl(1, "DataManager/AttributeProc.cpp:495", "delay image prefer location = %d", prefer->location);
        m_attributes["nozzleMoveSnapshot"]->set(changes, &prefer->location);
    }
    if (prefer->has_frame) {
        logcImpl(1, "DataManager/AttributeProc.cpp:500", "delay image prefer frame = %d", prefer->frame);
        m_attributes["videoElapseFrame"]->set(changes, &prefer->frame);
    }
    if (prefer->has_interval) {
        logcImpl(1, "DataManager/AttributeProc.cpp:505", "delay image prefer interval = %d", prefer->interval);
        m_attributes["videoElapseInterval"]->set(changes, &prefer->interval);
    }
    sendChanges(changes);
}

void AttributeProc::setUpgradeState(const UpgradeInfoList *list)
{
    size_t count = 0;
    UpgradeInfo **infos = NULL;
    if (list->ota) {
        count = list->n_ota;
        infos = list->ota;
    } else if (list->local) {
        count = list->n_local;
        infos = list->local;
    }
    if (infos && count) {
        for (size_t i = 0; i < count; i++) {
            UpgradeInfo *info = infos[i];
            if (info == NULL) {
                continue;
            }
            logcImpl(1, "DataManager/AttributeProc.cpp:532", "devicetype = %d", info->devicetype);
            json_object *changes = newChanges();
            m_attributes["upgradeStatus"]->set(changes, &info->state);
            m_attributes["dProgress"]->set(changes, &info->progress);
            logcImpl(1, "DataManager/AttributeProc.cpp:537", "get upgrade state %d, progress = %d,force = %d", info->state, info->progress,
                     info->has_force ? info->force : -1);
            sendChanges(changes);
            if (info->devicetype == 0 && info->has_force && info->force) {
                if (info->state == 3 || info->state == 9) {
                    CommondProc::GetInstance()->addFailNum();
                }
            }
        }
    }
}

void AttributeProc::setPowerLossPrefer(const PowerLossPrefer *prefer)
{
    if (prefer->has_sw) {
        logcImpl(1, "DataManager/AttributeProc.cpp:553", "power loss prefer sw = %d", prefer->sw);
        json_object *changes = newChanges();
        m_attributes["powerLoss"]->set(changes, &prefer->sw);
        sendChanges(changes);
    }
}

void AttributeProc::setAutoPidPrefer(const TempAutoPidPreferList *list)
{
    json_object *changes = newChanges();
    for (size_t i = 0; i < list->n_list; i++) {
        if (list->list[i]->id == 1) {
            m_attributes["nozzleTempAutoPid"]->set(changes, &list->list[0]->temp);
        } else if (list->list[i]->id == 2) {
            m_attributes["bedTempAutoPid"]->set(changes, &list->list[1]->temp);
        }
    }
    sendChanges(changes);
}

void AttributeProc::setAutoLevelResult(const ReportAutoLevelRes *res)
{
    if (res->has_num && res->has_value) {
        json_object *changes = newChanges();
        logcImpl(1, "DataManager/AttributeProc.cpp:579", "auto level num = %d, value = %d", res->num, res->value);
        char text[100] = {0};
        snprintf(text, sizeof(text), "%d:%.2f", res->num, res->value / 10000.0);
        std::string result = text;
        m_attributes["autoLevelResult"]->set(changes, &result);
        sendChanges(changes);
    }
    if (res->has_result) {
        logcImpl(1, "DataManager/AttributeProc.cpp:588", "autolevel result %d \n", res->result);
    }
    if (res->has_result && res->result == 1) {
        std::string matrix = CommondProc::GetInstance()->getProbedMatrix();
        if (matrix.size() != 0) {
            WebSocket::GetInstance()->sendAll(matrix);
        }
    }
}

void AttributeProc::setAiControlPrefer(const AiControlPrefer *prefer)
{
    json_object *changes = newChanges();
    if (prefer->has_sw) {
        logcImpl(1, "DataManager/AttributeProc.cpp:601", "ai control prefer sw = %d", prefer->sw);
        m_attributes["aiSw"]->set(changes, &prefer->sw);
    }
    if (prefer->has_detection) {
        logcImpl(1, "DataManager/AttributeProc.cpp:605", "ai control prefer detection = %d", prefer->detection);
        m_attributes["aiDetection"]->set(changes, &prefer->detection);
    }
    if (prefer->has_pauseprint) {
        logcImpl(1, "DataManager/AttributeProc.cpp:609", "ai control prefer pause print = %d", prefer->pauseprint);
        m_attributes["aiPausePrint"]->set(changes, &prefer->pauseprint);
    }
    if (prefer->has_firstfloor) {
        logcImpl(1, "DataManager/AttributeProc.cpp:613", "ai control prefer first floor = %d", prefer->firstfloor);
        m_attributes["aiFirstFloor"]->set(changes, &prefer->firstfloor);
    }
    if (prefer->has_flowdetect) {
        logcImpl(1, "DataManager/AttributeProc.cpp:617", "ai control prefer flow detection = %d", prefer->flowdetect);
    }
    sendChanges(changes);
}

void AttributeProc::setPosition(const AxisPositionInfo *info)
{
    char text[100] = {0};
    snprintf(text, sizeof(text), "X%.2f Y%.2f Z%.2f", info->x / 100.0, info->y / 100.0, info->z / 100.0);
    std::string position = text;
    m_attributes["curPosition"]->set(NULL, &text);
    logcImpl(1, "DataManager/AttributeProc.cpp:629", "cur local = %s", position.c_str());
    auto resp = CommondProc::GetInstance()->positionToJson(position);
    if (resp.size()) {
        WebSocket::GetInstance()->sendAll(resp);
    }
}

void AttributeProc::sendChanges(json_object *changes)
{
    if (changes == NULL) {
        return;
    }
    if (json_object_object_length(changes) > 0) {
        std::string text = json_object_to_json_string(changes);
        WebSocket::GetInstance()->sendAll(text);
    }
    json_object_put(changes);
}

int AttributeProc::getFeedState(int in, int out)
{
    int state = 0;
    switch (in) {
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
    switch (out) {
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
