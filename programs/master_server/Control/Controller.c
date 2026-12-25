/* The command hub: takes what the screen, the app and the LAN page ask for, starts, pauses, resumes and stops prints,
 * resets the system, and holds the shared memories and the queue of klippy's awaited answers. master-server 1.1.8.0's
 * Control/Controller.c (0xe5bf8-0xeea80), 1:1 reference in stock's function order. GPLv3. */
#define _GNU_SOURCE
#include "Controller.h"

#include <errno.h>
#include <json-c/json.h>
#include <libgen.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/time.h>
#include <unistd.h>

#include "AiMode.h"
#include "AppFuncModule.h"
#include "AppModeAutoPrint.h"
#include "AppModeSdPrint.h"
#include "AppPrint.h"
#include "ControllerFsm.h"
#include "CopyFile.h"
#include "DataTracking.h"
#include "DataTrackingPrintControl.h"
#include "DataTrackingPrintLifecycle.h"
#include "DataTrackingSelfTest.h"
#include "FaultCodeFilterManager.h"
#include "FileManager.h"
#include "GcodEmetadata.h"
#include "GcodeCmdResAnl.h"
#include "GcodeManager.h"
#include "MasterServer.pb-c.h"
#include "MaterialDetect.h"
#include "MsgSend.h"
#include "PrintControl.h"
#include "PrintfManager.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "logc.h"
#include "multiColor.h"

enum {
    CONTROLLER_QUEUE = 0x010540f0,
    CONTROLLER_SYNC_QUEUE = 0x0114d06a,
    CONTROLLER_QUEUE_FLAGS = 0x3b6,
    CONTROLLER_SYNC_MTYPE = 5003,
    CONTROLLER_SHM_SIZE = 0x100000,
    MODEL_FOUR_BED_HEATERS = 1002
};

/* PrintInfo.startWay. */
enum {
    START_SCREEN = 1,
    START_SCREEN_POWER_LOSS = 2,
    START_APP = 3,
    START_APP_POWER_LOSS = 4,
    START_WEB = 5,
    START_WEB_POWER_LOSS = 6,
    START_FLUIDD = 7
};

enum { PREPARE_STAGE_DONE = 100, FLUIDD_JUST_STARTED_S = 10 };

static int controllerQueue = -1;
static int controllerSyncQueue = -1;
static ManagerHandle controllerHandle;
static int controllerPhase;
static int systemResetBits;
static bool appResetDone;
static SystemCmdShm printObjectShm;
static SystemCmdShm materialBoxShm;
static SystemCmdShm devMaintainShm;

void ControllerSetPhase(int phase)
{
    int last = controllerPhase;

    controllerPhase = phase;
    if (phase == CONTROLLER_PHASE_PREPARING &&
        (last == CONTROLLER_PHASE_NONE || last == CONTROLLER_PHASE_WAITING || last == CONTROLLER_PHASE_GO_ON))
        DataTrackingPrintLifecyclePreparationStarted();
    if (last == CONTROLLER_PHASE_NONE && phase == CONTROLLER_PHASE_PREPARING) {
        DataTrackingSendKey714(0, 0, 1);
        DataTrackingSelfTestBegin("manual");
    } else if (last == CONTROLLER_PHASE_PREPARING && phase == CONTROLLER_PHASE_PRINTING) {
        DataTrackingSendKey714(0, 1, 1);
        DataTrackingSendKey714(2, 2, 1);
        DataTrackingSelfTestEnd(0);
        DataTrackingPrintLifecyclePreparationCompleted(0, NULL);
    } else if (last != CONTROLLER_PHASE_WAITING && phase == CONTROLLER_PHASE_WAITING) {
        DataTrackingSelfTestMarkFailed();
    } else if (last == CONTROLLER_PHASE_PREPARING && phase == CONTROLLER_PHASE_NONE) {
        DataTrackingSelfTestEnd(2);
        DataTrackingSelfTestReset();
        DataTrackingPrintLifecyclePreparationCompleted(2, NULL);
    } else if (phase == CONTROLLER_PHASE_NONE) {
        DataTrackingSelfTestReset();
    }
}

int ControllerGetPhase(void)
{
    return controllerPhase;
}

static CmdSyncRecv_t ControllerCmdSyncRecv(void)
{
    CmdSyncRecv_t msg = {0};

    if (ControllerSyncRecv(&msg, CONTROLLER_SYNC_MTYPE, IPC_NOWAIT) <= 0)
        __builtin_memset(&msg, 0, sizeof(msg));
    if (msg.mtype != 0)
        logcImpl(1, "Control/Controller.c:133", "CmdSyncRecv_t; mtype = %d, buf = %s", msg.mtype, msg.buf);
    return msg;
}

int ControllerCmdSyncWait(void)
{
    while (true) {
        if (ControllerCmdSyncRecv().mtype != 0)
            return 0;
        usleep(10000);
    }
}

static void ControllerCmdSyncFlush(void)
{
    CmdSyncRecv_t msg = {0};

    while (true) {
        if (ControllerSyncRecv(&msg, CONTROLLER_SYNC_MTYPE, IPC_NOWAIT) <= 0)
            break;
        __builtin_memset(&msg, 0, sizeof(msg));
    }
}

void ControllerGcodeScript(char *script)
{
    json_object *params = json_object_new_object();

    json_object_object_add(params, "script", json_object_new_string(script));
    PrintControlQueueRequest("gcode/script", params, CONTROLLER_SYNC_MTYPE, MSG_ORIGIN_CONTROLLER);
}

void ControllerMethod(char *method)
{
    json_object *params = json_object_new_object();

    PrintControlQueueRequest(method, params, CONTROLLER_SYNC_MTYPE, MSG_ORIGIN_CONTROLLER);
}

