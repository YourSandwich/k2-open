/* What goes to the printer: gcode to an older printer on the serial port, which nothing starts here, and klippy's
 * requests (KlipperCMD sends one per 100 ms, KlipperRecv takes the answers apart). Both ways share sendGcodeList.
 * master-server 1.1.8.0's Control/PrintControl.c (0xa33c8-0xaace4), 1:1 reference in stock's function order. GPLv3. */
#define _GNU_SOURCE
#include "PrintControl.h"

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#include <json-c/json.h>

#include "AiMode.h"
#include "AppModeSdPrint.h"
#include "AppPrint.h"
#include "Controller.h"
#include "FileManager.h"
#include "GcodEmetadata.h"
#include "GcodeCmdResAnl.h"
#include "MasterServer.pb-c.h"
#include "MaterialDetect.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "SerialPort.h"
#include "ShareState.h"
#include "SocketKlipper.h"
#include "SystemCmd.h"
#include "logc.h"
#include "ring.h"

/* What the serial printer puts around its lists and pictures. */
#define PHOTO_BEGIN "Begin big photo list\n"
#define PHOTO_END "End big photo list\nok\n"
#define THUMBNAIL_BEGIN "Begin small photo list\n"
#define THUMBNAIL_END "End small photo list\nok\n"
#define FILE_LIST_BEGIN "Begin file list\n"

static int lastSerialFd = -1;
static int photoFd = -1;
static int thumbnailFd = -1;
static int fileListFd = -1;

/* Stock's order: PrintControlRecvData can read a byte of serialSendCond through the list head behind it. */
static pthread_mutex_t serialSendMutex;
static pthread_cond_t serialSendCond = PTHREAD_COND_INITIALIZER;
static struct ring_link sendGcodeList;
static pthread_rwlock_t sendGcodeListLock;
static SerialRequest serialPending;
static int klipperRecvWatchdog;
static int photoParaCount;
static unsigned int photoParaBuf[4];
static bool photoStarted;
static int photoLen;
static char photoBuf[2048];
static int photoRecvLen;
static char photoRecvBuf[2048];
static int thumbnailLine;
static struct json_object *thumbnailInfo;
static struct json_object *thumbnailObj;
static bool thumbnailStarted;
static int thumbnailFileId;
static char thumbnailGcodeName[100];
static char thumbnailPath[512];
static int thumbnailLen;
static char thumbnailBuf[2048];
static int thumbnailRecvLen;
static char thumbnailRecvBuf[2048];
static unsigned int fileSum;
static bool fileListStarted;
static char fileListBuf[2048];
static int fileListRecvLen;
static char fileListRecvBuf[2048];
static size_t serialRecvLen;
static char serialRecvBuf[2048];
static char serialResult[2048];
static size_t klipperRecvLen;
static char klipperRecvBuffer[0x200000];

static void *SerialRecvThread();
static void *SerialSendThread();
static void *CusbListenerThread();
static void *SerialTimeOutThread();
static int ResetSerialTimeout(void);
static int SerialRecvData(char *data, int len);

void PrintControlResetRecvWatchdog(void)
{
    klipperRecvWatchdog = 0;
}

bool PrintControlRecvWatchdogExpired(void)
{
    if (klipperRecvWatchdog >= 100) {
        PrintControlResetRecvWatchdog();
        return true;
    }
    klipperRecvWatchdog++;
    return false;
}

static int GetSerialResends(unsigned int cmd)
{
    switch (cmd) {
    case 2000:
        return 3;
    case 1:
        return 1;
    }
    return 1;
}

static int GetSerialTimeout(unsigned int cmd)
{
    switch (cmd) {
    case 2000:
        return 30;
    case 1:
        return 20;
    }
    return 100;
}

void PrintControlClearSerialPending(void)
{
    memset(&serialPending, 0, sizeof(serialPending));
}

int PrintControlSendGcode(char *cmd, int len)
{
    logcImpl(1, "Control/PrintControl.c:133", "send gcode; len = %d, cmd = %s", len, cmd);
    SerialPortWrite(cmd, len);
    return 0;
}

static int WakeSerialSend(void)
{
    pthread_mutex_lock(&serialSendMutex);
    pthread_cond_signal(&serialSendCond);
    pthread_mutex_unlock(&serialSendMutex);
    return 0;
}

static int CountSerialRequests(void)
{
    int count = 0;
    struct ring_link *link = NULL;
    RING_EACH_LINK(link, &sendGcodeList) {
        count++;
    }
    return count;
}

int PrintControlCountRequests(void)
{
    int count = 0;
    struct ring_link *pos = NULL;

    pthread_rwlock_rdlock(&sendGcodeListLock);
    RING_EACH_LINK(pos, &sendGcodeList)
        count++;
    pthread_rwlock_unlock(&sendGcodeListLock);
    return count;
}

int PrintControlQueueGcode(unsigned int cmd, int arg, ProtobufCBinaryData *text, int tag)
{
    if (PrintControlCountRequests() > 29) {
        logcImpl(2, "Control/PrintControl.c:200", "send gcode list full space!\n");
        return -1;
    }
    SerialRequest *request = malloc(sizeof(SerialRequest));
    if (request == NULL) {
        logcImpl(2, "Control/PrintControl.c:207", "Unable to allocate memory\n");
        return -1;
    }
    memset(request, 0, sizeof(SerialRequest));
    request->waiting = 1;
    request->resends = GetSerialResends(cmd);
    request->timeout = GetSerialTimeout(cmd);
    request->timeLeft = request->timeout;
    request->origin = tag;
    request->cmd = cmd;
    request->tag = arg;
    memset(request->gcode, 0, sizeof(request->gcode));
    memcpy(request->gcode, text->data, text->len);
    request->gcode[text->len] = '\n';
    pthread_rwlock_wrlock(&sendGcodeListLock);
    ring_put_last(&request->list, &sendGcodeList);
    WakeSerialSend();
    pthread_rwlock_unlock(&sendGcodeListLock);
    return 0;
}

int PrintControlQueueGcodeFirst(unsigned int cmd, int arg, ProtobufCBinaryData *text, int tag)
{
    if (PrintControlCountRequests() > 49) {
        logcImpl(2, "Control/PrintControl.c:245", "send gcode list full space!\n");
        return -1;
    }
    SerialRequest *request = malloc(sizeof(SerialRequest));
    if (request == NULL) {
        logcImpl(2, "Control/PrintControl.c:252", "Unable to allocate memory\n");
        return -1;
    }
    memset(request, 0, sizeof(SerialRequest));
    request->waiting = 1;
    request->resends = GetSerialResends(cmd);
    request->timeout = GetSerialTimeout(cmd);
    request->timeLeft = request->timeout;
    request->origin = tag;
    request->cmd = cmd;
    request->tag = arg;
    memset(request->gcode, 0, sizeof(request->gcode));
    memcpy(request->gcode, text->data, text->len);
    request->gcode[text->len] = '\n';
    pthread_rwlock_wrlock(&sendGcodeListLock);
    ring_put_first(&request->list, &sendGcodeList);
    WakeSerialSend();
    pthread_rwlock_unlock(&sendGcodeListLock);
    return 0;
}

int PrintControlQueueGcodeSecond(unsigned int cmd, int arg, ProtobufCBinaryData *text, int tag)
{
    if (PrintControlCountRequests() > 49) {
        logcImpl(2, "Control/PrintControl.c:290", "send gcode list full space!\n");
        return -1;
    }
    SerialRequest *request = malloc(sizeof(SerialRequest));
    if (request == NULL) {
        logcImpl(2, "Control/PrintControl.c:297", "Unable to allocate memory\n");
        return -1;
    }
    memset(request, 0, sizeof(SerialRequest));
    request->waiting = 1;
    request->resends = GetSerialResends(cmd);
    request->timeout = GetSerialTimeout(cmd);
    request->timeLeft = request->timeout;
    request->origin = tag;
    request->cmd = cmd;
    request->tag = arg;
    memset(request->gcode, 0, sizeof(request->gcode));
    memcpy(request->gcode, text->data, text->len);
    request->gcode[text->len] = '\n';
    pthread_rwlock_wrlock(&sendGcodeListLock);
    ring_put_between(&request->list, sendGcodeList.next, sendGcodeList.next->next);
    WakeSerialSend();
    pthread_rwlock_unlock(&sendGcodeListLock);
    return 0;
}

static int GetFirstSerialRequest(SerialRequest *request)
{
    pthread_rwlock_rdlock(&sendGcodeListLock);
    if (!ring_is_empty(&sendGcodeList)) {
        memcpy(request, RING_RECORD(sendGcodeList.next, SerialRequest, list), sizeof(SerialRequest));
        pthread_rwlock_unlock(&sendGcodeListLock);
        return 0;
    }
    pthread_rwlock_unlock(&sendGcodeListLock);
    return -1;
}

