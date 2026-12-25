/* The mode that feeds a gcode file to the printer line by line, from before klippy read the file itself. Nothing enters
 * it any more; its thread is started all the same, and a serial printer's requests for the next line end up here.
 * master-server 1.1.8.0's Control/AppModeAutoPrint.c (0xaba00-0xad708), 1:1 reference in stock's function order. GPLv3. */
#define _GNU_SOURCE
#include "AppModeAutoPrint.h"

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/msg.h>
#include <unistd.h>

#include "AiMode.h"
#include "AppPrint.h"
#include "CircularQueue.h"
#include "Main.h"
#include "MasterServer.pb-c.h"
#include "MsgSend.h"
#include "PrintControl.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "SystemCmd.h"
#include "logc.h"

enum { TICKS_PER_SECOND = 100, LINES_AHEAD = 9, LINES_LEFT_FREE = 5 };

static unsigned int secondTicks;
static FILE *gcodeFile;
static int lineCount;
static pthread_mutex_t readMutex;
static pthread_cond_t readCond;
static int recordGcodeStartFileOffset;
static int recordGcodeRealTotal;
static int lastLine;
static char lineCommand[256];
static CircularQueueItem commandItems[LINES_AHEAD];
static CircularQueue commandQueue;
static CircularQueue *commands;

static int AutoPrintWakeReader(void);

static int AutoPrintUpdateProgress(FILE *file)
{
    int position = ftell(file);
    if (position > recordGcodeStartFileOffset) {
        int progress = (double)(position - recordGcodeStartFileOffset) / (double)recordGcodeRealTotal * 10000.0 + 0.5;
        if (progress > ShareStateGetDeviceState().printProgress) {
            logcImpl(1, "Control/AppModeAutoPrint.c:51", "current Print Progress = %d", progress);
            ShareStateSetPrintProgress(progress);
        }
        int remain = 0;
        DeviceState state = ShareStateGetDeviceState();
        unsigned int estimated = ShareStateGetPrintInfo()->fileEstimatedTime;
        if (estimated != 0) {
            if (state.printTime < 1200 && state.printProgress < 300) {
                remain = estimated - state.printTime;
            } else {
                remain = estimated * (1.0 - (double)state.printProgress / 10000.0);
            }
        }
        ShareStateSetRemainTime(remain);
        logcImpl(1, "Control/AppModeAutoPrint.c:68", "remainTime = %d", remain);
    }
    return 0;
}

static int AutoPrintMeasureFile(FILE *file, int *start, int *total)
{
    int size = 1024;
    char text[size];
    memset(text, 0, size);
    fseek(file, 0, SEEK_SET);
    while (fgets(text, size, file) != NULL) {
        if (text[0] == 'G' || text[0] == 'M' || text[0] == 'T') {
            *start = ftell(file);
            break;
        }
        memset(text, 0, size);
    }
    fseek(file, 0, SEEK_END);
    *total = ftell(file) - *start;
    fseek(file, 0, SEEK_SET);
    return 0;
}

static int AutoPrintSkipSentLines(FILE *file, PrintInfoPowerLoss from)
{
    fseek(file, from.offset, SEEK_SET);
    unsigned int sent = 0;
    char text[1024];
    while (1) {
        if (sent >= from.count) {
            break;
        }
        char *line = fgets(text, sizeof(text), file);
        if (line == NULL) {
            logcImpl(3, "Control/AppModeAutoPrint.c:131", "Modify file offset error\n");
            break;
        }
        if (text[0] != 'G' && text[0] != 'M' && text[0] != 'T') {
            continue;
        }
        sent++;
    }
    return 0;
}

static int AutoPrintEmptyCommands(void)
{
    CircularQueueItem item = {0};
    while (commands->read != commands->write) {
        CircularQueuePop(commands, &item);
    }
    return 0;
}

