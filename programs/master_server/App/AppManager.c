/* The queue to app-server, the program that talks to the cloud and so to the phone app: turns its messages into commands
 * for the other managers and sends it states and answers. master-server 1.1.8.0's App/AppManager.c (0x1a8e8-0x251f4),
 * 1:1 reference in stock's function order. In stock's log a "Res" is a question, an "Ans" its answer. GPLv3. */
#define _GNU_SOURCE
#include "AppManager.h"

#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <unistd.h>

#include "Controller.h"
#include "DataTrackingActivation.h"
#include "FaultCodeFilterManager.h"
#include "FileManager.h"
#include "MasterServer.pb-c.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "PanelCommand.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "SystemServer.pb-c.h"
#include "UdpTestServer.h"
#include "UpgradeManager.h"
#include "logc.h"

enum { APP_QUEUE_IN = 0x010540eb, APP_QUEUE_OUT = 0x01054115, QUEUE_FLAGS = 0x3b6, PRINT_ID_MAX = 254 };

/* One setting of the control message named request: saved, and the result answered. */
#define SAVE_SETTING(field, number)                                                                                    \
    SystemConfigProto config = SYSTEM_CONFIG_PROTO__INIT;                                                              \
    config.has_##field = 1;                                                                                            \
    config.field = number;                                                                                             \
    int saved = SaveFileUpdateSystemConfig(&config);                                                                   \
    AppSendSettingAns(saved)

static int appQueueIn = -1;
static int appQueueOut = -1;
static ManagerHandle appHandle;

/* The update before the last start, kept until app-server asks for it. */
typedef struct {
    int state;
    char oldVersion[32];
} UpgradeReboot;
static UpgradeReboot upgradeReboot;

static int AppSend(void *msg, size_t len);
static int AppSendToServer(void *msg, size_t len);

static void AppOnServerTest(MsgFrame *msg)
{
    ServerTest *request = server_test__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:48", "unpack failed\n");
        return;
    }
    logcImpl(1, "App/AppManager.c:52", "dialogue = %s\n", request->dialogue);
    server_test__free_unpacked(request, NULL);
}

static void AppOnManagerTest(MsgFrame *msg)
{
    ManagerTest *request = manager_test__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:66", "unpack failed\n");
        return;
    }
    logcImpl(1, "App/AppManager.c:70", "dialogue = %s\n", request->dialogue);
    manager_test__free_unpacked(request, NULL);
}

static void AppAutoLevelAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:84", "unpack failed\n");
        return;
    }
    logcImpl(1, "App/AppManager.c:88", "print control file result = %d", request->result);
    ReportAutoLevelRes report = REPORT_AUTO_LEVEL_RES__INIT;
    report.has_result = 1;
    report.result = request->result;
    gcode_cmd_res__free_unpacked(request, NULL);
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 1128, report_auto_level_res, &report);
    AppSendToServer(&frame, size);
}

static void AppSendDeviceState(MsgFrame *msg)
{
    (void)msg;
    MSG_FRAME_EMPTY(MSG_ORIGIN_APP, 1109);
    AppSendToServer(&frame, size);
}

static void AppSendDelayImageReady(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 1003, msg);
    AppSendToServer(&frame, size);
}

static void AppSendUpgradeProgress(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 1001, msg);
    AppSendToServer(&frame, size);
}

static void AppSendPrintWork(MsgFrame *msg)
{
    (void)msg;
    PrintInfoJob job = ShareStateGetPrintInfo()->job;
    PrintWorkInfo info = PRINT_WORK_INFO__INIT;
    info.id = job.printId;
    info.filename.data = (uint8_t *)job.filePath;
    info.filename.len = strlen(job.filePath) + 1;
    info.printid.data = (uint8_t *)job.cloudPrintTaskId;
    info.printid.len = strlen(job.cloudPrintTaskId);
    if (job.gcodePrintId[0] != 0) {
        info.has_gcodeprintid = 1;
        info.gcodeprintid.data = (uint8_t *)job.gcodePrintId;
        info.gcodeprintid.len = strlen(job.gcodePrintId);
    }
    info.size = job.fileSize;
    info.ctime = job.fileTime;
    info.starttime = job.startTime;
    info.totaltime = job.printTime;
    info.consumables = (unsigned int)job.filamentLength;
    info.startway = job.startWay;
    info.thumbnail.data = (uint8_t *)job.thumbnailPath;
    info.thumbnail.len = strlen(job.thumbnailPath);
    info.photo.data = (uint8_t *)job.previewPath;
    info.photo.len = strlen(job.previewPath);
    info.startpixel = job.previewStartPixel;
    info.endpixel = job.previewEndPixel;
    info.modelheight = job.modelHeight;
    info.layerheight = job.layerHeight;
    info.software.data = (uint8_t *)job.software;
    info.software.len = strlen(job.software);
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 1004, print_work_info, &info);
    AppSendToServer(&frame, size);
}

static void AppGcodeListAns(MsgFrame *msg)
{
    GetGcodeFIleList *request = get_gcode_file_list__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:187", "unpack failed\n");
        return;
    }
    char *path = FileManagerGetTmpGcodeFileInfoPath();
    GetGcodeFIleList list = GET_GCODE_FILE_LIST__INIT;
    list.has_path = 1;
    list.path.data = (uint8_t *)path;
    list.path.len = strlen(path) + 1;
    list.has_type = request->has_type;
    list.type = request->type;
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 1111, get_gcode_file_list, &list);
    AppSendToServer(&frame, size);
    get_gcode_file_list__free_unpacked(request, NULL);
}

static void AppControlPrintAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:216", "unpack failed\n");
        return;
    }
    logcImpl(1, "App/AppManager.c:220", "print control file result = %d", request->result);
    AppControlPrint answer = APP_CONTROL_PRINT__INIT;
    if (request->result != 0) {
        answer.has_result = 1;
        answer.result = request->result;
    }
    gcode_cmd_res__free_unpacked(request, NULL);
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 1103, app_control_print, &answer);
    AppSendToServer(&frame, size);
}

