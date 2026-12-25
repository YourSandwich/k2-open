/* What runs beside a print: the watch on fans, camera, disk and the frame's temperature every 10 ms, the push of the device's
 * state to screen, app and LAN page, the requests klippy gets after each connection, the faults with their own cures (one
 * of them writes a board's firmware), the timelapse, and the camera checks, each in a thread. GPLv3. */
#define _GNU_SOURCE
#include "AppPrint.h"

#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#include <json-c/json.h>

#include "AiDetectModule.h"
#include "AiMode.h"
#include "AppModeSdPrint.h"
#include "ConfigAnl.h"
#include "Controller.h"
#include "ControllerFsm.h"
#include "DataTracking.h"
#include "DiskInfo.h"
#include "FaultCodeFilterManager.h"
#include "FileManager.h"
#include "FileSystem.h"
#include "GcodeCmdResAnl.h"
#include "Main.h"
#include "MasterServer.pb-c.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "PastaDetectV2.h"
#include "PastaDetectV2Adapter.h"
#include "PrintControl.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "SocketKlipper.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "TimeUtils.h"
#include "common.h"
#include "interpolate.h"
#include "logc.h"
#include "multiColor.h"
#include "smartLed.h"

/* contracts/commands.md */
#define CMD_STATE_CHANGED 5009
#define CMD_DELAY_IMAGE_READY 5012
#define CMD_PAUSE 6006
#define CMD_LIGHT 6022
#define CMD_FIRMWARE_RESTART 6090
#define CMD_PRINT_ENDED 8511

#define AI_RESULTS 20

#ifdef SYSTEM_LIBAVFORMAT /* the Makefile's, against another version than stock's */
#include <libavformat/avformat.h>
#else
/* FFmpeg 4.3's libavformat: its context as far as the duration. */
typedef struct AVFormatContext {
    unsigned char opaque000[1072];
    int64_t duration; /* us */
} AVFormatContext;

#ifdef WITHOUT_LIBAVFORMAT /* the Makefile's VIDEO=: no video can be opened, so its length stays unknown */
#define avformat_open_input(context, url, format, options) ((void)(context), -1)
#define avformat_find_stream_info(context, options) (-1)
#define avformat_close_input(context) ((void)(context))
#else
int avformat_open_input(AVFormatContext **context, const char *url, void *format, void *options);
int avformat_find_stream_info(AVFormatContext *context, void *options);
void avformat_close_input(AVFormatContext **context);
#endif
#endif

typedef struct FanStatus {
    int unused00;
    int stableCount; /* seconds it runs, or stands when negative */
    bool isRunning;
    unsigned long long checkedMs;
    unsigned long long shownMs;
} FanStatus;

typedef struct VideoInfo {
    char path[256];
    int duration; /* s */
    int unused104;
} VideoInfo;

typedef struct MorphHeat {
    int nozHeatTime; /* s; nothing counts it up */
    int bedHeatTime;
    int morphState;
} MorphHeat;

typedef struct PastaDetectV2Args {
    int camera;
    float threshold;
} PastaDetectV2Args;

static bool isFirstBatch = true;
static AiControlPrefer ai = AI_CONTROL_PREFER__INIT;
static bool isCameraMissAllowed = true;
static FanStatus hotendFan = {0, 0, true, 0, 0};
static FanStatus boardFan = {0, 0, true, 0, 0};
static FanStatus modelFan = {0, 0, true, 0, 0};
static bool isCameraChecked = true;
static bool isCameraPinRead = true;
static int lastKlipperStatus = -1;
static bool isCameraBooting = true;
static int publishTicks;
static DeviceState lastState;
static int cmd5006Value;
static char isHandshakePending;
static int aiCamera;
static bool isPastaRunning;
static bool isPastaV2Running;
static bool isWarpRunning;
static bool isBlobRunning;
static bool isModelDetachRunning;
static int lastPastaCount;
static int lastWarpCount;
static int lastBlobCount;
static int lastModelDetachCount;
static int pastaHits;
static int pastaSum;
static int lastPastaSum;
static AppPrintFault lastFault;
static int upgradeBoard; /* 1 the mainboard, 2 the nozzle board, 3 the bed board */
static bool isCaptureRunning;
static bool isLayerCaptureRunning;
static bool isMorphRefreshed;
static int captureLayer;
static int faultCodeCount;
static int faultCodes[512];
static bool isCameraReset;
static unsigned int cameraMisses;

/* Pause the print, as the screen's button does. */
#define SEND_PAUSE()                                                                                                   \
    GcodeCmd gcodeCmd = GCODE_CMD__INIT;                                                                               \
    unsigned char packed[8192] = {0};                                                                                  \
    size_t len = gcode_cmd__pack(&gcodeCmd, packed);                                                                   \
    MsgFrame frame;                                                                                                    \
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, CMD_PAUSE, packed, len);                                              \
    size_t size = len + 16;                                                                                            \
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size)

/* Read the table ai_engine prints: a line with the number of rows, one with the titles, then the rows. */
#define READ_AI_RESULTS(output, results, max, failLine, valueLine)                                                     \
    char *head = strstr(output, "ai detection completed");                                                             \
    if (head == NULL) {                                                                                                \
        logcImpl(2, failLine, "ai detection fail\n");                                                                  \
        return -1;                                                                                                     \
    }                                                                                                                  \
    char *number = strtok(head + 30, "\n");                                                                            \
    int rows = atoi(number);                                                                                           \
    if (rows < 0) {                                                                                                    \
        logcImpl(2, valueLine, "ai detection no valid value\n");                                                       \
        return -1;                                                                                                     \
    }                                                                                                                  \
    char lines[rows][512];                                                                                             \
    bzero(lines, sizeof(lines));                                                                                       \
    char *line = strtok(NULL, "\n");                                                                                   \
    for (int i = 0; i < rows; i++) {                                                                                   \
        line = strtok(NULL, "\n");                                                                                     \
        if (line == NULL) {                                                                                            \
            continue;                                                                                                  \
        }                                                                                                              \
        strcat(lines[i], line);                                                                                        \
    }                                                                                                                  \
    int count = rows < max ? rows : max;                                                                               \
    for (int i = 0; i < count; i++) {                                                                                  \
        int column = 0;                                                                                                \
        char columns[10][64] = {0};                                                                                    \
        char *text = strtok(lines[i], "\t");                                                                           \
        while (text != NULL) {                                                                                         \
            strcat(columns[column++], text);                                                                           \
            text = strtok(NULL, "\t");                                                                                 \
        }                                                                                                              \
        results[i].label = atoi(columns[1]);                                                                           \
        results[i].prob = atof(columns[2]);                                                                            \
        results[i].rectX = atof(columns[3]);                                                                           \
        results[i].rectY = atof(columns[4]);                                                                           \
        results[i].rectWidth = atof(columns[5]);                                                                       \
        results[i].rectHeight = atof(columns[6]);                                                                      \
    }                                                                                                                  \
    return count

#define LOG_AI_RESULTS(line, name)                                                                                     \
    for (int i = 0; i < count; i++) {                                                                                  \
        logcImpl(1, line,                                                                                              \
                 name "; label = %d, prob = %f, obj_rect_x = %f, obj_rect_y = %f, obj_rect_w = %f, obj_rect_h = %f",   \
                 results[i].label, results[i].prob, results[i].rectX, results[i].rectY, results[i].rectWidth,          \
                 results[i].rectHeight);                                                                               \
    }

static int AppPrintShakehands(void);
static void AppPrintPastaV2Tick(void);
static void AppPrintStartPasta(int camera);
static void AppPrintStartPastaV2(int camera, float threshold);

static int AppPrintPastaVersion(void)
{
    return 1;
}

static bool AppPrintUsesPastaV2(void)
{
    return AppPrintPastaVersion() == 1;
}

static bool AppPrintIsAiIdle(void)
{
    return !isPastaRunning && !isPastaV2Running && !isWarpRunning && !isBlobRunning && !isModelDetachRunning;
}

void AppPrintSetDevMode(unsigned int mode)
{
    logcImpl(1, "Control/AppPrint.c:158", "user change dev mode = %d", mode);
    ControllerFsmSetMode(mode);
    ShareStateSetDevMode(mode);
}

int AppPrintGetDevMode(void)
{
    return ShareStateGetDeviceState().devMode;
}

void AppPrintSetDevState(unsigned int state)
{
    logcImpl(1, "Control/AppPrint.c:182", "user change dev state = %d", state);
    ShareStateSetPrintState(state);
}

int AppPrintGetDevState(void)
{
    return ShareStateGetDeviceState().printState;
}

void AppPrintSetLastFault(AppPrintFault fault)
{
    lastFault = fault;
}

AppPrintFault AppPrintGetLastFault(void)
{
    return lastFault;
}

static void AppPrintSetLastDeviceFault(DeviceStateFault fault)
{
    lastFault.fault = fault;
}

void AppPrintEnterIdle(void)
{
    bzero(&lastFault.user, sizeof(lastFault.user));
}

static void AppPrintAddFaultCode(int code)
{
    faultCodes[faultCodeCount++] = code;
}

void AppPrintClearFaultCodes(void)
{
    faultCodeCount = 0;
    bzero(faultCodes, sizeof(faultCodes));
}

int AppPrintHasMotorError(void)
{
    for (int i = 0; i < faultCodeCount; i++) {
        if (faultCodes[i] > 2780 && faultCodes[i] <= 2830) {
            logcImpl(2, "Control/AppPrint.c:255", "The current print has a motor error [%d]\n", faultCodes[i]);
            return 1;
        }
    }
    return 0;
}

void AppPrintRequestMorphRefresh(void)
{
    isMorphRefreshed = true;
}

int AppPrintOnCmd5006(void)
{
    cmd5006Value = 500;
    return 0;
}

int AppPrintSetHandshakePending(char pending)
{
    isHandshakePending = pending;
    return 0;
}

static unsigned long long AppPrintNowMs(void)
{
    TimeUtils *utils = TimeUtilsCreate();
    unsigned long long now = utils->nowMs(utils);
    TimeUtilsDestroy(utils);
    return now;
}

static void AppPrintHandshakeTick(void)
{
    static int handshakeTicks;

    if (isHandshakePending) {
        handshakeTicks++;
        if (handshakeTicks >= 100) {
            handshakeTicks = 0;
            AppPrintShakehands();
        }
    } else {
        handshakeTicks = 0;
    }
}

static bool AppPrintIsKlipperRunning(void)
{
    static unsigned long long klipperCheckedMs;
    static bool isKlipperRunning;

    TimeUtils *utils = TimeUtilsCreate();
    unsigned long long now = utils->nowMs(utils);
    if (now - klipperCheckedMs > 30000) {
        klipperCheckedMs = now;
        if (AiDetectKlipperRuns() != 1) {
            isKlipperRunning = false;
        } else {
            isKlipperRunning = true;
        }
    }
    TimeUtilsDestroy(utils);
    return isKlipperRunning;
}

/* The old detection and the three checks nothing starts. */
static void AppPrintPastaTick(void)
{
    static int pastaTicks;
    static int warpTicks __attribute__((unused));
    static int blobTicks __attribute__((unused));
    static int modelDetachTicks __attribute__((unused));

    if (AppPrintUsesPastaV2()) {
        AppPrintPastaV2Tick();
        return;
    }
    if (AppPrintGetDevMode() != 0 && AppPrintGetDevState() == 1 && ShareStateGetDeviceState().cameraIsExist[0] != 0 &&
        ShareStateGetDeviceState().printProgress > 0 && ShareStateGetDeviceState().prepareStage > 99) {
        if (++pastaTicks >= ai.pastatime * 100 && !isPastaRunning && !isWarpRunning && !isBlobRunning &&
            !isModelDetachRunning) {
            pastaTicks = 0;
            SaveFileGetAiControlPrefer(&ai);
            if (ai.sw != 0) {
                AppPrintStartPasta(0);
            }
        }
    } else {
        pastaTicks = 0;
        warpTicks = 0;
        blobTicks = 0;
        modelDetachTicks = 0;
        if (AppPrintGetDevMode() == 0) {
            lastPastaCount = 0;
            pastaHits = 0;
            pastaSum = 0;
            lastPastaSum = 0;
        }
        if (AppPrintGetDevMode() == 0) {
            lastWarpCount = 0;
        }
        if (AppPrintGetDevMode() == 0) {
            lastBlobCount = 0;
        }
        if (AppPrintGetDevMode() == 0) {
            lastModelDetachCount = 0;
        }
    }
}

static void AppPrintPause(void)
{
    if (AppPrintGetDevState() != 1) {
        return;
    }
    SEND_PAUSE();
}

static void AppPrintPastaAction(PastaDetectV2Action *action, PastaDetectV2Result *result)
{
    char text[256] = {0};
    char value[64];

    if (action == NULL) {
        return;
    }
    switch (action->code) {
    case PASTA_ACTION_NONE:
    case PASTA_ACTION_DETECT:
        break;
    default:
        break;
    case PASTA_ACTION_CLEAR_FAULT:
        if (ShareStateGetDeviceState().fault.code == 500) {
            AppPrintSetFault(0, "", NULL, 0);
        }
        break;
    case PASTA_ACTION_QUIET:
        logcImpl(1, "Control/AppPrint.c:453", "pasta detect v2 | Step6继续打印 | 进入20min免打扰");
        return;
    case PASTA_ACTION_STEP1:
        logcImpl(1, "Control/AppPrint.c:456", "pasta detect v2 | 返回Step1");
        return;
    case PASTA_ACTION_FAULT:
        if (!PastaDetectV2AdapterCanAlarm()) {
            logcImpl(1, "Control/AppPrint.c:460", "pasta detect v2 | 接线层 | 打印已结束 | 跳过故障上报");
            return;
        }
        snprintf(value, sizeof(value), "{\"prob\": %.6f}", result != NULL ? result->maxProb : 0.0);
        snprintf(text, sizeof(text), "ai detect pasta v2; num [%d] threshold [%.2f] state [%s]",
                 result != NULL ? result->hitCount : 0, result != NULL ? result->threshold : action->threshold,
                 PastaDetectV2StateName(PastaDetectV2GetState()));
        if (ai.pauseprint != 0) {
            PastaDetectV2SetPaused();
            logcImpl(2, "Control/AppPrint.c:473", "pasta detect v2 | Step3触发暂停 -> Step4消息推送 | mode=暂停打印");
            AppPrintSetFault(101, text, value, 0);
            AppPrintPause();
        } else {
            logcImpl(2, "Control/AppPrint.c:477", "pasta detect v2 | Step3触发暂停 -> Step4消息推送 | mode=仅通知");
            AppPrintSetFault(500, text, value, 0);
        }
        break;
    }
}

