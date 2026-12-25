/* What the printer answers: klippy's reply to every command, its console lines with the fault codes, its status objects; and the same for the older serial
 * printer (0x5fb90-0x700a4), which nothing starts; only its list of gcode files is in use. master-server 1.1.8.0's Control/GcodeCmdResAnl.c
 * (0x5f0b0-0x8fea8), 1:1 reference in stock's function order. GPLv3. */
#include "GcodeCmdResAnl.h"

#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <json-c/json.h>
#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#include "AiDetectModule.h"
#include "AiMode.h"
#include "AppFuncModule.h"
#include "AppModeAutoPrint.h"
#include "AppModeSdPrint.h"
#include "AppPrint.h"
#include "ConfigAnl.h"
#include "Controller.h"
#include "DataTracking.h"
#include "DataTrackingCfs.h"
#include "DataTrackingPrintControl.h"
#include "DataTrackingPrintLifecycle.h"
#include "EmptyPrintDetect.h"
#include "FileManager.h"
#include "GcodeManager.h"
#include "MasterServer.pb-c.h"
#include "MaterialDetect.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "MultiColorControl.h"
#include "PastaDetectV2.h"
#include "PrintControl.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "SocketKlipper.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "logc.h"
#include "multiColor.h"

/* Declared here: with _GNU_SOURCE, sscanf would be another symbol than stock calls. */
int pthread_setname_np(pthread_t thread, const char *name);

/* Every handler of one kind has the same parameters; most need few of them. */
#define SERIAL_ANSWER(name)                                                                                            \
    static int name(__attribute__((unused)) SerialRequest request, __attribute__((unused)) char *data,                 \
                    __attribute__((unused)) int len, int result)
#define KLIPPER_ANSWER(name) static int name(__attribute__((unused)) KlipperRequest *request, struct json_object *reply)

/* A reply without an object under "result" is an error reply; PrintControl.c has shown its text by then. */
#define NEED_RESULT                                                                                                    \
    struct json_object *result = json_object_object_get(reply, "result");                                              \
    if (result == NULL || !json_object_is_type(result, json_type_object))                                              \
    return -1

#define LOG_REPLY(object, location)                                                                                    \
    logcImpl(1, location, "resObj = %s", json_object_to_json_string_ext(object, JSON_C_TO_STRING_NOSLASHESCAPE))

/* Packs the GcodeCmdRes named res into a frame; then ANSWER hands it to the manager that sent the command. */
#define PACK_ANSWER(command)                                                                                           \
    unsigned char packed[MSG_FRAME_DATA] = {0};                                                                        \
    size_t packedLen = gcode_cmd_res__pack(&res, packed);                                                              \
    MsgFrame frame;                                                                                                    \
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, command, packed, packedLen);                                          \
    size_t size = packedLen + 16
#define ANSWER(to, command, location)                                                                                  \
    PACK_ANSWER(command);                                                                                              \
    MSG_REPLY(to, frame, size, location)
#define ANSWER_ALL(value, command)                                                                                     \
    GcodeCmdRes res = GCODE_CMD_RES__INIT;                                                                             \
    res.result = value;                                                                                                \
    PACK_ANSWER(command);                                                                                              \
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);                                                                         \
    MSG_SEND(MSG_ORIGIN_APP, frame, size);                                                                             \
    MSG_SEND(MSG_ORIGIN_WEB, frame, size)

/* The AutoPidResult named res to the screen. */
#define SHOW_PID_RESULT                                                                                                \
    unsigned char packed[MSG_FRAME_DATA] = {0};                                                                        \
    size_t packedLen = auto_pid_result__pack(&res, packed);                                                            \
    MsgFrame frame;                                                                                                    \
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 5013, packed, packedLen);                                             \
    size_t size = packedLen + 16;                                                                                      \
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size)

/* The material file has new content: screen, app and web page read it again. */
#define TELL_MATERIAL_CHANGED(frame, size)                                                                             \
    MsgFrame frame;                                                                                                    \
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_CONTROLLER, 8506);                                                          \
    size_t size = 16;                                                                                                  \
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);                                                                         \
    MSG_SEND(MSG_ORIGIN_APP, frame, size);                                                                             \
    MSG_SEND(MSG_ORIGIN_WEB, frame, size)

#define KEEP_MESH(mesh)                                                                                                \
    UpdataPara para = ShareStateGetUpdataPara();                                                                       \
    bzero(para.bedMesh, sizeof(para.bedMesh));                                                                     \
    memcpy(para.bedMesh, mesh, strlen(mesh) < sizeof(para.bedMesh) ? strlen(mesh) : sizeof(para.bedMesh));       \
    ShareStateSetUpdataPara(para)

/* A command to the older serial printer whose answer brings the shared state up to date. */
#define ASK_PRINTER(cmd, text)                                                                                         \
    ProtobufCBinaryData gcode = {0};                                                                                   \
    gcode.data = (uint8_t *)text;                                                                                      \
    gcode.len = strlen(text);                                                                                          \
    PrintControlQueueGcode(cmd, 0, &gcode, MSG_ORIGIN_CONTROLLER)

/* The numbers a pattern found in source (match, count) into values; convert reads one from the text number. */
#define READ_NUMBERS(source, convert)                                                                                  \
    for (int i = 0; i < count; i++) {                                                                                  \
        int length = match[i].end - match[i].start;                                                                    \
        char number[length + 1];                                                                                       \
        memset(number, 0, length + 1);                                                                                 \
        memcpy(number, &source[match[i].start], length);                                                               \
        number[length] = '\0';                                                                                         \
        float value = convert;                                                                                         \
        values[i] = value;                                                                                             \
    }

/* The numbers of one line of the M503 report, from text to the line's end. */
#define READ_SETTING(location, format, numberPattern, most, convert)                                                   \
    char *end = strchr(text, '\n');                                                                                    \
    memcpy(line, text, end - text);                                                                                    \
    logcImpl(1, location, format, line);                                                                               \
    const char *pattern = numberPattern;                                                                               \
    SystemCmdMatch match[most] = {0};                                                                                  \
    int count = SystemCmdRegexMatch(line, pattern, match, most);                                                       \
    int values[most] = {0};                                                                                            \
    READ_NUMBERS(line, convert)
#define STORE_AXES(location, first, field)                                                                             \
    logcImpl(1, location, "X = %d, Y = %d, Z = %d, E = %d", values[first], values[first + 1], values[first + 2],       \
             values[first + 3]);                                                                                       \
    ShareStateAxes axes;                                                                                               \
    axes.x = values[first];                                                                                            \
    axes.y = values[first + 1];                                                                                        \
    axes.z = values[first + 2];                                                                                        \
    axes.e = values[first + 3];                                                                                        \
    para->field = axes

/* For scandir: the later or larger file comes last. */
#define COMPARE_FILES(field)                                                                                           \
    struct stat first;                                                                                                 \
    struct stat second;                                                                                                \
    char firstPath[4096];                                                                                              \
    snprintf(firstPath, sizeof(firstPath), "%s/%s", scanPath, (*a)->d_name);                                           \
    char secondPath[4096];                                                                                             \
    snprintf(secondPath, sizeof(secondPath), "%s/%s", scanPath, (*b)->d_name);                                         \
    if (lstat(firstPath, &first) != 0)                                                                                 \
        return 0;                                                                                                      \
    if (lstat(secondPath, &second) != 0)                                                                               \
        return 0;                                                                                                      \
    return first.field - second.field

/* One find of the camera's look for printed waste (yolo's output, text). */
typedef struct AiWasteResult {
    int num;
    int label;
    float prob;
    float x;
    float y;
    float width;
    float height;
} AiWasteResult;

static bool queryConfigfile = true;
static bool powerLossCheck = true;
static bool serialReplyHandled;
static GcodeImageRange imageRange;
static int pidTime;
static PidPara curAutoPidResult;
static int levelPointCount;
static int aiPhotoInterval;
static char *lastVender[4]; /* by CFS unit, the JSON text of its last "vender" list */
static pthread_mutex_t materialFileLock;
static pthread_mutex_t boxTextLock;
static char *scanPath;

static bool IsSlotUnused(unsigned char box, const char *materialId);

static void BoxUuidToText(struct json_object *uuid, char *text, size_t size)
{
    if (text == NULL || size == 0)
        return;
    text[0] = '\0';
    if (uuid == NULL || !json_object_is_type(uuid, json_type_array))
        return;
    size_t length = snprintf(text, size, "uuid_");
    int count = json_object_array_length(uuid);
    for (int i = 0; i < count; i++) {
        struct json_object *item = json_object_array_get_idx(uuid, i);
        if (item == NULL || !json_object_is_type(item, json_type_int))
            continue;
        if (size <= length + 2)
            break;
        int written = snprintf(text + length, size - length, "%02X", (unsigned char)json_object_get_int(item));
        if (written <= 0)
            break;
        length += written;
    }
    if (length <= 5)
        text[0] = '\0';
}

void GcodeCmdResAnlSetQueryConfigfile(bool query)
{
    queryConfigfile = query;
}

bool GcodeCmdResAnlGetQueryConfigfile(void)
{
    return queryConfigfile;
}

void GcodeCmdResAnlSetPowerLossCheck(bool check)
{
    powerLossCheck = check;
}

bool GcodeCmdResAnlGetPowerLossCheck(void)
{
    return powerLossCheck;
}

static int FanPwm(double value)
{
    return (int)(value * 255.0 + 0.5);
}

/* klippy puts "//" before each line of a printed text; without them the text is JSON again. */
static void DropCommentMarks(char *text)
{
    char *from = text;
    char *to = text;
    while (*from != '\0') {
        if (from[0] == '/' && from[1] == '/') {
            from += 2;
            while (*from == ' ')
                from++;
        }
        while (*from != '\0' && *from != '\n')
            *to++ = *from++;
        if (*from == '\n')
            *to++ = *from++;
    }
    *to = '\0';
}

static int ProcessWasteAiDetectResult(const char *text, AiWasteResult *results, int max)
{
    const char *countPattern = "ai detection completed, cnt = ([0-9]+)";
    const char *resultPattern = "([0-9]+)\\s+([0-9]+)\\s+([0-9.]+)\\s+([0-9.]+)\\s+([0-9.]+)\\s+([0-9.]+)\\s+([0-9.]+)";
    SystemCmdMatch match[8];
    int found = SystemCmdRegexMatch(text, countPattern, match, 8);
    if (found > 0) {
        int start = match[1].start;
        int end = match[1].end;
        char number[10];
        memcpy(number, text + start, end - start);
        number[end - start] = '\0';
        int count = atoi(number);
        if (count < 0) {
            logcImpl(2, "Control/GcodeCmdResAnl.c:182", "ProcessWasteAiDetectResult no valid value\n");
            return -1;
        }
        int actualCount = count < max ? count : max;
        logcImpl(1, "Control/GcodeCmdResAnl.c:188", "ProcessWasteAiDetectResult actualCnt=%d", actualCount);
        const char *line = strstr(
            text, "num / re_label / re_prob / re_obj_rect_x / re_obj_rect_y / re_obj_rect_width / re_obj_rect_height");
        if (line != NULL) {
            line = strchr(line, '\n') + 1;
            for (int i = 0; i < actualCount && SystemCmdRegexMatch(line, resultPattern, match, 8) > 0; i++) {
                sscanf(line + match[0].start, "%d %d %f %f %f %f %f", &results[i].num, &results[i].label,
                       &results[i].prob, &results[i].x, &results[i].y, &results[i].width, &results[i].height);
                line += match[0].end + 1;
            }
            return actualCount;
        }
    }
    return -1;
}

int GcodeCmdResAnlGetFanPercent(double value, unsigned int fan)
{
    int fanMin = 0;
    double pwm;

    switch (fan) {
    case 0:
        fanMin = ShareStateGetPrintInfo()->printerParam.fan0Min;
        break;
    case 1:
        fanMin = ShareStateGetPrintInfo()->printerParam.fan1Min;
        break;
    case 2:
        fanMin = ShareStateGetPrintInfo()->printerParam.fan2Min;
        break;
    default:
        fanMin = 0;
        break;
    }
    pwm = value * 255.0;
    if (pwm <= fanMin)
        return 0;
    if (pwm >= 255.0)
        return 100;
    return (pwm - fanMin) / (255 - fanMin) * 100.0 + 0.5;
}

int GcodeCmdResAnlResetLevelPoints(void)
{
    levelPointCount = 0;
    return 0;
}

int GcodeCmdResAnlSetPidTime(int seconds)
{
    pidTime = seconds;
    return 0;
}

static int ClearResumeState(void)
{
    ShareStateSetPauseStatus(0);
    return 0;
}

static int ClearPidResult(void)
{
    memset(&curAutoPidResult, 0, sizeof(curAutoPidResult));
    return 0;
}

void GcodeCmdResAnlSetImageRange(GcodeImageRange range)
{
    imageRange = range;
}

GcodeImageRange GcodeCmdResAnlGetImageRange(void)
{
    return imageRange;
}

SERIAL_ANSWER(SerialHandshake)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:303", "Serial Port Handshake result = %d", result);
    if (result != 0) {
        PrintControlDropQueuedTypes();
        AppPrintStartupBatch();
        ShareStateSetKlipperReady(1);
        ShareStateSetConfigReady(1);
    }
    return 0;
}

SERIAL_ANSWER(SerialSelectFile)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:328", "select print file result = %d", result);
    return 0;
}

SERIAL_ANSWER(SerialStartPrint)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:343", "start print file result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ANSWER(request.origin, 6001, "Control/GcodeCmdResAnl.c:350");
    return 0;
}

SERIAL_ANSWER(SerialPausePrint)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:366", "pause print file result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ANSWER(request.origin, 6007, "Control/GcodeCmdResAnl.c:373");
    return 0;
}

SERIAL_ANSWER(SerialResumePrint)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:389", "resume print file result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ANSWER(request.origin, 6009, "Control/GcodeCmdResAnl.c:396");
    return 0;
}

SERIAL_ANSWER(SerialStopPrint)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:412", "stop print file result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    if (result != 0)
        AppPrintSetDevMode(0);
    ANSWER(request.origin, 6011, "Control/GcodeCmdResAnl.c:423");
    return 0;
}

SERIAL_ANSWER(SerialParkHead)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:438", "Park Head Print result = %d", result);
    ClearResumeState();
    return 0;
}

SERIAL_ANSWER(SerialBreakContinue)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:453", "Break Continue result = %d", result);
    ClearResumeState();
    return 0;
}

SERIAL_ANSWER(SerialStopTempHeating)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:469", "stop temp heating result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ANSWER(request.origin, 6041, "Control/GcodeCmdResAnl.c:476");
    return 0;
}

SERIAL_ANSWER(SerialReturnHome)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:492", "device return home result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ANSWER(request.origin, 6013, "Control/GcodeCmdResAnl.c:499");
    return 0;
}

SERIAL_ANSWER(SerialControlXyzMove)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:515", "control xyz move result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ANSWER(request.origin, 6015, "Control/GcodeCmdResAnl.c:522");
    return 0;
}

SERIAL_ANSWER(SerialSetAxisRecoup)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:538", "set Axis Recoup result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ASK_PRINTER(105, "M503");
    ANSWER(request.origin, 6043, "Control/GcodeCmdResAnl.c:550");
    return 0;
}

SERIAL_ANSWER(SerialSetHomeOffset)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:566", "set Home Offset result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ASK_PRINTER(105, "M503");
    ANSWER(request.origin, 6079, "Control/GcodeCmdResAnl.c:578");
    return 0;
}

SERIAL_ANSWER(SerialMotorLock)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:594", "motor lock result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ANSWER(request.origin, 6031, "Control/GcodeCmdResAnl.c:601");
    return 0;
}

SERIAL_ANSWER(SerialMotorUnlock)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:617", "motor unlock result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ANSWER(request.origin, 6033, "Control/GcodeCmdResAnl.c:624");
    return 0;
}

SERIAL_ANSWER(SerialSetNozzleTemp)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:640", "Set Nozzle Temp result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ASK_PRINTER(100, "M105");
    ANSWER(request.origin, 6045, "Control/GcodeCmdResAnl.c:652");
    return 0;
}

SERIAL_ANSWER(SerialSetBedTemp)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:668", "Set Bed Temp result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ASK_PRINTER(100, "M105");
    ANSWER(request.origin, 6047, "Control/GcodeCmdResAnl.c:680");
    return 0;
}

SERIAL_ANSWER(SerialOpenFan)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:696", "Contol Open Fan result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ANSWER(request.origin, 6019, "Control/GcodeCmdResAnl.c:703");
    return 0;
}

SERIAL_ANSWER(SerialStopFan)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:719", "Contol Stop Fan result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ANSWER(request.origin, 6021, "Control/GcodeCmdResAnl.c:726");
    return 0;
}

SERIAL_ANSWER(SerialAbsolutePositioning)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:742", "Absolute Positioning result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ANSWER(request.origin, 6035, "Control/GcodeCmdResAnl.c:749");
    return 0;
}

SERIAL_ANSWER(SerialRelativePositioning)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:765", "Relative Positioning result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ANSWER(request.origin, 6037, "Control/GcodeCmdResAnl.c:772");
    return 0;
}

SERIAL_ANSWER(SerialAutoLevel)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:788", "Device Auto Level result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ShareStateSetAutoLevelProgress(100);
    logcImpl(1, "Control/GcodeCmdResAnl.c:792", "auto level current progress = %d%%",
             ShareStateGetDeviceState().autoLevelProgress);
    ProtobufCBinaryData gcode = {0};
    gcode.data = (uint8_t *)"M8016";
    gcode.len = strlen("M8016");
    PrintControlQueueGcode(1063, 0, &gcode, MSG_ORIGIN_CONTROLLER);
    gcode.data = (uint8_t *)"M503";
    gcode.len = strlen("M503");
    PrintControlQueueGcode(105, 0, &gcode, MSG_ORIGIN_CONTROLLER);
    ANSWER(request.origin, 6027, "Control/GcodeCmdResAnl.c:808");
    return 0;
}

SERIAL_ANSWER(SerialSetHotendPid)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:824", "Set Hotend Temp Pid result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ASK_PRINTER(105, "M503");
    ANSWER(request.origin, 6049, "Control/GcodeCmdResAnl.c:836");
    return 0;
}

SERIAL_ANSWER(SerialSetBedPid)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:852", "Set Bed Temp Pid result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ASK_PRINTER(105, "M503");
    ANSWER(request.origin, 6051, "Control/GcodeCmdResAnl.c:864");
    return 0;
}

SERIAL_ANSWER(SerialResetDevice)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:879", "Control Device Reset result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ANSWER(request.origin, 6039, "Control/GcodeCmdResAnl.c:886");
    return 0;
}

SERIAL_ANSWER(SerialResetDeviceSave)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:901", "Set Dev Reset Save result = %d", result);
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_CONTROLLER, 5003);
    size_t size = 16;
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    return 0;
}

SERIAL_ANSWER(SerialSetStepValue)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:918", "Set Step Value result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ASK_PRINTER(105, "M503");
    ANSWER(request.origin, 6057, "Control/GcodeCmdResAnl.c:930");
    return 0;
}

SERIAL_ANSWER(SerialSetMaxAcceleration)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:946", "Set Max Acceleration result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ASK_PRINTER(105, "M503");
    ANSWER(request.origin, 6059, "Control/GcodeCmdResAnl.c:958");
    return 0;
}

SERIAL_ANSWER(SerialSetMaxSpeed)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:974", "Set Max Speed result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ASK_PRINTER(105, "M503");
    ANSWER(request.origin, 6061, "Control/GcodeCmdResAnl.c:986");
    return 0;
}

SERIAL_ANSWER(SerialSetMaxJerk)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1002", "Set Max Jerk result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ASK_PRINTER(105, "M503");
    ANSWER(request.origin, 6063, "Control/GcodeCmdResAnl.c:1014");
    return 0;
}

SERIAL_ANSWER(SerialSetMaterialDetect)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1030", "Set Material Delect result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ASK_PRINTER(105, "M503");
    ANSWER(request.origin, 6073, "Control/GcodeCmdResAnl.c:1042");
    return 0;
}

SERIAL_ANSWER(SerialSetPowerLossSwitch)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1058", "Set Power loss sw result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ASK_PRINTER(105, "M503");
    ANSWER(request.origin, 6075, "Control/GcodeCmdResAnl.c:1070");
    return 0;
}

SERIAL_ANSWER(SerialSetPrintSpeed)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1086", "Set Print Speed result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ASK_PRINTER(106, "M220");
    ANSWER(request.origin, 6053, "Control/GcodeCmdResAnl.c:1098");
    return 0;
}

SERIAL_ANSWER(SerialSetCrTouch)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1114", "Set Cr Touch result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ANSWER(request.origin, 6077, "Control/GcodeCmdResAnl.c:1121");
    return 0;
}

SERIAL_ANSWER(SerialHotendAutoPid)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1137", "Set Start Hotend Auto Pid result = %d", result);
    if (result != 0) {
        PidInfo pid = PID_INFO__INIT;
        pid.p = curAutoPidResult.p;
        pid.i = curAutoPidResult.i;
        pid.d = curAutoPidResult.d;
        AutoPidResult res = AUTO_PID_RESULT__INIT;
        res.hotend = &pid;
        SHOW_PID_RESULT;
        ClearPidResult();
    }
    return 0;
}

SERIAL_ANSWER(SerialBedAutoPid)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1170", "Set Start Hotbed Auto Pid result = %d", result);
    if (result != 0) {
        PidInfo pid = PID_INFO__INIT;
        pid.p = curAutoPidResult.p;
        pid.i = curAutoPidResult.i;
        pid.d = curAutoPidResult.d;
        AutoPidResult res = AUTO_PID_RESULT__INIT;
        res.hotbed = &pid;
        SHOW_PID_RESULT;
        ClearPidResult();
    }
    return 0;
}

SERIAL_ANSWER(SerialSaveConfig)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1203", "Set Print save config result = %d", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ANSWER(request.origin, 6081, "Control/GcodeCmdResAnl.c:1210");
    return 0;
}

SERIAL_ANSWER(SerialInsertFilament)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1225", "Set Insert Filament result = %d", result);
    if (result != 0) {
        if (ShareStateGetDeviceState().materialDetector[0] == 2)
            MaterialDetectSetStatus(3, 0);
        else
            MaterialDetectSetStatus(0, 0);
    }
    return 0;
}

SERIAL_ANSWER(SerialCxswGetPrintStatus)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1247", "Cxsw Get Print Status result = %d", result);
    return 0;
}

SERIAL_ANSWER(SerialCxswGetDeviceInfo)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1262", "Cxsw Get Print Dev Info result = %d", result);
    logcImpl(0, "Control/GcodeCmdResAnl.c:1263", "Print Dev Info = %s", data);
    if (result != 0 && strstr(data, "Unknown command") == NULL) {
        char *model = NULL;
        char *version = NULL;
        char *lengthText = NULL;
        char *widthText = NULL;
        char *heightText = NULL;
        int part = 0;
        char *rest = NULL;
        char *item = strtok_r(data, ";", &rest);
        while (item != NULL) {
            part++;
            switch (part) {
            case 1:
                model = strstr(item, "Model:") + strlen("Model:");
                break;
            case 2:
                version = strstr(item, "Version:") + strlen("Version:");
                break;
            case 3: {
                char *size = strstr(item, "Size:") + strlen("Size:");
                int side = 0;
                char *sizeRest = NULL;
                char *number = strtok_r(size, "x", &sizeRest);
                while (number != NULL) {
                    side++;
                    switch (side) {
                    case 1:
                        lengthText = number;
                        break;
                    case 2:
                        widthText = number;
                        break;
                    case 3:
                        heightText = number;
                        break;
                    }
                    number = strtok_r(NULL, "x", &sizeRest);
                }
                break;
            }
            }
            item = strtok_r(NULL, ";", &rest);
        }
        int length = 0;
        int width = 0;
        int height = 0;
        if (lengthText != NULL)
            length = atoi(lengthText);
        if (widthText != NULL)
            width = atoi(widthText);
        if (heightText != NULL)
            height = atoi(heightText);
        logcImpl(1, "Control/GcodeCmdResAnl.c:1312", "==============================");
        if (model != NULL)
            logcImpl(1, "Control/GcodeCmdResAnl.c:1313", "Model = %s", model);
        if (version != NULL)
            logcImpl(1, "Control/GcodeCmdResAnl.c:1314", "Version = %s", version);
        logcImpl(1, "Control/GcodeCmdResAnl.c:1315", "length = %d", length);
        logcImpl(1, "Control/GcodeCmdResAnl.c:1316", "width = %d", width);
        logcImpl(1, "Control/GcodeCmdResAnl.c:1317", "height = %d", height);
        logcImpl(1, "Control/GcodeCmdResAnl.c:1318", "==============================\n");
        SystemConfigProto config = SYSTEM_CONFIG_PROTO__INIT;
        config.has_model_str = 1;
        config.model_str.data = (uint8_t *)model;
        config.model_str.len = strlen(model);
        config.has_fw_version = 1;
        config.fw_version.data = (uint8_t *)version;
        config.fw_version.len = strlen(version);
        config.has_bed_length = 1;
        config.bed_length = length;
        config.has_bed_width = 1;
        config.bed_width = width;
        config.has_bed_hight = 1;
        config.bed_hight = height;
        SaveFileUpdateSystemConfig(&config);
    }
    return 0;
}

SERIAL_ANSWER(SerialCxswSetOffsetAndTime)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1351", "Cxsw Set Offset And Time result = %d", result);
    return 0;
}

SERIAL_ANSWER(SerialCxswSetPrintFileInfo)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1366", "Cxsw Cxsw Set Print File Info result = %d", result);
    return 0;
}

SERIAL_ANSWER(SerialCxswGetPowerLoss)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1381", "Cxsw Get Power loss result = %d", result);
    logcImpl(0, "Control/GcodeCmdResAnl.c:1382", "Power loss info = %s", data);
    if (result != 0 && strstr(data, "Unknown command") == NULL) {
        char *fileName = NULL;
        char *offset = NULL;
        char *elapsedTime = NULL;
        char *count = NULL;
        int part = 0;
        char *rest = NULL;
        char *item = strtok_r(data, ";", &rest);
        while (item != NULL) {
            part++;
            switch (part) {
            case 1:
                fileName = strstr(item, "filename:") + strlen("filename:");
                break;
            case 2:
                offset = strstr(item, "offset:") + strlen("offset:");
                break;
            case 3:
                elapsedTime = strstr(item, "elapsedtime:") + strlen("elapsedtime:");
                break;
            case 4:
                count = strstr(item, "count:") + strlen("count:");
                break;
            }
            item = strtok_r(NULL, ";", &rest);
        }
        if (fileName != NULL && strlen(fileName) != 0) {
            ShareStateClearPowerLossFile();
            PrintInfo *info = ShareStateGetPrintInfo();
            memcpy(info->powerLossFile, fileName, strlen(fileName));
            info->powerLossOffset = atoi(offset);
            info->powerLossElapsed = atoi(elapsedTime);
            info->powerLossCount = atoi(count);
            logcImpl(1, "Control/GcodeCmdResAnl.c:1412", "==============================");
            logcImpl(1, "Control/GcodeCmdResAnl.c:1413", "power loss info");
            logcImpl(1, "Control/GcodeCmdResAnl.c:1414", "filename = %s", info->powerLossFile);
            logcImpl(1, "Control/GcodeCmdResAnl.c:1415", "offset = %d", info->powerLossOffset);
            logcImpl(1, "Control/GcodeCmdResAnl.c:1416", "elapsedtime = %d", info->powerLossElapsed);
            logcImpl(1, "Control/GcodeCmdResAnl.c:1417", "count = %d", info->powerLossCount);
            logcImpl(1, "Control/GcodeCmdResAnl.c:1418", "==============================\n");
            ControllerReportPowerLossFile(info->powerLossFile);
        } else {
            logcImpl(1, "Control/GcodeCmdResAnl.c:1421", "No power outage to resume the task\n");
        }
    }
    return 0;
}