static void AppSend1154(MsgFrame *msg)
{
    (void)msg;
    MSG_FRAME_EMPTY(MSG_ORIGIN_APP, 1154);
    AppSendToServer(&frame, size);
}

static void AppAiControlAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:251", "unpack failed\n");
        return;
    }
    logcImpl(1, "App/AppManager.c:255", "print control result = %d", request->result);
    AppControlPrint answer = APP_CONTROL_PRINT__INIT;
    answer.has_result = 1;
    answer.result = request->result;
    AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
    answer.aipre = &prefer;
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 1103, app_control_print, &answer);
    AppSendToServer(&frame, size);
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void AppRefreshMaterialAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:283", "unpack failed\n");
        return;
    }
    logcImpl(1, "App/AppManager.c:287", "print control result = %d", request->result);
    AppControlPrint answer = APP_CONTROL_PRINT__INIT;
    answer.has_result = 1;
    answer.result = request->result;
    RefreshRfidMaterial refresh = REFRESH_RFID_MATERIAL__INIT;
    answer.refreshmaterial = &refresh;
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 1103, app_control_print, &answer);
    AppSendToServer(&frame, size);
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void AppSendSettingAns(int result)
{
    logcImpl(1, "App/AppManager.c:312", "print control file result = %d", result);
    AppControlPrint answer = APP_CONTROL_PRINT__INIT;
    answer.has_result = 1;
    answer.result = result;
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 1103, app_control_print, &answer);
    AppSendToServer(&frame, size);
}

static void AppNozzlePositionAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:332", "unpack failed\n");
        return;
    }
    logcImpl(1, "App/AppManager.c:336", "get nozzle xyz local result = %d", request->result);
    if (request->result != 0 && request->has_resstr) {
        AxisPara *axes = axis_para__unpack(NULL, request->resstr.len, request->resstr.data);
        if (axes == NULL) {
            logcImpl(2, "App/AppManager.c:341", "unpack failed\n");
        }
        AxisPositionInfo position = AXIS_POSITION_INFO__INIT;
        position.x = axes->x;
        position.y = axes->y;
        position.z = axes->z;
        position.e = axes->e;
        MSG_FRAME_PACK(MSG_ORIGIN_APP, 1113, axis_position_info, &position);
        AppSendToServer(&frame, size);
        axis_para__free_unpacked(axes, NULL);
    }
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void AppGetDeviceUpgradeInfoRes(MsgFrame *msg)
{
    logcImpl(1, "App/AppManager.c:367", "App Get Device upgrade Info Res");
    DataTrackingActivationUpdateStart("ota");
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 1114, msg);
    AppSendToServer(&frame, size);
}

static void AppStartDeviceUpgradeRes(MsgFrame *msg)
{
    logcImpl(1, "App/AppManager.c:380", "App Start Device upgrade Res");
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 1116, msg);
    AppSendToServer(&frame, size);
}

static void AppCancelDeviceUpgradeRes(MsgFrame *msg)
{
    logcImpl(1, "App/AppManager.c:392", "App Start Device upgrade Res");
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 1118, msg);
    AppSendToServer(&frame, size);
}

static void AppUploadLocalVideoRes(MsgFrame *msg)
{
    logcImpl(1, "App/AppManager.c:404", "App upload local video Res");
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 1133, msg);
    AppSendToServer(&frame, size);
}

static void AppUpdateUserCxyInfoRes(MsgFrame *msg)
{
    logcImpl(1, "App/AppManager.c:416", "App update user cxy info Res");
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 1135, msg);
    AppSendToServer(&frame, size);
}

static void AppSystemResetToIotRes(MsgFrame *msg)
{
    logcImpl(1, "App/AppManager.c:428", "App System Reset To Iot Res");
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 1141, msg);
    AppSendToServer(&frame, size);
}

static void AppUploadLocalLogRes(MsgFrame *msg)
{
    logcImpl(1, "App/AppManager.c:440", "App upload local log Res");
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 1131, msg);
    AppSendToServer(&frame, size);
}

static void AppSendSystemConfig(MsgFrame *msg)
{
    (void)msg;
    MSG_FRAME_EMPTY(MSG_ORIGIN_APP, 1105);
    AppSendToServer(&frame, size);
}

static void AppSendUpdataPara(MsgFrame *msg)
{
    (void)msg;
    MSG_FRAME_EMPTY(MSG_ORIGIN_APP, 1107);
    AppSendToServer(&frame, size);
}

static void AppGetGcodeListReq(MsgFrame *msg)
{
    (void)msg;
    char *path = FileManagerGetMntSDCARDPath();
    GetGcodeFIleList list = GET_GCODE_FILE_LIST__INIT;
    list.has_path = 1;
    list.path.data = (uint8_t *)path;
    list.path.len = strlen(path) + 1;
    list.has_type = 1;
    list.type = 0;
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 6136, get_gcode_file_list, &list);
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
}

static void AppGetUdiskGcodeListReq(MsgFrame *msg)
{
    (void)msg;
    char *path = FileManagerGetMntExUDISKPath();
    GetGcodeFIleList list = GET_GCODE_FILE_LIST__INIT;
    list.has_path = 1;
    list.path.data = (uint8_t *)path;
    list.path.len = strlen(path) + 1;
    list.has_type = 1;
    list.type = 1;
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 6136, get_gcode_file_list, &list);
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
}

static void AppGetNozzlePositionReq(MsgFrame *msg)
{
    (void)msg;
    GcodeCmd cmd = GCODE_CMD__INIT;
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 6142, gcode_cmd, &cmd);
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
}