static void AppPrintPastaV2Tick(void)
{
    unsigned long long now = FaultFilterNowMs();
    SaveFileGetAiControlPrefer(&ai);
    PastaDetectV2Init();
    PastaDetectV2Conditions conditions;
    PastaDetectV2AdapterConditions(ai.sw != 0, AppPrintIsAiIdle(), &conditions);
    PastaDetectV2Thresholds thresholds;
    PastaDetectV2AdapterThresholds(ai.aimode, &thresholds);
    PastaDetectV2SetConditions(&conditions);
    PastaDetectV2SetThresholds(&thresholds);
    PastaDetectV2Action action;
    action = PastaDetectV2Tick(now);
    if (action.code == PASTA_ACTION_DETECT) {
        if (!isPastaV2Running) {
            logcImpl(1, "Control/AppPrint.c:513", "pasta detect v2 | 接线层 | 派发检测线程 | threshold=%.2f state=%s",
                     action.threshold, PastaDetectV2StateName(PastaDetectV2GetState()));
            AppPrintStartPastaV2(0, action.threshold);
        } else {
            logcImpl(2, "Control/AppPrint.c:516", "pasta detect v2 | 接线层 | 跳过派发 | reason=线程运行中");
        }
        return;
    }
    AppPrintPastaAction(&action, NULL);
}

static void handleFanStatus(FanStatus *fan, int fanIndex, int code, char *text, unsigned long long nowMs)
{
    int percentage = ShareStateGetDeviceState().fanPercentage[fanIndex];
    int speed = ShareStateGetDeviceState().fanSpeed[fanIndex];
    if (nowMs - fan->shownMs >= 10000) {
        logcImpl(1, "Control/AppPrint.c:530", "handleFanStatus show fanIndex: %d, fanSpeed:%d, fanPercentage:%d",
                 fanIndex, speed, percentage);
        fan->shownMs = nowMs;
    }
    if (nowMs - fan->checkedMs < 1000) {
        return;
    }
    bool isRunning = speed > 0;
    fan->checkedMs = nowMs;
    if (isRunning != fan->isRunning) {
        fan->stableCount = 0;
        fan->isRunning = isRunning;
        logcImpl(1, "Control/AppPrint.c:547",
                 "handleFanStatus fanIndex: %d, fanSpeed:%d, fanIsRunning: %d => Fan state changed, Reset stableCount",
                 fanIndex, speed, isRunning);
    } else if (isRunning) {
        if (fan->stableCount < 0) {
            fan->stableCount = 0;
        }
        if (fan->stableCount < 100) {
            fan->stableCount++;
        }
    } else {
        if (fan->stableCount > 0) {
            fan->stableCount = 0;
        }
        if (fan->stableCount > -100) {
            fan->stableCount--;
        }
    }
    if (fan->stableCount <= -10) {
        logcImpl(1, "Control/AppPrint.c:571", "handleFanStatus fanIndex: %d, fanSpeed:%d, Error: %s", fanIndex, speed,
                 text);
        char msg[1024] = {0};
        if (text != NULL) {
            snprintf(msg, sizeof(msg), "%s", text);
        }
        AppPrintSetFault(code, msg, NULL, 0);
        if (fanIndex == 3) {
            SEND_PAUSE();
        }
    } else if (fan->stableCount >= 5) {
        if (code == ShareStateGetDeviceState().fault.code && code != 109 && code != 526) {
            logcImpl(1, "Control/AppPrint.c:596", "handleFanStatus fanIndex: %d, fanSpeed:%d, Clear fault code: %d",
                     fanIndex, speed, code);
            AppPrintSetFault(0, NULL, NULL, 0);
        }
    }
}

static void CycleDetectFan(void)
{
    int model = SaveFileGetSystemConfig().model;
    if (!*ConfigAnlGetFanFeedback()) {
        return;
    }
    int klipperStatus = ShareStateGetDeviceState().klipperStatus;
    if (klipperStatus != 3) {
        if (klipperStatus != lastKlipperStatus) {
            logcImpl(1, "Control/AppPrint.c:624", "CycleDetectFan klipperStata: %d abnormal", klipperStatus);
            lastKlipperStatus = klipperStatus;
        }
        return;
    }
    unsigned long long now = AppPrintNowMs();
    bool isHot = ShareStateGetDeviceState().nozzleTemp[0] / 100 > *ConfigAnlGetHotendFanHeaterTemp();
    if (!ShareStateGetPrintInfo()->onTurb && isHot) {
        if (AppPrintGetLastFault().user.resumed == 0) {
            handleFanStatus(&hotendFan, 3, 109, "throat fan running abnormal", now);
        }
        if (model != 1013 && model != 1014 && model != 1015 && model != 1016 && model != 1017 && model != 1018) {
            handleFanStatus(&boardFan, 4, 502, "motherboard fan running abnormal", now);
        }
    } else {
        hotendFan.stableCount = 0;
        boardFan.stableCount = 0;
    }
    if (ShareStateGetDeviceState().fanPercentage[0] > 0) {
        handleFanStatus(&modelFan, 0, 526, "model fan running abnormal", now);
    } else {
        modelFan.stableCount = 0;
    }
}

/* Fault 508 when the disk is nearly full: once an hour below 500 MB, once a day below 1 GB. */
static void AppPrintMemoryMonitor(void)
{
    static int memoryTicks;
    static struct tm lastFaultTime;

    memoryTicks++;
    if (memoryTicks >= 30000) {
        memoryTicks = 0;
        int code = ShareStateGetDeviceState().fault.code;
        time_t seconds = time(NULL);
        struct tm *now = localtime(&seconds);
        DiskUsage memory = DiskInfoGetMemory();
        logcImpl(1, "Control/AppPrint.c:702",
                 "RAM monitor; used_size = %d MB, free_size = %d MB, total_size = %d MB, used_pct = %.2f",
                 memory.usedSize, memory.freeSize, memory.totalSize, memory.usedPct);
        DiskUsage disk = DiskInfoGetUserData(SaveFileGetSystemConfig().model);
        logcImpl(1, "Control/AppPrint.c:707",
                 "memory monitor; used_size = %d MB, free_size = %d MB, total_size = %d MB, used_pct = %.2f",
                 disk.usedSize, disk.freeSize, disk.totalSize, disk.usedPct);
        char *msg = "The current memory space occupied has reached %d/%d (%.f%%)";
        struct json_object *values = json_object_new_array();
        json_object_array_add(values, json_object_new_int64(disk.usedSize));
        json_object_array_add(values, json_object_new_int64(disk.totalSize));
        json_object_array_add(values, json_object_new_double(disk.usedPct));
        char *value = (char *)json_object_to_json_string(values);
        logcImpl(1, "Control/AppPrint.c:716", "memory monitor; errorValueStr = %s\n", value);
        if (disk.freeSize < 500) {
            if (now->tm_hour != lastFaultTime.tm_hour) {
                AppPrintSetFault(508, msg, value, 0);
                lastFaultTime = *now;
            }
        } else if (disk.freeSize < 1024) {
            if (now->tm_mday != lastFaultTime.tm_mday) {
                AppPrintSetFault(508, msg, value, 0);
                lastFaultTime = *now;
            }
        } else if (code == 113 || code == 508) {
            AppPrintSetFault(0, "", NULL, 0);
        }
        json_object_put(values);
    }
}

static int AppPrintIsCamUtilRunning(void)
{
    char line[512];
    char cmd[64];
    snprintf(cmd, sizeof(cmd), "pgrep -af cam_util");
    FILE *file = popen(cmd, "r");
    if (file == NULL) {
        perror("popen");
        return -1;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        if (strstr(line, "cam_util") != NULL) {
            pclose(file);
            logcImpl(0, "Control/AppPrint.c:762", "tmp cam_util is running, no need check cam status\n");
            return 1;
        }
    }
    pclose(file);
    return 0;
}

static bool AppPrintGetTmpCamModel(char *model)
{
    bool isKnown = false;
    struct json_object *root = json_object_from_file(FileManagerGetCamVersionPath());
    if (root != NULL) {
        struct json_object *mainCam = json_object_object_get(root, "main_cam");
        if (mainCam != NULL) {
            struct json_object *manufactory = json_object_object_get(mainCam, "manufactory");
            if (manufactory != NULL) {
                const char *text = json_object_get_string(manufactory);
                if (manufactory != NULL && (strcmp(text, "CCX1F4013") == 0 || strcmp(text, "CCX2F4013") == 0 ||
                                            strcmp(text, "STD-8126V2") == 0)) {
                    isKnown = true;
                    memcpy(model, text, strlen(text));
                }
            }
        }
    }
    if (root != NULL) {
        json_object_put(root);
    }
    return isKnown;
}

/* Two models have a camera that goes missing: every 2 s, and seven misses switch its power off and on, ten times at most. */
static void AppPrintTmpCameraTick(void)
{
    static unsigned int tmpCamTicks;
    static char camModelName[32];
    static unsigned char camMissCount;
    static unsigned char camRestartCount;

    int model = SaveFileGetSystemConfig().model;
    if (model == 1014 || model == 1015) {
        tmpCamTicks++;
        if (tmpCamTicks % 200 == 0) {
            if (!AppPrintGetTmpCamModel(camModelName)) {
                return;
            }
            int isBusy = AppPrintIsCamUtilRunning();
            if (ShareStateGetDeviceState().cameraIsExist[0] != 0 || isBusy != 0) {
                camMissCount = 0;
                camRestartCount = 0;
                if (isBusy != 0) {
                    return;
                }
            } else {
                if (camMissCount == 0) {
                    logcImpl(0, "Control/AppPrint.c:820", "tmp Camera camModelName %s \n", camModelName);
                }
                camMissCount++;
                logcImpl(0, "Control/AppPrint.c:823", "tmp Camera camMissCount %d !!!\n", camMissCount);
            }
            if (camMissCount > 6) {
                if (camRestartCount > 9) {
                    logcImpl(3, "Control/AppPrint.c:828", "tmp Camera restart count %d, which is more than limit %d\n",
                             camRestartCount, 10);
                    return;
                }
                char *cmd = FileManagerGetChamberCamPowerRestartCmd();
                char output[64] = {0};
                logcImpl(1, "Control/AppPrint.c:835", "tmp Camera reset cmd = %s\n", cmd);
                if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                    logcImpl(2, "Control/AppPrint.c:837", "cmd [%s] fail !!\n", cmd);
                }
                camMissCount = 0;
                camRestartCount++;
                logcImpl(2, "Control/AppPrint.c:843", "tmp Camera camRestartCount %d\n", camRestartCount);
            }
            tmpCamTicks = 0;
        }
    }
}

/* After the start and after a switch-off: every 10 s until the camera is there, a power cycle for each miss, fault 510
 * at the fifth. */
static void AppPrintCameraTick(void)
{
    static struct timespec last_tc;
    static struct timespec start_tc;

    if (ShareStateGetDeviceState().peripheralReady == 0) {
        return;
    }
    AppPrintTmpCameraTick();
    if (!isCameraChecked && !isCameraReset) {
        return;
    }
    char pin[32] = "PA16";
    clock_gettime(CLOCK_MONOTONIC_RAW, &last_tc);
    if (last_tc.tv_sec > 90) {
        isCameraBooting = false;
    }
    if (!isCameraReset && last_tc.tv_sec - start_tc.tv_sec >= 10) {
        logcImpl(1, "Control/AppPrint.c:888", "last_tc.tv_sec = %ld, start_tc.tv_sec = %ld\n", last_tc.tv_sec,
                 start_tc.tv_sec);
        start_tc.tv_sec = last_tc.tv_sec;
        if (isCameraPinRead) {
            struct json_object *root = json_object_from_file(FileManagerGetCamVersionPath());
            if (root != NULL) {
                struct json_object *mainCam = json_object_object_get(root, "main_cam");
                if (mainCam != NULL) {
                    struct json_object *manufactory = json_object_object_get(mainCam, "manufactory");
                    if (manufactory != NULL && isCameraBooting) {
                        const char *text = json_object_get_string(manufactory);
                        if (manufactory != NULL && strcmp(text, "CCX2F3299") != 0) {
                            logcImpl(1, "Control/AppPrint.c:900", "cam factory is %s!!!\n", text);
                            isCameraChecked = false;
                            return;
                        }
                    }
                    struct json_object *powerEnPin = json_object_object_get(mainCam, "power_en_pin");
                    if (powerEnPin != NULL) {
                        const char *text = json_object_get_string(powerEnPin);
                        if (text != NULL) {
                            strncpy(pin, text, sizeof(pin));
                            logcImpl(1, "Control/AppPrint.c:919", "cam usb power en pin is %s !!!\n", text);
                            isCameraPinRead = false;
                        }
                    }
                } else {
                    logcImpl(2, "Control/AppPrint.c:924", "main_camObj is NULL !!!\n");
                }
            } else {
                logcImpl(2, "Control/AppPrint.c:926", "cameraInfoObj is NULL !!!\n");
            }
        }
        if (ShareStateGetDeviceState().cameraIsExist[0] != 0) {
            logcImpl(1, "Control/AppPrint.c:931", "Camera online\n");
            isCameraChecked = false;
        } else {
            cameraMisses++;
            logcImpl(1, "Control/AppPrint.c:935", "Camera offline\n");
            logcImpl(1, "Control/AppPrint.c:936", "Camera detect_count %d !!!\n", cameraMisses);
            if (cameraMisses > 4 && !isCameraBooting) {
                if (!isCameraMissAllowed) {
                    AppPrintSetFault(510, "Failed to start camera", NULL, 0);
                }
                isCameraChecked = false;
                return;
            }
            isCameraReset = true;
        }
    }
    if (isCameraReset) {
        isCameraReset = false;
        char *cmd = FileManagerGetChamberCamPowerRestartCmd();
        char output[64] = {0};
        logcImpl(1, "Control/AppPrint.c:976", "Camera reset cmd = %s\n", cmd);
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/AppPrint.c:978", "cmd [%s] fail !!\n", cmd);
        }
    }
    return;
}