static int FinishSerialRequest(void)
{
    unsigned int cmd = serialPending.cmd;
    pthread_rwlock_wrlock(&sendGcodeListLock);
    if (!ring_is_empty(&sendGcodeList)) {
        SerialRequest *request = RING_RECORD(sendGcodeList.next, SerialRequest, list);
        if (request != NULL) {
            logcImpl(1, "Control/PrintControl.c:361", "delete gcode cmd = %s", request->gcode);
            ring_take_clear(&request->list);
            free(request);
            request = NULL;
        }
    }
    PrintControlClearSerialPending();
    if (CountSerialRequests() > 0) {
        WakeSerialSend();
    }
    pthread_rwlock_unlock(&sendGcodeListLock);
    if (cmd == 1009 || cmd == 1010) {
        usleep(10000);
    } else {
        usleep(10);
    }
    return 0;
}

int PrintControlDropQueuedTypes(void)
{
    if (ring_is_empty(&sendGcodeList)) {
        logcImpl(2, "Control/PrintControl.c:389", "linked list is empty\n");
        return 0;
    }
    pthread_rwlock_wrlock(&sendGcodeListLock);
    SerialRequest *request = NULL;
    SerialRequest *next = NULL;
    RING_EACH_TAKING(request, next, &sendGcodeList, list) {
        if (request->cmd == 100 || request->cmd == 1055 || request->cmd == 107) {
            ring_take_clear(&request->list);
            if (request != NULL) {
                free(request);
                request = NULL;
            }
        }
    }
    pthread_rwlock_unlock(&sendGcodeListLock);
    return 0;
}

int PrintControlClearSendList(void)
{
    if (ring_is_empty(&sendGcodeList)) {
        logcImpl(2, "Control/PrintControl.c:422", "linked list is empty\n");
        return 0;
    }
    pthread_rwlock_wrlock(&sendGcodeListLock);
    SerialRequest *request = NULL;
    SerialRequest *next = NULL;
    RING_EACH_TAKING(request, next, &sendGcodeList, list) {
        ring_take_clear(&request->list);
        if (request != NULL) {
            free(request);
            request = NULL;
        }
    }
    pthread_rwlock_unlock(&sendGcodeListLock);
    return 0;
}

static int SerialHandshake(void)
{
    ShareStateSetKlipperReady(0);
    ShareStateSetConfigReady(0);
    PrintControlClearSerialPending();
    ProtobufCBinaryData data = {0};
    data.data = (uint8_t *)"M105";
    data.len = 4;
    PrintControlQueueGcodeFirst(1, 0, &data, 20);
    return 0;
}

static int SerialPrinterBusy(void)
{
    ResetSerialTimeout();
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_CONTROLLER, 5006);
    size_t size = 16;
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    return 0;
}

static int SerialCheckBusy(char *data, int len)
{
    (void)len;
    if (strstr(data, "busy") != NULL) {
        SerialPrinterBusy();
        return 0;
    }
    return -1;
}

static int SerialSendNext(void)
{
    pthread_mutex_lock(&serialSendMutex);
    pthread_cond_wait(&serialSendCond, &serialSendMutex);
    pthread_mutex_unlock(&serialSendMutex);
    if (!serialPending.waiting) {
        SerialRequest request = {0};
        if (GetFirstSerialRequest(&request) == -1) {
            return -1;
        }
        if (request.cmd != 1010) {
            logcImpl(1, "Control/PrintControl.c:509", "send gcode; cmd = %d, len = %d", request.cmd,
                     strlen(request.gcode));
            logcImpl(0, "Control/PrintControl.c:510", "send data = %s", request.gcode);
            SerialPortWrite(request.gcode, strlen(request.gcode));
        } else {
            logcImpl(2, "Control/PrintControl.c:513", "The command has been sent, not repeated\n");
        }
        if (request.cmd == 2001) {
            FinishSerialRequest();
        } else {
            memcpy(&serialPending, &request, sizeof(request));
        }
    }
    return 0;
}

/* Stock has it and calls it nowhere. */
int PrintSerialInit(void)
{
    SerialPortOpen();
    MaterialDetectInit();
    pthread_mutex_init(&serialSendMutex, NULL);
    pthread_cond_init(&serialSendCond, NULL);
    pthread_rwlock_init(&sendGcodeListLock, NULL);
    ring_clear(&sendGcodeList);
    PrintControlClearSerialPending();
    struct sched_param recvParam;
    recvParam.sched_priority = 30;
    pthread_attr_t recvAttr;
    pthread_attr_init(&recvAttr);
    pthread_attr_setinheritsched(&recvAttr, PTHREAD_EXPLICIT_SCHED);
    pthread_attr_setschedpolicy(&recvAttr, SCHED_RR);
    if (pthread_attr_setschedparam(&recvAttr, &recvParam) != 0) {
        logcImpl(2, "Control/PrintControl.c:547", "setschedpolicy recvAttr NG! \n");
    }
    pthread_t recvThread;
    int res = pthread_create(&recvThread, &recvAttr, SerialRecvThread, NULL);
    if (res != 0) {
        logcImpl(3, "Control/PrintControl.c:554", "create Serial Port Recv pthread error! res = %d, %s\n", res,
                 strerror(errno));
        return -1;
    }
    struct sched_param sendParam;
    sendParam.sched_priority = 50;
    pthread_attr_t sendAttr;
    pthread_attr_init(&sendAttr);
    pthread_attr_setinheritsched(&sendAttr, PTHREAD_EXPLICIT_SCHED);
    pthread_attr_setschedpolicy(&sendAttr, SCHED_FIFO);
    if (pthread_attr_setschedparam(&sendAttr, &sendParam) != 0) {
        logcImpl(2, "Control/PrintControl.c:567", "setschedpolicy sendAttr NG! \n");
    }
    pthread_t sendThread;
    res = pthread_create(&sendThread, &sendAttr, SerialSendThread, NULL);
    if (res != 0) {
        logcImpl(3, "Control/PrintControl.c:574", "create Serial Port Send pthread error! res = %d, %s\n", res,
                 strerror(errno));
        return -1;
    }
    pthread_t usbThread;
    res = pthread_create(&usbThread, NULL, CusbListenerThread, NULL);
    if (res != 0) {
        logcImpl(3, "Control/PrintControl.c:583", "create CUSB Listener pthread error!");
    }
    pthread_t timeoutThread;
    res = pthread_create(&timeoutThread, NULL, SerialTimeOutThread, NULL);
    if (res != 0) {
        logcImpl(3, "Control/PrintControl.c:591", "create Serial Port TimeOut Resend pthread error!");
    }
    return 0;
}

static void *SerialSendThread()
{
    pthread_setname_np(pthread_self(), "SerialSend");
    while (true) {
        SerialSendNext();
    }
    return NULL;
}

static void *SerialRecvThread()
{
    pthread_setname_np(pthread_self(), "SerialRecv");
    while (true) {
        ssize_t len = 0;
        char data[1024];
        SerialPortRead(data, &len);
        if (len > 0) {
            data[len] = '\0';
            SerialRecvData(data, len);
        }
    }
    return NULL;
}

static void *CusbListenerThread()
{
    pthread_setname_np(pthread_self(), "CUSBListener");
    SerialPortUsbListener();
    return NULL;
}

static int ResetSerialTimeout(void)
{
    serialPending.timeLeft = serialPending.timeout;
    return 0;
}

static void *SerialTimeOutThread()
{
    pthread_setname_np(pthread_self(), "SerialTimeOut");
    SerialHandshake();
    while (true) {
        usleep(100000);
        if (SerialPortGetFd() == -1) {
            if (SerialPortGetFd() != lastSerialFd) {
                lastSerialFd = SerialPortGetFd();
                SerialHandshake();
            }
            continue;
        }
        lastSerialFd = SerialPortGetFd();
        if (!serialPending.waiting) {
            continue;
        }
        if (serialPending.timeLeft != 0) {
            serialPending.timeLeft--;
            continue;
        }
        if (serialPending.resends != 0) {
            logcImpl(2, "Control/PrintControl.c:692", "Send timeout, resend command; cmd = %d", serialPending.cmd);
            SerialPortWrite(serialPending.gcode, strlen(serialPending.gcode));
            MsgFrame frame;
            MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_CONTROLLER, 5006);
            size_t size = 16;
            MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
            serialPending.timeLeft = serialPending.timeout;
            if (serialPending.cmd != 1) {
                serialPending.resends--;
            }
        } else {
            logcImpl(3, "Control/PrintControl.c:707", "Send timeout, resend fail; cmd = [%d]\n\n", serialPending.cmd);
            SerialHandshake();
        }
    }
    return NULL;
}