static void AppGetDeviceUpgradeInfoAns(MsgFrame *msg)
{
    UpgradeInfoList *request = upgrade_info_list__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:540", "unpack failed\n");
        return;
    }
    bool found = false;
    for (int i = 0; (size_t)i < request->n_ota; i++) {
        UpgradeInfo *upgrade = request->ota[i];
        if (upgrade == NULL) {
            continue;
        }
        logcImpl(1, "App/AppManager.c:550", "devicetype = %d", upgrade->devicetype);
        if (upgrade->has_version) {
            found = true;
            logcImpl(1, "App/AppManager.c:554", "get upgrade version = %s", upgrade->version.data);
        }
        if (upgrade->has_url) {
            logcImpl(1, "App/AppManager.c:556", "get upgrade download url = %s", upgrade->url.data);
        }
    }
    DataTrackingActivationUpdateResult(found);
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 6509, msg);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
    upgrade_info_list__free_unpacked(request, NULL);
}

static void AppStartDeviceUpgradeAns(MsgFrame *msg)
{
    GeneralRes *request = general_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:577", "unpack failed\n");
        return;
    }
    logcImpl(1, "App/AppManager.c:581", "start device upgrade result = %d", request->result);
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 6511, msg);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    general_res__free_unpacked(request, NULL);
}

static void AppCancelDeviceUpgradeAns(MsgFrame *msg)
{
    GeneralRes *request = general_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:598", "unpack failed\n");
        return;
    }
    logcImpl(1, "App/AppManager.c:602", "cancel device upgrade result = %d", request->result);
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 6513, msg);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    general_res__free_unpacked(request, NULL);
}

static void AppUploadLocalLogAns(MsgFrame *msg)
{
    MutableTypeData *request = mutable_type_data__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:619", "unpack failed\n");
        return;
    }
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 6523, msg);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    mutable_type_data__free_unpacked(request, NULL);
}

static void AppUploadLocalVideoAns(MsgFrame *msg)
{
    GeneralRes *request = general_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:638", "unpack failed\n");
        return;
    }
    logcImpl(1, "App/AppManager.c:642", "app upload local video result = %d", request->result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = request->result;
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 6521, gcode_cmd_res, &res);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    general_res__free_unpacked(request, NULL);
}

static void AppUpdateUserCxyInfoAns(MsgFrame *msg)
{
    GeneralRes *request = general_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:663", "unpack failed\n");
        return;
    }
    logcImpl(1, "App/AppManager.c:667", "app get user info result = %d", request->result);
    if (request->result != 0) {
        DataTrackingActivationUser();
    }
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 6525, msg);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    general_res__free_unpacked(request, NULL);
}

static void AppSystemResetToIotAns(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 6527, msg);
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
}

static void AppGetPrintId(MsgFrame *msg)
{
    if (msg->len != 0 && msg->len <= PRINT_ID_MAX) {
        PrintInfoJob *job = &ShareStateGetPrintInfo()->job;
        size_t length = msg->len;
        if (length > PRINT_ID_MAX) {
            length = PRINT_ID_MAX;
        }
        memcpy(job->cloudPrintTaskId, msg->data, length);
        job->cloudPrintTaskId[length] = 0;
        ControllerSaveWorkInfo();
        logcImpl(1, "App/AppManager.c:699", "AppGetPrintId writeback printId len=%zu", length);
    }
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 6533, msg);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
}

static void AppOnUpgradeProgress(MsgFrame *msg)
{
    UpgradeInfoList *request = upgrade_info_list__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:716", "unpack failed\n");
        return;
    }
    for (int i = 0; (size_t)i < request->n_ota; i++) {
        UpgradeInfo *upgrade = request->ota[i];
        if (upgrade == NULL) {
            continue;
        }
        logcImpl(1, "App/AppManager.c:724", "devicetype = %d", upgrade->devicetype);
        logcImpl(1, "App/AppManager.c:725", "get upgrade download progress = %d", upgrade->progress);
    }
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 5010, msg);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
    upgrade_info_list__free_unpacked(request, NULL);
}

static void AppUpgradeDownloaded(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 6510, msg);
    MSG_SEND(MSG_ORIGIN_UPGRADE, frame, size);
}

static void AppSyncMqttState(MsgFrame *msg)
{
    MutableTypeData *request = mutable_type_data__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:755", "unpack failed\n");
        return;
    }
    if (request->has_int_v) {
        logcImpl(1, "App/AppManager.c:761", "sync mqtt connect state = %d", request->int_v);
        ShareStateSetMqttState(request->int_v);
    }
    mutable_type_data__free_unpacked(request, NULL);
}

static void AppOnDownload(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 5021, msg);
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
}

static void AppOnUploadLogState(MsgFrame *msg)
{
    ExportLogState *request = export_log_state__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:788", "unpack failed\n");
        return;
    }
    logcImpl(1, "App/AppManager.c:792", "upload log, state = %d, progress = %d\n", request->state, request->progress);
    ShareStateSetExportLogState(request->state);
    ShareStateSetExportLogProgress(request->progress);
    export_log_state__free_unpacked(request, NULL);
}