/* A camera that keeps coming back within a short time is broken: true until it is off. */
static bool AppPrintIsCameraFlapping(void)
{
    static struct timespec flapTime;
    static int flapState;
    static int lastIsExist;
    static int flapCount;

    struct timespec now = SystemCmdGetClock();
    if (flapTime.tv_sec == 0) {
        flapTime = now;
    }
    int isExist = ShareStateGetDeviceState().cameraIsExist[0];
    bool isFlapping = false;
    CamDetectConfig config = {0};
    char model[32] = {0};
    if (SaveFileGetCameraModel(0, model, sizeof(model)) == 0) {
        config = SaveFileGetCamDetectConfig(model);
    }
    switch (flapState) {
    case 0:
        if (lastIsExist != 0 && isExist == 0) {
            flapTime = now;
            flapState = 1;
            logcImpl(2, "Control/AppPrint.c:1023", "Camera offline\n");
        }
        if (flapCount != 0 && now.tv_sec - flapTime.tv_sec >= config.onlineTime) {
            flapTime = now;
            flapCount = 0;
            logcImpl(1, "Control/AppPrint.c:1029", "Exit camera anomaly detection\n");
        }
        break;
    case 1:
        if (isExist != 0) {
            logcImpl(2, "Control/AppPrint.c:1035", "The camera goes online frequently, there may be anomalies\n");
            flapTime = now;
            flapState = 0;
            if (++flapCount >= config.exceptionCount) {
                flapCount = 0;
                isFlapping = true;
                flapState = 2;
                logcImpl(2, "Control/AppPrint.c:1044", "The camera is abnormal, please turn off the camera\n");
            }
        }
        if (now.tv_sec - flapTime.tv_sec >= config.droppedTime) {
            flapTime = now;
            flapState = 0;
            flapCount = 0;
            logcImpl(1, "Control/AppPrint.c:1052", "Exit camera anomaly detection\n");
        }
        break;
    case 2:
        if (isExist == 0) {
            flapState = 0;
        } else {
            isFlapping = true;
            logcImpl(2, "Control/AppPrint.c:1060", "The camera is abnormal, please turn off the camera\n");
        }
        break;
    }
    lastIsExist = isExist;
    return isFlapping;
}

/* Once a second: the camera's power goes off in a chamber that is too hot, and on again 10 degrees lower. */
static void AppPrintCameraHeatTick(void)
{
    static struct timespec lastHeatCheck;
    static int offTemp;
    static int onTemp;
    static bool isOff;

    struct timespec now = SystemCmdGetClock();
    if (now.tv_sec - lastHeatCheck.tv_sec > 0) {
        lastHeatCheck = now;
        int temp = ShareStateGetDeviceState().chamberTemp[0] / 100;
        int isExist = ShareStateGetDeviceState().cameraIsExist[0];
        if (offTemp <= 0) {
            offTemp = ShareStateGetPrintInfo()->printerParam.camOffTemp;
            if (offTemp > 10) {
                onTemp = offTemp - 10;
            }
            return;
        }
        if ((temp > offTemp && temp <= 99 && isExist != 0) || AppPrintIsCameraFlapping()) {
            isOff = true;
            logcImpl(1, "Control/AppPrint.c:1104", "current cavity temp = %d", temp);
            onTemp = temp - 10;
            logcImpl(2, "Control/AppPrint.c:1108", "The chamber temperature is too high, turn off the camera\n");
            AppPrintSetFault(509, "The chamber temperature is too high, turn off the camera", NULL, 0);
            char *cmd = FileManagerGetChamberCamPowerOffCmd();
            char output[64] = {0};
            logcImpl(1, "Control/AppPrint.c:1113", "Camera off cmd = %s\n", cmd);
            if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                logcImpl(2, "Control/AppPrint.c:1115", "cmd [%s] fail !!\n", cmd);
            }
        } else if (isExist == 0 && isOff && temp < onTemp) {
            isOff = false;
            logcImpl(1, "Control/AppPrint.c:1121", "The cavity temperature is normal, turn on the camera");
            isCameraChecked = true;
            isCameraPinRead = true;
            isCameraReset = false;
            cameraMisses = 0;
            isCameraMissAllowed = false;
        }
        if (temp < onTemp && ShareStateGetDeviceState().fault.code == 509) {
            AppPrintSetFault(0, "", NULL, 0);
        }
    }
}

/* For how long the bed has been hot, once a second and kept over a restart. Nothing calls it. */
void AppPrintMorphTick(void)
{
    static int morphTicks;
    static MorphHeat heat;
    static struct timespec lastMorph;
    static struct timespec lastMorphSave;

    bool isManual = false;
    if (isMorphRefreshed) {
        isMorphRefreshed = false;
        isManual = true;
        logcImpl(1, "Control/AppPrint.c:1153", "manual refresh structure morph info\n");
    }
    if (ShareStateGetDeviceState().klipperStatus != 3) {
        morphTicks = 0;
        bzero(&heat, sizeof(heat));
        return;
    }
    struct timespec now = SystemCmdGetClock();
    if (now.tv_sec - lastMorph.tv_sec <= 0 && !isManual) {
        return;
    }
    lastMorph = now;
    int nozzleTemp __attribute__((unused)) = ShareStateGetDeviceState().nozzleTarget[0] / 100;
    int bedTarget = ShareStateGetDeviceState().bedTarget[0] / 100;
    int bedTemp = ShareStateGetDeviceState().bedTemp[0] / 100;
    if (morphTicks < 10) {
        struct json_object *root = json_object_from_file(FileManagerGetStructHeatMorphInfoPath());
        morphTicks++;
        if (morphTicks == 10 && root != NULL) {
            struct json_object *nozTime = SystemCmdJsonGet(root, "nozHeatTime", json_type_int);
            if (nozTime != NULL) {
                heat.nozHeatTime = json_object_get_int(nozTime);
            }
            struct json_object *bedTime = SystemCmdJsonGet(root, "bedHeatTime", json_type_int);
            if (bedTime != NULL) {
                heat.bedHeatTime = json_object_get_int(bedTime);
            }
            struct json_object *state = SystemCmdJsonGet(root, "morphState", json_type_int);
            if (state != NULL) {
                heat.morphState = json_object_get_int(state);
            }
            logcImpl(1, "Control/AppPrint.c:1191", "curBedTemp = %d", bedTemp);
            if (bedTemp <= 37) {
                bzero(&heat, sizeof(heat));
            }
            logcImpl(1, "Control/AppPrint.c:1196", "nozHeatTime = %d, bedHeatTime = %d, morphState = %d",
                     heat.nozHeatTime, heat.bedHeatTime, heat.morphState);
        }
        if (root != NULL) {
            json_object_put(root);
        }
        return;
    }
    PrtouchV3 prtouch = ShareStateGetUpdataPara().prtouchV3;
    int i = 0;
    for (i = 0; i < 256; i++) {
        int time = prtouch.heatingTime[i];
        int next = prtouch.heatingTime[i + 1];
        if (time == 0 && next == 0) {
            break;
        }
    }
    int maxTime = 0;
    if (i <= 0) {
        return;
    }
    maxTime = prtouch.heatingTime[i - 1];
    if (bedTarget > 0) {
        if (heat.bedHeatTime < maxTime * 60) {
            heat.bedHeatTime++;
        }
    } else if (heat.bedHeatTime > 0) {
        heat.bedHeatTime--;
    }
    if (now.tv_sec - lastMorphSave.tv_sec < 60 && !isManual) {
        return;
    }
    lastMorphSave = now;
    struct json_object *root = json_object_new_object();
    json_object_object_add(root, "nozHeatTime", json_object_new_int(heat.nozHeatTime));
    json_object_object_add(root, "bedHeatTime", json_object_new_int(heat.bedHeatTime));
    json_object_object_add(root, "morphState", json_object_new_int(heat.morphState));
    json_object_to_file(FileManagerGetStructHeatMorphInfoPath(), root);
    logcImpl(1, "Control/AppPrint.c:1232", "saveObj = %s", json_object_to_json_string(root));
    json_object_put(root);
}

void AppPrintModeTick(void)
{
    AppPrintHandshakeTick();
    bool isRunning = AppPrintIsKlipperRunning();
    if (isRunning) {
        AppPrintPastaTick();
    }
    CycleDetectFan();
    AppPrintMemoryMonitor();
    AppPrintCameraTick();
    AppPrintCameraHeatTick();
}

static int AppPrintUdiskMountedChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i < 2; i++) {
        if (last.udiskMounted[i] != now.udiskMounted[i]) {
            return 1;
        }
    }
    return 0;
}

static int AppPrintCameraChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i < 2; i++) {
        if (last.cameraIsExist[i] != now.cameraIsExist[i]) {
            return 1;
        }
    }
    return 0;
}

static int AppPrintFanStateChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i < 6; i++) {
        if (last.fanState[i] != now.fanState[i]) {
            return 1;
        }
    }
    return 0;
}

static int AppPrintFanSpeedChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i < 6; i++) {
        if (last.fanSpeed[i] != now.fanSpeed[i]) {
            return 1;
        }
    }
    return 0;
}

static int AppPrintFanPercentChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i < 6; i++) {
        if (last.fanPercentage[i] != now.fanPercentage[i]) {
            return 1;
        }
    }
    return 0;
}

static int AppPrintNozzleTempChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i < 3; i++) {
        if (last.nozzleTemp[i] / 100 != now.nozzleTemp[i] / 100) {
            return 1;
        }
    }
    for (int i = 0; i < 3; i++) {
        if (last.nozzleTarget[i] / 100 != now.nozzleTarget[i] / 100) {
            return 1;
        }
    }
    return 0;
}

static int AppPrintBedTempChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i < 5; i++) {
        if (last.bedTemp[i] / 100 != now.bedTemp[i] / 100) {
            return 1;
        }
    }
    for (int i = 0; i < 5; i++) {
        if (last.bedTarget[i] / 100 != now.bedTarget[i] / 100) {
            return 1;
        }
    }
    return 0;
}

static int AppPrintNozzlePowerChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i < 3; i++) {
        if (last.nozzlePower[i] / 100 != now.nozzlePower[i] / 100) {
            return 1;
        }
    }
    return 0;
}

static int AppPrintBedPowerChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i < 5; i++) {
        if (last.bedPower[i] / 100 != now.bedPower[i] / 100) {
            return 1;
        }
    }
    return 0;
}

static int AppPrintChamberHeaterTempChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i < 2; i++) {
        if (last.chamberHeaterTemp[i] / 100 != now.chamberHeaterTemp[i] / 100) {
            return 1;
        }
    }
    for (int i = 0; i < 2; i++) {
        if (last.chamberTarget[i] / 100 != now.chamberTarget[i] / 100) {
            return 1;
        }
    }
    return 0;
}

static int AppPrintChamberPowerChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i < 2; i++) {
        if (last.chamberPower[i] / 100 != now.chamberPower[i] / 100) {
            return 1;
        }
    }
    return 0;
}

static int AppPrintChamberTempChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i < 1; i++) {
        if (last.chamberTemp[i] / 100 != now.chamberTemp[i] / 100) {
            return 1;
        }
    }
    return 0;
}

static int AppPrintFaultChanged(DeviceState last, DeviceState now, bool log)
{
    if (last.fault.code != now.fault.code) {
        if (log) {
            logcImpl(1, "Control/AppPrint.c:1463", "[FaultCode-Change] code: %d -> %d", last.fault.code,
                     now.fault.code);
        }
        return 1;
    }
    if (last.fault.error != now.fault.error) {
        if (log) {
            logcImpl(1, "Control/AppPrint.c:1470", "[FaultCode-Change] error: %d -> %d", last.fault.error,
                     now.fault.error);
        }
        return 1;
    }
    if (strcmp(last.fault.value, now.fault.value) != 0) {
        if (log) {
            logcImpl(1, "Control/AppPrint.c:1484", "[FaultCode-Change] value: \"%s\" -> \"%s\"", last.fault.value,
                     now.fault.value);
        }
        return 1;
    }
    if (last.fault.isProcessed != now.fault.isProcessed) {
        if (log) {
            logcImpl(1, "Control/AppPrint.c:1492", "[FaultCode-Change] isProcessed: %s -> %s",
                     last.fault.isProcessed ? "true" : "false", now.fault.isProcessed ? "true" : "false");
        }
        return 1;
    }
    return 0;
}

static int AppPrintFaultPopupChanged(DeviceState last, DeviceState now)
{
    if (last.faultPopup.code != now.faultPopup.code) {
        return 1;
    }
    if (last.faultPopup.error != now.faultPopup.error) {
        return 1;
    }
    if (strcmp(last.faultPopup.msg, now.faultPopup.msg) != 0) {
        return 1;
    }
    if (strcmp(last.faultPopup.value, now.faultPopup.value) != 0) {
        return 1;
    }
    return 0;
}

static int AppPrintScanFileProgressChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i < 2; i++) {
        if (last.scanFileProgress[i] != now.scanFileProgress[i]) {
            return 1;
        }
    }
    return 0;
}

static int AppPrintMaterialDetectorChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i < 2; i++) {
        if (last.materialDetector[i] != now.materialDetector[i]) {
            return 1;
        }
    }
    return 0;
}