static void ControllerOnTest(MsgFrame *msg)
{
    ManagerTest *test = manager_test__unpack(NULL, msg->len, msg->data);

    if (test == NULL) {
        logcImpl(2, "Control/Controller.c:197", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/Controller.c:201", "dialogue = %s\n", test->dialogue);
    manager_test__free_unpacked(test, NULL);
}

static void ControllerOnCmd5006(MsgFrame *msg)
{
    (void)msg;
    AppPrintOnCmd5006();
}

static void ControllerReboot(MsgFrame *msg)
{
    (void)msg;
    logcImpl(1, "Control/Controller.c:223", "reboot system after 1 second !!!\n\n");
    sleep(1);
    system("/etc/init.d/klipper stop");
    system("/usr/bin/mcu_reset.sh");
    system("sync && reboot -f");
}

static void ControllerForwardAs6038(MsgFrame *msg)
{
    MsgFrame frame;
    size_t size;

    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6038, msg->data, msg->len);
    size = msg->len + 0x10;
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
}

static void ControllerOnUdisk(MsgFrame *msg)
{
    SendString *request = send_string__unpack(NULL, msg->len, msg->data);

    if (request == NULL) {
        logcImpl(2, "Control/Controller.c:256", "unpack failed\n");
        return;
    }
    char path[4096] = {0};
    memcpy(path, request->str.data, request->str.len);
    GcodeManagerSetUdisk(path);
    send_string__free_unpacked(request, NULL);
}

static void ControllerOnPrintFinish(MsgFrame *msg)
{
    MsgFrame frame;
    size_t size;
    GcodeCmdRes *res = gcode_cmd_res__unpack(NULL, msg->len, msg->data);

    if (res == NULL) {
        logcImpl(2, "Control/Controller.c:277", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/Controller.c:281", "Print Finish result = %d\n", res->result);
    if (res->result != 0) {
        AppPrintUpdateFaultCodes();
        AppPrintSetDevMode(CONTROLLER_MODE_IDLE);
    }
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 5008, msg->data, msg->len);
    size = msg->len + 0x10;
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    gcode_cmd_res__free_unpacked(res, NULL);
}

static void ControllerOnDownload(MsgFrame *msg)
{
    DownloadGcode *request = download_gcode__unpack(NULL, msg->len, msg->data);

    if (request == NULL) {
        logcImpl(2, "Control/Controller.c:303", "unpack failed\n");
        return;
    }
    if (!request->has_state)
        goto out;
    logcImpl(1, "Control/Controller.c:310", "sync download gcode state = %d", request->state);
    switch (request->state) {
    case 1:
        AppPrintSetDevState(DEV_STATE_DOWNLOADING);
        break;
    case 2:
        if (AppPrintGetDevState() == DEV_STATE_DOWNLOADING) {
            AppPrintSetDevState(DEV_STATE_FAILED);
            AppPrintSetFault(114, "cxy download gcode fail", NULL, 0);
        }
        break;
    case 3:
        if (AppPrintGetDevState() == DEV_STATE_DOWNLOADING)
            AppPrintSetDevState(DEV_STATE_STOPPED);
        break;
    case 0:
        if (AppPrintGetDevState() == DEV_STATE_DOWNLOADING)
            AppPrintSetDevState(DEV_STATE_IDLE);
        break;
    }
out:
    download_gcode__free_unpacked(request, NULL);
}

static void ControllerOnAutoPid(MsgFrame *msg)
{
    int i;
    TempAutoPidPrefer *request = temp_auto_pid_prefer__unpack(NULL, msg->len, msg->data);

    if (request == NULL) {
        logcImpl(2, "Control/Controller.c:344", "unpack failed\n");
        return;
    }
    TempAutoPidPreferList all = TEMP_AUTO_PID_PREFER_LIST__INIT;
    TempAutoPidPreferList prefers = TEMP_AUTO_PID_PREFER_LIST__INIT;
    int ret = SaveFileGetAutoPidPrefer(&all, &prefers);
    for (i = 0; (size_t)i < prefers.n_list; i++) {
        if (prefers.list[i]->id == request->id) {
            ShareStateSetDeviceStatus(15);
            ShareStateSetAutoPidProgress(0);
            GcodeCmdResAnlSetPidTime(prefers.list[i]->time);
            char gcode[100] = {0};
            if (prefers.list[i]->id == 1) {
                snprintf(gcode, sizeof(gcode), "PID_CALIBRATE HEATER=extruder TARGET=%d\n M400\n CXSAVE_CONFIG",
                         prefers.list[i]->temp);
                json_object *params = json_object_new_object();
                json_object_object_add(params, "script", json_object_new_string(gcode));
                PrintControlQueueRequest("gcode/script", params, 1046, msg->origin);
            } else {
                if (SaveFileGetSystemConfig().model == MODEL_FOUR_BED_HEATERS)
                    snprintf(gcode, sizeof(gcode), "PID_CALIBRATE HEATER=heater_bed_0 TARGET=%d",
                             prefers.list[i]->temp);
                else
                    snprintf(gcode, sizeof(gcode), "PID_CALIBRATE HEATER=heater_bed TARGET=%d", prefers.list[i]->temp);
                json_object *params = json_object_new_object();
                json_object_object_add(params, "script", json_object_new_string(gcode));
                PrintControlQueueRequest("gcode/script", params, 1047, msg->origin);
            }
            logcImpl(1, "Control/Controller.c:382", "hotend temp auto pid = %s", gcode);
        }
    }
    SaveFileFreeAutoPidPrefer(&prefers);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = ret;
    unsigned char packed[MSG_FRAME_DATA] = {0};
    unsigned int len = gcode_cmd_res__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6507, packed, len);
    size_t size = len + 0x10;
    MSG_REPLY(msg->origin, frame, size, "Control/Controller.c:394");
    temp_auto_pid_prefer__free_unpacked(request, NULL);
}

static void ControllerOnPreheat(MsgFrame *msg)
{
    int i;
    MaterialPrefer *request = material_prefer__unpack(NULL, msg->len, msg->data);

    if (request == NULL) {
        logcImpl(2, "Control/Controller.c:409", "unpack failed\n");
        return;
    }
    MaterialPreferList all = MATERIAL_PREFER_LIST__INIT;
    MaterialPreferList prefers = MATERIAL_PREFER_LIST__INIT;
    int ret = SaveFileGetMaterialPrefer(&all, &prefers);
    for (i = 0; (size_t)i < prefers.n_list; i++) {
        if (prefers.list[i]->id == request->id) {
            Extruder extruder = EXTRUDER__INIT;
            extruder.has_extruder = 1;
            extruder.extruder = prefers.list[i]->hotendtemp;
            unsigned char extruderPacked[MSG_FRAME_DATA] = {0};
            unsigned int extruderLen = extruder__pack(&extruder, extruderPacked);
            MsgFrame extruderFrame;
            MSG_FRAME_FILL(extruderFrame, MSG_ORIGIN_CONTROLLER, 6044, extruderPacked, extruderLen);
            size_t extruderSize = extruderLen + 0x10;
            MSG_SEND(MSG_ORIGIN_CONTROLLER, extruderFrame, extruderSize);

            HeaterBed bed = HEATER_BED__INIT;
            if (SaveFileGetSystemConfig().model == MODEL_FOUR_BED_HEATERS) {
                bed.has_heater_bed_0 = 1;
                bed.heater_bed_0 = prefers.list[i]->bedtemp;
            } else {
                bed.has_heater_bed = 1;
                bed.heater_bed = prefers.list[i]->bedtemp;
            }
            unsigned char bedPacked[MSG_FRAME_DATA] = {0};
            unsigned int bedLen = heater_bed__pack(&bed, bedPacked);
            MsgFrame bedFrame;
            MSG_FRAME_FILL(bedFrame, MSG_ORIGIN_CONTROLLER, 6046, bedPacked, bedLen);
            size_t bedSize = bedLen + 0x10;
            MSG_SEND(MSG_ORIGIN_CONTROLLER, bedFrame, bedSize);
        }
    }
    SaveFileFreeMaterialPrefer(&prefers);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = ret;
    unsigned char packed[MSG_FRAME_DATA] = {0};
    unsigned int len = gcode_cmd_res__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6505, packed, len);
    size_t size = len + 0x10;
    MSG_REPLY(msg->origin, frame, size, "Control/Controller.c:459");
    material_prefer__free_unpacked(request, NULL);
}

static int ControllerSendPowerLossFile(MsgFrame *msg)
{
    GcodeCmd file = GCODE_CMD__INIT;

    (void)msg;
    file.has_cmdstr = 1;
    file.cmdstr.data = (uint8_t *)ShareStateGetPrintInfo()->powerLossFile;
    file.cmdstr.len = strlen(ShareStateGetPrintInfo()->powerLossFile) + 1;
    unsigned char packed[MSG_FRAME_DATA] = {0};
    unsigned int len = gcode_cmd__pack(&file, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6517, packed, len);
    size_t size = len + 0x10;
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    return 0;
}

static void ControllerWriteWorkInfo(PrintInfo *info)
{
    json_object *work = json_object_new_object();

    json_object_object_add(work, "work_id", json_object_new_int(info->printId));
    json_object_object_add(work, "start_time", json_object_new_int(info->startTime));
    json_object_object_add(work, "work_file", json_object_new_string(info->filePath));
    json_object_object_add(work, "start_way", json_object_new_int(info->startWay));
    if (info->cloudPrintId[0] != '\0')
        json_object_object_add(work, "print_id", json_object_new_string(info->cloudPrintId));
    json_object_to_file_ext(FileManagerGetCurrentWorkInfoPath(), work,
                            JSON_C_TO_STRING_PRETTY | JSON_C_TO_STRING_NOZERO | JSON_C_TO_STRING_NOSLASHESCAPE);
    json_object_put(work);
}

void ControllerSaveWorkInfo(void)
{
    ControllerWriteWorkInfo(ShareStateGetPrintInfo());
}

/* One time-lapse picture every so many layers, so that the video gets about mintime seconds. */
static void ControllerSetDelayImageInterval(unsigned int layers)
{
    DelayImagePrefer prefer = DELAY_IMAGE_PREFER__INIT;
    int interval;

    SaveFileGetDelayImagePrefer(&prefer);
    interval = 0;
    if (layers <= 150)
        interval = layers / (prefer.frame * (prefer.mintime * 2 + 1)) + 1;
    else if (layers <= 900)
        interval = layers / (prefer.frame * (prefer.mintime * 4 + 1)) + 1;
    else
        interval = layers / (prefer.frame * (prefer.mintime * 12 + 1)) + 1;
    logcImpl(1, "Control/Controller.c:525", "current delay image interval = %d\n", interval);
    DelayImagePrefer change = DELAY_IMAGE_PREFER__INIT;
    change.has_interval = 1;
    change.interval = interval;
    SaveFileSetDelayImagePrefer(&change);
    logcImpl(1, "Control/Controller.c:532", "delay image interval = %d\n", interval);
}