static void AppControlPrintReq(MsgFrame *msg)
{
    AppControlPrint *request = app_control_print__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:809", "unpack failed\n");
        return;
    }
    ProcessTriEndMessageForFilter(msg);
    if (request->has_print) {
        logcImpl(1, "App/AppManager.c:817", "app control start print local gcode");
        logcImpl(1, "App/AppManager.c:818", "file name = %s\n", request->print.data);
        MutableTypeData value = MUTABLE_TYPE_DATA__INIT;
        value.has_bytes_v = 1;
        value.bytes_v.data = request->print.data;
        value.bytes_v.len = request->print.len;
        if (request->has_printid) {
            value.has_extension = 1;
            value.extension.data = request->printid.data;
            value.extension.len = request->printid.len;
            logcImpl(1, "App/AppManager.c:827", "app control start print with printId len=%zu", request->printid.len);
        }
        MSG_FRAME_PACK(MSG_ORIGIN_APP, 6002, mutable_type_data, &value);
        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    }
    if (request->has_pause) {
        logcImpl(1, "App/AppManager.c:838", "app control paue/resume print local gcode, paue/resume = %d\n",
                 request->pause);
        PANEL_CHOICE(MSG_ORIGIN_APP, request->pause, 6006, 6008);
    }
    if (request->has_stop) {
        logcImpl(1, "App/AppManager.c:855", "app control stop print local gcode, stop = %d\n", request->stop);
        if (request->stop != 0) {
            GcodeCmd cmd = GCODE_CMD__INIT;
            MSG_FRAME_PACK(MSG_ORIGIN_APP, 6010, gcode_cmd, &cmd);
            MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
        }
    }
    if (request->fan != NULL) {
        logcImpl(1, "App/AppManager.c:867", "app control fan\n");
        PANEL_MESSAGE(MSG_ORIGIN_APP, 6018, multi_fan, request->fan);
    }
    if (request->nozzletemp != NULL) {
        logcImpl(1, "App/AppManager.c:876", "app control nozzle temp\n");
        PANEL_MESSAGE(MSG_ORIGIN_APP, 6044, extruder, request->nozzletemp);
    }
    if (request->chambertargettemp != NULL) {
        logcImpl(1, "App/AppManager.c:886", "app set chamber  temp");
        PANEL_MESSAGE(MSG_ORIGIN_APP, 6114, chamber, request->chambertargettemp);
    }
    if (request->bedtemp != NULL) {
        logcImpl(1, "App/AppManager.c:896", "app control bed temp\n");
        PANEL_MESSAGE(MSG_ORIGIN_APP, 6046, heater_bed, request->bedtemp);
    }
    if (request->has_powerloss) {
        logcImpl(1, "App/AppManager.c:905", "app control power loss, value = %d\n", request->powerloss);
        PANEL_CHOICE(MSG_ORIGIN_APP, request->powerloss, 6500, 6502);
    }
    if (request->has_autohome) {
        logcImpl(1, "App/AppManager.c:924", "app control autohome, value = %d\n", request->autohome);
        if (request->autohome == 0) {
            GcodeCmd cmd = GCODE_CMD__INIT;
            cmd.has_cmdstr = 1;
            cmd.cmdstr.data = (uint8_t *)"";
            cmd.cmdstr.len = 0;
            MSG_FRAME_PACK(MSG_ORIGIN_APP, 6012, gcode_cmd, &cmd);
            MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
        }
    }
    if (request->has_setposition) {
        logcImpl(1, "App/AppManager.c:941", "app control setPosition, value = %s\n", request->setposition.data);
        PANEL_TEXT(MSG_ORIGIN_APP, 6014, request->setposition);
    }
    if (request->has_setfeedratepct) {
        logcImpl(1, "App/AppManager.c:955", "app control setFeedratePct, value = %d\n", request->setfeedratepct.data);
        PANEL_TEXT(MSG_ORIGIN_APP, 6052, request->setfeedratepct);
    }
    if (request->has_setflowratepct) {
        logcImpl(1, "App/AppManager.c:969", "app control setFlowratePct, value = %d\n", request->setflowratepct.data);
        PANEL_TEXT(MSG_ORIGIN_APP, 6054, request->setflowratepct);
    }
    if (request->has_gcodecmd) {
        logcImpl(1, "App/AppManager.c:983", "app control gcodeCmd, value = %d\n", request->gcodecmd.data);
        PANEL_TEXT(MSG_ORIGIN_APP, 6084, request->gcodecmd);
    }
    if (request->has_videoelapse) {
        logcImpl(1, "App/AppManager.c:997", "app control videoElapse, value = %d\n", request->videoelapse);
        DelayImagePrefer prefer = DELAY_IMAGE_PREFER__INIT;
        prefer.has_sw = 1;
        prefer.sw = request->videoelapse;
        int saved = SaveFileSetDelayImagePrefer(&prefer);
        AppSendSettingAns(saved);
    }
    if (request->has_nozzlemovesnapshot) {
        logcImpl(1, "App/AppManager.c:1009", "app control has_nozzleMoveSnapshot, value = %d\n",
                 request->nozzlemovesnapshot);
        DelayImagePrefer prefer = DELAY_IMAGE_PREFER__INIT;
        prefer.has_location = 1;
        prefer.location = request->nozzlemovesnapshot;
        int saved = SaveFileSetDelayImagePrefer(&prefer);
        AppSendSettingAns(saved);
    }
    if (request->has_powerlossswitch) {
        logcImpl(1, "App/AppManager.c:1021", "app control power loss, value = %d\n", request->powerlossswitch);
        PowerLossPrefer prefer = POWER_LOSS_PREFER__INIT;
        prefer.has_sw = 1;
        prefer.sw = request->powerlossswitch;
        int saved = SaveFileSetPowerLossPrefer(&prefer);
        AppSendSettingAns(saved);
    }
    if (request->aipre != NULL) {
        logcImpl(1, "App/AppManager.c:1033", "app control ai control\n");
        int saved = SaveFileSetAiControlPrefer(request->aipre);
        AppSendSettingAns(saved);
    }
    if (request->has_lightsw) {
        logcImpl(1, "App/AppManager.c:1041", "app control led, value = %d\n", request->lightsw);
        SystemConfigProto config = SYSTEM_CONFIG_PROTO__INIT;
        config.has_light_sw = 1;
        config.light_sw = request->lightsw;
        int saved = SaveFileUpdateSystemConfig(&config);
        SmartLedUserSetLightState(request->lightsw);
        AppSendSettingAns(saved);
    }
    if (request->has_smartlightsw) {
        logcImpl(1, "App/AppManager.c:1052", "app control smart led, value = %d\n", request->smartlightsw);
        SAVE_SETTING(smart_light_sw, request->smartlightsw);
    }
    if (request->has_darkupgradesw) {
        logcImpl(1, "App/AppManager.c:1062", "app control dark upgrade, value = %d\n", request->darkupgradesw);
        SAVE_SETTING(dark_upgrade_sw, request->darkupgradesw);
    }
    if (request->has_hotbedwaitsw) {
        logcImpl(1, "App/AppManager.c:1072", "app control hotbed wait, value = %d\n", request->hotbedwaitsw);
        SAVE_SETTING(hotbed_wait_sw, request->hotbedwaitsw);
    }
    if (request->has_enableselftest) {
        logcImpl(1, "App/AppManager.c:1082", "app control enableSelfTest, value = %d\n", request->enableselftest);
        SAVE_SETTING(enableselftest, request->enableselftest);
    }
    if (request->has_autoleveling) {
        logcImpl(1, "App/AppManager.c:1092", "app set auto level");
        PANEL_NUMBER(MSG_ORIGIN_APP, 6026, request->autoleveling);
    }
    if (request->has_chatteringopt) {
        logcImpl(1, "App/AppManager.c:1106", "app set resonance test = %d", request->chatteringopt);
        char axis[16] = {0};
        if (request->chatteringopt == 1) {
            GcodeCmd cmd = GCODE_CMD__INIT;
            cmd.has_cmdstr = 1;
            cmd.cmdstr.data = (uint8_t *)axis;
            cmd.cmdstr.len = strlen(axis);
            MSG_FRAME_PACK(MSG_ORIGIN_APP, 6092, gcode_cmd, &cmd);
            MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
        }
    }
    if (request->has_belttension) {
        logcImpl(1, "App/AppManager.c:1123", "app set belt tension = %s", request->belttension.data);
        PANEL_TEXT(MSG_ORIGIN_APP, 6122, request->belttension);
    }
    if (request->has_cuttercalibrate) {
        logcImpl(1, "App/AppManager.c:1137", "app set cutter calibrate = %s", request->cuttercalibrate.data);
        PANEL_TEXT(MSG_ORIGIN_APP, 6124, request->cuttercalibrate);
    }
    if (request->has_retrymaterialbox) {
        logcImpl(1, "App/AppManager.c:1151", "app set retry material box");
        PANEL_TEXT(MSG_ORIGIN_APP, 6126, request->retrymaterialbox);
    }
    if (request->has_clearmaterialbox) {
        logcImpl(1, "App/AppManager.c:1165", "app set clear material box");
        PANEL_TEXT(MSG_ORIGIN_APP, 6128, request->clearmaterialbox);
    }
    if (request->has_retrymotor) {
        logcImpl(1, "App/AppManager.c:1179", "app set retry motor");
        PANEL_TEXT(MSG_ORIGIN_APP, 6130, request->retrymotor);
    }
    if (request->loadmaterial != NULL) {
        logcImpl(1, "App/AppManager.c:1193", "app set load material");
        PANEL_MESSAGE(MSG_ORIGIN_APP, 6096, load_quit_material, request->loadmaterial);
    }
    if (request->quitmaterial != NULL) {
        logcImpl(1, "App/AppManager.c:1202", "app set quit material");
        PANEL_MESSAGE(MSG_ORIGIN_APP, 6098, load_quit_material, request->quitmaterial);
    }
    if (request->loadmulticolormaterial != NULL) {
        logcImpl(1, "App/AppManager.c:1211", "app set load multicolor material");
        PANEL_MESSAGE(MSG_ORIGIN_APP, 6116, load_quit_material, request->loadmulticolormaterial);
    }
    if (request->quitmulticolormaterial != NULL) {
        logcImpl(1, "App/AppManager.c:1220", "app set quit multicolor material");
        PANEL_MESSAGE(MSG_ORIGIN_APP, 6118, load_quit_material, request->quitmulticolormaterial);
    }
    if (request->has_speedmode) {
        logcImpl(1, "App/AppManager.c:1229", "app set speedmode test = %d", request->speedmode);
        PANEL_NUMBER(MSG_ORIGIN_APP, 6094, request->speedmode);
    }
    if (request->has_clearfaultcode) {
        logcImpl(1, "App/AppManager.c:1243", "app clear fault code = %d", request->clearfaultcode);
        DeviceStateFault none = {0};
        ShareStateSetFault(none);
        AppControlPrint answer = APP_CONTROL_PRINT__INIT;
        answer.has_clearfaultcode = 1;
        MSG_FRAME_PACK(MSG_ORIGIN_APP, 1103, app_control_print, &answer);
        AppSendToServer(&frame, size);
    }
    if (request->has_sethostname) {
        logcImpl(1, "App/AppManager.c:1258", "app control hostname: %s\n", request->sethostname.data);
        SystemConfigProto config = SYSTEM_CONFIG_PROTO__INIT;
        config.has_host_name = 1;
        config.host_name.data = request->sethostname.data;
        config.host_name.len = request->sethostname.len;
        int saved = SaveFileUpdateSystemConfig(&config);
        AppSendSettingAns(saved);
    }
    if (request->has_setdevicename) {
        logcImpl(1, "App/AppManager.c:1269", "app control setdevicename: %s\n", request->setdevicename.data);
        SystemConfigProto config = SYSTEM_CONFIG_PROTO__INIT;
        config.has_device_name = 1;
        config.device_name.data = request->setdevicename.data;
        config.device_name.len = request->setdevicename.len;
        int saved = SaveFileUpdateSystemConfig(&config);
        AppSendSettingAns(saved);
    }
    if (request->has_multicolorautomatch) {
        logcImpl(1, "App/AppManager.c:1281", "app control multicolor match = %s", request->multicolorautomatch.data);
        PANEL_TEXT(MSG_ORIGIN_APP, 8500, request->multicolorautomatch);
    }
    if (request->modifymaterial != NULL) {
        logcImpl(1, "App/AppManager.c:1296", "app modify material info");
        PANEL_MESSAGE(MSG_ORIGIN_APP, 8509, mutable_type_data, request->modifymaterial);
    }
    if (request->refreshmaterial != NULL) {
        logcImpl(1, "App/AppManager.c:1306", "app set refresh material");
        PANEL_MESSAGE(MSG_ORIGIN_APP, 6120, refresh_rfid_material, request->refreshmaterial);
    }
    if (request->materialboxconfig != NULL) {
        logcImpl(1, "App/AppManager.c:1315", "app manager receive material box config");
        MaterialBoxConfig *config = request->materialboxconfig;
        PANEL_MESSAGE(MSG_ORIGIN_APP, 8514, material_box_config, config);
    }
    if (request->has_enablecfs) {
        logcImpl(1, "App/AppManager.c:1327", "app set CFS print = %d", request->enablecfs);
        PANEL_NUMBER(MSG_ORIGIN_APP, 8511, request->enablecfs);
    }
    if (request->excludeobject != NULL) {
        logcImpl(1, "App/AppManager.c:1340", "app set exclude object");
        PANEL_MESSAGE(MSG_ORIGIN_APP, 6104, mutable_type_data, request->excludeobject);
    }
    if (request->dryboxproc != NULL) {
        logcImpl(1, "App/AppManager.c:1349", "app set dry box proc");
        PANEL_MESSAGE(MSG_ORIGIN_APP, 6110, dry_box, request->dryboxproc);
    }
    app_control_print__free_unpacked(request, NULL);
}