static int AppPrintLogTemps(DeviceState now)
{
    char nozzle[256] = {0};
    for (int i = 0; i < 3; i++) {
        snprintf(nozzle + strlen(nozzle), sizeof(nozzle), "%d=%d, ", i, now.nozzleTemp[i]);
    }
    logcImpl(1, "Control/AppPrint.c:1553", "[Heartbeat] nuzzle: %s", nozzle);
    char hotbed[512] = {0};
    for (int i = 0; i < 5; i++) {
        snprintf(hotbed + strlen(hotbed), 256, "%d=%d, ", i, now.bedTemp[i]);
    }
    logcImpl(1, "Control/AppPrint.c:1558", "[Heartbeat] hotbed: %s\n", hotbed);
    return 0;
}

/* Nothing calls it. */
int AppPrintLogPower(DeviceState now)
{
    char nozzle[256] = {0};
    for (int i = 0; i < 3; i++) {
        snprintf(nozzle + strlen(nozzle), sizeof(nozzle), "%d=%d, ", i, now.nozzlePower[i]);
    }
    logcImpl(1, "Control/AppPrint.c:1573", "[Heartbeat] nuzzle power: %s", nozzle);
    char hotbed[512] = {0};
    for (int i = 0; i < 5; i++) {
        snprintf(hotbed + strlen(hotbed), 256, "%d=%d, ", i, now.bedPower[i]);
    }
    logcImpl(1, "Control/AppPrint.c:1578", "[Heartbeat] hotbed power: %s", hotbed);
    return 0;
}

static int AppPrintBeltCurTensionChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i < 2; i++) {
        if (last.beltCurTension[i] != now.beltCurTension[i]) {
            return 1;
        }
    }
    return 0;
}

static int AppPrintPresStateChanged(DeviceState last, DeviceState now)
{
    if (last.presState != now.presState) {
        return 1;
    }
    if (strcmp(last.presData, now.presData) != 0) {
        return 1;
    }
    return 0;
}

static int AppPrintZEndstopPinChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i < 2; i++) {
        if (last.zEndstopPin[i] != now.zEndstopPin[i]) {
            return 1;
        }
    }
    return 0;
}

/* The end of a print, in whichever way: tell the controller. */
static void AppPrintOnDeviceStatus(int status)
{
    if (status == 3 || status == 4 || status == 5) {
        MutableTypeData data = MUTABLE_TYPE_DATA__INIT;
        data.has_int_v = 1;
        data.int_v = 1;
        unsigned char packed[8192] = {0};
        size_t len = mutable_type_data__pack(&data, packed);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, CMD_PRINT_ENDED, packed, len);
        size_t size = len + 16;
        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    }
}

/* The log line of every 30 s, or of a change. */
static int AppPrintHeartbeat(DeviceState last, DeviceState now)
{
    static struct timeval lastHeartbeat;

    struct timeval time;
    gettimeofday(&time, NULL);
    if (time.tv_sec - lastHeartbeat.tv_sec >= 30 || last.klipperReady != now.klipperReady ||
        last.printState != now.printState || last.printProgress / 100 != now.printProgress / 100 ||
        last.currentLayer != now.currentLayer || last.layerCount != now.layerCount ||
        AppPrintFaultChanged(last, now, false) || AppPrintFaultPopupChanged(last, now) ||
        last.deviceStatus != now.deviceStatus || last.mqttState != now.mqttState) {
        lastHeartbeat = time;
        logcImpl(1, "Control/AppPrint.c:1665", "[Heartbeat] port = %d, state = %d, pro = %d, layer = %d, layers = %d",
                 now.klipperReady, now.printState, now.printProgress, now.currentLayer, now.layerCount);
        logcImpl(1, "Control/AppPrint.c:1667",
                 "[Heartbeat] code = %d, popup_code = %d, popup_code[isProcessed] = %d, usage = %d, remain = %d",
                 now.fault.code, now.faultPopup.code, now.faultPopup.isProcessed, now.printTime, now.remainTime);
        logcImpl(1, "Control/AppPrint.c:1669", "[Heartbeat] devState = %d, mqttState = %d", now.deviceStatus,
                 now.mqttState);
        AppPrintLogTemps(now);
    }
    return 0;
}

/* Tell every client that the state is another one, or after 500 calls without a change. The two paths are compared with
 * themselves, so a new one alone tells nobody. */
void AppPrintUpdateFaultCodes(void)
{
    bool changed = false;
    DeviceState state = ShareStateGetDeviceState();
    if (AppPrintFaultChanged(lastState, state, true)) {
        if (state.fault.code != 0) {
            ShareStatePlayAudio(6);
        }
        SaveFileAddFault(state.fault);
        AppPrintAddFaultCode(state.fault.code);
    }
    if (lastState.printState != state.printState) {
        AppPrintOnDeviceStatus(state.printState);
    }
    if (lastState.klipperReady != state.klipperReady || lastState.configReady != state.configReady ||
        AppPrintUdiskMountedChanged(lastState, state) || lastState.ethernetPlugged != state.ethernetPlugged ||
        AppPrintCameraChanged(lastState, state) || lastState.laserIsExist != state.laserIsExist ||
        lastState.scannerPlugged != state.scannerPlugged || lastState.deviceStatus != state.deviceStatus ||
        lastState.devMode != state.devMode || lastState.printState != state.printState ||
        AppPrintFanStateChanged(lastState, state) || AppPrintFanSpeedChanged(lastState, state) ||
        AppPrintFanPercentChanged(lastState, state) || lastState.motorReady != state.motorReady ||
        lastState.unused07c != state.unused07c || lastState.wifiState != state.wifiState ||
        lastState.printSpeed != state.printSpeed || lastState.printFlow != state.printFlow ||
        lastState.realTimeSpeed != state.realTimeSpeed || lastState.realTimeFlow != state.realTimeFlow ||
        lastState.printProgress / 100 != state.printProgress / 100 || lastState.currentLayer != state.currentLayer ||
        lastState.layerCount != state.layerCount || AppPrintNozzleTempChanged(lastState, state) ||
        AppPrintBedTempChanged(lastState, state) || AppPrintNozzlePowerChanged(lastState, state) ||
        AppPrintBedPowerChanged(lastState, state) || AppPrintChamberHeaterTempChanged(lastState, state) ||
        AppPrintChamberPowerChanged(lastState, state) || AppPrintChamberTempChanged(lastState, state) ||
        lastState.extruderTemperatureWait != state.extruderTemperatureWait ||
        lastState.bedTemperatureWait != state.bedTemperatureWait || lastState.printTime / 60 != state.printTime / 60 ||
        lastState.remainTime / 60 != state.remainTime / 60 || lastState.filamentUsed != state.filamentUsed ||
        lastState.autoLevelProgress != state.autoLevelProgress || lastState.autoPidProgress != state.autoPidProgress ||
        lastState.unused144 != state.unused144 || AppPrintFaultChanged(lastState, state, false) ||
        AppPrintFaultPopupChanged(lastState, state) || lastState.repoPlrStatus != state.repoPlrStatus ||
        lastState.livePosition.x != state.livePosition.x || lastState.livePosition.y != state.livePosition.y ||
        lastState.livePosition.z != state.livePosition.z || lastState.livePosition.e != state.livePosition.e ||
        lastState.position.x != state.position.x || lastState.position.y != state.position.y ||
        lastState.position.z != state.position.z || lastState.position.e != state.position.e ||
        lastState.homed.x != state.homed.x || lastState.homed.y != state.homed.y ||
        lastState.homed.z != state.homed.z || lastState.homed.e != state.homed.e ||
        lastState.pauseStatus != state.pauseStatus || lastState.klipperStatus != state.klipperStatus ||
        lastState.klipperPrint != state.klipperPrint || strcmp(state.gcodePath, state.gcodePath) != 0 ||
        strcmp(state.udiskPath, state.udiskPath) != 0 || lastState.qmodeFlag != state.qmodeFlag ||
        lastState.prepareStage != state.prepareStage || lastState.prepareStepCount != state.prepareStepCount ||
        lastState.prepareStepIndex != state.prepareStepIndex || lastState.loadMaterial != state.loadMaterial ||
        lastState.quitMaterial != state.quitMaterial || lastState.mqttState != state.mqttState ||
        lastState.exportLogProgress != state.exportLogProgress || AppPrintScanFileProgressChanged(lastState, state) ||
        lastState.exportLogState != state.exportLogState || AppPrintMaterialDetectorChanged(lastState, state) ||
        lastState.materialDetect != state.materialDetect || AppPrintBeltCurTensionChanged(lastState, state) ||
        lastState.cutState != state.cutState || lastState.cutPosX != state.cutPosX ||
        lastState.bedSteadyRemainTime != state.bedSteadyRemainTime ||
        lastState.peripheralReady != state.peripheralReady || AppPrintZEndstopPinChanged(lastState, state) ||
        AppPrintPresStateChanged(lastState, state)) {
        changed = true;
    }
    if (changed || ++publishTicks >= 500) {
        ShareStateShmWrite();
        MsgFrame frame;
        MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_CONTROLLER, CMD_STATE_CHANGED);
        size_t size = 16;
        MSG_SEND(MSG_ORIGIN_APP, frame, size);
        MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
        MSG_SEND(MSG_ORIGIN_WEB, frame, size);
        MSG_SEND(MSG_ORIGIN_UPGRADE, frame, size);
        AppPrintHeartbeat(lastState, state);
        publishTicks = 0;
        lastState = state;
        DataTrackingHeartbeatTick();
    }
}

int AppPrintQueryObjects(char *object)
{
    struct json_object *objects = json_object_new_object();
    json_object_object_add(objects, object, NULL);
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "objects", objects);
    PrintControlQueueRequest("objects/query", params, 2005, 0);
    return 0;
}

int AppPrintQueryConfigfile(void)
{
    struct json_object *objects = json_object_new_object();
    json_object_object_add(objects, "configfile", NULL);
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "objects", objects);
    PrintControlQueueRequest("objects/query", params, 2006, 0);
    return 0;
}

static int AppPrintShakehands(void)
{
    struct json_object *params = json_object_new_object();
    PrintControlQueueRequest("shakehands", params, 2002, 0);
    return 0;
}

static int AppPrintListEndpoints(void)
{
    struct json_object *params = json_object_new_object();
    PrintControlQueueRequest("list_endpoints", params, 2007, 0);
    return 0;
}

static int AppPrintSendClientInfo(void)
{
    struct json_object *info = json_object_new_object();
    json_object_object_add(info, "program", json_object_new_string("c440x"));
    json_object_object_add(info, "version", json_object_new_string(SaveFileGetSystemConfig().sysVersion));
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "client_info", info);
    PrintControlQueueRequest("info", params, 2003, 0);
    return 0;
}

static int AppPrintListObjects(void)
{
    struct json_object *params = json_object_new_object();
    PrintControlQueueRequest("objects/list", params, 2004, 0);
    return 0;
}

#define REGISTER_REMOTE_METHOD(function, method)                                                                       \
    static int function(void)                                                                                          \
    {                                                                                                                  \
        struct json_object *reply = json_object_new_object();                                                          \
        json_object_object_add(reply, "method", json_object_new_string(method));                                       \
        struct json_object *params = json_object_new_object();                                                         \
        json_object_object_add(params, "response_template", reply);                                                    \
        json_object_object_add(params, "remote_method", json_object_new_string(method));                               \
        PrintControlQueueRequest("register_remote_method", params, 2010, 0);                                           \
        return 0;                                                                                                      \
    }

REGISTER_REMOTE_METHOD(AppPrintRegisterShutdownMachine, "shutdown_machine")
REGISTER_REMOTE_METHOD(AppPrintRegisterRebootMachine, "reboot_machine")
REGISTER_REMOTE_METHOD(AppPrintRegisterPauseJobQueue, "pause_job_queue")
REGISTER_REMOTE_METHOD(AppPrintRegisterStartJobQueue, "start_job_queue")
REGISTER_REMOTE_METHOD(AppPrintRegisterTimelapseNewframe, "timelapse_newframe")
REGISTER_REMOTE_METHOD(AppPrintRegisterTimelapseSaveFrames, "timelapse_saveFrames")
REGISTER_REMOTE_METHOD(AppPrintRegisterTimelapseRender, "timelapse_render")

/* Nothing calls it. */
int AppPrintSetTimelapse(void)
{
    char *script = "ENABLE=True VERBOSE=False PARK_ENABLE=False PARK_POS=back_left CUSTOM_POS_X=10.0 CUSTOM_POS_Y=10.0 "
                   "CUSTOM_POS_DZ=0.0 TRAVEL_SPEED=100 RETRACT_SPEED=15 EXTRUDE_SPEED=15 RETRACT_DISTANCE=1.0 "
                   "EXTRUDE_DISTANCE=1.0 PARK_TIME=0.1 FW_RETRACT=False";
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(script));
    PrintControlQueueRequest("gcode/script", params, 2007, 0);
    return 0;
}

static int AppPrintSubscribeOutput(void)
{
    struct json_object *reply = json_object_new_object();
    json_object_object_add(reply, "method", json_object_new_string("process_gcode_response"));
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "response_template", reply);
    PrintControlQueueRequest("gcode/subscribe_output", params, 2007, 0);
    return 0;
}

static int AppPrintGetMesh(void)
{
    struct json_object *params = json_object_new_object();
    PrintControlQueueRequest("get_mesh", params, 2027, 0);
    return 0;
}

static int AppPrintSendBoxConfig(void)
{
    ShareMaterialBoxConfig config = ShareStateGetUpdataPara().materialBoxConfig;
    char gcode[512] = {0};
    if (config.filamentDetect) {
        strcat(gcode, "BOX_SET_PRE_LOADING ACTION=OPEN ");
    } else {
        strcat(gcode, "BOX_SET_PRE_LOADING ACTION=CLOSE ");
    }
    if (config.filamentCheckOnStart) {
        strcat(gcode, "POWER_ON=ENABLE\n");
    } else {
        strcat(gcode, "POWER_ON=DISABLE\n");
    }
    if (config.filamentAutoRefill) {
        strcat(gcode, "BOX_ENABLE_AUTO_REFILL ENABLE=1");
    } else {
        strcat(gcode, "BOX_ENABLE_AUTO_REFILL ENABLE=0");
    }
    logcImpl(1, "Control/AppPrint.c:2079", "setBoxConfigCmd : %s", gcode);
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(gcode));
    PrintControlQueueRequest("gcode/script", params, 2031, 0);
    return 0;
}

