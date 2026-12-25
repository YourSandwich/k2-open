/* The queue to web-server, the program behind the page on the local network: turns its messages into commands for the
 * other managers and sends it states and answers. master-server 1.1.8.0's Web/WebManager.c (0x11d288-0x127f64),
 * 1:1 reference in stock's function order. In stock's log a "Res" is a question, an "Ans" its answer. GPLv3. */
#define _GNU_SOURCE
#include "WebManager.h"

#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <unistd.h>

#include "FaultCodeFilterManager.h"
#include "FileManager.h"
#include "MasterServer.pb-c.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "PanelCommand.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "SystemServer.pb-c.h"
#include "logc.h"

enum { WEB_QUEUE_IN = 0x010540ed, WEB_QUEUE_OUT = 0x01054116, QUEUE_FLAGS = 0x3b6, MODEL_FOUR_BED_HEATERS = 1002 };

/* One setting of the control message named request: saved, and the result answered. */
#define SAVE_SETTING(field, number)                                                                                    \
    SystemConfigProto config = SYSTEM_CONFIG_PROTO__INIT;                                                              \
    config.has_##field = 1;                                                                                            \
    config.field = number;                                                                                             \
    int saved = SaveFileUpdateSystemConfig(&config);                                                                   \
    WebSendSettingAns(saved)

static int webQueueIn = -1;
static int webQueueOut = -1;
static ManagerHandle webHandle;

/* The update before the last start. Nothing asks for it here. */
static struct {
    int state;
    char oldVersion[32];
} upgradeReboot;

static int WebSend(void *msg, size_t len);
static int WebSendToServer(void *msg, size_t len);

static void WebOnServerTest(MsgFrame *msg)
{
    ServerTest *request = server_test__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:45", "unpack failed\n");
        return;
    }
    logcImpl(1, "Web/WebManager.c:49", "dialogue = %s\n", request->dialogue);
    server_test__free_unpacked(request, NULL);
}

static void WebOnManagerTest(MsgFrame *msg)
{
    ManagerTest *request = manager_test__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:63", "unpack failed\n");
        return;
    }
    logcImpl(1, "Web/WebManager.c:67", "dialogue = %s\n", request->dialogue);
    manager_test__free_unpacked(request, NULL);
}

static void WebSendDeviceState(MsgFrame *msg)
{
    (void)msg;
    MSG_FRAME_EMPTY(MSG_ORIGIN_WEB, 1819);
    WebSendToServer(&frame, size);
}

static void WebSendMaterialDatabase(MsgFrame *msg)
{
    (void)msg;
    MSG_FRAME_EMPTY(MSG_ORIGIN_WEB, 1844);
    WebSendToServer(&frame, size);
}

static void WebSendPrintId(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_WEB, 1843, msg);
    WebSendToServer(&frame, size);
}

static void WebSendPrintWork(MsgFrame *msg)
{
    (void)msg;
    PrintInfoJob job = ShareStateGetPrintInfo()->job;
    PrintWorkInfo info = PRINT_WORK_INFO__INIT;
    info.id = job.printId;
    info.filename.data = (uint8_t *)job.filePath;
    info.filename.len = strlen(job.filePath) + 1;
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
    info.printid.data = (uint8_t *)job.cloudPrintTaskId;
    info.printid.len = strlen(job.cloudPrintTaskId);
    if (job.gcodePrintId[0] != 0) {
        info.has_gcodeprintid = 1;
        info.gcodeprintid.data = (uint8_t *)job.gcodePrintId;
        info.gcodeprintid.len = strlen(job.gcodePrintId);
    }
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 1703, print_work_info, &info);
    WebSendToServer(&frame, size);
}

static void WebGcodeListAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:148", "unpack failed\n");
        return;
    }
    logcImpl(1, "Web/WebManager.c:152", "get gcode file result = %d", request->result);
    SendString text = SEND_STRING__INIT;
    if (request->result != 0) {
        char *path = FileManagerGetTmpGcodeFileInfoPath();
        text.str.data = (uint8_t *)path;
        text.str.len = strlen(path) + 1;
        logcImpl(0, "Web/WebManager.c:159", "get sd gcode file num = %d, path = %s\n",
                 atoi((char *)request->resstr.data), text.str.data);
    }
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 1809, send_string, &text);
    WebSendToServer(&frame, size);
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void WebGcodeImageAns(MsgFrame *msg)
{
    ControlRange *request = control_range__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:180", "unpack failed\n");
        return;
    }
    logcImpl(1, "Web/WebManager.c:184", "Get SdGcode Image result = %d", request->result);
    LocalGcodeInfo info = LOCAL_GCODE_INFO__INIT;
    info.has_result = 1;
    info.result = request->result;
    if (request->result != 0) {
        logcImpl(1, "Web/WebManager.c:191", "file id range start = %d, end = %d", request->start, request->end);
        info.has_optstart = 1;
        info.optstart = request->start;
        info.has_optend = 1;
        info.optend = request->end;
        info.has_cachepath = 1;
        char *path = FileManagerGetTmpGcodeFileInfoPath();
        info.cachepath.data = (uint8_t *)path;
        info.cachepath.len = strlen(path);
    }
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 1829, local_gcode_info, &info);
    WebSendToServer(&frame, size);
    control_range__free_unpacked(request, NULL);
}

static void WebAutoLevelAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:215", "unpack failed\n");
        return;
    }
    logcImpl(1, "Web/WebManager.c:219", "print control file result = %d", request->result);
    ReportAutoLevelRes report = REPORT_AUTO_LEVEL_RES__INIT;
    report.has_result = 1;
    report.result = request->result;
    gcode_cmd_res__free_unpacked(request, NULL);
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 1825, report_auto_level_res, &report);
    WebSendToServer(&frame, size);
}