SERIAL_ANSWER(SerialCxswStopPrint)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1438", "Cxsw Set Stop Pirint result = %d", result);
    return 0;
}

SERIAL_ANSWER(SerialCxswPauseResume)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1453", "Cxsw Set Paue Resume result = %d", result);
    return 0;
}

SERIAL_ANSWER(SerialCxswStartAutoRecoup)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1468", "Cxsw Start Auto Recoup result = %d", result);
    return 0;
}

SERIAL_ANSWER(SerialCxswGetLevelPoints)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1482", "Cxsw Get Level Points result = %d", result);
    logcImpl(0, "Control/GcodeCmdResAnl.c:1483", "Level Points = %s", data);
    if (result != 0 && strstr(data, "Unknown command") == NULL) {
        char *text = strstr(data, "ok ");
        if (text == NULL)
            return -1;
        text += strlen("ok ");
        char *sText = NULL;
        char *xText = NULL;
        char *yText = NULL;
        char *rest = NULL;
        char *item = strtok_r(text, " ", &rest);
        while (item != NULL) {
            if (strchr(item, 'S') != NULL)
                sText = strchr(item, 'S') + 1;
            if (strchr(item, 'X') != NULL)
                xText = strchr(item, 'X') + 1;
            if (strchr(item, 'Y') != NULL)
                yText = strchr(item, 'Y') + 1;
            item = strtok_r(NULL, " ", &rest);
        }
        int s = 0;
        int x = 0;
        int y = 0;
        if (sText != NULL)
            s = atoi(sText);
        if (xText != NULL)
            x = atoi(xText);
        if (yText != NULL)
            y = atoi(yText);
        logcImpl(1, "Control/GcodeCmdResAnl.c:1507", "==============================");
        logcImpl(1, "Control/GcodeCmdResAnl.c:1508", "S  = %d", s);
        logcImpl(1, "Control/GcodeCmdResAnl.c:1509", "X  = %d", x);
        logcImpl(1, "Control/GcodeCmdResAnl.c:1510", "Y  = %d", y);
        logcImpl(1, "Control/GcodeCmdResAnl.c:1511", "==============================");
        UpdataPara para = ShareStateGetUpdataPara();
        para.levelPointsX = x;
        para.levelPointsY = y;
        ShareStateSetUpdataPara(para);
    }
    return 0;
}

SERIAL_ANSWER(SerialCxswSetLevelPoints)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1533", "Cxsw Set Level Points result = %d", result);
    logcImpl(0, "Control/GcodeCmdResAnl.c:1534", "Level Points = %s", data);
    if (result != 0 && strstr(data, "Unknown command") == NULL) {
        ASK_PRINTER(1063, "M8016");
    }
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    ANSWER(request.origin, 6029, "Control/GcodeCmdResAnl.c:1552");
    return 0;
}

SERIAL_ANSWER(SerialCxswSetActivelyAcquire)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1568", "Cxsw Set Actively Acquire result = %d", result);
    return 0;
}

int GcodeCmdResAnlSerialTemps(char *data, __attribute__((unused)) int len, int result)
{
    if (result == 0) {
        logcImpl(2, "Control/GcodeCmdResAnl.c:1584", "The serial port connection is abnormal!\n");
        return -1;
    }
    if (strstr(data, "Unknown command") != NULL)
        return -1;
    const char *pattern = "[-|+]?[0-9]{1,3}.[0-9]{2}";
    SystemCmdMatch match[5] = {0};
    int count = SystemCmdRegexMatch(data, pattern, match, 5);
    int values[5] = {0};
    READ_NUMBERS(data, atof(number) * 100.0 + 0.5);
    logcImpl(1, "Control/GcodeCmdResAnl.c:1605", "T0 = %d, T1 = %d, B0 = %d, B1 = %d", values[0], values[1], values[2],
             values[3]);
    ShareStateSetNozzleTemp(values[0], 0);
    ShareStateSetNozzleTarget(values[1], 0);
    ShareStateSetBedTemp(values[2], 0);
    ShareStateSetBedTarget(values[3], 0);
    return 0;
}

/* What scandir keeps of a folder that one 3MF was unpacked into: its gcode files. */
static int KeepGcodeFile(const struct dirent *entry)
{
    if (entry->d_type != DT_REG || entry->d_name[0] == '.' || !SystemCmdEndsWith(entry->d_name, ".gcode"))
        return 0;
    return 1;
}

static int KeepGcodeFileOrDir(const struct dirent *entry)
{
    if ((entry->d_type != DT_DIR && entry->d_type != DT_REG) || strcmp(".", entry->d_name) == 0 ||
        strcmp("..", entry->d_name) == 0 || entry->d_name[0] == '.' ||
        (entry->d_type == DT_DIR && strstr(entry->d_name, "System Volume Information") != NULL) ||
        (entry->d_type == DT_REG && !SystemCmdEndsWith(entry->d_name, ".gcode")))
        return 0;
    return 1;
}

static int CompareChangeTime(const struct dirent **a, const struct dirent **b)
{
    COMPARE_FILES(st_ctime);
}

static int CompareSize(const struct dirent **a, const struct dirent **b)
{
    COMPARE_FILES(st_size);
}

static int CompareMode(const struct dirent **a, const struct dirent **b)
{
    COMPARE_FILES(st_mode);
}

/* The plates of an unpacked 3MF end in _<number>.gcode; the last plate comes first. */
static int ComparePlateNumber(const struct dirent **a, const struct dirent **b)
{
    char *mark = NULL;
    char first[255] = {0};
    char second[255] = {0};
    mark = strrchr((*a)->d_name, '_') + 1;
    if (mark != NULL)
        strcat(first, mark);
    mark = strrchr((*b)->d_name, '_') + 1;
    if (mark != NULL)
        strcat(second, mark);
    mark = strchr(first, '.');
    if (mark != NULL)
        *mark = '\0';
    mark = strchr(second, '.');
    if (mark != NULL)
        *mark = '\0';
    return atoi(second) - atoi(first);
}

static int WriteGcodeFileInfo(int fd, char *path, int sort, int fileId)
{
    scanPath = path;
    logcImpl(1, "Control/GcodeCmdResAnl.c:1746", "gcode file path = %s", scanPath);
    int (*compare)(const struct dirent **, const struct dirent **) = alphasort;
    int (*keep)(const struct dirent *);
    switch (sort) {
    case 1:
    case 2:
        compare = alphasort;
        break;
    case 3:
    case 4:
        compare = CompareChangeTime;
        break;
    case 5:
    case 6:
        compare = CompareMode;
        break;
    case 7:
    case 8:
        compare = CompareSize;
        break;
    }
    keep = KeepGcodeFileOrDir;
    if (GcodeManagerIsUnpackedDir(path)) {
        keep = KeepGcodeFile;
        compare = ComparePlateNumber;
    }
    struct dirent **entries = NULL;
    int count = scandir(path, &entries, keep, compare);
    for (int i = 0; i < count; i++) {
        int index = i;
        if (sort == 2 || sort == 4 || sort == 6 || sort == 8)
            index = count - 1 - i;
        struct dirent *entry = entries[index];
        int length = strlen(path) + entry->d_reclen + 10;
        char filePath[length];
        memset(filePath, 0, length);
        sprintf(filePath, "%s/%s", path, entry->d_name);
        struct json_object *type = NULL;
        if (entry->d_type == DT_DIR) {
            if (GcodeManagerIsUnpackedDir(filePath))
                type = json_object_new_int(3);
            else
                type = json_object_new_int(2);
        } else {
            type = json_object_new_int(1);
        }
        struct json_object *info = json_object_new_object();
        fileId++;
        json_object_object_add(info, "fileId", json_object_new_int(fileId));
        json_object_object_add(info, "type", type);
        json_object_object_add(info, "fileName", json_object_new_string_len(filePath, strlen(filePath)));
        struct stat st;
        int ret = lstat(filePath, &st);
        if (ret == -1) {
            logcImpl(2, "Control/GcodeCmdResAnl.c:1807", "%s get info error !", filePath);
            PrintControlWriteMsg(fd, info);
            json_object_put(info);
            free(entry);
            continue;
        }
        json_object_object_add(info, "fileSize", json_object_new_int(st.st_size));
        json_object_object_add(info, "cTime", json_object_new_int(st.st_ctime));
        json_object_object_add(info, "thumbnail", json_object_new_string_len("", 0));
        json_object_object_add(info, "timeCost", json_object_new_int(0));
        json_object_object_add(info, "consumables", json_object_new_int(0));
        json_object_object_add(info, "floorHeight", json_object_new_int(0));
        json_object_object_add(info, "modelX", json_object_new_int(0));
        json_object_object_add(info, "modelY", json_object_new_int(0));
        json_object_object_add(info, "modelZ", json_object_new_int(0));
        json_object_object_add(info, "material", json_object_new_string_len("", 0));
        json_object_object_add(info, "nozzleTemp", json_object_new_int(0));
        json_object_object_add(info, "bedTemp", json_object_new_int(0));
        json_object_object_add(info, "software", json_object_new_string_len("", 0));
        json_object_object_add(info, "colors", json_object_new_string_len("", 0));
        json_object_object_add(info, "materialIds", json_object_new_string_len("", 0));
        logcImpl(1, "Control/GcodeCmdResAnl.c:1829", "fileId = %d, name = %s, fileSize = %d", fileId, filePath,
                 (int)st.st_size);
        PrintControlWriteMsg(fd, info);
        json_object_put(info);
        free(entry);
    }
    free(entries);
    return fileId;
}

int GcodeCmdResAnlListGcodeFiles(char *path, int sort, char *outFile)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1846", "start get local gcode file info");
    if (access(FileManagerGetTmpCrealityPath(), F_OK) != 0) {
        char cmd[254] = {0};
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", FileManagerGetTmpCrealityPath());
        char output[1024] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output)))
            logcImpl(2, "Control/GcodeCmdResAnl.c:1855", "system fail! res = %s\n", output);
    }
    int fd = open(outFile, O_RDWR | O_CREAT | O_TRUNC, 0777);
    if (fd < 0)
        logcImpl(3, "Control/GcodeCmdResAnl.c:1862", "open %s failed.Fd = %d.", outFile, fd);
    struct json_object *sum = json_object_new_object();
    json_object_object_add(sum, "fileSum", json_object_new_int(0));
    PrintControlWriteMsg(fd, sum);
    json_object_put(sum);
    int count = WriteGcodeFileInfo(fd, path, sort, 0);
    if (count == 0)
        logcImpl(2, "Control/GcodeCmdResAnl.c:1875", "current local no gcode file\n");
    close(fd);
    fd = -1;
    PrintControlSetFileSum(outFile, count);
    logcImpl(1, "Control/GcodeCmdResAnl.c:1883", "save local gcode file info finish\n");
    return count;
}

SERIAL_ANSWER(SerialGetGcodeFile)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1897", "Get Gcode File result = %d", result);
    if (result != 0) {
        if (strstr(data, "No media") != NULL)
            logcImpl(1, "Control/GcodeCmdResAnl.c:1902", "The printer does not have an SD card\n");
        int fileSum = PrintControlGetFileSum(FileManagerGetTmpGcodeFileInfoPath());
        char text[16] = {0};
        snprintf(text, sizeof(text), "%d", fileSum);
        GcodeCmdRes res = GCODE_CMD_RES__INIT;
        res.result = fileSum >= 0;
        res.has_resstr = 1;
        res.resstr.data = (uint8_t *)text;
        res.resstr.len = strlen(text) + 1;
        ANSWER(request.origin, 6137, "Control/GcodeCmdResAnl.c:1918");
    }
    return 0;
}

SERIAL_ANSWER(SerialGetGcodeFileImage)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1935", "Get Gcode File Image result = %d", result);
    if (result != 0)
        PrintControlGetThumbnail(FileManagerGetTmpGcodeFileInfoPath(), request.origin, result);
    return 0;
}

SERIAL_ANSWER(SerialGetGcodeFilePhoto)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:1952", "Get Gcode File photo result = %d", result);
    return 0;
}

SERIAL_ANSWER(SerialGetPosition)
{
    unsigned char axes[MSG_FRAME_DATA] = {0};
    size_t axesLen = 0;
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = result;
    if (result != 0 && strstr(data, "Unknown command") == NULL) {
        const char *pattern = "[-|+]?[0-9]{1,3}.[0-9]{2}";
        SystemCmdMatch match[5] = {0};
        int count = SystemCmdRegexMatch(data, pattern, match, 5);
        int values[5] = {0};
        READ_NUMBERS(data, atof(number) * 100.0 + 0.5);
        logcImpl(1, "Control/GcodeCmdResAnl.c:1991", "X = %d, Y = %d, Z = %d, E = %d", values[0], values[1], values[2],
                 values[3]);
        AxisPara axisPara = AXIS_PARA__INIT;
        axisPara.has_x = 1;
        axisPara.x = values[0];
        axisPara.has_y = 1;
        axisPara.y = values[1];
        axisPara.has_z = 1;
        axisPara.z = values[2];
        axisPara.has_e = 1;
        axisPara.e = values[3];
        axesLen = axis_para__pack(&axisPara, axes);
        res.has_resstr = 1;
        res.resstr.data = axes;
        res.resstr.len = axesLen;
    }
    ANSWER(request.origin, 6143, "Control/GcodeCmdResAnl.c:2012");
    return 0;
}

static int ReadHotendPid(char *data, __attribute__((unused)) int len, UpdataPara *para)
{
    char line[100] = {0};
    char *text = strstr(data, "M301");
    if (text != NULL) {
        READ_SETTING("Control/GcodeCmdResAnl.c:2032", "temp Pid = %s", "[-|+]?[0-9]{1,4}.[0-9]{2}", 5,
                     atof(number) * 100.0 + 0.5);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2049", "P = %d, I = %d, D = %d", values[0], values[1], values[2]);
        PidPara pid;
        pid.p = values[0];
        pid.i = values[1];
        pid.d = values[2];
        para->hotendPid = pid;
    }
    return 0;
}

static int ReadBedPid(char *data, __attribute__((unused)) int len, UpdataPara *para)
{
    char line[100] = {0};
    char *text = strstr(data, "M304");
    if (text != NULL) {
        READ_SETTING("Control/GcodeCmdResAnl.c:2075", "temp Pid = %s", "[-|+]?[0-9]{1,4}.[0-9]{2}", 5,
                     atof(number) * 100.0 + 0.5);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2092", "P = %d, I = %d, D = %d", values[0], values[1], values[2]);
        PidPara pid;
        pid.p = values[0];
        pid.i = values[1];
        pid.d = values[2];
        para->bedPid = pid;
    }
    return 0;
}

static int ReadAxisRecoup(char *data, __attribute__((unused)) int len, UpdataPara *para)
{
    char line[100] = {0};
    char *text = strstr(data, "M851");
    if (text != NULL) {
        READ_SETTING("Control/GcodeCmdResAnl.c:2118", "axis Recoup = %s", "[-|+]?[0-9]{1,3}.[0-9]{2}", 5,
                     atof(number) * 100.0 + 0.5);
        STORE_AXES("Control/GcodeCmdResAnl.c:2136", 0, axisOffset);
    }
    return 0;
}

static int ReadHomeOffset(char *data, __attribute__((unused)) int len, UpdataPara *para)
{
    char line[100] = {0};
    char *text = strstr(data, "M206");
    if (text != NULL) {
        READ_SETTING("Control/GcodeCmdResAnl.c:2162", "home Offset = %s", "[-|+]?[0-9]{1,3}.[0-9]{2}", 5,
                     atof(number) * 100.0 + 0.5);
        STORE_AXES("Control/GcodeCmdResAnl.c:2180", 0, homingOrigin);
    }
    return 0;
}

static int ReadStepValue(char *data, __attribute__((unused)) int len, UpdataPara *para)
{
    char line[100] = {0};
    char *text = strstr(data, "M92");
    if (text != NULL) {
        READ_SETTING("Control/GcodeCmdResAnl.c:2206", "Step Value = %s", "[0-9]{1,4}.[0-9]{2}", 5,
                     atof(number) * 100.0 + 0.5);
        STORE_AXES("Control/GcodeCmdResAnl.c:2223", 0, stepValue);
    }
    return 0;
}

static int ReadMaxAcceleration(char *data, __attribute__((unused)) int len, UpdataPara *para)
{
    char line[100] = {0};
    char *text = strstr(data, "M201");
    if (text != NULL) {
        READ_SETTING("Control/GcodeCmdResAnl.c:2250", "Maximum Acceleration = %s", "[0-9]{1,4}.[0-9]{2}", 5,
                     atof(number));
        STORE_AXES("Control/GcodeCmdResAnl.c:2267", 0, axisMaxAccel);
    }
    return 0;
}

static int ReadMaxSpeed(char *data, __attribute__((unused)) int len, UpdataPara *para)
{
    char line[100] = {0};
    char *text = strstr(data, "M203");
    if (text != NULL) {
        READ_SETTING("Control/GcodeCmdResAnl.c:2295", "Maximum Speed = %s", "[0-9]{1,4}.[0-9]{2}", 5, atof(number));
        STORE_AXES("Control/GcodeCmdResAnl.c:2312", 0, axisMaxSpeed);
    }
    return 0;
}

static int ReadMaxJerk(char *data, __attribute__((unused)) int len, UpdataPara *para)
{
    char line[100] = {0};
    char *text = strstr(data, "M205");
    if (text != NULL) {
        READ_SETTING("Control/GcodeCmdResAnl.c:2340", "Maximum jerk = %s", "[0-9]{1,3}.[0-9]{2}", 10,
                     atof(number) * 100.0 + 0.5);
        STORE_AXES("Control/GcodeCmdResAnl.c:2357", 3, axisMaxJerk);
    }
    return 0;
}

static int ReadPowerLossSwitch(char *data, __attribute__((unused)) int len, UpdataPara *para)
{
    char number[10] = {0};
    char *text = strstr(data, "M413 S");
    if (text != NULL) {
        text += strlen("M413 S");
        char *end = strchr(text, '\n');
        memcpy(number, text, end - text);
        int state = atoi(number);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2387", "GetPowerLossState = %d", state);
        para->powerLossSwitch = state;
    }
    return 0;
}

static int ReadMaterialDetectSwitch(char *data, __attribute__((unused)) int len, UpdataPara *para)
{
    char number[10] = {0};
    char *end;
    char *text = strstr(data, "M412 S");
    if (text != NULL) {
        text += strlen("M412 S");
        end = strchr(text, ';');
        if (end == NULL)
            end = strchr(text, '\n');
        memcpy(number, text, end - text);
        int state = atoi(number);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2412", "GetMaterialDetectState = %d", state);
        para->filamentSensorEnabled = state;
    }
    return 0;
}

static int ReadLevelPoints(char *data, __attribute__((unused)) int len, UpdataPara *para)
{
    char lines[2048] = {0};
    char *line = strstr(data, "G29");
    while (line != NULL) {
        char *next = strchr(line, '\n') + 1;
        memcpy(&lines[strlen(lines)], line, next - line);
        line = strstr(next, "G29");
    }
    logcImpl(1, "Control/GcodeCmdResAnl.c:2436", "auto leveling value str = \n%s", lines);
    UpdataPara current = ShareStateGetUpdataPara();
    int size = current.levelPointsX * current.levelPointsY;
    LevelPoints points = {0};
    char *rest = NULL;
    char *item = strtok_r(lines, "\n", &rest);
    while (item != NULL) {
        char *text = strchr(item, 'Z') + 1;
        int value = atof(text) * 10000.0 + 0.5;
        points.value[points.count] = value;
        points.count++;
        if (points.count >= size)
            break;
        item = strtok_r(NULL, "\n", &rest);
    }
    logcImpl(1, "Control/GcodeCmdResAnl.c:2456", "auto level point size = %d", points.count);
    para->levelPoints = points;
    return 0;
}

SERIAL_ANSWER(SerialAdvanceSet)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:2473", "Advance Set result = %d", result);
    if (result != 0 && strstr(data, "Unknown command") == NULL) {
        UpdataPara para = ShareStateGetUpdataPara();
        ReadHotendPid(data, len, &para);
        ReadBedPid(data, len, &para);
        ReadAxisRecoup(data, len, &para);
        ReadHomeOffset(data, len, &para);
        ReadStepValue(data, len, &para);
        ReadMaxAcceleration(data, len, &para);
        ReadMaxSpeed(data, len, &para);
        ReadMaxJerk(data, len, &para);
        ReadPowerLossSwitch(data, len, &para);
        ReadMaterialDetectSwitch(data, len, &para);
        ReadLevelPoints(data, len, &para);
        ShareStateSetUpdataPara(para);
    }
    return 0;
}

SERIAL_ANSWER(SerialGetPrintSpeed)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:2505", "get Print Speed result = %d", result);
    if (result != 0 && strstr(data, "Unknown command") == NULL) {
        char *text = strstr(data, "FR:");
        if (text != NULL) {
            text += strlen("FR:");
            char *end = strchr(text, '%');
            char number[10] = {0};
            memcpy(number, text, end - text);
            int speed = atoi(number);
            logcImpl(1, "Control/GcodeCmdResAnl.c:2517", "current print speed = %d%%", speed);
            ShareStateSetPrintSpeed(speed);
        }
    }
    return 0;
}

static int SerialPrintProgress(char *data, __attribute__((unused)) int len, int result)
{
    if (result == 0) {
        logcImpl(2, "Control/GcodeCmdResAnl.c:2538", "The serial port connection is abnormal!\n");
        return -1;
    }
    if (strstr(data, "Unknown command") != NULL)
        return -1;
    char line[100] = {0};
    char *text = strstr(data, "Print time:");
    if (text != NULL) {
        char *end = strchr(text, '\n');
        memcpy(line, text, end - text);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2551", "Response Print Progress = %s", line);
        const char *pattern = "[0-9]{1,2}";
        SystemCmdMatch match[5] = {0};
        int count = SystemCmdRegexMatch(line, pattern, match, 5);
        int values[5] = {0};
        READ_NUMBERS(line, atof(number));
        int seconds = 0;
        switch (count) {
        case 1:
            seconds = values[0];
            break;
        case 2:
            seconds = values[0] * 60 + values[1];
            break;
        case 3:
            seconds = values[0] * 3600 + values[1] * 60 + values[2];
            break;
        }
        logcImpl(1, "Control/GcodeCmdResAnl.c:2576", "Print Progress; time = %d", seconds);
        text = strstr(end, "Print percentDone:");
        if (text != NULL) {
            text += strlen("Print percentDone:");
            end = strchr(text, '\n');
            memset(line, 0, sizeof(line));
            memcpy(line, text, end - text);
            logcImpl(1, "Control/GcodeCmdResAnl.c:2586", "Response Print percentDone = %s", line);
            int percent = atoi(line);
            if (percent >= 100)
                percent = 100;
            logcImpl(1, "Control/GcodeCmdResAnl.c:2590", "Print percentDone = %d%%", percent);
            ShareStateSetPrintProgress(percent * 100 + 0.5);
        }
        ShareStateSetPrintTime(seconds);
    } else {
        logcImpl(2, "Control/GcodeCmdResAnl.c:2597", "Response not (Print time:)");
    }
    return 0;
}

SERIAL_ANSWER(SerialAutoPrintSendGcode)
{
    if (serialReplyHandled) {
        serialReplyHandled = false;
        logcImpl(1, "Control/GcodeCmdResAnl.c:2617", "The current response has been processed");
        return 0;
    }
    if (result != 0)
        AppModeAutoPrintSendNext();
    else
        logcImpl(2, "Control/GcodeCmdResAnl.c:2622", "Auto Print Send Gcode fail !!!\n\n\n");
    return 0;
}