/* Nothing calls it. */
int AppPrintSendRackMaterial(void)
{
    MaterialRack rack = ShareStateGetUpdataPara().rackMaterial;
    char gcode[256] = {0};
    if (strlen(rack.info.brand) == 0 && strlen(rack.info.name) == 0 && strlen(rack.info.materialType) == 0) {
        strcat(gcode, "FILAMENT_RACK_MODIFY");
    } else {
        snprintf(gcode, sizeof(gcode), "FILAMENT_RACK_MODIFY COLOR_VALUE=%s MATERIAL_TYPE=%s", rack.info.color + 1,
                 rack.info.filamentId);
    }
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(gcode));
    PrintControlQueueRequest("gcode/script", params, 2034, 0);
    logcImpl(1, "Control/AppPrint.c:2102", "rack setCmd : %s\n", gcode);
    return 0;
}

static int KlipperInitSetAiControlPrefer(void)
{
    AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
    SaveFileGetAiControlPrefer(&prefer);
    logcImpl(1, "Control/AppPrint.c:2116",
             "KlipperInitSetAiControlPrefer ai_prefer.sw = %d, ai_prefer.waste_switch = %d", prefer.sw,
             prefer.waste_switch);
    char gcode[256] = {0};
    snprintf(gcode, sizeof(gcode), "LOAD_AI_SET_AI_CONTROL_PREFER SWITCH=%d WASTE_SWITCH=%d", prefer.sw,
             prefer.waste_switch);
    logcImpl(1, "Control/AppPrint.c:2121", "set AiControlPrefer cmd is (%s)", gcode);
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(gcode));
    PrintControlQueueRequest("gcode/script", params, 2033, 0);
    return 0;
}

static void AppPrintSendFirstRequests(void)
{
    AppPrintSendBoxConfig();
    multicolor_add_task("getRackInfo", NULL);
    AppPrintListEndpoints();
    AppPrintSendClientInfo();
    AppPrintListObjects();
    AppPrintRegisterShutdownMachine();
    AppPrintRegisterRebootMachine();
    AppPrintRegisterPauseJobQueue();
    AppPrintRegisterStartJobQueue();
    AppPrintRegisterTimelapseNewframe();
    AppPrintRegisterTimelapseSaveFrames();
    AppPrintRegisterTimelapseRender();
    AppPrintSubscribeOutput();
    AppPrintGetMesh();
    KlipperInitSetAiControlPrefer();
}

void AppPrintReportPowerLoss(void)
{
    if (access(FileManagerGetPrintFileNamePath(), F_OK) == 0) {
        struct json_object *root = json_object_from_file(FileManagerGetPrintFileNamePath());
        if (root == NULL) {
            logcImpl(2, "Control/AppPrint.c:2169", "json failed\n");
            return;
        }
        struct json_object *filePath = json_object_object_get(root, "file_path");
        if (filePath != NULL && json_object_is_type(filePath, json_type_string)) {
            const char *text = json_object_get_string(filePath);
            logcImpl(1, "Control/AppPrint.c:2178", "power loss filePath = %s", text);
            ShareStateClearPowerLossFile();
            memcpy(ShareStateGetPrintInfo()->powerLossFile, text, strlen(text));
            logcImpl(1, "Control/AppPrint.c:2183", "==============================");
            logcImpl(1, "Control/AppPrint.c:2184", "power loss info");
            logcImpl(1, "Control/AppPrint.c:2185", "filename = %s", ShareStateGetPrintInfo()->powerLossFile);
            logcImpl(1, "Control/AppPrint.c:2186", "==============================\n");
            ControllerReportPowerLossFile(text);
        }
        json_object_put(root);
    } else {
        logcImpl(1, "Control/AppPrint.c:2193", "no power loss info \n");
    }
}

/* At the program's start the light is on, whatever it was before. */
static void AppPrintTurnLightOn(void)
{
    SystemConfigProto config = SYSTEM_CONFIG_PROTO__INIT;
    config.has_light_sw = 1;
    config.light_sw = 1;
    config.has_light_value = 1;
    config.light_value = 100;
    SaveFileUpdateSystemConfig(&config);
    MutableTypeData data = MUTABLE_TYPE_DATA__INIT;
    data.has_int_v = 1;
    data.int_v = SaveFileGetSystemConfig().lightValue;
    SmartLedInit(SaveFileGetSystemConfig().smartLightSw != 0, SaveFileGetSystemConfig().lightSw != 0);
    unsigned char packed[8192] = {0};
    size_t len = mutable_type_data__pack(&data, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, CMD_LIGHT, packed, len);
    size_t size = len + 16;
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
}

void AppPrintStartupBatch(void)
{
    AppPrintSendFirstRequests();
    if (!isFirstBatch) {
        return;
    }
    isFirstBatch = false;
    AppPrintTurnLightOn();
    SaveFileGetAiControlPrefer(&ai);
}

/* Nothing calls it. */
void AppPrintNewLogFile(void)
{
    logcImpl(1, "Control/AppPrint.c:2248", "create new log file\n\n");
}

/* The number the screen shows for a fault: from the default map, its "unknown_error" for a code that is not in it. */
static int AppPrintGetErrorOfFault(DeviceStateFault fault)
{
    int error = -1;
    struct json_object *root = json_object_from_file(FileManagerGetDefaultErrorCodeMapPath());
    if (root == NULL || !json_object_is_type(root, json_type_object)) {
        logcImpl(2, "Control/AppPrint.c:2264", "get config obj fail\n");
        goto end;
    }
    struct json_object *codeToError = json_object_object_get(root, "code_to_error");
    if (codeToError == NULL || !json_object_is_type(codeToError, json_type_array)) {
        logcImpl(2, "Control/AppPrint.c:2271", "get fault code obj fail\n");
        goto end;
    }
    bool isFound = false;
    for (int i = 0; (size_t)i < json_object_array_length(codeToError); i++) {
        struct json_object *item = json_object_array_get_idx(codeToError, i);
        if (item == NULL || !json_object_is_type(item, json_type_object)) {
            continue;
        }
        struct json_object *faultCode = json_object_object_get(item, "fault_code");
        if (faultCode == NULL || !json_object_is_type(faultCode, json_type_int)) {
            continue;
        }
        if (fault.code != json_object_get_int(faultCode)) {
            continue;
        }
        struct json_object *errorNumber = json_object_object_get(item, "error");
        if (errorNumber == NULL || !json_object_is_type(errorNumber, json_type_int)) {
            continue;
        }
        error = json_object_get_int(errorNumber);
        isFound = true;
        break;
    }
    if (!isFound) {
        struct json_object *unknownError = json_object_object_get(root, "unknown_error");
        if (unknownError == NULL || !json_object_is_type(unknownError, json_type_int)) {
            logcImpl(2, "Control/AppPrint.c:2305", "get unknown error obj fail\n");
            goto end;
        }
        error = json_object_get_int(unknownError);
    }
end:
    json_object_put(root);
    return error;
}

/* Stop klipper, write one board's firmware whatever version it has, start klipper. A board the version file does not name
 * is taken for broken; a version file that is missing stops nothing. */
static void *AppPrintUpgradeMcuThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "UpgradeMcu");
    bool isBroken = false;
    struct json_object *root = json_object_from_file("/tmp/.mcu_version");
    if (root == NULL) {
        goto queried;
    }
    switch (upgradeBoard) {
    case 1: {
        struct json_object *board = json_object_object_get(root, "mcu0");
        if (board != NULL) {
            struct json_object *version = json_object_object_get(board, "version");
            if (version != NULL && json_object_get_string_len(version) > 0) {
                break;
            }
        }
        logcImpl(2, "Control/AppPrint.c:2341", "no get mcu0 version info\n");
        AppPrintSetFault(110, "no get mcu0 version info", NULL, 0);
        isBroken = true;
        break;
    }
    case 2: {
        struct json_object *board = json_object_object_get(root, "noz0");
        if (board != NULL) {
            struct json_object *version = json_object_object_get(board, "version");
            if (version != NULL && json_object_get_string_len(version) > 0) {
                break;
            }
        }
        logcImpl(2, "Control/AppPrint.c:2354", "no get noz0 version info\n");
        AppPrintSetFault(111, "no get noz0 version info", NULL, 0);
        isBroken = true;
        break;
    }
    case 3: {
        struct json_object *board = json_object_object_get(root, "bed0");
        if (board != NULL) {
            struct json_object *version = json_object_object_get(board, "version");
            if (version != NULL && json_object_get_string_len(version) > 0) {
                break;
            }
        }
        logcImpl(2, "Control/AppPrint.c:2367", "no get bed0 version info\n");
        AppPrintSetFault(112, "no get bed0 version info", NULL, 0);
        isBroken = true;
        break;
    }
    }
queried:
    json_object_put(root);
    logcImpl(1, "Control/AppPrint.c:2375", "query MCU version end\n");
    if (isBroken) {
        logcImpl(2, "Control/AppPrint.c:2379", "hardware exception, exit upgrade\n");
        return NULL;
    }
    AppPrintSetHandshakePending(0);
    GcodeCmdResAnlSetQueryConfigfile(false);
    GcodeCmdResAnlSetPowerLossCheck(false);
    PrintControlClearSerialPending();
    PrintControlFlushRequests();
    logcImpl(1, "Control/AppPrint.c:2394", "stop klipper");
    system("/etc/init.d/klipper stop");
    logcImpl(1, "Control/AppPrint.c:2398", "reset mcu");
    system("/usr/bin/mcu_reset.sh");
    sleep(1);
    char cmd[256] = {0};
    switch (upgradeBoard) {
    case 1:
        strcat(cmd, "FORCE=mcu0 /etc/init.d/mcu_update start");
        break;
    case 2:
        strcat(cmd, "FORCE=noz0 /etc/init.d/mcu_update start");
        break;
    case 3:
        strcat(cmd, "FORCE=bed0 /etc/init.d/mcu_update start");
        break;
    }
    logcImpl(1, "Control/AppPrint.c:2412", "upgrade mcu = %s", cmd);
    system(cmd);
    logcImpl(1, "Control/AppPrint.c:2416", "start klipper\n");
    system("/etc/init.d/klipper start");
    AppPrintSetHandshakePending(1);
    GcodeCmdResAnlSetQueryConfigfile(true);
    GcodeCmdResAnlSetPowerLossCheck(true);
    SocketKlipperDisconnect();
    return NULL;
}

/* Nothing calls it. */
int AppPrintRetryHome(void *arg)
{
    (void)arg;
    logcImpl(2, "Control/AppPrint.c:2434", "auto handle error: start G28 X Y Z retry\n");
    SdPrintGcodeScript("G28 X Y Z");
    CmdSyncWait();
    logcImpl(2, "Control/AppPrint.c:2437", "auto handle error: finish G28 X Y Z retry\n");
    return 0;
}

/* The faults with a cure of their own: 0 when the fault needs no more handling. */
static int AppPrintAutoHandleError(int code, char *msg)
{
    switch (code) {
    case 2298: {
        logcImpl(2, "Control/AppPrint.c:2452", "auto firmware restart\n");
        MsgFrame frame;
        MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_CONTROLLER, CMD_FIRMWARE_RESTART);
        size_t size = 16;
        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
        return 0;
    }
    case 2343:
    case 2344:
    case 2345: {
        logcImpl(2, "Control/AppPrint.c:2463", "mcu connection timeout\n");
        switch (code) {
        case 2343:
            upgradeBoard = 1;
            break;
        case 2344:
            upgradeBoard = 2;
            break;
        case 2345:
            upgradeBoard = 3;
            break;
        }
        pthread_t thread;
        if (pthread_create(&thread, NULL, AppPrintUpgradeMcuThread, NULL) != 0) {
            logcImpl(3, "Control/AppPrint.c:2473", "create pthread error!\n");
            break;
        }
        pthread_detach(thread);
        return 0;
    }
    case 2093: {
        struct timespec now = SystemCmdGetClock();
        if (now.tv_sec >= 60) {
            logcImpl(2, "Control/AppPrint.c:2486", "Long boot time does not automatically repair errors\n");
            break;
        }
        logcImpl(2, "Control/AppPrint.c:2490", "Rescheduled timer in the past\n");
        if (strstr(msg, "'mcu'") != NULL) {
            upgradeBoard = 1;
        }
        if (strstr(msg, "'mcu nozzle_mcu'") != NULL) {
            upgradeBoard = 2;
        }
        if (strstr(msg, "'mcu leveling_mcu'") != NULL) {
            upgradeBoard = 3;
        }
        pthread_t thread;
        if (pthread_create(&thread, NULL, AppPrintUpgradeMcuThread, NULL) != 0) {
            logcImpl(3, "Control/AppPrint.c:2498", "create pthread error!\n");
            break;
        }
        pthread_detach(thread);
        return 0;
    }
    case 2003:
        logcImpl(2, "Control/AppPrint.c:2509", "ignore error code; code = %d", code);
        return 0;
    default:
        break;
    }
    return -1;
}

static void AppPrintStopOnFault(int code)
{
    switch (code) {
    case 2121:
        if (AppPrintGetDevMode() != 0) {
            AppPrintSetDevState(4);
            AppPrintSetDevMode(0);
        }
        break;
    }
}

