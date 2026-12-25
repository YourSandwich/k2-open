/* The queue to display-server, the program on the printer's screen: turns its messages into commands for the other
 * managers and sends it states and answers. master-server 1.1.8.0's Display/DisplayManager.c (0x104e98-0x11542c),
 * 1:1 reference in stock's function order. In stock's log a "Res" is mostly a question, an "Ans" its answer. GPLv3. */
#define _GNU_SOURCE
#include "DisplayManager.h"

#include <errno.h>
#include <pthread.h>
#include <stdint.h>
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
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "logc.h"

enum { DISPLAY_QUEUE_IN = 0x010540ee, DISPLAY_QUEUE_OUT = 0x01054114, QUEUE_FLAGS = 0x3b6 };

static int displayQueueIn = -1;
static int displayQueueOut = -1;
static ManagerHandle displayHandle;

/* The update before the last start, kept until the screen asks for it. */
typedef struct {
    int state;
    char oldVersion[32];
} UpgradeReboot;
static UpgradeReboot upgradeReboot;

/* The last fault other than 2060, which the next touch on the screen is measured against. */
static DeviceStateFault saveFault;

static int DisplaySend(void *msg, size_t len);
static int DisplaySendToServer(void *msg, size_t len);

static void DisplayOnServerTest(MsgFrame *msg)
{
    ServerTest *request = server_test__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:51", "unpack failed\n");
        return;
    }
    logcImpl(1, "Display/DisplayManager.c:55", "dialogue = %s\n", request->dialogue);
    server_test__free_unpacked(request, NULL);
}

static void DisplayOnManagerTest(MsgFrame *msg)
{
    ManagerTest *request = manager_test__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:69", "unpack failed\n");
        return;
    }
    logcImpl(1, "Display/DisplayManager.c:73", "dialogue = %s\n", request->dialogue);
    manager_test__free_unpacked(request, NULL);
}

static void UserDisExportLogState(MsgFrame *msg)
{
    ExportLogState *request = export_log_state__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:86", "unpack failed\n");
        return;
    }
    logcImpl(1, "Display/DisplayManager.c:90", "export log, state = %d, progress = %d\n", request->state,
             request->progress);
    ShareStateSetExportLogState(request->state);
    ShareStateSetExportLogProgress(request->progress);
    export_log_state__free_unpacked(request, NULL);
}

static void UserDisReportFault(MsgFrame *msg)
{
    logcImpl(1, "Display/DisplayManager.c:103", "sync fault report, code and desc = %s\n", msg->data);
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 5026, msg);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
}

static void DisSendSystemConfig(MsgFrame *msg)
{
    (void)msg;
    MSG_FRAME_EMPTY(MSG_ORIGIN_DISPLAY, 303);
    DisplaySendToServer(&frame, size);
}

static void DisSendUpdataPara(MsgFrame *msg)
{
    (void)msg;
    MSG_FRAME_EMPTY(MSG_ORIGIN_DISPLAY, 305);
    DisplaySendToServer(&frame, size);
}

static void DisSendDeviceState(MsgFrame *msg)
{
    (void)msg;
    MSG_FRAME_EMPTY(MSG_ORIGIN_DISPLAY, 307);
    DisplaySendToServer(&frame, size);
}

static void UserDisGetPowerLossFileReq(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 6516, msg);
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
}

static void DisSendUpgradeReboot(MsgFrame *msg)
{
    (void)msg;
    UpgradeRebootSync reboot = UPGRADE_REBOOT_SYNC__INIT;
    reboot.state = upgradeReboot.state;
    reboot.oldversion.data = (uint8_t *)upgradeReboot.oldVersion;
    reboot.oldversion.len = strlen(upgradeReboot.oldVersion);
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 349, upgrade_reboot_sync, &reboot);
    DisplaySendToServer(&frame, size);
    upgradeReboot = (UpgradeReboot){0};
}

static void DisOnPrintFinish(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:185", "unpack failed\n");
        return;
    }
    logcImpl(1, "Display/DisplayManager.c:189", "Print Finish result = %d", request->result);
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void DisSendUpgradeProgress(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 202, msg);
    DisplaySendToServer(&frame, size);
}

static void DisSendPrintWork(MsgFrame *msg)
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
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 335, print_work_info, &info);
    DisplaySendToServer(&frame, size);
}

static void DisSendMesError(MsgFrame *msg)
{
    SendString *request = send_string__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:256", "unpack failed\n");
        return;
    }
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 368, send_string, request);
    DisplaySendToServer(&frame, size);
    send_string__free_unpacked(request, NULL);
}

static void DisSendResetProgress(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:278", "unpack failed\n");
        return;
    }
    SendString text = SEND_STRING__INIT;
    text.str.data = request->resstr.data;
    text.str.len = request->resstr.len;
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 205, send_string, &text);
    DisplaySendToServer(&frame, size);
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void DisKeepUpgradeReboot(MsgFrame *msg)
{
    UpgradeRebootSync *request = upgrade_reboot_sync__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:302", "unpack failed\n");
        return;
    }
    upgradeReboot.state = request->state;
    memcpy(upgradeReboot.oldVersion, request->oldversion.data, request->oldversion.len);
    logcImpl(1, "Display/DisplayManager.c:309", "state = %d, oldVer = %s\n", upgradeReboot.state,
             upgradeReboot.oldVersion);
    upgrade_reboot_sync__free_unpacked(request, NULL);
}

static void DisSendPrintObjects(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 351, msg);
    DisplaySendToServer(&frame, size);
}

static void DisSendMaterialBox(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 353, msg);
    DisplaySendToServer(&frame, size);
}

static void DisSendMaintain(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 355, msg);
    DisplaySendToServer(&frame, size);
}

static void UserDisOn366(MsgFrame *msg)
{
    (void)msg;
    MSG_FRAME_EMPTY(MSG_ORIGIN_DISPLAY, 6532);
    MSG_SEND(MSG_ORIGIN_APP, frame, size);
}

static void DisSendMaterialInfo(MsgFrame *msg)
{
    logcImpl(1, "Display/DisplayManager.c:360", "sync material box info");
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 364, msg);
    DisplaySendToServer(&frame, size);
}

static void DisAbsolutePositioningAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:376", "unpack failed\n");
        return;
    }
    logcImpl(1, "Display/DisplayManager.c:380", "set Absolute Positioning result = %d", request->result);
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void DisRelativePositioningAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:395", "unpack failed\n");
        return;
    }
    logcImpl(1, "Display/DisplayManager.c:399", "set Relative Positioning result = %d", request->result);
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void DisGcodeListAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:414", "unpack failed\n");
        return;
    }
    logcImpl(1, "Display/DisplayManager.c:418", "get gcode file result = %d", request->result);
    LocalGcodeInfo info = LOCAL_GCODE_INFO__INIT;
    info.has_result = 1;
    info.result = request->result;
    if (request->result != 0) {
        logcImpl(0, "Display/DisplayManager.c:425", "get sd gcode file num = %s", request->resstr.data);
        info.has_sum = 1;
        info.sum = atoi((char *)request->resstr.data);
    }
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 309, local_gcode_info, &info);
    DisplaySendToServer(&frame, size);
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void DisGcodeImageAns(MsgFrame *msg)
{
    ControlRange *request = control_range__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:448", "unpack failed\n");
        return;
    }
    logcImpl(1, "Display/DisplayManager.c:452", "Get SdGcode Image result = %d", request->result);
    LocalGcodeInfo info = LOCAL_GCODE_INFO__INIT;
    info.has_result = 1;
    info.result = request->result;
    if (request->result != 0) {
        logcImpl(1, "Display/DisplayManager.c:459", "file id range start = %d, end = %d", request->start, request->end);
        info.has_optstart = 1;
        info.optstart = request->start;
        info.has_optend = 1;
        info.optend = request->end;
        info.has_cachepath = 1;
        char *path = FileManagerGetTmpGcodeFileInfoPath();
        info.cachepath.data = (uint8_t *)path;
        info.cachepath.len = strlen(path);
    }
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 311, local_gcode_info, &info);
    DisplaySendToServer(&frame, size);
    control_range__free_unpacked(request, NULL);
}