int GcodeCmdResAnlSerialReplySwitch(SerialRequest request, char *data, int len, int result)
{
    switch (request.cmd) {
    case 1:
        SerialHandshake(request, data, len, result);
        break;
    case 100:
        GcodeCmdResAnlSerialTemps(data, len, result);
        break;
    case 101:
        SerialGetGcodeFile(request, data, len, result);
        break;
    case 102:
        SerialGetGcodeFileImage(request, data, len, result);
        break;
    case 103:
        SerialGetGcodeFilePhoto(request, data, len, result);
        break;
    case 104:
        SerialGetPosition(request, data, len, result);
        break;
    case 105:
        SerialAdvanceSet(request, data, len, result);
        break;
    case 106:
        SerialGetPrintSpeed(request, data, len, result);
        break;
    case 107:
        SerialPrintProgress(data, len, result);
        break;
    case 1001:
        SerialSelectFile(request, data, len, result);
        break;
    case 1002:
        SerialStartPrint(request, data, len, result);
        break;
    case 1003:
        SerialPausePrint(request, data, len, result);
        break;
    case 1004:
        SerialResumePrint(request, data, len, result);
        break;
    case 1005:
        SerialStopPrint(request, data, len, result);
        break;
    case 1009:
        SerialParkHead(request, data, len, result);
        break;
    case 1010:
        SerialBreakContinue(request, data, len, result);
        break;
    case 1011:
        SerialStopTempHeating(request, data, len, result);
        break;
    case 1012:
        SerialReturnHome(request, data, len, result);
        break;
    case 1015:
        SerialControlXyzMove(request, data, len, result);
        break;
    case 1017:
        SerialSetAxisRecoup(request, data, len, result);
        break;
    case 1019:
        SerialSetHomeOffset(request, data, len, result);
        break;
    case 1020:
        SerialMotorLock(request, data, len, result);
        break;
    case 1021:
        SerialMotorUnlock(request, data, len, result);
        break;
    case 1022:
        SerialSetNozzleTemp(request, data, len, result);
        break;
    case 1023:
        SerialSetBedTemp(request, data, len, result);
        break;
    case 1024:
        SerialOpenFan(request, data, len, result);
        break;
    case 1025:
        SerialStopFan(request, data, len, result);
        break;
    case 1013:
        SerialAbsolutePositioning(request, data, len, result);
        break;
    case 1014:
        SerialRelativePositioning(request, data, len, result);
        break;
    case 1028:
        SerialAutoLevel(request, data, len, result);
        break;
    case 1029:
        SerialSetHotendPid(request, data, len, result);
        break;
    case 1030:
        SerialSetBedPid(request, data, len, result);
        break;
    case 1031:
        SerialResetDevice(request, data, len, result);
        break;
    case 1032:
        SerialResetDeviceSave(request, data, len, result);
        break;
    case 1033:
        SerialSetStepValue(request, data, len, result);
        break;
    case 1034:
        SerialSetMaxAcceleration(request, data, len, result);
        break;
    case 1035:
        SerialSetMaxSpeed(request, data, len, result);
        break;
    case 1036:
        SerialSetMaxJerk(request, data, len, result);
        break;
    case 1041:
        SerialSetMaterialDetect(request, data, len, result);
        break;
    case 1042:
        SerialSetPowerLossSwitch(request, data, len, result);
        break;
    case 1043:
        SerialSetPrintSpeed(request, data, len, result);
        break;
    case 1045:
        SerialSetCrTouch(request, data, len, result);
        break;
    case 1046:
        SerialHotendAutoPid(request, data, len, result);
        break;
    case 1047:
        SerialBedAutoPid(request, data, len, result);
        break;
    case 1048:
        SerialSaveConfig(request, data, len, result);
        break;
    case 1049:
        SerialInsertFilament(request, data, len, result);
        break;
    case 1055:
        SerialCxswGetPrintStatus(request, data, len, result);
        break;
    case 1056:
        SerialCxswGetDeviceInfo(request, data, len, result);
        break;
    case 1057:
        SerialCxswSetOffsetAndTime(request, data, len, result);
        break;
    case 1058:
        SerialCxswSetPrintFileInfo(request, data, len, result);
        break;
    case 1059:
        SerialCxswGetPowerLoss(request, data, len, result);
        break;
    case 1060:
        SerialCxswStopPrint(request, data, len, result);
        break;
    case 1061:
        SerialCxswPauseResume(request, data, len, result);
        break;
    case 1062:
        SerialCxswStartAutoRecoup(request, data, len, result);
        break;
    case 1063:
        SerialCxswGetLevelPoints(request, data, len, result);
        break;
    case 1064:
        SerialCxswSetLevelPoints(request, data, len, result);
        break;
    case 1065:
        SerialCxswSetActivelyAcquire(request, data, len, result);
        break;
    case 2000:
        SerialAutoPrintSendGcode(request, data, len, result);
        break;
    default:
        logcImpl(2, "Control/GcodeCmdResAnl.c:2705", "Command is not defined; cmd = [%d]!\n", request.cmd);
        break;
    }
    return 0;
}

/* The answer to a line of an old serial print: the next line goes out at once. */
int GcodeCmdResAnlSerialPrintLine(unsigned int cmd, char *data, __attribute__((unused)) int len)
{
    if (cmd != 2000)
        return 0;
    if (strstr(data, "ok") != NULL) {
        AppModeAutoPrintSendNext();
        serialReplyHandled = true;
        return 0;
    }
    return -1;
}

/* "$<line number>\n": the printer asks for this line. */
int GcodeCmdResAnlSerialLineRequest(char *data, __attribute__((unused)) int len, int *lineNumber)
{
    char *text = strchr(data, '$');
    if (text != NULL) {
        text++;
        char *end = strchr(text, '\n');
        if (end != NULL) {
            int size = end - text;
            char number[10] = {0};
            memcpy(number, text, size);
            unsigned int line = atoi(number);
            AppModeAutoPrintSendLine(line);
            *lineNumber = line;
            return 0;
        }
    }
    return -1;
}

int GcodeCmdResAnlSerialLineRepeat(char *data, __attribute__((unused)) int len, unsigned int lineNumber)
{
    char *text = strchr(data, '$');
    if (text != NULL) {
        text++;
        int line = atoi(text);
        if (lineNumber < (unsigned int)line || (lineNumber != (unsigned int)line && line == 1))
            AppModeAutoPrintSendLine(line);
        return 0;
    }
    return -1;
}

int GcodeCmdResAnlSerialPrintDone(char *data, int len)
{
    if (strstr(data, "Done printing file") != NULL) {
        GcodeCmdRes res = GCODE_CMD_RES__INIT;
        res.result = 1;
        SerialPrintProgress(data, len, 1);
        ShareStateSetPrintProgress(10000);
        PACK_ANSWER(5008);
        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
        return 0;
    }
    return -1;
}

int GcodeCmdResAnlSerialAutoReport(char *data, __attribute__((unused)) int len)
{
    char *status = strstr(data, "Printer status:");
    if (status != NULL) {
        logcImpl(1, "Control/GcodeCmdResAnl.c:2817", "Detect Auto Report Status = %s", status);
        status += strlen("Printer status:");
        char *fText = NULL;
        char *tText = NULL;
        char *cText = NULL;
        char *frText = NULL;
        char *trText = NULL;
        char *crText = NULL;
        char *wText = NULL;
        char *fan0Text = NULL;
        char *motorText = NULL;
        char *rest = NULL;
        char *item = strtok_r(status, ";", &rest);
        while (item != NULL) {
            if (strstr(item, "F:") != NULL)
                fText = strstr(item, "F:") + strlen("F:");
            if (strstr(item, "T:") != NULL)
                tText = strstr(item, "T:") + strlen("T:");
            if (strstr(item, "C:") != NULL)
                cText = strstr(item, "C:") + strlen("C:");
            if (strstr(item, "FR:") != NULL)
                frText = strstr(item, "FR:") + strlen("FR:");
            if (strstr(item, "TR:") != NULL)
                trText = strstr(item, "TR:") + strlen("TR:");
            if (strstr(item, "CR:") != NULL)
                crText = strstr(item, "CR:") + strlen("CR:");
            if (strstr(item, "W:") != NULL)
                wText = strstr(item, "W:") + strlen("W:");
            if (strstr(item, "FAN0:") != NULL)
                fan0Text = strstr(item, "FAN0:") + strlen("FAN0:");
            if (strstr(item, "MOTOR:") != NULL)
                motorText = strstr(item, "MOTOR:") + strlen("MOTOR:");
            item = strtok_r(NULL, ";", &rest);
        }
        int f = 0;
        int t = 0;
        int c = 0;
        int fr = 0;
        int tr = 0;
        int cr = 0;
        int w = 0;
        int fan0 = 0;
        int motor = 0;
        if (fText != NULL)
            f = atoi(fText);
        if (tText != NULL)
            t = atoi(tText);
        if (cText != NULL)
            c = atoi(cText);
        if (frText != NULL)
            fr = atoi(frText);
        if (trText != NULL)
            tr = atoi(trText);
        if (crText != NULL)
            cr = atoi(crText);
        if (wText != NULL)
            w = atoi(wText);
        if (fan0Text != NULL)
            fan0 = atoi(fan0Text);
        if (motorText != NULL)
            motor = atoi(motorText);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2855", "==============================");
        logcImpl(1, "Control/GcodeCmdResAnl.c:2856", "F  = %d", f);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2857", "T  = %d", t);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2858", "C  = %d", c);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2859", "FR = %d", fr);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2860", "TR = %d", tr);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2861", "CR = %d", cr);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2862", "W  = %d", w);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2863", "FAN0  = %d", fan0);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2864", "MOTOR  = %d", motor);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2865", "==============================");
        AppPrintSetFault(w, "", NULL, 0);
        ShareStateSetFanState(fan0, 0);
        ShareStateSetMotorReady(motor);
        return 0;
    }
    return -1;
}

int GcodeCmdResAnlSerialAutoLevelProgress(unsigned int cmd, char *data, __attribute__((unused)) int len)
{
    if (cmd != 1028)
        return -1;
    logcImpl(1, "Control/GcodeCmdResAnl.c:2886", "Device Auto Level Progress");
    char *text = strstr(data, "Probing mesh point ");
    if (text != NULL) {
        text += strlen("Probing mesh point ");
        char *end = strchr(text, '/');
        char point[10] = {0};
        memcpy(point, text, end - text);
        text = end + 1;
        end = strchr(text, '.');
        char total[10] = {0};
        memcpy(total, text, end - text);
        int progress = (atof(point) - 1) / atoi(total) * 100 + 0.5;
        ShareStateSetAutoLevelProgress(progress);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2902", "auto level current progress = %d%%",
                 ShareStateGetDeviceState().autoLevelProgress);
        return 0;
    }
    return -1;
}

int GcodeCmdResAnlSerialAutoPidProgress(unsigned int cmd, char *data, __attribute__((unused)) int len)
{
    static int steps;
    if (cmd != 1046 && cmd != 1047)
        return -1;
    logcImpl(1, "Control/GcodeCmdResAnl.c:2921", "Device Auto Pid Progress");
    bool isProgress = false;
    if (strstr(data, "PID Autotune start") != NULL) {
        steps = 0;
        isProgress = true;
    } else if (strstr(data, "bias:") != NULL) {
        steps++;
        isProgress = true;
    } else if (strstr(data, "PID Autotune finished!") != NULL) {
        steps = pidTime;
        ClearPidResult();
        isProgress = true;
    } else if (strstr(data, "#define DEFAULT_Kp ") != NULL) {
        char *text = strstr(data, "#define DEFAULT_Kp ") + strlen("#define DEFAULT_Kp ");
        curAutoPidResult.p = atof(text) * 100 + 0.5;
        logcImpl(1, "Control/GcodeCmdResAnl.c:2945", "curAutoPidResult.p = %d", curAutoPidResult.p);
    } else if (strstr(data, "#define DEFAULT_Ki ") != NULL) {
        char *text = strstr(data, "#define DEFAULT_Ki ") + strlen("#define DEFAULT_Ki ");
        curAutoPidResult.i = atof(text) * 100 + 0.5;
        logcImpl(1, "Control/GcodeCmdResAnl.c:2951", "curAutoPidResult.i = %d", curAutoPidResult.i);
    } else if (strstr(data, "#define DEFAULT_Kd ") != NULL) {
        char *text = strstr(data, "#define DEFAULT_Kd ") + strlen("#define DEFAULT_Kd ");
        curAutoPidResult.d = atof(text) * 100 + 0.5;
        logcImpl(1, "Control/GcodeCmdResAnl.c:2957", "curAutoPidResult.d = %d", curAutoPidResult.d);
    } else if (strstr(data, "#define DEFAULT_bedKp ") != NULL) {
        char *text = strstr(data, "#define DEFAULT_bedKp ") + strlen("#define DEFAULT_bedKp ");
        curAutoPidResult.p = atof(text) * 100 + 0.5;
        logcImpl(1, "Control/GcodeCmdResAnl.c:2963", "curAutoPidResult.p = %d", curAutoPidResult.p);
    } else if (strstr(data, "#define DEFAULT_bedKi ") != NULL) {
        char *text = strstr(data, "#define DEFAULT_bedKi ") + strlen("#define DEFAULT_bedKi ");
        curAutoPidResult.i = atof(text) * 100 + 0.5;
        logcImpl(1, "Control/GcodeCmdResAnl.c:2969", "curAutoPidResult.i = %d", curAutoPidResult.i);
    } else if (strstr(data, "#define DEFAULT_bedKd ") != NULL) {
        char *text = strstr(data, "#define DEFAULT_bedKd ") + strlen("#define DEFAULT_bedKd ");
        curAutoPidResult.d = atof(text) * 100 + 0.5;
        logcImpl(1, "Control/GcodeCmdResAnl.c:2975", "curAutoPidResult.d = %d", curAutoPidResult.d);
    }
    if (isProgress) {
        int progress = (double)steps / pidTime * 100 + 0.5;
        ShareStateSetAutoPidProgress(progress);
        logcImpl(1, "Control/GcodeCmdResAnl.c:2983", "auto pid current progress = %d%%",
                 ShareStateGetDeviceState().autoPidProgress);
        return 0;
    }
    return -1;
}

int GcodeCmdResAnlSerialWaitResume(char *data, __attribute__((unused)) int len)
{
    if (strstr(data, "Send M108 to resume") != NULL) {
        logcImpl(2, "Control/GcodeCmdResAnl.c:2999", "Send M108 to resume\n\n");
        if (ShareStateGetDeviceState().pauseStatus == 3) {
            ShareStateSetPauseStatus(4);
            char line[10] = {0};
            snprintf(line, sizeof(line), "%s\n", "M108");
            PrintControlSendGcode(line, strlen(line));
            ProtobufCBinaryData gcode = {0};
            gcode.data = (uint8_t *)"M108";
            gcode.len = strlen("M108");
            PrintControlQueueGcodeSecond(1010, 0, &gcode, MSG_ORIGIN_CONTROLLER);
        } else {
            ShareStateSetPauseStatus(1);
        }
        return 0;
    }
    return -1;
}

int GcodeCmdResAnlSerialWaitFilament(char *data, __attribute__((unused)) int len)
{
    if (strstr(data, "Insert filament and send M108") != NULL) {
        logcImpl(2, "Control/GcodeCmdResAnl.c:3028", "Insert filament and send M108\n\n");
        MaterialDetectSetStatus(1, 0);
        return 0;
    }
    return -1;
}

int GcodeCmdResAnlSerialWaitHeat(char *data, __attribute__((unused)) int len)
{
    if (strstr(data, "Send M108 to heat nozzle") != NULL) {
        logcImpl(2, "Control/GcodeCmdResAnl.c:3045", "Send M108 to heat nozzle\n\n");
        if (ShareStateGetDeviceState().pauseStatus == 1)
            ShareStateSetPauseStatus(2);
        if (ShareStateGetDeviceState().materialDetector[0] == 1)
            MaterialDetectSetStatus(2, 0);
        return 0;
    }
    return -1;
}

int GcodeCmdResAnlSerialBoardStart(char *data, __attribute__((unused)) int len)
{
    if (strstr(data, "start") != NULL) {
        logcImpl(3, "Control/GcodeCmdResAnl.c:3065", "Lower computer starts\n\n");
        PrintControlClearSerialPending();
        PrintControlClearSendList();
        ClearResumeState();
        return 0;
    }
    return -1;
}

int GcodeCmdResAnlSerialBoardHalt(char *data, __attribute__((unused)) int len)
{
    if (strstr(data, "Printer halted") != NULL) {
        logcImpl(3, "Control/GcodeCmdResAnl.c:3084", "Lower computer Printer halted\n\n");
        PrintControlClearSerialPending();
        PrintControlClearSendList();
        ClearResumeState();
        return 0;
    }
    return -1;
}

/* A line klippy prints or answers with: "!! {json}" stops the machine, "## !" and "## " pause or warn, "// " informs. The JSON's "code" picks the fault the
 * screen shows (docs/errors.md). 0: it was one; 2: the caller sends the command again; -1: no JSON. */
int GcodeCmdResAnlClassifyFault(char *msg, bool resend, unsigned char resendsLeft)
{
    int kind = 0;
    if (strncmp(msg, "!!", 2) == 0) {
        kind = 1001;
    } else if (strncmp(msg, "##", 2) == 0) {
        char *text = msg + 2;
        while (isspace(*text))
            text++;
        if (*text == '!')
            kind = 1002;
        else
            kind = 1003;
    } else if (strncmp(msg, "//", 2) == 0) {
        kind = 1004;
    }
    char *json = strchr(msg, '{');
    if (json == NULL) {
        logcImpl(2, "Control/GcodeCmdResAnl.c:3127", "get json fail, str = %s\n", msg);
        return -1;
    }
    struct json_object *fields = json_tokener_parse(json);
    if (fields != NULL && json_object_is_type(fields, json_type_object)) {
        bool hasCode = false;
        DeviceStateFault fault = {0};
        fault.code = 0;
        struct json_object *codeItem = json_object_object_get(fields, "code");
        if (codeItem != NULL && json_object_is_type(codeItem, json_type_string)) {
            const char *code = json_object_get_string(codeItem);
            const char *pattern = "[0-9]{1,4}";
            SystemCmdMatch match[5] = {0};
            int count = SystemCmdRegexMatch(code, pattern, match, 5);
            int values[5] = {0};
            for (int i = 0; i < count; i++) {
                int length = match[i].end - match[i].start;
                char number[length + 1];
                bzero(number, sizeof(number));
                memcpy(number, &code[match[i].start], length);
                values[i] = atoi(number);
            }
            fault.code = values[0] + 2000;
            logcImpl(1, "Control/GcodeCmdResAnl.c:3160", "klipper fault code = %s, key = %d", code, fault.code);
            hasCode = true;
        }
        struct json_object *msgItem = json_object_object_get(fields, "msg");
        if (msgItem != NULL && json_object_is_type(msgItem, json_type_string)) {
            strcat(fault.msg, json_object_get_string(msgItem));
            logcImpl(1, "Control/GcodeCmdResAnl.c:3167", "klipper fault code msg = %s", fault.msg);
        }
        struct json_object *values = json_object_object_get(fields, "values");
        if (values != NULL && json_object_is_type(values, json_type_array)) {
            strcat(fault.value, json_object_to_json_string(values));
            logcImpl(1, "Control/GcodeCmdResAnl.c:3173", "klipper fault code value = %s", fault.value);
        }
        if (hasCode) {
            if ((fault.code == 2021 || fault.code == 2022) && !resend) {
                if (kind != 1001 && resendsLeft == 1) {
                    fault.code += 10000;
                    DataTrackingUpdataKey703(fault, 0);
                } else {
                    logcImpl(1, "Control/GcodeCmdResAnl.c:3183",
                             "Ignore klipper fault code = %d, isFaultCodeUpdate = %d, error = %d, resend = %d",
                             fault.code, resend, kind, resendsLeft);
                }
                return 2;
            }
            if (fault.code != 2061) {
                AppPrintSetFault(fault.code, fault.msg, fault.value, kind);
                if (ControllerLoadingInProgress() != 0)
                    DataTrackingCfsMarkFeedFailed();
                int key = fault.code - 2000;
                if (key >= 834 && key <= 865)
                    DataTrackingPrintLifecycleBoxFault(key, fault.value, fault.msg);
            } else {
                logcImpl(1, "Control/GcodeCmdResAnl.c:3198", "Ignore klipper fault code push, code = %d", fault.code);
            }
            if (fault.code >= 2781 && fault.code <= 2830)
                DataTrackingMotorError(fault.code, fault.msg, fault.value, "motor_err_detail_data");
            else if (fault.code == 2021 || fault.code == 2022 || fault.code == 2023)
                DataTrackingMotorError(fault.code, fault.msg, fault.value, "motor_cut_detail_data");
        }
        json_object_put(fields);
        return 0;
    }
    logcImpl(2, "Control/GcodeCmdResAnl.c:3211", "get json fail, str = %s", msg);
    if (fields != NULL)
        json_object_put(fields);
    return -1;
}

int GcodeCmdResAnlAnswerResonance(int result)
{
    ANSWER_ALL(result, 6093);
    return 0;
}

int GcodeCmdResAnlAnswerBeltTension(int result)
{
    ANSWER_ALL(result, 6123);
    return 0;
}

int GcodeCmdResAnlAnswerCutter(int result)
{
    ANSWER_ALL(result, 6125);
    return 0;
}

int GcodeCmdResAnlAnswerZCalibrate(int result)
{
    ANSWER_ALL(result, 6154);
    return 0;
}

int GcodeCmdResAnlAnswerBoxRetry(int result)
{
    ANSWER_ALL(result, 6127);
    return 0;
}

int GcodeCmdResAnlAnswerAutoLevel(int result)
{
    ANSWER_ALL(result, 6027);
    return 0;
}

static int AnswerQuietMode(void)
{
    ANSWER_ALL(1, 6095);
    return 0;
}

void GcodeCmdResAnlEndDevState(void)
{
    if (AppPrintGetDevState() != 0 && AppPrintGetDevState() != 4) {
        if (AppPrintGetDevState() == 3 || AppPrintGetDevState() == 5)
            AppPrintSetDevState(0);
        else
            AppPrintSetDevState(4);
    }
}

/* A line of klippy's console: to the screen as it is, then to whoever waits for it. */
int GcodeCmdResAnlProcessGcodeResponse(struct json_object *params)
{
    struct json_object *response = json_object_object_get(params, "response");
    if (response != NULL && json_object_is_type(response, json_type_string)) {
        const char *text = json_object_get_string(response);
        logcImpl(1, "Control/GcodeCmdResAnl.c:3393", "response = %s", text);
        if (strlen(text) < MSG_FRAME_DATA) {
            GcodeCmdRes res = GCODE_CMD_RES__INIT;
            res.result = 1;
            res.has_resstr = 1;
            res.resstr.data = (uint8_t *)text;
            res.resstr.len = strlen(text);
            PACK_ANSWER(6087);
            MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
        }
        if (strstr(text, "// Klipper state:") != NULL) {
            if (strstr(text, "Klipper state: Disconnect") != NULL) {
                ShareStateSetKlipperStatus(0);
                AppPrintSetFault(3000, (char *)text, NULL, 0);
                GcodeCmdResAnlEndDevState();
                AppPrintSetDevMode(0);
                ShareStateSetDeviceStatus(0);
                DataTrackingPrintControlKlipperLost();
                SocketKlipperDisconnect();
                GcodeCmdResAnlSetPowerLossCheck(true);
            } else if (strstr(text, "Klipper state: Shutdown") != NULL) {
                GcodeCmdResAnlSetPowerLossCheck(true);
            }
        }
        if (GcodeCmdResAnlClassifyFault((char *)text, false, 1) == 0)
            return 0;
        if (strstr(text, "PID parameters: ") != NULL) {
            const char *pattern = "[-|+]?[0-9]{1,4}.[0-9]{3}";
            SystemCmdMatch match[5] = {0};
            int count = SystemCmdRegexMatch(text, pattern, match, 5);
            int values[5] = {0};
            for (int i = 0; i < count; i++) {
                int length = match[i].end - match[i].start;
                char number[length + 1];
                memset(number, 0, length + 1);
                memcpy(number, &text[match[i].start], length);
                number[length] = '\0';
                values[i] = atof(number) * 1000 + 0.5;
            }
            logcImpl(1, "Control/GcodeCmdResAnl.c:3454", "temp auto pid; p = %d, i = %d, d = %d", values[0], values[1],
                     values[2]);
            curAutoPidResult.p = values[0];
            curAutoPidResult.i = values[1];
            curAutoPidResult.d = values[2];
            return 0;
        }
        if (strstr(text, "// probe at ") != NULL) {
            const char *pattern = "[-|+]?[0-9]{1,3}.[0-9]{1,6}";
            SystemCmdMatch match[5] = {0};
            int count = SystemCmdRegexMatch(text, pattern, match, 5);
            int values[5] = {0};
            for (int i = 0; i < count; i++) {
                int length = match[i].end - match[i].start;
                char number[length + 1];
                memset(number, 0, length + 1);
                memcpy(number, &text[match[i].start], length);
                number[length] = '\0';
                values[i] = atof(number) * 10000 + 0.5;
            }
            levelPointCount++;
            logcImpl(1, "Control/GcodeCmdResAnl.c:3481", "auto level; num = %d; x = %d, y = %d, z = %d",
                     levelPointCount, values[0], values[1], values[2]);
            ReportAutoLevelRes res = REPORT_AUTO_LEVEL_RES__INIT;
            res.has_num = 1;
            res.num = levelPointCount;
            res.has_pointx = 1;
            res.pointx = values[0];
            res.has_pointy = 1;
            res.pointy = values[1];
            res.has_value = 1;
            res.value = values[2];
            unsigned char packed[MSG_FRAME_DATA] = {0};
            size_t packedLen = report_auto_level_res__pack(&res, packed);
            MsgFrame frame;
            MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 5014, packed, packedLen);
            size_t size = packedLen + 16;
            MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
            MSG_SEND(MSG_ORIGIN_WEB, frame, size);
            MSG_SEND(MSG_ORIGIN_APP, frame, size);
            return 0;
        }
        if (strstr(text, "// \"command_type\": \"ai_engine\"") != NULL) {
            char *copy = strdup(text);
            struct json_object *fields = NULL;
            struct json_object *descriptionItem;
            struct json_object *stderrItem;
            struct json_object *stdoutItem;
            if (copy != NULL) {
                DropCommentMarks(copy);
                logcImpl(1, "Control/GcodeCmdResAnl.c:3512", "response_json = %s\n", copy);
                fields = json_tokener_parse(copy);
                if (fields == NULL) {
                    logcImpl(3, "Control/GcodeCmdResAnl.c:3517", "GCODE_RES_AI_ENGINE Error parsing JSON!!!");
                    free(copy);
                    return -1;
                }
                free(copy);
            } else {
                logcImpl(3, "Control/GcodeCmdResAnl.c:3526", "Error duplicating response string with strdup");
                return -1;
            }
            json_object_object_get_ex(fields, "command_description", &descriptionItem);
            json_object_object_get_ex(fields, "stderr", &stderrItem);
            json_object_object_get_ex(fields, "stdout", &stdoutItem);
            if (descriptionItem != NULL && stderrItem != NULL && stdoutItem != NULL) {
                AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
                const char *description = json_object_get_string(descriptionItem);
                const char *stderrText = json_object_get_string(stderrItem);
                if (strcmp(description, "waste") == 0 && strlen(stderrText) == 0) {
                    const char *stdoutText = json_object_get_string(stdoutItem);
                    logcImpl(1, "Control/GcodeCmdResAnl.c:3545", "waste_stdout_str=%s\n", stdoutText);
                    AiWasteResult results[20];
                    int count = ProcessWasteAiDetectResult(stdoutText, results, 20);
                    if (count < 0) {
                        logcImpl(2, "Control/GcodeCmdResAnl.c:3551", "camera ai waste detect fail\n");
                    } else {
                        logcImpl(1, "Control/GcodeCmdResAnl.c:3556", "camera ai waste detect aiResultSize[%d]", count);
                        for (int i = 0; i < count; i++) {
                            logcImpl(
                                1, "Control/GcodeCmdResAnl.c:3563",
                                "ai waste result[%d]=>num = %d, label = %d, prob = %f, obj_rect_x = %f, obj_rect_y = "
                                "%f, obj_rect_w = %f, obj_rect_h = %f",
                                i, results[i].num, results[i].label, results[i].prob, results[i].x, results[i].y,
                                results[i].width, results[i].height);
                        }
                        SaveFileGetAiControlPrefer(&prefer);
                        int wasteCount = 0;
                        for (int i = 0; i < count; i++) {
                            if (results[i].label == 0 && results[i].prob * 100 >= 65.0f)
                                wasteCount++;
                        }
                        logcImpl(1, "Control/GcodeCmdResAnl.c:3574", "ai detect waste body size = %d\n", wasteCount);
                    }
                }
            }
            json_object_put(fields);
        }
    }
    return 0;
}