void AppPrintSetFault(int code, char *msg, char *value, int errOverride)
{
    if (AppPrintAutoHandleError(code, msg) == 0) {
        return;
    }
    bool isProcessed = false;
    if (!FaultCodeCheckForErrorManager(&code, msg, value, &isProcessed)) {
        logcImpl(1, "Control/AppPrint.c:2592", "Fault code %d filtered by check, not showing popup", code);
        return;
    }
    AppPrintStopOnFault(code);
    DeviceStateFault fault = {0};
    fault.code = code;
    if (msg != NULL) {
        strcat(fault.msg, msg);
    }
    if (value != NULL) {
        strcat(fault.value, value);
    }
    if (code != 0) {
        fault.error = AppPrintGetErrorOfFault(fault);
    }
    if (fault.error == 500 && code != 0 && errOverride != 0) {
        fault.error = errOverride;
    }
    fault.isProcessed = isProcessed;
    logcImpl(3, "Control/AppPrint.c:2613", "updata fault code:");
    logcImpl(3, "Control/AppPrint.c:2614", "error = %d, code = %d, isProcessed = %d", fault.error, fault.code,
             fault.isProcessed);
    logcImpl(3, "Control/AppPrint.c:2615", "msg = %s", fault.msg);
    logcImpl(3, "Control/AppPrint.c:2616", "value = %s\n", fault.value);
    ShareStateSetFault(fault);
    DataTrackingSetErrorCode(fault);
    AppPrintSetLastDeviceFault(fault);
}

void AppPrintRemoveDelayVideo(void)
{
    if (access(FileManagerGetTimelapseMainOutputPath(), F_OK) == 0) {
        logcImpl(1, "Control/AppPrint.c:2631", "delete old delay image h264 file");
        if (remove(FileManagerGetTimelapseMainOutputPath()) != 0) {
            logcImpl(2, "Control/AppPrint.c:2633", "remove delay image h264 fail\n");
        }
    }
}

void AppPrintRemoveAiImages(void)
{
    if (access(FileManagerGetAiImagePath(), F_OK) == 0) {
        logcImpl(1, "Control/AppPrint.c:2645", "delete old ai image file");
        char cmd[256] = {0};
        snprintf(cmd, sizeof(cmd), "rm -rf %s/* && sync", FileManagerGetAiImagePath());
        logcImpl(1, "Control/AppPrint.c:2648", "cmd = %s", cmd);
        char output[1024] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/AppPrint.c:2653", "remove ai image fail\n");
        }
    }
}

void AppPrintRemoveWorkInfo(void)
{
    remove(FileManagerGetCurrentWorkInfoPath());
}

void AppPrintUpdateTotalTime(void)
{
    unsigned int seconds = ShareStateGetDeviceState().printTime;
    logcImpl(1, "Control/AppPrint.c:2673", "updata print total time = %d", seconds);
    SystemConfigProto config = SYSTEM_CONFIG_PROTO__INIT;
    config.has_total_time = 1;
    config.total_time = seconds;
    SaveFileUpdateSystemConfig(&config);
}

void AppPrintUpdateTotalMaterial(void)
{
    unsigned int material = ShareStateGetDeviceState().filamentUsed / 100;
    logcImpl(1, "Control/AppPrint.c:2683", "updata print total material = %d", material);
    SystemConfigProto config = SYSTEM_CONFIG_PROTO__INIT;
    config.has_total_material = 1;
    config.total_material = material;
    SaveFileUpdateSystemConfig(&config);
}

/* The picture for a timelapse without one: ai_engine takes it. Nothing calls it. */
char *AppPrintGetDelayImageCover(void)
{
    logcImpl(1, "Control/AppPrint.c:2696", "get save delay image cover");
    if (access(FileManagerGetMainCapturePath(), F_OK) != 0) {
        logcImpl(1, "Control/AppPrint.c:2700", "create delay image cover");
        char cmd[256] = {0};
        char output[1024] = {0};
        snprintf(cmd, sizeof(cmd), "ai_engine %d %d --user_data_dir=%s", 0, 0, FileManagerGetMntUDISKPath());
        SystemCmdGetOutput(cmd, output, sizeof(output));
    }
    if (access(FileManagerGetMainCapturePath(), F_OK) == 0) {
        return FileManagerGetMainCapturePath();
    }
    return NULL;
}

static int AppPrintGetVideoInfo(char *path, VideoInfo *info)
{
    AVFormatContext *context = NULL;
    if (avformat_open_input(&context, path, NULL, NULL) != 0) {
        logcImpl(2, "Control/AppPrint.c:2727", "open video file fail\n");
    } else if (avformat_find_stream_info(context, NULL) < 0) {
        printf("find video file info fail\n");
    } else {
        bzero(info->path, sizeof(info->path));
        strcat(info->path, path);
        info->duration = context->duration / 1000000.0;
        avformat_close_input(&context);
        return 1;
    }
    avformat_close_input(&context);
    return 0;
}

static int AppPrintSaveDelayImageInfo(char *videoPath, char *coverPath)
{
    logcImpl(1, "Control/AppPrint.c:2758", "save delay image info\n");
    DeviceState state = ShareStateGetDeviceState();
    PrintInfoJob job = ShareStateGetPrintInfo()->job;
    DelayImagePrefer prefer = DELAY_IMAGE_PREFER__INIT;
    SaveFileGetDelayImagePrefer(&prefer);
    char cover[256] = {0};
    snprintf(cover, sizeof(cover), "%s/%d.png", FileManagerGetDelayImageCoverPath(), job.printId);
    logcImpl(1, "Control/AppPrint.c:2768", "coverPath = %s", cover);
    if (coverPath != NULL && strstr(coverPath, ".jpg") != NULL) {
        SystemCmdJpgToPng(coverPath, cover, 4);
    } else {
        char cmd[4696] = {0};
        if (coverPath != NULL) {
            snprintf(cmd, sizeof(cmd), "cp '%s' '%s' && sync", coverPath, cover);
        } else {
            snprintf(cmd, sizeof(cmd), "cp '%s' '%s' && sync", job.previewPath, cover);
        }
        logcImpl(1, "Control/AppPrint.c:2779", "cpCmd = %s", cmd);
        char output[1024] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/AppPrint.c:2784", "system fail! res = %s\n", output);
        }
    }
    struct stat file;
    int ret = lstat(videoPath, &file);
    if (ret != 0) {
        logcImpl(2, "Control/AppPrint.c:2790", "%s get info error !", videoPath);
    }
    VideoInfo video = {0};
    AppPrintGetVideoInfo(videoPath, &video);
    logcImpl(1, "Control/AppPrint.c:2795", "video info; duration = %d\n", video.duration);
    DelayImageInfo info = DELAY_IMAGE_INFO__INIT;
    info.name.data = (uint8_t *)job.filePath;
    info.name.len = strlen(job.filePath);
    info.id = job.printId;
    info.video.data = (uint8_t *)videoPath;
    info.video.len = strlen(videoPath);
    info.size = file.st_size;
    info.duration = video.duration;
    info.cover.data = (uint8_t *)cover;
    info.cover.len = strlen(cover);
    info.starttime = job.startTime;
    info.printtime = state.printTime;
    info.location = prefer.location;
    info.interval = prefer.interval;
    info.render = prefer.frame;
    SaveFileAddDelayImage(info);
    return 0;
}

static void *AppPrintH264ToMp4Thread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "H264ToMp4");
    if (access(FileManagerGetDelayImageCoverPath(), F_OK) != 0) {
        logcImpl(1, "Control/AppPrint.c:2828", "create delay image cover ptah");
        char cmd[300] = {0};
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", FileManagerGetDelayImageCoverPath());
        char output[1024] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/AppPrint.c:2835", "system fail! res = %s\n", output);
        }
    }
    if (access(FileManagerGetDelayImageVideoPath(), F_OK) != 0) {
        logcImpl(1, "Control/AppPrint.c:2840", "create delay image video ptah");
        char cmd[300] = {0};
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", FileManagerGetDelayImageVideoPath());
        char output[1024] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/AppPrint.c:2847", "system fail! res = %s\n", output);
        }
    }
    char videoPath[512] = {0};
    snprintf(videoPath, sizeof(videoPath), "%s/%d.mp4", FileManagerGetDelayImageVideoPath(),
             ShareStateGetPrintInfo()->printId);
    logcImpl(1, "Control/AppPrint.c:2853", "image path = %s", videoPath);
    DelayImagePrefer prefer = DELAY_IMAGE_PREFER__INIT;
    SaveFileGetDelayImagePrefer(&prefer);
    int frames = 15;
    if (prefer.has_frame) {
        frames = prefer.frame;
    }
    logcImpl(1, "Control/AppPrint.c:2860", "image frame = %d", frames);
    char cmd[1024] = {0};
    snprintf(cmd, sizeof(cmd), FileManagerGetFfmpegCmd(), frames, FileManagerGetTimelapseMainOutputPath(), videoPath);
    logcImpl(0, "Control/AppPrint.c:2865", "mp4 convert cmd = %s", cmd);
    logcImpl(1, "Control/AppPrint.c:2866", "start convert h264 to mp4 ...\n");
    char output[1024] = {0};
    if (SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(1, "Control/AppPrint.c:2874", "create delay image finish\n");
        AppPrintSaveDelayImageInfo(videoPath, NULL);
        SendString text = SEND_STRING__INIT;
        text.str.data = (uint8_t *)videoPath;
        text.str.len = strlen(videoPath) + 1;
        unsigned char packed[8192] = {0};
        size_t len = send_string__pack(&text, packed);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, CMD_DELAY_IMAGE_READY, packed, len);
        size_t size = len + 16;
        MSG_SEND(MSG_ORIGIN_APP, frame, size);
    } else {
        logcImpl(2, "Control/AppPrint.c:2888", "system fail! res = %s\n", output);
        logcImpl(3, "Control/AppPrint.c:2889", "H264 conversion to mp4 failed\n");
    }
    pthread_detach(pthread_self());
    return NULL;
}

int AppPrintCreateDelayImage(void)
{
    DelayImagePrefer prefer = DELAY_IMAGE_PREFER__INIT;
    SaveFileGetDelayImagePrefer(&prefer);
    logcImpl(1, "Control/AppPrint.c:2907", "create delay image; sw = %d, frame = %d, interval = %d", prefer.sw,
             prefer.frame, prefer.interval);
    if (!prefer.has_sw || prefer.sw == 0) {
        return -1;
    }
    if (access(FileManagerGetTimelapseMainOutputPath(), F_OK) != 0) {
        logcImpl(2, "Control/AppPrint.c:2913", "no find h264 file\n");
        return -1;
    }
    int minLayers = prefer.mintime * prefer.frame * prefer.interval;
    logcImpl(1, "Control/AppPrint.c:2919", "last layer = %d, need min layer = %d", ShareStateGetPrintInfo()->lastLayer,
             minLayers);
    if (minLayers > ShareStateGetPrintInfo()->lastLayer) {
        logcImpl(2, "Control/AppPrint.c:2921", "printing layers is small, no video is generated");
        return -1;
    }
    logcImpl(1, "Control/AppPrint.c:2926", "Upload Delay Image\n");
    pthread_t thread;
    int ret = pthread_create(&thread, NULL, AppPrintH264ToMp4Thread, NULL);
    if (ret != 0) {
        logcImpl(3, "Control/AppPrint.c:2930", "create pthread error!\n");
        return -1;
    }
    return 0;
}

int AppPrintWaitBedSteady(void)
{
    int seconds = 0;
    PrintInfo *info = ShareStateGetPrintInfo();
    logcImpl(1, "Control/AppPrint.c:2950",
             "withSelfTest=%d, bed_steady_size=%d, bed_target_temp=%.1f, bed_steady_temp[0]=%d", info->withSelfTest,
             info->printerParam.bedSteadyCount, info->fileBedTemp, info->printerParam.bedSteadyTemp[0]);
    if (info->withSelfTest != 0 && info->printerParam.bedSteadyCount > 0 &&
        info->fileBedTemp >= info->printerParam.bedSteadyTemp[0]) {
        logcImpl(1, "Control/AppPrint.c:2956", "Wait for the hot bed to stabilize before printing\n");
        int i = 0;
        for (i = 0; i < info->printerParam.bedSteadyCount; i++) {
            if (info->fileBedTemp < info->printerParam.bedSteadyTemp[i]) {
                break;
            }
        }
        if (i > 0) {
            seconds = info->printerParam.bedSteadyTime[i - 1];
        }
    }
    logcImpl(1, "Control/AppPrint.c:2964", "get bed steady time = %d", seconds);
    return seconds;
}

int AppPrintUploadHistory(char update)
{
    logcImpl(1, "Control/AppPrint.c:2975", "Upload Print History Record\n");
    PrintInfo *info = ShareStateGetPrintInfo();
    HistoryRecord record = HISTORY_RECORD__INIT;
    record.id = info->printId;
    record.filename.data = (uint8_t *)info->filePath;
    record.filename.len = strlen(info->filePath);
    record.size = info->fileBytes;
    record.ctime = info->fileCreated;
    record.starttime = info->startTime;
    record.startway = info->startWay;
    record.usagetime = info->printDuration;
    record.usagematerial = info->filamentUsedPeak;
    if (ShareStateGetDeviceState().printProgress == 10000) {
        record.printfinish = 1;
    } else {
        record.printfinish = 0;
    }
    record.thumbnail.data = (uint8_t *)info->historyImage;
    record.thumbnail.len = strlen(info->historyImage);
    record.filemd5.data = (uint8_t *)info->fileMd5;
    record.filemd5.len = strlen(info->fileMd5);
    if (strlen(info->multiColorMap) >= 8) {
        record.ismulticolor = 1;
    } else {
        record.ismulticolor = 0;
    }
    record.iswaitbedsteady = AppPrintWaitBedSteady() > 0 && SdPrintNeedWaitBedSteady();
    logcImpl(1, "Control/AppPrint.c:3000", "========== 历史记录：等待热床稳定标志设置 ==========");
    SaveFileAddHistory(record, update);
    return 0;
}