void AppModeAutoPrintEnter(void)
{
    PrintInfo *info = ShareStateGetPrintInfo();
    logcImpl(1, "Control/AppModeAutoPrint.c:164", "enter app mode auto print");
    logcImpl(1, "Control/AppModeAutoPrint.c:165", "prin file name = %s\n", info->filePath);
    AppPrintSetDevState(DEV_STATE_PRINTING);
    lineCount = 0;
    gcodeFile = fopen(info->filePath, "r");
    if (gcodeFile == NULL) {
        logcImpl(2, "Control/AppModeAutoPrint.c:172", "gcode file open failed = %s\n", info->filePath);
    }
    recordGcodeStartFileOffset = 0;
    recordGcodeRealTotal = 0;
    AutoPrintMeasureFile(gcodeFile, &recordGcodeStartFileOffset, &recordGcodeRealTotal);
    logcImpl(1, "Control/AppModeAutoPrint.c:177", "recordGcodeStartFileOffset = %d, recordGcodeRealTotal = %d",
             recordGcodeStartFileOffset, recordGcodeRealTotal);
    AutoPrintSkipSentLines(gcodeFile, info->powerLoss);
    ShareStateSetPrintTime(info->powerLossElapsed);
    AutoPrintUpdateProgress(gcodeFile);
    AutoPrintEmptyCommands();
    secondTicks = 0;
    lastLine = 0;
    if (SaveFileGetSystemConfig().swapWay == 0) {
        AppModeAutoPrintSendNext();
    } else {
        AutoPrintWakeReader();
        logcImpl(1, "Control/AppModeAutoPrint.c:192", "Set the lower computer to actively acquire");
        ProtobufCBinaryData data = {0};
        char command[4396] = {0};
        snprintf(command, sizeof(command), "%s %s", "M8006", info->filePath);
        data.data = (uint8_t *)command;
        data.len = strlen(command);
        PrintControlQueueGcode(1058, 0, &data, MSG_ORIGIN_CONTROLLER);
        memset(command, 0, 300);
        snprintf(command, 300, "%s S1", "M8100");
        data.data = (uint8_t *)command;
        data.len = strlen(command);
        PrintControlQueueGcode(1065, 0, &data, MSG_ORIGIN_CONTROLLER);
    }
}

static void AutoPrintCountSeconds(void)
{
    if (AppPrintGetDevState() == DEV_STATE_PRINTING) {
        secondTicks++;
        if (secondTicks > TICKS_PER_SECOND) {
            secondTicks = 0;
            ShareStateSetPrintTime(ShareStateGetDeviceState().printTime + 1);
        }
    }
}

void AppModeAutoPrintRun(void)
{
    AppPrintUpdateFaultCodes();
    AppPrintModeTick();
    AutoPrintCountSeconds();
}

void AppModeAutoPrintExit(void)
{
    logcImpl(1, "Control/AppModeAutoPrint.c:244", "exit app mode auto print\n");
    lineCount = 0;
    fclose(gcodeFile);
    gcodeFile = NULL;
    secondTicks = 0;
    AppPrintRemoveWorkInfo();
    AppPrintUpdateTotalTime();
    AppPrintUpdateTotalMaterial();
    AppPrintCreateDelayImage();
    AppPrintUploadHistory(1);
}

static int AutoPrintWakeReader(void)
{
    pthread_mutex_lock(&readMutex);
    pthread_cond_signal(&readCond);
    pthread_mutex_unlock(&readMutex);
    return 0;
}

int AppModeAutoPrintSendNext(void)
{
    if (commands->read != commands->write) {
        CircularQueueItem item = {0};
        CircularQueuePop(commands, &item);
        ProtobufCBinaryData data = {0};
        data.data = item.bytes;
        data.len = strlen((char *)item.bytes);
        PrintControlQueueGcode(2000, 0, &data, MSG_ORIGIN_CONTROLLER);
    } else if (AppPrintGetDevState() == DEV_STATE_PRINTING) {
        logcImpl(2, "Control/AppModeAutoPrint.c:294", "device next request cmd no refresh\n");
        ProtobufCBinaryData data = {0};
        data.data = (uint8_t *)"M105";
        data.len = strlen("M105");
        PrintControlQueueGcode(2000, 0, &data, MSG_ORIGIN_CONTROLLER);
    }
    usleep(1);
    AutoPrintWakeReader();
    return 0;
}