static struct json_object *GetFileInfoById(char *path, int id, int *line)
{
    logcImpl(1, "Control/PrintControl.c:724", "get file info; cache path = %s, id = %d\n", path, id);
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(3, "Control/PrintControl.c:728", "open %s error", path);
        return NULL;
    }
    struct json_object *ret = NULL;
    int number = 0;
    char text[2048] = {0};
    while (fgets(text, sizeof(text), file) != NULL) {
        number++;
        struct json_object *root = json_tokener_parse(text);
        if (root == NULL || !json_object_is_type(root, json_type_object)) {
            if (root != NULL) {
                json_object_put(root);
            }
            memset(text, 0, sizeof(text));
            continue;
        }
        struct json_object *fileId = json_object_object_get(root, "fileId");
        if (fileId == NULL || !json_object_is_type(fileId, json_type_int)) {
            json_object_put(root);
            memset(text, 0, sizeof(text));
            continue;
        }
        if (id == json_object_get_int(fileId)) {
            ret = root;
            memset(text, 0, sizeof(text));
            break;
        }
        json_object_put(root);
        memset(text, 0, sizeof(text));
    }
    fclose(file);
    *line = number;
    return ret;
}

static struct json_object *GetFileInfoByName(char *path, char *name, int *line)
{
    logcImpl(1, "Control/PrintControl.c:782", "get file info; cache path = %s, name = %s\n", path, name);
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(3, "Control/PrintControl.c:786", "open %s error", path);
        return NULL;
    }
    struct json_object *ret = NULL;
    int number = 0;
    char text[2048] = {0};
    while (fgets(text, sizeof(text), file) != NULL) {
        number++;
        struct json_object *root = json_tokener_parse(text);
        if (root == NULL || !json_object_is_type(root, json_type_object)) {
            if (root != NULL) {
                json_object_put(root);
            }
            memset(text, 0, sizeof(text));
            continue;
        }
        struct json_object *fileName = json_object_object_get(root, "fileName");
        if (fileName == NULL || !json_object_is_type(fileName, json_type_string)) {
            json_object_put(root);
            memset(text, 0, sizeof(text));
            continue;
        }
        if (strcmp(json_object_get_string(fileName), name) == 0) {
            ret = root;
            memset(text, 0, sizeof(text));
            break;
        }
        json_object_put(root);
        memset(text, 0, sizeof(text));
    }
    fclose(file);
    *line = number;
    return ret;
}

static int ReviseFileInfo(char *path, int line, struct json_object *info)
{
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(3, "Control/PrintControl.c:842", "open %s error", path);
        return -1;
    }
    char *tempPath = "/tmp/gcode_file_info.temp";
    FILE *tempFile = fopen(tempPath, "w");
    if (tempFile == NULL) {
        logcImpl(3, "Control/PrintControl.c:849", "open %s error", tempPath);
        fclose(file);
        return -1;
    }
    int number = 0;
    char text[2048] = {0};
    while (true) {
        number++;
        __builtin_memset(text, 0, sizeof(text));
        if (fgets(text, sizeof(text), file) == NULL && !feof(file)) {
            continue;
        }
        if (feof(file)) {
            break;
        }
        if (number == line) {
            fputs(json_object_to_json_string_ext(info, JSON_C_TO_STRING_NOSLASHESCAPE), tempFile);
            fputc('\n', tempFile);
        } else {
            fputs(text, tempFile);
        }
    }
    fclose(file);
    fclose(tempFile);
    char cmd[1024] = {0};
    snprintf(cmd, sizeof(cmd), "mv %s %s", tempPath, path);
    char output[1024] = {0};
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/PrintControl.c:886", "system fail! res = %s\n", output);
        logcImpl(3, "Control/PrintControl.c:887", "revise file info to cache fail, line = %d", line);
    }
    return 0;
}

int PrintControlGetThumbnail(char *path, int origin, int result)
{
    logcImpl(1, "Control/PrintControl.c:903", "start get gcode thumbnail");
    if (access(FileManagerGetTmpHumbnailPath(), F_OK) != 0) {
        char cmd[254] = {0};
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", FileManagerGetTmpHumbnailPath());
        char output[1024] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/PrintControl.c:912", "system fail! res = %s\n", output);
        }
    }
    while (true) {
        GcodeImageRange gcodeImageRange = GcodeCmdResAnlGetImageRange();
        if (gcodeImageRange.start > gcodeImageRange.end) {
            ControlRange controlRange = CONTROL_RANGE__INIT;
            controlRange.has_result = 1;
            controlRange.result = result;
            controlRange.has_start = 1;
            controlRange.start = GcodeCmdResAnlGetImageRange().current;
            controlRange.has_end = 1;
            controlRange.end = GcodeCmdResAnlGetImageRange().end;
            unsigned char packed[8192] = {0};
            size_t len = control_range__pack(&controlRange, packed);
            MsgFrame frame;
            MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6139, packed, len);
            size_t size = len + 16;
            MSG_REPLY(origin, frame, size, "Control/PrintControl.c:932");
            logcImpl(1, "Control/PrintControl.c:933", "get user select gcode image finish\n");
            break;
        }
        int line = 0;
        struct json_object *info = GetFileInfoById(path, gcodeImageRange.start, &line);
        if (info != NULL) {
            struct json_object *fileName = json_object_object_get(info, "fileName");
            struct json_object *type = json_object_object_get(info, "type");
            if (fileName == NULL || !json_object_is_type(fileName, json_type_string) || type == NULL ||
                !json_object_is_type(type, json_type_int) || json_object_get_int(type) == 2) {
                logcImpl(2, "Control/PrintControl.c:950", "failed to get thumbnail\n");
                if (json_object_get_int(type) == 2) {
                    logcImpl(2, "Control/PrintControl.c:953", "this is a folder");
                    struct json_object *thumbnail = json_object_object_get(info, "thumbnail");
                    json_object_set_string(thumbnail, FileManagerGetDefaultFolderIconPath());
                    ReviseFileInfo(path, line, info);
                }
                json_object_put(info);
                gcodeImageRange.start++;
                GcodeCmdResAnlSetImageRange(gcodeImageRange);
                continue;
            }
            char gcodePath[4096] = {0};
            strcat(gcodePath, json_object_get_string(fileName));
            logcImpl(1, "Control/PrintControl.c:970", "current gcode file = %s", gcodePath);
            PrintInfoJob job = {0};
            snprintf(job.thumbnailPath, sizeof(job.thumbnailPath), "%s/image_file_%d.png",
                     FileManagerGetTmpHumbnailPath(), gcodeImageRange.start);
            logcImpl(1, "Control/PrintControl.c:974", "save file id = %d, thumbnail path = %s", gcodeImageRange.start,
                     job.thumbnailPath);
            GcodEmetadataReadFile(gcodePath, &job);
            struct json_object *thumbnail = json_object_object_get(info, "thumbnail");
            json_object_set_string(thumbnail, job.thumbnailPath);
            struct json_object *timeCost = json_object_object_get(info, "timeCost");
            json_object_set_int(timeCost, job.printTime);
            struct json_object *consumables = json_object_object_get(info, "consumables");
            json_object_set_int(consumables, (int)job.filamentLength);
            struct json_object *floorHeight = json_object_object_get(info, "floorHeight");
            json_object_set_int(floorHeight, (int)(job.layerHeightMm * 100.0 + 0.5));
            struct json_object *modelX = json_object_object_get(info, "modelX");
            json_object_set_int(modelX, (int)(job.modelSizeX * 100.0 + 0.5));
            struct json_object *modelY = json_object_object_get(info, "modelY");
            json_object_set_int(modelY, (int)(job.modelSizeY * 100.0 + 0.5));
            struct json_object *modelZ = json_object_object_get(info, "modelZ");
            json_object_set_int(modelZ, (int)(job.modelHeightMm * 100.0 + 0.5));
            struct json_object *material = json_object_object_get(info, "material");
            json_object_set_string(material, job.material);
            struct json_object *nozzleTemp = json_object_object_get(info, "nozzleTemp");
            json_object_set_int(nozzleTemp, (int)(job.extruderTemp * 100.0 + 0.5));
            struct json_object *bedTemp = json_object_object_get(info, "bedTemp");
            json_object_set_int(bedTemp, (int)(job.bedTemp * 100.0 + 0.5));
            struct json_object *software = json_object_object_get(info, "software");
            json_object_set_string(software, job.software);
            struct json_object *colors = json_object_object_get(info, "colors");
            json_object_set_string(colors, job.multiColorMap);
            struct json_object *materialIds = json_object_object_get(info, "materialIds");
            json_object_set_string(materialIds, job.materialIds);
            struct json_object *filamentWeight = json_object_object_get(info, "filamentWeight");
            json_object_set_string(filamentWeight, job.filamentWeights);
            ReviseFileInfo(path, line, info);
            gcodeImageRange.start++;
            GcodeCmdResAnlSetImageRange(gcodeImageRange);
            json_object_put(info);
        } else {
            logcImpl(1, "Control/PrintControl.c:1016", "get gcode file image advance end");
            ControlRange controlRange = CONTROL_RANGE__INIT;
            controlRange.has_result = 1;
            controlRange.result = result;
            controlRange.has_start = 1;
            controlRange.start = GcodeCmdResAnlGetImageRange().current;
            controlRange.has_end = 1;
            controlRange.end = GcodeCmdResAnlGetImageRange().start - 1;
            unsigned char packed[8192] = {0};
            size_t len = control_range__pack(&controlRange, packed);
            MsgFrame frame;
            MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6139, packed, len);
            size_t size = len + 16;
            MSG_REPLY(origin, frame, size, "Control/PrintControl.c:1029");
            break;
        }
    }
    return 0;
}