static void DisGcodePhotoAns(MsgFrame *msg)
{
    GcodePhotoInfoRes *request = gcode_photo_info_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:489", "unpack failed\n");
        return;
    }
    logcImpl(1, "Display/DisplayManager.c:493", "Get SdGcode Photo result = %d", request->result);
    LocalGcodeInfo info = LOCAL_GCODE_INFO__INIT;
    info.has_result = 1;
    info.result = request->result;
    if (request->result != 0) {
        info.has_startpixel = 1;
        info.startpixel = request->start_pixel;
        info.has_endpixel = 1;
        info.endpixel = request->end_pixel;
        info.has_modelheight = 1;
        info.modelheight = request->model_height;
        info.has_layerheight = 1;
        info.layerheight = request->layer_height;
        info.has_photopath = 1;
        info.photopath.data = request->path.data;
        info.photopath.len = request->path.len;
    }
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 313, local_gcode_info, &info);
    DisplaySendToServer(&frame, size);
    gcode_photo_info_res__free_unpacked(request, NULL);
}

static void DisNozzlePositionAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:531", "unpack failed\n");
        return;
    }
    logcImpl(1, "Display/DisplayManager.c:535", "get nozzle xyz local result = %d", request->result);
    if (request->result != 0 && request->has_resstr) {
        AxisPara *axes = axis_para__unpack(NULL, request->resstr.len, request->resstr.data);
        if (axes == NULL) {
            logcImpl(2, "Display/DisplayManager.c:540", "unpack failed\n");
        }
        AxisPositionInfo position = AXIS_POSITION_INFO__INIT;
        position.x = axes->x;
        position.y = axes->y;
        position.z = axes->z;
        position.e = axes->e;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 315, axis_position_info, &position);
        DisplaySendToServer(&frame, size);
        axis_para__free_unpacked(axes, NULL);
    }
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void DisWifiInfoAns(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 327, msg);
    DisplaySendToServer(&frame, size);
}

static void DisWifiScanAns(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 329, msg);
    DisplaySendToServer(&frame, size);
}

static void DisUpgradeInfoAns(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 331, msg);
    DisplaySendToServer(&frame, size);
}

static void DisUserCxyInfoAns(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 343, msg);
    DisplaySendToServer(&frame, size);
}

static void DisSystemResetAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:612", "unpack failed\n");
        return;
    }
    logcImpl(1, "Display/DisplayManager.c:616", "Set System Reset result = %d", request->result);
    DisControlPrint answer = DIS_CONTROL_PRINT__INIT;
    answer.has_result = 1;
    answer.result = request->result;
    answer.has_systemreset = 1;
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 337, dis_control_print, &answer);
    DisplaySendToServer(&frame, size);
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void DisControlPrintAns(MsgFrame *msg)
{
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:639", "unpack failed\n");
        return;
    }
    logcImpl(1, "Display/DisplayManager.c:643", "Control Print result = %d", request->result);
    DisControlPrint answer = DIS_CONTROL_PRINT__INIT;
    answer.has_result = 1;
    answer.result = request->result;
    MutableTypeData print = MUTABLE_TYPE_DATA__INIT;
    Extruder extruder = EXTRUDER__INIT;
    HeaterBed bed = HEATER_BED__INIT;
    MultiFan fan = MULTI_FAN__INIT;
    LoadQuitMaterial load = LOAD_QUIT_MATERIAL__INIT;
    LoadQuitMaterial quit = LOAD_QUIT_MATERIAL__INIT;
    NetworksInfo network = NETWORKS_INFO__INIT;
    UpgradeInfoList upgrade = UPGRADE_INFO_LIST__INIT;
    MutableTypeData object = MUTABLE_TYPE_DATA__INIT;
    MutableTypeData mesh = MUTABLE_TYPE_DATA__INIT;
    RefreshRfidMaterial refresh = REFRESH_RFID_MATERIAL__INIT;
    MutableTypeData material = MUTABLE_TYPE_DATA__INIT;
    AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
    SetMaintainItem maintain = SET_MAINTAIN_ITEM__INIT;
    ModifyHwConfig hardware = MODIFY_HW_CONFIG__INIT;
    switch ((unsigned int)msg->cmd) {
    case 6001:
        answer.print = &print;
        break;
    case 6007:
        answer.has_printctr = 1;
        break;
    case 6009:
        answer.has_printctr = 1;
        break;
    case 6011:
        answer.has_printctr = 1;
        break;
    case 6501:
        answer.has_printctr = 1;
        break;
    case 6503:
        answer.has_printctr = 1;
        break;
    case 6073:
        answer.has_materialdelect = 1;
        break;
    case 6075:
        answer.has_powerlosssw = 1;
        break;
    case 6013:
        answer.has_returnhome = 1;
        break;
    case 6015:
        answer.has_axismove = 1;
        break;
    case 6017:
        answer.has_manuallevel = 1;
        break;
    case 6043:
        answer.has_axisrecoup = 1;
        break;
    case 6079:
        answer.has_axisoffset = 1;
        break;
    case 6031:
        answer.has_motorlock = 1;
        break;
    case 6033:
        answer.has_motorlock = 1;
        break;
    case 6045:
        answer.nozzletemp = &extruder;
        break;
    case 6047:
        answer.bedtemp = &bed;
        break;
    case 6019:
        answer.fancontrol = &fan;
        break;
    case 6021:
        answer.fancontrol = &fan;
        break;
    case 6025:
        answer.has_stopallheating = 1;
        break;
    case 6027:
        answer.has_autolevel = 1;
        break;
    case 6029:
        answer.has_autolevelpoints = 1;
        break;
    case 6049:
        answer.has_hotendpid = 1;
        break;
    case 6051:
        answer.has_bedpid = 1;
        break;
    case 6057:
        answer.has_stepvalue = 1;
        break;
    case 6059:
        answer.has_acceleration = 1;
        break;
    case 6061:
        answer.has_maxspeed = 1;
        break;
    case 6063:
        answer.has_maxjerk = 1;
        break;
    case 6065:
        answer.has_maxcorner = 1;
        break;
    case 6067:
        answer.has_pressureadvance = 1;
        break;
    case 6069:
        answer.has_smoothtime = 1;
        break;
    case 6081:
        answer.has_savepara = 1;
        break;
    case 6083:
        answer.has_insertfilament = 1;
        break;
    case 6085:
        answer.has_gcodemacro = 1;
        break;
    case 6087:
        answer.has_consolectl = 1;
        answer.consolectl.data = request->resstr.data;
        answer.consolectl.len = request->resstr.len;
        break;
    case 6089:
        answer.has_restartklipper = 1;
        break;
    case 6091:
        answer.has_firmwarerestart = 1;
        break;
    case 6053:
        answer.has_speedmultiple = 1;
        break;
    case 6055:
        answer.has_flowmultiple = 1;
        break;
    case 6077:
        answer.has_setcrtouch = 1;
        break;
    case 6093:
        answer.has_resonancetest = 1;
        break;
    case 6123:
        answer.has_belttension = 1;
        break;
    case 6125:
        answer.has_cuttercalibrate = 1;
        break;
    case 6127:
        answer.has_retrymaterialbox = 1;
        break;
    case 6129:
        answer.has_clearmaterialbox = 1;
        break;
    case 6131:
        answer.has_retrymotor = 1;
        break;
    case 6095:
        answer.has_quietmode = 1;
        break;
    case 6097:
        answer.loadmaterial = &load;
        break;
    case 6099:
        answer.quitmaterial = &quit;
        break;
    case 6101:
        answer.has_lasercalibration = 1;
        break;
    case 6105:
        answer.excludeobject = &object;
        break;
    case 6113:
        answer.bedmeshinfo = &mesh;
        break;
    case 6107:
        answer.devmaintain = &maintain;
        break;
    case 6109:
        answer.hwconfig = &hardware;
        break;
    case 6505:
        answer.has_startwarmup = 1;
        break;
    case 6507:
        answer.has_startautopid = 1;
        break;
    case 6511:
        answer.startupgrade = &upgrade;
        break;
    case 6513:
        answer.cancelupgrade = &upgrade;
        break;
    case 6521:
        answer.has_uploadlocalvideo = 1;
        break;
    case 8103:
        answer.connectwifi = &network;
        break;
    case 8105:
        answer.connectsavewifi = &network;
        break;
    case 8109:
        answer.disconnectwifi = &network;
        break;
    case 8111:
        answer.removewifi = &network;
        break;
    case 8501:
        answer.has_multicolorautomatch = 1;
        break;
    case 6117:
        answer.loadmulticolormaterial = &load;
        break;
    case 6119:
        answer.quitmulticolormaterial = &quit;
        break;
    case 6121:
        answer.refreshmaterial = &refresh;
        break;
    case 8512:
        answer.has_enablecfs = 1;
        break;
    case 6133:
        answer.aipre = &prefer;
        break;
    case 8510:
        answer.modifymaterial = &material;
        break;
    case 6135:
        answer.has_gcodemacro = 1;
        break;
    case 6154:
        answer.has_doublezcalibrate = 1;
        break;
    default:
        logcImpl(2, "Display/DisplayManager.c:751", "msg cmd file !!! origin %d, cmd %d\n", msg->origin, msg->cmd);
        break;
    }
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 337, dis_control_print, &answer);
    DisplaySendToServer(&frame, size);
    gcode_cmd_res__free_unpacked(request, NULL);
}