void GcodeCmdResAnlSendPrintFilePath(PrintInfo *info)
{
    char filePath[4096] = {0};

    snprintf(filePath, sizeof(filePath), "%s/%s", FileManagerGetMntSDCARDPath(), info->printFileName.text);
    logcImpl(1, "Control/GcodeCmdResAnl.c:3621", "filePath = %s", filePath);
    MutableTypeData data = MUTABLE_TYPE_DATA__INIT;
    data.has_bytes_v = 1;
    data.bytes_v.data = (uint8_t *)filePath;
    data.bytes_v.len = strlen(filePath);
    unsigned char packed[MSG_FRAME_DATA] = {0};
    unsigned int len = mutable_type_data__pack(&data, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6004, packed, len);
    size_t size = len + 0x10;
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
}

int GcodeCmdResAnlPrintState(PrintInfo *info, struct json_object *status)
{
    char *state = info->printState.text;

    logcImpl(1, "Control/GcodeCmdResAnl.c:3644", "print state = %s", state);
    struct json_object *message = json_object_object_get(status, "message");
    if (message != NULL && json_object_is_type(message, json_type_string)) {
        PrintInfoText *stateMessage = &info->printStateMessage;
        stateMessage->len = json_object_get_string_len(message);
        stateMessage->text = realloc(stateMessage->text, stateMessage->len + 1);
        memset(stateMessage->text, 0, stateMessage->len + 1);
        memcpy(stateMessage->text, json_object_get_string(message), stateMessage->len);
        logcImpl(1, "Control/GcodeCmdResAnl.c:3655", "print state_message = %s", stateMessage->text);
    }
    if (strcmp(state, "complete") == 0) {
        logcImpl(1, "Control/GcodeCmdResAnl.c:3661", "Print Finish\n");
        ShareStateSetKlipperPrint(0);
        AppPrintSetDevMode(0);
        AppPrintSetDevState(3);
        ShareStateSetPrintProgress(10000);
        ShareStateSetRemainTime(0);
        ShareStateSetCurrentLayer(ShareStateGetDeviceState().layerCount);
        DataTrackingPrintLifecycleCompleted();
        GcodeCmdRes res = GCODE_CMD_RES__INIT;
        res.result = 1;
        unsigned char packed[MSG_FRAME_DATA] = {0};
        unsigned int len = gcode_cmd_res__pack(&res, packed);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 5008, packed, len);
        size_t size = len + 0x10;
        MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
        ShareStatePlayAudio(3);
    } else if (strcmp(state, "printing") == 0) {
        int devState = AppPrintGetDevState();
        logcImpl(1, "Control/GcodeCmdResAnl.c:3686", "Print printing\n");
        MaterialDetectPrintStart();
        EmptyPrintDetectStart();
        DataTrackingPrintStart();
        DataTrackingPrintControlResumed();
        DataTrackingPrintLifecyclePrintStarted();
        ShareStateSetKlipperPrint(1);
        if (AppPrintGetDevState() != 1)
            AppPrintSetDevState(1);
        if (devState == 12 && PastaDetectV2GetPaused())
            AppPrintOnResume();
        if (AppPrintGetDevMode() == 0)
            GcodeCmdResAnlSendPrintFilePath(info);
    } else if (strcmp(state, "paused") == 0) {
        logcImpl(1, "Control/GcodeCmdResAnl.c:3703", "Print paused\n");
        ShareStateSetKlipperPrint(2);
        if (AppPrintGetDevState() != 2)
            AppPrintSetDevState(2);
        if (AppPrintGetDevMode() == 0)
            GcodeCmdResAnlSendPrintFilePath(info);
        DataTrackingPrintControlPause(0);
    } else if (strcmp(state, "error") == 0) {
        logcImpl(1, "Control/GcodeCmdResAnl.c:3711", "Print error\n");
        ShareStateSetKlipperPrint(3);
        AppPrintSetDevState(4);
        AppPrintSetDevMode(0);
        DataTrackingPrintControlError(0);
        DataTrackingSendKey714(2, 4, 0);
        MsgFrame frame;
        MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_CONTROLLER, 6024);
        size_t size = 0x10;
        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    } else if (strcmp(state, "cancelled") == 0) {
        logcImpl(1, "Control/GcodeCmdResAnl.c:3723", "Print cancelled\n");
        ShareStateSetKlipperPrint(4);
        AppPrintSetDevState(5);
        AppPrintSetDevMode(0);
        DataTrackingPrintControlCancel();
    } else if (strcmp(state, "standby") == 0) {
        logcImpl(1, "Control/GcodeCmdResAnl.c:3731", "Print standby\n");
        ShareStateSetKlipperPrint(5);
    }
    return 0;
}

int GcodeCmdResAnlKlipperState(PrintInfo *info, struct json_object *status)
{
    char *state;
    struct json_object *message;
    PrintInfoText *stateMessage;
    int fault;

    state = info->state.text;
    logcImpl(1, "Control/GcodeCmdResAnl.c:3747", "klipper state = %s", state);
    message = json_object_object_get(status, "state_message");
    if (message != NULL && json_object_is_type(message, json_type_string)) {
        stateMessage = &info->stateMessage;
        stateMessage->len = json_object_get_string_len(message);
        stateMessage->text = realloc(stateMessage->text, stateMessage->len + 1);
        memset(stateMessage->text, 0, stateMessage->len + 1);
        memcpy(stateMessage->text, json_object_get_string(message), stateMessage->len);
        logcImpl(1, "Control/GcodeCmdResAnl.c:3758", "klipper state_message = %s", stateMessage->text);
    }
    if (strcmp(state, "shutdown") == 0) {
        logcImpl(1, "Control/GcodeCmdResAnl.c:3764", "klipper shutdown\n");
        AppPrintSetHandshakePending(1);
        ShareStateSetKlipperStatus(0);
        GcodeCmdResAnlEndDevState();
        AppPrintSetDevMode(0);
        ShareStateSetDeviceStatus(0);
        DataTrackingPrintControlKlipperLost();
        if (GcodeCmdResAnlClassifyFault(info->stateMessage.text, 0, 1) != 0)
            AppPrintSetFault(3001, info->stateMessage.text, NULL, 0);
    } else if (strcmp(state, "startup") == 0) {
        logcImpl(1, "Control/GcodeCmdResAnl.c:3778", "klipper startup\n");
        AppPrintSetHandshakePending(1);
        ShareStateSetKlipperStatus(1);
        GcodeCmdResAnlEndDevState();
        AppPrintSetDevMode(0);
        ShareStateSetDeviceStatus(0);
        GcodeCmdResAnlClassifyFault(info->stateMessage.text, 0, 1);
    } else if (strcmp(state, "error") == 0) {
        logcImpl(1, "Control/GcodeCmdResAnl.c:3789", "klipper error\n");
        AppPrintSetHandshakePending(1);
        ShareStateSetKlipperStatus(2);
        GcodeCmdResAnlEndDevState();
        AppPrintSetDevMode(0);
        ShareStateSetDeviceStatus(0);
        DataTrackingPrintControlKlipperLost();
        if (GcodeCmdResAnlClassifyFault(info->stateMessage.text, 0, 1) != 0)
            AppPrintSetFault(3002, info->stateMessage.text, NULL, 0);
    } else if (strcmp(state, "ready") == 0) {
        logcImpl(1, "Control/GcodeCmdResAnl.c:3803", "klipper ready\n");
        AppPrintSetHandshakePending(0);
        ShareStateSetKlipperStatus(3);
        fault = ShareStateGetDeviceState().fault.code;
        if (fault > 1999 && fault < 3003)
            AppPrintSetFault(0, "", NULL, 0);
    }
    return 0;
}

int GcodeCmdResAnlUpdatePrintEstimate(PrintInfo info)
{
    int progress;
    int remain;
    int speed;
    int flow;

    if (AppPrintGetDevState() == 1 && ShareStateGetDeviceState().klipperPrint == 1) {
        progress = GcodeCmdResAnlGetPrintProgress(info) * 100.0 * 100.0 + 0.5;
        ShareStateSetPrintProgress(progress);
        remain = GcodeCmdResAnlGetRemainTime(info);
        ShareStateSetRemainTime(remain);
        speed = GcodeCmdResAnlGetPrintSpeed(info) * 100.0 + 0.5;
        ShareStateSetRealTimeSpeed(speed);
        flow = GcodeCmdResAnlGetFlowRate(info) * 100.0 + 0.5;
        ShareStateSetRealTimeFlow(flow);
    }
    return 0;
}

/* A spool's RFID text of 40 characters: vendor at 5, material at 11, colour at 17, length at 24, serial number at 28, reserve at 34. The material must be in
 * the user's database; its data goes to both the JSON and the slot. */
static int ReadRfid(const char *rfid, struct json_object *info, BoxMaterial *material)
{
    bool isFound = false;
    if (strlen(rfid) != 40) {
        logcImpl(2, "Control/GcodeCmdResAnl.c:3852", "rfidStr [%s] is error", rfid);
        return -1;
    }
    char filamentId[7] = {0};
    memset(filamentId, 0, sizeof(filamentId));
    memcpy(filamentId, rfid + 11, 6);
    filamentId[6] = '\0';
    json_object_object_add(info, "filamentId", json_object_new_string_len(filamentId, strlen(filamentId)));
    __builtin_memset(material->filamentId, 0, sizeof(material->filamentId));
    strcat(material->filamentId, filamentId);
    struct json_object *database = json_object_from_file(FileManagerGetMaterialDatabasePath());
    if (database == NULL) {
        logcImpl(2, "Control/GcodeCmdResAnl.c:3868", "read json object fail, no info database\n");
        goto end;
    }
    struct json_object *result = json_object_object_get(database, "result");
    if (result == NULL)
        goto end;
    struct json_object *list = json_object_object_get(result, "list");
    if (list == NULL)
        goto end;
    struct json_object *count = json_object_object_get(result, "count");
    if (count == NULL)
        goto end;
    for (int i = 0; i < json_object_get_int(count); i++) {
        struct json_object *item = json_object_array_get_idx(list, i);
        struct json_object *base = json_object_object_get(item, "base");
        struct json_object *kvParam = json_object_object_get(item, "kvParam");
        struct json_object *id = json_object_object_get(base, "id");
        if (id == NULL || !json_object_is_type(id, json_type_string))
            continue;
        if (strcmp(json_object_get_string(id), &filamentId[1]) == 0) {
            logcImpl(1, "Control/GcodeCmdResAnl.c:3899", "get filamentId %s", filamentId);
            struct json_object *brand = json_object_object_get(base, "brand");
            if (brand != NULL && json_object_is_type(brand, json_type_string)) {
                const char *text = json_object_get_string(brand);
                json_object_object_add(info, "brand", json_object_new_string_len(text, strlen(text)));
                __builtin_memset(material->brand, 0, sizeof(material->brand));
                strcat(material->brand, text);
            }
            struct json_object *name = json_object_object_get(base, "name");
            if (name != NULL && json_object_is_type(name, json_type_string)) {
                const char *text = json_object_get_string(name);
                json_object_object_add(info, "name", json_object_new_string_len(text, strlen(text)));
                __builtin_memset(material->name, 0, sizeof(material->name));
                strcat(material->name, text);
            }
            struct json_object *materialType = json_object_object_get(base, "meterialType");
            if (materialType != NULL && json_object_is_type(materialType, json_type_string)) {
                const char *text = json_object_get_string(materialType);
                json_object_object_add(info, "materialType", json_object_new_string_len(text, strlen(text)));
                __builtin_memset(material->materialType, 0, sizeof(material->materialType));
                strcat(material->materialType, text);
            }
            struct json_object *density = json_object_object_get(base, "density");
            if (density != NULL && json_object_is_type(density, json_type_double))
                json_object_object_add(info, "density", json_object_new_double(json_object_get_double(density)));
            struct json_object *diameter = json_object_object_get(base, "diameter");
            if (diameter != NULL && json_object_is_type(diameter, json_type_string)) {
                const char *text = json_object_get_string(diameter);
                json_object_object_add(info, "diameter", json_object_new_string_len(text, strlen(text)));
            }
            struct json_object *minTemp = json_object_object_get(base, "minTemp");
            if (minTemp != NULL && json_object_is_type(minTemp, json_type_int)) {
                json_object_object_add(info, "minTemp", json_object_new_int(json_object_get_int(minTemp)));
                material->minTemp = json_object_get_int(minTemp);
            }
            struct json_object *maxTemp = json_object_object_get(base, "maxTemp");
            if (maxTemp != NULL && json_object_is_type(maxTemp, json_type_int)) {
                json_object_object_add(info, "maxTemp", json_object_new_int(json_object_get_int(maxTemp)));
                material->maxTemp = json_object_get_int(maxTemp);
            }
            struct json_object *pressure = json_object_object_get(kvParam, "pressure_advance");
            if (pressure != NULL && json_object_is_type(pressure, json_type_string)) {
                const char *text = json_object_get_string(pressure);
                json_object_object_add(info, "pressure", json_object_new_string_len(text, strlen(text)));
                __builtin_memset(material->pressure, 0, sizeof(material->pressure));
                strcat(material->pressure, text);
            }
            struct json_object *speed = json_object_object_get(kvParam, "filament_max_volumetric_speed");
            if (speed != NULL && json_object_is_type(speed, json_type_string)) {
                const char *text = json_object_get_string(speed);
                json_object_object_add(info, "maxVSpeed", json_object_new_string_len(text, strlen(text)));
                __builtin_memset(material->maxVSpeed, 0, sizeof(material->maxVSpeed));
                strcat(material->maxVSpeed, text);
            }
            isFound = true;
            break;
        }
    }
    if (!isFound) {
        logcImpl(2, "Control/GcodeCmdResAnl.c:3977", "filamentId [%s] is not found in the material_database.",
                 filamentId);
        goto end;
    }
    char venderId[5];
    memset(venderId, 0, sizeof(venderId));
    memcpy(venderId, rfid + 5, 4);
    venderId[4] = '\0';
    json_object_object_add(info, "venderId", json_object_new_string_len(venderId, strlen(venderId)));
    char color[8];
    memset(color, 0, sizeof(color));
    memcpy(color, rfid + 17, 7);
    color[7] = '\0';
    __builtin_memset(material->color, 0, sizeof(material->color));
    snprintf(material->color, sizeof(material->color), "#%s", color);
    json_object_object_add(info, "color", json_object_new_string_len(material->color, strlen(material->color)));
    char filamentLen[5];
    memset(filamentLen, 0, sizeof(filamentLen));
    memcpy(filamentLen, rfid + 24, 4);
    filamentLen[4] = '\0';
    json_object_object_add(info, "filamentLen", json_object_new_string_len(filamentLen, strlen(filamentLen)));
    char serialNum[7];
    memset(serialNum, 0, sizeof(serialNum));
    memcpy(serialNum, rfid + 28, 6);
    serialNum[6] = '\0';
    json_object_object_add(info, "serialNum", json_object_new_string_len(serialNum, strlen(serialNum)));
    char reserve[7];
    memset(reserve, 0, sizeof(reserve));
    memcpy(reserve, rfid + 34, 6);
    reserve[6] = '\0';
    json_object_object_add(info, "reserve", json_object_new_string_len(reserve, strlen(reserve)));
    json_object_put(database);
    return 0;
end:
    if (database != NULL)
        json_object_put(database);
    return -1;
}

/* The four slots of one CFS unit: klippy's lists by slot into the unit's "list" and the shared state. */
static void ReadBoxSlots(BoxMaterial *slots, unsigned char box, struct json_object *unit, struct json_object *info)
{
    struct json_object *vender = json_object_object_get(unit, "vender");
    if (vender == NULL || !json_object_is_type(vender, json_type_array))
        return;
    struct json_object *remainLen = json_object_object_get(unit, "remain_len");
    if (remainLen == NULL || !json_object_is_type(remainLen, json_type_array))
        return;
    struct json_object *changeColorNum = json_object_object_get(unit, "change_color_num");
    if (changeColorNum == NULL || !json_object_is_type(changeColorNum, json_type_array))
        changeColorNum = NULL;
    if (lastVender[box - 1] != NULL && strlen(lastVender[box - 1]) != 0) {
        struct json_object *last = json_tokener_parse(lastVender[box - 1]);
        if (last != NULL && json_object_is_type(last, json_type_array)) {
            if (json_object_equal(vender, last) == 0) {
                ShareStateSetColorMatchRefresh(true);
                logcImpl(1, "Control/GcodeCmdResAnl.c:4056", "set reresh color match state.");
            }
            json_object_put(last);
        } else {
            logcImpl(2, "Control/GcodeCmdResAnl.c:4061", "get json fail.");
            if (last != NULL)
                json_object_put(last);
        }
    } else {
        ShareStateSetColorMatchRefresh(true);
    }
    const char *venderText = json_object_to_json_string(vender);
    if (venderText != NULL) {
        if (lastVender[box - 1] != NULL)
            free(lastVender[box - 1]);
        lastVender[box - 1] = strdup(venderText);
    }
    struct json_object *list = json_object_new_array();
    for (int i = 0; (size_t)i < json_object_array_length(vender); i++) {
        BoxMaterial before = ShareStateGetUpdataPara().materialBox[box - 1].material[i];
        struct json_object *slot = json_object_new_object();
        struct json_object *venderItem = json_object_array_get_idx(vender, i);
        struct json_object *remainLenItem = json_object_array_get_idx(remainLen, i);
        __builtin_memset(slots[i].materialId, 0, sizeof(slots[i].materialId));
        switch (i) {
        case 0:
            json_object_object_add(slot, "materialId", json_object_new_string("A"));
            json_object_object_add(slot, "state", json_object_new_int(0));
            strcat(slots[i].materialId, "A");
            break;
        case 1:
            json_object_object_add(slot, "materialId", json_object_new_string("B"));
            json_object_object_add(slot, "state", json_object_new_int(0));
            strcat(slots[i].materialId, "B");
            break;
        case 2:
            json_object_object_add(slot, "materialId", json_object_new_string("C"));
            json_object_object_add(slot, "state", json_object_new_int(0));
            strcat(slots[i].materialId, "C");
            break;
        case 3:
            json_object_object_add(slot, "materialId", json_object_new_string("D"));
            json_object_object_add(slot, "state", json_object_new_int(0));
            strcat(slots[i].materialId, "D");
            break;
        default:
            break;
        }
        const char *rfid = json_object_get_string(venderItem);
        const char *remain = json_object_get_string(remainLenItem);
        if (changeColorNum != NULL) {
            struct json_object *timesItem = json_object_array_get_idx(changeColorNum, i);
            if (json_object_is_type(timesItem, json_type_string)) {
                const char *timesText = json_object_get_string(timesItem);
                int times = atoi(timesText);
                times++;
                json_object_object_add(slot, "times", json_object_new_int(times));
            }
        }
        struct json_object *scrapItem = json_object_object_get(unit, "slot_rfid_scrap");
        if (scrapItem != NULL && json_object_is_type(scrapItem, json_type_string)) {
            const char *scrapText = json_object_get_string(scrapItem);
            int scrap = atoi(scrapText);
            scrap = scrap & (1 << i);
            scrap = scrap != 0;
            json_object_object_add(slot, "scrap", json_object_new_int(scrap));
        }
        if (strcmp(remain, "-1") == 0) {
            if (slots[i].rfidFlag == 2)
                json_object_object_add(slot, "remainLen", json_object_new_string(slots[i].remainLen));
            else
                json_object_object_add(slot, "remainLen", json_object_new_string(remain));
        } else {
            __builtin_memset(slots[i].remainLen, 0, sizeof(slots[i].remainLen));
            if (strcmp(rfid, "unknown") == 0) {
                strcat(slots[i].remainLen, "100");
                json_object_object_add(slot, "remainLen", json_object_new_string("100"));
            } else if (strcmp(rfid, "none") == 0) {
                json_object_object_add(slot, "remainLen", json_object_new_string("0"));
            } else {
                json_object_object_add(slot, "remainLen", remainLenItem);
                json_object_get(remainLenItem);
                strcat(slots[i].remainLen, remain);
            }
        }
        if (strcmp(rfid, "-1") == 0) {
            if (slots[i].rfidFlag == 1 || slots[i].rfidFlag == 2)
                SaveFileBoxMaterialToJson(slot, &ShareStateGetUpdataPara().materialBox[box - 1].material[i]);
            else
                json_object_object_add(slot, "rfid", json_object_new_int(0));
            json_object_array_add(list, slot);
            cfs_slot_changed(box, i, &before, &slots[i]);
            continue;
        }
        if (strcmp(rfid, "none") == 0) {
            if (IsSlotUnused(box, slots[i].materialId))
                memset(&slots[i], 0, sizeof(slots[i]));
            json_object_object_add(slot, "rfid", json_object_new_int(0));
            json_object_array_add(list, slot);
            slots[i].rfidFlag = 0;
            cfs_slot_changed(box, i, &before, &slots[i]);
            continue;
        }
        if (strcmp(rfid, "unknown") == 0) {
            slots[i].rfidFlag = 1;
            if (slots[i].editStatus == 1) {
                SaveFileBoxMaterialToJson(slot, &ShareStateGetUpdataPara().materialBox[box - 1].material[i]);
                json_object_object_add(slot, "rfid", json_object_new_int(1));
            } else {
                memset(&slots[i], 0, sizeof(slots[i]));
                json_object_object_add(slot, "editStatus", json_object_new_int(2));
                json_object_object_add(slot, "rfid", json_object_new_int(1));
                slots[i].editStatus = 2;
            }
            json_object_array_add(list, slot);
            cfs_slot_changed(box, i, &before, &slots[i]);
            continue;
        }
        if (strcmp(rfid, "busy") == 0) {
            json_object_object_add(slot, "rfid", json_object_new_int(3));
            json_object_array_add(list, slot);
            logcImpl(2, "Control/GcodeCmdResAnl.c:4202", "box pre-loading is busy");
            cfs_slot_changed(box, i, &before, &slots[i]);
            continue;
        }
        int ret = ReadRfid(rfid, slot, &slots[i]);
        if (ret == 0) {
            json_object_object_add(slot, "rfid", json_object_new_int(2));
            json_object_object_add(slot, "editStatus", json_object_new_int(0));
            slots[i].rfidFlag = 2;
            slots[i].editStatus = 0;
            json_object_array_add(list, slot);
            cfs_slot_changed(box, i, &before, &slots[i]);
            continue;
        }
        memset(&slots[i], 0, sizeof(slots[i]));
        json_object_object_add(slot, "editStatus", json_object_new_int(2));
        json_object_object_add(slot, "rfid", json_object_new_int(1));
        slots[i].editStatus = 2;
        slots[i].rfidFlag = 1;
        json_object_array_add(list, slot);
        cfs_slot_changed(box, i, &before, &slots[i]);
        continue; /* as stock: it leaves a mark in the code */
    }
    json_object_object_add(info, "list", list);
}

static void ReadBoxUnit(struct json_object *units, struct json_object *unit, unsigned char box)
{
    ShareMaterialBox materialBox = ShareStateGetUpdataPara().materialBox[box - 1];
    char lastState[12] = {0};
    char sn[64] = {0};
    char version[32] = {0};
    char type[32] = {0};
    char uuid[32] = {0};
    snprintf(lastState, sizeof(lastState), "%s", materialBox.state);
    struct json_object *info = json_object_new_object();
    char boxId[12] = {0};
    sprintf(boxId, "T%d", box);
    json_object_object_add(info, "boxID", json_object_new_string(boxId));
    materialBox.boxId = box;
    struct json_object *stateItem = json_object_object_get(unit, "state");
    if (stateItem != NULL && json_object_is_type(stateItem, json_type_string)) {
        const char *text = json_object_get_string(stateItem);
        json_object_object_add(info, "state", json_object_new_string_len(text, strlen(text)));
        __builtin_memset(materialBox.state, 0, sizeof(materialBox.state));
        strcat(materialBox.state, text);
    }
    const char *filament = NULL;
    struct json_object *filamentItem = json_object_object_get(unit, "filament");
    if (filamentItem != NULL && json_object_is_type(filamentItem, json_type_string)) {
        filament = json_object_get_string(filamentItem);
        json_object_object_add(info, "filament", json_object_new_string_len(filament, strlen(filament)));
    }
    struct json_object *temperature = json_object_object_get(unit, "temperature");
    if (temperature != NULL && json_object_is_type(temperature, json_type_string)) {
        const char *text = json_object_get_string(temperature);
        if (strcmp(text, "None") != 0)
            json_object_object_add(info, "temperature", json_object_new_string_len(text, strlen(text)));
    }
    struct json_object *dryAndHumidity = json_object_object_get(unit, "dry_and_humidity");
    if (dryAndHumidity != NULL && json_object_is_type(dryAndHumidity, json_type_string)) {
        const char *text = json_object_get_string(dryAndHumidity);
        if (strcmp(text, "None") != 0)
            json_object_object_add(info, "dry_and_humidity", json_object_new_string_len(text, strlen(text)));
    }
    struct json_object *filamentDetected = json_object_object_get(unit, "filament_detected");
    if (filamentDetected != NULL && json_object_is_type(filamentDetected, json_type_string)) {
        const char *text = json_object_get_string(filamentDetected);
        if (strcmp(text, "None") != 0)
            json_object_object_add(info, "filament_detected", json_object_new_string_len(text, strlen(text)));
    }
    if (strcmp(materialBox.state, "connect") == 0) {
        if (filament != NULL && strcmp(filament, "None") != 0)
            EmptyPrintDetectSetBoxId(box);
        else if (EmptyPrintDetectGetBoxId() == -1)
            EmptyPrintDetectSetBoxId(box);
    }
    struct json_object *measuringWheel = json_object_object_get(unit, "measuring_wheel");
    if (measuringWheel != NULL && json_object_is_type(measuringWheel, json_type_double)) {
        double mileage = json_object_get_double(measuringWheel);
        EmptyPrintDetectSetMileage(box, mileage);
    }
    struct json_object *versionItem = json_object_object_get(unit, "version");
    if (versionItem != NULL && json_object_is_type(versionItem, json_type_string)) {
        const char *text = json_object_get_string(versionItem);
        json_object_object_add(info, "version", json_object_new_string_len(text, strlen(text)));
        snprintf(version, sizeof(version), "%s", text);
    }
    struct json_object *snItem = json_object_object_get(unit, "sn");
    if (snItem != NULL && json_object_is_type(snItem, json_type_string)) {
        const char *text = json_object_get_string(snItem);
        json_object_object_add(info, "sn", json_object_new_string_len(text, strlen(text)));
        snprintf(sn, sizeof(sn), "%s", text);
    }
    struct json_object *uuidItem = SystemCmdJsonGet(unit, "uuid", json_type_array);
    if (uuidItem != NULL) {
        json_object_object_add(info, "uuid", uuidItem);
        json_object_get(uuidItem);
        BoxUuidToText(uuidItem, uuid, sizeof(uuid));
    }
    struct json_object *typeItem = json_object_object_get(unit, "type");
    if (typeItem != NULL && json_object_is_type(typeItem, json_type_string)) {
        const char *text = json_object_get_string(typeItem);
        if (text != NULL && strcmp(text, "None") != 0 && strcmp(text, "-1") != 0) {
            json_object_object_add(info, "type", json_object_new_string_len(text, strlen(text)));
            snprintf(type, sizeof(type), "%s", text);
        }
    }
    struct json_object *scrap = json_object_object_get(unit, "slot_rfid_scrap");
    if (scrap != NULL && json_object_is_type(scrap, json_type_string)) {
        const char *text = json_object_get_string(scrap);
        if (strcmp(text, "None") != 0)
            json_object_object_add(info, "slot_rfid_scrap", json_object_new_string_len(text, strlen(text)));
    }
    if (strcmp(materialBox.state, "connect") == 0) {
        ReadBoxSlots(materialBox.material, box, unit, info);
    } else if (lastVender[box - 1] != NULL) {
        free(lastVender[box - 1]);
        lastVender[box - 1] = NULL;
    }
    cfs_box_status_changed(box, lastState, materialBox.state, sn[0] != '\0' ? sn : NULL,
                           version[0] != '\0' ? version : NULL, type[0] != '\0' ? type : NULL,
                           uuid[0] != '\0' ? uuid : NULL);
    UpdataPara para = ShareStateGetUpdataPara();
    para.materialBox[box - 1] = materialBox;
    ShareStateSetUpdataPara(para);
    json_object_array_add(units, info);
}