static void ReplyGcodePhoto(int result, unsigned int *para, int origin)
{
    logcImpl(1, "Control/PrintControl.c:1045", "updata Get Sd Gcode Photo Result = %d", result);
    GcodePhotoInfoRes gcodePhotoInfoRes = GCODE_PHOTO_INFO_RES__INIT;
    gcodePhotoInfoRes.result = result;
    if (result != 0) {
        gcodePhotoInfoRes.start_pixel = *para;
        gcodePhotoInfoRes.end_pixel = para[1];
        gcodePhotoInfoRes.model_height = para[2];
        gcodePhotoInfoRes.layer_height = para[3];
    }
    unsigned char packed[8192] = {0};
    size_t len = gcode_photo_info_res__pack(&gcodePhotoInfoRes, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6141, packed, len);
    size_t size = len + 16;
    MSG_REPLY(origin, frame, size, "Control/PrintControl.c:1060");
}

static int SerialRecvGcodePhoto(char *data, int *len, unsigned int cmd, int origin)
{
    if (cmd != 103) {
        return 0;
    }
    if (strstr(data, "Unknown command") != NULL) {
        return 0;
    }
    logcImpl(1, "Control/PrintControl.c:1089", "recv len = %d", *len);
    if (!photoStarted) {
        memcpy(&photoRecvBuf[photoRecvLen], data, *len);
        photoRecvLen = *len + photoRecvLen;
    } else if (photoStarted) {
        memset(photoRecvBuf, 0, sizeof(photoRecvBuf));
        photoRecvLen = 0;
    }
    char *begin = strstr(photoRecvBuf, PHOTO_BEGIN);
    if (begin != NULL) {
        logcImpl(1, "Control/PrintControl.c:1106", "start get sd gcode normal image");
        if (access(FileManagerGetTmpOriginalPath(), F_OK) != 0) {
            char makeFolder[254] = {0};
            snprintf(makeFolder, sizeof(makeFolder), "mkdir -p %s", FileManagerGetTmpOriginalPath());
            char output[1024] = {0};
            if (!SystemCmdGetOutput(makeFolder, output, sizeof(output))) {
                logcImpl(2, "Control/PrintControl.c:1115", "system fail! res = %s\n", output);
            }
        }
        photoFd = open(FileManagerGetTmpTempImagePath(), O_RDWR | O_CREAT | O_TRUNC, 0777);
        if (photoFd < 0) {
            logcImpl(3, "Control/PrintControl.c:1122", "open %s failed.Fd = %d.", FileManagerGetTmpTempImagePath(),
                     photoFd);
        }
        photoParaCount = 0;
        memset(photoParaBuf, 0, sizeof(photoParaBuf));
        begin += strlen(PHOTO_BEGIN);
        char *end = strstr(begin, PHOTO_END);
        if (end != NULL) {
            int size = end - begin;
            memset(photoBuf, 0, sizeof(photoBuf));
            photoLen = size;
            memcpy(photoBuf, begin, photoLen);
            logcImpl(1, "Control/PrintControl.c:1136", "save image len = %d", photoLen);
            if (strstr(photoBuf, "no photo\n") != NULL || strstr(photoBuf, "PNG") == NULL) {
                logcImpl(2, "Control/PrintControl.c:1141", "There is no normal image for this gcode file\n");
                ReplyGcodePhoto(0, NULL, origin);
            } else if (strstr(photoBuf, "open failed") != NULL) {
                logcImpl(2, "Control/PrintControl.c:1146", "gcode file open failed = %s\n",
                         FileManagerGetTmpTempImagePath());
                ReplyGcodePhoto(0, NULL, origin);
            } else {
                char *pos = photoBuf;
                while (true) {
                    char *tab = strchr(pos, '\t');
                    if (tab == NULL) {
                        break;
                    }
                    int numberLen = tab - pos;
                    char number[numberLen + 1];
                    memset(number, 0, numberLen + 1);
                    memcpy(number, pos, numberLen);
                    photoParaBuf[photoParaCount] = (unsigned int)(atof(number) * 100.0 + 0.5);
                    pos = tab + 1;
                    photoParaCount++;
                    if (photoParaCount > 3) {
                        logcImpl(1, "Control/PrintControl.c:1166", "get user select gcode file photo");
                        for (int i = 0; i <= 3; i++) {
                            logcImpl(1, "Control/PrintControl.c:1168", "photoParaBuf[%d] = %d", i, photoParaBuf[i]);
                        }
                        int written = write(photoFd, pos, photoLen - (pos - photoBuf));
                        logcImpl(1, "Control/PrintControl.c:1172", "write image file len = %d", written);
                        if (written < 0) {
                            logcImpl(3, "Control/PrintControl.c:1175", "write %s send msg fail, %s\n",
                                     FileManagerGetTmpTempImagePath(), strerror(errno));
                        }
                        ReplyGcodePhoto(1, photoParaBuf, origin);
                        break;
                    }
                }
                logcImpl(1, "Control/PrintControl.c:1181", "save sd gcode normal image finish\n");
            }
            close(photoFd);
            photoFd = -1;
            memset(photoRecvBuf, 0, sizeof(photoRecvBuf));
            photoRecvLen = 0;
            return 0;
        }
        memset(photoBuf, 0, sizeof(photoBuf));
        photoLen = photoRecvLen - (begin - photoRecvBuf);
        memcpy(photoBuf, begin, photoLen);
        photoStarted = 1;
        return -1;
    }
    if (photoStarted) {
        char output[2048] = {0};
        memcpy(output, photoBuf, photoLen);
        memcpy(&output[photoLen], data, *len);
        int total = *len + photoLen;
        if (photoParaCount <= 3) {
            char *rest = output;
            while (true) {
                char *tab = strchr(rest, '\t');
                if (tab == NULL) {
                    break;
                }
                int numberLen = tab - rest;
                char number[numberLen + 1];
                memset(number, 0, numberLen + 1);
                memcpy(number, rest, numberLen);
                photoParaBuf[photoParaCount] = (unsigned int)(atof(number) * 100.0 + 0.5);
                rest = tab + 1;
                photoParaCount++;
                if (photoParaCount > 3) {
                    logcImpl(1, "Control/PrintControl.c:1225", "get user select gcode file photo");
                    for (int i = 0; i <= 3; i++) {
                        logcImpl(1, "Control/PrintControl.c:1227", "photoParaBuf[%d] = %d", i, photoParaBuf[i]);
                    }
                    break;
                }
            }
            memset(photoBuf, 0, sizeof(photoBuf));
            photoLen = total - (rest - output);
            memcpy(photoBuf, rest, photoLen);
        } else if ((size_t)total <= strlen(PHOTO_END)) {
            memset(photoBuf, 0, sizeof(photoBuf));
            photoLen = total;
            memcpy(photoBuf, output, photoLen);
        } else {
            int ready = total - strlen(PHOTO_END);
            int written = write(photoFd, output, ready);
            logcImpl(1, "Control/PrintControl.c:1245", "write image file len = %d", written);
            if (written < 0) {
                logcImpl(3, "Control/PrintControl.c:1248", "write %s send msg fail, %s\n",
                         FileManagerGetTmpTempImagePath(), strerror(errno));
            }
            memset(photoBuf, 0, sizeof(photoBuf));
            photoLen = strlen(PHOTO_END);
            memcpy(photoBuf, &output[ready], photoLen);
        }
        if (strstr(photoBuf, PHOTO_END) != NULL) {
            char head[100] = {0};
            lseek(photoFd, 0, SEEK_SET);
            ssize_t got = read(photoFd, head, sizeof(head));
            if (got < 0) {
                logcImpl(3, "Control/PrintControl.c:1263", "write %s send msg fail, %s\n",
                         FileManagerGetTmpTempImagePath(), strerror(errno));
            }
            char headText[got + 1];
            memset(headText, 0, got + 1);
            memcpy(headText, head, got);
            if (strstr(headText, "no photo\n") != NULL || strstr(photoBuf, "no photo\n") != NULL ||
                (strstr(headText, "PNG") == NULL && strstr(photoBuf, "PNG") == NULL)) {
                logcImpl(2, "Control/PrintControl.c:1273", "There is no normal image for this gcode file\n");
                ReplyGcodePhoto(0, NULL, origin);
            } else if (strstr(headText, "open failed") != NULL || strstr(photoBuf, "open failed") != NULL) {
                logcImpl(2, "Control/PrintControl.c:1278", "gcode file open failed = %s\n",
                         FileManagerGetTmpTempImagePath());
                ReplyGcodePhoto(0, NULL, origin);
            } else {
                ReplyGcodePhoto(1, photoParaBuf, origin);
            }
            close(photoFd);
            photoFd = -1;
            photoStarted = 0;
            memset(data, 0, 1024);
            memcpy(data, photoBuf, photoLen);
            *len = photoLen;
            logcImpl(1, "Control/PrintControl.c:1295", "save sd gcode normal image finish\n");
            return 0;
        }
        return -1;
    }
    return 0;
}