int AppModeAutoPrintSendLine(unsigned int line)
{
    if (AppPrintGetDevState() == DEV_STATE_STOPPED) {
        logcImpl(2, "Control/AppModeAutoPrint.c:319", "stop state, not reply gcode requests\n");
        return 0;
    }
    logcImpl(1, "Control/AppModeAutoPrint.c:323", "line = %d, last = %d", line, lastLine);
    if (line != (unsigned int)lastLine) {
        lastLine = line;
        if (commands->read != commands->write) {
            CircularQueueItem item = {0};
            CircularQueuePop(commands, &item);
            memset(lineCommand, 0, sizeof(lineCommand));
            snprintf(lineCommand, sizeof(lineCommand), "$%d%s\n", line, item.bytes);
            PrintControlSendGcode(lineCommand, strlen(lineCommand));
        } else if (AppPrintGetDevState() == DEV_STATE_FINISHED) {
            logcImpl(1, "Control/AppModeAutoPrint.c:339", "print finish, stop answer gcode request!!!\n");
            ProtobufCBinaryData data = {0};
            char command[100] = {0};
            snprintf(command, sizeof(command), "%s S0", "M8100");
            data.data = (uint8_t *)command;
            data.len = strlen(command);
            PrintControlQueueGcode(1065, 0, &data, MSG_ORIGIN_CONTROLLER);
        } else {
            logcImpl(2, "Control/AppModeAutoPrint.c:349", "device next request cmd no refresh\n");
            PrintControlSendGcode(lineCommand, strlen(lineCommand));
        }
        usleep(1);
        AutoPrintWakeReader();
    } else {
        PrintControlSendGcode(lineCommand, strlen(lineCommand));
    }
    return 0;
}

static int AutoPrintLayerNumber(char *text, int *layer)
{
    if (strstr(text, ";LAYER:") != NULL || strstr(text, "; LAYER:") != NULL || strstr(text, ";layer") != NULL ||
        strstr(text, "; layer") != NULL || strstr(text, ";AFTER_LAYER_CHANGE") != NULL) {
        char *pattern = "[-|+]?[0-9]{1,10}";
        SystemCmdMatch match[5] = {0};
        int count = SystemCmdRegexMatch(text, pattern, match, 5);
        if (count <= 0) {
            return 1;
        }
        int length = match[0].end - match[0].start;
        char number[length + 1];
        memset(number, 0, length + 1);
        memcpy(number, text + match[0].start, length);
        number[length] = 0;
        *layer = atoll(number);
        return 1;
    }
    return 0;
}