static struct json_object *ParseBoxText(PrintInfoText *text)
{
    struct json_object *parsed = NULL;
    pthread_mutex_lock(&boxTextLock);
    if (text->text != NULL)
        parsed = json_tokener_parse(text->text);
    pthread_mutex_unlock(&boxTextLock);
    return parsed;
}

/* The entries of klippy's slot map that the running print uses, from the job's "T1A;;T1C"-shaped list. */
static struct json_object *UsedSlotMap(void)
{
    static char *slotNames[24] = {"T1A", "T1B", "T1C", "T1D", "T2A", "T2B", "T2C", "T2D",
                                  "T3A", "T3B", "T3C", "T3D", "T4A", "T4B", "T4C", "T4D"}; /* stock has room for more */

    char *slots = ShareStateGetPrintInfo()->multiColorMap;
    struct json_object *used = json_object_new_object();
    if (strlen(slots) == 0)
        return used;
    struct json_object *map = ParseBoxText(&ShareStateGetPrintInfo()->boxObject.map);
    if (map == NULL)
        return used;
    char list[256] = {0};
    strcat(list, slots);
    char *rest = list;
    char *item = NULL;
    int i = 0;
    while ((item = strsep(&rest, ";")) != NULL) {
        if (strlen(item) != 0) {
            struct json_object *slot = json_object_object_get(map, slotNames[i]);
            json_object_object_add(used, slotNames[i], slot);
            json_object_get(slot);
        }
        i++;
    }
    json_object_put(map);
    return used;
}

static bool IsSlotUnused(unsigned char box, const char *materialId)
{
    bool isUnused = true;
    if (AppPrintGetDevState() != 1)
        return false;
    struct json_object *used = UsedSlotMap();
    if (used != NULL) {
        json_object_object_foreach(used, key, val)
        {
            (void)key;
            if (val != NULL && json_object_is_type(val, json_type_string)) {
                const char *slot = json_object_get_string(val);
                if (strlen(slot) > 2 && box == slot[1] - '0' && strcmp(materialId, &slot[2]) == 0) {
                    isUnused = false;
                    break;
                }
            }
        }
    }
    json_object_put(used);
    return isUnused;
}

int GcodeCmdResAnlUpdateSlotMap(void)
{
    pthread_mutex_lock(&materialFileLock);
    char text[1048576] = {0};
    ControllerReadMaterialShm(text, sizeof(text));
    struct json_object *root = json_tokener_parse(text);
    if (root == NULL)
        goto end;
    struct json_object *material = json_object_object_get(root, "Material");
    if (material == NULL)
        goto end;
    json_object_object_add(material, "tnn_map", UsedSlotMap());
    json_object_to_file_ext(FileManagerGetMaterialBoxInfoPath(), root, JSON_C_TO_STRING_PRETTY);
    const char *result = json_object_to_json_string(root);
    logcImpl(1, "Control/GcodeCmdResAnl.c:4490", "rackMaterial resultStr : %s\n", result);
    ControllerWriteMaterialShm(result, strlen(result));
    TELL_MATERIAL_CHANGED(frame, size);
end:
    if (root != NULL)
        json_object_put(root);
    pthread_mutex_unlock(&materialFileLock);
    return 0;
}

static void *ParseMaterial(__attribute__((unused)) void *arg)
{
    pthread_setname_np(pthread_self(), "ParseMaterial");
    PrintInfoBox *box = &ShareStateGetPrintInfo()->boxObject;
    struct json_object *units = json_object_new_array();
    struct json_object *unit = ParseBoxText(&box->unit[0]);
    if (unit != NULL) {
        ReadBoxUnit(units, unit, 1);
        json_object_put(unit);
    }
    unit = ParseBoxText(&box->unit[1]);
    if (unit != NULL) {
        ReadBoxUnit(units, unit, 2);
        json_object_put(unit);
    }
    unit = ParseBoxText(&box->unit[2]);
    if (unit != NULL) {
        ReadBoxUnit(units, unit, 3);
        json_object_put(unit);
    }
    unit = ParseBoxText(&box->unit[3]);
    if (unit != NULL) {
        ReadBoxUnit(units, unit, 4);
        json_object_put(unit);
    }
    struct json_object *material = json_object_new_object();
    struct json_object *state = ParseBoxText(&box->state);
    if (state != NULL) {
        const char *text = json_object_get_string(state);
        json_object_object_add(material, "state", json_object_new_string_len(text, strlen(text)));
        if (text != NULL && strcmp(text, "connect") == 0) {
            pthread_mutex_lock(&boxTextLock);
            if (box->filament.text != NULL)
                json_object_object_add(material, "filament", json_object_new_int(atoi(box->filament.text)));
            if (box->autoRefill.text != NULL)
                json_object_object_add(material, "auto_refill", json_object_new_int(atoi(box->autoRefill.text)));
            if (box->sameMaterial.text != NULL)
                json_object_object_add(material, "same_material", json_tokener_parse(box->sameMaterial.text));
            if (box->enable.text != NULL)
                json_object_object_add(material, "enable", json_object_new_int(atoi(box->enable.text)));
            pthread_mutex_unlock(&boxTextLock);
            if (box->map.text != NULL)
                json_object_object_add(material, "tnn_map", UsedSlotMap());
        } else {
            EmptyPrintDetectSetBoxId(-1);
        }
        json_object_put(state);
    }
    pthread_mutex_lock(&materialFileLock);
    struct json_object *rack = json_object_new_object();
    SaveFileRackMaterialToJson(rack);
    struct json_object *root = json_object_new_object();
    json_object_object_add(root, "rackMaterial", rack);
    json_object_object_add(material, "info", units);
    json_object_object_add(root, "Material", material);
    json_object_to_file_ext(FileManagerGetMaterialBoxInfoPath(), root, JSON_C_TO_STRING_PRETTY);
    const char *result = json_object_to_json_string(root);
    logcImpl(1, "Control/GcodeCmdResAnl.c:4582", "boxinfo resultStr : %s", result);
    ControllerWriteMaterialShm(result, strlen(result));
    TELL_MATERIAL_CHANGED(frame, size);
    SaveFileSaveMaterialModifyInfo();
    if (ShareStateGetColorMatchRefresh()) {
        MultiColorControlRequestMatch();
        ShareStateSetColorMatchRefresh(false);
        TELL_MATERIAL_CHANGED(refresh, refreshSize);
    }
    json_object_put(root);
    pthread_mutex_unlock(&materialFileLock);
    pthread_detach(pthread_self());
    return NULL;
}

static void KeepBoxText(PrintInfoText *kept, const char *text)
{
    pthread_mutex_lock(&boxTextLock);
    kept->len = strlen(text);
    kept->text = realloc(kept->text, kept->len + 1);
    bzero(kept->text, kept->len + 1);
    memcpy(kept->text, text, kept->len);
    pthread_mutex_unlock(&boxTextLock);
}

/* klippy's object "box" key by key. The status parser hands the same JSON to multiColor.cpp today; nothing calls this. */
void GcodeCmdResAnlKeepBoxObject(PrintInfo *info, struct json_object *object)
{
    json_object_object_foreach(object, key, val)
    {
        logcImpl(1, "Control/GcodeCmdResAnl.c:4625", "box_object; key = %s", key);
        if (strcmp(key, "filament") == 0) {
            if (val != NULL && json_object_is_type(val, json_type_int)) {
                const char *text = json_object_to_json_string(val);
                PrintInfoText *kept = &info->boxObject.filament;
                KeepBoxText(kept, text);
                if (kept->text[0] == '1')
                    MaterialDetectSetBoxStatus(1);
                else
                    MaterialDetectSetBoxStatus(0);
                logcImpl(1, "Control/GcodeCmdResAnl.c:4637", "box_object; filament = %s\n", kept->text);
            }
        } else if (strcmp(key, "state") == 0) {
            const char *text = json_object_to_json_string(val);
            PrintInfoText *kept = &info->boxObject.state;
            KeepBoxText(kept, text);
            logcImpl(1, "Control/GcodeCmdResAnl.c:4645", "box_object; state = %s\n", kept->text);
        } else if (strcmp(key, "auto_refill") == 0) {
            const char *text = json_object_to_json_string(val);
            PrintInfoText *kept = &info->boxObject.autoRefill;
            KeepBoxText(kept, text);
            logcImpl(1, "Control/GcodeCmdResAnl.c:4652", "box_object; auto_refill = %s\n", kept->text);
        } else if (strcmp(key, "same_material") == 0) {
            const char *text = json_object_to_json_string(val);
            PrintInfoText *kept = &info->boxObject.sameMaterial;
            KeepBoxText(kept, text);
            logcImpl(1, "Control/GcodeCmdResAnl.c:4659", "box_object; same_material = %s\n", kept->text);
        } else if (strcmp(key, "enable") == 0) {
            const char *text = json_object_to_json_string(val);
            PrintInfoText *kept = &info->boxObject.enable;
            KeepBoxText(kept, text);
            if (kept->text[0] == '1')
                MaterialDetectSetBoxEnable(1);
            else
                MaterialDetectSetBoxEnable(0);
            logcImpl(1, "Control/GcodeCmdResAnl.c:4670", "box_object; cfs_enable = %s\n", kept->text);
        } else if (strcmp(key, "map") == 0) {
            const char *text = json_object_to_json_string(val);
            PrintInfoText *kept = &info->boxObject.map;
            KeepBoxText(kept, text);
            logcImpl(1, "Control/GcodeCmdResAnl.c:4677", "box_object; map = %s\n", kept->text);
        } else if (strcmp(key, "filament_useup") == 0) {
            int useUp = 0;
            if (val != NULL && json_object_is_type(val, json_type_int))
                useUp = json_object_get_int(val);
            EmptyPrintDetectSetUseUp(useUp == 1);
            if (useUp == 1)
                cfs_slots_report_all();
            logcImpl(1, "Control/GcodeCmdResAnl.c:4689", "box_object; filament_useup = %d\n", useUp);
        } else if (strchr(key, 'T') != NULL) {
            if (key[1] <= '0' || key[1] > '4')
                return;
            const char *state = json_object_get_string(json_object_object_get(val, "state"));
            if (state == NULL)
                return;
            PrintInfoText *kept = NULL;
            switch (key[1]) {
            case '1':
                kept = &info->boxObject.unit[0];
                break;
            case '2':
                kept = &info->boxObject.unit[1];
                break;
            case '3':
                kept = &info->boxObject.unit[2];
                break;
            case '4':
                kept = &info->boxObject.unit[3];
                break;
            }
            if (strcmp(state, "None") == 0 && kept->text != NULL) {
                pthread_mutex_lock(&boxTextLock);
                free(kept->text);
                kept->text = NULL;
                pthread_mutex_unlock(&boxTextLock);
            } else {
                const char *text = json_object_to_json_string(val);
                KeepBoxText(kept, text);
                logcImpl(1, "Control/GcodeCmdResAnl.c:4715", "box_object; %s_objects = %s\n", key, kept->text);
            }
        }
    }
}

void GcodeCmdResAnlParseMaterial(void)
{
    pthread_t thread;
    if (pthread_create(&thread, NULL, ParseMaterial, NULL) != 0) {
        logcImpl(3, "Control/GcodeCmdResAnl.c:4730", "create pthread error!\n");
        return;
    }
}

static void *ParseRackMaterial(void *arg)
{
    pthread_setname_np(pthread_self(), "RackMaterial");
    struct json_object *rack = arg;
    logcImpl(1, "Control/GcodeCmdResAnl.c:4744", "filament_rack : %s\n", json_object_to_json_string(rack));
    struct json_object *info = json_object_new_object();
    struct json_object *vender = SystemCmdJsonGet(rack, "vender", json_type_string);
    if (vender != NULL) {
        const char *rfid = json_object_get_string(vender);
        logcImpl(1, "Control/GcodeCmdResAnl.c:4750", "start parse rack rfidStr");
        BoxMaterial material = {0};
        if (ReadRfid(rfid, info, &material) == 0) {
            json_object_object_add(info, "editStatus", json_object_new_int(1));
            json_object_object_add(info, "rfid", json_object_new_int(2));
            material.editStatus = 1;
            material.rfidFlag = 2;
            UpdataPara para = ShareStateGetUpdataPara();
            para.rackMaterial.info = material;
            ShareStateSetUpdataPara(para);
            SaveFileSaveMaterialModifyInfo();
        } else {
            logcImpl(2, "Control/GcodeCmdResAnl.c:4765", "parse rack rfidStr fail");
            SaveFileRackMaterialToJson(info);
        }
    } else {
        SaveFileRackMaterialToJson(info);
    }
    if (rack != NULL)
        json_object_put(rack);
    char text[1048576] = {0};
    pthread_mutex_lock(&materialFileLock);
    ControllerReadMaterialShm(text, sizeof(text));
    struct json_object *root = json_tokener_parse(text);
    if (root == NULL)
        root = json_object_new_object();
    json_object_object_add(root, "rackMaterial", info);
    json_object_to_file_ext(FileManagerGetMaterialBoxInfoPath(), root, JSON_C_TO_STRING_PRETTY);
    const char *result = json_object_to_json_string(root);
    logcImpl(1, "Control/GcodeCmdResAnl.c:4788", "rackMaterial resultStr : %s\n", result);
    ControllerWriteMaterialShm(result, strlen(result));
    SaveFileSaveMaterialModifyInfo();
    TELL_MATERIAL_CHANGED(frame, size);
    json_object_put(root);
    pthread_mutex_unlock(&materialFileLock);
    pthread_detach(pthread_self());
    return NULL;
}

void GcodeCmdResAnlParseRackMaterial(struct json_object *rack)
{
    struct json_object *arg;
    if (rack == NULL)
        arg = json_object_new_object();
    else
        arg = json_object_get(rack);
    pthread_t thread;
    if (pthread_create(&thread, NULL, ParseRackMaterial, arg) != 0) {
        logcImpl(3, "Control/GcodeCmdResAnl.c:4817", "create pthread error!\n");
        json_object_put(arg);
        return;
    }
}