static int SerialRecvThumbnail(char *path, char *data, int *len, unsigned int cmd, char *gcode)
{
    if (cmd != 102) {
        return 0;
    }
    if (strstr(data, "Unknown command") != NULL) {
        return 0;
    }
    logcImpl(1, "Control/PrintControl.c:1328", "recv len = %d", *len);
    if (!thumbnailStarted) {
        memcpy(&thumbnailRecvBuf[thumbnailRecvLen], data, *len);
        thumbnailRecvLen = *len + thumbnailRecvLen;
    } else if (thumbnailStarted) {
        memset(thumbnailRecvBuf, 0, sizeof(thumbnailRecvBuf));
        thumbnailRecvLen = 0;
    }
    char *begin = strstr(thumbnailRecvBuf, THUMBNAIL_BEGIN);
    if (begin != NULL) {
        logcImpl(1, "Control/PrintControl.c:1345", "start get sd gcode thumbnail");
        if (access(FileManagerGetTmpHumbnailPath(), F_OK) != 0) {
            char makeFolder[254] = {0};
            snprintf(makeFolder, sizeof(makeFolder), "mkdir -p %s", FileManagerGetTmpHumbnailPath());
            char output[1024] = {0};
            if (!SystemCmdGetOutput(makeFolder, output, sizeof(output))) {
                logcImpl(2, "Control/PrintControl.c:1354", "system fail! res = %s\n", output);
            }
        }
        char *name = strchr(gcode, ' ') + 1;
        char *nameEnd = strchr(name, '\n');
        memset(thumbnailGcodeName, 0, sizeof(thumbnailGcodeName));
        memcpy(thumbnailGcodeName, name, nameEnd - name);
        logcImpl(1, "Control/PrintControl.c:1362", "saveThumbnailGcodeFileName = %s", thumbnailGcodeName);
        thumbnailInfo = GetFileInfoByName(FileManagerGetTmpGcodeFileInfoPath(), thumbnailGcodeName, &thumbnailLine);
        if (thumbnailInfo != NULL) {
            struct json_object *fileId = json_object_object_get(thumbnailInfo, "fileId");
            if (fileId != NULL || json_object_is_type(fileId, json_type_int)) {
                thumbnailFileId = json_object_get_int(fileId);
            } else {
                logcImpl(2, "Control/PrintControl.c:1370", "get file id error\n");
            }
            thumbnailObj = json_object_object_get(thumbnailInfo, "thumbnail");
        } else {
            logcImpl(2, "Control/PrintControl.c:1375", "find file fail to name = %s\n", thumbnailGcodeName);
        }
        logcImpl(1, "Control/PrintControl.c:1376", "saveThumbnailGcodeFileId = %d", thumbnailFileId);
        memset(thumbnailPath, 0, sizeof(thumbnailPath));
        snprintf(thumbnailPath, sizeof(thumbnailPath), "%s/image_file_%d.png", FileManagerGetTmpHumbnailPath(),
                 thumbnailFileId);
        logcImpl(1, "Control/PrintControl.c:1381", "save file id = %d, thumbnail path = %s", thumbnailFileId,
                 thumbnailPath);
        thumbnailFd = open(thumbnailPath, O_RDWR | O_CREAT | O_TRUNC, 0777);
        if (thumbnailFd < 0) {
            logcImpl(3, "Control/PrintControl.c:1386", "open %s failed.Fd = %d.", thumbnailPath, thumbnailFd);
        }
        begin += strlen(THUMBNAIL_BEGIN);
        char *end = strstr(begin, THUMBNAIL_END);
        if (end != NULL) {
            int size = end - begin;
            memset(thumbnailBuf, 0, sizeof(thumbnailBuf));
            thumbnailLen = size;
            memcpy(thumbnailBuf, begin, thumbnailLen);
            logcImpl(1, "Control/PrintControl.c:1398", "save image len = %d", thumbnailLen);
            if (strstr(thumbnailBuf, "no photo\n") != NULL || strstr(photoBuf, "PNG") == NULL) {
                logcImpl(2, "Control/PrintControl.c:1403", "There is no thumbnail for this gcode file\n");
                json_object_set_string(thumbnailObj, FileManagerGetDefaultFileIconPath());
                ReviseFileInfo(path, thumbnailLine, thumbnailInfo);
            } else if (strstr(thumbnailBuf, "open failed") != NULL) {
                logcImpl(2, "Control/PrintControl.c:1409", "gcode file open failed = %s\n", thumbnailGcodeName);
                json_object_set_string(thumbnailObj, FileManagerGetDefaultFileIconPath());
                ReviseFileInfo(path, thumbnailLine, thumbnailInfo);
            } else {
                int written = write(thumbnailFd, thumbnailBuf, thumbnailLen);
                logcImpl(1, "Control/PrintControl.c:1417", "write image file len = %d", written);
                if (written < 0) {
                    logcImpl(3, "Control/PrintControl.c:1420", "write %s send msg fail, %s\n", thumbnailPath,
                             strerror(errno));
                }
                json_object_set_string(thumbnailObj, thumbnailPath);
                ReviseFileInfo(path, thumbnailLine, thumbnailInfo);
                logcImpl(1, "Control/PrintControl.c:1425", "save sd gcode thumbnail finish\n");
            }
            close(thumbnailFd);
            thumbnailFd = -1;
            memset(thumbnailRecvBuf, 0, sizeof(thumbnailRecvBuf));
            thumbnailRecvLen = 0;
            thumbnailLine = 0;
            json_object_put(thumbnailInfo);
            return 0;
        }
        memset(thumbnailBuf, 0, sizeof(thumbnailBuf));
        thumbnailLen = thumbnailRecvLen - (begin - thumbnailRecvBuf);
        memcpy(thumbnailBuf, begin, thumbnailLen);
        thumbnailStarted = 1;
        return -1;
    }
    if (thumbnailStarted) {
        char output[2048] = {0};
        memcpy(output, thumbnailBuf, thumbnailLen);
        memcpy(&output[thumbnailLen], data, *len);
        int total = *len + thumbnailLen;
        if ((size_t)total <= strlen(THUMBNAIL_END)) {
            memset(thumbnailBuf, 0, sizeof(thumbnailBuf));
            thumbnailLen = total;
            memcpy(thumbnailBuf, output, thumbnailLen);
        } else {
            int ready = total - strlen(THUMBNAIL_END);
            int written = write(thumbnailFd, output, ready);
            logcImpl(1, "Control/PrintControl.c:1464", "write image file len = %d", written);
            if (written < 0) {
                logcImpl(3, "Control/PrintControl.c:1467", "write %s send msg fail, %s\n", thumbnailPath,
                         strerror(errno));
            }
            memset(thumbnailBuf, 0, sizeof(thumbnailBuf));
            thumbnailLen = strlen(THUMBNAIL_END);
            memcpy(thumbnailBuf, &output[ready], thumbnailLen);
        }
        if (strstr(thumbnailBuf, THUMBNAIL_END) != NULL) {
            char head[100] = {0};
            lseek(thumbnailFd, 0, SEEK_SET);
            ssize_t got = read(thumbnailFd, head, sizeof(head));
            if (got < 0) {
                logcImpl(3, "Control/PrintControl.c:1482", "write %s send msg fail, %s\n", thumbnailPath,
                         strerror(errno));
            }
            char headText[got + 1];
            memset(headText, 0, got + 1);
            memcpy(headText, head, got);
            if (strstr(headText, "no photo\n") != NULL || strstr(thumbnailBuf, "no photo\n") != NULL ||
                (strstr(headText, "PNG") == NULL && strstr(thumbnailBuf, "PNG") == NULL)) {
                logcImpl(2, "Control/PrintControl.c:1492", "There is no thumbnail for this gcode file\n");
                json_object_set_string(thumbnailObj, FileManagerGetDefaultFileIconPath());
                ReviseFileInfo(path, thumbnailLine, thumbnailInfo);
            } else if (strstr(headText, "open failed") != NULL) {
                logcImpl(2, "Control/PrintControl.c:1498", "gcode file open failed = %s\n", thumbnailGcodeName);
                json_object_set_string(thumbnailObj, FileManagerGetDefaultFileIconPath());
                ReviseFileInfo(path, thumbnailLine, thumbnailInfo);
            } else {
                json_object_set_string(thumbnailObj, thumbnailPath);
                ReviseFileInfo(path, thumbnailLine, thumbnailInfo);
            }
            close(thumbnailFd);
            thumbnailFd = -1;
            thumbnailStarted = 0;
            thumbnailLine = 0;
            json_object_put(thumbnailInfo);
            memset(data, 0, 1024);
            memcpy(data, thumbnailBuf, thumbnailLen);
            *len = thumbnailLen;
            logcImpl(1, "Control/PrintControl.c:1520", "save sd gcode Thumbnail finish\n");
            return 0;
        }
        return -1;
    }
    return 0;
}