static void WebControlPrintAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:241", "unpack failed\n");
        return;
    }
    logcImpl(1, "Web/WebManager.c:245", "print control file result = %d", request->result);
    WebControlPrint answer = WEB_CONTROL_PRINT__INIT;
    if (request->result != 0) {
        answer.has_result = 1;
        answer.result = request->result;
    }
    gcode_cmd_res__free_unpacked(request, NULL);
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 1803, web_control_print, &answer);
    WebSendToServer(&frame, size);
}

static void WebRefreshMaterialAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:270", "unpack failed\n");
        return;
    }
    logcImpl(1, "Web/WebManager.c:274", "print control result = %d", request->result);
    WebControlPrint answer = WEB_CONTROL_PRINT__INIT;
    answer.has_result = 1;
    answer.result = request->result;
    RefreshRfidMaterial refresh = REFRESH_RFID_MATERIAL__INIT;
    answer.refreshmaterial = &refresh;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 1803, web_control_print, &answer);
    WebSendToServer(&frame, size);
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void WebAiControlAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:302", "unpack failed\n");
        return;
    }
    logcImpl(1, "Web/WebManager.c:306", "print control result = %d", request->result);
    WebControlPrint answer = WEB_CONTROL_PRINT__INIT;
    answer.has_result = 1;
    answer.result = request->result;
    AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
    answer.aipre = &prefer;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 1803, web_control_print, &answer);
    WebSendToServer(&frame, size);
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void WebSendSettingAns(int result)
{
    logcImpl(1, "Web/WebManager.c:331", "print control file result = %d", result);
    WebControlPrint answer = WEB_CONTROL_PRINT__INIT;
    answer.has_result = 1;
    answer.result = result;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 1803, web_control_print, &answer);
    WebSendToServer(&frame, size);
}

static void WebNozzlePositionAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:351", "unpack failed\n");
        return;
    }
    logcImpl(1, "Web/WebManager.c:355", "get nozzle xyz local result = %d", request->result);
    if (request->result != 0 && request->has_resstr) {
        AxisPara *axes = axis_para__unpack(NULL, request->resstr.len, request->resstr.data);
        if (axes == NULL) {
            logcImpl(2, "Web/WebManager.c:360", "unpack failed\n");
        }
        AxisPositionInfo position = AXIS_POSITION_INFO__INIT;
        position.x = axes->x;
        position.y = axes->y;
        position.z = axes->z;
        position.e = axes->e;
        MSG_FRAME_PACK(MSG_ORIGIN_WEB, 1811, axis_position_info, &position);
        WebSendToServer(&frame, size);
        axis_para__free_unpacked(axes, NULL);
    }
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void WebSendSystemConfig(MsgFrame *msg)
{
    (void)msg;
    MSG_FRAME_EMPTY(MSG_ORIGIN_WEB, 1805);
    WebSendToServer(&frame, size);
}

static void WebSendUpdataPara(MsgFrame *msg)
{
    (void)msg;
    MSG_FRAME_EMPTY(MSG_ORIGIN_WEB, 1807);
    WebSendToServer(&frame, size);
}

static void WebGetGcodeListReq(MsgFrame *msg)
{
    (void)msg;
    char *path = FileManagerGetMntSDCARDPath();
    GcodeCmd cmd = GCODE_CMD__INIT;
    cmd.has_cmdstr = 1;
    cmd.cmdstr.data = (uint8_t *)path;
    cmd.cmdstr.len = strlen(path) + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 6136, gcode_cmd, &cmd);
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
}

static void WebGetNozzlePositionReq(MsgFrame *msg)
{
    (void)msg;
    GcodeCmd cmd = GCODE_CMD__INIT;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 6142, gcode_cmd, &cmd);
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
}

