/* The page's commands: each goes to master-server or is answered here. web-server 1.1.8.0's DataManager/CommondProc.cpp
 * (0x291b8-0x519bc). It writes printer.cfg, and its commands heat, move and print. GPLv3. */
#include "CommondProc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#include "JsonUtil.hpp"
#include "AttributeProc.h"

#include <thread>

#include "mini/ini.h"

#include <iostream>

#include "Server/WebSocket.h"
#include "DataManager/multiColor/materialInfo.h"
#include "DataManager/multiColor/idConversion.h"
#include "DiskInfo.h"
#include "FileManager.h"
#include "Message/ServerMessage.h"
#include "MsgSend.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "logc.h"
#include "stock_data.h"
#include "token.h"

extern "C" int CompressFile(const char *command, void (*report)(int percent));

CommondProc *CommondProc::m_instance = NULL;
static char logFileName[256];

CommondProc::CommondProc()
{
    m_force = false;
    m_failNum = 0;
    m_setFunc["fan"] = std::bind(&CommondProc::fanProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["fanCase"] = std::bind(&CommondProc::fanCaseProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["fanAuxiliary"] = std::bind(&CommondProc::fanAuxiliaryProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["nozzleTempControl"] = std::bind(&CommondProc::nozzleTempControlProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["boxTempControl"] = std::bind(&CommondProc::boxTempControlProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["bedTempControl"] = std::bind(&CommondProc::bedTempControlProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["stop"] = std::bind(&CommondProc::stopProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["pause"] = std::bind(&CommondProc::pauseProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["repoPlrStatus"] = std::bind(&CommondProc::repoPlrStatusProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["gcodeCmd"] = std::bind(&CommondProc::gcodeCmdProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["setFeedratePct"] = std::bind(&CommondProc::setFeedratePctProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["setFlowratePct"] = std::bind(&CommondProc::setFlowratePctProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["setPosition"] = std::bind(&CommondProc::setPositionProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["autohome"] = std::bind(&CommondProc::autohomeProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["opGcodeFile"] = std::bind(&CommondProc::opGcodeFileProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["enableSelfTest"] = std::bind(&CommondProc::enableSelfTestProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["setZOffset"] = std::bind(&CommondProc::setZOffsetProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["motorLock"] = std::bind(&CommondProc::motorLockProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["heatersOff"] = std::bind(&CommondProc::heatersOffProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["velocityLimits"] = std::bind(&CommondProc::velocityLimitsProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["accelerationLimits"] = std::bind(&CommondProc::accelerationLimitsProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["cornerVelocityLimits"] = std::bind(&CommondProc::cornerVelocityLimitsProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["accelToDecelLimits"] = std::bind(&CommondProc::accelToDecelLimitsProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["pressureAdvance"] = std::bind(&CommondProc::pressureAdvanceProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["smoothTime"] = std::bind(&CommondProc::smoothTimeProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["videoElapse"] = std::bind(&CommondProc::videoElapseProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["nozzleMoveSnapshot"] = std::bind(&CommondProc::nozzleMoveSnapshotProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["videoElapseFrame"] = std::bind(&CommondProc::videoElapseFrameProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["videoElapseInterval"] = std::bind(&CommondProc::videoElapseIntervalProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["bedTempAutoPid"] = std::bind(&CommondProc::bedTempAutoPidProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["nozzleTempAutoPid"] = std::bind(&CommondProc::nozzleTempAutoPidProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["startAutoPid"] = std::bind(&CommondProc::startAutoPidProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["materialDetect"] = std::bind(&CommondProc::materialDetectProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["powerLossSw"] = std::bind(&CommondProc::powerLossSwProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["resonanceTest"] = std::bind(&CommondProc::resonanceTestProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["manualLevel"] = std::bind(&CommondProc::manualLevelProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["autoLevel"] = std::bind(&CommondProc::autoLevelProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["restartKlipper"] = std::bind(&CommondProc::restartKlipperProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["restartFirmware"] = std::bind(&CommondProc::restartFirmwareProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["resetSystem"] = std::bind(&CommondProc::resetSystemProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["exportLog"] = std::bind(&CommondProc::exportLogProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["linuxUpgrade"] = std::bind(&CommondProc::linuxUpgradeProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["mcuUpgrade"] = std::bind(&CommondProc::mcuUpgradeProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["lightSw"] = std::bind(&CommondProc::lightSwProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["setPrinterCfg"] = std::bind(&CommondProc::setPrinterCfgProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["rmProbedMatrix"] = std::bind(&CommondProc::rmProbedMatrixProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["savePara"] = std::bind(&CommondProc::saveParaProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["aiSw"] = std::bind(&CommondProc::aiSwProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["aiDetection"] = std::bind(&CommondProc::aiDetectionProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["aiPausePrint"] = std::bind(&CommondProc::aiPausePrintProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["aiFirstFloor"] = std::bind(&CommondProc::aiFirstFloorProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["deleteHistory"] = std::bind(&CommondProc::deleteHistoryProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["cleanErr"] = std::bind(&CommondProc::cleanErrProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["ctrlVideoFiles"] = std::bind(&CommondProc::ctrlVideoFilesProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["excludeObjects"] = std::bind(&CommondProc::excludeObjectsProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["hostname"] = std::bind(&CommondProc::hostnameProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["speedMode"] = std::bind(&CommondProc::setSpeedModeProc, this, std::placeholders::_1, std::placeholders::_2);
    m_getFunc["ReqPrinterPara"] = std::bind(&CommondProc::ReqPrinterParaProc, this, std::placeholders::_1, std::placeholders::_2);
    m_getFunc["reqGcodeFile"] = std::bind(&CommondProc::reqGcodeFileProc, this, std::placeholders::_1, std::placeholders::_2);
    m_getFunc["reqHistory"] = std::bind(&CommondProc::reqHistoryProc, this, std::placeholders::_1, std::placeholders::_2);
    m_getFunc["reqElapseVideoList"] = std::bind(&CommondProc::reqElapseVideoListProc, this, std::placeholders::_1, std::placeholders::_2);
    m_getFunc["reqOtaInfo"] = std::bind(&CommondProc::reqOtaInfoProc, this, std::placeholders::_1, std::placeholders::_2);
    m_getFunc["reqPrinterCfg"] = std::bind(&CommondProc::reqPrinterCfgProc, this, std::placeholders::_1, std::placeholders::_2);
    m_getFunc["reqProbedMatrix"] = std::bind(&CommondProc::reqProbedMatrixProc, this, std::placeholders::_1, std::placeholders::_2);
    m_getFunc["reqPrintObjects"] = std::bind(&CommondProc::reqPrintObjectsProc, this, std::placeholders::_1, std::placeholders::_2);
    m_getFunc["reqMaterials"] = std::bind(&CommondProc::reqMaterialsProc, this, std::placeholders::_1, std::placeholders::_2);
    m_getFunc["diskTotalSize"] = std::bind(&CommondProc::reportDiskInfoProc, this, std::placeholders::_1, std::placeholders::_2);
    m_getFunc["diskUsedSize"] = std::bind(&CommondProc::reportDiskInfoProc, this, std::placeholders::_1, std::placeholders::_2);
    m_getFunc["boxsInfo"] = reqMaterialBoxsInfoProc;
    m_getFunc["colorMatch"] = reqColorMatchProc;
    m_getFunc["boxConfig"] = reqBoxConfigProc;
    m_setFunc["boxConfig"] = boxConfigProc;
    m_setFunc["colorMatch"] = colorMatchProc;
    m_setFunc["refreshBox"] = [this](json_object *obj, int sockId) {
        if (isCmdRunning(sockId, "refreshBox")) {
            return response("refreshBox", -1, "refreshBox is running");
        }
        return refreshBoxProc(obj, sockId);
    };
    m_setFunc["modifyMaterial"] = modifyMaterialProc;
    m_setFunc["feedInOrOut"] = feedProc;
    m_setFunc["multiColorPrint"] = [this](json_object *obj, int sockId) {
        json_object *selfTest = json_object_object_get(obj, "enableSelfTest");
        if (selfTest) {
            enableSelfTestProc(selfTest, sockId);
        }
        setPrintFrom(1);
        return multiColorPrintProc(obj, sockId);
    };
    m_setFunc["errorHandling"] = errorHandlingProc;
    m_getFunc["getToken"] = std::bind(&CommondProc::getTokenProc, this, std::placeholders::_1, std::placeholders::_2);
    m_setFunc["dryBox"] = dryBoxProc;
    m_setFunc["autoDry"] = autoDryProc;
    m_setFunc["dryPause"] = dryPauseProc;
    m_setFunc["autoHum"] = autoHumProc;
    m_getFunc["materialBinStatus"] = getMaterialBinStatus;
}

std::string CommondProc::GetCmdProc(int sockId, const std::string &key, json_object *obj)
{
    std::string result;
    logcImpl(1, "DataManager/CommondProc.cpp:127", "GetCmdProc key: %s obj : %s", key.c_str(), json_object_to_json_string(obj));
    auto it = m_getFunc.find(key);
    if (it != m_getFunc.end()) {
        result = it->second(obj, sockId);
    } else {
        logcImpl(2, "DataManager/CommondProc.cpp:134", "GetCmdProc no support key: %s", key.c_str());
    }
    return result;
}

std::string CommondProc::SetCmdProc(int sockId, const std::string &key, json_object *obj)
{
    std::string result;
    logcImpl(1, "DataManager/CommondProc.cpp:141", "SetCmdProc key: %s obj : %s", key.c_str(), json_object_to_json_string(obj));
    if (m_force && m_failNum < 3) {
        return "Received a force upgrade that prohibits any operation.";
    }
    auto it = m_setFunc.find(key);
    if (it != m_setFunc.end()) {
        result = it->second(obj, sockId);
    } else {
        logcImpl(2, "DataManager/CommondProc.cpp:150", "SetCmdProc no support key: %s", key.c_str());
    }
    return result;
}

void CommondProc::removeLogs()
{
    char cmd[256] = {0};
    const char *path = FileManagerGetLogPath();
    snprintf(cmd, sizeof(cmd), "rm -f %s*.7z && sync", path);
    logcImpl(1, "DataManager/CommondProc.cpp:164", "cmd:[%s]\n", cmd);
    char output[1024] = {0};
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "DataManager/CommondProc.cpp:169", "system fail! res = %s\n", output);
    }
}

static void reportExportProgress(int percent)
{
    CommondProc::GetInstance()->sendExportLogState(10, percent);
}

char *CommondProc::exportLog()
{
    sendExportLogState(10, 0);
    const char *logPath = NULL;
    logPath = FileManagerGetLogPath();
    struct timeval now;
    gettimeofday(&now, NULL);
    struct tm *date = localtime(&now.tv_sec);
    char savePath[512] = {0};
    snprintf(logFileName, sizeof(logFileName), "%d-%02d-%02d_%02d-%02d-%02d_creality_log.7z", date->tm_year + 1900, date->tm_mon + 1, date->tm_mday,
             date->tm_hour, date->tm_min, date->tm_sec);
    logcImpl(1, "DataManager/CommondProc.cpp:205", "fileName = %s", logFileName);
    snprintf(savePath, sizeof(savePath), "%s/%s", logPath, logFileName);
    logcImpl(1, "DataManager/CommondProc.cpp:207", "7z savePath = %s", savePath);
    SystemCmdWriteDeviceInfo(FileManagerGetTmpReadmeSystemInfoPath());
    SystemCmdRemoveLogArchives();
    char cmd[512] = {0};
    snprintf(cmd, sizeof(cmd), FileManagerGetZipLogsPasswordCmd(), LOG_ARCHIVE_PASSWORD, savePath, FileManagerGetLogPath(), FileManagerGetPrinterDataLogsPath(),
             FileManagerGetVarLogMessagesPath(), FileManagerGetConfigPath(), FileManagerGetTmpReadmeSystemInfoPath(), FileManagerGetHistoryPath(),
             FileManagerGetFaultCodePath(), "/tmp/mcu_update.log", FileManagerGetPrinterCfgPath(), FileManagerGetSwupdateLogPath());
    logcImpl(1, "DataManager/CommondProc.cpp:220", "export log cmd = %s\n", cmd);
    int result = CompressFile(cmd, reportExportProgress);
    logcImpl(1, "DataManager/CommondProc.cpp:224", "compress log result = %d\n", result);
    if (result != 0) {
        return NULL;
    }
    return logFileName;
}

std::string CommondProc::exportLogInfo(const char *fileName)
{
    json_object *root = json_object_new_object();
    if (fileName) {
        json_object_object_add(root, "exportLogInfo", json_object_new_string(fileName));
    } else {
        json_object_object_add(root, "exportLogInfo", json_object_new_string(""));
        logcImpl(2, "DataManager/CommondProc.cpp:243", "filename is NULL \n");
        json_object_put(root);
        return "";
    }
    std::string text = json_object_to_json_string(root);
    json_object_put(root);
    return text;
}

/* One key of a section of printer.cfg into the page's object. */
#define GET_KEY(key)                                                                \
    if (section.has(key)) {                                                         \
        auto &value = section[key];                                                 \
        json_object_object_add(object, key, json_object_new_string(value.c_str())); \
    }

std::string CommondProc::getPrinterConfig()
{
    logcImpl(1, "DataManager/CommondProc.cpp:254", "get printer config from printer.cfg");
    if (access(FileManagerGetPrinterCfgPath(), F_OK) == 0) {
        std::string path = FileManagerGetPrinterCfgPath();
        mINI::INIFile file(path);
        mINI::INIStructure ini;
        bool isRead = file.read(ini);
        if (isRead) {
            json_object *root = json_object_new_object();
            json_object *config = json_object_new_object();
            if (ini.has("stepper_x")) {
                json_object *object = json_object_new_object();
                auto &section = ini["stepper_x"];
                GET_KEY("homing_speed")
                GET_KEY("position_max")
                GET_KEY("position_min")
                GET_KEY("position_endstop")
                GET_KEY("microsteps")
                GET_KEY("rotation_distance")
                json_object_object_add(config, "stepper_x", object);
            }
            if (ini.has("tmc2209 stepper_x")) {
                json_object *object = json_object_new_object();
                auto &section = ini["tmc2209 stepper_x"];
                GET_KEY("run_current")
                GET_KEY("hold_current")
                json_object_object_add(config, "tmc2209_stepper_x", object);
            }
            if (ini.has("stepper_y")) {
                json_object *object = json_object_new_object();
                auto &section = ini["stepper_y"];
                GET_KEY("homing_speed")
                GET_KEY("position_max")
                GET_KEY("position_min")
                GET_KEY("position_endstop")
                GET_KEY("microsteps")
                GET_KEY("rotation_distance")
                json_object_object_add(config, "stepper_y", object);
            }
            if (ini.has("tmc2209 stepper_y")) {
                json_object *object = json_object_new_object();
                auto &section = ini["tmc2209 stepper_y"];
                GET_KEY("run_current")
                GET_KEY("hold_current")
                json_object_object_add(config, "tmc2209_stepper_y", object);
            }
            if (ini.has("stepper_z")) {
                json_object *object = json_object_new_object();
                auto &section = ini["stepper_z"];
                GET_KEY("homing_speed")
                GET_KEY("position_max")
                GET_KEY("position_min")
                GET_KEY("position_endstop")
                GET_KEY("microsteps")
                GET_KEY("rotation_distance")
                json_object_object_add(config, "stepper_z", object);
            }
            if (ini.has("tmc2209 stepper_z")) {
                json_object *object = json_object_new_object();
                auto &section = ini["tmc2209 stepper_z"];
                GET_KEY("run_current")
                GET_KEY("hold_current")
                json_object_object_add(config, "tmc2209_stepper_z", object);
            }
            if (ini.has("extruder")) {
                json_object *object = json_object_new_object();
                auto &section = ini["extruder"];
                GET_KEY("nozzle_diameter")
                GET_KEY("filament_diameter")
                GET_KEY("min_temp")
                GET_KEY("max_temp")
                GET_KEY("microsteps")
                GET_KEY("rotation_distance")
                GET_KEY("pressure_advance")
                GET_KEY("pressure_advance_smooth_time")
                GET_KEY("pid_Kp")
                GET_KEY("pid_Ki")
                GET_KEY("pid_Kd")
                GET_KEY("max_power")
                json_object_object_add(config, "extruder", object);
            }
            if (ini.has("heater_fan hotend_fan")) {
                json_object *object = json_object_new_object();
                auto &section = ini["heater_fan hotend_fan"];
                GET_KEY("heater_temp")
                json_object_object_add(config, "heater_fan_hotend_fan", object);
            }
            if (ini.has("tmc2209 extruder")) {
                json_object *object = json_object_new_object();
                auto &section = ini["tmc2209 extruder"];
                GET_KEY("run_current")
                GET_KEY("hold_current")
                json_object_object_add(config, "tmc2209_extruder", object);
            }
            if (ini.has("heater_bed")) {
                json_object *object = json_object_new_object();
                auto &section = ini["heater_bed"];
                GET_KEY("pid_Kp")
                GET_KEY("pid_Ki")
                GET_KEY("pid_Kd")
                GET_KEY("min_temp")
                GET_KEY("max_temp")
                GET_KEY("max_power")
                json_object_object_add(config, "heater_bed", object);
            }
            if (ini.has("bed_mesh")) {
                json_object *object = json_object_new_object();
                auto &section = ini["bed_mesh"];
                GET_KEY("speed")
                GET_KEY("mesh_min")
                GET_KEY("mesh_max")
                GET_KEY("probe_count")
                GET_KEY("horizontal_move_z")
                json_object_object_add(config, "bed_mesh", object);
            }
            if (ini.has("printer")) {
                json_object *object = json_object_new_object();
                auto &section = ini["printer"];
                GET_KEY("max_velocity")
                GET_KEY("max_accel")
                GET_KEY("max_z_velocity")
                GET_KEY("max_z_accel")
                GET_KEY("max_accel_to_decel")
                GET_KEY("square_corner_velocity")
                json_object_object_add(config, "printer", object);
            }
            if (ini.has("prtouch")) {
                json_object *object = json_object_new_object();
                auto &section = ini["prtouch"];
                GET_KEY("z_offset")
                GET_KEY("min_hold")
                GET_KEY("max_hold")
                json_object_object_add(config, "prtouch", object);
            }
            json_object_object_add(root, "printerCfgInfo", config);
            std::string text = json_object_to_json_string(root);
            json_object_put(root);
            return text;
        } else {
            logcImpl(1, "DataManager/CommondProc.cpp:569", "read printer.cfg failed\n");
        }
    } else {
        logcImpl(1, "DataManager/CommondProc.cpp:572", "no printer.cfg \n");
    }
    return "";
}

/* One key of the page's object into its section of printer.cfg, where the section has the key and the text is not empty. */
#define SET_KEY(object, name, key)                                                        \
    {                                                                                     \
        json_object *value = json_object_object_get(object, key);                         \
        if (value && json_object_is_type(value, json_type_string) && section.has(key)) {  \
            std::string text = json_object_get_string(value);                             \
            if (text != "") {                                                             \
                ini[name][key] = text;                                                    \
            }                                                                             \
        }                                                                                 \
    }

std::string CommondProc::setPrinterConfig(json_object *obj)
{
    logcImpl(1, "DataManager/CommondProc.cpp:585", "set printer config to printer.cfg");
    if (access(FileManagerGetPrinterCfgPath(), F_OK) == 0) {
        std::string path = FileManagerGetPrinterCfgPath();
        mINI::INIFile file(path);
        mINI::INIStructure ini;
        bool isRead = file.read(ini);
        if (isRead) {
            json_object *stepperX = json_object_object_get(obj, "stepper_x");
            if (stepperX && json_object_is_type(stepperX, json_type_object) && ini.has("stepper_x")) {
                auto &section = ini["stepper_x"];
                SET_KEY(stepperX, "stepper_x", "homing_speed")
                SET_KEY(stepperX, "stepper_x", "position_max")
                SET_KEY(stepperX, "stepper_x", "position_min")
                SET_KEY(stepperX, "stepper_x", "position_endstop")
                SET_KEY(stepperX, "stepper_x", "microsteps")
                SET_KEY(stepperX, "stepper_x", "rotation_distance")
            }
            json_object *tmc2209StepperX = json_object_object_get(obj, "tmc2209_stepper_x");
            if (tmc2209StepperX && json_object_is_type(tmc2209StepperX, json_type_object) && ini.has("tmc2209 stepper_x")) {
                auto &section = ini["tmc2209 stepper_x"];
                SET_KEY(tmc2209StepperX, "tmc2209 stepper_x", "run_current")
                SET_KEY(tmc2209StepperX, "tmc2209 stepper_x", "hold_current")
            }
            json_object *stepperY = json_object_object_get(obj, "stepper_y");
            if (stepperY && json_object_is_type(stepperY, json_type_object) && ini.has("stepper_y")) {
                auto &section = ini["stepper_y"];
                SET_KEY(stepperY, "stepper_y", "homing_speed")
                SET_KEY(stepperY, "stepper_y", "position_max")
                SET_KEY(stepperY, "stepper_y", "position_min")
                SET_KEY(stepperY, "stepper_y", "position_endstop")
                SET_KEY(stepperY, "stepper_y", "microsteps")
                SET_KEY(stepperY, "stepper_y", "rotation_distance")
            }
            json_object *tmc2209StepperY = json_object_object_get(obj, "tmc2209_stepper_y");
            if (tmc2209StepperY && json_object_is_type(tmc2209StepperY, json_type_object) && ini.has("tmc2209 stepper_y")) {
                auto &section = ini["tmc2209 stepper_y"];
                SET_KEY(tmc2209StepperY, "tmc2209 stepper_y", "run_current")
                SET_KEY(tmc2209StepperY, "tmc2209 stepper_y", "hold_current")
            }
            json_object *stepperZ = json_object_object_get(obj, "stepper_z");
            if (stepperZ && json_object_is_type(stepperZ, json_type_object) && ini.has("stepper_z")) {
                auto &section = ini["stepper_z"];
                SET_KEY(stepperZ, "stepper_z", "homing_speed")
                SET_KEY(stepperZ, "stepper_z", "position_max")
                SET_KEY(stepperZ, "stepper_z", "position_min")
                SET_KEY(stepperZ, "stepper_z", "position_endstop")
                SET_KEY(stepperZ, "stepper_z", "microsteps")
                SET_KEY(stepperZ, "stepper_z", "rotation_distance")
            }
            json_object *tmc2209StepperZ = json_object_object_get(obj, "tmc2209_stepper_z");
            if (tmc2209StepperZ && json_object_is_type(tmc2209StepperZ, json_type_object) && ini.has("tmc2209 stepper_z")) {
                auto &section = ini["tmc2209 stepper_z"];
                SET_KEY(tmc2209StepperZ, "tmc2209 stepper_z", "run_current")
                SET_KEY(tmc2209StepperZ, "tmc2209 stepper_z", "hold_current")
            }
            json_object *extruder = json_object_object_get(obj, "extruder");
            if (extruder && json_object_is_type(extruder, json_type_object) && ini.has("extruder")) {
                auto &section = ini["extruder"];
                SET_KEY(extruder, "extruder", "rotation_distance")
                SET_KEY(extruder, "extruder", "microsteps")
                SET_KEY(extruder, "extruder", "nozzle_diameter")
                SET_KEY(extruder, "extruder", "filament_diameter")
                SET_KEY(extruder, "extruder", "min_temp")
                SET_KEY(extruder, "extruder", "max_temp")
                SET_KEY(extruder, "extruder", "pressure_advance")
                SET_KEY(extruder, "extruder", "pressure_advance_smooth_time")
                SET_KEY(extruder, "extruder", "pid_Kp")
                SET_KEY(extruder, "extruder", "pid_Ki")
                SET_KEY(extruder, "extruder", "pid_Kd")
                SET_KEY(extruder, "extruder", "max_power")
            }
            json_object *tmc2209Extruder = json_object_object_get(obj, "tmc2209_extruder");
            if (tmc2209Extruder && json_object_is_type(tmc2209Extruder, json_type_object) && ini.has("tmc2209 extruder")) {
                auto &section = ini["tmc2209 extruder"];
                SET_KEY(tmc2209Extruder, "tmc2209 extruder", "run_current")
                SET_KEY(tmc2209Extruder, "tmc2209 extruder", "hold_current")
            }
            json_object *heaterFanHotendFan = json_object_object_get(obj, "heater_fan_hotend_fan");
            if (heaterFanHotendFan && json_object_is_type(heaterFanHotendFan, json_type_object) && ini.has("heater_fan hotend_fan")) {
                auto &section = ini["heater_fan hotend_fan"];
                SET_KEY(heaterFanHotendFan, "heater_fan hotend_fan", "heater_temp")
            }
            json_object *heaterBed = json_object_object_get(obj, "heater_bed");
            if (heaterBed && json_object_is_type(heaterBed, json_type_object) && ini.has("heater_bed")) {
                auto &section = ini["heater_bed"];
                SET_KEY(heaterBed, "heater_bed", "pid_Kp")
                SET_KEY(heaterBed, "heater_bed", "pid_Ki")
                SET_KEY(heaterBed, "heater_bed", "pid_Kd")
                SET_KEY(heaterBed, "heater_bed", "min_temp")
                SET_KEY(heaterBed, "heater_bed", "max_temp")
                SET_KEY(heaterBed, "heater_bed", "max_power")
            }
            json_object *bedMesh = json_object_object_get(obj, "bed_mesh");
            if (bedMesh && json_object_is_type(bedMesh, json_type_object) && ini.has("bed_mesh")) {
                auto &section = ini["bed_mesh"];
                SET_KEY(bedMesh, "bed_mesh", "speed")
                SET_KEY(bedMesh, "bed_mesh", "mesh_min")
                SET_KEY(bedMesh, "bed_mesh", "mesh_max")
                SET_KEY(bedMesh, "bed_mesh", "probe_count")
                SET_KEY(bedMesh, "bed_mesh", "horizontal_move_z")
            }
            json_object *printer = json_object_object_get(obj, "printer");
            if (printer && json_object_is_type(printer, json_type_object) && ini.has("printer")) {
                auto &section = ini["printer"];
                SET_KEY(printer, "printer", "max_velocity")
                SET_KEY(printer, "printer", "max_accel")
                SET_KEY(printer, "printer", "max_z_velocity")
                SET_KEY(printer, "printer", "max_z_accel")
                SET_KEY(printer, "printer", "max_accel_to_decel")
                SET_KEY(printer, "printer", "square_corner_velocity")
            }
            json_object *prtouch = json_object_object_get(obj, "prtouch");
            if (prtouch && json_object_is_type(prtouch, json_type_object) && ini.has("prtouch")) {
                auto &section = ini["prtouch"];
                SET_KEY(prtouch, "prtouch", "z_offset")
                SET_KEY(prtouch, "prtouch", "min_hold")
                SET_KEY(prtouch, "prtouch", "max_hold")
            }
            bool isWritten = file.write(ini, true);
            if (isWritten) {
                return getPrinterConfig();
            } else {
                logcImpl(1, "DataManager/CommondProc.cpp:1074", "write printer.cfg failed \n");
            }
        }
    } else {
        logcImpl(1, "DataManager/CommondProc.cpp:1078", "no printer.cfg \n");
    }
    return "";
}

std::string CommondProc::removeProbedMatrix()
{
    logcImpl(1, "DataManager/CommondProc.cpp:1085", "remove [bed_mesh default] from printer.cfg");
    if (access(FileManagerGetPrinterCfgPath(), F_OK) == 0) {
        std::string path = FileManagerGetPrinterCfgPath();
        mINI::INIFile file(path);
        mINI::INIStructure ini;
        bool isRead = file.read(ini);
        if (isRead) {
            if (ini.has("bed_mesh default")) {
                bool isRemoved = ini.remove("bed_mesh default");
                if (isRemoved) {
                    bool isWritten = file.write(ini, true);
                    if (isWritten) {
                        return getProbedMatrix();
                    } else {
                        logcImpl(1, "DataManager/CommondProc.cpp:1099", "write printer.cfg failed \n");
                    }
                } else {
                    logcImpl(1, "DataManager/CommondProc.cpp:1102", "remove [bed_mesh default] failed \n");
                }
            }
        } else {
            logcImpl(1, "DataManager/CommondProc.cpp:1106", "read printer.cfg failed\n");
        }
    } else {
        logcImpl(1, "DataManager/CommondProc.cpp:1109", "no printer.cfg \n");
    }
    return "";
}

std::string CommondProc::getProbedMatrix()
{
    logcImpl(1, "DataManager/CommondProc.cpp:1116", "get probed matrix from printer.cfg");
    if (access(FileManagerGetPrinterCfgPath(), F_OK) == 0) {
        std::string path = FileManagerGetPrinterCfgPath();
        mINI::INIFile file(path);
        mINI::INIStructure ini;
        bool isRead = file.read(ini);
        int xCount = 0;
        int yCount = 0;
        if (isRead) {
            json_object *root = json_object_new_object();
            if (ini.has("bed_mesh default")) {
                json_object *matrix = json_object_new_object();
                auto &mesh = ini["bed_mesh default"];
                if (mesh.has("x_count") && mesh.has("y_count")) {
                    auto &xText = mesh["x_count"];
                    auto &yText = mesh["y_count"];
                    xCount = atoi(xText.c_str());
                    yCount = atoi(yText.c_str());
                    json_object_object_add(matrix, "num", json_object_new_int(xCount * yCount));
                    if (mesh.has("points") && mesh.has("min_x") && mesh.has("min_y") && mesh.has("max_x") && mesh.has("max_y")) {
                        auto &points = mesh["points"];
                        auto &minX = mesh["min_x"];
                        auto &minY = mesh["min_y"];
                        auto &maxX = mesh["max_x"];
                        auto &maxY = mesh["max_y"];
                        float xStep = (atof(maxX.c_str()) - atof(minX.c_str())) / (atoi(xText.c_str()) - 1);
                        float yStep = (atof(maxY.c_str()) - atof(minY.c_str())) / (atoi(yText.c_str()) - 1);
                        mINI::INIStringUtil::replace(points, "\n#*# \t  ", ", ");
                        points = points.substr(2);
                        json_object *values = json_object_new_array();
                        for (int y = 0; y < yCount; y++) {
                            std::string yValue = std::to_string(atof(minY.c_str()) + y * yStep);
                            for (int x = 0; x < xCount; x++) {
                                size_t end = points.find(", ");
                                std::string zValue = points.substr(0, end);
                                std::string xValue = std::to_string(atof(minX.c_str()) + x * xStep);
                                points = points.substr(end + 2);
                                json_object *point = json_object_new_object();
                                json_object_object_add(point, "x", json_object_new_string(xValue.c_str()));
                                json_object_object_add(point, "y", json_object_new_string(yValue.c_str()));
                                json_object_object_add(point, "z", json_object_new_string(zValue.c_str()));
                                json_object_array_add(values, point);
                            }
                        }
                        json_object_object_add(matrix, "val", values);
                    }
                }
                json_object_object_add(root, "probedMatrix", matrix);
            } else {
                json_object_object_add(root, "probedMatrix", json_object_new_string(""));
            }
            std::string text = json_object_to_json_string(root);
            json_object_put(root);
            return text;
        }
    }
    return "";
}

int CommondProc::removeVideo(std::string printId, std::string file)
{
    logcImpl(1, "DataManager/CommondProc.cpp:1180", "ProcVideoRemove file = %s\n", file.c_str());
    FileControl control = FILE_CONTROL__INIT;
    control.has_cmd = 1;
    control.cmd = 3;
    control.has_printid = 1;
    control.printid.data = (uint8_t *)printId.c_str();
    control.printid.len = printId.length();
    control.has_file = 1;
    control.file.data = (uint8_t *)file.c_str();
    control.file.len = file.length();
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1836, file_control, &control);
    return sendToMaster(&frame, size);
}

int CommondProc::renameVideo(std::string printId, std::string file, std::string target)
{
    logcImpl(1, "DataManager/CommondProc.cpp:1198", "ProcVideoRename file = %s to %s\n", file.c_str(), target.c_str());
    FileControl control = FILE_CONTROL__INIT;
    control.has_cmd = 1;
    control.cmd = 2;
    control.has_printid = 1;
    control.printid.data = (uint8_t *)printId.c_str();
    control.printid.len = printId.length();
    control.has_file = 1;
    control.file.data = (uint8_t *)file.c_str();
    control.file.len = file.length();
    control.has_param1 = 1;
    control.param1.data = (uint8_t *)target.c_str();
    control.param1.len = target.length();
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1836, file_control, &control);
    return sendToMaster(&frame, size);
}

std::string CommondProc::ratesToJson(std::string feedrate, std::string flowrate)
{
    json_object *root = json_object_new_object();
    json_object_object_add(root, "curFeedratePct", json_object_new_string(feedrate.c_str()));
    json_object_object_add(root, "curFlowratePct", json_object_new_string(flowrate.c_str()));
    std::string text = json_object_to_json_string(root);
    json_object_put(root);
    return text;
}

std::string CommondProc::positionToJson(std::string position)
{
    json_object *root = json_object_new_object();
    json_object_object_add(root, "curPosition", json_object_new_string(position.c_str()));
    char homed[100] = {0};
    PrinterState &state = AttributeProc::GetInstance()->getState();
    snprintf(homed, sizeof(homed), "X:%d Y:%d Z:%d", state.homed.x, state.homed.y, state.homed.z);
    json_object_object_add(root, "autohome", json_object_new_string(homed));
    double offset = state.axisOffset.z / 1000.0;
    char offsetText[16] = {0};
    snprintf(offsetText, sizeof(offsetText), "%.3f", offset);
    json_object_object_add(root, "curZOffset", json_object_new_string(offsetText));
    std::string text = json_object_to_json_string(root);
    json_object_put(root);
    return text;
}

std::string CommondProc::getMaterials()
{
    std::string text;
    std::string path = FileManagerGetMaterialDatabasePath();
    json_object *file = json_object_from_file(path.c_str());
    if (file) {
        json_object *list = get_array(get_object(file, "result"), "list");
        if (list) {
            json_object *root = json_object_new_object();
            json_object_object_add(root, "retMaterials", json_object_get(list));
            text = json_object_to_json_string(root);
            logcImpl(1, "DataManager/CommondProc.cpp:1258", "send materials = %s", text.c_str());
            json_object_put(root);
        }
        json_object_put(file);
    }
    return text;
}

std::string CommondProc::reqMaterialsProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    std::string result;
    logcImpl(1, "DataManager/CommondProc.cpp:1270", "property id: ReqMaterials, value: %d\n", value);
    if (value == 1) {
        result = getMaterials();
    }
    return result;
}

std::string CommondProc::reportDiskInfoProc(json_object *, int)
{
    DiskUsage usage = DiskInfoGetUserData(AttributeProc::GetInstance()->getState().model);
    char buffer[128] __attribute__((unused));
    double total = usage.totalSize;
    double free = DiskInfoGetFreeSize(FileManagerGetMntUDISKPath()) / 1048576.0;
    double used = total - free;
    json_object *root = json_object_new_object();
    json_object_object_add(root, "diskTotalSize", json_object_new_double(total));
    json_object_object_add(root, "diskUsedSize", json_object_new_double(used));
    std::string text = json_object_to_json_string(root);
    json_object_put(root);
    logcImpl(1, "DataManager/CommondProc.cpp:1290", "ReportDiskInfo value: %s\n", text.c_str());
    return text;
}

std::string CommondProc::getGcodeFiles(std::string path)
{
    json_object *files = json_object_from_file(path.c_str());
    if (files) {
        json_object *root = json_object_new_object();
        json_object_object_add(root, "retGcodeFileInfo2", files);
        std::string text = json_object_to_json_string(root);
        logcImpl(1, "DataManager/CommondProc.cpp:1301", "send new gcodes = %s", text.c_str());
        json_object_put(root);
        return text;
    }
    return "";
}

std::string CommondProc::getGcodeFileList(const std::string &path)
{
    std::string list;
    json_object *files = json_object_from_file(path.c_str());
    if (files) {
        int length = json_object_array_length(files);
        int count = 0;
        for (int i = 0; i < length; i++) {
            json_object *file = json_object_array_get_idx(files, i);
            int type = json_object_get_int(json_object_object_get(file, "type"));
            if (type == 8 && json_object_object_get(file, "name") && json_object_object_get(file, "path") && json_object_object_get(file, "file_size") &&
                json_object_object_get(file, "floorHeight") && json_object_object_get(file, "create_time") && json_object_object_get(file, "consumables") &&
                json_object_object_get(file, "thumbnail")) {
                std::string name = json_object_get_string(json_object_object_get(file, "name"));
                std::string filePath = json_object_get_string(json_object_object_get(file, "path"));
                list = list + filePath.substr(0, filePath.find(name) - 1) + ":";
                list = list + name + ":";
                int size = json_object_get_int(json_object_object_get(file, "file_size"));
                list = list + std::to_string(size) + ":";
                float height = json_object_get_double(json_object_object_get(file, "floorHeight")) / 100.0;
                list = list + std::to_string(height) + ":";
                int time = json_object_get_int(json_object_object_get(file, "create_time"));
                list = list + std::to_string(time) + ":";
                int consumables = json_object_get_int(json_object_object_get(file, "consumables"));
                list = list + std::to_string(consumables) + ":";
                std::string thumbnail = json_object_get_string(json_object_object_get(file, "thumbnail"));
                list = list + thumbnail + ":";
                std::string colors = get_string(file, "materialColors");
                if (colors.size() > 7 && colors.find(";") != std::string::npos) {
                    list = list + "1;";
                } else {
                    list = list + "0;";
                }
                count++;
            }
        }
        json_object *info = json_object_new_object();
        json_object_object_add(info, "totalNum", json_object_new_int(count));
        json_object_object_add(info, "fileInfo", json_object_new_string(list.c_str()));
        json_object *root = json_object_new_object();
        json_object_object_add(root, "retGcodeFileInfo", info);
        std::string text = json_object_to_json_string(root);
        json_object_put(root);
        json_object_put(files);
        return text;
    }
    return "";
}

std::string CommondProc::getHistory()
{
    logcImpl(1, "DataManager/CommondProc.cpp:1366", "get history record from file");
    if (access(FileManagerGetPrintHistoryRecordPath(), F_OK) == 0) {
        json_object *file = json_object_from_file(FileManagerGetPrintHistoryRecordPath());
        if (file) {
            json_object *list = json_object_object_get(file, "list");
            int length = json_object_array_length(list);
            int time = 0;
            int material = 0;
            logcImpl(1, "DataManager/CommondProc.cpp:1376", "recordSize = %d", length);
            for (int i = 0; i < length; i++) {
                json_object *record = json_object_array_get_idx(list, i);
                int usedTime = json_object_get_int(json_object_object_get(record, "usagetime"));
                time += usedTime;
                int usedMaterial = json_object_get_int(json_object_object_get(record, "usagematerial"));
                material += usedMaterial;
            }
            json_object *root = json_object_new_object();
            json_object_object_add(root, "totalJob", json_object_new_int(length));
            json_object_object_add(root, "totalUsageTime", json_object_new_int(time));
            json_object_object_add(root, "totalUsageMaterial", json_object_new_int(material));
            json_object_object_add(root, "historyList", list);
            json_object_get(list);
            std::string text = json_object_to_json_string(root);
            json_object_put(root);
            json_object_put(file);
            return text;
        } else {
            logcImpl(2, "DataManager/CommondProc.cpp:1397", "read json object fail\n");
        }
    } else {
        logcImpl(1, "DataManager/CommondProc.cpp:1400", "no history record\n");
    }
    return "";
}

std::string CommondProc::getElapseVideos()
{
    logcImpl(1, "DataManager/CommondProc.cpp:1407", "get elapse list from file");
    if (access(FileManagerGetDelayImageInfoPath(), F_OK) == 0) {
        json_object *file = json_object_from_file(FileManagerGetDelayImageInfoPath());
        if (file) {
            json_object *list = json_object_object_get(file, "list");
            int length = json_object_array_length(list);
            logcImpl(1, "DataManager/CommondProc.cpp:1414", "listSize = %d", length);
            json_object *root = json_object_new_object();
            json_object_object_add(root, "elapseVideoList", list);
            json_object_get(list);
            std::string text = json_object_to_json_string(root);
            json_object_put(root);
            json_object_put(file);
            return text;
        } else {
            logcImpl(2, "DataManager/CommondProc.cpp:1425", "read json object fail\n");
        }
    } else {
        logcImpl(1, "DataManager/CommondProc.cpp:1428", "no history record\n");
    }
    return "";
}

int CommondProc::sendExportLogState(int state, int progress)
{
    ExportLogState message = EXPORT_LOG_STATE__INIT;
    message.state = state;
    message.progress = progress;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1704, export_log_state, &message);
    return sendToMaster(&frame, size);
}

std::string CommondProc::fanProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1447", "property id: fan, value: %d", value);
    MultiFan fan = MULTI_FAN__INIT;
    fan.has_multi_fan_model = 1;
    if (value == 0) {
        fan.multi_fan_model = 0;
    } else {
        fan.multi_fan_model = 100;
    }
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.fan = &fan;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::fanCaseProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1466", "property id: fanCase, value: %d\n", value);
    MultiFan fan = MULTI_FAN__INIT;
    fan.has_multi_fan_case = 1;
    if (value == 0) {
        fan.multi_fan_case = 0;
    } else {
        fan.multi_fan_case = 100;
    }
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.fan = &fan;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::fanAuxiliaryProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1486", "property id: fanAuxiliary, value: %d\n", value);
    MultiFan fan = MULTI_FAN__INIT;
    fan.has_multi_fan_auxiliary = 1;
    if (value == 0) {
        fan.multi_fan_auxiliary = 0;
    } else {
        fan.multi_fan_auxiliary = 100;
    }
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.fan = &fan;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::nozzleTempControlProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1507", "property id: nozzleTempControl, value: %d\n", value);
    Extruder msg = EXTRUDER__INIT;
    msg.has_extruder = 1;
    msg.extruder = value;
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.nozzletemp = &msg;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::boxTempControlProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1526", "property id: boxTempControlProc, value: %d\n", value);
    Chamber msg = CHAMBER__INIT;
    msg.has_chamber = 1;
    msg.chamber = value;
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.chambertargettemp = &msg;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::bedTempControlProc(json_object *obj, int)
{
    json_object *value = obj;
    if (value && json_object_is_type(value, json_type_object)) {
        json_object *num = json_object_object_get(value, "num");
        json_object *val = json_object_object_get(value, "val");
        if (num && json_object_is_type(num, json_type_int) && val && json_object_is_type(val, json_type_int)) {
            logcImpl(1, "DataManager/CommondProc.cpp:1548", "property id: bedTempControl, num: %d val: %d\n", json_object_get_int(num), json_object_get_int(val));
            HeaterBed bed = HEATER_BED__INIT;
            switch (json_object_get_int(num)) {
            case 0:
                if (AttributeProc::GetInstance()->getState().model == 1002) {
                    bed.has_heater_bed_0 = 1;
                    bed.heater_bed_0 = json_object_get_int(val);
                } else {
                    bed.has_heater_bed = 1;
                    bed.heater_bed = json_object_get_int(val);
                }
                break;
            case 1:
                bed.has_heater_bed_1 = 1;
                bed.heater_bed_1 = json_object_get_int(val);
                break;
            case 2:
                bed.has_heater_bed_2 = 1;
                bed.heater_bed_2 = json_object_get_int(val);
                break;
            default:
                break;
            }
            WebControlPrint print = WEB_CONTROL_PRINT__INIT;
            print.bedtemp = &bed;
            MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
            sendToMaster(&frame, size);
        }
    }
    return "";
}

std::string CommondProc::stopProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1588", "property id: stop, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_stop = 1;
    print.stop = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::pauseProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1603", "property id: pause, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_pause = 1;
    print.pause = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::repoPlrStatusProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1618", "property id: repoPlrStatus, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_offcontinue = 1;
    print.offcontinue = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::gcodeCmdProc(json_object *obj, int)
{
    std::string value = get_string(obj);
    logcImpl(1, "DataManager/CommondProc.cpp:1633", "property id: gcodeCmd, value: %s\n", value.c_str());
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_gcodecmd = 1;
    print.gcodecmd.data = (uint8_t *)value.c_str();
    print.gcodecmd.len = value.size() + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::setFeedratePctProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    char text[256] = {0};
    logcImpl(1, "DataManager/CommondProc.cpp:1651", "property id: setFeedratePct, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    snprintf(text, sizeof(text), "S%d", value);
    logcImpl(1, "DataManager/CommondProc.cpp:1654", "property id: setFeedratePct, value: %s\n", text);
    print.has_setfeedratepct = 1;
    print.setfeedratepct.data = (uint8_t *)text;
    print.setfeedratepct.len = strlen(text) + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::setFlowratePctProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    char text[256] = {0};
    logcImpl(1, "DataManager/CommondProc.cpp:1670", "property id: setFlowratePct, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    snprintf(text, sizeof(text), "S%d", value);
    print.has_setflowratepct = 1;
    print.setflowratepct.data = (uint8_t *)text;
    print.setflowratepct.len = strlen(text) + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::setPositionProc(json_object *obj, int)
{
    std::string value = get_string(obj);
    logcImpl(1, "DataManager/CommondProc.cpp:1687", "property id: setPosition, value: %s\n", value.c_str());
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_setposition = 1;
    print.setposition.data = (uint8_t *)value.c_str();
    print.setposition.len = value.size() + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::autohomeProc(json_object *obj, int)
{
    std::string value = get_string(obj);
    logcImpl(1, "DataManager/CommondProc.cpp:1704", "property id: autohome, value: %s\n", value.c_str());
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_autohome = 1;
    print.autohome.data = (uint8_t *)value.c_str();
    print.autohome.len = value.size() + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::enableSelfTestProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1720", "property id: enableSelfTest, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_enableselftest = 1;
    print.enableselftest = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::opGcodeFileProc(json_object *obj, int)
{
    std::string value = get_string(obj, "opGcodeFile");
    logcImpl(1, "DataManager/CommondProc.cpp:1735", "property id: opGcodeFile, value: %s\n", value.c_str());
    const char *command = value.c_str();
    PrinterState &state = AttributeProc::GetInstance()->getState();
    if (strstr(command, "printprt:")) {
        std::string printId = get_string(obj, "printId");
        setPrintFrom(0);
        const char *file = strstr(command, ":") + 1;
        logcImpl(1, "DataManager/CommondProc.cpp:1742", "property id: pTemp, value: %s\n", file);
        WebControlPrint print = WEB_CONTROL_PRINT__INIT;
        print.has_print = 1;
        print.print.data = (uint8_t *)file;
        print.print.len = strlen(file) + 1;
        if (printId.size()) {
            print.has_printid = 1;
            logcImpl(1, "DataManager/CommondProc.cpp:1750", "property id: printId: %s\n", printId.c_str());
            print.printid.data = (uint8_t *)printId.c_str();
            print.printid.len = printId.size();
        }
        MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
        sendToMaster(&frame, size);
    } else if (strstr(command, "renameprt:")) {
        std::string files = strstr(command, ":") + 1;
        logcImpl(1, "DataManager/CommondProc.cpp:1760", "property id: pTemp, value: %s\n", files.c_str());
        int colon = files.find(":");
        std::string target = files.substr(colon + 1, files.length());
        std::string source = files.substr(0, colon);
        logcImpl(1, "DataManager/CommondProc.cpp:1765", "source = %s", source.c_str());
        logcImpl(1, "DataManager/CommondProc.cpp:1766", "target = %s\n", target.c_str());
        if (source.find(state.gcodePath) == 0 && target.find(state.gcodePath) == 0) {
            rename(source.c_str(), target.c_str());
            system("sync");
        } else {
            logcImpl(2, "DataManager/CommondProc.cpp:1774", "illegal file name\n");
        }
    } else if (strstr(command, "deleteprt:")) {
        std::string file = strstr(command, ":") + 1;
        logcImpl(1, "DataManager/CommondProc.cpp:1777", "property id: pTemp, value: %s\n", file.c_str());
        if (file.find(state.gcodePath) == 0 || file.find(state.udiskPath) == 0) {
            remove(file.c_str());
            system("sync");
        } else {
            logcImpl(2, "DataManager/CommondProc.cpp:1784", "illegal file name\n");
        }
    }
    return "";
}

std::string CommondProc::setZOffsetProc(json_object *obj, int)
{
    std::string value = get_string(obj);
    logcImpl(1, "DataManager/CommondProc.cpp:1793", "property id: zOffset, value: %s\n", value.c_str());
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_axisrecoup = 1;
    print.axisrecoup.data = (uint8_t *)value.c_str();
    print.axisrecoup.len = value.size() + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::motorLockProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1809", "property id: motorLock, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_motorlock = 1;
    print.motorlock = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::heatersOffProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1824", "property id: heatersOff, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_heatersoff = 1;
    print.heatersoff = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::velocityLimitsProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1840", "property id: velocityLimits, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    std::string text = std::to_string(value);
    print.has_velocitylimits = 1;
    print.velocitylimits.data = (uint8_t *)text.c_str();
    print.velocitylimits.len = text.size() + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::accelerationLimitsProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1859", "property id: accelerationLimits, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    std::string text = std::to_string(value);
    print.has_accelerationlimits = 1;
    print.accelerationlimits.data = (uint8_t *)text.c_str();
    print.accelerationlimits.len = text.size() + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::cornerVelocityLimitsProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1876", "property id: cornerVelocityLimits, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    std::string text = std::to_string(value);
    print.has_cornervelocitylimits = 1;
    print.cornervelocitylimits.data = (uint8_t *)text.c_str();
    print.cornervelocitylimits.len = text.size() + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::accelToDecelLimitsProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1894", "property id: accelToDecelLimits, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    std::string text = std::to_string(value);
    print.has_acceltodecellimits = 1;
    print.acceltodecellimits.data = (uint8_t *)text.c_str();
    print.acceltodecellimits.len = text.size() + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::pressureAdvanceProc(json_object *obj, int)
{
    std::string value = get_string(obj);
    logcImpl(1, "DataManager/CommondProc.cpp:1911", "property id: pressureAdvance, value: %s\n", value.c_str());
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_pressureadvance = 1;
    print.pressureadvance.data = (uint8_t *)value.c_str();
    print.pressureadvance.len = value.size() + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::smoothTimeProc(json_object *obj, int)
{
    std::string value = get_string(obj);
    logcImpl(1, "DataManager/CommondProc.cpp:1928", "property id: smoothTime, value: %s\n", value.c_str());
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_smoothtime = 1;
    print.smoothtime.data = (uint8_t *)value.c_str();
    print.smoothtime.len = value.size() + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::videoElapseProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1945", "property id: videoElapse, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_videoelapse = 1;
    print.videoelapse = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::nozzleMoveSnapshotProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1961", "property id: nozzleMoveSnapshot, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_nozzlemovesnapshot = 1;
    print.nozzlemovesnapshot = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::videoElapseFrameProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1976", "property id: videoElapseFrame, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_videoelapseframe = 1;
    print.videoelapseframe = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::videoElapseIntervalProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:1992", "property id: videoElapseInterval, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_videoelapseinterval = 1;
    print.videoelapseinterval = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::bedTempAutoPidProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2007", "property id: bedTempAutoPid, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_bedtempautopid = 1;
    print.bedtempautopid = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::nozzleTempAutoPidProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2023", "property id: nozzleTempAutoPid, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_nozzletempautopid = 1;
    print.nozzletempautopid = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::startAutoPidProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2039", "property id: startAutoPid, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_startautopid = 1;
    print.startautopid = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::materialDetectProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2055", "property id: materialDetect, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    std::string text = std::to_string(value);
    print.has_materialdetect = 1;
    print.materialdetect.data = (uint8_t *)text.c_str();
    print.materialdetect.len = text.size() + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::powerLossSwProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2073", "property id: powerLossSw, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_powerlosssw = 1;
    print.powerlosssw = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::resonanceTestProc(json_object *obj, int)
{
    std::string value = get_string(obj);
    logcImpl(1, "DataManager/CommondProc.cpp:2089", "property id: resonanceTest, value: %s\n", value.c_str());
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_resonancetest = 1;
    print.resonancetest.data = (uint8_t *)value.c_str();
    print.resonancetest.len = value.size() + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::manualLevelProc(json_object *obj, int)
{
    std::string value = get_string(obj);
    logcImpl(1, "DataManager/CommondProc.cpp:2106", "property id: manualLevel, value: %s\n", value.c_str());
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_manuallevel = 1;
    print.manuallevel.data = (uint8_t *)value.c_str();
    print.manuallevel.len = value.size() + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::autoLevelProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2122", "property id: autoLevel, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_autolevel = 1;
    print.autolevel = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::restartKlipperProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2137", "property id: restartKlipper, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_restartklipper = 1;
    print.restartklipper = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::restartFirmwareProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2152", "property id: restartFirmware, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_restartfirmware = 1;
    print.restartfirmware = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::resetSystemProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2168", "property id: resetSystem, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_resetsystem = 1;
    print.resetsystem = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::exportLogProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    int isExport = value;
    logcImpl(1, "DataManager/CommondProc.cpp:2185", "property id: exportLog, value: %d\n", isExport);
    if (isExport == 1) {
        removeLogs();
        char *fileName = exportLog();
        if (fileName) {
            sendExportLogState(12, 0);
        } else {
            sendExportLogState(13, 0);
        }
        return exportLogInfo(fileName);
    }
    return "";
}

std::string CommondProc::linuxUpgradeProc(json_object *obj, int)
{
    std::string value = get_string(obj);
    logcImpl(1, "DataManager/CommondProc.cpp:2199", "property id: linuxUpgrade, value: %s\n", value.c_str());
    if (value != "") {
        char infos[8][128] = {0};
        UpgradeInfo *entries[8];
        for (int i = 0; i < 8; i++) {
            entries[i] = (UpgradeInfo *)infos[i];
        }
        int count = 0;
        UpgradeInfo *info = entries[count++];
        upgrade_info__init(info);
        info->devicetype = 0;
        info->has_url = 1;
        info->url.data = (uint8_t *)value.c_str();
        info->url.len = value.size() + 1;
        UpgradeInfoList list = UPGRADE_INFO_LIST__INIT;
        list.n_ota = count;
        list.ota = entries;
        WebControlPrint print = WEB_CONTROL_PRINT__INIT;
        print.upgrade = &list;
        MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
        sendToMaster(&frame, size);
    }
    return "";
}

std::string CommondProc::mcuUpgradeProc(json_object *obj, int)
{
    std::string value = get_string(obj);
    logcImpl(1, "DataManager/CommondProc.cpp:2232", "property id: mcuUpgrade, value: %s\n", value.c_str());
    char infos[8][128] = {0};
    UpgradeInfo *entries[8];
    for (int i = 0; i < 8; i++) {
        entries[i] = (UpgradeInfo *)infos[i];
    }
    int count = 0;
    UpgradeInfo *info = entries[count++];
    upgrade_info__init(info);
    info->devicetype = 1;
    info->has_url = 1;
    info->url.data = (uint8_t *)value.c_str();
    info->url.len = value.size() + 1;
    UpgradeInfoList list = UPGRADE_INFO_LIST__INIT;
    list.n_ota = count;
    list.ota = entries;
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.upgrade = &list;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::lightSwProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2263", "property id: lightSw, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_lightsw = 1;
    print.lightsw = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::setPrinterCfgProc(json_object *obj, int)
{
    json_object *value = obj;
    if (value && json_object_is_type(value, json_type_object)) {
        return setPrinterConfig(value);
    }
    return "";
}

std::string CommondProc::rmProbedMatrixProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    if (value) {
        return removeProbedMatrix();
    }
    return "";
}

std::string CommondProc::saveParaProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2296", "property id: savePara, value: %d\n", value);
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_savepara = 1;
    print.savepara = value;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::aiSwProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2311", "property id: aiSw, value: %d\n", value);
    AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    prefer.has_sw = 1;
    prefer.sw = value;
    print.aipre = &prefer;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::aiDetectionProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2328", "property id: aiDetection, value: %d\n", value);
    AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    prefer.has_detection = 1;
    prefer.detection = value;
    print.aipre = &prefer;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::aiPausePrintProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2346", "property id: aiPausePrint, value: %d\n", value);
    AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    prefer.has_pauseprint = 1;
    prefer.pauseprint = value;
    print.aipre = &prefer;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::aiFirstFloorProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2363", "property id: aiFirstFloor, value: %d\n", value);
    AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    prefer.has_firstfloor = 1;
    prefer.firstfloor = value;
    print.aipre = &prefer;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::deleteHistoryProc(json_object *obj, int)
{
    json_object *value = obj;
    if (value && json_object_is_type(value, json_type_array)) {
        json_object *unused = json_object_new_object();
        json_object *file = json_object_from_file(FileManagerGetPrintHistoryRecordPath());
        if (file) {
            json_object *list = json_object_object_get(file, "list");
            for (int i = 0; i < (int)json_object_array_length(value); i++) {
                json_object *item = json_object_array_get_idx(value, i);
                if (json_object_is_type(item, json_type_int)) {
                    int id = json_object_get_int(item);
                    logcImpl(1, "DataManager/CommondProc.cpp:2391", "remove histroy id = %d", id);
                    for (int j = 0; j < (int)json_object_array_length(list); j++) {
                        json_object *record = json_object_array_get_idx(list, j);
                        int recordId = json_object_get_int(json_object_object_get(record, "id"));
                        if (recordId == id) {
                            json_object_array_del_idx(list, j, 1);
                        }
                    }
                }
            }
            json_object_to_file_ext(FileManagerGetPrintHistoryRecordPath(), file, JSON_C_TO_STRING_PRETTY | JSON_C_TO_STRING_NOSLASHESCAPE);
        }
        json_object_put(file);
        json_object_put(unused);
    }
    return "";
}

std::string CommondProc::cleanErrProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2412", "property id: cleanErr, value: %d\n", value);
    if (value) {
        WebControlPrint print = WEB_CONTROL_PRINT__INIT;
        print.has_clearfaultcode = 1;
        MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
        sendToMaster(&frame, size);
    }
    return "";
}

std::string CommondProc::ctrlVideoFilesProc(json_object *obj, int)
{
    json_object *value = obj;
    if (value && json_object_is_type(value, json_type_object)) {
        int ret = -1;
        std::string cmd = get_string(value, "cmd");
        std::string printId = get_string(value, "printId");
        std::string file = get_string(value, "file");
        logcImpl(1, "DataManager/CommondProc.cpp:2434", "iotn ctrlVideoFiles cmd = %s\n", cmd.c_str());
        logcImpl(1, "DataManager/CommondProc.cpp:2435", "iotn ctrlVideoFiles printId = %s\n", printId.c_str());
        logcImpl(1, "DataManager/CommondProc.cpp:2436", "iotn ctrlVideoFiles filestr = %s\n", file.c_str());
        if (cmd.compare("remove") == 0) {
            ret = removeVideo(printId, file);
        } else if (cmd.compare("rename") == 0) {
            std::string name = get_string(value, "targetname");
            ret = renameVideo(printId, file, name);
        }
        logcImpl(1, "DataManager/CommondProc.cpp:2445", "iotn ctrlVideoFiles ret = %d\n", ret);
    }
    return "";
}

std::string CommondProc::excludeObjectsProc(json_object *obj, int)
{
    json_object *value = obj;
    logcImpl(1, "DataManager/CommondProc.cpp:2453", "property id: excludeObjectsProc\n");
    if (value && json_object_is_type(value, json_type_array)) {
        for (int i = 0; i < (int)json_object_array_length(value); i++) {
            json_object *item = json_object_array_get_idx(value, i);
            if (json_object_is_type(item, json_type_string)) {
                WebControlPrint print = WEB_CONTROL_PRINT__INIT;
                MutableTypeData object = MUTABLE_TYPE_DATA__INIT;
                const char *name = json_object_to_json_string(item);
                logcImpl(1, "DataManager/CommondProc.cpp:2464", "property id: excludeObjectsProc, value: %s\n", name);
                object.has_bytes_v = 1;
                object.bytes_v.data = (uint8_t *)name;
                object.bytes_v.len = strlen(name);
                print.excludeobject = &object;
                MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
                sendToMaster(&frame, size);
            }
        }
    }
    return "";
}

std::string CommondProc::setHostnameProc(json_object *obj, int)
{
    std::string value = get_string(obj);
    logcImpl(1, "DataManager/CommondProc.cpp:2483", "property id: hostname, value: %s", value.c_str());
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_sethostname = 1;
    print.sethostname.data = (uint8_t *)value.c_str();
    print.sethostname.len = value.size();
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::setSpeedModeProc(json_object *obj, int)
{
    int value = get_int(obj, -1);
    logcImpl(1, "DataManager/CommondProc.cpp:2499", "property id: setSpeedMode, value: %d", value);
    if (value != -1) {
        WebControlPrint print = WEB_CONTROL_PRINT__INIT;
        print.has_speedmode = 1;
        print.speedmode = value;
        MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
        sendToMaster(&frame, size);
    }
    return "";
}

std::string CommondProc::hostnameProc(json_object *obj, int)
{
    std::string value = get_string(obj);
    logcImpl(1, "DataManager/CommondProc.cpp:2516", "property id: deviceName, value: %s", value.c_str());
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_setdevicename = 1;
    print.setdevicename.data = (uint8_t *)value.c_str();
    print.setdevicename.len = value.size();
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1802, web_control_print, &print);
    sendToMaster(&frame, size);
    return "";
}

std::string CommondProc::ReqPrinterParaProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2532", "property id: ReqPrinterPara, value: %d\n", value);
    PrinterState &state = AttributeProc::GetInstance()->getState();
    switch (value) {
    case 0:
        return ratesToJson(std::to_string(state.printSpeed), std::to_string(state.flow));
    case 1: {
        char text[100] = {0};
        snprintf(text, sizeof(text), "X:%.2f Y:%.2f Z:%.2f", state.position.x / 1000.0, state.position.y / 1000.0, state.position.z / 1000.0);
        std::string position = text;
        logcImpl(1, "DataManager/CommondProc.cpp:2549", "cur local = %s", position.c_str());
        return positionToJson(position);
    }
    }
    return "";
}

std::string CommondProc::reqGcodeFileProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2560", "property id: reqGcodeFile, value: %d\n", value);
    if (value == 1) {
        return getGcodeFiles(FileManagerGetLocalGcodeFileInfoPath());
    }
    return "";
}

std::string CommondProc::reqHistoryProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2571", "property id: reqHistory, value: %d\n", value);
    if (value == 1) {
        return getHistory();
    }
    return "";
}

std::string CommondProc::reqElapseVideoListProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2581", "property id: reqElapseVideoList, value: %d\n", value);
    if (value == 1) {
        return getElapseVideos();
    }
    return "";
}

std::string CommondProc::reqOtaInfoProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2592", "property id: reqOtaInfo, value: %d\n", value);
    if (value == 1) {
        char infos[8][128] = {0};
        UpgradeInfo *entries[8];
        for (int i = 0; i < 8; i++) {
            entries[i] = (UpgradeInfo *)infos[i];
        }
        int count = 0;
        UpgradeInfo *info = entries[count++];
        upgrade_info__init(info);
        info->devicetype = 0;
        UpgradeInfoList list = UPGRADE_INFO_LIST__INIT;
        list.n_ota = count;
        list.ota = entries;
        MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1812, upgrade_info_list, &list);
        sendToMaster(&frame, size);
    }
    return "";
}

std::string CommondProc::reqPrinterCfgProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2619", "property id: reqPrinterCfg, value: %d\n", value);
    if (value == 1) {
        return getPrinterConfig();
    }
    return "";
}

std::string CommondProc::reqProbedMatrixProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2629", "property id: reqProbedMatrix, value: %d\n", value);
    if (value == 1) {
        return getProbedMatrix();
    }
    return "";
}

std::string CommondProc::reqPrintObjectsProc(json_object *obj, int)
{
    int value = get_int(obj, 0);
    logcImpl(1, "DataManager/CommondProc.cpp:2639", "property id: reqPrintObjectsProc, value: %d\n", value);
    if (value == 1) {
        MSG_FRAME_EMPTY(MSG_ORIGIN_WEB_SERVER, 1832);
        sendToMaster(&frame, size);
    }
    return "";
}

int CommondProc::isCmdRunning(int sockId, const std::string &cmd)
{
    if (m_cmds.find(cmd)) {
        return 1;
    }
    CmdInfo info(sockId, cmd, 100);
    m_cmds.add(info);
    return 0;
}

std::string CommondProc::response(const std::string &cmd, int result, const std::string &msg)
{
    json_object *root = json_object_new_object();
    json_object_object_add(root, "cmd", json_object_new_string(cmd.c_str()));
    json_object *answer = json_object_new_object();
    json_object_object_add(root, "result", answer);
    if (result == 1) {
        json_object_object_add(answer, "code", json_object_new_int(0));
    } else {
        json_object_object_add(answer, "code", json_object_new_int(-1));
    }
    if (msg.size()) {
        json_object_object_add(answer, "msg", json_object_new_string(msg.c_str()));
    }
    std::string text = json_object_to_json_string(root);
    json_object_put(root);
    return text;
}

void CommondProc::sendResponse(const std::string &cmd, int result, const std::string &msg)
{
    std::vector<CmdInfo> infos = m_cmds.remove(cmd);
    if (infos.size() == 0) {
        return;
    }
    std::string text = response(cmd, result, msg);
    logcImpl(1, "DataManager/CommondProc.cpp:2677", "response: %s socketnum %d\n", text.c_str(), infos.size());
    for (auto info : infos) {
        WebSocket::GetInstance()->sendTo(info.getSockId(), text);
    }
}

int CommondProc::setRfidResult(const WebControlPrint *result)
{
    if (result->has_result && result->refreshmaterial) {
        logcImpl(1, "DataManager/CommondProc.cpp:2691", "refresh rfid material result");
        sendResponse("refreshBox", result->result, "success");
    }
    return 0;
}

std::string CommondProc::getTokenProc(json_object *, int)
{
    getToken();
    json_object *root = json_object_new_object();
    json_object_object_add(root, "videoToken", json_object_new_string(m_token.c_str()));
    std::string text = json_object_to_json_string(root);
    json_object_put(root);
    return text;
}

std::string CommondProc::getToken()
{
    if (m_token.empty()) {
        PrinterState &state = AttributeProc::GetInstance()->getState();
        logcImpl(1, "DataManager/CommondProc.cpp:2713", "modelInter: %s, sn: %s\n", state.modelStr.c_str(), state.deviceName.c_str());
        m_token = createToken(state.modelStr, state.deviceName, 360000);
    }
    return m_token;
}