void PrintControlWriteMsg(int fd, struct json_object *msg)
{
    const char *text = json_object_to_json_string_ext(msg, JSON_C_TO_STRING_NOSLASHESCAPE);
    if (write(fd, text, strlen(text)) < 0) {
        logcImpl(3, "Control/PrintControl.c:1540", "write send msg fail, %s\n", strerror(errno));
    }
    if (write(fd, "\r\n", 2) < 0) {
        logcImpl(3, "Control/PrintControl.c:1544", "write send msg fail, %s\n", strerror(errno));
    }
}

static int SaveSerialFileInfo(int fd, unsigned int *sum, char **pos)
{
    char *space = strchr(*pos, ' ');
    char *lineEnd = strstr(*pos, "\r\n");
    if (space != NULL && lineEnd != NULL) {
        struct json_object *info = json_object_new_object();
        (*sum)++;
        json_object_object_add(info, "fileId", json_object_new_int(*sum));
        int len = space - *pos;
        char name[len + 2];
        memset(name, 0, len + 2);
        if (**pos == '/') {
            memcpy(name, *pos, len);
        } else {
            name[0] = '/';
            memcpy(&name[1], *pos, len);
        }
        json_object_object_add(info, "fileName", json_object_new_string_len(name, strlen(name)));
        space++;
        len = lineEnd - space;
        char sizeText[len + 1];
        memcpy(sizeText, space, len);
        sizeText[len] = '\0';
        int fileSize = atoi(sizeText);
        json_object_object_add(info, "fileSize", json_object_new_int(fileSize));
        json_object_object_add(info, "cTime", json_object_new_int(0));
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
        logcImpl(1, "Control/PrintControl.c:1601", "fileId = %d, name = %s, fileSize = %d", *sum, name, fileSize);
        PrintControlWriteMsg(fd, info);
        json_object_put(info);
        *pos = lineEnd + 2;
        return 0;
    }
    return -1;
}

int PrintControlSetFileSum(char *path, int sum)
{
    logcImpl(1, "Control/PrintControl.c:1620", "Total number of files saved = %d", sum);
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(3, "Control/PrintControl.c:1624", "open %s error", path);
        return -1;
    }
    char *key = "fileSum";
    char text[2048] = {0};
    char cmd[2048] = {0};
    if (fgets(text, sizeof(text), file) != NULL) {
        struct json_object *root = json_tokener_parse(text);
        if (root != NULL) {
            struct json_object *value;
            json_object_object_get_ex(root, key, &value);
            json_object_set_int(value, sum);
            snprintf(cmd, sizeof(cmd), "sed -i -e '%dc %s' %s", 1,
                     json_object_to_json_string_ext(root, JSON_C_TO_STRING_NOSLASHESCAPE), path);
            logcImpl(1, "Control/PrintControl.c:1644", "system cmd str = %s", cmd);
            char output[1024] = {0};
            if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                logcImpl(2, "Control/PrintControl.c:1649", "system fail! res = %s\n", output);
                logcImpl(3, "Control/PrintControl.c:1650", "Modify Sd Gcode File Info %s path error", key);
            }
            json_object_put(root);
        } else {
            logcImpl(1, "Control/PrintControl.c:1654", "data conversion json error\n");
        }
    } else {
        logcImpl(1, "Control/PrintControl.c:1656", "file not read\n");
    }
    fclose(file);
    return 0;
}

int PrintControlGetFileSum(char *path)
{
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(3, "Control/PrintControl.c:1672", "open %s error", path);
        return -1;
    }
    int ret = 0;
    char text[2048] = {0};
    if (fgets(text, sizeof(text), file) != NULL) {
        struct json_object *root = json_tokener_parse(text);
        if (root != NULL) {
            struct json_object *value;
            json_object_object_get_ex(root, "fileSum", &value);
            ret = json_object_get_int(value);
            json_object_put(root);
            logcImpl(1, "Control/PrintControl.c:1687", "current save file total = %d", ret);
        } else {
            logcImpl(1, "Control/PrintControl.c:1689", "data conversion json error\n");
        }
    } else {
        logcImpl(1, "Control/PrintControl.c:1691", "file not read\n");
    }
    fclose(file);
    return ret;
}

static int SerialRecvFileList(char *path, char *data, int *len, unsigned int cmd)
{
    if (cmd != 101) {
        return 0;
    }
    if (strstr(data, "Unknown command") != NULL) {
        return 0;
    }
    logcImpl(1, "Control/PrintControl.c:1716", "recv buf = \n%s", data);
    if (!fileListStarted) {
        memcpy(&fileListRecvBuf[fileListRecvLen], data, *len);
        fileListRecvLen = *len + fileListRecvLen;
    } else if (fileListStarted) {
        memset(fileListRecvBuf, 0, sizeof(fileListRecvBuf));
        fileListRecvLen = 0;
    }
    char *begin = strstr(fileListRecvBuf, FILE_LIST_BEGIN);
    if (begin != NULL) {
        logcImpl(1, "Control/PrintControl.c:1733", "start get sd gcode file info");
        fileListFd = open(path, O_RDWR | O_CREAT, 0777);
        if (fileListFd < 0) {
            logcImpl(3, "Control/PrintControl.c:1739", "open %s failed.Fd = %d.", path, fileListFd);
        }
        lseek(fileListFd, 0, SEEK_END);
        fileSum = PrintControlGetFileSum(path);
        begin += strlen(FILE_LIST_BEGIN);
        char *end = strstr(begin, "End file list");
        if (end != NULL) {
            int size = end - begin;
            memset(fileListBuf, 0, sizeof(fileListBuf));
            memcpy(fileListBuf, begin, size);
            logcImpl(1, "Control/PrintControl.c:1752", "save image len = %d", size);
            char *pos = fileListBuf;
            while (true) {
                if (SaveSerialFileInfo(fileListFd, &fileSum, &pos) == -1) {
                    logcImpl(1, "Control/PrintControl.c:1759", "save sd gcode file info finish\n");
                    break;
                }
            }
            close(fileListFd);
            fileListFd = -1;
            memset(fileListRecvBuf, 0, sizeof(fileListRecvBuf));
            fileListRecvLen = 0;
            PrintControlSetFileSum(path, fileSum);
            return 0;
        }
        memset(fileListBuf, 0, sizeof(fileListBuf));
        int size = fileListRecvLen - (begin - fileListRecvBuf);
        memcpy(fileListBuf, begin, size);
        fileListStarted = 1;
        return -1;
    }
    if (fileListStarted) {
        char text[2048] = {0};
        memcpy(text, fileListBuf, strlen(fileListBuf));
        memcpy(&text[strlen(fileListBuf)], data, *len);
        char *pos = text;
        while (true) {
            if (SaveSerialFileInfo(fileListFd, &fileSum, &pos) == -1) {
                memset(fileListBuf, 0, sizeof(fileListBuf));
                memcpy(fileListBuf, pos, strlen(pos));
                break;
            }
        }
        if (strstr(fileListBuf, "End file list") != NULL) {
            close(fileListFd);
            fileListFd = -1;
            logcImpl(1, "Control/PrintControl.c:1807", "save sd gcode file info finish\n");
            PrintControlSetFileSum(path, fileSum);
        }
        if (strstr(fileListBuf, "ok") != NULL) {
            fileListStarted = 0;
            *len = strlen(fileListBuf);
            memset(data, 0, 1024);
            memcpy(data, fileListBuf, *len);
            return 0;
        }
        return -1;
    }
    return 0;
}