static void AppSendDelayImagePrefer(MsgFrame *msg)
{
    (void)msg;
    DelayImagePrefer prefer = DELAY_IMAGE_PREFER__INIT;
    SaveFileGetDelayImagePrefer(&prefer);
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 1121, delay_image_prefer, &prefer);
    AppSendToServer(&frame, size);
}

static void AppSendPowerLossPrefer(MsgFrame *msg)
{
    (void)msg;
    PowerLossPrefer prefer = POWER_LOSS_PREFER__INIT;
    SaveFileGetPowerLossPrefer(&prefer);
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 1123, power_loss_prefer, &prefer);
    AppSendToServer(&frame, size);
}

static void AppSendAiControlPrefer(MsgFrame *msg)
{
    (void)msg;
    AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
    SaveFileGetAiControlPrefer(&prefer);
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 1125, ai_control_prefer, &prefer);
    AppSendToServer(&frame, size);
}

static void AppKeepUpgradeReboot(MsgFrame *msg)
{
    UpgradeRebootSync *request = upgrade_reboot_sync__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:1419", "unpack failed\n");
        return;
    }
    upgradeReboot.state = request->state;
    memcpy(upgradeReboot.oldVersion, request->oldversion.data, request->oldversion.len);
    logcImpl(1, "App/AppManager.c:1426", "state = %d, oldVer = %s\n", upgradeReboot.state, upgradeReboot.oldVersion);
    upgrade_reboot_sync__free_unpacked(request, NULL);
}