/* The copy from a USB stick reports 0-100; 101 is the end, -1 a failure. */
static void ControllerCopyProgress(int percent, int arg)
{
    char text[16] = {0};

    (void)arg;
    snprintf(text, sizeof(text), "%d", percent);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    res.has_resstr = 1;
    res.resstr.len = strlen(text);
    res.resstr.data = (uint8_t *)text;
    unsigned char packed[MSG_FRAME_DATA] = {0};
    unsigned int len = gcode_cmd_res__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 5020, packed, len);
    size_t size = len + 0x10;
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    MSG_SEND(MSG_ORIGIN_APP, frame, size);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
    usleep(100);
}

static void ControllerResetPrintInfo(PrintInfo *info)
{
    info->printDuration = 0;
    info->totalDuration = 0;
    info->filamentUsed = 0;
    info->filamentUsedPeak = 0;
    info->filePosition = 0;
    if (info->fluiddStart == 0) {
        json_object *objects = json_object_new_object();
        json_object_object_add(objects, "current_object", json_object_new_string(""));
        json_object_object_add(objects, "excluded_objects", json_object_new_array());
        json_object_object_add(objects, "objects", json_object_new_array());
        const char *text = json_object_to_json_string(objects);
        ControllerWriteObjectShm(text, strlen(text));
        json_object_put(objects);
        MsgFrame frame;
        MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_CONTROLLER, 5023);
        size_t size = 0x10;
        MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
        MSG_SEND(MSG_ORIGIN_APP, frame, size);
        MSG_SEND(MSG_ORIGIN_WEB, frame, size);
    }
}

/* Asks klippy whether filament lies where this print must not find any; waits for the answer without a limit. */
static bool ControllerHasFilamentConflict(void)
{
    char method[16] = {0};
    bool conflict;

    if (MaterialDetectGetBoxEnable() != 0)
        strcat(method, "cfs");
    else
        strcat(method, "rack");
    json_object *params = json_object_new_object();
    json_object_object_add(params, "printing_method", json_object_new_string(method));
    PrintControlQueueRequest("filament_conflict_check", params, CONTROLLER_SYNC_MTYPE, MSG_ORIGIN_CONTROLLER);
    conflict = false;
    while (true) {
        CmdSyncRecv_t recv = ControllerCmdSyncRecv();
        if (recv.mtype != 0) {
            logcImpl(1, "Control/Controller.c:613", "recv.buf = %s", recv.buf);
            if (AppFuncModuleReplyHasError(recv.buf) != 0)
                break;
            json_object *root = json_tokener_parse(recv.buf);
            if (root != NULL) {
                json_object *result = SystemCmdJsonGet(root, "result", json_type_object);
                if (result != NULL) {
                    json_object *item = SystemCmdJsonGet(result, "conflict", json_type_boolean);
                    if (item != NULL && json_object_get_boolean(item)) {
                        if (MaterialDetectGetBoxEnable() != 0)
                            AppPrintSetFault(122, "Unable to start CFS printing", NULL, 0);
                        else
                            AppPrintSetFault(121, "Unable to start external rack printing", NULL, 0);
                        conflict = true;
                    }
                }
                json_object_put(root);
            }
            break;
        }
        usleep(10000);
    }
    return conflict;
}

int ControllerLoadingInProgress(void)
{
    if (ShareStateGetDeviceState().loadMaterial > 0 && ShareStateGetDeviceState().loadMaterial <= 99)
        return 1;
    if (ShareStateGetDeviceState().quitMaterial > 0 && ShareStateGetDeviceState().quitMaterial <= 99)
        return 1;
    return 0;
}

static bool ControllerCanStart(char *path, char skipConflict)
{
    if (ShareStateGetDeviceState().deviceStatus != 0) {
        logcImpl(2, "Control/Controller.c:668", "printer busy, operation not allowed\n");
        return false;
    }
    if (AppPrintGetDevMode() != CONTROLLER_MODE_IDLE) {
        logcImpl(2, "Control/Controller.c:674", "during printing, the operation cannot be repeated\n");
        return false;
    }
    if (strlen(path) >= 4096) {
        logcImpl(2, "Control/Controller.c:680", "gcode file name too long\n");
        AppPrintSetFault(102, "gcode file name too long", NULL, 0);
        return false;
    }
    if (ControllerLoadingInProgress() != 0) {
        logcImpl(2, "Control/Controller.c:687", "The equipment is loading and unloading materials\n");
        return false;
    }
    if (!skipConflict) {
        ControllerCmdSyncFlush();
        if (ControllerHasFilamentConflict()) {
            MutableTypeData data = MUTABLE_TYPE_DATA__INIT;
            data.has_int_v = 1;
            data.int_v = 1;
            unsigned char packed[MSG_FRAME_DATA] = {0};
            unsigned int len = mutable_type_data__pack(&data, packed);
            MsgFrame frame;
            MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 8511, packed, len);
            size_t size = len + 0x10;
            MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
            logcImpl(2, "Control/Controller.c:703", "check filament conflict, stop print\n");
            return false;
        }
    }
    return true;
}

/* Brings the file where klippy can read it, reads what it holds, writes the records and enters the print mode. */
static bool ControllerPrintFile(char *path, PrintInfo *info)
{
    char dir[4096] = {0};
    strcat(dir, path);
    dirname(dir);
    logcImpl(1, "Control/Controller.c:725", "Is the unzip operation busy?\n");
    if (SystemCmdEndsWith(dir, ".3mf")) {
        logcImpl(1, "Control/Controller.c:727", "3mf is decompressing ...");
        do {
            usleep(1000000);
        } while (GcodeManagerIsUnpacking());
    }
    char filePath[4096] = {0};
    memcpy(filePath, path, strlen(path));
    if (access(filePath, F_OK) != 0) {
        char tempPath[4096] = {0};
        strcat(tempPath, filePath);
        dirname(tempPath);
        GcodeManagerTo3mfDir(tempPath);
        logcImpl(1, "Control/Controller.c:744", "tempPath = %s", tempPath);
        if (access(tempPath, F_OK) != 0 || GcodeManagerIsUnpackedDir(tempPath) == false) {
            logcImpl(2, "Control/Controller.c:749", "gcode file does not exist\n");
            return false;
        }
        strcat(tempPath, strrchr(filePath, '/'));
        __builtin_memset(filePath, 0, sizeof(filePath));
        strcat(filePath, tempPath);
    }
    if (access(FileManagerGetMntExUDISKPath(), F_OK) == 0 &&
        strstr(filePath, FileManagerGetMntExUDISKPath()) != NULL) {
        logcImpl(1, "Control/Controller.c:763", "the file is in the U disk and moved to the SD card");
        char copyPath[4096] = {0};
        snprintf(copyPath, sizeof(copyPath), "%s/copy.temp", FileManagerGetMntSDCARDPath());
        logcImpl(1, "Control/Controller.c:768", "tempPath = %s", copyPath);
        char targetPath[255] = {0};
        if (GcodeManagerIsUnpackedDir(filePath)) {
            char sourcePath[4096] = {0};
            strcat(sourcePath, filePath);
            dirname(sourcePath);
            GcodeManagerTo3mfFile(sourcePath);
            logcImpl(1, "Control/Controller.c:779", "source3mfFile = %s", sourcePath);
            if (CopyFileWithProgress(sourcePath, copyPath, ControllerCopyProgress, 0) != 0) {
                logcImpl(2, "Control/Controller.c:783", "copy file fail!\n");
                AppPrintSetFault(100, "copy gcode fail from udisk", NULL, 0);
                remove(copyPath);
                ControllerCopyProgress(-1, 0);
                return false;
            }
            logcImpl(1, "Control/Controller.c:790", "copy 3mf finish\n");
            char tempPath[4096] = {0};
            snprintf(tempPath, sizeof(tempPath), "%s/%s", FileManagerGetMntSDCARDPath(), basename(sourcePath));
            logcImpl(1, "Control/Controller.c:795", "target3mfPath = %s", tempPath);
            if (rename(copyPath, tempPath) != 0)
                logcImpl(2, "Control/Controller.c:796", "rename gcode fail\n");
            logcImpl(1, "Control/Controller.c:799", "3mf is decompressing ...");
            do {
                usleep(1000000);
            } while (GcodeManagerIsUnpacking());
            strcat(targetPath, tempPath);
            GcodeManagerTo3mfDir(targetPath);
            strcat(targetPath, strrchr(filePath, '/'));
            logcImpl(1, "Control/Controller.c:806", "targetFilePath = %s", targetPath);
        } else {
            if (CopyFileWithProgress(filePath, copyPath, ControllerCopyProgress, 0) != 0) {
                logcImpl(2, "Control/Controller.c:811", "copy file fail!\n");
                AppPrintSetFault(100, "copy gcode fail from udisk", NULL, 0);
                remove(copyPath);
                ControllerCopyProgress(-1, 0);
                return false;
            }
            logcImpl(1, "Control/Controller.c:818", "copy gcode finish\n");
            snprintf(targetPath, sizeof(targetPath), "%s/%s", FileManagerGetMntSDCARDPath(), basename(filePath));
            logcImpl(1, "Control/Controller.c:822", "target3mfPath = %s", targetPath);
            if (rename(copyPath, targetPath) != 0)
                logcImpl(2, "Control/Controller.c:823", "rename gcode fail\n");
        }
        ControllerCopyProgress(101, 0);
        __builtin_memset(filePath, 0, sizeof(filePath));
        strcat(filePath, targetPath);
    }
    system("sync");
    if (access(filePath, F_OK) != 0) {
        logcImpl(2, "Control/Controller.c:834", "gcode file does not exist\n");
        return false;
    }
    if (info->powerLossStart == 0) {
        AppPrintRemoveDelayVideo();
        AppPrintRemoveAiImages();
    }
    if (info->fluiddStart == 0) {
        ShareStateSetCurrentLayer(0);
        ShareStateSetLayerCount(0);
    }
    ShareStateSetPrintTime(0);
    ShareStateSetRemainTime(0);
    ShareStateSetFilamentUsed(0);
    ShareStateSetPrintProgress(0);
    ShareStateSetRepoPlrStatus(0);
    ControllerResetPrintInfo(info);
    GcodeCmdResAnlResetLevelPoints();
    memcpy(info->filePath, filePath, strlen(filePath));
    logcImpl(1, "Control/Controller.c:881", "get print sd file path = %s", filePath);
    snprintf(info->historyImage, sizeof(info->historyImage), "%s/%d.png", FileManagerGetHistoryHumbnailPath(),
             info->printId);
    GcodEmetadataReadFile(filePath, &info->job);
    DataTrackingPrintLifecycleTaskStarted();
    strcat(info->currentImage, FileManagerGetTmpCurrentPrintImagePath());
    GcodEmetadataSaveImage(filePath, &info->job, 1);
    SystemCmdGetFileMd5(info->filePath, info->fileMd5);
    GcodeCmdResAnlReadHistoryRecord(info);
    unsigned int layers = GcodeCmdResAnlGetPrintLayers(*info);
    ControllerSetDelayImageInterval(layers);
    char *name = strstr(filePath, FileManagerGetMntSDCARDPath());
    if (name != NULL)
        name += strlen(FileManagerGetMntSDCARDPath()) + 1;
    logcImpl(1, "Control/Controller.c:906", "get print file name = %s", name);
    memcpy(info->fileName, name, strlen(name));
    ShareStateClearPowerLossFile();
    ShareStateNotifyPrintJob();
    ControllerWriteWorkInfo(info);
    AppPrintUploadHistory(0);
    multicolor_add_task("updateTnnMap", NULL);
    SaveFileMarkFaultsProcessed();
    AppPrintSetDevMode(CONTROLLER_MODE_SD_PRINT);
    return true;
}