int GcodeCmdResAnlProcessStatusUpdate(struct json_object *params)
{
    PrintInfo *info;
    struct json_object *status;

    info = ShareStateGetPrintInfo();
    status = json_object_object_get(params, "status");
    if (status != NULL && json_object_is_type(status, json_type_object)) {
        struct json_object *pauseResume = json_object_object_get(status, "pause_resume");
        if (pauseResume != NULL && json_object_is_type(pauseResume, json_type_object)) {
            struct json_object *isPaused = json_object_object_get(pauseResume, "is_paused");
            if (isPaused != NULL && json_object_is_type(isPaused, json_type_boolean))
                info->isPaused = json_object_get_boolean(isPaused);
            struct json_object *resumeErr = json_object_object_get(pauseResume, "resume_err");
            if (resumeErr != NULL && json_object_is_type(resumeErr, json_type_boolean)) {
                info->resumeErr = json_object_get_boolean(resumeErr);
                logcImpl(1, "Control/GcodeCmdResAnl.c:4849", "pause_resume resume_err = %d", info->resumeErr);
                if (info->resumeErr)
                    AppPrintQueryObjects("print_stats");
            }
        }
        struct json_object *heaterBed = json_object_object_get(status, "heater_bed");
        if (heaterBed != NULL && json_object_is_type(heaterBed, json_type_object)) {
            struct json_object *temperature = json_object_object_get(heaterBed, "temperature");
            if (temperature != NULL && json_object_is_type(temperature, json_type_double)) {
                info->heaterBed[0].temperature = json_object_get_double(temperature);
                int value = info->heaterBed[0].temperature * 100.0 + 0.5;
                ShareStateSetBedTemp(value, 0);
            }
            struct json_object *target = json_object_object_get(heaterBed, "target");
            if (target != NULL && json_object_is_type(target, json_type_double)) {
                info->heaterBed[0].target = json_object_get_double(target);
                int value = info->heaterBed[0].target * 100.0 + 0.5;
                ShareStateSetBedTarget(value, 0);
            } else if (target != NULL && json_object_is_type(target, json_type_int)) {
                info->heaterBed[0].target = json_object_get_int(target);
                int value = info->heaterBed[0].target * 100.0 + 0.5;
                ShareStateSetBedTarget(value, 0);
            }
            struct json_object *power = json_object_object_get(heaterBed, "power");
            if (power != NULL && json_object_is_type(power, json_type_double)) {
                info->heaterBed[0].power = json_object_get_double(power);
                int value = info->heaterBed[0].power * 100.0 + 0.5;
                ShareStateSetBedPower(value, 0);
            }
        }
        struct json_object *heaterBed0 = json_object_object_get(status, "heater_bed_0");
        if (heaterBed0 != NULL && json_object_is_type(heaterBed0, json_type_object)) {
            struct json_object *temperature = json_object_object_get(heaterBed0, "temperature");
            if (temperature != NULL && json_object_is_type(temperature, json_type_double)) {
                info->heaterBed[1].temperature = json_object_get_double(temperature);
                int value = info->heaterBed[1].temperature * 100.0 + 0.5;
                ShareStateSetBedTemp(value, 1);
            }
            struct json_object *target = json_object_object_get(heaterBed0, "target");
            if (target != NULL && json_object_is_type(target, json_type_double)) {
                info->heaterBed[1].target = json_object_get_double(target);
                int value = info->heaterBed[1].target * 100.0 + 0.5;
                ShareStateSetBedTarget(value, 1);
            } else if (target != NULL && json_object_is_type(target, json_type_int)) {
                info->heaterBed[1].target = json_object_get_int(target);
                int value = info->heaterBed[1].target * 100.0 + 0.5;
                ShareStateSetBedTarget(value, 1);
            }
            struct json_object *power = json_object_object_get(heaterBed0, "power");
            if (power != NULL && json_object_is_type(power, json_type_double)) {
                info->heaterBed[1].power = json_object_get_double(power);
                int value = info->heaterBed[1].power * 100.0 + 0.5;
                ShareStateSetBedPower(value, 1);
            }
        }
        struct json_object *heaterBed1 = json_object_object_get(status, "heater_bed_1");
        if (heaterBed1 != NULL && json_object_is_type(heaterBed1, json_type_object)) {
            struct json_object *temperature = json_object_object_get(heaterBed1, "temperature");
            if (temperature != NULL && json_object_is_type(temperature, json_type_double)) {
                info->heaterBed[2].temperature = json_object_get_double(temperature);
                int value = info->heaterBed[2].temperature * 100.0 + 0.5;
                ShareStateSetBedTemp(value, 2);
            }
            struct json_object *target = json_object_object_get(heaterBed1, "target");
            if (target != NULL && json_object_is_type(target, json_type_double)) {
                info->heaterBed[2].target = json_object_get_double(target);
                int value = info->heaterBed[2].target * 100.0 + 0.5;
                ShareStateSetBedTarget(value, 2);
            } else if (target != NULL && json_object_is_type(target, json_type_int)) {
                info->heaterBed[2].target = json_object_get_int(target);
                int value = info->heaterBed[2].target * 100.0 + 0.5;
                ShareStateSetBedTarget(value, 2);
            }
            struct json_object *power = json_object_object_get(heaterBed1, "power");
            if (power != NULL && json_object_is_type(power, json_type_double)) {
                info->heaterBed[2].power = json_object_get_double(power);
                int value = info->heaterBed[2].power * 100.0 + 0.5;
                ShareStateSetBedPower(value, 2);
            }
        }
        struct json_object *heaterBed2 = json_object_object_get(status, "heater_bed_2");
        if (heaterBed2 != NULL && json_object_is_type(heaterBed2, json_type_object)) {
            struct json_object *temperature = json_object_object_get(heaterBed2, "temperature");
            if (temperature != NULL && json_object_is_type(temperature, json_type_double)) {
                info->heaterBed[3].temperature = json_object_get_double(temperature);
                int value = info->heaterBed[3].temperature * 100.0 + 0.5;
                ShareStateSetBedTemp(value, 3);
            }
            struct json_object *target = json_object_object_get(heaterBed2, "target");
            if (target != NULL && json_object_is_type(target, json_type_double)) {
                info->heaterBed[3].target = json_object_get_double(target);
                int value = info->heaterBed[3].target * 100.0 + 0.5;
                ShareStateSetBedTarget(value, 3);
            } else if (target != NULL && json_object_is_type(target, json_type_int)) {
                info->heaterBed[3].target = json_object_get_int(target);
                int value = info->heaterBed[3].target * 100.0 + 0.5;
                ShareStateSetBedTarget(value, 3);
            }
            struct json_object *power = json_object_object_get(heaterBed2, "power");
            if (power != NULL && json_object_is_type(power, json_type_double)) {
                info->heaterBed[3].power = json_object_get_double(power);
                int value = info->heaterBed[3].power * 100.0 + 0.5;
                ShareStateSetBedPower(value, 3);
            }
        }
        struct json_object *extruder = json_object_object_get(status, "extruder");
        if (extruder != NULL && json_object_is_type(extruder, json_type_object)) {
            struct json_object *nozzleDiameter = json_object_object_get(extruder, "nozzle_diameter");
            if (nozzleDiameter != NULL && json_object_is_type(nozzleDiameter, json_type_double)) {
                info->nozzleDiameter = json_object_get_double(nozzleDiameter);
                UpdataPara para = ShareStateGetUpdataPara();
                para.nozzleDiameter = info->nozzleDiameter * 1000.0 + 0.5;
                logcImpl(
                    1, "Control/GcodeCmdResAnl.c:4992",
                    "更新喷嘴直径: extruder.nozzle_diameter=%.3f mm, 保存为modifyHwConfig.nozzleDiameter=%d (微米)",
                    info->nozzleDiameter, para.nozzleDiameter);
                ShareStateSetUpdataPara(para);
                ShareStateSetNozzleDiameterReady(1);
                GcodeManagerRecheckNozzle();
            }
            struct json_object *temperature = json_object_object_get(extruder, "temperature");
            if (temperature != NULL && json_object_is_type(temperature, json_type_double)) {
                info->extruder.temperature = json_object_get_double(temperature);
                int value = info->extruder.temperature * 100.0 + 0.5;
                ShareStateSetNozzleTemp(value, 0);
            }
            struct json_object *target = json_object_object_get(extruder, "target");
            if (target != NULL) {
                logcImpl(1, "Control/GcodeCmdResAnl.c:5009", "targetObj str = [%s]",
                         json_object_to_json_string(target));
                if (json_object_is_type(target, json_type_double)) {
                    info->extruder.target = json_object_get_double(target);
                    int value = info->extruder.target * 100.0 + 0.5;
                    ShareStateSetNozzleTarget(value, 0);
                } else if (json_object_is_type(target, json_type_int)) {
                    info->extruder.target = json_object_get_int(target);
                    int value = info->extruder.target * 100.0 + 0.5;
                    ShareStateSetNozzleTarget(value, 0);
                }
            }
            struct json_object *power = json_object_object_get(extruder, "power");
            if (power != NULL && json_object_is_type(power, json_type_double)) {
                info->extruder.power = json_object_get_double(power);
                int value = info->extruder.power * 100.0 + 0.5;
                ShareStateSetNozzlePower(value, 0);
            }
            struct json_object *pressureAdvance = json_object_object_get(extruder, "pressure_advance");
            if (pressureAdvance != NULL && json_object_is_type(pressureAdvance, json_type_double)) {
                info->pressureAdvance = json_object_get_double(pressureAdvance);
                UpdataPara para = ShareStateGetUpdataPara();
                para.pressureAdvance = info->pressureAdvance * 1000.0 + 0.5;
                ShareStateSetUpdataPara(para);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5035", "pressure advance = %f", info->pressureAdvance);
            }
            struct json_object *smoothTime = json_object_object_get(extruder, "smooth_time");
            if (smoothTime != NULL && json_object_is_type(smoothTime, json_type_double)) {
                info->smoothTime = json_object_get_double(smoothTime);
                UpdataPara para = ShareStateGetUpdataPara();
                para.smoothTime = info->smoothTime * 1000.0 + 0.5;
                ShareStateSetUpdataPara(para);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5044", "smooth time = %f", info->smoothTime);
            }
        }
        struct json_object *chamberHeater = json_object_object_get(status, "heater_generic chamber_heater");
        if (chamberHeater != NULL && json_object_is_type(chamberHeater, json_type_object)) {
            struct json_object *temperature = json_object_object_get(chamberHeater, "temperature");
            if (temperature != NULL && json_object_is_type(temperature, json_type_double)) {
                info->chamberHeater.temperature = json_object_get_double(temperature);
                int value = info->chamberHeater.temperature * 100.0 + 0.5;
                ShareStateSetChamberHeaterTemp(value, 0);
            }
            struct json_object *target = json_object_object_get(chamberHeater, "target");
            if (target != NULL && json_object_is_type(target, json_type_double)) {
                info->chamberHeater.target = json_object_get_double(target);
                int value = info->chamberHeater.target * 100.0 + 0.5;
                ShareStateSetChamberTarget(value, 0);
            } else if (target != NULL && json_object_is_type(chamberHeater, json_type_int)) {
                info->chamberHeater.target = json_object_get_int(target);
                int value = info->chamberHeater.target * 100.0 + 0.5;
                ShareStateSetChamberTarget(value, 0);
            }
            struct json_object *power = json_object_object_get(chamberHeater, "power");
            if (power != NULL && json_object_is_type(power, json_type_double)) {
                info->chamberHeater.power = json_object_get_double(power);
                int value = info->chamberHeater.power * 100.0 + 0.5;
                ShareStateSetChamberPower(value, 0);
            }
        }
        struct json_object *chamberTemp = json_object_object_get(status, "temperature_sensor chamber_temp");
        struct json_object *chamberTemperature;
        if (chamberTemp != NULL && json_object_is_type(chamberTemp, json_type_object) &&
            (chamberTemperature = json_object_object_get(chamberTemp, "temperature")) != NULL &&
            json_object_is_type(chamberTemperature, json_type_double)) {
            info->chamberTemperature = json_object_get_double(chamberTemperature);
            int value = info->chamberTemperature * 100.0 + 0.5;
            ShareStateSetChamberTemp(value, 0);
        }
        struct json_object *motionReport = json_object_object_get(status, "motion_report");
        struct json_object *livePosition;
        if (motionReport != NULL && json_object_is_type(motionReport, json_type_object) &&
            (livePosition = json_object_object_get(motionReport, "live_position")) != NULL &&
            json_object_is_type(livePosition, json_type_array)) {
            double position[10] = {0};
            int i;

            for (i = 0; (size_t)i < json_object_array_length(livePosition); i++) {
                struct json_object *item = json_object_array_get_idx(livePosition, i);
                position[i] = json_object_get_double(item);
                info->livePosition[i] = position[i];
            }
            ShareStateAxes axes = {0};
            axes.x = position[0] * 1000.0 + 0.5;
            axes.y = position[1] * 1000.0 + 0.5;
            axes.z = position[2] * 1000.0 + 0.5;
            axes.e = position[3] * 1000.0 + 0.5;
            ShareStateSetLivePosition(axes);
            EmptyPrintDetectSetPos(axes.e, axes.x, axes.y);
        }
        struct json_object *printStats = json_object_object_get(status, "print_stats");
        if (printStats != NULL && json_object_is_type(printStats, json_type_object)) {
            struct json_object *filename = json_object_object_get(printStats, "filename");
            if (filename != NULL && json_object_is_type(filename, json_type_string)) {
                PrintInfoText *text = &info->printFileName;
                text->len = json_object_get_string_len(filename);
                text->text = realloc(text->text, text->len + 1);
                memset(text->text, 0, text->len + 1);
                memcpy(text->text, json_object_get_string(filename), text->len);
            }
            struct json_object *printDuration = json_object_object_get(printStats, "print_duration");
            if (printDuration != NULL && json_object_is_type(printDuration, json_type_double)) {
                info->printDuration = json_object_get_double(printDuration);
                unsigned int seconds = json_object_get_double(printDuration);
                ShareStateSetPrintTime(seconds);
            }
            struct json_object *totalDuration = json_object_object_get(printStats, "total_duration");
            if (totalDuration != NULL && json_object_is_type(totalDuration, json_type_double))
                info->totalDuration = json_object_get_double(totalDuration);
            struct json_object *filamentUsed = json_object_object_get(printStats, "filament_used");
            if (filamentUsed != NULL && json_object_is_type(filamentUsed, json_type_double)) {
                info->filamentUsed = json_object_get_double(filamentUsed);
                if (info->filamentUsed == 0.0 || info->filamentUsed > info->filamentUsedPeak) {
                    info->filamentUsedPeak = info->filamentUsed;
                    ShareStateSetFilamentUsed(info->filamentUsedPeak * 100.0 + 0.5);
                }
            }
            struct json_object *state = json_object_object_get(printStats, "state");
            if (state != NULL && json_object_is_type(state, json_type_string)) {
                PrintInfoText *text = &info->printState;
                text->len = json_object_get_string_len(state);
                text->text = realloc(text->text, text->len + 1);
                memset(text->text, 0, text->len + 1);
                memcpy(text->text, json_object_get_string(state), text->len);
                GcodeCmdResAnlPrintState(info, printStats);
            }
        }
        struct json_object *gcodeMove = json_object_object_get(status, "gcode_move");
        if (gcodeMove != NULL && json_object_is_type(gcodeMove, json_type_object)) {
            struct json_object *gcodePosition = json_object_object_get(gcodeMove, "gcode_position");
            if (gcodePosition != NULL && json_object_is_type(gcodePosition, json_type_array)) {
                double position[10] = {0};
                int i;

                for (i = 0; (size_t)i < json_object_array_length(gcodePosition); i++) {
                    struct json_object *item = json_object_array_get_idx(gcodePosition, i);
                    position[i] = json_object_get_double(item);
                    info->gcodePosition[i] = position[i];
                }
                ShareStateAxes axes = {0};
                axes.x = position[0] * 1000.0 + 0.5;
                axes.y = position[1] * 1000.0 + 0.5;
                axes.z = position[2] * 1000.0 + 0.5;
                axes.e = position[3] * 1000.0 + 0.5;
                ShareStateSetPosition(axes);
            }
            struct json_object *homingOrigin = json_object_object_get(gcodeMove, "homing_origin");
            if (homingOrigin != NULL && json_object_is_type(homingOrigin, json_type_array)) {
                double origin[10] = {0};
                int i;

                for (i = 0; (size_t)i < json_object_array_length(homingOrigin); i++) {
                    struct json_object *item = json_object_array_get_idx(homingOrigin, i);
                    origin[i] = json_object_get_double(item);
                    info->homingOrigin[i] = origin[i];
                }
                logcImpl(1, "Control/GcodeCmdResAnl.c:5219", "homing origin; x = %f, y = %f, z = %f, e = %f", origin[0],
                         origin[1], origin[2], origin[3]);
                UpdataPara para = ShareStateGetUpdataPara();
                para.homingOrigin.x = origin[0] * 1000.0 + 0.5;
                para.homingOrigin.y = origin[1] * 1000.0 + 0.5;
                para.homingOrigin.z = origin[2] * 1000.0 + 0.5;
                para.homingOrigin.e = origin[3] * 1000.0 + 0.5;
                ShareStateSetUpdataPara(para);
            }
            struct json_object *speed = json_object_object_get(gcodeMove, "speed");
            if (speed != NULL && json_object_is_type(speed, json_type_double))
                info->speed = json_object_get_double(speed);
            struct json_object *absolute = json_object_object_get(gcodeMove, "absolute_coordinates");
            if (absolute != NULL && json_object_is_type(absolute, json_type_boolean))
                info->absoluteCoordinates = json_object_get_boolean(absolute);
            struct json_object *speedFactor = json_object_object_get(gcodeMove, "speed_factor");
            if (speedFactor != NULL && json_object_is_type(speedFactor, json_type_double)) {
                info->speedFactor = json_object_get_double(speedFactor);
                unsigned int factor = json_object_get_double(speedFactor) * 100.0 + 0.5;
                ShareStateSetPrintSpeed(factor);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5246", "speed factor = %d", factor);
            }
            struct json_object *extrudeFactor = json_object_object_get(gcodeMove, "extrude_factor");
            if (extrudeFactor != NULL && json_object_is_type(extrudeFactor, json_type_double)) {
                info->extrudeFactor = json_object_get_double(extrudeFactor);
                unsigned int factor = json_object_get_double(extrudeFactor) * 100.0 + 0.5;
                ShareStateSetPrintFlow(factor);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5255", "extrude factor = %d", factor);
            }
        }
        struct json_object *fan0 = json_object_object_get(status, "output_pin fan0");
        struct json_object *fan0Value;
        if (fan0 != NULL && json_object_is_type(fan0, json_type_object) &&
            (fan0Value = json_object_object_get(fan0, "value")) != NULL &&
            json_object_is_type(fan0Value, json_type_double)) {
            info->fanValue[0] = json_object_get_double(fan0Value);
            ShareStateSetFanState(FanPwm(info->fanValue[0]), 0);
            ShareStateSetFanPercentage(GcodeCmdResAnlGetFanPercent(info->fanValue[0], 0), 0);
        }
        struct json_object *fan1 = json_object_object_get(status, "output_pin fan1");
        struct json_object *fan1Value;
        if (fan1 != NULL && json_object_is_type(fan1, json_type_object) &&
            (fan1Value = json_object_object_get(fan1, "value")) != NULL &&
            json_object_is_type(fan1Value, json_type_double)) {
            info->fanValue[1] = json_object_get_double(fan1Value);
            ShareStateSetFanState(FanPwm(info->fanValue[1]), 1);
            ShareStateSetFanPercentage(GcodeCmdResAnlGetFanPercent(info->fanValue[1], 1), 1);
        }
        struct json_object *fan2 = json_object_object_get(status, "output_pin fan2");
        struct json_object *fan2Value;
        if (fan2 != NULL && json_object_is_type(fan2, json_type_object) &&
            (fan2Value = json_object_object_get(fan2, "value")) != NULL &&
            json_object_is_type(fan2Value, json_type_double)) {
            info->fanValue[2] = json_object_get_double(fan2Value);
            ShareStateSetFanState(FanPwm(info->fanValue[2]), 2);
            ShareStateSetFanPercentage(GcodeCmdResAnlGetFanPercent(info->fanValue[2], 2), 2);
        }
        struct json_object *chamberFan = json_object_object_get(status, "temperature_fan chamber_fan");
        struct json_object *chamberFanSpeed;
        if (chamberFan != NULL && json_object_is_type(chamberFan, json_type_object) &&
            (chamberFanSpeed = json_object_object_get(chamberFan, "speed")) != NULL &&
            json_object_is_type(chamberFanSpeed, json_type_double)) {
            info->chamberFanSpeed = json_object_get_double(chamberFanSpeed);
            ShareStateSetFanState(FanPwm(info->chamberFanSpeed), 1);
            ShareStateSetFanPercentage(GcodeCmdResAnlGetFanPercent(info->chamberFanSpeed, 1), 1);
        }
        struct json_object *fanFeedback = json_object_object_get(status, "fan_feedback");
        if (fanFeedback != NULL && json_object_is_type(fanFeedback, json_type_object)) {
            int model = SaveFileGetSystemConfig().model;
            logcImpl(1, "Control/GcodeCmdResAnl.c:5311", "fan_feedback = %s", json_object_to_json_string(fanFeedback));
            struct json_object *fan0Speed = json_object_object_get(fanFeedback, "fan0_speed");
            if (fan0Speed != NULL && json_object_is_type(fan0Speed, json_type_int)) {
                info->fanFeedbackSpeed[0] = json_object_get_int(fan0Speed);
                if (model == 1013 || model == 1014 || model == 1015 || model == 1016 || model == 1017 || model == 1018)
                    ShareStateSetFanSpeed(info->fanFeedbackSpeed[0], 5);
                else
                    ShareStateSetFanSpeed(info->fanFeedbackSpeed[0], 3);
            }
            struct json_object *fan1Speed = json_object_object_get(fanFeedback, "fan1_speed");
            if (fan1Speed != NULL && json_object_is_type(fan1Speed, json_type_int)) {
                info->fanFeedbackSpeed[1] = json_object_get_int(fan1Speed);
                if (model == 1013 || model == 1014 || model == 1015 || model == 1016 || model == 1017 || model == 1018)
                    ShareStateSetFanSpeed(info->fanFeedbackSpeed[1], 3);
                else
                    ShareStateSetFanSpeed(info->fanFeedbackSpeed[1], 4);
            }
            struct json_object *fan2Speed = json_object_object_get(fanFeedback, "fan2_speed");
            if (fan2Speed != NULL && json_object_is_type(fan2Speed, json_type_int)) {
                info->fanFeedbackSpeed[2] = json_object_get_int(fan2Speed);
                if (model == 1013 || model == 1014 || model == 1015 || model == 1016 || model == 1017 || model == 1018)
                    ShareStateSetFanSpeed(info->fanFeedbackSpeed[2], 0);
            }
        }
        struct json_object *loadAi = json_object_object_get(status, "load_ai");
        if (loadAi != NULL && json_object_is_type(loadAi, json_type_object)) {
            logcImpl(1, "Control/GcodeCmdResAnl.c:5346", "load_ai cmdtype[waste] = %s",
                     json_object_to_json_string(loadAi));
            AiDetectParseLoadAi(loadAi, &info->loadAi);
            AiDetectLogLoadAi(&info->loadAi);
            AiDetectWaste(&info->loadAi);
        }
        struct json_object *displayStatus = json_object_object_get(status, "display_status");
        struct json_object *displayProgress;
        if (displayStatus != NULL && json_object_is_type(displayStatus, json_type_object) &&
            (displayProgress = json_object_object_get(displayStatus, "progress")) != NULL &&
            json_object_is_type(displayProgress, json_type_double))
            info->displayProgress = json_object_get_double(displayProgress);
        struct json_object *sdcard = json_object_object_get(status, "virtual_sdcard");
        if (sdcard != NULL && json_object_is_type(sdcard, json_type_object)) {
            struct json_object *progress = json_object_object_get(sdcard, "progress");
            if (progress != NULL && json_object_is_type(progress, json_type_double))
                info->sdcardProgress = json_object_get_double(progress);
            struct json_object *filePosition = json_object_object_get(sdcard, "file_position");
            if (filePosition != NULL && json_object_is_type(filePosition, json_type_int))
                info->filePosition = json_object_get_int(filePosition);
            struct json_object *isActive = json_object_object_get(sdcard, "is_active");
            if (isActive != NULL && json_object_is_type(isActive, json_type_boolean))
                info->isActive = json_object_get_boolean(isActive);
            struct json_object *filePath = json_object_object_get(sdcard, "file_path");
            if (filePath != NULL && json_object_is_type(filePath, json_type_string)) {
                PrintInfoText *text = &info->sdcardFilePath;
                text->len = json_object_get_string_len(filePath);
                text->text = realloc(text->text, text->len + 1);
                memset(text->text, 0, text->len + 1);
                memcpy(text->text, json_object_get_string(filePath), text->len);
            }
            struct json_object *fileSize = json_object_object_get(sdcard, "file_size");
            if (fileSize != NULL && json_object_is_type(fileSize, json_type_int))
                info->fileSize = json_object_get_int(fileSize);
            struct json_object *firstLayerStop = json_object_object_get(sdcard, "first_layer_stop");
            if (firstLayerStop != NULL && json_object_is_type(firstLayerStop, json_type_boolean)) {
                info->firstLayerStop = json_object_get_boolean(firstLayerStop);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5400", "first_layer_stop = %d", info->firstLayerStop);
            }
            struct json_object *layer = json_object_object_get(sdcard, "layer");
            if (layer != NULL && json_object_is_type(layer, json_type_int)) {
                int lastLayer = info->layer;
                int cameraMain;
                int currentLayer;

                info->lastLayer = lastLayer;
                info->layer = json_object_get_int(layer);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5408", "layer = %d", info->layer);
                DataTrackingPrintLifecycleLayer(lastLayer, info->layer);
                if (ShareStateGetDeviceState().currentLayer == 1 && info->layer == 2) {
                    DataTrackingSendKey714(1, 3, 1);
                }
                ShareStateSetCurrentLayer(info->layer);
                cameraMain = ShareStateGetDeviceState().cameraIsExist[0];
                currentLayer = ShareStateGetDeviceState().currentLayer;
                DelayImagePrefer prefer = DELAY_IMAGE_PREFER__INIT;
                SaveFileGetDelayImagePrefer(&prefer);
                if (cameraMain != 0 && prefer.has_sw && prefer.sw != 0 && prefer.has_interval &&
                    currentLayer % prefer.interval == 0)
                    AppPrintCaptureScreen();
            }
            struct json_object *layerCount = json_object_object_get(sdcard, "layer_count");
            if (layerCount != NULL && json_object_is_type(layerCount, json_type_int)) {
                info->lastLayerCount = info->layerCount;
                info->layerCount = json_object_get_int(layerCount);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5450", "layer_count = %d", info->layerCount);
                ShareStateSetLayerCount(info->layerCount);
                if (info->layerCount > 0) {
                    AppPrintGetPhotoInterval(info->layerCount, &aiPhotoInterval);
                    AppPrintCleanLayerImages();
                }
            }
            struct json_object *runDis = json_object_object_get(sdcard, "run_dis");
            if (runDis != NULL && json_object_is_type(runDis, json_type_double)) {
                info->runDis = json_object_get_double(runDis);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5464", "run_dis = %f", info->runDis);
            }
            struct json_object *bedMesh = json_object_object_get(sdcard, "bed_mesh_calibate_state");
            if (bedMesh != NULL && json_object_is_type(bedMesh, json_type_boolean)) {
                info->bedMeshCalibrateState = json_object_get_boolean(bedMesh);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5470", "bed_mesh_calibate_state = %d",
                         info->bedMeshCalibrateState);
            }
            struct json_object *curPrintData = json_object_object_get(sdcard, "cur_print_data");
            if (curPrintData != NULL && json_object_is_type(curPrintData, json_type_object)) {
                logcImpl(1, "Control/GcodeCmdResAnl.c:5475", "cur_print_data = %s",
                         json_object_to_json_string(curPrintData));
                DataTrackingKey701Proc(curPrintData);
            }
        }
        struct json_object *sensor = json_object_object_get(status, "filament_switch_sensor filament_sensor");
        if (sensor != NULL && json_object_is_type(sensor, json_type_object)) {
            struct json_object *detected = json_object_object_get(sensor, "filament_detected");
            if (detected != NULL && json_object_is_type(detected, json_type_boolean)) {
                info->filamentSensorDetected = json_object_get_boolean(detected);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5487", "filament_sensor filament_detected = %d",
                         info->filamentSensorDetected);
                if (info->filamentSensorDetected)
                    MaterialDetectSetStatus(0, 0);
                else
                    MaterialDetectSetStatus(1, 0);
            }
            struct json_object *enabled = json_object_object_get(sensor, "enabled");
            if (enabled != NULL && json_object_is_type(enabled, json_type_boolean)) {
                info->filamentSensorEnabled = json_object_get_boolean(enabled);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5496", "filament_sensor enabled = %d",
                         info->filamentSensorEnabled);
                UpdataPara para = ShareStateGetUpdataPara();
                para.filamentSensorEnabled = info->filamentSensorEnabled;
                ShareStateSetUpdataPara(para);
            }
        }
        struct json_object *sensor2 = json_object_object_get(status, "filament_switch_sensor filament_sensor_2");
        if (sensor2 != NULL && json_object_is_type(sensor2, json_type_object)) {
            struct json_object *detected = json_object_object_get(sensor2, "filament_detected");
            if (detected != NULL && json_object_is_type(detected, json_type_boolean)) {
                info->filamentSensor2Detected = json_object_get_boolean(detected);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5510", "filament_sensor_2 filament_detected = %d",
                         info->filamentSensor2Detected);
                if (info->filamentSensor2Detected)
                    MaterialDetectSetStatus(0, 1);
                else
                    MaterialDetectSetStatus(1, 1);
            }
            struct json_object *enabled = json_object_object_get(sensor2, "enabled");
            if (enabled != NULL && json_object_is_type(enabled, json_type_boolean)) {
                info->filamentSensor2Enabled = json_object_get_boolean(enabled);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5519", "filament_sensor_2 enabled = %d",
                         info->filamentSensor2Enabled);
            }
        }
        struct json_object *toolhead = json_object_object_get(status, "toolhead");
        if (toolhead != NULL && json_object_is_type(toolhead, json_type_object)) {
            struct json_object *printTime = json_object_object_get(toolhead, "print_time");
            if (printTime != NULL && json_object_is_type(printTime, json_type_double))
                info->printTime = json_object_get_double(printTime);
            struct json_object *estimated = json_object_object_get(toolhead, "estimated_print_time");
            if (estimated != NULL && json_object_is_type(estimated, json_type_double))
                info->estimatedPrintTime = json_object_get_double(estimated);
            struct json_object *homedAxes = json_object_object_get(toolhead, "homed_axes");
            if (homedAxes != NULL && json_object_is_type(homedAxes, json_type_string)) {
                PrintInfoText *text = &info->homedAxes;

                text->len = json_object_get_string_len(homedAxes);
                text->text = realloc(text->text, text->len + 1);
                memset(text->text, 0, text->len + 1);
                memcpy(text->text, json_object_get_string(homedAxes), text->len);
                ShareStateAxes homed = {0};
                if (strchr(text->text, 'x') != NULL)
                    homed.x = 1;
                else
                    homed.x = 0;
                if (strchr(text->text, 'y') != NULL)
                    homed.y = 1;
                else
                    homed.y = 0;
                if (strchr(text->text, 'z') != NULL)
                    homed.z = 1;
                else
                    homed.z = 0;
                ShareStateSetHomed(homed);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5554", "homed axes; x = %d, y = %d, z = %d", homed.x, homed.y,
                         homed.z);
            }
            struct json_object *maxVelocity = json_object_object_get(toolhead, "max_velocity");
            if (maxVelocity != NULL && json_object_is_type(maxVelocity, json_type_double)) {
                info->maxVelocity = json_object_get_double(maxVelocity);
                UpdataPara para = ShareStateGetUpdataPara();
                para.maxVelocity = info->maxVelocity * 1000.0 + 0.5;
                ShareStateSetUpdataPara(para);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5563", "max velocity = %f", info->maxVelocity);
            }
            struct json_object *maxAccel = json_object_object_get(toolhead, "max_accel");
            if (maxAccel != NULL && json_object_is_type(maxAccel, json_type_double)) {
                info->maxAccel = json_object_get_double(maxAccel);
                UpdataPara para = ShareStateGetUpdataPara();
                para.maxAccel = info->maxAccel * 1000.0 + 0.5;
                ShareStateSetUpdataPara(para);
            }
            struct json_object *corner = json_object_object_get(toolhead, "square_corner_velocity");
            if (corner != NULL && json_object_is_type(corner, json_type_double)) {
                info->squareCornerVelocity = json_object_get_double(corner);
                UpdataPara para = ShareStateGetUpdataPara();
                para.squareCornerVelocity = info->squareCornerVelocity * 1000.0 + 0.5;
                ShareStateSetUpdataPara(para);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5581", "square corner velocity = %f", info->squareCornerVelocity);
            }
            struct json_object *toDecel = json_object_object_get(toolhead, "max_accel_to_decel");
            if (toDecel != NULL && json_object_is_type(toDecel, json_type_double)) {
                info->maxAccelToDecel = json_object_get_double(toDecel);
                UpdataPara para = ShareStateGetUpdataPara();
                para.maxAccelToDecel = info->maxAccelToDecel * 1000.0 + 0.5;
                ShareStateSetUpdataPara(para);
            }
        }
        struct json_object *webhooks = json_object_object_get(status, "webhooks");
        struct json_object *webhooksState;
        if (webhooks != NULL && json_object_is_type(webhooks, json_type_object) &&
            (webhooksState = json_object_object_get(webhooks, "state")) != NULL &&
            json_object_is_type(webhooksState, json_type_string)) {
            PrintInfoText *text = &info->state;
            text->len = json_object_get_string_len(webhooksState);
            text->text = realloc(text->text, text->len + 1);
            memset(text->text, 0, text->len + 1);
            memcpy(text->text, json_object_get_string(webhooksState), text->len);
            GcodeCmdResAnlKlipperState(info, webhooks);
        }
        struct json_object *heaters = json_object_object_get(status, "heaters");
        if (heaters != NULL && json_object_is_type(heaters, json_type_object)) {
            logcImpl(1, "Control/GcodeCmdResAnl.c:5613", "heaters = %s", json_object_to_json_string(heaters));
            struct json_object *bedWait = json_object_object_get(heaters, "bed_temperature_wait");
            if (bedWait != NULL && json_object_is_type(bedWait, json_type_boolean)) {
                info->bedTemperatureWait = json_object_get_boolean(bedWait);
                ShareStateSetBedTemperatureWait(info->bedTemperatureWait);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5619", "bed_temperature_wait = %d", info->bedTemperatureWait);
            }
            struct json_object *extruderWait = json_object_object_get(heaters, "extruder_temperature_wait");
            if (extruderWait != NULL && json_object_is_type(extruderWait, json_type_boolean)) {
                info->extruderTemperatureWait = json_object_get_boolean(extruderWait);
                ShareStateSetExtruderTemperatureWait(info->extruderTemperatureWait);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5626", "extruder_temperature_wait = %d",
                         info->extruderTemperatureWait);
            }
        }
        struct json_object *probe = json_object_object_get(status, "probe");
        if (probe != NULL && json_object_is_type(probe, json_type_object)) {
            logcImpl(1, "Control/GcodeCmdResAnl.c:5633", "probe = %s", json_object_to_json_string(probe));
            struct json_object *zOffset = json_object_object_get(probe, "z_offset");
            if (zOffset != NULL && json_object_is_type(zOffset, json_type_double)) {
                info->probeZOffset = json_object_get_double(zOffset);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5639", "z_offset = %f", info->probeZOffset);
                double offset = info->probeZOffset * 1000.0;
                UpdataPara para = ShareStateGetUpdataPara();
                para.axisOffset.z = offset > 0.0 ? offset + 0.5 : offset - 0.5;
                ShareStateSetUpdataPara(para);
            }
            struct json_object *lastZ = json_object_object_get(probe, "last_z_result");
            if (lastZ != NULL && json_object_is_type(lastZ, json_type_double)) {
                info->probeLastZResult = json_object_get_double(lastZ);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5651", "last_z_result = %f", info->probeLastZResult);
                double result = info->probeLastZResult;
                UpdataPara para = ShareStateGetUpdataPara();
                para.lastZResult = result;
                ShareStateSetUpdataPara(para);
            }
        }
        struct json_object *excludeObject = json_object_object_get(status, "exclude_object");
        if (excludeObject != NULL && json_object_is_type(excludeObject, json_type_object)) {
            char saved[0x100000] = {0};
            struct json_object *merged;
            int hasObjects;

            ControllerReadObjectShm(saved, sizeof(saved));
            merged = json_tokener_parse(saved);
            if (merged == NULL)
                merged = json_object_new_object();
            hasObjects = 0;
            json_object_object_foreach(excludeObject, key, val)
            {
                json_object_object_add(merged, key, val);
                json_object_get(val);
                if (strcmp("objects", key) == 0)
                    hasObjects = 1;
            }
            const char *text = json_object_to_json_string(merged);
            ControllerWriteObjectShm((char *)text, strlen(text));
            json_object_put(merged);
            MsgFrame frame;
            memset(&frame, 0, sizeof(frame));
            frame.mtype = 1;
            frame.origin = MSG_ORIGIN_CONTROLLER;
            frame.cmd = 5023;
            frame.len = 1;
            frame.data[0] = *(hasObjects ? "1" : "0");
            size_t size = 0x11;
            MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
            MSG_SEND(MSG_ORIGIN_APP, frame, size);
            MSG_SEND(MSG_ORIGIN_WEB, frame, size);
        }
        struct json_object *zAlign = SystemCmdJsonGet(status, "z_align", json_type_object);
        if (zAlign != NULL) {
            logcImpl(1, "Control/GcodeCmdResAnl.c:5694", "z_align = %s", json_object_to_json_string(zAlign));
            struct json_object *pins = SystemCmdJsonGet(zAlign, "endstop_pin_status", json_type_array);
            if (pins != NULL) {
                int i;

                for (i = 0; (size_t)i < json_object_array_length(pins); i++) {
                    struct json_object *pin = json_object_array_get_idx(pins, i);
                    ShareStateSetZEndstopPin(json_object_get_int(pin), i);
                }
            }
        }
        struct json_object *qmode = json_object_object_get(status, "gcode_macro Qmode");
        struct json_object *qmodeFlag;
        if (qmode != NULL && json_object_is_type(qmode, json_type_object) &&
            (qmodeFlag = json_object_object_get(qmode, "flag")) != NULL &&
            json_object_is_type(qmodeFlag, json_type_int)) {
            info->qmodeFlag = json_object_get_int(qmodeFlag);
            logcImpl(1, "Control/GcodeCmdResAnl.c:5713", "gcode_macro Qmode flag = %d", info->qmodeFlag);
            ShareStateSetQmodeFlag(info->qmodeFlag);
        }
        struct json_object *printerParam = json_object_object_get(status, "gcode_macro PRINTER_PARAM");
        if (printerParam != NULL && json_object_is_type(printerParam, json_type_object)) {
            struct json_object *fan0Min = json_object_object_get(printerParam, "fan0_min");
            if (fan0Min != NULL && json_object_is_type(fan0Min, json_type_int)) {
                info->printerParam.fan0Min = json_object_get_int(fan0Min);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5725", "gcode macro printer param fan0 min = %d",
                         info->printerParam.fan0Min);
            }
            struct json_object *fan1Min = json_object_object_get(printerParam, "fan1_min");
            if (fan1Min != NULL && json_object_is_type(fan1Min, json_type_int)) {
                info->printerParam.fan1Min = json_object_get_int(fan1Min);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5731", "gcode macro printer param fan1 min = %d",
                         info->printerParam.fan1Min);
            }
            struct json_object *fan2Min = json_object_object_get(printerParam, "fan2_min");
            if (fan2Min != NULL && json_object_is_type(fan2Min, json_type_int)) {
                info->printerParam.fan2Min = json_object_get_int(fan2Min);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5737", "gcode macro printer param fan2 min = %d",
                         info->printerParam.fan2Min);
            }
            struct json_object *camOffTemp = json_object_object_get(printerParam, "cam_off_temp");
            if (camOffTemp != NULL && json_object_is_type(camOffTemp, json_type_int)) {
                info->printerParam.camOffTemp = json_object_get_int(camOffTemp);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5743", "gcode macro printer param cam off temp = %d",
                         info->printerParam.camOffTemp);
            }
            struct json_object *steadyTemp = SystemCmdJsonGet(printerParam, "bed_steady_temp", json_type_array);
            struct json_object *steadyTime = SystemCmdJsonGet(printerParam, "bed_steady_time", json_type_array);
            if (steadyTemp != NULL && steadyTime != NULL) {
                int count = json_object_array_length(steadyTemp);
                if (json_object_array_length(steadyTime) == (size_t)count) {
                    int max = 10;
                    int j;

                    count = count < max ? count : max;
                    info->printerParam.bedSteadyCount = count;
                    for (j = 0; j < count; j++) {
                        int temp = json_object_get_int(json_object_array_get_idx(steadyTemp, j));
                        int time = json_object_get_int(json_object_array_get_idx(steadyTime, j));
                        logcImpl(1, "Control/GcodeCmdResAnl.c:5761", "bed_steady_temp = %d, bed_steady_time = %d", temp,
                                 time);
                        info->printerParam.bedSteadyTemp[j] = temp;
                        info->printerParam.bedSteadyTime[j] = time;
                    }
                } else {
                    logcImpl(2, "Control/GcodeCmdResAnl.c:5768", "get bed steady para fail\n\n");
                    info->printerParam.bedSteadyCount = 0;
                }
            }
        }
        struct json_object *box = json_object_object_get(status, "box");
        if (box != NULL && json_object_is_type(box, json_type_object)) {
            logcImpl(1, "Control/GcodeCmdResAnl.c:5780", "boxParam : %s\n", json_object_to_json_string(box));
            multicolor_add_task("box", box);
        }
        struct json_object *rack = json_object_object_get(status, "filament_rack");
        if (rack != NULL && json_object_is_type(rack, json_type_object))
            multicolor_add_task("rack", rack);
        struct json_object *beltX = json_object_object_get(status, "belt_mdl mdlx");
        if (beltX != NULL && json_object_is_type(beltX, json_type_object)) {
            logcImpl(1, "Control/GcodeCmdResAnl.c:5796", "beltMdlx = %s", json_object_to_json_string(beltX));
            struct json_object *tension = json_object_object_get(beltX, "tension");
            if (tension != NULL && json_object_is_type(tension, json_type_double)) {
                info->beltMdlxTension = json_object_get_int(tension);
                int value = info->beltMdlxTension;
                ShareStateSetBeltCurTension(value, 0);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5803", "belt_mdl mdlx tension = %d", value);
            }
        }
        struct json_object *beltY = json_object_object_get(status, "belt_mdl mdly");
        if (beltY != NULL && json_object_is_type(beltY, json_type_object)) {
            logcImpl(1, "Control/GcodeCmdResAnl.c:5810", "beltMdly = %s", json_object_to_json_string(beltY));
            struct json_object *tension = json_object_object_get(beltY, "tension");
            if (tension != NULL && json_object_is_type(tension, json_type_double)) {
                info->beltMdlyTension = json_object_get_int(tension);
                int value = info->beltMdlyTension;
                ShareStateSetBeltCurTension(value, 1);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5817", "belt_mdl mdly tension = %d", value);
            }
        }
        struct json_object *motorControl = json_object_object_get(status, "motor_control");
        if (motorControl != NULL && json_object_is_type(motorControl, json_type_object)) {
            logcImpl(1, "Control/GcodeCmdResAnl.c:5824", "motor_control = %s",
                     json_object_to_json_string(motorControl));
            struct json_object *motorReady = SystemCmdJsonGet(motorControl, "motor_ready", json_type_boolean);
            if (motorReady != NULL) {
                info->motorReady = json_object_get_boolean(motorReady);
                ShareStateSetMotorReady(info->motorReady);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5830", "motor_ready = %d", info->motorReady);
                DataTrackingClearMotorCache();
                DataTrackingRequestMotorUuid();
                DataTrackingRequestMotorParam();
            }
            struct json_object *cut = json_object_object_get(motorControl, "cut");
            if (cut != NULL && json_object_is_type(cut, json_type_object)) {
                struct json_object *cutState = json_object_object_get(cut, "state");
                if (cutState != NULL && json_object_is_type(cutState, json_type_boolean)) {
                    info->cutState = json_object_get_boolean(cutState);
                    ShareStateSetCutState(info->cutState);
                    logcImpl(1, "Control/GcodeCmdResAnl.c:5848", "cut_state = %d", info->cutState);
                }
                struct json_object *posX = json_object_object_get(cut, "pos_x");
                if (posX != NULL && json_object_is_type(posX, json_type_double)) {
                    info->cutPosX = json_object_get_double(posX);
                    ShareStateSetCutPosX(info->cutPosX);
                    logcImpl(1, "Control/GcodeCmdResAnl.c:5856", "cut_pos_x = %f", info->cutPosX);
                }
            }
        }
        struct json_object *twist = SystemCmdJsonGet(status, "axis_twist_compensation", json_type_object);
        if (twist != NULL) {
            logcImpl(1, "Control/GcodeCmdResAnl.c:5864", "axis_twist_compensation = %s",
                     json_object_to_json_string(twist));
            struct json_object *onTurb = SystemCmdJsonGet(twist, "on_turb", json_type_boolean);
            if (onTurb != NULL) {
                info->onTurb = json_object_get_boolean(onTurb);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5869", "on_turb = %d", info->onTurb);
            }
            struct json_object *presState = SystemCmdJsonGet(twist, "pres_state", json_type_boolean);
            if (presState != NULL) {
                info->presState = json_object_get_boolean(presState);
                logcImpl(1, "Control/GcodeCmdResAnl.c:5875", "pres_state = %d", info->presState);
                ShareStateSetPresState(info->presState);
            }
            struct json_object *presData = SystemCmdJsonGet(twist, "pres_data", json_type_array);
            if (presData != NULL) {
                const char *text = json_object_to_json_string(presData);
                ShareStateSetPresData((char *)text);
            }
        }
        struct json_object *maintenance = json_object_object_get(status, "gcode_macro MAINTENANCE_ITEM");
        if (maintenance != NULL && json_object_is_type(maintenance, json_type_object)) {
            char saved[0x100000] = {0};
            struct json_object *merged;

            ControllerReadMaintainShm(saved, sizeof(saved));
            merged = json_tokener_parse(saved);
            if (merged == NULL)
                merged = json_object_new_object();
            json_object_object_foreach(maintenance, key, val)
            {
                json_object_object_add(merged, key, val);
                json_object_get(val);
            }
            const char *text = json_object_to_json_string(merged);
            ControllerWriteMaintainShm((char *)text, strlen(text));
            json_object_put(merged);
            MsgFrame frame;
            memset(&frame, 0, sizeof(frame));
            frame.mtype = 1;
            frame.origin = MSG_ORIGIN_CONTROLLER;
            frame.cmd = 5024;
            frame.len = 0;
            size_t size = 0x10;
            MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
            MSG_SEND(MSG_ORIGIN_APP, frame, size);
            MSG_SEND(MSG_ORIGIN_WEB, frame, size);
        }
        GcodeCmdResAnlUpdatePrintEstimate(*info);
    }
    struct json_object *eventtime = json_object_object_get(params, "eventtime");
    if (eventtime != NULL && json_object_is_type(eventtime, json_type_double))
        info->eventtime = json_object_get_double(eventtime);
    return 0;
}