static void AppSendUpgradeReboot(MsgFrame *msg)
{
    (void)msg;
    UpgradeRebootSync reboot = UPGRADE_REBOOT_SYNC__INIT;
    reboot.state = upgradeReboot.state;
    reboot.oldversion.data = (uint8_t *)upgradeReboot.oldVersion;
    reboot.oldversion.len = strlen(upgradeReboot.oldVersion);
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 1002, upgrade_reboot_sync, &reboot);
    AppSendToServer(&frame, size);
    upgradeReboot = (UpgradeReboot){0};
}

static void AppSendPrintObjects(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 1144, msg);
    AppSendToServer(&frame, size);
}

static void AppSendMaterialBox(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 1148, msg);
    AppSendToServer(&frame, size);
}

static void AppSendMaintain(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 1146, msg);
    AppSendToServer(&frame, size);
}

static void AppSendMaterialInfo(MsgFrame *msg)
{
    logcImpl(1, "App/AppManager.c:1487", "sync modify material info");
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 1149, msg);
    AppSendToServer(&frame, size);
}

static void AppGetWifiInfoReq(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 8106, msg);
    MSG_SEND(MSG_ORIGIN_WIFI, frame, size);
}

static void AppFileControlReq(MsgFrame *msg)
{
    FileControl *request = file_control__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:1513", "unpack failed\n");
        return;
    }
    int command = 0;
    char file[256] = {0};
    char printId[256] = {0};
    char param[256] = {0};
    if (request->has_cmd) {
        command = request->cmd;
    }
    if (request->has_file) {
        strncpy(file, (char *)request->file.data, request->file.len >= 255 ? 255 : request->file.len);
    }
    if (request->has_printid) {
        strncpy(printId, (char *)request->printid.data, request->printid.len >= 255 ? 255 : request->printid.len);
    }
    if (request->has_param1) {
        strncpy(param, (char *)request->param1.data, request->param1.len >= 255 ? 255 : request->param1.len);
    }
    int result = SaveFileModifyDelayImageInfo(command, file, printId, param);
    GeneralRes res = GENERAL_RES__INIT;
    res.result = result;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1140, general_res, &res);
    AppSendToServer(&frame, size);
    file_control__free_unpacked(request, NULL);
}

static void AppSendAutoLevelPoint(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_APP, 1128, msg);
    AppSendToServer(&frame, size);
}

static void AppResonanceTestAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:1560", "unpack failed\n");
        return;
    }
    logcImpl(1, "App/AppManager.c:1563", "Print  result = %d", request->result);
    GeneralRes res = GENERAL_RES__INIT;
    res.result = request->result;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1129, general_res, &res);
    AppSendToServer(&frame, size);
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void AppBeltTensionAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:1584", "unpack failed\n");
        return;
    }
    logcImpl(1, "App/AppManager.c:1587", "Print  result = %d", request->result);
    GeneralRes res = GENERAL_RES__INIT;
    res.result = request->result;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1130, general_res, &res);
    AppSendToServer(&frame, size);
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void AppWifiInfoAns(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_APP_SERVER, 1138, msg);
    AppSendToServer(&frame, size);
}