static void WebControlPrintReq(MsgFrame *msg)
{
    WebControlPrint *request = web_control_print__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:472", "unpack failed\n");
        return;
    }
    ProcessTriEndMessageForFilter(msg);
    if (request->has_print) {
        logcImpl(1, "Web/WebManager.c:480", "web control start print local gcode");
        logcImpl(1, "Web/WebManager.c:481", "file name = %s\n", request->print.data);
        MutableTypeData value = MUTABLE_TYPE_DATA__INIT;
        value.has_bytes_v = 1;
        value.bytes_v.data = request->print.data;
        value.bytes_v.len = request->print.len;
        if (request->has_printid) {
            value.has_extension = 1;
            value.extension.data = request->printid.data;
            value.extension.len = request->printid.len;
        }
        MSG_FRAME_PACK(MSG_ORIGIN_WEB, 6002, mutable_type_data, &value);
        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    }
    if (request->has_delete_) {
        logcImpl(1, "Web/WebManager.c:501", "web control start delete local gcode");
        logcImpl(1, "Web/WebManager.c:502", "file name = %s\n", request->delete_.data);
    }
    if (request->has_rename) {
        logcImpl(1, "Web/WebManager.c:516", "web control start rename local gcode");
        logcImpl(1, "Web/WebManager.c:517", "cmd = %s\n", request->rename.data);
    }
    if (request->has_pause) {
        logcImpl(1, "Web/WebManager.c:532", "web control paue/resume print local gcode, paue/resume = %d\n",
                 request->pause);
        PANEL_CHOICE(MSG_ORIGIN_WEB, request->pause, 6006, 6008);
    }
    if (request->has_stop) {
        logcImpl(1, "Web/WebManager.c:549", "web control stop print local gcode, stop = %d\n", request->stop);
        if (request->stop != 0) {
            GcodeCmd cmd = GCODE_CMD__INIT;
            MSG_FRAME_PACK(MSG_ORIGIN_WEB, 6010, gcode_cmd, &cmd);
            MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
        }
    }
    if (request->fan != NULL) {
        logcImpl(1, "Web/WebManager.c:561", "web control fan\n");
        PANEL_MESSAGE(MSG_ORIGIN_WEB, 6018, multi_fan, request->fan);
    }
    if (request->nozzletemp != NULL) {
        logcImpl(1, "Web/WebManager.c:570", "web control nozzle temp\n");
        PANEL_MESSAGE(MSG_ORIGIN_WEB, 6044, extruder, request->nozzletemp);
    }
    if (request->chambertargettemp != NULL) {
        logcImpl(1, "Web/WebManager.c:580", "web set chamber  temp");
        PANEL_MESSAGE(MSG_ORIGIN_WEB, 6114, chamber, request->chambertargettemp);
    }
    if (request->bedtemp != NULL) {
        logcImpl(1, "Web/WebManager.c:590", "web control bed temp\n");
        PANEL_MESSAGE(MSG_ORIGIN_WEB, 6046, heater_bed, request->bedtemp);
    }
    if (request->has_offcontinue) {
        logcImpl(1, "Web/WebManager.c:599", "web control off continue, value = %d\n", request->offcontinue);
        PANEL_CHOICE(MSG_ORIGIN_WEB, request->offcontinue, 6500, 6502);
    }
    if (request->has_autohome) {
        logcImpl(1, "Web/WebManager.c:618", "web control autohome, value = %s\n", request->autohome.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6012, request->autohome);
    }
    if (request->has_setposition) {
        logcImpl(1, "Web/WebManager.c:632", "web control setPosition, value = %s\n", request->setposition.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6014, request->setposition);
    }
    if (request->has_setfeedratepct) {
        logcImpl(1, "Web/WebManager.c:646", "web control setFeedratePct, value = %s\n", request->setfeedratepct.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6052, request->setfeedratepct);
    }
    if (request->has_setflowratepct) {
        logcImpl(1, "Web/WebManager.c:660", "web control setFlowratePct, value = %s\n", request->setflowratepct.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6054, request->setflowratepct);
    }
    if (request->has_gcodecmd) {
        logcImpl(1, "Web/WebManager.c:674", "web control gcodeCmd, value = %d\n", request->gcodecmd.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6084, request->gcodecmd);
    }
    if (request->has_axisrecoup) {
        logcImpl(1, "Web/WebManager.c:688", "set axis recoup = %s", request->axisrecoup.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6042, request->axisrecoup);
    }
    if (request->has_motorlock) {
        logcImpl(1, "Web/WebManager.c:702", "web set motor lock = %d", request->motorlock);
        PANEL_NUMBER(MSG_ORIGIN_WEB, 6032, request->motorlock);
    }
    if (request->has_heatersoff) {
        logcImpl(1, "Web/WebManager.c:715", "web control heatersoff, value = %d\n", request->heatersoff);
        PANEL_SIGNAL(MSG_ORIGIN_WEB, 6024);
    }
    if (request->has_velocitylimits) {
        logcImpl(1, "Web/WebManager.c:722", "web control velocitylimits, value = %s\n", request->velocitylimits.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6060, request->velocitylimits);
    }
    if (request->has_accelerationlimits) {
        logcImpl(1, "Web/WebManager.c:736", "web control accelerationLimits, value = %s\n",
                 request->accelerationlimits.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6058, request->accelerationlimits);
    }
    if (request->has_cornervelocitylimits) {
        logcImpl(1, "Web/WebManager.c:750", "web control cornerVelocityLimits, value = %s\n",
                 request->cornervelocitylimits.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6064, request->cornervelocitylimits);
    }
    if (request->has_acceltodecellimits) {
        logcImpl(1, "Web/WebManager.c:764", "web control accelToDecelLimits, value = %s\n",
                 request->acceltodecellimits.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6062, request->acceltodecellimits);
    }
    if (request->has_pressureadvance) {
        logcImpl(1, "Web/WebManager.c:778", "web control pressureAdvance, value = %s\n", request->pressureadvance.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6066, request->pressureadvance);
    }
    if (request->has_smoothtime) {
        logcImpl(1, "Web/WebManager.c:792", "web control smoothTime, value = %s\n", request->smoothtime.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6068, request->smoothtime);
    }
    if (request->has_videoelapse) {
        logcImpl(1, "Web/WebManager.c:806", "web control videoElapse, value = %d\n", request->videoelapse);
        DelayImagePrefer prefer = DELAY_IMAGE_PREFER__INIT;
        prefer.has_sw = 1;
        prefer.sw = request->videoelapse;
        int saved = SaveFileSetDelayImagePrefer(&prefer);
        WebSendSettingAns(saved);
    }
    if (request->has_nozzlemovesnapshot) {
        logcImpl(1, "Web/WebManager.c:818", "web control has_nozzleMoveSnapshot, value = %d\n",
                 request->nozzlemovesnapshot);
        DelayImagePrefer prefer = DELAY_IMAGE_PREFER__INIT;
        prefer.has_location = 1;
        prefer.location = request->nozzlemovesnapshot;
        int saved = SaveFileSetDelayImagePrefer(&prefer);
        WebSendSettingAns(saved);
    }
    if (request->has_videoelapseframe) {
        logcImpl(1, "Web/WebManager.c:830", "web control videoElapseFrame, value = %d\n", request->videoelapseframe);
        DelayImagePrefer prefer = DELAY_IMAGE_PREFER__INIT;
        prefer.has_frame = 1;
        prefer.frame = request->videoelapseframe;
        int saved = SaveFileSetDelayImagePrefer(&prefer);
        WebSendSettingAns(saved);
    }
    if (request->has_videoelapseinterval) {
        logcImpl(1, "Web/WebManager.c:842", "web control has_videoElapseInterval, value = %d\n",
                 request->videoelapseinterval);
        DelayImagePrefer prefer = DELAY_IMAGE_PREFER__INIT;
        prefer.has_interval = 1;
        prefer.interval = request->videoelapseinterval;
        int saved = SaveFileSetDelayImagePrefer(&prefer);
        WebSendSettingAns(saved);
    }
    if (request->has_bedtempautopid) {
        logcImpl(1, "Web/WebManager.c:854", "web set has_bedtempautopid, value = %d\n", request->bedtempautopid);
        TempAutoPidPrefer prefer = TEMP_AUTO_PID_PREFER__INIT;
        prefer.id = 2;
        prefer.has_temp = 1;
        prefer.temp = request->bedtempautopid;
        int saved = SaveFileSetAutoPidPrefer(&prefer);
        WebSendSettingAns(saved);
    }
    if (request->has_nozzletempautopid) {
        logcImpl(1, "Web/WebManager.c:866", "web set has_nozzletempautopid, value = %d\n", request->nozzletempautopid);
        TempAutoPidPrefer prefer = TEMP_AUTO_PID_PREFER__INIT;
        prefer.id = 1;
        prefer.has_temp = 1;
        prefer.temp = request->nozzletempautopid;
        int saved = SaveFileSetAutoPidPrefer(&prefer);
        WebSendSettingAns(saved);
    }
    if (request->has_startautopid) {
        logcImpl(1, "Web/WebManager.c:878", "web control as_startautopid, value = %d", request->startautopid);
        TempAutoPidPrefer prefer = TEMP_AUTO_PID_PREFER__INIT;
        prefer.id = request->startautopid;
        MSG_FRAME_PACK(MSG_ORIGIN_WEB, 6506, temp_auto_pid_prefer, &prefer);
        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    }
    if (request->has_materialdetect) {
        logcImpl(1, "Web/WebManager.c:890", "web set material detect = %s", request->materialdetect.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6072, request->materialdetect);
    }
    if (request->has_powerlosssw) {
        logcImpl(1, "Web/WebManager.c:904", "web set power loss = %d", request->powerlosssw);
        PowerLossPrefer prefer = POWER_LOSS_PREFER__INIT;
        prefer.has_sw = 1;
        prefer.sw = request->powerlosssw;
        int saved = SaveFileSetPowerLossPrefer(&prefer);
        WebSendSettingAns(saved);
    }
    if (request->has_resonancetest) {
        logcImpl(1, "Web/WebManager.c:916", "web set resonance test = %s", request->resonancetest.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6092, request->resonancetest);
    }
    if (request->has_belttension) {
        logcImpl(1, "Web/WebManager.c:930", "web set belt tension = %s", request->belttension.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6122, request->belttension);
    }
    if (request->has_cuttercalibrate) {
        logcImpl(1, "Web/WebManager.c:944", "web set cutter calibrate = %s", request->cuttercalibrate.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6124, request->cuttercalibrate);
    }
    if (request->has_retrymaterialbox) {
        logcImpl(1, "Web/WebManager.c:958", "web set retry material box");
        PANEL_TEXT(MSG_ORIGIN_WEB, 6126, request->retrymaterialbox);
    }
    if (request->has_clearmaterialbox) {
        logcImpl(1, "Web/WebManager.c:972", "web set clear material box");
        PANEL_TEXT(MSG_ORIGIN_WEB, 6128, request->clearmaterialbox);
    }
    if (request->has_retrymotor) {
        logcImpl(1, "Web/WebManager.c:986", "web set retry motor");
        PANEL_TEXT(MSG_ORIGIN_WEB, 6130, request->retrymotor);
    }
    if (request->has_manuallevel) {
        logcImpl(1, "Web/WebManager.c:1000", "web set manual level = %s", request->manuallevel.data);
        PANEL_TEXT(MSG_ORIGIN_WEB, 6016, request->manuallevel);
    }
    if (request->has_autolevel) {
        logcImpl(1, "Web/WebManager.c:1014", "web set auto level");
        PANEL_NUMBER(MSG_ORIGIN_WEB, 6026, request->autolevel);
    }
    if (request->has_restartklipper) {
        logcImpl(1, "Web/WebManager.c:1028", "web set restart klipper");
        PANEL_SIGNAL(MSG_ORIGIN_WEB, 6088);
    }
    if (request->has_restartfirmware) {
        logcImpl(1, "Web/WebManager.c:1035", "web set restart firmware");
        PANEL_SIGNAL(MSG_ORIGIN_WEB, 6090);
    }
    if (request->has_resetsystem) {
        logcImpl(1, "Web/WebManager.c:1042", "web set system reset = %d", request->resetsystem);
        PANEL_NUMBER(MSG_ORIGIN_WEB, 6514, request->resetsystem);
    }
    if (request->upgrade != NULL) {
        logcImpl(1, "Web/WebManager.c:1055", "web Start Device upgrade Res");
        MSG_FRAME_PACK(MSG_ORIGIN_WEB, 6510, upgrade_info_list, request->upgrade);
        MSG_SEND(MSG_ORIGIN_APP, frame, size);
    }
    if (request->has_lightsw) {
        logcImpl(1, "Web/WebManager.c:1064", "web control led, value = %d\n", request->lightsw);
        SystemConfigProto config = SYSTEM_CONFIG_PROTO__INIT;
        config.has_light_sw = 1;
        config.light_sw = request->lightsw;
        SmartLedUserSetLightState(request->lightsw);
        int saved = SaveFileUpdateSystemConfig(&config);
        WebSendSettingAns(saved);
    }
    if (request->has_smartlightsw) {
        logcImpl(1, "Web/WebManager.c:1075", "web control smart led, value = %d\n", request->smartlightsw);
        SAVE_SETTING(smart_light_sw, request->smartlightsw);
    }
    if (request->has_darkupgradesw) {
        logcImpl(1, "Web/WebManager.c:1085", "web control dark upgrade, value = %d\n", request->darkupgradesw);
        SAVE_SETTING(dark_upgrade_sw, request->darkupgradesw);
    }
    if (request->has_hotbedwaitsw) {
        logcImpl(1, "Web/WebManager.c:1095", "web control hotbed wait, value = %d\n", request->hotbedwaitsw);
        SAVE_SETTING(hotbed_wait_sw, request->hotbedwaitsw);
    }
    if (request->has_savepara) {
        logcImpl(1, "Web/WebManager.c:1105", "web set save para");
        PANEL_SIGNAL(MSG_ORIGIN_WEB, 6080);
    }
    if (request->aipre != NULL) {
        logcImpl(1, "Web/WebManager.c:1112", "web control ai control\n");
        int saved = SaveFileSetAiControlPrefer(request->aipre);
        WebSendSettingAns(saved);
    }
    if (request->has_clearfaultcode) {
        logcImpl(1, "Web/WebManager.c:1120", "web clear fault code = %d", request->clearfaultcode);
        DeviceStateFault none = {0};
        ShareStateSetFault(none);
    }
    if (request->has_enableselftest) {
        logcImpl(1, "Web/WebManager.c:1127", "web control enableSelfTest, value = %d\n", request->enableselftest);
        SAVE_SETTING(enableselftest, request->enableselftest);
    }
    if (request->excludeobject != NULL) {
        logcImpl(1, "Web/WebManager.c:1137", "dis set exclude object");
        PANEL_MESSAGE(MSG_ORIGIN_WEB, 6104, mutable_type_data, request->excludeobject);
    }
    if (request->has_sethostname) {
        logcImpl(1, "Web/WebManager.c:1146", "web control sethostname: %s\n", request->sethostname.data);
        SystemConfigProto config = SYSTEM_CONFIG_PROTO__INIT;
        config.has_host_name = 1;
        config.host_name.data = request->sethostname.data;
        config.host_name.len = request->sethostname.len;
        int saved = SaveFileUpdateSystemConfig(&config);
        WebSendSettingAns(saved);
    }
    if (request->has_setdevicename) {
        logcImpl(1, "Web/WebManager.c:1157", "web control setdevicename: %s\n", request->setdevicename.data);
        SystemConfigProto config = SYSTEM_CONFIG_PROTO__INIT;
        config.has_device_name = 1;
        config.device_name.data = request->setdevicename.data;
        config.device_name.len = request->setdevicename.len;
        int saved = SaveFileUpdateSystemConfig(&config);
        WebSendSettingAns(saved);
    }
    if (request->has_multicolorautomatch) {
        logcImpl(1, "Web/WebManager.c:1169", "web set multicolor match");
        PANEL_TEXT(MSG_ORIGIN_WEB, 8500, request->multicolorautomatch);
    }
    if (request->modifymaterial != NULL) {
        logcImpl(1, "Web/WebManager.c:1184", "web modify material info");
        PANEL_MESSAGE(MSG_ORIGIN_WEB, 8509, mutable_type_data, request->modifymaterial);
    }
    if (request->refreshmaterial != NULL) {
        logcImpl(1, "Web/WebManager.c:1193", "web set refresh material");
        PANEL_MESSAGE(MSG_ORIGIN_WEB, 6120, refresh_rfid_material, request->refreshmaterial);
    }
    if (request->materialboxconfig != NULL) {
        logcImpl(1, "Web/WebManager.c:1202", "web manager receive material box config");
        MaterialBoxConfig *config = request->materialboxconfig;
        PANEL_MESSAGE(MSG_ORIGIN_WEB, 8514, material_box_config, config);
    }
    if (request->loadmaterial != NULL) {
        logcImpl(1, "Web/WebManager.c:1215", "web set load  material");
        PANEL_MESSAGE(MSG_ORIGIN_WEB, 6096, load_quit_material, request->loadmaterial);
    }
    if (request->quitmaterial != NULL) {
        logcImpl(1, "Web/WebManager.c:1225", "web set quit  material");
        PANEL_MESSAGE(MSG_ORIGIN_WEB, 6098, load_quit_material, request->quitmaterial);
    }
    if (request->loadmulticolormaterial != NULL) {
        logcImpl(1, "Web/WebManager.c:1235", "web set load multicolor material");
        PANEL_MESSAGE(MSG_ORIGIN_WEB, 6116, load_quit_material, request->loadmulticolormaterial);
    }
    if (request->quitmulticolormaterial != NULL) {
        logcImpl(1, "Web/WebManager.c:1244", "web set quit multicolor material");
        PANEL_MESSAGE(MSG_ORIGIN_WEB, 6118, load_quit_material, request->quitmulticolormaterial);
    }
    if (request->has_enablecfs) {
        logcImpl(1, "Web/WebManager.c:1253", "web set CFS print = %d", request->enablecfs);
        PANEL_NUMBER(MSG_ORIGIN_WEB, 8511, request->enablecfs);
    }
    if (request->has_speedmode) {
        logcImpl(1, "Web/WebManager.c:1266", "web set speedmode = %d", request->speedmode);
        PANEL_NUMBER(MSG_ORIGIN_WEB, 6094, request->speedmode);
    }
    if (request->dryboxproc != NULL) {
        logcImpl(1, "Web/WebManager.c:1280", "web set dry box proc");
        PANEL_MESSAGE(MSG_ORIGIN_WEB, 6110, dry_box, request->dryboxproc);
    }
    web_control_print__free_unpacked(request, NULL);
}