KLIPPER_ANSWER(KlipperInfo)
{
    struct json_object *result;
    struct json_object *klipperPath;
    struct json_object *configFile;
    struct json_object *softwareVersion;
    struct json_object *hostname;
    struct json_object *cpuInfo;
    struct json_object *pythonPath;
    struct json_object *logFile;
    struct json_object *stateItem;
    const char *state;
    PrintInfo *info;
    PrintInfoText *text;

    result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        return -1;
    klipperPath = json_object_object_get(result, "klipper_path");
    if (klipperPath != NULL && json_object_is_type(klipperPath, json_type_string))
        logcImpl(1, "Control/GcodeCmdResAnl.c:5946", "klipper_path = %s",
                 json_object_to_json_string_ext(klipperPath, JSON_C_TO_STRING_NOSLASHESCAPE));
    configFile = json_object_object_get(result, "config_file");
    if (configFile != NULL && json_object_is_type(configFile, json_type_string))
        logcImpl(1, "Control/GcodeCmdResAnl.c:5952", "config_file = %s",
                 json_object_to_json_string_ext(configFile, JSON_C_TO_STRING_NOSLASHESCAPE));
    softwareVersion = json_object_object_get(result, "software_version");
    if (softwareVersion != NULL && json_object_is_type(softwareVersion, json_type_string))
        logcImpl(1, "Control/GcodeCmdResAnl.c:5958", "software_version = %s",
                 json_object_to_json_string_ext(softwareVersion, JSON_C_TO_STRING_NOSLASHESCAPE));
    hostname = json_object_object_get(result, "hostname");
    if (hostname != NULL && json_object_is_type(hostname, json_type_string))
        logcImpl(1, "Control/GcodeCmdResAnl.c:5964", "hostname = %s",
                 json_object_to_json_string_ext(hostname, JSON_C_TO_STRING_NOSLASHESCAPE));
    cpuInfo = json_object_object_get(result, "cpu_info");
    if (cpuInfo != NULL && json_object_is_type(cpuInfo, json_type_string))
        logcImpl(1, "Control/GcodeCmdResAnl.c:5970", "cpu_info = %s",
                 json_object_to_json_string_ext(cpuInfo, JSON_C_TO_STRING_NOSLASHESCAPE));
    pythonPath = json_object_object_get(result, "python_path");
    if (pythonPath != NULL && json_object_is_type(pythonPath, json_type_string))
        logcImpl(1, "Control/GcodeCmdResAnl.c:5976", "python_path = %s",
                 json_object_to_json_string_ext(pythonPath, JSON_C_TO_STRING_NOSLASHESCAPE));
    logFile = json_object_object_get(result, "log_file");
    if (logFile != NULL && json_object_is_type(logFile, json_type_string))
        logcImpl(1, "Control/GcodeCmdResAnl.c:5982", "log_file = %s",
                 json_object_to_json_string_ext(logFile, JSON_C_TO_STRING_NOSLASHESCAPE));
    stateItem = json_object_object_get(result, "state");
    if (stateItem != NULL && json_object_is_type(stateItem, json_type_string)) {
        state = json_object_get_string(stateItem);
        logcImpl(1, "Control/GcodeCmdResAnl.c:5989", "state = %s", state);
        info = ShareStateGetPrintInfo();
        text = &info->state;
        text->len = json_object_get_string_len(stateItem);
        text->text = realloc(text->text, text->len + 1);
        memset(text->text, 0, text->len + 1);
        memcpy(text->text, state, text->len);
        GcodeCmdResAnlKlipperState(info, result);
    }
    return 0;
}

KLIPPER_ANSWER(KlipperShakehands)
{
    struct json_object *result;

    logcImpl(1, "Control/GcodeCmdResAnl.c:6012", "handshake result = %s\n", json_object_to_json_string(reply));
    result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        return -1;
    PrintControlFlushRequests();
    AppFuncModuleReset();
    KlipperInfo(request, reply);
    if (GcodeCmdResAnlGetQueryConfigfile()) {
        logcImpl(1, "Control/GcodeCmdResAnl.c:6026", "klipper ready handshake success\n");
        AppPrintQueryConfigfile();
    }
    if (strcmp(ShareStateGetPrintInfo()->state.text, "ready") == 0) {
        AppPrintStartupBatch();
        ShareStateSetKlipperReady(1);
    }
    return 0;
}

KLIPPER_ANSWER(KlipperObjectsList)
{
    UpdataPara para;
    struct json_object *result;
    struct json_object *objects;
    struct json_object *subscribe;
    struct json_object *object;
    struct json_object *responseTemplate;
    struct json_object *params;
    const char *objectName;
    const char *macroName;
    int i;

    result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        return -1;
    objects = json_object_object_get(result, "objects");
    if (objects != NULL && json_object_is_type(objects, json_type_array)) {
        GcodeMacroList gcodeMacro = {0};

        subscribe = json_object_new_object();
        for (i = 0; (size_t)i < json_object_array_length(objects); i++) {
            object = json_object_array_get_idx(objects, i);
            if (object != NULL && json_object_is_type(object, json_type_string)) {
                objectName = json_object_get_string(object);
                logcImpl(1, "Control/GcodeCmdResAnl.c:6067", "objectName = %s", objectName);
                if (strstr(objectName, "gcode_macro ") != NULL) {
                    if (gcodeMacro.size >= 200) {
                        logcImpl(2, "Control/GcodeCmdResAnl.c:6073",
                                 "The number of gcode macro definitions exceeds the upper limit\n");
                    } else {
                        macroName = objectName + strlen("gcode_macro ");
                        /* As in stock, the length is not checked. */
                        memcpy(gcodeMacro.name[gcodeMacro.size++], macroName, strlen(macroName));
                    }
                }
                if (strstr(objectName, "menu") == NULL)
                    json_object_object_add(subscribe, objectName, NULL);
            }
        }
        logcImpl(1, "Control/GcodeCmdResAnl.c:6086", "gcode macro size = %d", gcodeMacro.size);
        responseTemplate = json_object_new_object();
        json_object_object_add(responseTemplate, "method", json_object_new_string("process_status_update"));
        params = json_object_new_object();
        json_object_object_add(params, "objects", subscribe);
        json_object_object_add(params, "response_template", responseTemplate);
        PrintControlQueueRequest("objects/subscribe", params, 2009, 0);
        para = ShareStateGetUpdataPara();
        para.gcodeMacro = gcodeMacro;
        ShareStateSetUpdataPara(para);
    }
    return 0;
}

KLIPPER_ANSWER(KlipperPrintStats)
{
    struct json_object *result;

    result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        return -1;
    GcodeCmdResAnlProcessStatusUpdate(result);
    return 0;
}

KLIPPER_ANSWER(KlipperConfigfile)
{
    struct json_object *result;

    result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        return -1;
    ConfigAnlParseConfigfile(result);
    GcodeCmdResAnlSetQueryConfigfile(false);
    return 0;
}

KLIPPER_ANSWER(KlipperStartPrint)
{
    struct json_object *result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object)) {
        AppPrintSetDevState(4);
        AppPrintSetDevMode(0);
        MsgFrame frame;
        MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_CONTROLLER, 6024);
        size_t size = 16;
        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
        return -1;
    }
    logcImpl(1, "Control/GcodeCmdResAnl.c:6162", "start print file result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6001, "Control/GcodeCmdResAnl.c:6169");
    return 0;
}

KLIPPER_ANSWER(KlipperPausePrint)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6186", "pause print file result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6007, "Control/GcodeCmdResAnl.c:6193");
    return 0;
}

KLIPPER_ANSWER(KlipperResumePrint)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6210", "resume print file result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6009, "Control/GcodeCmdResAnl.c:6217");
    return 0;
}

KLIPPER_ANSWER(KlipperStopPrint)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6234", "stop print file result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6011, "Control/GcodeCmdResAnl.c:6241");
    return 0;
}

KLIPPER_ANSWER(KlipperEndPrintPoint)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6258", "end print point result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6103, "Control/GcodeCmdResAnl.c:6265");
    return 0;
}

KLIPPER_ANSWER(KlipperGsensorExist)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6282", "get gsensor exist result = %s", json_object_to_json_string(result));
    MultiGsensor res = MULTI_GSENSOR__INIT;
    struct json_object *exists = SystemCmdJsonGet(result, "adxl345_is_exist", json_type_boolean);
    struct json_object *nameItem = SystemCmdJsonGet(result, "name", json_type_string);
    if (exists != NULL && nameItem != NULL) {
        const char *name = json_object_get_string(nameItem);
        if (strcmp(name, "x") == 0) {
            res.has_multi_gsensor_x = 1;
            res.multi_gsensor_x = json_object_get_boolean(exists);
        } else if (strcmp(name, "y") == 0) {
            res.has_multi_gsensor_y = 1;
            res.multi_gsensor_y = json_object_get_boolean(exists);
        } else {
            res.has_multi_gsensor_all = 1;
            res.multi_gsensor_all = json_object_get_boolean(exists);
        }
    } else if (exists != NULL) {
        res.has_multi_gsensor_all = 1;
        res.multi_gsensor_all = json_object_get_boolean(exists);
    }
    unsigned char packed[MSG_FRAME_DATA] = {0};
    size_t packedLen = multi_gsensor__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6146, packed, packedLen);
    size_t size = packedLen + 16;
    MSG_REPLY(request->origin, frame, size, "Control/GcodeCmdResAnl.c:6312");
    return 0;
}

KLIPPER_ANSWER(KlipperBoxSensors)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6329", "get box sensors result = %s", json_object_to_json_string(result));
    MutableTypeData res = MUTABLE_TYPE_DATA__INIT;
    res.has_bytes_v = 1;
    res.bytes_v.data = (uint8_t *)json_object_to_json_string(result);
    res.bytes_v.len = strlen((char *)res.bytes_v.data);
    unsigned char packed[MSG_FRAME_DATA] = {0};
    size_t packedLen = mutable_type_data__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6148, packed, packedLen);
    size_t size = packedLen + 16;
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    return 0;
}

KLIPPER_ANSWER(KlipperExcludeObject)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6355", "set exclide object result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6105, "Control/GcodeCmdResAnl.c:6362");
    return 0;
}

KLIPPER_ANSWER(KlipperMaintainPara)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6379", "set maintain para result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6107, "Control/GcodeCmdResAnl.c:6386");
    return 0;
}

KLIPPER_ANSWER(KlipperHardwareConfig)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6403", "set hardware config result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6109, "Control/GcodeCmdResAnl.c:6410");
    return 0;
}

KLIPPER_ANSWER(KlipperMeshInfo)
{
    NEED_RESULT;
    const char *mesh = json_object_to_json_string_ext(result, JSON_C_TO_STRING_PLAIN);
    logcImpl(1, "Control/GcodeCmdResAnl.c:6428", "meshInfoStr size = %d ,= %s", strlen(mesh), mesh);
    KEEP_MESH(mesh);
    return 0;
}

KLIPPER_ANSWER(KlipperUpdateMesh)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6451", "set exclide object result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6113, "Control/GcodeCmdResAnl.c:6458");
    const char *mesh = json_object_to_json_string_ext(result, JSON_C_TO_STRING_PLAIN);
    logcImpl(1, "Control/GcodeCmdResAnl.c:6462", "meshInfoStr = %s", mesh);
    KEEP_MESH(mesh);
    return 0;
}

KLIPPER_ANSWER(KlipperPrintFirstLayer)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6485", "print first layer result");
    LOG_REPLY(result, "Control/GcodeCmdResAnl.c:6486");
    return 0;
}

KLIPPER_ANSWER(KlipperCheckContinuePrint)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6502", "check Continue Print result");
    LOG_REPLY(result, "Control/GcodeCmdResAnl.c:6503");
    struct json_object *fileState = json_object_object_get(result, "file_state");
    struct json_object *eepromState = json_object_object_get(result, "eeprom_state");
    if (fileState != NULL && json_object_is_type(fileState, json_type_boolean) && eepromState != NULL &&
        json_object_is_type(eepromState, json_type_boolean) && json_object_get_boolean(fileState) &&
        json_object_get_boolean(eepromState))
        AppPrintReportPowerLoss();
    GcodeCmdResAnlSetPowerLossCheck(false);
    return 0;
}

KLIPPER_ANSWER(KlipperCancelContinuePrint)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6532", "Cancel Continue Print result");
    return 0;
}

KLIPPER_ANSWER(KlipperStopTempHeating)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6548", "stop temp heating result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6041, "Control/GcodeCmdResAnl.c:6555");
    return 0;
}

KLIPPER_ANSWER(KlipperReturnHome)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:6568", "device return home result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    struct json_object *result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        res.result = 0;
    else
        res.result = 1;
    ShareStateSetDeviceStatus(0);
    ANSWER(request->origin, 6013, "Control/GcodeCmdResAnl.c:6581");
    return 0;
}

KLIPPER_ANSWER(KlipperControlXyzMove)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:6594", "control xyz move result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    struct json_object *result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        res.result = 0;
    else
        res.result = 1;
    ANSWER(request->origin, 6015, "Control/GcodeCmdResAnl.c:6605");
    return 0;
}

KLIPPER_ANSWER(KlipperAssistLevelMove)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:6618", "assist level move result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    struct json_object *result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        res.result = 0;
    else
        res.result = 1;
    ANSWER(request->origin, 6017, "Control/GcodeCmdResAnl.c:6629");
    return 0;
}

KLIPPER_ANSWER(KlipperSetAxisRecoup)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6646", "set Axis Recoup result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6043, "Control/GcodeCmdResAnl.c:6653");
    return 0;
}

KLIPPER_ANSWER(KlipperSetHomeOffset)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6670", "set Home Offset result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6079, "Control/GcodeCmdResAnl.c:6677");
    return 0;
}

KLIPPER_ANSWER(KlipperMotorLock)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6694", "motor lock result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6031, "Control/GcodeCmdResAnl.c:6701");
    return 0;
}

KLIPPER_ANSWER(KlipperMotorUnlock)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6718", "motor unlock result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6033, "Control/GcodeCmdResAnl.c:6725");
    return 0;
}

KLIPPER_ANSWER(KlipperSetNozzleTemp)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6742", "Set Nozzle Temp result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6045, "Control/GcodeCmdResAnl.c:6749");
    return 0;
}

KLIPPER_ANSWER(KlipperSetBedTemp)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6766", "Set Bed Temp result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6047, "Control/GcodeCmdResAnl.c:6773");
    return 0;
}

KLIPPER_ANSWER(KlipperOpenFan)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6790", "Contol Open Fan result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6019, "Control/GcodeCmdResAnl.c:6797");
    return 0;
}

KLIPPER_ANSWER(KlipperStopFan)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6814", "Contol Stop Fan result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6021, "Control/GcodeCmdResAnl.c:6821");
    return 0;
}

KLIPPER_ANSWER(KlipperLightValue)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6838", "Contol light value result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6023, "Control/GcodeCmdResAnl.c:6845");
    return 0;
}

KLIPPER_ANSWER(KlipperStopAllHeating)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6862", "Contol Stop All Heating result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6025, "Control/GcodeCmdResAnl.c:6869");
    return 0;
}

KLIPPER_ANSWER(KlipperAbsolutePositioning)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6886", "Absolute Positioning result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6035, "Control/GcodeCmdResAnl.c:6893");
    return 0;
}

KLIPPER_ANSWER(KlipperRelativePositioning)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6910", "Relative Positioning result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6037, "Control/GcodeCmdResAnl.c:6917");
    return 0;
}

KLIPPER_ANSWER(KlipperAutoLevelEnd)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:6930", "device auto level end");
    struct json_object *result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object)) {
        ShareStateSetAutoLevelProgress(-1);
        GcodeCmdResAnlAnswerAutoLevel(0);
    } else {
        ShareStateSetAutoLevelProgress(100);
        GcodeCmdResAnlAnswerAutoLevel(1);
    }
    ShareStateSetDeviceStatus(0);
    struct json_object *params = json_object_new_object();
    PrintControlQueueRequest("get_mesh", params, 2027, 0);
    return 0;
}

KLIPPER_ANSWER(KlipperSetHotendPid)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6961", "Set Hotend Temp Pid result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6049, "Control/GcodeCmdResAnl.c:6968");
    return 0;
}

KLIPPER_ANSWER(KlipperSetBedPid)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:6985", "Set Bed Temp Pid result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6051, "Control/GcodeCmdResAnl.c:6992");
    return 0;
}

KLIPPER_ANSWER(KlipperResetDevice)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7008", "Control Device Reset result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6039, "Control/GcodeCmdResAnl.c:7015");
    return 0;
}

KLIPPER_ANSWER(KlipperSetMaxAcceleration)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7032", "Set Max Acceleration result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6059, "Control/GcodeCmdResAnl.c:7039");
    return 0;
}

KLIPPER_ANSWER(KlipperSetMaxSpeed)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7056", "Set Max Speed result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6061, "Control/GcodeCmdResAnl.c:7063");
    return 0;
}

KLIPPER_ANSWER(KlipperSetMaxJerk)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7080", "Set Max Jerk result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6063, "Control/GcodeCmdResAnl.c:7087");
    return 0;
}

KLIPPER_ANSWER(KlipperSetMaxCorner)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7104", "Set Max Corner result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6065, "Control/GcodeCmdResAnl.c:7111");
    return 0;
}