static void UserDisGetGcodeListReq(MsgFrame *msg)
{
    GetGcodeFIleList *request = get_gcode_file_list__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:773", "unpack failed\n");
        return;
    }
    logcImpl(1, "Display/DisplayManager.c:778", "traverse sort = %d, path = %s", request->sort, request->path.data);
    if (request->path.len <= 3) {
        logcImpl(2, "Display/DisplayManager.c:780", "traverse path fail\n");
        LocalGcodeInfo info = LOCAL_GCODE_INFO__INIT;
        info.has_result = 1;
        info.result = 0;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 309, local_gcode_info, &info);
        DisplaySendToServer(&frame, size);
    } else {
        MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 6136, msg);
        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    }
    get_gcode_file_list__free_unpacked(request, NULL);
}

static void UserDisGetGcodeImageReq(MsgFrame *msg)
{
    LocalGcodeInfo *request = local_gcode_info__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:807", "unpack failed\n");
        return;
    }
    ControlRange range = CONTROL_RANGE__INIT;
    range.has_start = 1;
    range.start = request->optstart;
    range.has_end = 1;
    range.end = request->optend;
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 6138, control_range, &range);
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    local_gcode_info__free_unpacked(request, NULL);
}

static void UserDisGetGcodePhotoReq(MsgFrame *msg)
{
    SendString *request = send_string__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:834", "unpack failed\n");
        return;
    }
    logcImpl(1, "Display/DisplayManager.c:838", "choose print file = %s", request->str.data);
    PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6140, request->str);
    send_string__free_unpacked(request, NULL);
}

static void UserDisGetNozzlePositionReq(MsgFrame *msg)
{
    (void)msg;
    GcodeCmd cmd = GCODE_CMD__INIT;
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 6142, gcode_cmd, &cmd);
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
}

static void DisSendMaterialPrefer(MsgFrame *msg)
{
    MaterialPreferList *request = material_prefer_list__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:876", "unpack failed\n");
        return;
    }
    MaterialPreferList prefer = MATERIAL_PREFER_LIST__INIT;
    SaveFileGetMaterialPrefer(request, &prefer);
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 317, material_prefer_list, &prefer);
    DisplaySendToServer(&frame, size);
    SaveFileFreeMaterialPrefer(&prefer);
    material_prefer_list__free_unpacked(request, NULL);
}

static void DisSendAutoPidPrefer(MsgFrame *msg)
{
    TempAutoPidPreferList *request = temp_auto_pid_prefer_list__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:903", "unpack failed\n");
        return;
    }
    TempAutoPidPreferList prefer = TEMP_AUTO_PID_PREFER_LIST__INIT;
    SaveFileGetAutoPidPrefer(request, &prefer);
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 319, temp_auto_pid_prefer_list, &prefer);
    DisplaySendToServer(&frame, size);
    SaveFileFreeAutoPidPrefer(&prefer);
    temp_auto_pid_prefer_list__free_unpacked(request, NULL);
}

static void DisSendDelayImagePrefer(MsgFrame *msg)
{
    (void)msg;
    DelayImagePrefer prefer = DELAY_IMAGE_PREFER__INIT;
    SaveFileGetDelayImagePrefer(&prefer);
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 321, delay_image_prefer, &prefer);
    DisplaySendToServer(&frame, size);
}

static void DisSendPowerLossPrefer(MsgFrame *msg)
{
    (void)msg;
    PowerLossPrefer prefer = POWER_LOSS_PREFER__INIT;
    SaveFileGetPowerLossPrefer(&prefer);
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 323, power_loss_prefer, &prefer);
    DisplaySendToServer(&frame, size);
}

static void DisSendAiControlPrefer(MsgFrame *msg)
{
    (void)msg;
    AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
    SaveFileGetAiControlPrefer(&prefer);
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 325, ai_control_prefer, &prefer);
    DisplaySendToServer(&frame, size);
}

static void UserDisGetWifiInfoReq(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 8106, msg);
    MSG_SEND(MSG_ORIGIN_WIFI, frame, size);
}

static void UserDisScanWifiReq(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 8100, msg);
    MSG_SEND(MSG_ORIGIN_WIFI, frame, size);
}

static void UserDisGetUpgradeInfoReq(MsgFrame *msg)
{
    logcImpl(1, "Display/DisplayManager.c:1001", "App Get Device upgrade Info Res");
    UpgradeInfoList *request = upgrade_info_list__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:1004", "unpack failed\n");
        return;
    }
    if (request->ota != NULL) {
        MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 6508, msg);
        MSG_SEND(MSG_ORIGIN_APP, frame, size);
    }
    if (request->local != NULL) {
        MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 6508, msg);
        MSG_SEND(MSG_ORIGIN_UPGRADE, frame, size);
    }
    upgrade_info_list__free_unpacked(request, NULL);
}

static void UserDisGetUserCxyInfoReq(MsgFrame *msg)
{
    (void)msg;
    logcImpl(1, "Display/DisplayManager.c:1029", "User Dis Get User Cxy Info Req");
    MSG_FRAME_EMPTY(MSG_ORIGIN_DISPLAY, 6524);
    MSG_SEND(MSG_ORIGIN_APP, frame, size);
}

static void UserDisGetGsensorExistReq(MsgFrame *msg)
{
    logcImpl(1, "Display/DisplayManager.c:1041", "User Dis Get Gsensor Exist Req");
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 6145, msg);
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
}

static void UserDisGetBoxSensorsReq(MsgFrame *msg)
{
    logcImpl(1, "Display/DisplayManager.c:1053", "User Dis Get box sensors Req");
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 6147, msg);
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
}