static void ControllerReadWorkInfo(PrintInfo *info)
{
    struct timeval now;

    if (access(FileManagerGetCurrentWorkInfoPath(), F_OK) == 0) {
        json_object *work = json_object_from_file(FileManagerGetCurrentWorkInfoPath());
        if (work != NULL) {
            json_object *id = json_object_object_get(work, "work_id");
            if (id != NULL)
                info->printId = json_object_get_int(id);
            logcImpl(1, "Control/Controller.c:947", "work info id = %d", info->printId);
            json_object *startTime = json_object_object_get(work, "start_time");
            if (startTime != NULL)
                info->startTime = json_object_get_int(startTime);
            logcImpl(1, "Control/Controller.c:951", "work info start time = %d", info->startTime);
            json_object *startWay = json_object_object_get(work, "start_way");
            if (startWay != NULL)
                info->startWay = json_object_get_int(startWay);
            logcImpl(1, "Control/Controller.c:955", "work info start way = %d", info->startWay);
            json_object *cloudId = json_object_object_get(work, "print_id");
            if (cloudId != NULL) {
                const char *text = json_object_get_string(cloudId);
                if (text != NULL && *text != '\0') {
                    strncpy(info->cloudPrintId, text, sizeof(info->cloudPrintId) - 1);
                    info->cloudPrintId[sizeof(info->cloudPrintId) - 1] = '\0';
                    logcImpl(1, "Control/Controller.c:963", "work info printId = %s", info->cloudPrintId);
                }
            }
            json_object_put(work);
            return;
        }
    }
    gettimeofday(&now, NULL);
    logcImpl(1, "Control/Controller.c:975", "start Print Time = %d", now.tv_sec);
    info->printId = now.tv_sec;
    info->startTime = now.tv_sec;
    info->previewStartPixel = START_FLUIDD;
}

static void PowerLossSetCfsEnable(void)
{
    int enable;
    json_object *root = json_object_from_file(FileManagerGetTnDataPath());

    if (root == NULL)
        return;
    enable = 0;
    json_object *item = json_object_object_get(root, "enable");
    if (item != NULL && json_object_is_type(item, json_type_int))
        enable = json_object_get_int(item);
    json_object_put(root);
    logcImpl(1, "Control/Controller.c:993", "PowerLossSetCfsEnable = %d", enable);
    MutableTypeData data = MUTABLE_TYPE_DATA__INIT;
    data.has_int_v = 1;
    data.int_v = enable;
    unsigned char packed[MSG_FRAME_DATA] = {0};
    unsigned int len = mutable_type_data__pack(&data, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 8511, packed, len);
    size_t size = len + 0x10;
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
}

static void ControllerOnPowerLossStart(MsgFrame *msg)
{
    logcImpl(1, "Control/Controller.c:1013", "control start power loss");
    char path[4096] = {0};
    memcpy(path, ShareStateGetPrintInfo()->powerLossFile, strlen(ShareStateGetPrintInfo()->powerLossFile));
    logcImpl(1, "Control/Controller.c:1016", "checked print file name = %s", path);
    if (ControllerCanStart(path, 1) == false)
        return;
    AppPrintSetDevState(DEV_STATE_STARTING);
    PowerLossSetCfsEnable();
    PrintInfo *info = ShareStateGetPrintInfo();
    ShareStateClearPrintJob();
    ShareStateClearStartFlags();
    ControllerReadWorkInfo(info);
    logcImpl(1, "Control/Controller.c:1030", "start print cmd origin = %d\n", msg->origin);
    if (msg->origin == MSG_ORIGIN_APP)
        info->startWay = START_APP_POWER_LOSS;
    else if (msg->origin == MSG_ORIGIN_DISPLAY)
        info->startWay = START_SCREEN_POWER_LOSS;
    else if (msg->origin == MSG_ORIGIN_WEB)
        info->startWay = START_WEB_POWER_LOSS;
    info->powerLossStart = 1;
    if (ControllerPrintFile(path, info) == false)
        AppPrintSetDevState(DEV_STATE_FAILED);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    unsigned char packed[MSG_FRAME_DATA] = {0};
    unsigned int len = gcode_cmd_res__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6501, packed, len);
    size_t size = len + 0x10;
    MSG_REPLY(msg->origin, frame, size, "Control/Controller.c:1052");
}

static void ControllerOnPowerLossCancel(MsgFrame *msg)
{
    logcImpl(1, "Control/Controller.c:1062", "control Cancel Power loss");
    ShareStateSetRepoPlrStatus(0);
    ShareStateClearPowerLossFile();
    json_object *params = json_object_new_object();
    PrintControlQueueRequest("pause_resume/cancel_continue_print", params, 1008, MSG_ORIGIN_CONTROLLER);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    unsigned char packed[MSG_FRAME_DATA] = {0};
    unsigned int len = gcode_cmd_res__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6503, packed, len);
    size_t size = len + 0x10;
    MSG_REPLY(msg->origin, frame, size, "Control/Controller.c:1077");
}

/* The same without telling klippy. */
static void ControllerOnPowerLossForget(MsgFrame *msg)
{
    logcImpl(1, "Control/Controller.c:1088", "control Cancel Power loss");
    ShareStateSetRepoPlrStatus(0);
    ShareStateClearPowerLossFile();
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    unsigned char packed[MSG_FRAME_DATA] = {0};
    unsigned int len = gcode_cmd_res__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6529, packed, len);
    size_t size = len + 0x10;
    MSG_REPLY(msg->origin, frame, size, "Control/Controller.c:1103");
}