static void WebSetBedTempsReq(MsgFrame *msg)
{
    MultipleBedTemp *request = multiple_bed_temp__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:1301", "unpack failed\n");
        return;
    }
    char gcode[100] = {0};
    if (request->has_bedtemp0) {
        logcImpl(1, "Web/WebManager.c:1307", "web control bed temp, num = 0 val = %d\n", request->bedtemp0);
        if (SaveFileGetSystemConfig().model == MODEL_FOUR_BED_HEATERS) {
            snprintf(gcode, sizeof(gcode), "SET_HEATER_TEMPERATURE HEATER=heater_bed_0 TARGET=%d", request->bedtemp0);
        } else {
            snprintf(gcode, sizeof(gcode), "SET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=%d", request->bedtemp0);
        }
    } else if (request->has_bedtemp1) {
        logcImpl(1, "Web/WebManager.c:1317", "web control bed temp, num = 1 val = %d\n", request->bedtemp1);
        snprintf(gcode, sizeof(gcode), "SET_HEATER_TEMPERATURE HEATER=heater_bed_1 TARGET=%d", request->bedtemp1);
    } else if (request->has_bedtemp2) {
        logcImpl(1, "Web/WebManager.c:1322", "web control bed temp, num = 2 val = %d\n", request->bedtemp2);
        snprintf(gcode, sizeof(gcode), "SET_HEATER_TEMPERATURE HEATER=heater_bed_2 TARGET=%d", request->bedtemp2);
    }
    multiple_bed_temp__free_unpacked(request, NULL);
}