static void AppGetMaterialBoxConfigRes(MsgFrame *msg)
{
    (void)msg;
    ShareMaterialBoxConfig config = ShareStateGetUpdataPara().materialBoxConfig;
    MaterialBoxConfig answer = MATERIAL_BOX_CONFIG__INIT;
    answer.has_filament_detect = 1;
    answer.filament_detect = config.filamentDetect;
    answer.has_filament_check_on_start = 1;
    answer.filament_check_on_start = config.filamentCheckOnStart;
    answer.has_filament_capacity_update = 1;
    answer.filament_capacity_update = config.filamentCapacityUpdate;
    answer.has_filament_auto_refill = 1;
    answer.filament_auto_refill = config.filamentAutoRefill;
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 1151, material_box_config, &answer);
    AppSendToServer(&frame, size);
}

static void AppSyncMaterialDatabseRes(MsgFrame *msg)
{
    (void)msg;
    logcImpl(1, "App/AppManager.c:1642", "AppSyncMaterialDatabseRes");
    MSG_FRAME_EMPTY(MSG_ORIGIN_APP, 8507);
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
}

static void AppOn1153(MsgFrame *msg)
{
    (void)msg;
    MSG_FRAME_EMPTY(MSG_ORIGIN_APP, 6530);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
}

static void AppSetMaterialBoxConfigAns(MsgFrame *msg)
{
    logcImpl(1, "App/AppManager.c:1665", "%s", __func__);
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "App/AppManager.c:1668", "unpack failed\n");
        return;
    }
    WebControlPrint answer = WEB_CONTROL_PRINT__INIT;
    answer.has_result = 1;
    answer.result = request->result;
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 1103, web_control_print, &answer);
    AppSendToServer(&frame, size);
}

static void AppDispatch(void)
{
    MsgFrame msg;
    ssize_t size = msgrcv(appQueueIn, &msg, sizeof(msg), 0, 0);
    if (size > 0) {
        if (msg.cmd != 5009 && msg.cmd != 5002 && msg.cmd != 6087 && msg.cmd != 8506 && msg.cmd != 5023) {
            logcImpl(1, "App/AppManager.c:1700", "package len = %ld, origin %d, cmd %d, message len %ld", size,
                     msg.origin, msg.cmd, msg.len);
        }
        switch ((unsigned int)msg.cmd) {
        case 1001:
            AppOnUpgradeProgress(&msg);
            break;
        case 1005:
            AppUpgradeDownloaded(&msg);
            break;
        case 1006:
            AppSyncMqttState(&msg);
            break;
        case 1007:
            AppOnDownload(&msg);
            break;
        case 1008:
            AppOnUploadLogState(&msg);
            break;
        case 1102:
            AppControlPrintReq(&msg);
            break;
        case 1104:
            AppSendSystemConfig(&msg);
            break;
        case 1106:
            AppSendUpdataPara(&msg);
            break;
        case 1126:
            AppGetUdiskGcodeListReq(&msg);
            break;
        case 1110:
            AppGetGcodeListReq(&msg);
            break;
        case 1112:
            AppGetNozzlePositionReq(&msg);
            break;
        case 1143:
            AppSendPrintObjects(&msg);
            break;
        case 1147:
            AppSendMaterialBox(&msg);
            break;
        case 1145:
            AppSendMaintain(&msg);
            break;
        case 1115:
            AppGetDeviceUpgradeInfoAns(&msg);
            break;
        case 1117:
            AppStartDeviceUpgradeAns(&msg);
            break;
        case 1119:
            AppCancelDeviceUpgradeAns(&msg);
            break;
        case 1132:
            AppUploadLocalLogAns(&msg);
            break;
        case 1134:
            AppUploadLocalVideoAns(&msg);
            break;
        case 1136:
            AppUpdateUserCxyInfoAns(&msg);
            break;
        case 1142:
            AppSystemResetToIotAns(&msg);
            break;
        case 1155:
            AppGetPrintId(&msg);
            break;
        case 1002:
            AppSendUpgradeReboot(&msg);
            break;
        case 5001:
            AppSendSystemConfig(&msg);
            break;
        case 5002:
            AppSendUpdataPara(&msg);
            break;
        case 5015:
            AppSendDelayImagePrefer(&msg);
            break;
        case 5018:
            AppSendPowerLossPrefer(&msg);
            break;
        case 5019:
            AppSendAiControlPrefer(&msg);
            break;
        case 5022:
            AppKeepUpgradeReboot(&msg);
            break;
        case 5023:
            AppSendPrintObjects(&msg);
            break;
        case 8506:
            AppSendMaterialBox(&msg);
            break;
        case 5024:
            AppSendMaintain(&msg);
            break;
        case 6144:
            AppGcodeListAns(&msg);
            break;
        case 6001:
            AppControlPrintAns(&msg);
            break;
        case 6003:
            AppControlPrintAns(&msg);
            break;
        case 6007:
            AppControlPrintAns(&msg);
            break;
        case 6009:
            AppControlPrintAns(&msg);
            break;
        case 6011:
            AppControlPrintAns(&msg);
            break;
        case 6501:
            AppControlPrintAns(&msg);
            break;
        case 6503:
            AppControlPrintAns(&msg);
            break;
        case 6019:
            AppControlPrintAns(&msg);
            break;
        case 6021:
            AppControlPrintAns(&msg);
            break;
        case 6045:
            AppControlPrintAns(&msg);
            break;
        case 6047:
            AppControlPrintAns(&msg);
            break;
        case 6143:
            AppNozzlePositionAns(&msg);
            break;
        case 6013:
            AppControlPrintAns(&msg);
            break;
        case 6015:
            AppControlPrintAns(&msg);
            break;
        case 6053:
            AppControlPrintAns(&msg);
            break;
        case 6055:
            AppControlPrintAns(&msg);
            break;
        case 6085:
            AppControlPrintAns(&msg);
            break;
        case 6097:
            AppControlPrintAns(&msg);
            break;
        case 6099:
            AppControlPrintAns(&msg);
            break;
        case 6095:
            AppControlPrintAns(&msg);
            break;
        case 8508:
            AppSendMaterialInfo(&msg);
            break;
        case 6508:
            AppGetDeviceUpgradeInfoRes(&msg);
            break;
        case 6510:
            AppStartDeviceUpgradeRes(&msg);
            break;
        case 6512:
            AppCancelDeviceUpgradeRes(&msg);
            break;
        case 6520:
            AppUploadLocalVideoRes(&msg);
            break;
        case 6522:
            AppUploadLocalLogRes(&msg);
            break;
        case 6524:
            AppUpdateUserCxyInfoRes(&msg);
            break;
        case 6526:
            AppSystemResetToIotRes(&msg);
            break;
        case 1101:
            AppOnServerTest(&msg);
            break;
        case 5000:
            AppOnManagerTest(&msg);
            break;
        case 5009:
            AppSendDeviceState(&msg);
            break;
        case 5012:
            AppSendDelayImageReady(&msg);
            break;
        case 5010:
            AppSendUpgradeProgress(&msg);
            break;
        case 5011:
            AppSendPrintWork(&msg);
            break;
        case 5014:
            AppSendAutoLevelPoint(&msg);
            break;
        case 6093:
            AppResonanceTestAns(&msg);
            break;
        case 6123:
            AppBeltTensionAns(&msg);
            break;
        case 6125:
            AppControlPrintAns(&msg);
            break;
        case 6127:
            AppControlPrintAns(&msg);
            break;
        case 6129:
            AppControlPrintAns(&msg);
            break;
        case 6131:
            AppControlPrintAns(&msg);
            break;
        case 8107:
            AppWifiInfoAns(&msg);
            break;
        case 6027:
            AppAutoLevelAns(&msg);
            break;
        case 1108:
            AppSendDeviceState(&msg);
            break;
        case 1120:
            AppSendDelayImagePrefer(&msg);
            break;
        case 1122:
            AppSendPowerLossPrefer(&msg);
            break;
        case 1124:
            AppSendAiControlPrefer(&msg);
            break;
        case 1137:
            AppGetWifiInfoReq(&msg);
            break;
        case 1139:
            AppFileControlReq(&msg);
            break;
        case 6117:
            AppControlPrintAns(&msg);
            break;
        case 6119:
            AppControlPrintAns(&msg);
            break;
        case 6121:
            AppRefreshMaterialAns(&msg);
            break;
        case 8513:
            AppGetMaterialBoxConfigRes(&msg);
            break;
        case 1150:
            AppGetMaterialBoxConfigRes(&msg);
            break;
        case 1152:
            AppSyncMaterialDatabseRes(&msg);
            break;
        case 8515:
            AppSetMaterialBoxConfigAns(&msg);
            break;
        case 8512:
            AppControlPrintAns(&msg);
            break;
        case 6133:
            AppAiControlAns(&msg);
            break;
        case 8510:
            AppControlPrintAns(&msg);
            break;
        case 6135:
            AppControlPrintAns(&msg);
            break;
        case 1153:
            AppOn1153(&msg);
            break;
        case 6532:
            AppSend1154(&msg);
            break;
        default:
            logcImpl(2, "App/AppManager.c:1809", "msg cmd file !!! origin %d, cmd %d\n", msg.origin, msg.cmd);
            break;
        }
    }
}