int UserDisCheckAndHandleFaultCode(MsgFrame *msg)
{
    DisControlPrint *request = dis_control_print__unpack(NULL, msg->len, msg->data);
    size_t count = CountProtobufMessageFields((ProtobufCMessage *)request);
    if (count == 0) {
        logcImpl(1, "Display/DisplayManager.c:1072", "UserDisCheckAndHandleFaultCode has_count=%ld", count);
        dis_control_print__free_unpacked(request, NULL);
        return 1;
    }
    DeviceStateFault current = ShareStateGetFault();
    if (current.code != 2060) {
        saveFault = current;
        logcImpl(1, "Display/DisplayManager.c:1080", "UserDisCheckAndHandleFaultCode saveFault.code=%d",
                 saveFault.code);
    }
    if (request->has_clearfaultcode) {
        if (request->has_popup_fault_code) {
            logcImpl(1, "Display/DisplayManager.c:1086", "UserDisCheckAndHandleFaultCode set clearfaultcode=%d",
                     request->clearfaultcode);
            DeviceStateFault popup = saveFault;
            popup.isProcessed = true;
            popup.code = request->popup_fault_code;
            ShareStateSetFaultPopup(popup);
            SaveFileAddFault(popup);
            logcImpl(1, "Display/DisplayManager.c:1092",
                     "UserDisCheckAndHandleFaultCode currentPopupFault.code=%d currentPopupFault.isProcessed=%d",
                     popup.code, popup.isProcessed);
        }
    } else {
        if (request->nozzletemp != NULL) {
            logcImpl(1, "Display/DisplayManager.c:1097", "UserDisCheckAndHandleFaultCode set nozzle temp");
            if (saveFault.code == 2515 || saveFault.code == 2564 || saveFault.code == 109) {
                DeviceStateFault fault = ShareStateGetFaultPopup();
                fault.isProcessed = false;
                fault.code = 0;
                ShareStateSetFaultPopup(fault);
                logcImpl(1, "Display/DisplayManager.c:1104",
                         "UserDisCheckAndHandleFaultCode currentPopupFault.code=%d currentPopupFault.isProcessed=%d",
                         fault.code, fault.isProcessed);
                DeviceStateFault none = {0};
                ShareStateSetFault(none);
                dis_control_print__free_unpacked(request, NULL);
                return 0;
            }
        }
        if (request->bedtemp != NULL) {
            logcImpl(1, "Display/DisplayManager.c:1113", "UserDisCheckAndHandleFaultCode set bed temp");
            if (saveFault.code == 2516) {
                DeviceStateFault fault = ShareStateGetFaultPopup();
                fault.isProcessed = false;
                fault.code = 0;
                ShareStateSetFaultPopup(fault);
                logcImpl(1, "Display/DisplayManager.c:1120",
                         "UserDisCheckAndHandleFaultCode currentPopupFault.code=%d currentPopupFault.isProcessed=%d",
                         fault.code, fault.isProcessed);
                DeviceStateFault none = {0};
                ShareStateSetFault(none);
                dis_control_print__free_unpacked(request, NULL);
                return 0;
            }
        }
        if (request->has_returnhome || request->has_axismove) {
            if (request->has_returnhome) {
                logcImpl(1, "Display/DisplayManager.c:1130", "UserDisCheckAndHandleFaultCode set return home = %s",
                         request->returnhome.data);
            }
            if (request->has_axismove) {
                logcImpl(1, "Display/DisplayManager.c:1133", "UserDisCheckAndHandleFaultCode set axis move = %s",
                         request->axismove.data);
            }
            if (saveFault.code == 2566 || saveFault.code == 2567 || saveFault.code == 2568) {
                DeviceStateFault fault = ShareStateGetFaultPopup();
                fault.isProcessed = false;
                fault.code = 0;
                ShareStateSetFaultPopup(fault);
                logcImpl(1, "Display/DisplayManager.c:1141",
                         "UserDisCheckAndHandleFaultCode currentPopupFault.code=%d currentPopupFault.isProcessed=%d",
                         fault.code, fault.isProcessed);
                DeviceStateFault none = {0};
                ShareStateSetFault(none);
                dis_control_print__free_unpacked(request, NULL);
                return 0;
            }
        }
        if (request->has_enablecfs || request->has_multicolorautomatch || request->has_quietmode) {
            dis_control_print__free_unpacked(request, NULL);
            return 1;
        }
        if (saveFault.code == 2515 || saveFault.code == 2516 || saveFault.code == 2564 || saveFault.code == 2000 ||
            saveFault.code == 2001 || saveFault.code == 2060 || saveFault.code == 2093 || saveFault.code == 3000 ||
            saveFault.code == 3001 || saveFault.code == 3002 || saveFault.code == 3003) {
            DeviceStateFault fault = ShareStateGetFaultPopup();
            fault.isProcessed = false;
            if (saveFault.code == 2564) {
                fault.code = 2060;
            }
            ShareStateSetFaultPopup(fault);
            logcImpl(
                1, "Display/DisplayManager.c:1175",
                "UserDisCheckAndHandleFaultCode serious_error currentPopupFault.code=%d currentPopupFault.isProcessed=%d",
                fault.code, fault.isProcessed);
            DeviceStateFault none = {0};
            ShareStateSetFault(none);
            dis_control_print__free_unpacked(request, NULL);
            return 0;
        }
        if (saveFault.code != 109) {
            DeviceStateFault fault = ShareStateGetFaultPopup();
            fault.isProcessed = false;
            fault.code = 0;
            ShareStateSetFaultPopup(fault);
            logcImpl(
                1, "Display/DisplayManager.c:1186",
                "UserDisCheckAndHandleFaultCode no_serious_error currentPopupFault.code=%d currentPopupFault.isProcessed=%d",
                fault.code, fault.isProcessed);
            DeviceStateFault none = {0};
            ShareStateSetFault(none);
        }
    }
    dis_control_print__free_unpacked(request, NULL);
    return 1;
}