static void WebSendDelayImagePrefer(MsgFrame *msg)
{
    (void)msg;
    DelayImagePrefer prefer = DELAY_IMAGE_PREFER__INIT;
    SaveFileGetDelayImagePrefer(&prefer);
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 1822, delay_image_prefer, &prefer);
    WebSendToServer(&frame, size);
}

static void WebSendAutoPidPrefer(MsgFrame *msg)
{
    TempAutoPidPreferList *request = temp_auto_pid_prefer_list__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:1354", "unpack failed\n");
        return;
    }
    TempAutoPidPreferList prefer = TEMP_AUTO_PID_PREFER_LIST__INIT;
    SaveFileGetAutoPidPrefer(request, &prefer);
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 1824, temp_auto_pid_prefer_list, &prefer);
    WebSendToServer(&frame, size);
    SaveFileFreeAutoPidPrefer(&prefer);
    temp_auto_pid_prefer_list__free_unpacked(request, NULL);
}

static void WebKeepUpgradeReboot(MsgFrame *msg)
{
    UpgradeRebootSync *request = upgrade_reboot_sync__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:1378", "unpack failed\n");
        return;
    }
    upgradeReboot.state = request->state;
    memcpy(upgradeReboot.oldVersion, request->oldversion.data, request->oldversion.len);
    upgrade_reboot_sync__free_unpacked(request, NULL);
}