static int AppPrintSaveAiImages(void)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    struct tm *local = localtime(&now.tv_sec);
    char dir[256] = {0};
    snprintf(dir, sizeof(dir), "%s/%04d-%02d-%02d_%02d-%02d-%02d", FileManagerGetAiImagePath(), local->tm_year + 1900,
             local->tm_mon + 1, local->tm_mday, local->tm_hour, local->tm_min, local->tm_sec);
    if (access(dir, F_OK) != 0) {
        char cmd[300] = {0};
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", dir);
        char output[1024] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/AppPrint.c:3028", "system fail! res = %s\n", output);
        }
    }
    char cmd[1024] = {0};
    snprintf(cmd, sizeof(cmd), "cp %s/*.jpg %s && sync", FileManagerGetAiImagePath(), dir);
    logcImpl(1, "Control/AppPrint.c:3034", "save ai image = %s\n", cmd);
    char output[1024] = {0};
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppPrint.c:3037", "system fail! res = %s\n", output);
    }
    return 0;
}

static void AppPrintMakeAiImageDir(int mode, char *path)
{
    char dir[256] = {0};
    char cmd[300] = {0};
    char output[1024] = {0};
    snprintf(dir, sizeof(dir), "%s/%s", FileManagerGetAiImagePath(), AiModeName(mode));
    if (access(dir, F_OK) != 0) {
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", dir);
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/AppPrint.c:3051", "system fail! res = %s\n", output);
        }
    }
    strncpy(path, dir, 256);
    path[255] = 0;
}

int AppPrintCopyCameraImages(int mode)
{
    FileSystem *files = FileSystemCreate();
    char dir[256];
    AppPrintMakeAiImageDir(mode, dir);
    int number = files->countFiles(dir, ".jpg");
    if (number == -1) {
        logcImpl(2, "Control/AppPrint.c:3070", "Failed to open directory=%s", dir);
        FileSystemDestroy(files);
        return -1;
    }
    char target[300] = {0};
    snprintf(target, sizeof(target), "%s/%d.jpg", dir, number);
    char source[256] = {0};
    snprintf(source, sizeof(source), "%s/main_processed_%s.jpg", FileManagerGetAiImagePath(), AiModeName(mode));
    if (!files->exists(source)) {
        snprintf(source, sizeof(source), "%s/main_capture.bmp", FileManagerGetAiImagePath());
    }
    char cmd[1024] = {0};
    snprintf(cmd, sizeof(cmd), "cp %s %s && sync", source, target);
    logcImpl(1, "Control/AppPrint.c:3089", "save ai image = %s\n", cmd);
    char output[1024] = {0};
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppPrint.c:3093", "system fail! res = %s\n", output);
    }
    FileSystemDestroy(files);
    return 0;
}

/* Let the camera program look: mode is one of AiMode.h's. Gives the number of rows in results. */
static int AppPrintRunAiEngine(int *camera, int mode, AiDetection *results, int max)
{
    char cmd[512] = {0};
    snprintf(cmd, sizeof(cmd), "ai_engine %d %d --user_data_dir=%s --print_id=\"%u\" --current_layer=%u", *camera, mode,
             FileManagerGetMntUDISKPath(), ShareStateGetPrintInfo()->startTime,
             ShareStateGetDeviceState().currentLayer);
    logcImpl(1, "Control/AppPrint.c:3114", "ai engine cmd = %s\n", cmd);
    char output[2048] = {0};
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppPrint.c:3120", "ai engine cmd fail !!\n");
        return -1;
    }
    logcImpl(1, "Control/AppPrint.c:3126", "ai engine res = \n%s\n", output);
    READ_AI_RESULTS(output, results, max, "Control/AppPrint.c:3129", "Control/AppPrint.c:3139");
}

/* The same with the printed file and the height, which the search for blobs compares the picture with. */
static int AppPrintRunAiEngineBlob(int *camera, int mode, char *gcodePath, double zHeight, AiDetection *results,
                                   int max)
{
    char cmd[5000] = {0};
    snprintf(cmd, sizeof(cmd), "ai_engine %d %d --user_data_dir=%s --gcode_path=\"%s\" --z_height=%f --print_id=\"%u\"",
             *camera, mode, FileManagerGetMntUDISKPath(), gcodePath, zHeight, ShareStateGetPrintInfo()->startTime);
    logcImpl(1, "Control/AppPrint.c:3199", "ai engine cmd = %s\n", cmd);
    char output[2048] = {0};
    logcImpl(2, "Control/AppPrint.c:3204", "---------------CROSS_COMPILE PopenSystem CameraAiDetectBlob--------");
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppPrint.c:3206", "ai engine cmd fail !!\n");
        return -1;
    }
    logcImpl(1, "Control/AppPrint.c:3212", "ai engine mode[%d] res = \n%s\n", mode, output);
    READ_AI_RESULTS(output, results, max, "Control/AppPrint.c:3215", "Control/AppPrint.c:3225");
}

/* Unfinished in stock: no program runs, so the answer is always empty and the check always fails. */
static int AppPrintRunAiEngineModelDetach(int *camera, int mode, char *gcodePath, AiDetection *results, int max)
{
    (void)camera;
    (void)gcodePath;
    char output[2048] = {0};
    logcImpl(1, "Control/AppPrint.c:3295", "ai engine mode[%d] res = \n%s\n", mode, output);
    READ_AI_RESULTS(output, results, max, "Control/AppPrint.c:3298", "Control/AppPrint.c:3308");
}

/* The old spaghetti check: three hits in a row raise the fault. */
static void *AppPrintPastaThread(void *arg)
{
    pthread_setname_np(pthread_self(), "AiDetect");
    int *camera = arg;
    int minHits = 3;
    AiDetection results[AI_RESULTS];
    bzero(results, sizeof(results));
    int count = AppPrintRunAiEngine(camera, 0, results, AI_RESULTS);
    if (count < 0) {
        logcImpl(2, "Control/AppPrint.c:3371", "camera ai detect fail\n");
        isPastaRunning = false;
        pthread_detach(pthread_self());
        return NULL;
    }
    LOG_AI_RESULTS("Control/AppPrint.c:3382", "ai result");
    SaveFileGetAiControlPrefer(&ai);
    int pastaCount = 0;
    for (int i = 0; i < count; i++) {
        if (results[i].label == 0 && results[i].prob * 100 >= ai.pastatruth) {
            pastaCount++;
        }
    }
    logcImpl(1, "Control/AppPrint.c:3393", "ai detect pasta size = %d\n", pastaCount);
    if (ai.datacollect != 0 && pastaCount > 0) {
        AppPrintCopyCameraImages(0);
    }
    if (pastaCount > 0) {
        pastaHits++;
        pastaSum += pastaCount;
    } else {
        pastaHits = 0;
        pastaSum = 0;
    }
    if (lastPastaSum != pastaSum && minHits <= pastaHits) {
        char msg[256] = {0};
        snprintf(msg, sizeof(msg), "ai detect pasta; num [%d] PastaSizeSum[%d] LastPastaSizeSum[%d]", pastaCount,
                 pastaSum, lastPastaSum);
        lastPastaSum = pastaSum;
        if (ai.pauseprint != 0) {
            AppPrintSetFault(101, msg, NULL, 0);
            if (AppPrintGetDevState() == 1) {
                SEND_PAUSE();
            }
        } else {
            AppPrintSetFault(500, msg, NULL, 0);
        }
    }
    int code = ShareStateGetDeviceState().fault.code;
    if (code == 500 && pastaCount == 0) {
        AppPrintSetFault(0, "", NULL, 0);
    }
    isPastaRunning = false;
    pthread_detach(pthread_self());
    return NULL;
}

/* The new one: PastaDetectV2.c says what the hits mean. */
static void *AppPrintPastaV2Thread(void *arg)
{
    PastaDetectV2Result result;
    PastaDetectV2Action action;
    AiDetection results[AI_RESULTS];
    PastaDetectV2Args *args = arg;
    int count = -1;
    int camera = 0;
    float threshold = 0;
    pthread_setname_np(pthread_self(), "AiDetectV2");
    bzero(results, sizeof(results));
    memset(&result, 0, sizeof(result));
    if (args != NULL) {
        camera = args->camera;
        threshold = args->threshold;
    }
    count = AppPrintRunAiEngine(&camera, 0, results, AI_RESULTS);
    SaveFileGetAiControlPrefer(&ai);
    if (count >= 0) {
        PastaDetectV2AdapterResult(results, count, threshold, ai.datacollect != 0, 0, &result);
    } else {
        result.valid = false;
        result.threshold = threshold;
    }
    logcImpl(1, "Control/AppPrint.c:3482",
             "pasta detect v2 | AI结果 | success=%d thresholdUsed=%.2f hitCount=%d maxRawProb=%.3f rawResultCount=%d "
             "image_saved=%d",
             result.valid, result.threshold, result.hitCount, result.maxProb, result.rawCount, result.flag);
    action = PastaDetectV2OnResult(&result, FaultFilterNowMs());
    AppPrintPastaAction(&action, &result);
    isPastaV2Running = false;
    if (args != NULL) {
        free(args);
    }
    pthread_detach(pthread_self());
    return NULL;
}

static void *AppPrintWarpThread(void *arg)
{
    pthread_setname_np(pthread_self(), "AiDetectWarp");
    int *camera = arg;
    AiDetection results[AI_RESULTS];
    bzero(results, sizeof(results));
    int count = AppPrintRunAiEngine(camera, 2, results, AI_RESULTS);
    if (count < 0) {
        logcImpl(2, "Control/AppPrint.c:3507", "camera ai detect fail\n");
        isWarpRunning = false;
        pthread_detach(pthread_self());
        return NULL;
    }
    LOG_AI_RESULTS("Control/AppPrint.c:3518", "ai warp result");
    SaveFileGetAiControlPrefer(&ai);
    int warpCount = 0;
    for (int i = 0; i < count; i++) {
        if (results[i].prob * 100 >= 65) {
            warpCount++;
        }
    }
    logcImpl(1, "Control/AppPrint.c:3529", "ai detect warp size = %d\n", warpCount);
    if (ai.datacollect != 0 && warpCount > 0) {
        AppPrintSaveAiImages();
    }
    if (warpCount != lastWarpCount && warpCount > 0) {
        char msg[256] = {0};
        snprintf(msg, sizeof(msg), "ai detect warp; num [%d]", warpCount);
        if (ai.pauseprint != 0) {
            AppPrintSetFault(117, msg, NULL, 0);
            if (AppPrintGetDevState() == 1) {
                SEND_PAUSE();
            }
        } else {
            AppPrintSetFault(523, msg, NULL, 0);
        }
    }
    int code = ShareStateGetDeviceState().fault.code;
    if (code == 523 && warpCount == 0) {
        AppPrintSetFault(0, "", NULL, 0);
    }
    lastWarpCount = warpCount;
    isWarpRunning = false;
    pthread_detach(pthread_self());
    return NULL;
}

static void *AppPrintBlobThread(void *arg)
{
    pthread_setname_np(pthread_self(), "AiDetectBlob");
    int *camera = arg;
    AiDetection results[AI_RESULTS];
    bzero(results, sizeof(results));
    char *gcodePath = ShareStateGetPrintInfo()->filePath;
    double zHeight = 0;
    if (ShareStateGetDeviceState().homed.z != 0) {
        zHeight = ShareStateGetDeviceState().position.z / 1000.0;
    } else {
        zHeight = SaveFileGetZPos();
    }
    logcImpl(1, "Control/AppPrint.c:3591", "blob => gcode_path=%s current z-axis height = %f", gcodePath, zHeight);
    int count = AppPrintRunAiEngineBlob(camera, 3, gcodePath, zHeight, results, AI_RESULTS);
    if (count < 0) {
        logcImpl(2, "Control/AppPrint.c:3596", "camera ai detect fail\n");
        isBlobRunning = false;
        pthread_detach(pthread_self());
        return NULL;
    }
    LOG_AI_RESULTS("Control/AppPrint.c:3607", "ai Blob result");
    SaveFileGetAiControlPrefer(&ai);
    int blobCount = 0;
    for (int i = 0; i < count; i++) {
        if (results[i].prob * 100 >= 25) {
            blobCount++;
        }
    }
    logcImpl(1, "Control/AppPrint.c:3618", "ai detect Blob size = %d\n", blobCount);
    if (ai.datacollect != 0 && blobCount > 0) {
        AppPrintSaveAiImages();
    }
    if (blobCount > 0) {
        char msg[256] = {0};
        snprintf(msg, sizeof(msg), "ai detect Blob; num [%d]", blobCount);
        if (ai.pauseprint != 0) {
            AppPrintSetFault(118, msg, NULL, 0);
            if (AppPrintGetDevState() == 1) {
                SEND_PAUSE();
            }
        } else {
            AppPrintSetFault(524, msg, NULL, 0);
        }
    }
    int code = ShareStateGetDeviceState().fault.code;
    if (code == 524 && blobCount == 0) {
        AppPrintSetFault(0, "", NULL, 0);
    }
    lastBlobCount = blobCount;
    isBlobRunning = false;
    pthread_detach(pthread_self());
    return NULL;
}

static void *AppPrintModelDetachThread(void *arg)
{
    pthread_setname_np(pthread_self(), "AiDetectModel");
    int *camera = arg;
    AiDetection results[AI_RESULTS];
    bzero(results, sizeof(results));
    char *gcodePath = ShareStateGetPrintInfo()->filePath;
    double zHeight = 0;
    if (ShareStateGetDeviceState().homed.z != 0) {
        zHeight = ShareStateGetDeviceState().position.z / 1000.0;
    } else {
        zHeight = SaveFileGetZPos();
    }
    logcImpl(1, "Control/AppPrint.c:3681", "ModelDetach => gcode_path=%s current z-axis height = %f", gcodePath,
             zHeight);
    int count = AppPrintRunAiEngineModelDetach(camera, 3, gcodePath, results, AI_RESULTS);
    if (count < 0) {
        logcImpl(2, "Control/AppPrint.c:3686", "camera ai detect fail\n");
        isModelDetachRunning = false;
        pthread_detach(pthread_self());
        return NULL;
    }
    LOG_AI_RESULTS("Control/AppPrint.c:3697", "ai ModelDetach result");
    SaveFileGetAiControlPrefer(&ai);
    int detachCount = 0;
    for (int i = 0; i < count; i++) {
        if (results[i].prob * 100 >= 25) {
            detachCount++;
        }
    }
    logcImpl(1, "Control/AppPrint.c:3708", "ai detect ModelDetach size = %d\n", detachCount);
    if (ai.datacollect != 0 && detachCount > 0) {
        AppPrintSaveAiImages();
    }
    if (detachCount > 0) {
        char msg[256] = {0};
        snprintf(msg, sizeof(msg), "ai detect ModelDetach; num [%d]", detachCount);
        if (ai.pauseprint != 0) {
            AppPrintSetFault(118, msg, NULL, 0);
            if (AppPrintGetDevState() == 1) {
                SEND_PAUSE();
            }
        } else {
            AppPrintSetFault(524, msg, NULL, 0);
        }
    }
    int code = ShareStateGetDeviceState().fault.code;
    if (code == 524 && detachCount == 0) {
        AppPrintSetFault(0, "", NULL, 0);
    }
    lastModelDetachCount = detachCount;
    isModelDetachRunning = false;
    pthread_detach(pthread_self());
    return NULL;
}