static void UserDisControlPrintReq(MsgFrame *msg)
{
    DisControlPrint *request = dis_control_print__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:1212", "unpack failed\n");
        return;
    }
    ProcessTriEndMessageForFilter(msg);
    if (request->nozzletemp != NULL) {
        logcImpl(1, "Display/DisplayManager.c:1221", "dis set nozzle temp");
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 6044, extruder, request->nozzletemp);
    }
    if (request->bedtemp != NULL) {
        logcImpl(1, "Display/DisplayManager.c:1230", "dis set bed temp");
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 6046, heater_bed, request->bedtemp);
    }
    if (request->has_speedmultiple) {
        logcImpl(1, "Display/DisplayManager.c:1239", "dis set speed multiple = %s", request->speedmultiple.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6052, request->speedmultiple);
    }
    if (request->has_flowmultiple) {
        logcImpl(1, "Display/DisplayManager.c:1253", "dis set flow multiple = %s", request->flowmultiple.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6054, request->flowmultiple);
    }
    if (request->has_axisrecoup) {
        logcImpl(1, "Display/DisplayManager.c:1267", "dis set axis recoup = %s", request->axisrecoup.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6042, request->axisrecoup);
    }
    if (request->print != NULL) {
        logcImpl(1, "Display/DisplayManager.c:1281", "dis set start print");
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 6000, mutable_type_data, request->print);
    }
    if (request->has_printctr) {
        logcImpl(1, "Display/DisplayManager.c:1290", "dis set print control = %d", request->printctr);
        GcodeCmd cmd = GCODE_CMD__INIT;
        unsigned char packed[MSG_FRAME_DATA] = {0};
        size_t len = gcode_cmd__pack(&cmd, packed);
        switch (request->printctr) {
        case 1: {
            PANEL_PACKED(MSG_ORIGIN_DISPLAY, 6010);
            break;
        }
        case 2: {
            PANEL_PACKED(MSG_ORIGIN_DISPLAY, 6006);
            break;
        }
        case 3: {
            PANEL_PACKED(MSG_ORIGIN_DISPLAY, 6008);
            break;
        }
        case 4: {
            PANEL_PACKED(MSG_ORIGIN_DISPLAY, 6500);
            break;
        }
        case 5: {
            PANEL_PACKED(MSG_ORIGIN_DISPLAY, 6502);
            break;
        }
        case 6: {
            PANEL_PACKED(MSG_ORIGIN_DISPLAY, 6528);
            break;
        }
        }
    }
    if (request->has_returnhome) {
        logcImpl(1, "Display/DisplayManager.c:1333", "dis set return home = %s", request->returnhome.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6012, request->returnhome);
    }
    if (request->has_axismove) {
        logcImpl(1, "Display/DisplayManager.c:1347", "dis set axis move = %s", request->axismove.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6014, request->axismove);
    }
    if (request->has_motorlock) {
        logcImpl(1, "Display/DisplayManager.c:1361", "dis set motor lock = %d", request->motorlock);
        PANEL_NUMBER(MSG_ORIGIN_DISPLAY, 6032, request->motorlock);
    }
    if (request->fancontrol != NULL) {
        logcImpl(1, "Display/DisplayManager.c:1374", "dis set fan control");
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 6018, multi_fan, request->fancontrol);
    }
    if (request->has_stopallheating) {
        logcImpl(1, "Display/DisplayManager.c:1383", "dis set stop all heating");
        PANEL_SIGNAL(MSG_ORIGIN_DISPLAY, 6024);
    }
    if (request->has_materialdelect) {
        logcImpl(1, "Display/DisplayManager.c:1390", "dis set material delect = %s", request->materialdelect.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6072, request->materialdelect);
    }
    if (request->has_powerlosssw) {
        logcImpl(1, "Display/DisplayManager.c:1404", "dis set power loss = %s", request->powerlosssw.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6074, request->powerlosssw);
    }
    if (request->has_stepvalue) {
        logcImpl(1, "Display/DisplayManager.c:1418", "dis set step value = %s", request->stepvalue.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6056, request->stepvalue);
    }
    if (request->has_acceleration) {
        logcImpl(1, "Display/DisplayManager.c:1432", "dis set max acceleration = %s", request->acceleration.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6058, request->acceleration);
    }
    if (request->has_maxjerk) {
        logcImpl(1, "Display/DisplayManager.c:1446", "dis set max jerk = %s", request->maxjerk.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6062, request->maxjerk);
    }
    if (request->has_maxspeed) {
        logcImpl(1, "Display/DisplayManager.c:1460", "dis set max speed = %s", request->maxspeed.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6060, request->maxspeed);
    }
    if (request->has_maxcorner) {
        logcImpl(1, "Display/DisplayManager.c:1474", "dis set max corner = %s", request->maxcorner.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6064, request->maxcorner);
    }
    if (request->has_pressureadvance) {
        logcImpl(1, "Display/DisplayManager.c:1488", "dis set pressure advance = %s", request->pressureadvance.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6066, request->pressureadvance);
    }
    if (request->has_smoothtime) {
        logcImpl(1, "Display/DisplayManager.c:1502", "dis set smooth time = %s", request->smoothtime.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6068, request->smoothtime);
    }
    if (request->has_hotendpid) {
        logcImpl(1, "Display/DisplayManager.c:1517", "dis set hotend pid = %s", request->hotendpid.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6048, request->hotendpid);
    }
    if (request->has_bedpid) {
        logcImpl(1, "Display/DisplayManager.c:1531", "dis set bed pid = %s", request->bedpid.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6050, request->bedpid);
    }
    if (request->has_axisoffset) {
        logcImpl(1, "Display/DisplayManager.c:1545", "dis set axis offset = %s", request->axisoffset.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6078, request->axisoffset);
    }
    if (request->has_manuallevel) {
        logcImpl(1, "Display/DisplayManager.c:1559", "dis set manual level = %s", request->manuallevel.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6016, request->manuallevel);
    }
    if (request->has_autolevel) {
        logcImpl(1, "Display/DisplayManager.c:1573", "dis set auto level, ponits = %d", request->autolevel);
        PANEL_NUMBER(MSG_ORIGIN_DISPLAY, 6026, request->autolevel);
    }
    if (request->has_autolevelpoints) {
        logcImpl(1, "Display/DisplayManager.c:1586", "dis set auto level points = %s", request->autolevelpoints.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6028, request->autolevelpoints);
    }
    if (request->has_setcrtouch) {
        logcImpl(1, "Display/DisplayManager.c:1600", "dis set CR touch = %s", request->setcrtouch.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6076, request->setcrtouch);
    }
    if (request->has_savepara) {
        logcImpl(1, "Display/DisplayManager.c:1614", "dis set save para");
        PANEL_SIGNAL(MSG_ORIGIN_DISPLAY, 6080);
    }
    if (request->has_insertfilament) {
        logcImpl(1, "Display/DisplayManager.c:1621", "dis set recover temp");
        PANEL_SIGNAL(MSG_ORIGIN_DISPLAY, 6082);
    }
    if (request->has_gcodemacro) {
        logcImpl(1, "Display/DisplayManager.c:1628", "dis run gcode macro = %s", request->gcodemacro.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6084, request->gcodemacro);
    }
    if (request->has_consolectl) {
        logcImpl(1, "Display/DisplayManager.c:1642", "dis console control = %s", request->consolectl.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6086, request->consolectl);
    }
    if (request->has_restartklipper) {
        logcImpl(1, "Display/DisplayManager.c:1656", "dis set restart klipper");
        PANEL_SIGNAL(MSG_ORIGIN_DISPLAY, 6088);
    }
    if (request->has_firmwarerestart) {
        logcImpl(1, "Display/DisplayManager.c:1663", "dis set firmware restart");
        PANEL_SIGNAL(MSG_ORIGIN_DISPLAY, 6090);
    }
    if (request->has_resonancetest) {
        logcImpl(1, "Display/DisplayManager.c:1670", "dis set resonance test = %s", request->resonancetest.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6092, request->resonancetest);
    }
    if (request->has_belttension) {
        logcImpl(1, "Display/DisplayManager.c:1684", "dis set belt tension = %s", request->belttension.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6122, request->belttension);
    }
    if (request->has_cuttercalibrate) {
        logcImpl(1, "Display/DisplayManager.c:1698", "dis set cutter calibrate = %s", request->cuttercalibrate.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6124, request->cuttercalibrate);
    }
    if (request->devmaintain != NULL) {
        logcImpl(1, "Display/DisplayManager.c:1712", "dis set device maintain");
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 6106, set_maintain_item, request->devmaintain);
    }
    if (request->hwconfig != NULL) {
        logcImpl(1, "Display/DisplayManager.c:1721", "dis set hardware config");
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 6108, modify_hw_config, request->hwconfig);
    }
    if (request->has_retrymaterialbox) {
        logcImpl(1, "Display/DisplayManager.c:1730", "dis set retry material box");
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6126, request->retrymaterialbox);
    }
    if (request->has_clearmaterialbox) {
        logcImpl(1, "Display/DisplayManager.c:1744", "dis set clear material box");
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6128, request->clearmaterialbox);
    }
    if (request->has_retrymotor) {
        logcImpl(1, "Display/DisplayManager.c:1758", "dis set retry motor");
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6130, request->retrymotor);
    }
    if (request->excludeobject != NULL) {
        logcImpl(1, "Display/DisplayManager.c:1772", "dis set exclude object");
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 6104, mutable_type_data, request->excludeobject);
    }
    if (request->bedmeshinfo != NULL) {
        logcImpl(1, "Display/DisplayManager.c:1781", "dis set bed mesh info");
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 6112, mutable_type_data, request->bedmeshinfo);
    }
    if (request->has_systemreset) {
        logcImpl(1, "Display/DisplayManager.c:1791", "dis set system reset = %d", request->systemreset);
        PANEL_NUMBER(MSG_ORIGIN_DISPLAY, 6514, request->systemreset);
    }
    if (request->syssetting != NULL) {
        SystemSetting *wanted = request->syssetting;
        SystemConfigProto config = SYSTEM_CONFIG_PROTO__INIT;
        if (wanted->has_autooff) {
            logcImpl(1, "Display/DisplayManager.c:1808", "dis set auto power off = %d", wanted->autooff);
            config.has_auto_power_off = 1;
            config.auto_power_off = wanted->autooff;
        }
        if (wanted->has_selftest) {
            logcImpl(1, "Display/DisplayManager.c:1813", "dis set self test = %d", wanted->selftest);
            config.has_self_test_sw = 1;
            config.self_test_sw = wanted->selftest;
            if (wanted->selftest == 0) {
                PANEL_SIGNAL(MSG_ORIGIN_DISPLAY, 6102);
            }
        }
        if (wanted->has_soundsw) {
            logcImpl(1, "Display/DisplayManager.c:1824", "dis set sound sw = %d", wanted->soundsw);
            config.has_sound_sw = 1;
            config.sound_sw = wanted->soundsw;
        }
        if (wanted->has_lightsw) {
            logcImpl(1, "Display/DisplayManager.c:1829", "dis set light sw = %d", wanted->lightsw);
            config.has_light_sw = 1;
            config.light_sw = wanted->lightsw;
            SmartLedUserSetLightState(wanted->lightsw);
        }
        if (wanted->has_smartlightsw) {
            logcImpl(1, "Display/DisplayManager.c:1836", "dis set smart led sw = %d", wanted->smartlightsw);
            config.has_smart_light_sw = 1;
            config.smart_light_sw = wanted->smartlightsw;
        }
        if (wanted->has_darkupgradesw) {
            logcImpl(1, "Display/DisplayManager.c:1842", "dis set dark upgrade sw = %d", wanted->darkupgradesw);
            config.has_dark_upgrade_sw = 1;
            config.dark_upgrade_sw = wanted->darkupgradesw;
        }
        if (wanted->has_hotbedwaitsw) {
            logcImpl(1, "Display/DisplayManager.c:1848", "dis set hotbed wait sw = %d", wanted->hotbedwaitsw);
            config.has_hotbed_wait_sw = 1;
            config.hotbed_wait_sw = wanted->hotbedwaitsw;
        }
        if (wanted->has_lightvalue) {
            logcImpl(1, "Display/DisplayManager.c:1853", "dis set light value = %d", wanted->lightvalue);
            config.has_light_value = 1;
            config.light_value = wanted->lightvalue;
        }
        if (wanted->has_screensaver) {
            logcImpl(1, "Display/DisplayManager.c:1858", "dis set screensaver = %d", wanted->screensaver);
            config.has_screensaver = 1;
            config.screensaver = wanted->screensaver;
        }
        if (wanted->has_thememode) {
            logcImpl(1, "Display/DisplayManager.c:1863", "dis set theme mode = %d", wanted->thememode);
            config.has_theme_mode = 1;
            config.theme_mode = wanted->thememode;
        }
        if (wanted->has_language) {
            logcImpl(1, "Display/DisplayManager.c:1868", "dis set language = %d", wanted->language);
            config.has_language = 1;
            config.language = wanted->language;
        }
        if (wanted->has_screenvalue) {
            logcImpl(1, "Display/DisplayManager.c:1873", "dis set screen value = %d", wanted->screenvalue);
            config.has_screen_value = 1;
            config.screen_value = wanted->screenvalue;
        }
        if (wanted->has_uidirection) {
            logcImpl(1, "Display/DisplayManager.c:1878", "dis set ui direction = %d", wanted->uidirection);
            config.has_ui_direction = 1;
            config.ui_direction = wanted->uidirection;
        }
        if (wanted->has_soundsize) {
            logcImpl(1, "Display/DisplayManager.c:1883", "dis set sound size = %d", wanted->soundsize);
            config.has_sound_size = 1;
            config.sound_size = wanted->soundsize;
        }
        if (wanted->has_soundeffect) {
            logcImpl(1, "Display/DisplayManager.c:1888", "dis set sounde ffect = %d", wanted->soundeffect);
            config.has_sounde_ffect = 1;
            config.sounde_ffect = wanted->soundeffect;
        }
        if (wanted->has_fullscreen) {
            logcImpl(1, "Display/DisplayManager.c:1893", "dis set full screen = %d", wanted->fullscreen);
            config.has_full_screen = 1;
            config.full_screen = wanted->fullscreen;
        }
        if (wanted->has_timezone) {
            logcImpl(1, "Display/DisplayManager.c:1898", "dis set time zone = %s", wanted->timezone.data);
            config.has_time_zone = 1;
            config.time_zone.data = wanted->timezone.data;
            config.time_zone.len = wanted->timezone.len;
        }
        if (wanted->has_serverconfig) {
            logcImpl(1, "Display/DisplayManager.c:1904", "dis set server config = %d", wanted->serverconfig);
            config.has_server_config = 1;
            config.server_config = wanted->serverconfig;
        }
        if (wanted->has_upgraderemind) {
            logcImpl(1, "Display/DisplayManager.c:1909", "dis set upgrade remind = %d", wanted->upgraderemind);
            config.has_upgrade_remind = 1;
            config.upgrade_remind = wanted->upgraderemind;
        }
        if (wanted->has_serverlocal) {
            logcImpl(1, "Display/DisplayManager.c:1914", "dis set server local = %d", wanted->serverlocal);
            config.has_server_local = 1;
            config.server_local = wanted->serverlocal;
        }
        if (wanted->has_agreeprivacy) {
            logcImpl(1, "Display/DisplayManager.c:1919", "dis set agree privacy = %d", wanted->agreeprivacy);
            config.has_agree_privacy = 1;
            config.agree_privacy = wanted->agreeprivacy;
        }
        if (wanted->has_hostname) {
            logcImpl(1, "Display/DisplayManager.c:1924", "dis set host name = %s", wanted->hostname.data);
            config.has_host_name = 1;
            config.host_name.data = wanted->hostname.data;
            config.host_name.len = wanted->hostname.len;
        }
        if (wanted->has_datacollect) {
            logcImpl(1, "Display/DisplayManager.c:1930", "dis set data collect = %d", wanted->datacollect);
            config.has_data_collect = 1;
            config.data_collect = wanted->datacollect;
        }
        if (wanted->has_setdevicename) {
            logcImpl(1, "Display/DisplayManager.c:1935", "dis set device name = %s", wanted->setdevicename.data);
            config.has_device_name = 1;
            config.device_name.data = wanted->setdevicename.data;
            config.device_name.len = wanted->setdevicename.len;
        }
        if (wanted->has_serveropt) {
            logcImpl(1, "Display/DisplayManager.c:1943", "dis set serveropt setting = %d", wanted->serveropt);
            config.has_server_opt = 1;
            config.server_opt = wanted->serveropt;
        }
        if (wanted->has_factorytesttype) {
            logcImpl(1, "Display/DisplayManager.c:1949", "dis set factory test type = %d", wanted->factorytesttype);
            config.has_factory_test_type = 1;
            config.factory_test_type = wanted->factorytesttype;
        }
        int saved = SaveFileUpdateSystemConfig(&config);
        SystemSetting setting = SYSTEM_SETTING__INIT;
        DisControlPrint answer = DIS_CONTROL_PRINT__INIT;
        answer.has_result = 1;
        answer.result = saved;
        answer.syssetting = &setting;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 337, dis_control_print, &answer);
        DisplaySendToServer(&frame, size);
    }
    if (request->startupgrade != NULL) {
        logcImpl(1, "Display/DisplayManager.c:1970", "App Start Device upgrade Res");
        unsigned char packed[MSG_FRAME_DATA] = {0};
        size_t len = upgrade_info_list__pack(request->startupgrade, packed);
        if (request->startupgrade->ota != NULL) {
            MSG_FRAME_PACKED(MSG_ORIGIN_DISPLAY, 6510);
            MSG_SEND(MSG_ORIGIN_APP, frame, size);
        }
        if (request->startupgrade->local != NULL) {
            MSG_FRAME_PACKED(MSG_ORIGIN_DISPLAY, 6510);
            MSG_SEND(MSG_ORIGIN_UPGRADE, frame, size);
        }
    }
    if (request->cancelupgrade != NULL) {
        logcImpl(1, "Display/DisplayManager.c:1988", "App cancel Device upgrade Res");
        unsigned char packed[MSG_FRAME_DATA] = {0};
        size_t len = upgrade_info_list__pack(request->cancelupgrade, packed);
        if (request->cancelupgrade->ota != NULL) {
            MSG_FRAME_PACKED(MSG_ORIGIN_DISPLAY, 6512);
            MSG_SEND(MSG_ORIGIN_APP, frame, size);
        }
    }
    if (request->has_clearfaultcode) {
        logcImpl(1, "Display/DisplayManager.c:2001", "dis clear fault code = %d", request->clearfaultcode);
        DisControlPrint answer = DIS_CONTROL_PRINT__INIT;
        answer.has_clearfaultcode = 1;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 337, dis_control_print, &answer);
        DisplaySendToServer(&frame, size);
    }
    if (request->materialpre != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2018", "dis set material prefer");
        int saved = SaveFileSetMaterialPrefer(request->materialpre);
        MaterialPrefer prefer = MATERIAL_PREFER__INIT;
        DisControlPrint answer = DIS_CONTROL_PRINT__INIT;
        answer.has_result = 1;
        answer.result = saved;
        answer.materialpre = &prefer;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 337, dis_control_print, &answer);
        DisplaySendToServer(&frame, size);
    }
    if (request->has_startwarmup) {
        logcImpl(1, "Display/DisplayManager.c:2036", "dis set start warm up = %d", request->startwarmup);
        MaterialPrefer prefer = MATERIAL_PREFER__INIT;
        prefer.id = request->startwarmup;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 6504, material_prefer, &prefer);
        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    }
    if (request->temppidpre != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2048", "dis set temp pid prefer");
        int saved = SaveFileSetAutoPidPrefer(request->temppidpre);
        TempAutoPidPrefer prefer = TEMP_AUTO_PID_PREFER__INIT;
        DisControlPrint answer = DIS_CONTROL_PRINT__INIT;
        answer.has_result = 1;
        answer.result = saved;
        answer.temppidpre = &prefer;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 337, dis_control_print, &answer);
        DisplaySendToServer(&frame, size);
    }
    if (request->has_startautopid) {
        logcImpl(1, "Display/DisplayManager.c:2066", "dis set start auto pid = %d", request->startautopid);
        TempAutoPidPrefer prefer = TEMP_AUTO_PID_PREFER__INIT;
        prefer.id = request->startautopid;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 6506, temp_auto_pid_prefer, &prefer);
        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    }
    if (request->delayimagepre != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2078", "dis set delay image prefer");
        int saved = SaveFileSetDelayImagePrefer(request->delayimagepre);
        DelayImagePrefer prefer = DELAY_IMAGE_PREFER__INIT;
        DisControlPrint answer = DIS_CONTROL_PRINT__INIT;
        answer.has_result = 1;
        answer.result = saved;
        answer.delayimagepre = &prefer;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 337, dis_control_print, &answer);
        DisplaySendToServer(&frame, size);
    }
    if (request->powerlosspre != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2096", "dis set power loss prefer");
        int saved = SaveFileSetPowerLossPrefer(request->powerlosspre);
        PowerLossPrefer prefer = POWER_LOSS_PREFER__INIT;
        DisControlPrint answer = DIS_CONTROL_PRINT__INIT;
        answer.has_result = 1;
        answer.result = saved;
        answer.powerlosspre = &prefer;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 337, dis_control_print, &answer);
        DisplaySendToServer(&frame, size);
    }
    if (request->aipre != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2114", "dis set ai control prefer");
        int saved = SaveFileSetAiControlPrefer(request->aipre);
        AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
        DisControlPrint answer = DIS_CONTROL_PRINT__INIT;
        answer.has_result = 1;
        answer.result = saved;
        answer.aipre = &prefer;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 337, dis_control_print, &answer);
        DisplaySendToServer(&frame, size);
    }
    if (request->connectwifi != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2139", "dis set connect wifi ssid = %s, pass = %s",
                 request->connectwifi->ssid.data, request->connectwifi->pass.data);
        NetworksInfo network = NETWORKS_INFO__INIT;
        network.has_ssid = 1;
        network.ssid.data = request->connectwifi->ssid.data;
        network.ssid.len = request->connectwifi->ssid.len;
        network.has_pass = 1;
        network.pass.data = request->connectwifi->pass.data;
        network.pass.len = request->connectwifi->pass.len;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 8102, networks_info, &network);
        MSG_SEND(MSG_ORIGIN_WIFI, frame, size);
    }
    if (request->connectsavewifi != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2156", "dis set connect save wifi ssid = %s",
                 request->connectsavewifi->ssid.data);
        NetworksInfo network = NETWORKS_INFO__INIT;
        network.has_ssid = 1;
        network.ssid.data = request->connectsavewifi->ssid.data;
        network.ssid.len = request->connectsavewifi->ssid.len;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 8104, networks_info, &network);
        MSG_SEND(MSG_ORIGIN_WIFI, frame, size);
    }
    if (request->disconnectwifi != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2170", "dis set disconnect wifi");
        MSG_FRAME_EMPTY(MSG_ORIGIN_DISPLAY, 8108);
        MSG_SEND(MSG_ORIGIN_WIFI, frame, size);
    }
    if (request->removewifi != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2177", "dis set remove save wifi ssid = %s",
                 request->removewifi->ssid.data);
        NetworksInfo network = NETWORKS_INFO__INIT;
        network.has_ssid = 1;
        network.ssid.data = request->removewifi->ssid.data;
        network.ssid.len = request->removewifi->ssid.len;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 8110, networks_info, &network);
        MSG_SEND(MSG_ORIGIN_WIFI, frame, size);
    }
    if (request->has_quietmode) {
        logcImpl(1, "Display/DisplayManager.c:2191", "dis set quietmode test = %d", request->quietmode);
        PANEL_NUMBER(MSG_ORIGIN_DISPLAY, 6094, request->quietmode);
    }
    if (request->loadmaterial != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2204", "dis set load material");
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 6096, load_quit_material, request->loadmaterial);
    }
    if (request->quitmaterial != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2213", "dis set quit material");
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 6098, load_quit_material, request->quitmaterial);
    }
    if (request->loadmulticolormaterial != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2222", "dis set load multicolor material");
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 6116, load_quit_material, request->loadmulticolormaterial);
    }
    if (request->quitmulticolormaterial != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2231", "dis set quit multicolor material");
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 6118, load_quit_material, request->quitmulticolormaterial);
    }
    if (request->has_uploadlocallog) {
        logcImpl(1, "Display/DisplayManager.c:2240", "dis upload local log");
        SendString text = SEND_STRING__INIT;
        text.str.data = request->uploadlocallog.data;
        text.str.len = request->uploadlocallog.len;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 6522, send_string, &text);
        MSG_SEND(MSG_ORIGIN_APP, frame, size);
    }
    if (request->has_uploadlocalvideo) {
        logcImpl(1, "Display/DisplayManager.c:2253", "dis upload local video");
        SendString text = SEND_STRING__INIT;
        text.str.data = request->uploadlocalvideo.data;
        text.str.len = request->uploadlocalvideo.len;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 6520, send_string, &text);
        MSG_SEND(MSG_ORIGIN_APP, frame, size);
    }
    if (request->has_updateusercxyinfo) {
        ActiveRestartAppServer();
        ShareStateSetMqttState(6);
        DisControlPrint answer = DIS_CONTROL_PRINT__INIT;
        answer.has_result = 1;
        answer.result = 1;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 337, dis_control_print, &answer);
        DisplaySendToServer(&frame, size);
    }
    if (request->has_lasercalibration) {
        logcImpl(1, "Display/DisplayManager.c:2283", "dis set laser calibration");
        PANEL_SIGNAL(MSG_ORIGIN_DISPLAY, 6100);
    }
    if (request->has_multicolorautomatch) {
        logcImpl(1, "Display/DisplayManager.c:2291", "dis set multicolor match = %s",
                 request->multicolorautomatch.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 8500, request->multicolorautomatch);
    }
    if (request->modifymaterial != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2306", "dis modify material info");
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 8509, mutable_type_data, request->modifymaterial);
    }
    if (request->chambertargettemp != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2317", "dis set chamber  temp");
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 6114, chamber, request->chambertargettemp);
    }
    if (request->refreshmaterial != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2326", "dis set refresh material");
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 6120, refresh_rfid_material, request->refreshmaterial);
    }
    if (request->materialboxconfig != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2335", "display manager receive material box config");
        MaterialBoxConfig *config = request->materialboxconfig;
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 8514, material_box_config, config);
    }
    if (request->has_enablecfs) {
        logcImpl(1, "Display/DisplayManager.c:2347", "dis set CFS print = %d", request->enablecfs);
        PANEL_NUMBER(MSG_ORIGIN_DISPLAY, 8511, request->enablecfs);
    }
    if (request->has_doublezcalibrate) {
        logcImpl(1, "Display/DisplayManager.c:2360", "dis set double z calibrate = %s", request->doublezcalibrate.data);
        PANEL_TEXT(MSG_ORIGIN_DISPLAY, 6153, request->doublezcalibrate);
    }
    if (request->dryboxproc != NULL) {
        logcImpl(1, "Display/DisplayManager.c:2375", "dis set dry box proc");
        PANEL_MESSAGE(MSG_ORIGIN_DISPLAY, 6110, dry_box, request->dryboxproc);
    }
    dis_control_print__free_unpacked(request, NULL);
}

