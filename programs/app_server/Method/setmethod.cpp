/* Method/setmethod.cpp of stock 1.1.8.0's app-server, 0x5f7f0-0x6fa04: the orders of the phone app, one function each. Most fill
 * one field of master-server's AppControlPrint. They return 1 when done and -1 when the order is not theirs. GPLv3. */
#include "setmethod.h"

#include <json-c/json.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <iostream>
#include <string>

/* The order of the includes is stock's: the constants and the inline functions of the headers lie in it. */
#include "JsonInter.h"
#include "crealityCloud.h"
#include "CxySelfChecking.h"
#include "Function/multiColor/cloudGcode.h"
#include "multiColor.h"
#include "Information/printIdProc.h"
#include "DiskInfo.h"
#include "FileManager.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "ServerMessage.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "deviceinfo.h"
#include "log.h"
#include "logc.h"
#include "printinfo.h"
#include "systemconfig.h"
#include "upgrade.h"
#include "video.h"

static std::string gcodeName;

static void AddPrintId(AppControlPrint *control)
{
    if (!control) {
        return;
    }
    if (printIdProc::printId.empty()) {
        return;
    }
    control->has_printid = 1;
    control->printid.data = (uint8_t *)printIdProc::printId.c_str();
    control->printid.len = printIdProc::printId.size();
}