static void WebSendPrintObjects(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_WEB, 1833, msg);
    WebSendToServer(&frame, size);
}

static void WebSendMaterialBox(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_WEB, 1839, msg);
    WebSendToServer(&frame, size);
}

static void WebSendMaterialInfo(MsgFrame *msg)
{
    logcImpl(1, "Web/WebManager.c:1420", "sync modify material info");
    MSG_FRAME_COPY(MSG_ORIGIN_WEB, 1840, msg);
    WebSendToServer(&frame, size);
}

static void WebSendMaintain(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_WEB, 1835, msg);
    WebSendToServer(&frame, size);
}

static void WebSendAutoLevelPoint(MsgFrame *msg)
{
    logcImpl(1, "Web/WebManager.c:1443", "web set save para");
    MSG_FRAME_COPY(MSG_ORIGIN_WEB, 1825, msg);
    WebSendToServer(&frame, size);
}

static void WebGetDeviceUpgradeInfoRes(MsgFrame *msg)
{
    logcImpl(1, "Web/WebManager.c:1455", "Web Get Device upgrade Info Res");
    UpgradeInfoList *request = upgrade_info_list__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:1458", "unpack failed\n");
        return;
    }
    if (request->ota != NULL) {
        MSG_FRAME_COPY(MSG_ORIGIN_WEB, 6508, msg);
        MSG_SEND(MSG_ORIGIN_APP, frame, size);
    }
    upgrade_info_list__free_unpacked(request, NULL);
}

static void WebUpgradeInfoAns(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_WEB, 1813, msg);
    WebSendToServer(&frame, size);
}

static void WebSendUpgradeProgress(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_WEB, 1701, msg);
    WebSendToServer(&frame, size);
}

static void WebSendPowerLossPrefer(MsgFrame *msg)
{
    (void)msg;
    PowerLossPrefer prefer = POWER_LOSS_PREFER__INIT;
    SaveFileGetPowerLossPrefer(&prefer);
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 1827, power_loss_prefer, &prefer);
    WebSendToServer(&frame, size);
}

static void WebSendAiControlPrefer(MsgFrame *msg)
{
    (void)msg;
    AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
    SaveFileGetAiControlPrefer(&prefer);
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 1831, ai_control_prefer, &prefer);
    WebSendToServer(&frame, size);
}

static void WebSystemResetAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:1536", "unpack failed\n");
        return;
    }
    logcImpl(1, "Web/WebManager.c:1540", "Set System Reset result = %d", request->result);
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void WebGetGcodeImageReq(MsgFrame *msg)
{
    LocalGcodeInfo *request = local_gcode_info__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:1558", "unpack failed\n");
        return;
    }
    ControlRange range = CONTROL_RANGE__INIT;
    range.has_start = 1;
    range.start = request->optstart;
    range.has_end = 1;
    range.end = request->optend;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 6138, control_range, &range);
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    local_gcode_info__free_unpacked(request, NULL);
}