static void UserDisPlaySoundReq(MsgFrame *msg)
{
    if (msg == NULL || msg->data == NULL) {
        logcImpl(2, "Display/DisplayManager.c:2393", "Display sound buf is Null");
        return;
    }
    int number = atoi((char *)msg->data);
    logcImpl(1, "Display/DisplayManager.c:2398", "Display sound type = %d \n", number);
    if (number == 1) {
        ShareStatePlayAudio(1);
        return;
    }
    if (number == 2) {
        ShareStatePlayAudio(4);
    }
}

static void DisPowerLossFileAns(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:2418", "unpack failed\n");
        return;
    }
    if (request->has_cmdstr) {
        logcImpl(1, "Display/DisplayManager.c:2424", "Power loss file name = %s", request->cmdstr.data);
        SendString text = SEND_STRING__INIT;
        text.str.data = request->cmdstr.data;
        text.str.len = request->cmdstr.len;
        MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 333, send_string, &text);
        DisplaySendToServer(&frame, size);
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void DisSendPidResult(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 203, msg);
    DisplaySendToServer(&frame, size);
}

static void DisSendAutoLevelPoint(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 201, msg);
    DisplaySendToServer(&frame, size);
}

static void DisUploadLogAns(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 339, msg);
    DisplaySendToServer(&frame, size);
}