static void AppPrintStartPasta(int camera)
{
    logcImpl(1, "Control/AppPrint.c:3756", "start ai pasta detect");
    aiCamera = camera;
    pthread_t thread;
    if (pthread_create(&thread, NULL, AppPrintPastaThread, &aiCamera) != 0) {
        logcImpl(3, "Control/AppPrint.c:3760", "create pthread error!\n");
        return;
    }
    isPastaRunning = true;
}

static void AppPrintStartPastaV2(int camera, float threshold)
{
    PastaDetectV2Args *args = NULL;
    logcImpl(1, "Control/AppPrint.c:3778", "start ai pasta detect v2, threshold = %.2f", threshold);
    args = malloc(sizeof(*args));
    if (args == NULL) {
        logcImpl(3, "Control/AppPrint.c:3781", "malloc pasta detect v2 args fail");
        return;
    }
    args->camera = camera;
    args->threshold = threshold;
    pthread_t thread;
    if (pthread_create(&thread, NULL, AppPrintPastaV2Thread, args) != 0) {
        logcImpl(3, "Control/AppPrint.c:3787", "create pasta detect v2 pthread error!\n");
        free(args);
        return;
    }
    isPastaV2Running = true;
}

void AppPrintOnResume(void)
{
    if (!AppPrintUsesPastaV2()) {
        return;
    }
    SaveFileGetAiControlPrefer(&ai);
    if (ai.sw == 0) {
        return;
    }
    PastaDetectV2Conditions conditions;
    PastaDetectV2AdapterConditions(ai.sw != 0, AppPrintIsAiIdle(), &conditions);
    PastaDetectV2Thresholds thresholds;
    PastaDetectV2AdapterThresholds(ai.aimode, &thresholds);
    PastaDetectV2SetConditions(&conditions);
    PastaDetectV2SetThresholds(&thresholds);
    logcImpl(1, "Control/AppPrint.c:3815", "pasta detect v2 | 接线层 | 收到恢复打印事件 | ai_pipeline_idle=%d",
             conditions.aiIdle);
    PastaDetectV2Action action;
    action = PastaDetectV2OnResume(FaultFilterNowMs());
    if (action.code == PASTA_ACTION_DETECT) {
        if (!isPastaV2Running) {
            logcImpl(1, "Control/AppPrint.c:3819", "pasta detect v2 | Step6继续打印 | 派发额外检测 | threshold=%.2f",
                     action.threshold);
            AppPrintStartPastaV2(0, action.threshold);
        } else {
            logcImpl(2, "Control/AppPrint.c:3822",
                     "pasta detect v2 | Step6继续打印 | 跳过额外检测 | reason=线程运行中");
        }
        return;
    }
    AppPrintPastaAction(&action, NULL);
}

/* Nothing calls these three. */
void AppPrintStartWarp(int camera)
{
    logcImpl(1, "Control/AppPrint.c:3835", "start ai warp detect");
    aiCamera = camera;
    pthread_t thread;
    if (pthread_create(&thread, NULL, AppPrintWarpThread, &aiCamera) != 0) {
        logcImpl(3, "Control/AppPrint.c:3839", "create pthread error!\n");
        return;
    }
    isWarpRunning = true;
}

void AppPrintStartBlob(int camera)
{
    logcImpl(1, "Control/AppPrint.c:3851", "start ai blob detect");
    aiCamera = camera;
    pthread_t thread;
    if (pthread_create(&thread, NULL, AppPrintBlobThread, &aiCamera) != 0) {
        logcImpl(3, "Control/AppPrint.c:3855", "create pthread error!\n");
        return;
    }
    isBlobRunning = true;
}

void AppPrintStartModelDetach(int camera)
{
    logcImpl(1, "Control/AppPrint.c:3868", "start ai ModelDetach detect");
    aiCamera = camera;
    pthread_t thread;
    if (pthread_create(&thread, NULL, AppPrintModelDetachThread, &aiCamera) != 0) {
        logcImpl(3, "Control/AppPrint.c:3872", "create pthread error!\n");
        return;
    }
    isModelDetachRunning = true;
}

/* Before a print: prob goes up to the surest thing seen. Two models have no plate to miss. */
int AppPrintAiDetectForeignBody(int camera, float *prob)
{
    int model = SaveFileGetSystemConfig().model;
    int ret = 0;
    float maxProb = prob != NULL ? *prob : 0;
    AiDetection results[AI_RESULTS];
    bzero(results, sizeof(results));
    int count = AppPrintRunAiEngine(&camera, 1, results, AI_RESULTS);
    if (count < 0) {
        logcImpl(2, "Control/AppPrint.c:3896", "camera ai detect fail\n");
        return ret;
    }
    LOG_AI_RESULTS("Control/AppPrint.c:3905", "ai result");
    SaveFileGetAiControlPrefer(&ai);
    int foreignBodySize = 0;
    int plateMissingSize = 0;
    for (int i = 0; i < count; i++) {
        if (results[i].label == 0 && results[i].prob * 100 >= ai.sundriestruth) {
            foreignBodySize++;
            if (maxProb < results[i].prob) {
                maxProb = results[i].prob;
            }
        }
        if (model != 1015 && model != 1014 && results[i].label == 1 && results[i].prob * 100 >= ai.platemissing_truth) {
            plateMissingSize++;
            if (maxProb < results[i].prob) {
                maxProb = results[i].prob;
            }
        }
    }
    if (prob != NULL) {
        *prob = maxProb;
    }
    logcImpl(1, "Control/AppPrint.c:3927", "ai detect foreignBodySize = %d, plateMissingSize = %d\n", foreignBodySize,
             plateMissingSize);
    if (foreignBodySize > 0 && plateMissingSize > 0) {
        if (ai.datacollect != 0) {
            AppPrintSaveAiImages();
        }
        ret = -3;
    } else if (foreignBodySize > 0) {
        if (ai.datacollect != 0) {
            AppPrintSaveAiImages();
        }
        return -1;
    } else if (plateMissingSize > 0) {
        if (ai.datacollect != 0) {
            AppPrintSaveAiImages();
        }
        return -2;
    }
    return ret;
}

int AppPrintAiDetectPlateMissing(int camera)
{
    int ret = 0;
    AiDetection results[AI_RESULTS];
    bzero(results, sizeof(results));
    int count = AppPrintRunAiEngine(&camera, 7, results, AI_RESULTS);
    if (count < 0) {
        logcImpl(2, "Control/AppPrint.c:3971", "camera ai detect fail\n");
        return ret;
    }
    LOG_AI_RESULTS("Control/AppPrint.c:3980", "ai result");
    SaveFileGetAiControlPrefer(&ai);
    int plateMissingSize = 0;
    for (int i = 0; i < count; i++) {
        if (results[i].prob * 100 >= ai.platemissing_truth) {
            plateMissingSize++;
        }
    }
    logcImpl(1, "Control/AppPrint.c:3992", "ai detect plateMissingSize = %d\n", plateMissingSize);
    if (plateMissingSize > 0) {
        if (ai.datacollect != 0) {
            AppPrintSaveAiImages();
        }
        return -2;
    }
    return ret;
}

int AppPrintAiDetectDirt(int camera)
{
    int ret = 0;
    AiDetection results[AI_RESULTS];
    bzero(results, sizeof(results));
    int count = AppPrintRunAiEngine(&camera, 4, results, AI_RESULTS);
    if (count < 0) {
        logcImpl(2, "Control/AppPrint.c:4020", "camera ai dirty detect fail\n");
        return ret;
    }
    LOG_AI_RESULTS("Control/AppPrint.c:4028", "ai dirty result");
    SaveFileGetAiControlPrefer(&ai);
    int dirtyCount = 0;
    for (int i = 0; i < count; i++) {
        if (results[i].label == 0 && results[i].prob * 100 >= 65) {
            dirtyCount++;
        }
    }
    logcImpl(1, "Control/AppPrint.c:4039", "ai detect dirty body size = %d\n", dirtyCount);
    if (dirtyCount > 0) {
        ret = 1;
    }
    return ret;
}

int AppPrintAiDetectChuteBlock(int camera)
{
    int ret = 0;
    AiDetection results[AI_RESULTS];
    bzero(results, sizeof(results));
    int count = AppPrintRunAiEngine(&camera, 5, results, AI_RESULTS);
    if (count < 0) {
        logcImpl(2, "Control/AppPrint.c:4067", "camera ai waste chute block detect fail\n");
        return ret;
    }
    LOG_AI_RESULTS("Control/AppPrint.c:4075", "ai waste chute block result");
    SaveFileGetAiControlPrefer(&ai);
    int blockCount = 0;
    for (int i = 0; i < count; i++) {
        if (results[i].label == 0 && results[i].prob * 100 >= 65) {
            blockCount++;
        }
    }
    logcImpl(1, "Control/AppPrint.c:4086", "ai detect waste chute block body size = %d\n", blockCount);
    if (blockCount > 0) {
        ret = 1;
    }
    return ret;
}

static void *AppPrintCaptureScreenThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "CaptureScreen");
    char output[32] = {0};
    char cmd[32] = {0};
    snprintf(cmd, sizeof(cmd), "capture %d", 0);
    logcImpl(1, "Control/AppPrint.c:4111", "capture cmd = %s\n", cmd);
    SystemCmdGetOutput(cmd, output, sizeof(output));
    logcImpl(1, "Control/AppPrint.c:4119", "capture cmd, res = %s\n", output);
    pthread_detach(pthread_self());
    isCaptureRunning = false;
    return NULL;
}

int AppPrintCaptureScreen(void)
{
    if (isCaptureRunning) {
        logcImpl(2, "Control/AppPrint.c:4135", "capture screen runing\n");
        return -1;
    }
    logcImpl(1, "Control/AppPrint.c:4140", "start capture screen");
    isCaptureRunning = true;
    pthread_t thread = -1;
    pthread_create(&thread, NULL, AppPrintCaptureScreenThread, NULL);
    return 0;
}

int AppPrintGetPhotoInterval(unsigned int layers, int *interval)
{
    InterpolatePoint table[] = {{100, 2}, {300, 3}, {400, 4}, {1500, 5}};
    int count = sizeof(table) / sizeof(table[0]);
    int ret = 0;
    double value = 0;
    if (layers <= 10) {
        value = 1;
    } else if (layers > (unsigned int)table[count - 1].x) {
        ret = -1;
        logcImpl(1, "Control/AppPrint.c:4165", "print layers[%d] is out of range!!!");
    } else {
        value = InterpolateTable(table, count, layers);
    }
    *interval = round(value);
    logcImpl(1, "Control/AppPrint.c:4173", "current AiModelDetachTakePhoto interval = %f, imgInterval = %d, ret = %d\n",
             value, *interval, ret);
    return ret;
}

void AppPrintCleanLayerImages(void)
{
    FileSystem *files = FileSystemCreate();
    char cmd[512] = {0};
    char output[512] = {0};
    if (access(FileManagerGetLayersImagePath(), F_OK) != 0) {
        snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", FileManagerGetLayersImagePath());
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/AppPrint.c:4189", "system fail! res = %s\n", output);
        }
        bzero(cmd, sizeof(cmd));
        bzero(output, sizeof(output));
    }
    if (!files->isDirEmpty(FileManagerGetLayersImagePath())) {
        snprintf(cmd, sizeof(cmd), "rm -r %s/*", FileManagerGetLayersImagePath());
        logcImpl(1, "Control/AppPrint.c:4198", "CleanLayersImageDir cmd=%s\n", cmd);
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/AppPrint.c:4202", "system fail! res = %s\n", output);
        }
        bzero(cmd, sizeof(cmd));
        bzero(output, sizeof(output));
    }
    FileSystemDestroy(files);
}

/* A failure leaves isLayerCaptureRunning set: no picture is taken after it. */
static void *CaptureAiModelDetachThread(void *arg)
{
    pthread_setname_np(pthread_self(), "CaptureAiModel");
    int layer = *(int *)arg;
    char path[256] = {0};
    snprintf(path, sizeof(path), "%s/%d.jpg", FileManagerGetLayersImagePath(), layer);
    char *error = CaptureCamera(0, "ai_model_capture", path);
    if (error != NULL) {
        logcImpl(2, "Control/AppPrint.c:4232", "%s capture or encoding failed! res = %s\n", __func__, error);
        return NULL;
    }
    SystemCmdKeepNewestJpg(FileManagerGetLayersImagePath(), 6);
    pthread_detach(pthread_self());
    isLayerCaptureRunning = false;
    return NULL;
}

/* Nothing calls it. */
int AppPrintCaptureLayer(int layer)
{
    captureLayer = layer;
    if (isLayerCaptureRunning) {
        logcImpl(2, "Control/AppPrint.c:4262", "capture AiModelDetach runing\n");
        return -1;
    }
    logcImpl(1, "Control/AppPrint.c:4267", "start capture AiModelDetach");
    isLayerCaptureRunning = true;
    pthread_t thread = -1;
    pthread_create(&thread, NULL, CaptureAiModelDetachThread, &captureLayer);
    return 0;
}