static void WebFileControlReq(MsgFrame *msg)
{
    FileControl *request = file_control__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:1585", "unpack failed\n");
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
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1837, general_res, &res);
    WebSendToServer(&frame, size);
    file_control__free_unpacked(request, NULL);
}

static void WebOnUploadLogState(MsgFrame *msg)
{
    ExportLogState *request = export_log_state__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:1621", "unpack failed\n");
        return;
    }
    logcImpl(1, "Web/WebManager.c:1625", "upload log, state = %d, progress = %d\n", request->state, request->progress);
    ShareStateSetExportLogState(request->state);
    ShareStateSetExportLogProgress(request->progress);
    export_log_state__free_unpacked(request, NULL);
}

static void WebOnMesError(MsgFrame *msg)
{
    SendString *request = send_string__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:1640", "unpack failed\n");
        return;
    }
    logcImpl(1, "Web/WebManager.c:1644", "mes report error, message = %s\n", request->str.data);
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 5025, send_string, request);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    send_string__free_unpacked(request, NULL);
}

static void WebSendFaultReport(MsgFrame *msg)
{
    logcImpl(1, "Web/WebManager.c:1661", "sync fault report, code and desc = %s\n", msg->data);
    MSG_FRAME_COPY(MSG_ORIGIN_WEB, 1847, msg);
    WebSendToServer(&frame, size);
}

static void WebGetMaterialBoxConfigRes(MsgFrame *msg)
{
    (void)msg;
    logcImpl(1, "Web/WebManager.c:1675", "%s", __func__);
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
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 1842, material_box_config, &answer);
    WebSendToServer(&frame, size);
}

static void WebSetMaterialBoxConfigAns(MsgFrame *msg)
{
    logcImpl(1, "Web/WebManager.c:1701", "%s", __func__);
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Web/WebManager.c:1704", "unpack failed\n");
        return;
    }
    WebControlPrint answer = WEB_CONTROL_PRINT__INIT;
    answer.has_result = 1;
    answer.result = request->result;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB, 1803, web_control_print, &answer);
    WebSendToServer(&frame, size);
}

static void WebOnDownload(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_WEB, 5021, msg);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
}