static void DisGsensorExistAns(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 345, msg);
    DisplaySendToServer(&frame, size);
}

static void DisBoxSensorsAns(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 347, msg);
    DisplaySendToServer(&frame, size);
}

static void UserDisLaserTestReq(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 6149, msg);
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
}

static void DisLaserTestAns(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 357, msg);
    DisplaySendToServer(&frame, size);
}

static void DisSend365(MsgFrame *msg)
{
    (void)msg;
    MSG_FRAME_EMPTY(MSG_ORIGIN_DISPLAY, 365);
    DisplaySendToServer(&frame, size);
}

static void UserDisAiDetectTestReq(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 6151, msg);
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
}

static void DisAiDetectTestAns(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 359, msg);
    DisplaySendToServer(&frame, size);
}

static void UserDisplayGetMaterialBoxConfigRes(MsgFrame *msg)
{
    (void)msg;
    logcImpl(1, "Display/DisplayManager.c:2538", "%s", __func__);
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
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 363, material_box_config, &answer);
    DisplaySendToServer(&frame, size);
}

static void UserDisplaySetMaterialBoxConfigAns(MsgFrame *msg)
{
    logcImpl(1, "Display/DisplayManager.c:2564", "%s", __func__);
    GcodeCmdRes *request = gcode_cmd_res__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Display/DisplayManager.c:2567", "unpack failed\n");
        return;
    }
    DisControlPrint answer = DIS_CONTROL_PRINT__INIT;
    answer.has_result = 1;
    answer.result = request->result;
    MSG_FRAME_PACK(MSG_ORIGIN_DISPLAY, 337, dis_control_print, &answer);
    DisplaySendToServer(&frame, size);
}