int PrintControlFlush(void)
{
    PrintControlFlushRequests();
    return 0;
}

static int SerialRecvData(char *data, int len)
{
    int lineNumber = 0;
    GcodeCmdResAnlSerialLineRequest(data, len, &lineNumber);
    GcodeCmdResAnlSerialPrintLine(serialPending.cmd, data, len);
    if (SerialRecvFileList(FileManagerGetTmpGcodeFileInfoPath(), data, &len, serialPending.cmd) == -1) {
        memset(serialRecvBuf, 0, sizeof(serialRecvBuf));
        serialRecvLen = 0;
        return -1;
    }
    if (SerialRecvThumbnail(FileManagerGetTmpGcodeFileInfoPath(), data, &len, serialPending.cmd, serialPending.gcode) ==
        -1) {
        memset(serialRecvBuf, 0, sizeof(serialRecvBuf));
        serialRecvLen = 0;
        return -1;
    }
    if (SerialRecvGcodePhoto(data, &len, serialPending.cmd, serialPending.origin) == -1) {
        memset(serialRecvBuf, 0, sizeof(serialRecvBuf));
        serialRecvLen = 0;
        return -1;
    }
    size_t room = sizeof(serialRecvBuf) - serialRecvLen;
    size_t size = room >= (size_t)len ? (size_t)len : room;
    memcpy(&serialRecvBuf[serialRecvLen], data, size);
    serialRecvLen += size;
    if (size == room) {
        logcImpl(2, "Control/PrintControl.c:1890", "Serial single frame data is too long");
        goto complete;
    }
    if (serialRecvBuf[serialRecvLen - 1] == '\n') {
        goto complete;
    }
    return -1;
complete:
    logcImpl(1, "Control/PrintControl.c:1899", "receive len = %d", serialRecvLen);
    logcImpl(0, "Control/PrintControl.c:1900", "receive data = \n%s", serialRecvBuf);
    char *rest = NULL;
    char *line = strtok_r(serialRecvBuf, "\n", &rest);
    while (line != NULL) {
        if (GcodeCmdResAnlSerialLineRepeat(line, strlen(line), lineNumber) == 0) {
            memset(serialResult, 0, sizeof(serialResult));
            line = strtok_r(NULL, "\n", &rest);
            continue;
        }
        if (GcodeCmdResAnlSerialPrintDone(line, strlen(line)) == 0) {
            memset(serialResult, 0, sizeof(serialResult));
            line = strtok_r(NULL, "\n", &rest);
            continue;
        }
        if (SerialCheckBusy(line, strlen(line)) == 0) {
            memset(serialResult, 0, sizeof(serialResult));
            line = strtok_r(NULL, "\n", &rest);
            continue;
        }
        if (GcodeCmdResAnlSerialAutoReport(line, strlen(line)) == 0) {
            memset(serialResult, 0, sizeof(serialResult));
            line = strtok_r(NULL, "\n", &rest);
            continue;
        }
        if (GcodeCmdResAnlSerialAutoLevelProgress(serialPending.cmd, line, strlen(line)) == 0) {
            memset(serialResult, 0, sizeof(serialResult));
            line = strtok_r(NULL, "\n", &rest);
            continue;
        }
        if (GcodeCmdResAnlSerialAutoPidProgress(serialPending.cmd, line, strlen(line)) == 0) {
            memset(serialResult, 0, sizeof(serialResult));
            line = strtok_r(NULL, "\n", &rest);
            continue;
        }
        if (GcodeCmdResAnlSerialWaitResume(line, strlen(line)) == 0) {
            memset(serialResult, 0, sizeof(serialResult));
            line = strtok_r(NULL, "\n", &rest);
            continue;
        }
        if (GcodeCmdResAnlSerialWaitFilament(line, strlen(line)) == 0) {
            memset(serialResult, 0, sizeof(serialResult));
            line = strtok_r(NULL, "\n", &rest);
            continue;
        }
        if (GcodeCmdResAnlSerialWaitHeat(line, strlen(line)) == 0) {
            memset(serialResult, 0, sizeof(serialResult));
            line = strtok_r(NULL, "\n", &rest);
            continue;
        }
        if (GcodeCmdResAnlSerialBoardStart(line, strlen(line)) == 0) {
            memset(serialResult, 0, sizeof(serialResult));
            line = strtok_r(NULL, "\n", &rest);
            continue;
        }
        if (GcodeCmdResAnlSerialBoardHalt(line, strlen(line)) == 0) {
            memset(serialResult, 0, sizeof(serialResult));
            line = strtok_r(NULL, "\n", &rest);
            continue;
        }
        char *pattern = "[BT]:[-|+]?[0-9]{1,3}.[0-9]{1,2} /[0-9]{1,2}.[0-9]{1,2}";
        SystemCmdMatch matches[5] = {0};
        if (SystemCmdRegexMatch(line, pattern, matches, 5) != 0 && strstr(line, "ok") == NULL) {
            GcodeCmdResAnlSerialTemps(line, strlen(line), 1);
            SerialPrinterBusy();
            memset(serialResult, 0, sizeof(serialResult));
            line = strtok_r(NULL, "\n", &rest);
            continue;
        }
        strcat(serialResult, line);
        strcat(serialResult, "\n");
        if (strstr(serialResult, "ok") != NULL) {
            if (serialPending.waiting != 0) {
                GcodeCmdResAnlSerialReplySwitch(serialPending, serialResult, strlen(serialResult), 1);
                FinishSerialRequest();
            } else if (strstr(data, "busy") == NULL) {
                logcImpl(2, "Control/PrintControl.c:2008", "Unprocessed return result !!! = %s", data);
            }
            memset(serialResult, 0, sizeof(serialResult));
        }
        line = strtok_r(NULL, "\n", &rest);
    }
    memset(serialRecvBuf, 0, sizeof(serialRecvBuf));
    serialRecvLen = 0;
    return 0;
}

int PrintControlQueueRequest(char *method, struct json_object *params, unsigned int replyCode, int origin)
{
    struct timeval tv;
    size_t len;
    const char *text;
    struct json_object *request;
    unsigned int id;
    KlipperRequest *req;

    if (PrintControlCountRequests() >= 50) {
        logcImpl(2, "Control/PrintControl.c:2033", "send gcode list full space!\n");
        if (params != NULL)
            json_object_put(params);
        return -1;
    }
    req = malloc(sizeof(*req));
    if (req == NULL) {
        logcImpl(2, "Control/PrintControl.c:2042", "Unable to allocate memory\n");
        if (params != NULL)
            json_object_put(params);
        return -1;
    }
    memset(req, 0, sizeof(*req));
    req->waiting = 1;
    req->resends = 1;
    req->timeout = 100;
    req->timeoutReload = req->timeout;
    req->origin = origin;
    req->replyCode = replyCode;
    gettimeofday(&tv, NULL);
    id = (tv.tv_sec % 1000) * 1000000 + tv.tv_usec;
    req->id = id;
    request = json_object_new_object();
    json_object_object_add(request, "id", json_object_new_int(req->id));
    json_object_object_add(request, "method", json_object_new_string(method));
    json_object_object_add(request, "params", params);
    text = json_object_to_json_string_ext(request, JSON_C_TO_STRING_NOSLASHESCAPE);
    len = strlen(text);
    req->text = malloc(len + 5);
    if (req->text != NULL) {
        memset(req->text, 0, len + 5);
        memcpy(req->text, text, len);
        req->text[len] = 0x03;
        req->textLen = len + 1;
        pthread_rwlock_wrlock(&sendGcodeListLock);
        ring_put_last(&req->list, &sendGcodeList);
        pthread_rwlock_unlock(&sendGcodeListLock);
    } else {
        logcImpl(2, "Control/PrintControl.c:2084", "Unable to allocate memory\n");
        free(req);
        req = NULL;
    }
    json_object_put(request);
    return 0;
}