static void AppEmptyQueue(void)
{
    MsgFrame msg;
    ssize_t size;
    while (1) {
        size = msgrcv(appQueueIn, &msg, sizeof(msg), 0, IPC_NOWAIT);
        if (size == -1) {
            logcImpl(1, "App/AppManager.c:1829", "The message queue has been emptied");
            break;
        }
    }
}

static void *AppThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "appManager");
    appQueueIn = msgget(APP_QUEUE_IN, QUEUE_FLAGS);
    if (appQueueIn == -1) {
        logcImpl(3, "App/AppManager.c:1848", "errno = %s\n", strerror(errno));
        logcImpl(3, "App/AppManager.c:1849", "create manager msg queue fail\n");
    }
    appQueueOut = msgget(APP_QUEUE_OUT, QUEUE_FLAGS);
    if (appQueueOut == -1) {
        logcImpl(3, "App/AppManager.c:1854", "errno = %s\n", strerror(errno));
        logcImpl(3, "App/AppManager.c:1855", "create manager msg queue fail\n");
    }
    AppEmptyQueue();
    while (1) {
        AppDispatch();
        usleep(10000);
    }
    return NULL;
}

ManagerHandle *AppManagerInit(void *arg)
{
    logcImpl(1, "App/AppManager.c:1877", "app manager init");
    UdpTestServerInit();
    int ret = pthread_create(&appHandle.thread, NULL, AppThread, arg);
    if (ret != 0) {
        logcImpl(3, "App/AppManager.c:1885", "create pthread error!\n");
        return NULL;
    }
    appHandle.send = AppSend;
    return &appHandle;
}

static int AppSend(void *msg, size_t len)
{
    if (appQueueIn == -1) {
        logcImpl(2, "App/AppManager.c:1903", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(appQueueIn, msg, len, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "App/AppManager.c:1910", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

static int AppSendToServer(void *msg, size_t len)
{
    if (appQueueOut == -1) {
        logcImpl(2, "App/AppManager.c:1926", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(appQueueOut, msg, len, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "App/AppManager.c:1933", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

int AppManagerExceptionHandleSemPost(void)
{
    return 0;
}