static int modelFanPct_proc(int, json_object *json, void *)
{
    int modelFanPct = JsonInter::getint(json, "modelFanPct", -1);
    if (modelFanPct != -1) {
        logcImpl(0, "Method/setmethod.cpp:35", "property id: modelFanPct, value: %d\n", modelFanPct);
        MultiFan fan = MULTI_FAN__INIT;
        fan.has_multi_fan_model = 1;
        fan.multi_fan_model = modelFanPct;
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.fan = &fan;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int caseFanPct_proc(int, json_object *json, void *)
{
    int caseFanPct = JsonInter::getint(json, "caseFanPct", -1);
    if (caseFanPct != -1) {
        logcImpl(0, "Method/setmethod.cpp:55", "property id: caseFanPct, value: %d\n", caseFanPct);
        MultiFan fan = MULTI_FAN__INIT;
        fan.has_multi_fan_case = 1;
        fan.multi_fan_case = caseFanPct;
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.fan = &fan;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int auxiliaryFanPct_proc(int, json_object *json, void *)
{
    int auxiliaryFanPct = JsonInter::getint(json, "auxiliaryFanPct", -1);
    if (auxiliaryFanPct != -1) {
        logcImpl(0, "Method/setmethod.cpp:75", "property id: auxiliaryFanPct, value: %d\n", auxiliaryFanPct);
        MultiFan fan = MULTI_FAN__INIT;
        fan.has_multi_fan_auxiliary = 1;
        fan.multi_fan_auxiliary = auxiliaryFanPct;
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.fan = &fan;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int boxTemp2_proc(int, json_object *json, void *)
{
    int boxTemp2 = JsonInter::getint(json, "boxTemp2", -1);
    if (boxTemp2 != -1) {
        logcImpl(0, "Method/setmethod.cpp:95", "property id: chamberTemp, value: %d\n", boxTemp2);
        Chamber chamber = CHAMBER__INIT;
        chamber.has_chamber = 1;
        chamber.chamber = boxTemp2;
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.chambertargettemp = &chamber;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int nozzleTemp2_proc(int, json_object *json, void *)
{
    int nozzleTemp2 = JsonInter::getint(json, "nozzleTemp2", -1);
    if (nozzleTemp2 != -1) {
        logcImpl(0, "Method/setmethod.cpp:117", "property id: nozzleTemp2, value: %d\n", nozzleTemp2);
        Extruder extruder = EXTRUDER__INIT;
        extruder.has_extruder = 1;
        extruder.extruder = nozzleTemp2;
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.nozzletemp = &extruder;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int bedTemp2_proc(int, json_object *json, void *)
{
    int bedTemp2 = JsonInter::getint(json, "bedTemp2", -1);
    if (bedTemp2 != -1) {
        logcImpl(0, "Method/setmethod.cpp:137", "property id: bedTemp2, value: %d\n", bedTemp2);
        HeaterBed bed = HEATER_BED__INIT;
        if (GetModel() == 1002) {
            bed.has_heater_bed_0 = 1;
            bed.heater_bed_0 = bedTemp2;
        } else {
            bed.has_heater_bed = 1;
            bed.heater_bed = bedTemp2;
        }
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.bedtemp = &bed;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int enableSelfTest_proc(int, json_object *json, void *)
{
    int enableSelfTest = JsonInter::getint(json, "enableSelfTest", -1);
    if (enableSelfTest != -1) {
        logcImpl(0, "Method/setmethod.cpp:163", "property id: enableSelfTest, value: %d\n", enableSelfTest);
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.has_enableselftest = 1;
        control.enableselftest = enableSelfTest;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int OnDownloadProgress(int progress)
{
    logcImpl(1, "Method/setmethod.cpp:178", "Download Progress = %d", progress);
    crealitycloud_updateattr(ATTR_TELEMETRY, "dProgress", &progress);
    DownloadGcode download = DOWNLOAD_GCODE__INIT;
    download.has_progress = 1;
    download.progress = progress;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1007, download_gcode, &download);
    SendToManager(&frame, size);
    return 0;
}

static bool EndsWith(std::string &text, const std::string &end)
{
    if (text.length() < end.length()) {
        return false;
    }
    return std::equal(end.rbegin(), end.rend(), text.rbegin());
}

static int OnDownloadState(int state, std::string path)
{
    logcImpl(1, "Method/setmethod.cpp:201", "Download state = %d", state);
    if (state == CLOUD_DOWNLOAD_DONE) {
        OnDownloadProgress(100);
        std::string name(path);
        if (EndsWith(name, ".gz")) {
            name.erase(name.end() - 3, name.end());
            std::string systemCmd = "gzip -df '" + path + "' > '" + name + "'";
            logcImpl(0, "Method/setmethod.cpp:212", "systemCmd = %s\n", systemCmd.c_str());
            char res[1024] = {0};
            if (!SystemCmdGetOutput(systemCmd.c_str(), res, sizeof(res))) {
                logcImpl(2, "Method/setmethod.cpp:216", "system fail! res = %s\n", res);
            }
        }
        if (gcodeName.size()) {
            cloudGcode::rename(name, gcodeName);
        }
        logcImpl(1, "Method/setmethod.cpp:222", "newGcodeName = %s", name.c_str());
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.has_print = 1;
        control.print.data = (uint8_t *)name.c_str();
        control.print.len = name.length();
        AddPrintId(&control);
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
    }
    DownloadGcode download = DOWNLOAD_GCODE__INIT;
    download.has_state = 1;
    download.state = state;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1007, download_gcode, &download);
    SendToManager(&frame, size);
    return 0;
}

static int print_proc(int id, json_object *json, void *userData)
{
    std::string print = JsonInter::getstring(json, "print");
    std::string printId = JsonInter::getstring(json, "printId");
    std::string folder = GetSdPath();
    if (folder.size() <= 2 || !print.size()) {
        return -1;
    }
    printIdProc::setPrintId(printId, true);
    printIdProc::setFromCloud(1);
    logcImpl(0, "Method/setmethod.cpp:257", "property id: print, value: %s", print.c_str());
    logcImpl(0, "Method/setmethod.cpp:258", "property id: download path: %s\n", folder.c_str());
    gcodeName = JsonInter::getstring(json, "gcodeName");
    int enableCfs = JsonInter::getint(json, "enableCfs", 0);
    SetEnableCfs(enableCfs);
    bool download = true;
    if (enableCfs) {
        json_object *filamentsList = JsonInter::getarray(json, "filamentsList");
        std::string file = GetParsedFile(print);
        logcImpl(0, "Method/setmethod.cpp:268", "local gcode file: %s", file.c_str());
        if (file.size()) {
            set_print_colorList(file, filamentsList);
            AppControlPrint control = APP_CONTROL_PRINT__INIT;
            control.has_print = 1;
            control.print.data = (uint8_t *)file.c_str();
            control.print.len = file.length();
            AddPrintId(&control);
            MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
            SendToManager(&frame, size);
            download = false;
        } else {
            set_print_colorList("", filamentsList);
        }
    }
    if (download) {
        printIdProc::setFromCloud(2);
        cloudDownloadOptions_t options;
        options.url = print;
        options.path = folder;
        options.onState = [](int state, std::string path) { return OnDownloadState(state, path); };
        options.onProgress = [](int progress) { return OnDownloadProgress(progress); };
        if (crealitycloud_download_file(options)) {
            logcImpl(3, "Method/setmethod.cpp:298", "download gcode file fail");
            return -1;
        }
    }
    enableSelfTest_proc(id, json, userData);
    return 1;
}

static int stop_proc(int, json_object *json, void *)
{
    int stop = JsonInter::getint(json, "stop", -1);
    if (stop != -1) {
        logcImpl(0, "Method/setmethod.cpp:311", "property id: stop, value: %d\n", stop);
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.has_stop = 1;
        control.stop = stop;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int pause_proc(int, json_object *json, void *)
{
    int pause = JsonInter::getint(json, "pause", -1);
    if (pause != -1) {
        logcImpl(0, "Method/setmethod.cpp:329", "property id: pause, value: %d\n", pause);
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.has_pause = 1;
        control.pause = pause;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int repoPlrStatus_proc(int, json_object *json, void *)
{
    int repoPlrStatus = JsonInter::getint(json, "repoPlrStatus", -1);
    if (repoPlrStatus != -1) {
        logcImpl(0, "Method/setmethod.cpp:349", "property id: repoPlrStatus, value: %d\n", repoPlrStatus);
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.has_powerloss = 1;
        switch (repoPlrStatus) {
        case 5:
            control.powerloss = 1;
            break;
        case 6:
            control.powerloss = 0;
            break;
        default:
            break;
        }
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int gcodeCmd_proc(int, json_object *json, void *)
{
    std::string gcodeCmd = JsonInter::getstring(json, "gcodeCmd");
    if (gcodeCmd.size()) {
        logcImpl(0, "Method/setmethod.cpp:373", "property id: gcodeCmd, value: %s\n", gcodeCmd.c_str());
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.has_gcodecmd = 1;
        control.gcodecmd.data = (uint8_t *)gcodeCmd.c_str();
        control.gcodecmd.len = gcodeCmd.size();
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int setFeedratePct_proc(int, json_object *json, void *)
{
    int setFeedratePct = JsonInter::getint(json, "setFeedratePct", -1);
    if (setFeedratePct != -1) {
        logcImpl(0, "Method/setmethod.cpp:394", "property id: setFeedratePct, value: %d\n", setFeedratePct);
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        std::string text = "S" + std::to_string(setFeedratePct);
        logcImpl(0, "Method/setmethod.cpp:398", "property id: setFeedratePct, value: %s\n", text.c_str());
        control.has_setfeedratepct = 1;
        control.setfeedratepct.data = (uint8_t *)text.c_str();
        control.setfeedratepct.len = text.size();
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int setFlowratePct_proc(int, json_object *json, void *)
{
    int setFlowratePct = JsonInter::getint(json, "setFlowratePct", -1);
    if (setFlowratePct != -1) {
        logcImpl(0, "Method/setmethod.cpp:417", "property id: setFlowratePct, value: %d\n", setFlowratePct);
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        std::string text = "S" + std::to_string(setFlowratePct);
        control.has_setflowratepct = 1;
        control.setflowratepct.data = (uint8_t *)text.c_str();
        control.setflowratepct.len = text.size();
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int setPosition_proc(int, json_object *json, void *)
{
    std::string setPosition = JsonInter::getstring(json, "setPosition");
    if (setPosition.size()) {
        logcImpl(0, "Method/setmethod.cpp:439", "property id: setPosition, value: %s\n", setPosition.c_str());
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.has_setposition = 1;
        control.setposition.data = (uint8_t *)setPosition.c_str();
        control.setposition.len = setPosition.size();
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int autohome_proc(int, json_object *json, void *)
{
    int autohome = JsonInter::getint(json, "autohome", -1);
    if (autohome != -1) {
        logcImpl(0, "Method/setmethod.cpp:460", "property id: autohome, value: %d\n", autohome);
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.has_autohome = 1;
        control.autohome = autohome;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int opGcodeFile_proc(int, json_object *json, void *)
{
    std::string opGcodeFile = JsonInter::getstring(json, "opGcodeFile");
    if (opGcodeFile.size()) {
        printIdProc::setFromCloud(1);
        logcImpl(0, "Method/setmethod.cpp:481", "property id: opGcodeFile, value: %s\n", opGcodeFile.c_str());
        int enableCfs = JsonInter::getint(json, "enableCfs", 0);
        SetEnableCfs(enableCfs);
        if (enableCfs == 1) {
            set_print_colorList(opGcodeFile, JsonInter::getarray(json, "filamentsList"));
        }
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.has_print = 1;
        control.print.data = (uint8_t *)opGcodeFile.c_str();
        control.print.len = opGcodeFile.size();
        if (JsonInter::getstring(json, "printId").size()) {
            AddPrintId(&control);
        }
        SetPrintLocalFile(true);
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int exportLog_proc(int, json_object *json, void *)
{
    int exportLog = JsonInter::getint(json, "exportLog", -1);
    if (exportLog == 1 && !Log_Upload_App()) {
        return 1;
    }
    return -1;
}

static int upgrade_proc(int, json_object *json, void *)
{
    if (GetDeviceState()) {
        return -1;
    }
    std::string upgrade = JsonInter::getstring(json, "upgrade");
    std::string version = JsonInter::getstring(json, "version");
    int force = JsonInter::getint(json, "force", -1);
    logcImpl(0, "Method/setmethod.cpp:519", "property id: upgrade, value: %s, version: %s, force: %d\n", upgrade.c_str(), version.c_str(),
             force);
    bool start = false;
    if (upgrade.size()) {
        start = true;
    }
    if (version.size() && !CheckVersion(version)) {
        return -1;
    }
    AppUpgradeCmd(upgrade, start, version, force);
    return 1;
}

static int livestream_proc(int, json_object *json, void *)
{
    int livestream = JsonInter::getint(json, "livestream", -1);
    if (livestream != -1) {
        logcImpl(0, "Method/setmethod.cpp:532", "property id: livestream, value: %d\n", livestream);
        json_object *order = json_object_new_object();
        json_object_object_add(order, "method", json_object_new_string("set"));
        json_object_object_add(order, "params", json_object_get(json));
        std::string text = json_object_to_json_string(order);
        json_object_put(order);
        if (access(FileManagerGetTmpUvcFifoPath(), F_OK) != 0) {
            int failed = mkfifo(FileManagerGetTmpUvcFifoPath(), 0775);
            if (failed < 0) {
                logcImpl(3, "Method/setmethod.cpp:543", "Create /tmp/uvc_fifo failed!\n");
                return -1;
            }
        }
        char systemCmd[512] = {0};
        snprintf(systemCmd, sizeof(systemCmd), "echo 'webRtc=%s' > %s &", text.c_str(), FileManagerGetTmpUvcFifoPath());
        system(systemCmd);
        return 1;
    }
    return -1;
}

static int videoElapse_proc(int, json_object *json, void *)
{
    int videoElapse = JsonInter::getint(json, "videoElapse", -1);
    if (videoElapse != -1) {
        logcImpl(0, "Method/setmethod.cpp:560", "property id: videoElapse, value: %d\n", videoElapse);
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.has_videoelapse = 1;
        control.videoelapse = videoElapse;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int nozzleMoveSnapshot_proc(int, json_object *json, void *)
{
    int nozzleMoveSnapshot = JsonInter::getint(json, "nozzleMoveSnapshot", -1);
    if (nozzleMoveSnapshot != -1) {
        logcImpl(0, "Method/setmethod.cpp:580", "property id: nozzleMoveSnapshot, value: %d\n", nozzleMoveSnapshot);
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.has_nozzlemovesnapshot = 1;
        control.nozzlemovesnapshot = nozzleMoveSnapshot;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int enableAITest_proc(int, json_object *json, void *)
{
    int enableAITest = JsonInter::getint(json, "enableAITest", -1);
    if (enableAITest != -1) {
        logcImpl(0, "Method/setmethod.cpp:600", "property id: enableAITest, value: %d\n", enableAITest);
        AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        prefer.has_sw = 1;
        prefer.sw = enableAITest;
        control.aipre = &prefer;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int firstFaultReminder_proc(int, json_object *json, void *)
{
    int firstFaultReminder = JsonInter::getint(json, "firstFaultReminder", -1);
    if (firstFaultReminder != -1) {
        logcImpl(0, "Method/setmethod.cpp:622", "property id: firstFaultReminder, value: %d\n", firstFaultReminder);
        AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        prefer.has_firstfloor = 1;
        prefer.firstfloor = firstFaultReminder;
        control.aipre = &prefer;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int enableFaultStop_proc(int, json_object *json, void *)
{
    int enableFaultStop = JsonInter::getint(json, "enableFaultStop", -1);
    if (enableFaultStop != -1) {
        logcImpl(0, "Method/setmethod.cpp:644", "property id: enableFaultStop, value: %d\n", enableFaultStop);
        AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        prefer.has_pauseprint = 1;
        prefer.pauseprint = enableFaultStop;
        control.aipre = &prefer;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
    }
    return 1;
}

static int led_proc(int, json_object *json, void *)
{
    int led = JsonInter::getint(json, "led", -1);
    if (led != -1) {
        logcImpl(0, "Method/setmethod.cpp:665", "property id: led, value: %d\n", led);
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.has_lightsw = 1;
        control.lightsw = led;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int selfChecking_proc(int, json_object *json, void *)
{
    int value = JsonInter::getint(json, "chatteringOpt", 0);
    if (value) {
        SelfChecking::GetInstance()->setChecking(CHECKING_RESONANCE);
    }
    value = JsonInter::getint(json, "autoLeveling", 0);
    if (value) {
        SelfChecking::GetInstance()->setChecking(CHECKING_LEVEL);
    }
    return 1;
}

static bool IsPrinting(const std::string &path)
{
    std::string printFile = printIdProc::getPrintFile();
    if (!printFile.size()) {
        return false;
    }
    if (printFile == path) {
        return true;
    }
    if (path.substr(path.size() - 4) == ".3mf") {
        int slash = path.find_last_of("/");
        if (slash != -1) {
            std::string name = path.substr(slash + 1, path.size() - slash - 1);
            if (printFile.find(name) != std::string::npos) {
                return true;
            }
        }
    }
    return false;
}

static int reNameGcode_proc(int, json_object *json, void *)
{
    json_object *reNameGcode = JsonInter::getobject(json, "reNameGcode");
    std::string filePath = JsonInter::getstring(reNameGcode, "filePath");
    int type = JsonInter::getint(reNameGcode, "type", -1);
    std::string reName = JsonInter::getstring(reNameGcode, "reName");
    if (filePath.size() && type != -1 && reName.size()) {
        const char *sourceFilePath = filePath.c_str();
        const char *newFileName = reName.c_str();
        int pathType = type;
        logcImpl(1, "Method/setmethod.cpp:722", "sourceFilePath = %s", sourceFilePath);
        logcImpl(1, "Method/setmethod.cpp:723", "newFileName = %s", newFileName);
        logcImpl(1, "Method/setmethod.cpp:724", "pathType = %d", pathType);
        char *sdPath = GetSdPath();
        char *udiskPath = GetUdiskPath();
        if ((pathType == 1 && strncmp(sourceFilePath, sdPath, strlen(sdPath)) != 0) ||
            (pathType == 2 && strncmp(sourceFilePath, udiskPath, strlen(udiskPath)) != 0) || strchr(newFileName, '/') != NULL) {
            logcImpl(2, "Method/setmethod.cpp:732", "reNameGcode fail\n");
            return -1;
        }
        char target[512] = {0};
        if (type == 1) {
            if (IsPrinting(filePath)) {
                return -1;
            }
            snprintf(target, sizeof(target), "%s/%s", sdPath, newFileName);
        } else if (type == 2) {
            snprintf(target, sizeof(target), "%s/%s", udiskPath, newFileName);
        }
        logcImpl(1, "Method/setmethod.cpp:744", "taget path = %s\n", target);
        rename(sourceFilePath, target);
        system("sync");
        return 1;
    }
    return -1;
}

static int ctrlVideoFiles_proc(int, json_object *json, void *)
{
    int result = -1;
    json_object *ctrlVideoFiles = JsonInter::getobject(json, "ctrlVideoFiles");
    std::string cmdText = JsonInter::getstring(ctrlVideoFiles, "cmd");
    std::string printIdText = JsonInter::getstring(ctrlVideoFiles, "printId");
    std::string file = JsonInter::getstring(ctrlVideoFiles, "file");
    if (cmdText.size() && file.size()) {
        const char *cmd = cmdText.c_str();
        const char *printId = printIdText.c_str();
        const char *filestr = file.c_str();
        logcImpl(1, "Method/setmethod.cpp:766", "iot ctrlVideoFiles cmd = %s\n", cmd);
        logcImpl(1, "Method/setmethod.cpp:767", "iot ctrlVideoFiles printId = %s\n", printId);
        logcImpl(1, "Method/setmethod.cpp:768", "iot ctrlVideoFiles filestr = %s\n", filestr);
        if (strcmp(cmd, "remove") == 0) {
            result = ProcVideoRemove(printId, filestr);
        } else if (strcmp(cmd, "rename") == 0) {
            std::string targetname = JsonInter::getstring(ctrlVideoFiles, "targetname");
            if (targetname.size()) {
                result = ProcVideoRename(printId, filestr, targetname.c_str());
            }
        } else if (strcmp(cmd, "upload") == 0) {
            std::string token = JsonInter::getstring(ctrlVideoFiles, "token");
            if (token.size()) {
                result = ProcVideoUpload(printId, filestr, token.c_str());
            }
        }
        if (result == 0) {
            result = 1;
        }
    }
    return result;
}

static int deleteLocalFiles_proc(int, json_object *json, void *)
{
    int result = -1;
    json_object *files = json_object_object_get(json, "deleteLocalFiles");
    if (files != NULL && json_object_is_type(files, json_type_array)) {
        int inUse = 0;
        for (int i = 0; i < (int)json_object_array_length(files); i++) {
            json_object *file = json_object_array_get_idx(files, i);
            if (json_object_is_type(file, json_type_string)) {
                const char *path = json_object_get_string(file);
                logcImpl(1, "Method/setmethod.cpp:805", "iot remove %s", path);
                char *sdPath = GetSdPath();
                char *udiskPath = GetUdiskPath();
                if (strncmp(path, sdPath, strlen(sdPath)) == 0 || strncmp(path, udiskPath, strlen(udiskPath)) == 0) {
                    if (IsPrinting(path)) {
                        inUse = 1;
                    } else {
                        remove(path);
                        system("sync");
                    }
                } else {
                    logcImpl(2, "Method/setmethod.cpp:820", "illegal file name\n");
                }
            }
        }
        if (!inUse) {
            result = 1;
        }
    }
    return result;
}

static int cleanSpace_proc(int id, json_object *json, void *)
{
    int result = -1;
    int cleanSpace = JsonInter::getint(json, "cleanSpace", -1);
    if (cleanSpace == 1) {
        logcImpl(1, "Method/setmethod.cpp:833", "iot clean log ....");
        char systemCmd[256] = {0};
        char megabytes[128] = {0};
        snprintf(systemCmd, sizeof(systemCmd), "rm -rf %s/* && sync", FileManagerGetLogPath());
        char res[1024] = {0};
        if (!SystemCmdGetOutput(systemCmd, res, sizeof(res))) {
            logcImpl(2, "Method/setmethod.cpp:840", "system fail! res = %s\n", res);
            logcImpl(2, "Method/setmethod.cpp:841", "clean space fail\n");
        } else {
            double left = (unsigned long long)DiskInfoGetFolderSize(FileManagerGetLogPath()) / 1048576.0;
            json_object *answer = json_object_new_object();
            snprintf(megabytes, sizeof(megabytes), "%0.2f", left);
            json_object_object_add(answer, "log", json_object_new_double_s(left, megabytes));
            json_object_object_add(answer, "code", json_object_new_int(0));
            json_object_object_add(answer, "msg", json_object_new_string("success"));
            std::string text = json_object_to_json_string(answer);
            crealitycloud_responsecmd(id, text);
            json_object_put(answer);
            result = 0;
        }
    } else if (cleanSpace == 2) {
        logcImpl(1, "Method/setmethod.cpp:855", "iot clean other ....");
        char systemCmd[256] = {0};
        char megabytes[128] = {0};
        snprintf(systemCmd, sizeof(systemCmd), "rm -rf %s/* && sync", FileManagerGetHistoryPath());
        char res[1024] = {0};
        if (!SystemCmdGetOutput(systemCmd, res, sizeof(res))) {
            logcImpl(2, "Method/setmethod.cpp:863", "system fail! res = %s\n", res);
            logcImpl(2, "Method/setmethod.cpp:864", "clean space fail\n");
            result = -1;
        } else {
            double left = (unsigned long long)DiskInfoGetFolderSize(FileManagerGetHistoryPath()) / 1048576.0;
            json_object *answer = json_object_new_object();
            snprintf(megabytes, sizeof(megabytes), "%0.2f", left);
            json_object_object_add(answer, "other", json_object_new_double_s(left, megabytes));
            json_object_object_add(answer, "code", json_object_new_int(0));
            json_object_object_add(answer, "msg", json_object_new_string("success"));
            std::string text = json_object_to_json_string(answer);
            crealitycloud_responsecmd(id, text);
            json_object_put(answer);
            result = 0;
        }
    }
    return result;
}

/* Nothing calls it: set_feed of multiColor.cpp has taken its place. */
int feed_proc(int, json_object *json, void *)
{
    int feed = JsonInter::getint(json, "feed", -1);
    int feedStateTemp2 = JsonInter::getint(json, "feedStateTemp2", -1);
    if (feed != -1 && feedStateTemp2 != -1) {
        logcImpl(0, "Method/setmethod.cpp:888", "property id: feed, value: %d\n", feed);
        logcImpl(0, "Method/setmethod.cpp:889", "property id: feedStateTemp2, value: %d\n", feedStateTemp2);
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        LoadQuitMaterial material = LOAD_QUIT_MATERIAL__INIT;
        material.has_targettemp = 1;
        material.targettemp = feedStateTemp2;
        crealitycloud_updateattr(ATTR_STATE, "feedStateTemp2", &feedStateTemp2);
        if (feed == 1) {
            control.loadmaterial = &material;
        } else if (feed == 0) {
            control.quitmaterial = &material;
        }
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int speedMode_proc(int, json_object *json, void *)
{
    int speedMode = JsonInter::getint(json, "speedMode", -1);
    if (speedMode != -1) {
        logcImpl(0, "Method/setmethod.cpp:916", "property id: speedMode, value: %d\n", speedMode);
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.has_speedmode = 1;
        control.speedmode = speedMode;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int hostname_proc(int, json_object *json, void *)
{
    std::string hostname = JsonInter::getstring(json, "hostname");
    if (hostname.size()) {
        logcImpl(0, "Method/setmethod.cpp:936", "property id: hostname, value: %s\n", hostname.c_str());
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        control.has_setdevicename = 1;
        control.setdevicename.data = (uint8_t *)hostname.c_str();
        control.setdevicename.len = hostname.size();
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int printId_proc(int id, json_object *json, void *userData)
{
    std::string printId = JsonInter::getstring(json, "printId");
    if (printId.size()) {
        logcImpl(1, "Method/setmethod.cpp:956", "property id: printId, value: %s\n", printId.c_str());
        printIdProc::setPrintId(printId, true);
        if (JsonInter::getstring(json, "opGcodeFile").size()) {
            return opGcodeFile_proc(id, json, userData);
        }
        if (JsonInter::getstring(json, "print").size()) {
            return print_proc(id, json, userData);
        }
        return 1;
    }
    return -1;
}

static int enableCfs_proc(int id, json_object *json, void *userData) { return printId_proc(id, json, userData); }

static int cleanErr_proc(int, json_object *, void *)
{
    AppControlPrint control = APP_CONTROL_PRINT__INIT;
    control.has_clearfaultcode = 1;
    int error = GetError();
    if (error > 2830 && error <= 2850) {
        control.has_clearmaterialbox = 1;
    }
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
    SendToManager(&frame, size);
    return 1;
}

static int aiAndSelfTest_proc(int id, json_object *json, void *userData)
{
    enableFaultStop_proc(id, json, userData);
    enableAITest_proc(id, json, userData);
    firstFaultReminder_proc(id, json, userData);
    enableSelfTest_proc(id, json, userData);
    return 1;
}

static int cfsConfig_proc(int id, json_object *json, void *userData)
{
    set_autoRefill(id, json, userData);
    set_cAutoFeed(id, json, userData);
    set_cSelfTest(id, json, userData);
    return 1;
}

static int speedAndGcode_proc(int id, json_object *json, void *userData)
{
    speedMode_proc(id, json, userData);
    setFeedratePct_proc(id, json, userData);
    gcodeCmd_proc(id, json, userData);
    return 1;
}

static int updateUserInfo_proc(int, json_object *, void *)
{
    GeneralRes res = GENERAL_RES__INIT;
    std::string nickName;
    std::string oldId;
    std::string userId;
    std::string avatar;
    std::string avatarFile;
    crealitycloud_get_userinfo(nickName, oldId, avatar, avatarFile);
    if (!crealitycloud_download_userinfo()) {
        res.result = 1;
        crealitycloud_get_userinfo(nickName, userId, avatar, avatarFile);
        logcImpl(1, "Method/setmethod.cpp:1021", "oldid :%s ,Get user %s success!", oldId.c_str(), userId.c_str());
        if (oldId != userId) {
            UserGetMaterialList(NULL);
        }
    } else {
        res.result = 0;
    }
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1136, general_res, &res);
    SendToManager(&frame, size);
    return 1;
}

static int errorHandling_proc(int, json_object *json, void *)
{
    int errorHandling = JsonInter::getint(json, "errorHandling", 0);
    AppControlPrint control = APP_CONTROL_PRINT__INIT;
    control.has_clearfaultcode = 1;
    switch (errorHandling) {
    case 0:
        control.has_retrymaterialbox = 1;
        break;
    case 1:
        control.has_clearmaterialbox = 1;
        break;
    case 2:
        control.has_retrymotor = 1;
        break;
    }
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
    SendToManager(&frame, size);
    return 1;
}

static int excludeObjects_proc(int, json_object *json, void *)
{
    json_object *excludeObjects = JsonInter::getarray(json, "excludeObjects");
    if (!excludeObjects) {
        return -1;
    }
    for (int i = 0; i < (int)json_object_array_length(excludeObjects); i++) {
        json_object *object = json_object_array_get_idx(excludeObjects, i);
        if (json_object_is_type(object, json_type_string)) {
            AppControlPrint control = APP_CONTROL_PRINT__INIT;
            MutableTypeData data = MUTABLE_TYPE_DATA__INIT;
            const char *text = json_object_to_json_string(object);
            logcImpl(1, "Method/setmethod.cpp:1073", "property id: excludeObjects_proc, value: %s\n", text);
            data.has_bytes_v = 1;
            data.bytes_v.data = (uint8_t *)text;
            data.bytes_v.len = strlen(text);
            control.excludeobject = &data;
            MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
            SendToManager(&frame, size);
        }
    }
    return 1;
}

static int logoutUserId_proc(int, json_object *json, void *)
{
    std::string logoutUserId = JsonInter::getstring(json, "logoutUserId");
    logcImpl(1, "Method/setmethod.cpp:1091", "property id: logoutUserId, value: %s", logoutUserId.c_str());
    MSG_FRAME_EMPTY(MSG_ORIGIN_APP_SERVER, 1153);
    SendToManager(&frame, size);
    return 1;
}

static int webrtc_proc(int, json_object *json, void *)
{
    json_object *webrtc = JsonInter::getobject(json, "webrtc");
    if (!webrtc) {
        return -1;
    }
    const char *text = json_object_to_json_string(webrtc);
    int len = strlen(text) + 1;
    MsgFrame frame;
    MSG_FRAME_FILL(frame, 0, 0, text, len);
    size_t size = len + offsetof(MsgFrame, data);
    SendToWebrtc(&frame, size);
    return 1;
}

static int darkUpgrade_proc(int, json_object *json, void *)
{
    int darkUpgrade = JsonInter::getint(json, "darkUpgrade", -1);
    if (darkUpgrade == -1) {
        return -1;
    }
    AppControlPrint control = APP_CONTROL_PRINT__INIT;
    control.has_darkupgradesw = 1;
    control.darkupgradesw = darkUpgrade;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
    SendToManager(&frame, size);
    return 1;
}

static int dryBox_proc(int, json_object *json, void *)
{
    json_object *order = JsonInter::getobject(json, "dryBox");
    if (!order) {
        return -1;
    }
    int addr = JsonInter::getint(order, "addr", -1);
    if (addr == -1) {
        return -1;
    }
    int num = JsonInter::getint(order, "num", -1);
    if (num == -1) {
        return -1;
    }
    int dryMode = JsonInter::getint(order, "dryMode", -1);
    if (dryMode == -1) {
        return -1;
    }
    int targetTemp = JsonInter::getint(order, "targetTemp", -1);
    if (targetTemp == -1) {
        return -1;
    }
    int totalTime = JsonInter::getint(order, "totalTime", -1);
    if (totalTime == -1) {
        return -1;
    }
    json_object *materialType = JsonInter::getarray(order, "materialType");
    DryBox dryBox = DRY_BOX__INIT;
    dryBox.boxid = addr;
    dryBox.has_storeid = 1;
    dryBox.storeid = num;
    dryBox.mode = dryMode;
    dryBox.has_temp = 1;
    dryBox.temp = targetTemp;
    dryBox.has_time = 1;
    dryBox.time = totalTime;
    std::string types;
    if (materialType) {
        int count = json_object_array_length(materialType);
        if (count > 0) {
            for (int i = 0; i < count; i++) {
                json_object *type = json_object_array_get_idx(materialType, i);
                types += JsonInter::tostring(type);
                if (i < count - 1) {
                    types += ",";
                }
            }
            dryBox.has_materialtype = 1;
            dryBox.materialtype.data = (uint8_t *)types.c_str();
            dryBox.materialtype.len = types.size();
        }
    }
    AppControlPrint control = APP_CONTROL_PRINT__INIT;
    control.dryboxproc = &dryBox;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
    SendToManager(&frame, size);
    return 1;
}

static int autoDry_proc(int, json_object *json, void *)
{
    json_object *autoDry = JsonInter::getobject(json, "autoDry");
    if (!autoDry) {
        return -1;
    }
    int addr = JsonInter::getint(autoDry, "addr", -1);
    if (addr == -1) {
        return -1;
    }
    int num = JsonInter::getint(autoDry, "keepDryBinChoice", -1);
    if (num == -1) {
        return -1;
    }
    int enable = JsonInter::getint(autoDry, "enable", -1);
    if (enable == -1) {
        return -1;
    }
    DryBox dryBox = DRY_BOX__INIT;
    dryBox.boxid = addr;
    dryBox.has_storeid = 1;
    dryBox.storeid = num;
    dryBox.mode = 5;
    dryBox.has_autosw = 1;
    dryBox.autosw = enable;
    AppControlPrint control = APP_CONTROL_PRINT__INIT;
    control.dryboxproc = &dryBox;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
    SendToManager(&frame, size);
    return 1;
}

static int autoHum_proc(int, json_object *json, void *)
{
    json_object *autoHum = JsonInter::getobject(json, "autoHum");
    if (!autoHum) {
        return -1;
    }
    int addr = JsonInter::getint(autoHum, "addr", -1);
    if (addr == -1) {
        return -1;
    }
    int num = JsonInter::getint(autoHum, "keepHumidityBinChoice", -1);
    if (num == -1) {
        return -1;
    }
    int enable = JsonInter::getint(autoHum, "enable", -1);
    if (enable == -1) {
        return -1;
    }
    DryBox dryBox = DRY_BOX__INIT;
    dryBox.boxid = addr;
    dryBox.has_storeid = 1;
    dryBox.storeid = num;
    dryBox.mode = 6;
    dryBox.has_autodehumidifysw = 1;
    dryBox.autodehumidifysw = enable;
    AppControlPrint control = APP_CONTROL_PRINT__INIT;
    control.dryboxproc = &dryBox;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
    SendToManager(&frame, size);
    return 1;
}

static int dryPause_proc(int, json_object *json, void *)
{
    json_object *dryPause = JsonInter::getobject(json, "dryPause");
    if (!dryPause) {
        return -1;
    }
    int addr = JsonInter::getint(dryPause, "addr", -1);
    if (addr == -1) {
        return -1;
    }
    int num = JsonInter::getint(dryPause, "num", -1);
    if (num == -1) {
        return -1;
    }
    int dryPauseContinue = JsonInter::getint(dryPause, "dryPauseContinue", -1);
    if (dryPauseContinue == -1) {
        return -1;
    }
    DryBox dryBox = DRY_BOX__INIT;
    dryBox.boxid = addr;
    dryBox.has_storeid = 1;
    dryBox.storeid = num;
    dryBox.mode = (!dryPauseContinue ? 7 : 8);
    AppControlPrint control = APP_CONTROL_PRINT__INIT;
    control.dryboxproc = &dryBox;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
    SendToManager(&frame, size);
    return 1;
}

void SetMethod_Init()
{
    crealitycloud_registorcmd(CMD_SET, "printId", printId_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "hostname", hostname_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "speedMode", speedAndGcode_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "feedStateTemp2", set_feed, NULL);
    crealitycloud_registorcmd(CMD_SET, "feed", set_feed, NULL);
    crealitycloud_registorcmd(CMD_SET, "cleanSpace", cleanSpace_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "deleteLocalFiles", deleteLocalFiles_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "ctrlVideoFiles", ctrlVideoFiles_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "reNameGcode", reNameGcode_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "chatteringOpt", selfChecking_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "autoLeveling", selfChecking_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "led", led_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "firstFaultReminder", aiAndSelfTest_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "enableFaultStop", aiAndSelfTest_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "enableAITest", aiAndSelfTest_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "nozzleMoveSnapshot", nozzleMoveSnapshot_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "videoElapse", videoElapse_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "livestream", livestream_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "upgrade", upgrade_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "version", upgrade_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "force", upgrade_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "exportLog", exportLog_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "opGcodeFile", opGcodeFile_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "autohome", autohome_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "setPosition", setPosition_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "setFlowratePct", setFlowratePct_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "setFeedratePct", speedAndGcode_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "gcodeCmd", speedAndGcode_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "repoPlrStatus", repoPlrStatus_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "pause", pause_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "stop", stop_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "enableSelfTest", aiAndSelfTest_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "print", print_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "bedTemp2", bedTemp2_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "boxTemp2", boxTemp2_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "nozzleTemp2", nozzleTemp2_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "auxiliaryFanPct", auxiliaryFanPct_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "caseFanPct", caseFanPct_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "modelFanPct", modelFanPct_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "updateUserInfo", updateUserInfo_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "autoRefill", cfsConfig_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "cAutoFeed", cfsConfig_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "cSelfTest", cfsConfig_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "setPrinterPowerOff", [](int, json_object *, void *) { return 1; }, NULL);
    crealitycloud_registorcmd(CMD_SET, "times_left_toprint", [](int, json_object *, void *) { return 1; }, NULL);
    crealitycloud_registorcmd(CMD_SET, "ReqPrinterPara", [](int, json_object *, void *) { return 1; }, NULL);
    crealitycloud_registorcmd(CMD_SET, "formatTf", [](int, json_object *, void *) { return 1; }, NULL);
    crealitycloud_registorcmd(
        CMD_SET, "token",
        [](int id, json_object *json, void *userData) {
            int livestream = JsonInter::getint(json, "livestream", -1);
            if (livestream != -1) {
                return livestream_proc(id, json, userData);
            }
            return exportLog_proc(id, json, userData);
        },
        NULL);
    crealitycloud_registorcmd(CMD_SET, "pullclient", [](int id, json_object *json, void *userData) { return livestream_proc(id, json, userData); }, NULL);
    crealitycloud_registorcmd(CMD_SET, "errorHandling", errorHandling_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "cleanErr", [](int id, json_object *json, void *userData) { return cleanErr_proc(id, json, userData); }, NULL);
    crealitycloud_registorcmd(CMD_SET, "excludeObjects", excludeObjects_proc, NULL);
    crealitycloud_registorattr(ATTR_STATE, "feedStateTemp2", 0, 3);
    crealitycloud_registorcmd(CMD_SET, "logoutUserId", logoutUserId_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "sendFile", set_sendFile, NULL);
    crealitycloud_registorcmd(CMD_SET, "cAutoUpdateFilament", set_cAutoUpdateFilament, NULL);
    crealitycloud_registorcmd(CMD_SET, "parseGCode", set_parseGCode, NULL);
    crealitycloud_registorcmd(CMD_SET, "parseLocalGCodeFile", set_parseLocalGCodeFile, NULL);
    crealitycloud_registorcmd(CMD_SET, "cancelParseGCode", set_cancelParseGCode, NULL);
    crealitycloud_registorcmd(CMD_SET, "cId", set_cId, NULL);
    crealitycloud_registorcmd(CMD_SET, "cPressureAdvance", set_cId, NULL);
    crealitycloud_registorcmd(CMD_SET, "filamentType", set_cId, NULL);
    crealitycloud_registorcmd(CMD_SET, "cRFIDRefresh", set_cRFIDRefresh, NULL);
    crealitycloud_registorcmd(CMD_SET, "enableCfs", enableCfs_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "webrtc", webrtc_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "darkUpgrade", darkUpgrade_proc, NULL);
    crealitycloud_registorcmd(
        CMD_SET, "upgradeStatus",
        [](int, json_object *json, void *) {
            int upgradeStatus = JsonInter::getint(json, "upgradeStatus", -1);
            crealitycloud_updateattr(ATTR_STATE, "upgradeStatus", &upgradeStatus);
            return 1;
        },
        NULL);
    crealitycloud_registorcmd(CMD_SET, "dryBox", dryBox_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "autoDry", autoDry_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "autoHum", autoHum_proc, NULL);
    crealitycloud_registorcmd(CMD_SET, "dryPause", dryPause_proc, NULL);
}