static void DisSendDownload(MsgFrame *msg)
{
    MSG_FRAME_COPY(MSG_ORIGIN_DISPLAY, 367, msg);
    DisplaySendToServer(&frame, size);
}

static void DisplayDispatch(void)
{
    MsgFrame msg;
    ssize_t size = msgrcv(displayQueueIn, &msg, sizeof(msg), 0, 0);
    if (size > 0) {
        if (msg.cmd != 5009 && msg.cmd != 5002 && msg.cmd != 6087 && msg.cmd != 8506 && msg.cmd != 5023) {
            logcImpl(1, "Display/DisplayManager.c:2610", "package len = %ld, origin %d, cmd %d, message len %ld", size,
                     msg.origin, msg.cmd, msg.len);
        }
        switch ((unsigned int)msg.cmd) {
        case 5000:
            DisplayOnManagerTest(&msg);
            break;
        case 301:
            DisplayOnServerTest(&msg);
            break;
        case 206:
            UserDisExportLogState(&msg);
            break;
        case 369:
            UserDisReportFault(&msg);
            break;
        case 302:
            DisSendSystemConfig(&msg);
            break;
        case 304:
            DisSendUpdataPara(&msg);
            break;
        case 306:
            DisSendDeviceState(&msg);
            break;
        case 332:
            UserDisGetPowerLossFileReq(&msg);
            break;
        case 348:
            DisSendUpgradeReboot(&msg);
            break;
        case 334:
            DisSendPrintWork(&msg);
            break;
        case 350:
            DisSendPrintObjects(&msg);
            break;
        case 308:
            UserDisGetGcodeListReq(&msg);
            break;
        case 310:
            UserDisGetGcodeImageReq(&msg);
            break;
        case 312:
            UserDisGetGcodePhotoReq(&msg);
            break;
        case 314:
            UserDisGetNozzlePositionReq(&msg);
            break;
        case 316:
            DisSendMaterialPrefer(&msg);
            break;
        case 318:
            DisSendAutoPidPrefer(&msg);
            break;
        case 320:
            DisSendDelayImagePrefer(&msg);
            break;
        case 322:
            DisSendPowerLossPrefer(&msg);
            break;
        case 324:
            DisSendAiControlPrefer(&msg);
            break;
        case 326:
            UserDisGetWifiInfoReq(&msg);
            break;
        case 328:
            UserDisScanWifiReq(&msg);
            break;
        case 330:
            UserDisGetUpgradeInfoReq(&msg);
            break;
        case 342:
            UserDisGetUserCxyInfoReq(&msg);
            break;
        case 344:
            UserDisGetGsensorExistReq(&msg);
            break;
        case 346:
            UserDisGetBoxSensorsReq(&msg);
            break;
        case 336:
            UserDisControlPrintReq(&msg);
            break;
        case 352:
            DisSendMaterialBox(&msg);
            break;
        case 354:
            DisSendMaintain(&msg);
            break;
        case 366:
            UserDisOn366(&msg);
            break;
        case 200:
            UserDisPlaySoundReq(&msg);
            break;
        case 5001:
            DisSendSystemConfig(&msg);
            break;
        case 5002:
            DisSendUpdataPara(&msg);
            break;
        case 5015:
            DisSendDelayImagePrefer(&msg);
            break;
        case 5016:
            DisSendAutoPidPrefer(&msg);
            break;
        case 5017:
            DisSendMaterialPrefer(&msg);
            break;
        case 5018:
            DisSendPowerLossPrefer(&msg);
            break;
        case 5019:
            DisSendAiControlPrefer(&msg);
            break;
        case 5009:
            DisSendDeviceState(&msg);
            break;
        case 5008:
            DisOnPrintFinish(&msg);
            break;
        case 5010:
            DisSendUpgradeProgress(&msg);
            break;
        case 5011:
            DisSendPrintWork(&msg);
            break;
        case 5020:
            DisSendResetProgress(&msg);
            break;
        case 5022:
            DisKeepUpgradeReboot(&msg);
            break;
        case 5023:
            DisSendPrintObjects(&msg);
            break;
        case 8506:
            DisSendMaterialBox(&msg);
            break;
        case 5024:
            DisSendMaintain(&msg);
            break;
        case 6035:
            DisAbsolutePositioningAns(&msg);
            break;
        case 6037:
            DisRelativePositioningAns(&msg);
            break;
        case 6137:
            DisGcodeListAns(&msg);
            break;
        case 6139:
            DisGcodeImageAns(&msg);
            break;
        case 6141:
            DisGcodePhotoAns(&msg);
            break;
        case 6143:
            DisNozzlePositionAns(&msg);
            break;
        case 8107:
            DisWifiInfoAns(&msg);
            break;
        case 8101:
            DisWifiScanAns(&msg);
            break;
        case 6517:
            DisPowerLossFileAns(&msg);
            break;
        case 6523:
            DisUploadLogAns(&msg);
            break;
        case 6146:
            DisGsensorExistAns(&msg);
            break;
        case 6148:
            DisBoxSensorsAns(&msg);
            break;
        case 6509:
            DisUpgradeInfoAns(&msg);
            break;
        case 6525:
            DisUserCxyInfoAns(&msg);
            break;
        case 6515:
            DisSystemResetAns(&msg);
            break;
        case 8508:
            DisSendMaterialInfo(&msg);
            break;
        case 5013:
            DisSendPidResult(&msg);
            break;
        case 5025:
            DisSendMesError(&msg);
            break;
        case 5014:
            DisSendAutoLevelPoint(&msg);
            break;
        case 356:
            UserDisLaserTestReq(&msg);
            break;
        case 6150:
            DisLaserTestAns(&msg);
            break;
        case 358:
            UserDisAiDetectTestReq(&msg);
            break;
        case 6152:
            DisAiDetectTestAns(&msg);
            break;
        case 8513:
            UserDisplayGetMaterialBoxConfigRes(&msg);
            break;
        case 362:
            UserDisplayGetMaterialBoxConfigRes(&msg);
            break;
        case 8515:
            UserDisplaySetMaterialBoxConfigAns(&msg);
            break;
        case 6530:
            DisSend365(&msg);
            break;
        case 5021:
            DisSendDownload(&msg);
            break;
        default:
            DisControlPrintAns(&msg);
            break;
        }
    }
}

static void DisplayEmptyQueue(void)
{
    MsgFrame msg;
    ssize_t size;
    while (1) {
        size = msgrcv(displayQueueIn, &msg, sizeof(msg), 0, IPC_NOWAIT);
        if (size == -1) {
            logcImpl(1, "Display/DisplayManager.c:2717", "The message queue has been emptied");
            break;
        }
    }
}

static void *DisplayThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "DisplayManager");
    displayQueueIn = msgget(DISPLAY_QUEUE_IN, QUEUE_FLAGS);
    if (displayQueueIn == -1) {
        logcImpl(3, "Display/DisplayManager.c:2736", "errno = %s\n", strerror(errno));
        logcImpl(3, "Display/DisplayManager.c:2737", "create manager msg queue fail\n");
    }
    displayQueueOut = msgget(DISPLAY_QUEUE_OUT, QUEUE_FLAGS);
    if (displayQueueOut == -1) {
        logcImpl(3, "Display/DisplayManager.c:2742", "errno = %s\n", strerror(errno));
        logcImpl(3, "Display/DisplayManager.c:2743", "create manager msg queue fail\n");
    }
    DisplayEmptyQueue();
    while (1) {
        DisplayDispatch();
        usleep(10000);
    }
    return NULL;
}

ManagerHandle *DisplayManagerInit(void *arg)
{
    logcImpl(1, "Display/DisplayManager.c:2765", "display manager init");
    int ret = pthread_create(&displayHandle.thread, NULL, DisplayThread, arg);
    if (ret != 0) {
        logcImpl(3, "Display/DisplayManager.c:2769", "create pthread error!\n");
        return NULL;
    }
    displayHandle.send = DisplaySend;
    return &displayHandle;
}

static int DisplaySend(void *msg, size_t len)
{
    if (displayQueueIn == -1) {
        logcImpl(2, "Display/DisplayManager.c:2787", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(displayQueueIn, msg, len, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "Display/DisplayManager.c:2794", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

static int DisplaySendToServer(void *msg, size_t len)
{
    if (displayQueueOut == -1) {
        logcImpl(2, "Display/DisplayManager.c:2810", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(displayQueueOut, msg, len, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "Display/DisplayManager.c:2817", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

int DisplayManagerExceptionHandleSemPost(void)
{
    return 0;
}