static int AutoPrintReadAhead(FILE *file, int unused)
{
    (void)unused;
    int size = 1024;
    char text[size];
    memset(text, 0, size);
    while (1) {
        char *line = fgets(text, size, file);
        if (line == NULL) {
            logcImpl(1, "Control/AppModeAutoPrint.c:415", "Print Finish\n");
            memset(text, 0, size);
            AppPrintSetDevMode(0);
            ShareStateSetPrintProgress(10000);
            ShareStateSetRemainTime(0);
            AppPrintSetDevState(DEV_STATE_FINISHED);
            CircularQueueItem motorsOff = {0};
            memcpy(motorsOff.bytes, "M18", strlen("M18"));
            CircularQueuePush(commands, motorsOff);
            if (SaveFileGetSystemConfig().swapWay == 1) {
                logcImpl(1, "Control/AppModeAutoPrint.c:430", "Stop actively acquiring the lower computer");
                CircularQueueItem stop = {0};
                memcpy(stop.bytes, "M8009", strlen("M8009"));
                CircularQueuePush(commands, stop);
            }
            GcodeCmdRes res = GCODE_CMD_RES__INIT;
            res.result = 1;
            MSG_FRAME_PACK(MSG_ORIGIN_CONTROLLER, 5008, gcode_cmd_res, &res);
            MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
            break;
        }
        lineCount++;
        int layer = 0;
        if (AutoPrintLayerNumber(text, &layer) != 0) {
            char offsetStr[20] = {0};
            sprintf(offsetStr, "%ld", ftell(file));
            logcImpl(1, "Control/AppModeAutoPrint.c:456", "offsetStr = %s", offsetStr);
            char timeStr[20] = {0};
            sprintf(timeStr, "%d", ShareStateGetDeviceState().printTime);
            logcImpl(1, "Control/AppModeAutoPrint.c:459", "timeStr = %s", timeStr);
            CircularQueueItem command = {0};
            snprintf((char *)command.bytes, sizeof(command.bytes), "%s O%s T%s", "M8005", offsetStr, timeStr);
            logcImpl(1, "Control/AppModeAutoPrint.c:464", "layer change = %s", command.bytes);
            CircularQueuePush(commands, command);
            ShareStateSetCurrentLayer(layer);
            logcImpl(1, "Control/AppModeAutoPrint.c:469", "layer num = %d\n",
                     ShareStateGetDeviceState().currentLayer);
            AutoPrintUpdateProgress(file);
            if (CircularQueueFreeSpace(commands) <= LINES_LEFT_FREE) {
                break;
            }
            memset(text, 0, size);
            continue;
        }
        if (text[0] != 'G' && text[0] != 'M' && text[0] != 'T') {
            memset(text, 0, size);
            continue;
        }
        char *comment = strstr(text, " ;");
        if (comment != NULL) {
            *comment = 0;
        } else {
            char *both = strstr(text, "\r\n");
            char *newline = strchr(text, '\n');
            char *carriageReturn = strchr(text, '\r');
            if (both != NULL) {
                *both = 0;
            } else if (newline != NULL) {
                *newline = 0;
            } else if (carriageReturn != NULL) {
                *carriageReturn = 0;
            }
        }
        logcImpl(0, "Control/AppModeAutoPrint.c:501", "[line = %d]", lineCount);
        char *fanOn = strstr(text, "M106 S");
        if (fanOn != NULL) {
            double speed = atof(fanOn + 6);
            if (speed > 0.0) {
                ShareStateSetFanState(1, 0);
            } else {
                ShareStateSetFanState(0, 0);
            }
            logcImpl(1, "Control/AppModeAutoPrint.c:510", "current fan state = %d, speed = %f",
                     ShareStateGetDeviceState().fanState[0], speed);
        }
        if (strstr(text, "M107") != NULL) {
            ShareStateSetFanState(0, 0);
            logcImpl(1, "Control/AppModeAutoPrint.c:515", "current fan state = %d",
                     ShareStateGetDeviceState().fanState[0]);
        }
        char *feedrate = strstr(text, "M220 S");
        if (feedrate != NULL) {
            int speed = atoi(feedrate + 6);
            ShareStateSetPrintSpeed(speed);
            logcImpl(1, "Control/AppModeAutoPrint.c:524", "current print double speed = %d, speed = %d",
                     ShareStateGetDeviceState().printSpeed, speed);
        }
        logcImpl(1, "Control/AppModeAutoPrint.c:528", "nextCmd = %s\n", text);
        CircularQueueItem command = {0};
        memcpy(command.bytes, text, strlen(text));
        CircularQueuePush(commands, command);
        AutoPrintUpdateProgress(file);
        if (CircularQueueFreeSpace(commands) <= LINES_LEFT_FREE) {
            break;
        }
        memset(text, 0, size);
    }
    return 0;
}

static void *AutoGetGcodeThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "AutoGetGcode");
    while (1) {
        pthread_mutex_lock(&readMutex);
        pthread_cond_wait(&readCond, &readMutex);
        pthread_mutex_unlock(&readMutex);
        if (AppPrintGetDevState() == DEV_STATE_PRINTING) {
            AutoPrintReadAhead(gcodeFile, 0);
        }
    }
    return NULL;
}

int AppModeAutoPrintInit(void)
{
    pthread_mutex_init(&readMutex, NULL);
    pthread_cond_init(&readCond, NULL);
    commands = &commandQueue;
    CircularQueueInit(commands, commandItems, LINES_AHEAD);
    struct sched_param param;
    param.sched_priority = 40;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
    pthread_attr_setschedpolicy(&attr, SCHED_RR);
    if (pthread_attr_setschedparam(&attr, &param) != 0) {
        logcImpl(2, "Control/AppModeAutoPrint.c:591", "setschedpolicy getCmdAttr NG! \n");
    }
    pthread_t thread;
    int res = pthread_create(&thread, &attr, AutoGetGcodeThread, NULL);
    if (res != 0) {
        logcImpl(3, "Control/AppModeAutoPrint.c:598", "create pthread error! res = %d, %s\n", res, strerror(errno));
        return -1;
    }
    return 0;
}