KLIPPER_ANSWER(KlipperSetPressureAdvance)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7128", "Set Pressure Advance result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6067, "Control/GcodeCmdResAnl.c:7135");
    return 0;
}

KLIPPER_ANSWER(KlipperSetSmoothTime)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7152", "Set Smooth Time result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6069, "Control/GcodeCmdResAnl.c:7159");
    return 0;
}

KLIPPER_ANSWER(KlipperEnablePressureAdvance)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7176", "Enable Pressure Advance result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6071, "Control/GcodeCmdResAnl.c:7183");
    return 0;
}

KLIPPER_ANSWER(KlipperResetDeviceSave)
{
    NEED_RESULT;
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_CONTROLLER, 5003);
    size_t size = 16;
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    return 0;
}

KLIPPER_ANSWER(KlipperSetMaterialDetect)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7217", "Set Material Delect result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6073, "Control/GcodeCmdResAnl.c:7224");
    return 0;
}

KLIPPER_ANSWER(KlipperSetPowerLossSwitch)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7241", "Set Power loss sw result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6075, "Control/GcodeCmdResAnl.c:7248");
    return 0;
}

KLIPPER_ANSWER(KlipperSetPrintSpeed)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7265", "Set Print Speed result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6053, "Control/GcodeCmdResAnl.c:7272");
    return 0;
}

KLIPPER_ANSWER(KlipperSetPrintFlow)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7289", "Set Print flow result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6055, "Control/GcodeCmdResAnl.c:7296");
    return 0;
}

KLIPPER_ANSWER(KlipperSetCrTouch)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7313", "Set Cr Touch result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6077, "Control/GcodeCmdResAnl.c:7320");
    return 0;
}

KLIPPER_ANSWER(KlipperRunGcodeMacro)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7337", "run gcode macro result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6085, "Control/GcodeCmdResAnl.c:7344");
    return 0;
}

KLIPPER_ANSWER(KlipperSetConsoleControl)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7361", "set console control result");
    LOG_REPLY(result, "Control/GcodeCmdResAnl.c:7362");
    return 0;
}

KLIPPER_ANSWER(KlipperHotendAutoPid)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:7374", "hotend auto pid result");
    struct json_object *result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object)) {
        ShareStateSetAutoPidProgress(-1);
    } else {
        logcImpl(1, "Control/GcodeCmdResAnl.c:7381", "hotend auto pid end, p = %d, i = %d, d = %d\n",
                 curAutoPidResult.p, curAutoPidResult.i, curAutoPidResult.d);
        ShareStateSetAutoPidProgress(100);
        PidInfo pid = PID_INFO__INIT;
        pid.p = curAutoPidResult.p;
        pid.i = curAutoPidResult.i;
        pid.d = curAutoPidResult.d;
        AutoPidResult res = AUTO_PID_RESULT__INIT;
        res.hotend = &pid;
        SHOW_PID_RESULT;
    }
    ShareStateSetDeviceStatus(0);
    ClearPidResult();
    return 0;
}

KLIPPER_ANSWER(KlipperBedAutoPid)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:7413", "hotbed auto pid result");
    struct json_object *result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object)) {
        ShareStateSetAutoPidProgress(-1);
    } else {
        logcImpl(1, "Control/GcodeCmdResAnl.c:7420", "hotbed auto pid end, p = %d, i = %d, d = %d\n",
                 curAutoPidResult.p, curAutoPidResult.i, curAutoPidResult.d);
        ShareStateSetAutoPidProgress(100);
        PidInfo pid = PID_INFO__INIT;
        pid.p = curAutoPidResult.p;
        pid.i = curAutoPidResult.i;
        pid.d = curAutoPidResult.d;
        AutoPidResult res = AUTO_PID_RESULT__INIT;
        res.hotbed = &pid;
        SHOW_PID_RESULT;
    }
    ShareStateSetDeviceStatus(0);
    ClearPidResult();
    return 0;
}

KLIPPER_ANSWER(KlipperSaveConfig)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7456", "Set Print save config result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6081, "Control/GcodeCmdResAnl.c:7463");
    return 0;
}

KLIPPER_ANSWER(KlipperListEndpoints)
{
    struct json_object *result;

    result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        return -1;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7480", "resObj = %s",
             json_object_to_json_string_ext(result, JSON_C_TO_STRING_NOSLASHESCAPE));
    return 0;
}

KLIPPER_ANSWER(KlipperSubscribe)
{
    struct json_object *result;
    struct json_object *params;

    result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        return -1;
    GcodeCmdResAnlProcessStatusUpdate(result);
    if (GcodeCmdResAnlGetPowerLossCheck()) {
        logcImpl(1, "Control/GcodeCmdResAnl.c:7501", "get power loss info");
        PowerLossPrefer powerLoss = POWER_LOSS_PREFER__INIT;

        SaveFileGetPowerLossPrefer(&powerLoss);
        if (powerLoss.sw != 0 && ShareStateGetDeviceState().klipperPrint == 5) {
            params = json_object_new_object();
            PrintControlQueueRequest("pause_resume/check_continue_print_state", params, 1007, 20);
        } else {
            logcImpl(2, "Control/GcodeCmdResAnl.c:7511", "powerLoss.sw = %d, klipperPrint = %d", powerLoss.sw,
                     ShareStateGetDeviceState().klipperPrint);
            GcodeCmdResAnlSetPowerLossCheck(false);
        }
    }
    return 0;
}

KLIPPER_ANSWER(KlipperRegisterRemoteMethod)
{
    struct json_object *result;

    result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        return -1;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7530", "resObj = %s",
             json_object_to_json_string_ext(result, JSON_C_TO_STRING_NOSLASHESCAPE));
    return 0;
}

KLIPPER_ANSWER(KlipperRestartKlipper)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7546", "restart klipper result");
    LOG_REPLY(result, "Control/GcodeCmdResAnl.c:7547");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6089, "Control/GcodeCmdResAnl.c:7554");
    return 0;
}

KLIPPER_ANSWER(KlipperFirmwareRestart)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7571", "firmware restart result");
    LOG_REPLY(result, "Control/GcodeCmdResAnl.c:7572");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6091, "Control/GcodeCmdResAnl.c:7579");
    usleep(500000);
    char output[1024] = {0};
    if (!SystemCmdGetOutput(FileManagerGetKlipperRestartCmd(), output, sizeof(output)))
        logcImpl(2, "Control/GcodeCmdResAnl.c:7586", "system fail! res = %s\n", output);
    GcodeCmdResAnlEndDevState();
    AppPrintSetDevMode(0);
    ShareStateSetDeviceStatus(0);
    SocketKlipperDisconnect();
    return 0;
}

KLIPPER_ANSWER(KlipperResonanceTest)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:7606", "resonance test result");
    LOG_REPLY(reply, "Control/GcodeCmdResAnl.c:7607");
    struct json_object *result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        GcodeCmdResAnlAnswerResonance(0);
    else
        GcodeCmdResAnlAnswerResonance(1);
    ShareStateSetDeviceStatus(0);
    return 0;
}

KLIPPER_ANSWER(KlipperBeltTension)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:7631", "belt tension result");
    LOG_REPLY(reply, "Control/GcodeCmdResAnl.c:7632");
    struct json_object *result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        GcodeCmdResAnlAnswerBeltTension(0);
    else
        GcodeCmdResAnlAnswerBeltTension(1);
    ShareStateSetDeviceStatus(0);
    return 0;
}

KLIPPER_ANSWER(KlipperCutterCalibrate)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:7656", "cutter calibrate result");
    LOG_REPLY(reply, "Control/GcodeCmdResAnl.c:7657");
    struct json_object *result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        GcodeCmdResAnlAnswerCutter(0);
    else
        GcodeCmdResAnlAnswerCutter(1);
    ShareStateSetDeviceStatus(0);
    return 0;
}

KLIPPER_ANSWER(KlipperDoubleZCalibrate)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:7681", "double z calibrate result");
    LOG_REPLY(reply, "Control/GcodeCmdResAnl.c:7682");
    struct json_object *result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        GcodeCmdResAnlAnswerZCalibrate(0);
    else
        GcodeCmdResAnlAnswerZCalibrate(1);
    ShareStateSetDeviceStatus(0);
    return 0;
}

KLIPPER_ANSWER(KlipperMotorError)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:7700", "moto error result");
    LOG_REPLY(reply, "Control/GcodeCmdResAnl.c:7701");
    struct json_object *result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        logcImpl(1, "Control/GcodeCmdResAnl.c:7706", "moto error result is null");
    else
        DataTrackingKey710(result);
    return 0;
}

KLIPPER_ANSWER(KlipperMotorModify)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:7716", "moto modify result");
    LOG_REPLY(reply, "Control/GcodeCmdResAnl.c:7717");
    struct json_object *result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        logcImpl(1, "Control/GcodeCmdResAnl.c:7722", "moto error result is null");
    else
        DataTrackingUpdataKey713(result);
    logcImpl(1, "Control/GcodeCmdResAnl.c:7727", "moto modify result end");
    return 0;
}

KLIPPER_ANSWER(KlipperMotorDevUuid)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:7733", "moto dev uuid result");
    LOG_REPLY(reply, "Control/GcodeCmdResAnl.c:7734");
    struct json_object *result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        logcImpl(1, "Control/GcodeCmdResAnl.c:7737", "moto dev uuid result is null");
    else
        DataTrackingUpdataKey713(result);
    logcImpl(1, "Control/GcodeCmdResAnl.c:7742", "moto dev uuid result end");
    return 0;
}

KLIPPER_ANSWER(KlipperRetryMaterialBox)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:7753", "retry material box result");
    LOG_REPLY(reply, "Control/GcodeCmdResAnl.c:7754");
    struct json_object *result = json_object_object_get(reply, "result");
    if (result == NULL || !json_object_is_type(result, json_type_object))
        GcodeCmdResAnlAnswerBoxRetry(0);
    else
        GcodeCmdResAnlAnswerBoxRetry(1);
    return 0;
}

KLIPPER_ANSWER(KlipperClearMaterialBox)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7780", "clear material box result");
    LOG_REPLY(result, "Control/GcodeCmdResAnl.c:7781");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6129, "Control/GcodeCmdResAnl.c:7788");
    return 0;
}

KLIPPER_ANSWER(KlipperRetryMotor)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7805", "retry motor result");
    LOG_REPLY(result, "Control/GcodeCmdResAnl.c:7806");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6131, "Control/GcodeCmdResAnl.c:7813");
    return 0;
}

KLIPPER_ANSWER(KlipperSetQuietMode)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7830", "set quiet mode result");
    LOG_REPLY(result, "Control/GcodeCmdResAnl.c:7831");
    AnswerQuietMode();
    return 0;
}

KLIPPER_ANSWER(KlipperGetMcuVersion)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7848", "get mcu version result");
    LOG_REPLY(result, "Control/GcodeCmdResAnl.c:7849");
    CurMcuVersion versions[8] = {0};
    CurMcuVersion *list[8];
    for (int i = 0; i < 8; i++)
        list[i] = &versions[i];
    int count = 0;
    struct json_object *software = json_object_object_get(result, "software_version");
    if (software != NULL && json_object_is_type(software, json_type_string) &&
        json_object_get_string_len(software) > 0) {
        CurMcuVersion *version = list[count++];
        cur_mcu_version__init(version);
        version->devicetype = 1;
        version->has_software = 1;
        version->software.data = (uint8_t *)json_object_get_string(software);
        version->software.len = json_object_get_string_len(software);
    }
    CurMcuVersionList res = CUR_MCU_VERSION_LIST__INIT;
    res.n_version = count;
    res.version = list;
    unsigned char packed[MSG_FRAME_DATA] = {0};
    size_t packedLen = cur_mcu_version_list__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6519, packed, packedLen);
    size_t size = packedLen + 16;
    MSG_REPLY(request->origin, frame, size, "Control/GcodeCmdResAnl.c:7878");
    return 0;
}

KLIPPER_ANSWER(KlipperMultiColorMatch)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7895", "multi color match result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 8501, "Control/GcodeCmdResAnl.c:7902");
    return 0;
}

KLIPPER_ANSWER(KlipperRefreshMaterial)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7919", "refresh material result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6121, "Control/GcodeCmdResAnl.c:7926");
    return 0;
}

KLIPPER_ANSWER(KlipperRefreshMaterialAll)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7943", "refresh material result = %s", json_object_to_json_string(reply));
    return 0;
}

KLIPPER_ANSWER(KlipperCfsSet)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7959", "cfs set result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 8512, "Control/GcodeCmdResAnl.c:7966");
    return 0;
}

KLIPPER_ANSWER(KlipperSetAiControlPrefer)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:7983", "SetAiControlPrefer result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6133, "Control/GcodeCmdResAnl.c:7990");
    return 0;
}

KLIPPER_ANSWER(KlipperModifyFilament)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:8007", "modify filament result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 8510, "Control/GcodeCmdResAnl.c:8014");
    return 0;
}

KLIPPER_ANSWER(KlipperBoxManualMaterial)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:8022", "BoxManualMaterial:%s", json_object_to_json_string(reply));
    return 0;
}

KLIPPER_ANSWER(KlipperBoxMeasuring)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:8029", "BoxMeasuring:%s", json_object_to_json_string(reply));
    return 0;
}

KLIPPER_ANSWER(KlipperBoxMoveToSafePos)
{
    NEED_RESULT;
    logcImpl(1, "Control/GcodeCmdResAnl.c:8045", "SetBoxMoveToSafePos result");
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    ANSWER(request->origin, 6135, "Control/GcodeCmdResAnl.c:8052");
    return 0;
}

int GcodeCmdResAnlReplySwitch(KlipperRequest *request, struct json_object *reply)
{
    switch (request->replyCode) {
    case 2002:
        KlipperShakehands(request, reply);
        break;
    case 2003:
        KlipperInfo(request, reply);
        break;
    case 2004:
        KlipperObjectsList(request, reply);
        break;
    case 2005:
        KlipperPrintStats(request, reply);
        break;
    case 2006:
        KlipperConfigfile(request, reply);
        break;
    case 1002:
        KlipperStartPrint(request, reply);
        break;
    case 1003:
        KlipperPausePrint(request, reply);
        break;
    case 1004:
        KlipperResumePrint(request, reply);
        break;
    case 1005:
        KlipperStopPrint(request, reply);
        break;
    case 1006:
        KlipperPrintFirstLayer(request, reply);
        break;
    case 1007:
        KlipperCheckContinuePrint(request, reply);
        break;
    case 1008:
        KlipperCancelContinuePrint(request, reply);
        break;
    case 1011:
        KlipperStopTempHeating(request, reply);
        break;
    case 1012:
        KlipperReturnHome(request, reply);
        break;
    case 1015:
        KlipperControlXyzMove(request, reply);
        break;
    case 1016:
        KlipperAssistLevelMove(request, reply);
        break;
    case 1017:
        KlipperSetAxisRecoup(request, reply);
        break;
    case 1019:
        KlipperSetHomeOffset(request, reply);
        break;
    case 1020:
        KlipperMotorLock(request, reply);
        break;
    case 1021:
        KlipperMotorUnlock(request, reply);
        break;
    case 1022:
        KlipperSetNozzleTemp(request, reply);
        break;
    case 1023:
        KlipperSetBedTemp(request, reply);
        break;
    case 1024:
        KlipperOpenFan(request, reply);
        break;
    case 1025:
        KlipperStopFan(request, reply);
        break;
    case 1026:
        KlipperLightValue(request, reply);
        break;
    case 1027:
        KlipperStopAllHeating(request, reply);
        break;
    case 1013:
        KlipperAbsolutePositioning(request, reply);
        break;
    case 1014:
        KlipperRelativePositioning(request, reply);
        break;
    case 1028:
        KlipperAutoLevelEnd(request, reply);
        break;
    case 1029:
        KlipperSetHotendPid(request, reply);
        break;
    case 1030:
        KlipperSetBedPid(request, reply);
        break;
    case 1031:
        KlipperResetDevice(request, reply);
        break;
    case 1034:
        KlipperSetMaxAcceleration(request, reply);
        break;
    case 1035:
        KlipperSetMaxSpeed(request, reply);
        break;
    case 1036:
        KlipperSetMaxJerk(request, reply);
        break;
    case 1037:
        KlipperSetMaxCorner(request, reply);
        break;
    case 1038:
        KlipperSetPressureAdvance(request, reply);
        break;
    case 1039:
        KlipperSetSmoothTime(request, reply);
        break;
    case 1040:
        KlipperEnablePressureAdvance(request, reply);
        break;
    case 1032:
        KlipperResetDeviceSave(request, reply);
        break;
    case 1041:
        KlipperSetMaterialDetect(request, reply);
        break;
    case 1042:
        KlipperSetPowerLossSwitch(request, reply);
        break;
    case 1043:
        KlipperSetPrintSpeed(request, reply);
        break;
    case 1044:
        KlipperSetPrintFlow(request, reply);
        break;
    case 1045:
        KlipperSetCrTouch(request, reply);
        break;
    case 1050:
        KlipperRunGcodeMacro(request, reply);
        break;
    case 1051:
        KlipperSetConsoleControl(request, reply);
        break;
    case 1046:
        KlipperHotendAutoPid(request, reply);
        break;
    case 1047:
        KlipperBedAutoPid(request, reply);
        break;
    case 1048:
        KlipperSaveConfig(request, reply);
        break;
    case 2007:
        KlipperListEndpoints(request, reply);
        break;
    case 2009:
        KlipperSubscribe(request, reply);
        break;
    case 2010:
        KlipperRegisterRemoteMethod(request, reply);
        break;
    case 2011:
        KlipperRestartKlipper(request, reply);
        break;
    case 2012:
        KlipperFirmwareRestart(request, reply);
        break;
    case 2013:
        KlipperResonanceTest(request, reply);
        break;
    case 2014:
        KlipperBeltTension(request, reply);
        break;
    case 2015:
        KlipperCutterCalibrate(request, reply);
        break;
    case 2016:
        KlipperRetryMaterialBox(request, reply);
        break;
    case 2017:
        KlipperClearMaterialBox(request, reply);
        break;
    case 2018:
        KlipperRetryMotor(request, reply);
        break;
    case 2019:
        KlipperGetMcuVersion(request, reply);
        break;
    case 2020:
        KlipperSetQuietMode(request, reply);
        break;
    case 2021:
        KlipperStopPrint(request, reply);
        break;
    case 2022:
        KlipperEndPrintPoint(request, reply);
        break;
    case 2023:
        KlipperGsensorExist(request, reply);
        break;
    case 2024:
        KlipperBoxSensors(request, reply);
        break;
    case 2025:
        KlipperExcludeObject(request, reply);
        break;
    case 2026:
        KlipperMaintainPara(request, reply);
        break;
    case 2038:
        KlipperHardwareConfig(request, reply);
        break;
    case 2027:
        KlipperMeshInfo(request, reply);
        break;
    case 2028:
        KlipperUpdateMesh(request, reply);
        break;
    case 2029:
        KlipperMultiColorMatch(request, reply);
        break;
    case 2030:
        KlipperRefreshMaterial(request, reply);
        break;
    case 2031:
        KlipperRefreshMaterialAll(request, reply);
        break;
    case 2032:
        KlipperCfsSet(request, reply);
        break;
    case 2033:
        KlipperSetAiControlPrefer(request, reply);
        break;
    case 2034:
        KlipperModifyFilament(request, reply);
        break;
    case 2035:
        KlipperBoxManualMaterial(request, reply);
        break;
    case 2036:
        KlipperBoxMeasuring(request, reply);
        break;
    case 2037:
        KlipperBoxMoveToSafePos(request, reply);
        break;
    case 2039:
        KlipperDoubleZCalibrate(request, reply);
        break;
    case 2040:
        KlipperMotorError(request, reply);
        break;
    case 2041:
        KlipperMotorModify(request, reply);
        break;
    case 2042:
        KlipperMotorDevUuid(request, reply);
        break;
    default:
        logcImpl(2, "Control/GcodeCmdResAnl.c:8155", "Command is not defined; cmd = [%d]!\n", request->replyCode);
        break;
    }
    return 0;
}

int GcodeCmdResAnlProcessNotification(struct json_object *msg)
{
    struct json_object *method = json_object_object_get(msg, "method");

    if (method != NULL && json_object_is_type(method, json_type_string)) {
        if (strstr(json_object_get_string(method), "process_gcode_response") != NULL) {
            struct json_object *params = json_object_object_get(msg, "params");
            if (params != NULL && json_object_is_type(params, json_type_object))
                GcodeCmdResAnlProcessGcodeResponse(params);
        } else if (strstr(json_object_get_string(method), "process_status_update") != NULL) {
            struct json_object *params = json_object_object_get(msg, "params");
            if (params != NULL && json_object_is_type(params, json_type_object))
                GcodeCmdResAnlProcessStatusUpdate(params);
        }
    }
    return 0;
}

unsigned int GcodeCmdResAnlGetPrintLayers(PrintInfo info)
{
    PrintInfoJob job = info.job;
    if (job.layerHeightMm > 0 && job.modelHeightMm > job.firstLayerHeightMm) {
        unsigned int layers = (job.modelHeightMm - job.firstLayerHeightMm) / job.layerHeightMm + 0.5 + 1;
        logcImpl(1, "Control/GcodeCmdResAnl.c:8212", "get print layers = %d", layers);
        if (layers != 0)
            return layers;
    }
    return 0;
}

/* The layer from the nozzle's height; the shown one may rise by one or two at a time, so a Z hop does not count. */
unsigned int GcodeCmdResAnlGetCurrentLayer(PrintInfo info)
{
    PrintInfoJob job = info.job;
    double z = info.gcodePosition[2];
    if (job.layerHeightMm > 0 && z > job.firstLayerHeightMm) {
        unsigned int layer = (z - job.firstLayerHeightMm) / job.layerHeightMm + 0.5 + 1;
        unsigned int shown = ShareStateGetDeviceState().currentLayer;
        if (layer == 1)
            return layer;
        if (layer > 1 && layer > shown && layer < shown + 3)
            return layer > ShareStateGetDeviceState().layerCount ? ShareStateGetDeviceState().layerCount : layer;
        return shown;
    }
    return 0;
}

double GcodeCmdResAnlGetPrintProgress(PrintInfo info)
{
    int start = info.gcodeStartByte;
    int end = info.gcodeEndByte;
    int position = info.filePosition;
    int done;
    int total;
    double progress;
    double shown;

    if (start > 0 && end > 0 && position > 0) {
        if (position <= start)
            return 0;
        if (position >= end)
            return 0.9999;
        done = position - start;
        total = end - start;
        progress = (double)done / total;
        shown = ShareStateGetDeviceState().printProgress / 100.0 / 100.0;
        if (progress > shown + 0.5) {
            logcImpl(2, "Control/GcodeCmdResAnl.c:8293", "gcode_start_byte[%d]", start);
            logcImpl(2, "Control/GcodeCmdResAnl.c:8294", "gcode_end_byte[%d]", end);
            logcImpl(2, "Control/GcodeCmdResAnl.c:8295", "file_position[%d]\n", position);
        }
        return progress;
    }
    return info.displayProgress;
}

unsigned int GcodeCmdResAnlGetRemainTime(PrintInfo info)
{
    unsigned int byProgress;
    unsigned int byHistory;
    unsigned int byEstimate;
    unsigned int remain;
    double progress;
    double duration;
    double speedFactor;
    int estimate;
    double total;
    double historyDuration;

    progress = GcodeCmdResAnlGetPrintProgress(info);
    duration = info.printDuration;
    speedFactor = info.speedFactor;
    estimate = info.fileEstimatedTime;
    total = 0;
    byProgress = 0;
    if (progress > 0 && duration > 0) {
        total = duration / progress;
        byProgress = (total - duration) / speedFactor + 0.5;
    }
    historyDuration = 0;
    byHistory = 0;
    if (info.historyStatus != 0) {
        historyDuration = info.historyPrintDuration;
        if (historyDuration >= duration)
            byHistory = (historyDuration - duration) / speedFactor + 0.5;
    }
    byEstimate = 0;
    if (estimate > 0 && duration <= estimate)
        byEstimate = (estimate - duration) / speedFactor + 0.5;
    remain = byProgress;
    if (byEstimate != 0)
        remain = byEstimate;
    if (byHistory != 0)
        remain = byHistory;
    return remain;
}

double GcodeCmdResAnlGetPrintSpeed(PrintInfo info)
{
    double factor = 1.0;
    double speed = info.speed;

    return speed * factor / 60.0;
}

double GcodeCmdResAnlGetFlowRate(PrintInfo info)
{
    static bool started;
    static struct timeval lastTime; /* its microseconds are never set */
    static double lastUsed;
    static double flow;
    static double maxFlow;
    double used;
    double diameter;
    double elapsed;
    double delta;
    double area;
    struct timeval now;

    if (!started) {
        started = true;
        gettimeofday(&now, NULL);
        lastTime.tv_sec = now.tv_sec;
    }
    used = info.filamentUsed;
    diameter = ConfigAnlGetExtruder()->filamentDiameter;
    gettimeofday(&now, NULL);
    elapsed = now.tv_sec - lastTime.tv_sec;
    if (elapsed >= 2.0) {
        if (used > lastUsed) {
            delta = used - lastUsed;
            area = pow(diameter / 2.0, 2.0) * 3.141592653589793;
            flow = area * delta / elapsed;
            if (maxFlow < flow)
                maxFlow = flow;
        }
        lastUsed = used;
        gettimeofday(&now, NULL);
        lastTime.tv_sec = now.tv_sec;
    }
    return flow;
}

int GcodeCmdResAnlReadHistoryRecord(PrintInfo *info)
{
    logcImpl(1, "Control/GcodeCmdResAnl.c:8410", "get history record; file name = %s", info->filePath);
    logcImpl(1, "Control/GcodeCmdResAnl.c:8411", "get history record; file md5 = %s", info->fileMd5);
    HistoryRecordList records = HISTORY_RECORD_LIST__INIT;
    SaveFileGetHistoryRecords(&records);
    if (records.n_list != 0)
        info->isWaitBedSteady = records.list[0]->iswaitbedsteady;
    for (int i = 0; (size_t)i < records.n_list; i++) {
        char md5[256] = {0};
        memcpy(md5, records.list[i]->filemd5.data, records.list[i]->filemd5.len);
        if (strcmp(md5, info->fileMd5) == 0 && records.list[i]->printfinish != 0) {
            info->historyStatus = records.list[i]->printfinish;
            info->historyPrintDuration = records.list[i]->usagetime;
            info->historyFilamentUsed = records.list[i]->usagematerial;
            logcImpl(1, "Control/GcodeCmdResAnl.c:8434", "status = %d, print_duration = %d, filament_used_real = %f\n",
                     info->historyStatus, info->historyPrintDuration, info->historyFilamentUsed);
            break;
        }
    }
    SaveFileFreeHistoryRecords(&records);
    return 0;
}