/* The factory reset: the app gets 3 s to sign off, then the settings go, and what systemResetBits names (1 logs,
 * 2 time-lapse pictures, 4 gcode files, 8 print history). A few files are carried around the deletion through /tmp. */
static void *ControllerSystemReset(void *arg)
{
    unsigned int left;
    int tries;
    char *wipeCmd;

    (void)arg;
    pthread_setname_np(pthread_self(), "SystemReset");
    logcImpl(1, "Control/Controller.c:1116", "system reset to app server");
    tries = 0;
    appResetDone = false;
    GcodeManagerStop();
    MsgFrame ask;
    MSG_FRAME_FILL_EMPTY(ask, MSG_ORIGIN_CONTROLLER, 6526);
    size_t askSize = 0x10;
    MSG_SEND(MSG_ORIGIN_APP, ask, askSize);
    while (appResetDone == false && tries < 300) {
        usleep(10000);
        tries++;
    }
    logcImpl(1, "Control/Controller.c:1129", "delete config file");
    left = 0xf;
    if (systemResetBits != 0) {
        if (systemResetBits & 1) {
            left &= ~1;
            logcImpl(1, "Control/Controller.c:1138", "system reset remove log ....");
            char cmd[256] = {0};
            snprintf(cmd, sizeof(cmd), "rm -rf %s/* && sync", FileManagerGetLogPath());
            char result[1024] = {0};
            if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
                logcImpl(2, "Control/Controller.c:1145", "system fail! res = %s\n", result);
                logcImpl(2, "Control/Controller.c:1146", "remove log fail\n");
            }
        }
        if (systemResetBits & 2) {
            left &= ~2;
            logcImpl(1, "Control/Controller.c:1152", "system reset remove delay image ....");
            char cmd[256] = {0};
            snprintf(cmd, sizeof(cmd), "rm -rf %s/* && sync", FileManagerGetDelayImagePath());
            char result[1024] = {0};
            if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
                logcImpl(2, "Control/Controller.c:1159", "system fail! res = %s\n", result);
                logcImpl(2, "Control/Controller.c:1160", "remove delay image fail\n");
            }
        }
        if (systemResetBits & 4) {
            left &= ~4;
            logcImpl(1, "Control/Controller.c:1166", "system reset remove gcode file ....");
            char cmd[256] = {0};
            snprintf(cmd, sizeof(cmd), "rm -rf %s/* && sync", FileManagerGetMntSDCARDPath());
            char result[1024] = {0};
            if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
                logcImpl(2, "Control/Controller.c:1173", "system fail! res = %s\n", result);
                logcImpl(2, "Control/Controller.c:1174", "remove gcode file fail\n");
            }
        }
        if (systemResetBits & 8) {
            left &= ~8;
            logcImpl(1, "Control/Controller.c:1180", "system reset remove print history ....");
            char cmd[256] = {0};
            snprintf(cmd, sizeof(cmd), "rm -rf %s/* && sync", FileManagerGetHistoryPath());
            char result[1024] = {0};
            if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
                logcImpl(2, "Control/Controller.c:1187", "system fail! res = %s\n", result);
                logcImpl(2, "Control/Controller.c:1188", "remove print history fail\n");
            }
        }
    }
    logcImpl(1, "Control/Controller.c:1195", "system reset remove system config file ....");
    {
        char cmd[4096] = {0};
        snprintf(cmd, sizeof(cmd),
                 "/usr/bin/find '%s' -path '%suserdata' -prune -o -path '%sproduceInfo' -prune -o -path '%s' -o -print "
                 "-exec rm -rf {} \\;",
                 FileManagerGetCrealityPath(), FileManagerGetCrealityPath(), FileManagerGetCrealityPath(),
                 FileManagerGetCrealityPath());
        logcImpl(1, "Control/Controller.c:1200", "cmd = %s", cmd);
        char output[1024] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/Controller.c:1204", "system fail! res = %s\n", output);
            logcImpl(2, "Control/Controller.c:1205", "remove system config file fail\n");
        }
        __builtin_memset(cmd, 0, sizeof(cmd));
        snprintf(cmd, sizeof(cmd),
                 "/usr/bin/find '%s' -path '%sconfig' -prune -o -path '%sbox' -prune -o -path '%slog' -prune -o -path "
                 "'%shistory' -prune -o -path '%sdelay_image' -prune -o -path '%s' -o -print -exec rm -rf {} \\;",
                 FileManagerGetUserdataPath(), FileManagerGetUserdataPath(), FileManagerGetUserdataPath(),
                 FileManagerGetUserdataPath(), FileManagerGetUserdataPath(), FileManagerGetUserdataPath(),
                 FileManagerGetUserdataPath());
        logcImpl(1, "Control/Controller.c:1213", "cmd = %s", cmd);
        __builtin_memset(output, 0, sizeof(output));
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/Controller.c:1217", "system fail! res = %s\n", output);
            logcImpl(2, "Control/Controller.c:1218", "remove system config file fail\n");
        }
        char move[1024] = {0};
        snprintf(move, sizeof(move), "mv %s /tmp/user_data_not_deleted.temp", FileManagerGetUserDataNotDeletedPath());
        logcImpl(1, "Control/Controller.c:1224", "moveCmd = %s", move);
        system(move);
        __builtin_memset(move, 0, sizeof(move));
        snprintf(move, sizeof(move), "mv %s /tmp/laser_offset_info.temp", FileManagerGetLaserOffsetInfoPath());
        logcImpl(1, "Control/Controller.c:1229", "moveCmd = %s", move);
        system(move);
        __builtin_memset(move, 0, sizeof(move));
        snprintf(move, sizeof(move), "mv %s /tmp/save_z_pos.temp", FileManagerGetZPosPath());
        logcImpl(1, "Control/Controller.c:1234", "moveCmd = %s", move);
        system(move);
        __builtin_memset(move, 0, sizeof(move));
        snprintf(move, sizeof(move), "mv %s /tmp/cam_version_info.temp", FileManagerGetCamVersionPath());
        logcImpl(1, "Control/Controller.c:1239", "moveCmd = %s", move);
        system(move);
        __builtin_memset(cmd, 0, sizeof(cmd));
        snprintf(cmd, sizeof(cmd), "rm -rf %s/*", FileManagerGetConfigPath());
        __builtin_memset(output, 0, sizeof(output));
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/Controller.c:1249", "system fail! res = %s\n", output);
            logcImpl(2, "Control/Controller.c:1250", "remove system config file fail\n");
        }
        __builtin_memset(move, 0, sizeof(move));
        snprintf(move, sizeof(move), "mv /tmp/user_data_not_deleted.temp %s", FileManagerGetUserDataNotDeletedPath());
        logcImpl(1, "Control/Controller.c:1256", "moveCmd = %s", move);
        system(move);
        __builtin_memset(move, 0, sizeof(move));
        snprintf(move, sizeof(move), "mv /tmp/laser_offset_info.temp %s", FileManagerGetLaserOffsetInfoPath());
        logcImpl(1, "Control/Controller.c:1261", "moveCmd = %s", move);
        system(move);
        __builtin_memset(move, 0, sizeof(move));
        snprintf(move, sizeof(move), "mv /tmp/save_z_pos.temp %s", FileManagerGetZPosPath());
        logcImpl(1, "Control/Controller.c:1266", "moveCmd = %s", move);
        system(move);
        __builtin_memset(move, 0, sizeof(move));
        snprintf(move, sizeof(move), "mv /tmp/cam_version_info.temp %s", FileManagerGetCamVersionPath());
        logcImpl(1, "Control/Controller.c:1271", "moveCmd = %s", move);
        system(move);
        __builtin_memset(move, 0, sizeof(move));
        snprintf(move, sizeof(move), "mv %s /tmp/remain_material_data.temp", FileManagerGetRemainMaterialDataPath());
        logcImpl(1, "Control/Controller.c:1277", "moveCmd = %s", move);
        system(move);
        __builtin_memset(cmd, 0, sizeof(cmd));
        snprintf(cmd, sizeof(cmd), "rm -rf %s/*", FileManagerGetBoxPath());
        __builtin_memset(output, 0, sizeof(output));
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/Controller.c:1287", "system fail! res = %s\n", output);
            logcImpl(2, "Control/Controller.c:1288", "remove system config file fail\n");
        }
        __builtin_memset(move, 0, sizeof(move));
        snprintf(move, sizeof(move), "mv /tmp/remain_material_data.temp %s", FileManagerGetRemainMaterialDataPath());
        logcImpl(1, "Control/Controller.c:1294", "moveCmd = %s", move);
        system(move);
    }
    logcImpl(1, "Control/Controller.c:1300", "system reset remove klipper config file ....");
    {
        char cmd[256] = {0};
        snprintf(cmd, sizeof(cmd), "rm -rf %s/* && sync", FileManagerGetPrinterDataConfigPath());
        char result[1024] = {0};
        if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
            logcImpl(2, "Control/Controller.c:1307", "system fail! res = %s\n", result);
            logcImpl(2, "Control/Controller.c:1308", "remove klipper print config file fail\n");
        }
    }
    logcImpl(1, "Control/Controller.c:1313", "System Reset finish\n\n");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    unsigned char packed[MSG_FRAME_DATA] = {0};
    unsigned int len = gcode_cmd_res__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6515, packed, len);
    size_t size = len + 0x10;
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    MSG_SEND(MSG_ORIGIN_APP, frame, size);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
    wipeCmd = NULL;
    if (left == 0)
        wipeCmd = FileManagerGetWipeAllCmd();
    else
        wipeCmd = FileManagerGetWipePartCmd();
    char wipeResult[1024] = {0};
    __builtin_memset(wipeResult, 0, sizeof(wipeResult));
    if (!SystemCmdGetOutput(wipeCmd, wipeResult, sizeof(wipeResult)))
        logcImpl(2, "Control/Controller.c:1334", "system fail! res = %s\n", wipeResult);
    return NULL;
}