int PrintControlDeleteRequest(KlipperRequest request)
{
    KlipperRequest *req;
    KlipperRequest *next;

    logcImpl(1, "Control/PrintControl.c:2100", "delete gcode cmd = %d\n", request.id);
    if (ring_is_empty(&sendGcodeList)) {
        logcImpl(2, "Control/PrintControl.c:2103", "linked list is empty\n");
        return 0;
    }
    pthread_rwlock_wrlock(&sendGcodeListLock);
    req = NULL;
    next = NULL;
    RING_EACH_TAKING(req, next, &sendGcodeList, list) {
        if (req->id == request.id) {
            ring_take_clear(&req->list);
            if (req->text != NULL) {
                free(req->text);
                req->text = NULL;
            }
            free(req);
            req = NULL;
            break;
        }
    }
    pthread_rwlock_unlock(&sendGcodeListLock);
    return 0;
}

int PrintControlFlushRequests(void)
{
    KlipperRequest *req;
    KlipperRequest *next;

    if (ring_is_empty(&sendGcodeList)) {
        logcImpl(2, "Control/PrintControl.c:2136", "linked list is empty\n");
        return 0;
    }
    pthread_rwlock_wrlock(&sendGcodeListLock);
    req = NULL;
    next = NULL;
    RING_EACH_TAKING(req, next, &sendGcodeList, list) {
        ring_take_clear(&req->list);
        if (req->text != NULL) {
            free(req->text);
            req->text = NULL;
        }
        free(req);
        req = NULL;
    }
    pthread_rwlock_unlock(&sendGcodeListLock);
    return 0;
}

void *KlipperCMD()
{
    bool first;
    KlipperRequest *req;
    KlipperRequest *next;

    pthread_setname_np(pthread_self(), "KlipperCMD");
    while (true) {
        usleep(100000);
        if (SocketKlipperIsConnected() && PrintControlRecvWatchdogExpired())
            SocketKlipperDisconnect();
        if (!SocketKlipperIsConnected()) {
            PrintControlResetRecvWatchdog();
            ShareStateSetKlipperReady(0);
            ShareStateSetConfigReady(0);
            logcImpl(3, "Control/PrintControl.c:2176",
                     "The socket connection is disconnected, try again after 1 seconds");
            sleep(1);
            logcImpl(3, "Control/PrintControl.c:2178", "reconnecting...\n");
            if (SocketKlipperConnect() == 0) {
                logcImpl(1, "Control/PrintControl.c:2180", "socket connection successful");
                PrintControlFlushRequests();
                AppPrintSetHandshakePending(1);
                GcodeCmdResAnlSetQueryConfigfile(true);
            } else {
                logcImpl(3, "Control/PrintControl.c:2190", "socket connection failed\n");
                AppPrintSetHandshakePending(0);
                continue;
            }
        }
        pthread_rwlock_wrlock(&sendGcodeListLock);
        first = true;
        req = NULL;
        next = NULL;
        RING_EACH_TAKING(req, next, &sendGcodeList, list) {
            if (req->waiting && first) {
                first = false;
                req->waiting = 0;
                logcImpl(0, "Control/PrintControl.c:2207", "send klipper cmd = %s\n", req->text);
                SocketKlipperWrite(req->text, req->textLen);
            }
        }
        pthread_rwlock_unlock(&sendGcodeListLock);
    }
}

int PrintControlRecvData(char *data, int len)
{
    char *frame;
    KlipperRequest *req;
    KlipperRequest *next;
    bool resend;

    if (klipperRecvLen + len >= sizeof(klipperRecvBuffer)) {
        memset(klipperRecvBuffer, 0, sizeof(klipperRecvBuffer));
        klipperRecvLen = 0;
        return 0;
    }
    memcpy(klipperRecvBuffer + klipperRecvLen, data, len);
    klipperRecvLen += len;
    if (klipperRecvBuffer[klipperRecvLen - 1] != 0x03)
        return -1;
    frame = klipperRecvBuffer;
    while (frame != NULL) {
        char *end = strchr(frame, 0x03);
        if (end == NULL)
            break;
        *end = '\0';
        struct json_object *msg = json_tokener_parse(frame);
        if (msg == NULL) {
            logcImpl(2, "Control/PrintControl.c:2255", "klipper recv data to json fail\n");
            frame = end + 1;
            continue;
        }
        struct json_object *idObj = json_object_object_get(msg, "id");
        if (idObj != NULL && json_object_is_type(idObj, json_type_int)) {
            int id = json_object_get_int(idObj);

            req = NULL;
            next = NULL;
            KlipperRequest found = {0};
            pthread_rwlock_wrlock(&sendGcodeListLock);
            RING_EACH_TAKING(req, next, &sendGcodeList, list) {
                if (req->id == (unsigned int)id) {
                    memcpy(&found, req, sizeof(found));
                    break;
                }
            }
            pthread_rwlock_unlock(&sendGcodeListLock);
            if (found.id == (unsigned int)id) {
                struct json_object *error = json_object_object_get(msg, "error");
                if (error != NULL && json_object_is_type(error, json_type_object)) {
                    struct json_object *errorItem = json_object_object_get(error, "error");
                    if (errorItem != NULL && json_object_is_type(errorItem, json_type_string)) {
                        const char *text = json_object_get_string(errorItem);
                        logcImpl(2, "Control/PrintControl.c:2290", "error = %s", text);
                    }
                    struct json_object *messageItem = json_object_object_get(error, "message");
                    if (messageItem != NULL && json_object_is_type(messageItem, json_type_string)) {
                        char *message = (char *)json_object_get_string(messageItem);
                        logcImpl(2, "Control/PrintControl.c:2296", "message = %s", message);
                        /* As stock, here and after the resend walk: a walk without a match leaves req on the list
                         * head's container, so resends is then a byte of serialSendCond. */
                        if (GcodeCmdResAnlClassifyFault(message, 0, req->resends) == 2) {
                            logcImpl(2, "Control/PrintControl.c:2298", "klipper recv data G28 retry\n");
                            resend = false;
                            pthread_rwlock_wrlock(&sendGcodeListLock);
                            RING_EACH_TAKING(req, next, &sendGcodeList, list) {
                                if (req->id == (unsigned int)id && req->resends != 0) {
                                    req->resends--;
                                    req->waiting = 1;
                                    resend = true;
                                }
                            }
                            pthread_rwlock_unlock(&sendGcodeListLock);
                            if (resend) {
                                json_object_put(msg);
                                frame = end + 1;
                                continue;
                            }
                            GcodeCmdResAnlClassifyFault(message, 1, req->resends);
                            SdPrintGcodeScript("M84");
                        }
                    }
                }
                if (found.replyCode > 5000 && found.replyCode <= 5999) {
                    const char *text = json_object_to_json_string(msg);
                    ControllerSyncPost((char *)text, found.replyCode);
                } else {
                    GcodeCmdResAnlReplySwitch(&found, msg);
                }
                PrintControlDeleteRequest(found);
            } else {
                logcImpl(2, "Control/PrintControl.c:2337",
                         "The command ID for the reply was not found in the send list\n");
            }
        } else {
            GcodeCmdResAnlProcessNotification(msg);
        }
        json_object_put(msg);
        frame = end + 1;
    }
    memset(klipperRecvBuffer, 0, sizeof(klipperRecvBuffer));
    klipperRecvLen = 0;
    return 0;
}

void *KlipperRecv()
{
    char buf[2048];
    ssize_t n;

    pthread_setname_np(pthread_self(), "KlipperRecv");
    while (true) {
        do {
            memset(buf, 0, sizeof(buf));
            n = SocketKlipperRead(buf, sizeof(buf));
        } while (n < 1);
        /* Stock's terminator, kept: after a full read it lands one past buf, on the low byte of n, already 0. */
        buf[n] = 0;
        PrintControlRecvData(buf, n);
        PrintControlResetRecvWatchdog();
    }
    return NULL;
}

int PrintKlipperInit(void)
{
    pthread_t recvThread;
    pthread_t cmdThread;
    int ret;

    logcImpl(1, "Control/PrintControl.c:2380", "Print Klipper Init");
    SocketKlipperConnect();
    SocketKlipperStartDebugThread();
    pthread_rwlock_init(&sendGcodeListLock, NULL);
    ring_clear(&sendGcodeList);
    ret = pthread_create(&recvThread, NULL, KlipperRecv, NULL);
    if (ret != 0)
        logcImpl(3, "Control/PrintControl.c:2392", "create socket recv pthread error!");
    ret = pthread_create(&cmdThread, NULL, KlipperCMD, NULL);
    if (ret != 0)
        logcImpl(3, "Control/PrintControl.c:2399", "create timeout resend pthread error!");
    logcImpl(1, "Control/PrintControl.c:2403", "print klipper ready handshake\n");
    AppPrintSetHandshakePending(1);
    GcodeCmdResAnlSetQueryConfigfile(true);
    GcodeCmdResAnlSetPowerLossCheck(true);
    return 0;
}