static void WebDispatch(void)
{
    MsgFrame msg;
    ssize_t size = msgrcv(webQueueIn, &msg, sizeof(msg), 0, 0);
    if (size > 0) {
        if (msg.cmd != 5009 && msg.cmd != 5002 && msg.cmd != 6087 && msg.cmd != 8506 && msg.cmd != 5023) {
            logcImpl(1, "Web/WebManager.c:1743", "package len = %ld, origin %d, cmd %d, message len %ld", size,
                     msg.origin, msg.cmd, msg.len);
        }
        switch ((unsigned int)msg.cmd) {
        case 1802:
            WebControlPrintReq(&msg);
            break;
        case 1804:
            WebSendSystemConfig(&msg);
            break;
        case 1806:
            WebSendUpdataPara(&msg);
            break;
        case 1808:
            WebGetGcodeListReq(&msg);
            break;
        case 1828:
            WebGetGcodeImageReq(&msg);
            break;
        case 1810:
            WebGetNozzlePositionReq(&msg);
            break;
        case 1820:
            WebSetBedTempsReq(&msg);
            break;
        case 1818:
            WebSendDeviceState(&msg);
            break;
        case 1821:
            WebSendDelayImagePrefer(&msg);
            break;
        case 1826:
            WebSendPowerLossPrefer(&msg);
            break;
        case 1830:
            WebSendAiControlPrefer(&msg);
            break;
        case 1823:
            WebSendAutoPidPrefer(&msg);
            break;
        case 1812:
            WebGetDeviceUpgradeInfoRes(&msg);
            break;
        case 1836:
            WebFileControlReq(&msg);
            break;
        case 1704:
            WebOnUploadLogState(&msg);
            break;
        case 1846:
            WebOnMesError(&msg);
            break;
        case 5026:
            WebSendFaultReport(&msg);
            break;
        case 1832:
            WebSendPrintObjects(&msg);
            break;
        case 1838:
            WebSendMaterialBox(&msg);
            break;
        case 1834:
            WebSendMaintain(&msg);
            break;
        case 5001:
            WebSendSystemConfig(&msg);
            break;
        case 5002:
            WebSendUpdataPara(&msg);
            break;
        case 5011:
            WebSendPrintWork(&msg);
            break;
        case 6533:
            WebSendPrintId(&msg);
            break;
        case 5010:
            WebSendUpgradeProgress(&msg);
            break;
        case 5015:
            WebSendDelayImagePrefer(&msg);
            break;
        case 5018:
            WebSendPowerLossPrefer(&msg);
            break;
        case 5019:
            WebSendAiControlPrefer(&msg);
            break;
        case 5016:
            WebSendAutoPidPrefer(&msg);
            break;
        case 5022:
            WebKeepUpgradeReboot(&msg);
            break;
        case 5023:
            WebSendPrintObjects(&msg);
            break;
        case 8506:
            WebSendMaterialBox(&msg);
            break;
        case 5024:
            WebSendMaintain(&msg);
            break;
        case 6137:
            WebGcodeListAns(&msg);
            break;
        case 6139:
            WebGcodeImageAns(&msg);
            break;
        case 6001:
            WebControlPrintAns(&msg);
            break;
        case 6003:
            WebControlPrintAns(&msg);
            break;
        case 6007:
            WebControlPrintAns(&msg);
            break;
        case 6009:
            WebControlPrintAns(&msg);
            break;
        case 6011:
            WebControlPrintAns(&msg);
            break;
        case 6019:
            WebControlPrintAns(&msg);
            break;
        case 6021:
            WebControlPrintAns(&msg);
            break;
        case 6045:
            WebControlPrintAns(&msg);
            break;
        case 6047:
            WebControlPrintAns(&msg);
            break;
        case 6143:
            WebNozzlePositionAns(&msg);
            break;
        case 6013:
            WebControlPrintAns(&msg);
            break;
        case 6015:
            WebControlPrintAns(&msg);
            break;
        case 6017:
            WebControlPrintAns(&msg);
            break;
        case 6053:
            WebControlPrintAns(&msg);
            break;
        case 6055:
            WebControlPrintAns(&msg);
            break;
        case 6085:
            WebControlPrintAns(&msg);
            break;
        case 6031:
            WebControlPrintAns(&msg);
            break;
        case 6033:
            WebControlPrintAns(&msg);
            break;
        case 6025:
            WebControlPrintAns(&msg);
            break;
        case 6073:
            WebControlPrintAns(&msg);
            break;
        case 6075:
            WebControlPrintAns(&msg);
            break;
        case 6060:
            WebControlPrintAns(&msg);
            break;
        case 6059:
            WebControlPrintAns(&msg);
            break;
        case 6065:
            WebControlPrintAns(&msg);
            break;
        case 6063:
            WebControlPrintAns(&msg);
            break;
        case 6067:
            WebControlPrintAns(&msg);
            break;
        case 6069:
            WebControlPrintAns(&msg);
            break;
        case 6071:
            WebControlPrintAns(&msg);
            break;
        case 6507:
            WebControlPrintAns(&msg);
            break;
        case 6093:
            WebControlPrintAns(&msg);
            break;
        case 6123:
            WebControlPrintAns(&msg);
            break;
        case 6125:
            WebControlPrintAns(&msg);
            break;
        case 6127:
            WebControlPrintAns(&msg);
            break;
        case 6129:
            WebControlPrintAns(&msg);
            break;
        case 6131:
            WebControlPrintAns(&msg);
            break;
        case 6027:
            WebAutoLevelAns(&msg);
            break;
        case 6089:
            WebControlPrintAns(&msg);
            break;
        case 6091:
            WebControlPrintAns(&msg);
            break;
        case 6515:
            WebSystemResetAns(&msg);
            break;
        case 5014:
            WebSendAutoLevelPoint(&msg);
            break;
        case 6509:
            WebUpgradeInfoAns(&msg);
            break;
        case 5009:
            WebSendDeviceState(&msg);
            break;
        case 6105:
            WebControlPrintAns(&msg);
            break;
        case 8508:
            WebSendMaterialInfo(&msg);
            break;
        case 1801:
            WebOnServerTest(&msg);
            break;
        case 5000:
            WebOnManagerTest(&msg);
            break;
        case 6121:
            WebRefreshMaterialAns(&msg);
            break;
        case 1841:
            WebGetMaterialBoxConfigRes(&msg);
            break;
        case 8513:
            WebGetMaterialBoxConfigRes(&msg);
            break;
        case 8515:
            WebSetMaterialBoxConfigAns(&msg);
            break;
        case 8512:
            WebControlPrintAns(&msg);
            break;
        case 6133:
            WebAiControlAns(&msg);
            break;
        case 8510:
            WebControlPrintAns(&msg);
            break;
        case 6135:
            WebControlPrintAns(&msg);
            break;
        case 8507:
            WebSendMaterialDatabase(&msg);
            break;
        case 1845:
            WebOnDownload(&msg);
            break;
        default:
            logcImpl(2, "Web/WebManager.c:1846", "msg cmd file !!! origin %d, cmd %d\n", msg.origin, msg.cmd);
            break;
        }
    }
}

static void WebEmptyQueue(void)
{
    MsgFrame msg;
    ssize_t size;
    while (1) {
        size = msgrcv(webQueueIn, &msg, sizeof(msg), 0, IPC_NOWAIT);
        if (size == -1) {
            logcImpl(1, "Web/WebManager.c:1866", "The message queue has been emptied");
            break;
        }
    }
}

static void *WebThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "WebManager");
    webQueueIn = msgget(WEB_QUEUE_IN, QUEUE_FLAGS);
    if (webQueueIn == -1) {
        logcImpl(3, "Web/WebManager.c:1885", "errno = %s\n", strerror(errno));
        logcImpl(3, "Web/WebManager.c:1886", "create manager msg queue fail\n");
    }
    webQueueOut = msgget(WEB_QUEUE_OUT, QUEUE_FLAGS);
    if (webQueueOut == -1) {
        logcImpl(3, "Web/WebManager.c:1891", "errno = %s\n", strerror(errno));
        logcImpl(3, "Web/WebManager.c:1892", "create manager msg queue fail\n");
    }
    WebEmptyQueue();
    while (1) {
        WebDispatch();
        usleep(10000);
    }
    return NULL;
}

ManagerHandle *WebManagerInit(void *arg)
{
    logcImpl(1, "Web/WebManager.c:1914", "web manager init");
    int ret = pthread_create(&webHandle.thread, NULL, WebThread, arg);
    if (ret != 0) {
        logcImpl(3, "Web/WebManager.c:1918", "create pthread error!\n");
        return NULL;
    }
    webHandle.send = WebSend;
    return &webHandle;
}

static int WebSend(void *msg, size_t len)
{
    if (webQueueIn == -1) {
        logcImpl(2, "Web/WebManager.c:1936", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(webQueueIn, msg, len, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "Web/WebManager.c:1943", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

static int WebSendToServer(void *msg, size_t len)
{
    if (webQueueOut == -1) {
        logcImpl(2, "Web/WebManager.c:1959", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(webQueueOut, msg, len, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "Web/WebManager.c:1966", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

int WebManagerExceptionHandleSemPost(void)
{
    return 0;
}