static void ControllerOnSystemReset(MsgFrame *msg)
{
    pthread_t thread;

    logcImpl(1, "Control/Controller.c:1347", "Control System Reset\n");
    MutableTypeData *data = mutable_type_data__unpack(NULL, msg->len, msg->data);
    if (data == NULL) {
        logcImpl(2, "Control/Controller.c:1350", "unpack failed\n");
        return;
    }
    systemResetBits = 0;
    if (data->has_int_v)
        systemResetBits = data->int_v;
    mutable_type_data__free_unpacked(data, NULL);
    logcImpl(1, "Control/Controller.c:1357", "userControlSystemResetBit = %d", systemResetBits);
    ShareStateSetDeviceStatus(6);
    if (pthread_create(&thread, NULL, ControllerSystemReset, NULL) != 0)
        logcImpl(3, "Control/Controller.c:1364", "create pthread error!\n");
    pthread_detach(thread);
}

/* 6000, from the screen. The path is copied before anything checks its length. */
static void ControllerOnStart(MsgFrame *msg)
{
    int selfTest;
    MutableTypeData *data = mutable_type_data__unpack(NULL, msg->len, msg->data);

    if (data == NULL) {
        logcImpl(2, "Control/Controller.c:1379", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/Controller.c:1384", "control start print file");
    char path[4096] = {0};
    struct timeval now;
    if (data->has_bytes_v)
        memcpy(path, data->bytes_v.data, data->bytes_v.len);
    logcImpl(1, "Control/Controller.c:1389", "checked print file name = %s", path);
    selfTest = 0;
    if (data->has_int_v)
        selfTest = data->int_v;
    mutable_type_data__free_unpacked(data, NULL);
    if (ControllerCanStart(path, 0) == false)
        return;
    AppPrintSetDevState(DEV_STATE_STARTING);
    PrintInfo *info = ShareStateGetPrintInfo();
    ShareStateClearPrintJob();
    ShareStateClearStartFlags();
    gettimeofday(&now, NULL);
    logcImpl(1, "Control/Controller.c:1406", "start Print Time = %d", now.tv_sec);
    info->printId = now.tv_sec;
    info->startTime = now.tv_sec;
    logcImpl(1, "Control/Controller.c:1411", "start print cmd origin = %d\n", msg->origin);
    if (msg->origin == MSG_ORIGIN_APP)
        info->startWay = START_APP;
    else if (msg->origin == MSG_ORIGIN_DISPLAY)
        info->startWay = START_SCREEN;
    else if (msg->origin == MSG_ORIGIN_WEB)
        info->startWay = START_WEB;
    info->withSelfTest = selfTest;
    if (ControllerPrintFile(path, info) == false)
        AppPrintSetDevState(DEV_STATE_FAILED);
}

/* 6002, from the app or the LAN page. A start that is refused gets no answer, and the message is never freed. */
static void ControllerOnRemoteStart(MsgFrame *msg)
{
    MutableTypeData *data = mutable_type_data__unpack(NULL, msg->len, msg->data);

    if (data == NULL) {
        logcImpl(2, "Control/Controller.c:1438", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/Controller.c:1443", "control start print file");
    char path[4096] = {0};
    struct timeval now;
    if (data->has_bytes_v)
        memcpy(path, data->bytes_v.data, data->bytes_v.len);
    logcImpl(1, "Control/Controller.c:1448", "checked print file name = %s", path);
    int selfTest = SaveFileGetSystemConfig().enableSelfTest;
    if (ControllerCanStart(path, 0) == false)
        return;
    AppPrintSetDevState(DEV_STATE_STARTING);
    PrintInfo *info = ShareStateGetPrintInfo();
    ShareStateClearPrintJob();
    ShareStateClearStartFlags();
    gettimeofday(&now, NULL);
    logcImpl(1, "Control/Controller.c:1463", "start Print Time = %d", now.tv_sec);
    info->printId = now.tv_sec;
    info->startTime = now.tv_sec;
    if (data->has_extension)
        memcpy(info->cloudPrintId, data->extension.data,
               data->extension.len < sizeof(info->cloudPrintId) - 1 ? data->extension.len
                                                                    : sizeof(info->cloudPrintId) - 1);
    logcImpl(1, "Control/Controller.c:1470", "start print cmd origin = %d\n", msg->origin);
    if (msg->origin == MSG_ORIGIN_APP)
        info->startWay = START_APP;
    else if (msg->origin == MSG_ORIGIN_WEB)
        info->startWay = START_WEB;
    info->withSelfTest = selfTest;
    if (ControllerPrintFile(path, info) == false)
        AppPrintSetDevState(DEV_STATE_FAILED);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    unsigned char packed[MSG_FRAME_DATA] = {0};
    unsigned int len = gcode_cmd_res__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6003, packed, len);
    size_t size = len + 0x10;
    MSG_REPLY(msg->origin, frame, size, "Control/Controller.c:1490");
    mutable_type_data__free_unpacked(data, NULL);
}

/* 6004: klippy prints a file already that somebody started in Fluidd. */
static void ControllerOnFluiddStart(MsgFrame *msg)
{
    MutableTypeData *data = mutable_type_data__unpack(NULL, msg->len, msg->data);

    if (data == NULL) {
        logcImpl(2, "Control/Controller.c:1503", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/Controller.c:1508", "fluidd start print file");
    char path[4096] = {0};
    struct timeval now;
    if (data->has_bytes_v) {
        logcImpl(1, "Control/Controller.c:1512", "checked print file len %d name = %s", data->bytes_v.len,
                 data->bytes_v.data);
        memcpy(path, data->bytes_v.data, data->bytes_v.len);
    }
    logcImpl(1, "Control/Controller.c:1516", "checked print file name = %s", path);
    mutable_type_data__free_unpacked(data, NULL);
    if (ControllerCanStart(path, 1) == false)
        return;
    PrintInfo *info = ShareStateGetPrintInfo();
    ShareStateClearPrintJob();
    ShareStateClearStartFlags();
    if (info->totalDuration < FLUIDD_JUST_STARTED_S) {
        gettimeofday(&now, NULL);
        logcImpl(1, "Control/Controller.c:1530", "start Print Time = %d", now.tv_sec);
        info->printId = now.tv_sec;
        info->startTime = now.tv_sec;
        info->startWay = START_FLUIDD;
    } else {
        ControllerReadWorkInfo(info);
    }
    info->fluiddStart = 1;
    ControllerPrintFile(path, info);
}

static void ControllerOnPause(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);

    if (request == NULL) {
        logcImpl(2, "Control/Controller.c:1555", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/Controller.c:1559", "control pause print file");
    if (AppPrintGetDevState() == DEV_STATE_PRINTING && ShareStateGetDeviceState().deviceStatus == 1 &&
        ShareStateGetDeviceState().prepareStage == PREPARE_STAGE_DONE) {
        if (msg->origin == MSG_ORIGIN_APP || msg->origin == MSG_ORIGIN_WEB || msg->origin == MSG_ORIGIN_DISPLAY) {
            DataTrackingCapture(3);
            DataTrackingPrintControlPause("manual");
        } else {
            DataTrackingPrintControlPause(NULL);
        }
        AppPrintSetDevState(DEV_STATE_PAUSING);
        json_object *params = json_object_new_object();
        PrintControlQueueRequest("pause_resume/pause", params, 1003, MSG_ORIGIN_CONTROLLER);
    } else {
        logcImpl(2, "Control/Controller.c:1577",
                 "not currently working, state = %d, deviceState = %d, withSelfTest = %d", AppPrintGetDevState(),
                 ShareStateGetDeviceState().deviceStatus, ShareStateGetDeviceState().prepareStage);
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void ControllerOnResume(MsgFrame *msg)
{
    AppPrintFault last;
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);

    if (request == NULL) {
        logcImpl(2, "Control/Controller.c:1592", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/Controller.c:1596", "control resume print file");
    last = AppPrintGetLastFault();
    switch (last.fault.code) {
    case 109:
        last.user.resumed = 1;
        break;
    }
    AppPrintSetLastFault(last);
    if (ShareStateGetDeviceState().prepareStage != PREPARE_STAGE_DONE &&
        ShareStateGetDeviceState().deviceStatus == 1 && ControllerGetPhase() == CONTROLLER_PHASE_WAITING) {
        ControllerSetPhase(CONTROLLER_PHASE_GO_ON);
    } else if (ControllerLoadingInProgress() != 0) {
        logcImpl(2, "Control/Controller.c:1613", "The equipment is loading and unloading materials\n");
    } else if (ShareStateGetDeviceState().deviceStatus == 1 && AppPrintGetDevState() == DEV_STATE_PAUSED) {
        AppPrintSetDevState(DEV_STATE_RESUMING);
        json_object *params = json_object_new_object();
        PrintControlQueueRequest("pause_resume/resume", params, 1004, MSG_ORIGIN_CONTROLLER);
    } else {
        logcImpl(2, "Control/Controller.c:1622", "not currently suspended, state = %d, withSelfTest = %d",
                 AppPrintGetDevState(), ShareStateGetDeviceState().prepareStage);
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void ControllerOnStop(MsgFrame *msg)
{
    if (AppPrintGetDevMode() == CONTROLLER_MODE_IDLE) {
        json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string("SDCARD_RESET_FILE"));
        PrintControlQueueRequest("gcode/script", params, 2021, 0);
        AppPrintSetDevState(DEV_STATE_IDLE);
        AppPrintSetDevMode(CONTROLLER_MODE_IDLE);
        return;
    }
    DataTrackingCapture(4);
    DataTrackingPrintControlSetUserStop();
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/Controller.c:1650", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/Controller.c:1654", "control stop print file");
    if (AppPrintGetDevState() != DEV_STATE_STOPPING) {
        AppPrintSetDevState(DEV_STATE_STOPPING);
        AppModeSdPrintStop();
    } else {
        logcImpl(2, "Control/Controller.c:1660", "device stopping printing\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void ControllerOnNozzleTempResult(MsgFrame *msg)
{
    GcodeCmdRes *res = gcode_cmd_res__unpack(NULL, msg->len, msg->data);

    if (res == NULL) {
        logcImpl(2, "Control/Controller.c:1675", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/Controller.c:1679", "set nozzle temp result = %d", res->result);
    gcode_cmd_res__free_unpacked(res, NULL);
}

static void ControllerOnBedTempResult(MsgFrame *msg)
{
    GcodeCmdRes *res = gcode_cmd_res__unpack(NULL, msg->len, msg->data);

    if (res == NULL) {
        logcImpl(2, "Control/Controller.c:1694", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/Controller.c:1698", "set bed temp result = %d", res->result);
    gcode_cmd_res__free_unpacked(res, NULL);
}

static void ControllerOnFanResult(MsgFrame *msg)
{
    GcodeCmdRes *res = gcode_cmd_res__unpack(NULL, msg->len, msg->data);

    if (res == NULL) {
        logcImpl(2, "Control/Controller.c:1713", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/Controller.c:1717", "Set Open Fan result = %d", res->result);
    gcode_cmd_res__free_unpacked(res, NULL);
}

static void ControllerOnDeviceResetResult(MsgFrame *msg)
{
    GcodeCmdRes *res = gcode_cmd_res__unpack(NULL, msg->len, msg->data);

    if (res == NULL) {
        logcImpl(2, "Control/Controller.c:1732", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/Controller.c:1736", "Control Device Reset result = %d", res->result);
    if (res->result != 0) {
        ProtobufCBinaryData gcode = {0};
        gcode.data = (uint8_t *)"M500";
        gcode.len = 4;
        PrintControlQueueGcode(1032, 0, &gcode, MSG_ORIGIN_CONTROLLER);
        SaveFileReset();
    }
    gcode_cmd_res__free_unpacked(res, NULL);
}

static void ControllerOnAppResetResult(MsgFrame *msg)
{
    GcodeCmdRes *res = gcode_cmd_res__unpack(NULL, msg->len, msg->data);

    if (res == NULL) {
        logcImpl(2, "Control/Controller.c:1760", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/Controller.c:1764", "Control app system reset result = %d", res->result);
    appResetDone = true;
    gcode_cmd_res__free_unpacked(res, NULL);
}

static void ControllerOnMaterialDatabase(MsgFrame *msg)
{
    int ret = SaveFileCheckMaterialDatabase();

    (void)msg;
    if (ret != 0) {
        char cmd[256] = {0};
        snprintf(cmd, sizeof(cmd), "rm -rf '%s'", FileManagerGetMaterialOptionPath());
        system(cmd);
        snprintf(cmd, sizeof(cmd), "rm -rf '%s'", FileManagerGetMaterialDryInfoPath());
        system(cmd);
        logcImpl(1, "Control/Controller.c:1786", "system success sync cloud material database");
    }
}

static void UserSetMaterialBoxConfigReq(MsgFrame *msg)
{
    logcImpl(1, "Control/Controller.c:1797", "%s", __func__);
    MaterialBoxConfig *config = material_box_config__unpack(NULL, msg->len, msg->data);
    if (config == NULL) {
        logcImpl(2, "Control/Controller.c:1800", "unpack failed\n");
        return;
    }
    char cmd[512] = {0};
    if (config->has_filament_detect) {
        if (config->filament_detect)
            strcat(cmd, "BOX_SET_PRE_LOADING ACTION=OPEN");
        else
            strcat(cmd, "BOX_SET_PRE_LOADING ACTION=CLOSE");
        strcat(cmd, "\n");
    }
    if (config->has_filament_check_on_start) {
        if (config->filament_check_on_start)
            strcat(cmd, "BOX_SET_PRE_LOADING POWER_ON=ENABLE");
        else
            strcat(cmd, "BOX_SET_PRE_LOADING POWER_ON=DISABLE");
        strcat(cmd, "\n");
    }
    if (config->has_filament_auto_refill) {
        if (config->filament_auto_refill)
            strcat(cmd, "BOX_ENABLE_AUTO_REFILL ENABLE=1");
        else
            strcat(cmd, "BOX_ENABLE_AUTO_REFILL ENABLE=0");
        strcat(cmd, "\n");
    }
    logcImpl(1, "Control/Controller.c:1826", "SetMaterialBoxConfig cmd : %s", cmd);
    json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(cmd));
    PrintControlQueueRequest("gcode/script", params, 2031, 0);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    unsigned char packed[MSG_FRAME_DATA] = {0};
    unsigned int len = gcode_cmd_res__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 8515, packed, len);
    size_t size = len + 0x10;
    MSG_REPLY(msg->origin, frame, size, "Control/Controller.c:1837");
    if (res.result)
        UpdateMaterialBoxConfig((MaterialBoxConfigUpdate *)config);
    material_box_config__free_unpacked(config, NULL);
}

static void ControllerDispatch(void)
{
    MsgFrame msg;
    ssize_t size = msgrcv(controllerQueue, &msg, sizeof(msg), 0, 0);

    if (size > 0) {
        logcImpl(1, "Control/Controller.c:1860", "package len = %ld, origin %d, cmd %d, message len %ld", size,
                 msg.origin, msg.cmd, msg.len);
        switch ((unsigned int)msg.cmd) {
        case 5000:
            ControllerOnTest(&msg);
            break;
        case 5006:
            ControllerOnCmd5006(&msg);
            break;
        case 5003:
            ControllerReboot(&msg);
            break;
        case 5004:
            ControllerForwardAs6038(&msg);
            break;
        case 5005:
            ControllerOnUdisk(&msg);
            break;
        case 5008:
            ControllerOnPrintFinish(&msg);
            break;
        case 5021:
            ControllerOnDownload(&msg);
            break;
        case 6504:
            ControllerOnPreheat(&msg);
            break;
        case 6506:
            ControllerOnAutoPid(&msg);
            break;
        case 6516:
            ControllerSendPowerLossFile(&msg);
            break;
        case 6000:
            ControllerOnStart(&msg);
            break;
        case 6002:
            ControllerOnRemoteStart(&msg);
            break;
        case 6004:
            ControllerOnFluiddStart(&msg);
            break;
        case 6006:
            ControllerOnPause(&msg);
            break;
        case 6008:
            ControllerOnResume(&msg);
            break;
        case 6010:
            ControllerOnStop(&msg);
            break;
        case 6500:
            ControllerOnPowerLossStart(&msg);
            break;
        case 6502:
            ControllerOnPowerLossCancel(&msg);
            break;
        case 6514:
            ControllerOnSystemReset(&msg);
            break;
        case 6045:
            ControllerOnNozzleTempResult(&msg);
            break;
        case 6047:
            ControllerOnBedTempResult(&msg);
            break;
        case 6019:
            ControllerOnFanResult(&msg);
            break;
        case 6039:
            ControllerOnDeviceResetResult(&msg);
            break;
        case 6527:
            ControllerOnAppResetResult(&msg);
            break;
        case 6528:
            ControllerOnPowerLossForget(&msg);
            break;
        case 8507:
            ControllerOnMaterialDatabase(&msg);
            break;
        case 8514:
            UserSetMaterialBoxConfigReq(&msg);
            break;
        default:
            PrintfManagerCommand(msg);
        }
    }
}

/* Whether somebody changed the root password: the root file system then has its own copy of the shadow file. */
static int ControllerPasswordChanged(void)
{
    char path[32] = {'/', 'o', 'v', 'e', 'r', 'l', 'a', 'y', '/', 'u', 'p', 'p', 'e',
                     'r', '/', 'e', 't', 'c', '/', 's', 'h', 'a', 'd', 'o', 'w'};

    if (access(path, F_OK) == 0)
        return 1;
    return 0;
}

void ControllerResetChangedPassword(void)
{
    if (ControllerPasswordChanged() != 0) {
        remove(FileManagerGetOverlayUpperPath());
        system("sync");
        ControllerReboot(NULL);
    }
}

static void *ControllerThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "controlManager");
    controllerQueue = msgget(CONTROLLER_QUEUE, CONTROLLER_QUEUE_FLAGS);
    if (controllerQueue == -1) {
        logcImpl(3, "Control/Controller.c:1968", "errno = %s\n", strerror(errno));
        logcImpl(3, "Control/Controller.c:1969", "create manager msg queue fail\n");
    }
    controllerSyncQueue = msgget(CONTROLLER_SYNC_QUEUE, CONTROLLER_QUEUE_FLAGS);
    if (controllerSyncQueue == -1) {
        logcImpl(3, "Control/Controller.c:1974", "errno = %s\n", strerror(errno));
        logcImpl(3, "Control/Controller.c:1975", "create manager msg queue fail\n");
    }
    printObjectShm = SystemCmdShmOpen("/print_object_sem", "/print_object_shm", CONTROLLER_SHM_SIZE, 1);
    if (printObjectShm.status != 1)
        logcImpl(3, "Control/Controller.c:1980", "create print object shm fail\n");
    materialBoxShm = SystemCmdShmOpen("/materail_box_sem", "/materail_box_shm", CONTROLLER_SHM_SIZE, 1);
    if (materialBoxShm.status != 1)
        logcImpl(3, "Control/Controller.c:1986", "create material box shm fail\n");
    devMaintainShm = SystemCmdShmOpen("/dev_maintain_sem", "/dev_maintain_shm", CONTROLLER_SHM_SIZE, 1);
    if (devMaintainShm.status != 1)
        logcImpl(3, "Control/Controller.c:1991", "create dev maintain shm fail\n");
    ShareStateSetDeviceStatus(0);
    SaveFileInit();
    ShareStateSetGcodePath(FileManagerGetMntSDCARDPath());
    ShareStateSetUdiskPath(FileManagerGetMntExUDISKPath());
    PrintfManagerInit();
    ControllerFsmInit();
    AppModeAutoPrintInit();
    AppFuncModuleInit();
    AppPrintSetDevMode(CONTROLLER_MODE_IDLE);
    AppPrintSetDevState(DEV_STATE_IDLE);
    if (FaultCodeFilterManagerInit() != 0) {
        logcImpl(3, "Control/Controller.c:2018", "Failed to initialize fault code filter manager");
        return NULL;
    }
    logcImpl(1, "Control/Controller.c:2021", "Fault code filter manager initialized successfully");
    while (true) {
        ControllerDispatch();
        usleep(10000);
    }
    return NULL;
}

ManagerHandle *ControllerInit(void *arg)
{
    int ret;

    logcImpl(1, "Control/Controller.c:2040", "controller init");
    multicolor_init();
    GcodeManagerInit();
    ret = pthread_create(&controllerHandle.thread, NULL, ControllerThread, arg);
    if (ret != 0) {
        logcImpl(3, "Control/Controller.c:2048", "create pthread error!\n");
        return NULL;
    }
    controllerHandle.send = ControllerSend;
    return &controllerHandle;
}

int ControllerSend(void *msg, size_t len)
{
    int ret;

    if (controllerQueue == -1) {
        logcImpl(2, "Control/Controller.c:2066", "message queue or semaphore not created\n");
        return -1;
    }
    ret = msgsnd(controllerQueue, msg, len, IPC_NOWAIT);
    if (ret == -1)
        logcImpl(2, "Control/Controller.c:2073", "send msg fail, %s\n", strerror(errno));
    return ret;
}

int ControllerExceptionHandleSemPost(void)
{
    logcImpl(2, "Control/Controller.c:2086", "ControllerExceptionHandleSemPost");
    GcodeManagerStop();
    SystemCmdShmRelease(&printObjectShm);
    SystemCmdShmRelease(&materialBoxShm);
    SystemCmdShmRelease(&devMaintainShm);
    ShareStateShmRelease();
    return 0;
}

int ControllerWriteObjectShm(const char *text, size_t len)
{
    (void)len;
    return SystemCmdShmWrite(&printObjectShm, text, strlen(text));
}

int ControllerReadObjectShm(char *buf, int size)
{
    return SystemCmdShmRead(&printObjectShm, buf, size);
}

int ControllerWriteMaterialShm(const char *text, size_t len)
{
    (void)len;
    return SystemCmdShmWrite(&materialBoxShm, text, strlen(text));
}

int ControllerReadMaterialShm(char *buf, int size)
{
    return SystemCmdShmRead(&materialBoxShm, buf, size);
}

int ControllerWriteMaintainShm(const char *text, size_t len)
{
    (void)len;
    return SystemCmdShmWrite(&devMaintainShm, text, strlen(text));
}

int ControllerReadMaintainShm(char *buf, int size)
{
    return SystemCmdShmRead(&devMaintainShm, buf, size);
}

int ControllerReportPowerLossFile(const char *path)
{
    ShareStateSetRepoPlrStatus(1);
    ControllerSendPowerLossFile(NULL);
    json_object *values = json_object_new_array();
    json_object_array_add(values, json_object_new_string(path));
    char value[4096] = {0};
    strcat(value, json_object_to_json_string_ext(values, JSON_C_TO_STRING_NOSLASHESCAPE));
    json_object_put(values);
    AppPrintSetFault(115, "exist power loss file", value, 0);
    return 0;
}

/* An answer longer than the message's text runs over it. */
int ControllerSyncPost(char *json, int mtype)
{
    CmdSyncRecv_t msg = {0};
    size_t size;

    msg.mtype = mtype;
    strcat(msg.buf, json);
    size = strlen(json) + 1 + sizeof(msg.mtype);
    return msgsnd(controllerSyncQueue, &msg, size, IPC_NOWAIT);
}

ssize_t ControllerSyncRecv(void *buf, long mtype, int flags)
{
    return msgrcv(controllerSyncQueue, buf, sizeof(MsgFrame), mtype, flags);
}
