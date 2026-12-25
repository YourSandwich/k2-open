/* web-server 1.1.8.0's Message/ServerMessage.cpp (0xa0874-0xa3870): what master-server sends goes to the function for its
 * number, and changed files go to the page. GPLv3. */
#include "ServerMessage.h"

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/msg.h>
#include <unistd.h>

#include <iostream>
#include <string>

#include "Server/WebSocket.h"
#include "DataManager/AttributeProc.h"
#include "DataManager/CommondProc.h"
#include "DataManager/DataManager.h"
#include "Server/Httpd.h"
#include "Server/HttpdHandler.h"
#include "Server/WebrtcMsg.h"
#include "FileManager.h"
#include "MsgSend.h"
#include "ShareStatePicture.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "WebServer.pb-c.h"
#include "inotifytools.h"
#include "logc.h"

enum { MASTER_QUEUE_KEY = 0x10540ed, OWN_QUEUE_KEY = 0x1054116, WEBRTC_QUEUE_KEY = 0x1054118, PRINT_OBJECTS_SIZE = 0x100000 };

static int masterQueue = -1;
static int ownQueue = -1;
static int webrtcQueue = -1;
static pthread_t messageThreadId;
static SystemCmdShm printObjectShm;
static SystemCmdShm deviceStateShm;

static void procServerTest(MsgFrame *msg)
{
    ServerTest *test = server_test__unpack(NULL, msg->len, msg->data);
    if (test == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:49", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.cpp:53", "dialogue = %s\n", test->dialogue);
    server_test__free_unpacked(test, NULL);
    ServerTest answer = SERVER_TEST__INIT;
    answer.dialogue = (char *)"I am web server!";
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1801, server_test, &answer);
    sendToMaster(&frame, size);
}

static void procLocalGcode(MsgFrame *msg)
{
    SendString *string = send_string__unpack(NULL, msg->len, msg->data);
    if (string == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:96", "unpack failed\n");
        return;
    }
    std::string path((char *)string->str.data);
    logcImpl(1, "Message/ServerMessage.cpp:101", "file path = %s", path.c_str());
    int sum = DataManager::GetInstance()->sumFile(path);
    LocalGcodeInfo info = LOCAL_GCODE_INFO__INIT;
    info.has_optstart = 1;
    info.optstart = 1;
    info.has_optend = 1;
    info.optend = sum;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1828, local_gcode_info, &info);
    sendToMaster(&frame, size);
    send_string__free_unpacked(string, NULL);
}

static void procGcodeInfo(MsgFrame *msg)
{
    LocalGcodeInfo *info = local_gcode_info__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:128", "unpack failed\n");
        return;
    }
    char path[256] = {0};
    memcpy(path, info->cachepath.data, info->cachepath.len);
    std::string files = CommondProc::GetInstance()->getGcodeFiles(path);
    if (files.size() != 0) {
        WebSocket::GetInstance()->sendAll(files);
    }
    local_gcode_info__free_unpacked(info, NULL);
}

static void procAxisPosition(MsgFrame *msg)
{
    AxisPositionInfo *info = axis_position_info__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:153", "unpack failed\n");
        return;
    }
    AttributeProc::GetInstance()->setPosition(info);
    axis_position_info__free_unpacked(info, NULL);
}

static void procOtaInfo(MsgFrame *msg)
{
    logcImpl(1, "Message/ServerMessage.cpp:167", "User Get Upgrade Info Ans");
    UpgradeInfoList *info = upgrade_info_list__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:170", "unpack failed\n");
        return;
    }
    DataManager::GetInstance()->setOtaInfo(info);
    upgrade_info_list__free_unpacked(info, NULL);
}

static void procSystemConfig(MsgFrame *)
{
    if (deviceStateShm.status != 1) {
        deviceStateShm = SystemCmdShmOpen("/device_state_sem", "/device_state_shm", 0, 0);
    }
    ShareStatePicture picture = {};
    SystemCmdShmRead(&deviceStateShm, &picture, sizeof(picture));
    logcImpl(1, "Message/ServerMessage.cpp:194", "Manager Sync System Config");
    AttributeProc::GetInstance()->setSystemConfig(picture.systemConfig);
}

static void procUpdataPara(MsgFrame *)
{
    if (deviceStateShm.status != 1) {
        deviceStateShm = SystemCmdShmOpen("/device_state_sem", "/device_state_shm", 0, 0);
    }
    ShareStatePicture picture = {};
    SystemCmdShmRead(&deviceStateShm, &picture, sizeof(picture));
    logcImpl(1, "Message/ServerMessage.cpp:212", "Manager Sync Print Save Para");
    AttributeProc::GetInstance()->setUpdataPara(picture.updataPara);
}

static void procRfidResult(MsgFrame *msg)
{
    WebControlPrint *info = web_control_print__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:226", "unpack failed\n");
        return;
    }
    CommondProc::GetInstance()->setRfidResult(info);
    web_control_print__free_unpacked(info, NULL);
}

int logTemperatures(DeviceState state)
{
    char nozzle[256] = {0};
    for (int i = 0; i < 3; i++) {
        snprintf(nozzle + strlen(nozzle), 256, "%d=%d, ", i, state.nozzleTemp[i]);
    }
    logcImpl(0, "Message/ServerMessage.cpp:243", "[Heartbeat] nuzzle: %s", nozzle);
    char bed[512] = {0};
    for (int i = 0; i < 5; i++) {
        snprintf(bed + strlen(bed), 256, "%d=%d, ", i, state.bedTemp[i]);
    }
    logcImpl(0, "Message/ServerMessage.cpp:248", "[Heartbeat] hotbed: %s\n", bed);
    char chamber[512] = {0};
    for (int i = 0; i < 2; i++) {
        snprintf(chamber + strlen(chamber), 256, "%d=%d, ", i, state.chamberHeaterTemp[i]);
    }
    logcImpl(0, "Message/ServerMessage.cpp:253", "[Heartbeat] chamber: %s\n", chamber);
    return 0;
}

int logPowers(DeviceState state)
{
    char nozzle[256] = {0};
    for (int i = 0; i < 3; i++) {
        snprintf(nozzle + strlen(nozzle), 256, "%d=%d, ", i, state.nozzlePower[i]);
    }
    logcImpl(0, "Message/ServerMessage.cpp:268", "[Heartbeat] nuzzle power: %s", nozzle);
    char bed[512] = {0};
    for (int i = 0; i < 5; i++) {
        snprintf(bed + strlen(bed), 256, "%d=%d, ", i, state.bedPower[i]);
    }
    logcImpl(0, "Message/ServerMessage.cpp:273", "[Heartbeat] hotbed power: %s", bed);
    char chamber[512] = {0};
    for (int i = 0; i < 2; i++) {
        snprintf(chamber + strlen(chamber), 256, "%d=%d, ", i, state.chamberPower[i]);
    }
    logcImpl(0, "Message/ServerMessage.cpp:278", "[Heartbeat] chamber power: %s", chamber);
    return 0;
}

std::string faultToJson(DeviceState state)
{
    json_object *fault = json_object_new_object();
    json_object_object_add(fault, "errcode", json_object_new_int(state.fault.error));
    json_object_object_add(fault, "key", json_object_new_int(state.fault.code));
    std::string text = json_object_to_json_string(fault);
    json_object_put(fault);
    return text;
}

static void procDeviceState(MsgFrame *)
{
    if (deviceStateShm.status != 1) {
        deviceStateShm = SystemCmdShmOpen("/device_state_sem", "/device_state_shm", 0, 0);
    }
    ShareStatePicture picture = {};
    SystemCmdShmRead(&deviceStateShm, &picture, sizeof(picture));
    AttributeProc::GetInstance()->setDeviceState(picture.deviceState);
}

static void procPrintWork(MsgFrame *msg)
{
    PrintWorkInfo *info = print_work_info__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:326", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.cpp:330", "print work start id = %d", info->id);
    AttributeProc::GetInstance()->setPrintWork(info);
    print_work_info__free_unpacked(info, NULL);
}

static void procPrintId(MsgFrame *msg)
{
    if (msg->len == 0) {
        return;
    }
    std::string id((char *)msg->data, msg->len);
    logcImpl(1, "Message/ServerMessage.cpp:341", "print  id = %s", id.c_str());
    AttributeProc::GetInstance()->setPrintId(id);
}

static void procMaterials(MsgFrame *)
{
    logcImpl(1, "Message/ServerMessage.cpp:347", "SyncMaterial start");
    std::string materials = CommondProc::GetInstance()->getMaterials();
    if (materials.size() != 0) {
        WebSocket::GetInstance()->sendAll(materials);
    }
}

static void procManagerTest(MsgFrame *msg)
{
    ManagerTest *info = manager_test__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:363", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.cpp:367", "dialogue = %s\n", info->dialogue);
    manager_test__free_unpacked(info, NULL);
}

static void procDelayImagePrefer(MsgFrame *msg)
{
    DelayImagePrefer *info = delay_image_prefer__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:380", "unpack failed\n");
        return;
    }
    AttributeProc::GetInstance()->setDelayImagePrefer(info);
    delay_image_prefer__free_unpacked(info, NULL);
}

static void procAutoPidPrefer(MsgFrame *msg)
{
    TempAutoPidPreferList *info = temp_auto_pid_prefer_list__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:396", "unpack failed\n");
        return;
    }
    AttributeProc::GetInstance()->setAutoPidPrefer(info);
    temp_auto_pid_prefer_list__free_unpacked(info, NULL);
}

static void procAutoLevelResult(MsgFrame *msg)
{
    ReportAutoLevelRes *info = report_auto_level_res__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:412", "unpack failed\n");
        return;
    }
    AttributeProc::GetInstance()->setAutoLevelResult(info);
    report_auto_level_res__free_unpacked(info, NULL);
}

static void procUpgradeState(MsgFrame *msg)
{
    UpgradeInfoList *info = upgrade_info_list__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:428", "unpack failed\n");
        return;
    }
    AttributeProc::GetInstance()->setUpgradeState(info);
    upgrade_info_list__free_unpacked(info, NULL);
}

static void procPowerLossPrefer(MsgFrame *msg)
{
    PowerLossPrefer *info = power_loss_prefer__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:444", "unpack failed\n");
        return;
    }
    AttributeProc::GetInstance()->setPowerLossPrefer(info);
    power_loss_prefer__free_unpacked(info, NULL);
}

static void procAiControlPrefer(MsgFrame *msg)
{
    AiControlPrefer *info = ai_control_prefer__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:460", "unpack failed\n");
        return;
    }
    AttributeProc::GetInstance()->setAiControlPrefer(info);
    ai_control_prefer__free_unpacked(info, NULL);
}

static void procResonanceResult(MsgFrame *msg)
{
    GeneralRes *info = general_res__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:476", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.cpp:479", "resonance result = %d", info->result);
    DataManager::GetInstance()->setResonanceResult(info->result);
    general_res__free_unpacked(info, NULL);
}

static void procPrintObjects(MsgFrame *msg)
{
    if (printObjectShm.status != 1) {
        printObjectShm = SystemCmdShmOpen("/print_object_sem", "/print_object_shm", 0, 0);
    }
    char objects[PRINT_OBJECTS_SIZE] = {0};
    SystemCmdShmRead(&printObjectShm, objects, sizeof(objects));
    bool excludable = true;
    if (msg->len == 1 && strcmp((char *)msg->data, "0") == 0) {
        excludable = false;
    }
    DataManager::GetInstance()->setPrintObjects(objects, excludable);
}

static void procWebrtc(MsgFrame *msg)
{
    WebrtcMsg::GetInstance()->process(msg->origin, (char *)msg->data, msg->len);
}

static void procFault(MsgFrame *msg)
{
    int code = 0;
    char *description = NULL;
    char *text = (char *)msg->data;
    if (text) {
        char *tab = strchr(text, '\t');
        if (tab) {
            *tab = '\0';
            description = tab + 1;
        }
        code = atoi(text);
    }
    logcImpl(1, "Message/ServerMessage.cpp:528", "sync fault report, code = %d, desc = %s\n", code, description ? description : "");
    AttributeProc::GetInstance()->setFault(code, description);
}

static void procMessage()
{
    MsgFrame msg;
    int size = msgrcv(ownQueue, &msg, sizeof(msg), 0, 0);
    if (size > 0) {
        switch (msg.cmd) {
        case 1800:
            procServerTest(&msg);
            break;
        case 1701:
            procUpgradeState(&msg);
            break;
        case 1825:
            procAutoLevelResult(&msg);
            break;
        case 1805:
            procSystemConfig(&msg);
            break;
        case 1807:
            procUpdataPara(&msg);
            break;
        case 1803:
            procRfidResult(&msg);
            break;
        case 1809:
            procLocalGcode(&msg);
            break;
        case 1829:
            procGcodeInfo(&msg);
            break;
        case 1811:
            procAxisPosition(&msg);
            break;
        case 1819:
            procDeviceState(&msg);
            break;
        case 1703:
            procPrintWork(&msg);
            break;
        case 5000:
            procManagerTest(&msg);
            break;
        case 1822:
            procDelayImagePrefer(&msg);
            break;
        case 1824:
            procAutoPidPrefer(&msg);
            break;
        case 1813:
            procOtaInfo(&msg);
            break;
        case 1827:
            procPowerLossPrefer(&msg);
            break;
        case 1831:
            procAiControlPrefer(&msg);
            break;
        case 1837:
            procResonanceResult(&msg);
            break;
        case 1833:
            procPrintObjects(&msg);
            break;
        case 1839:
            UserGetMaterialBoxsResult(&msg);
            break;
        case 1840:
            procModifyMaterial(&msg);
            break;
        case 1842:
            procBoxConfig(&msg);
            break;
        case 1843:
            procPrintId(&msg);
            break;
        case 1844:
            procMaterials(&msg);
            break;
        case 1847:
            procFault(&msg);
            break;
        case 1099:
            procWebrtc(&msg);
            break;
        default:
            logcImpl(2, "Message/ServerMessage.cpp:580", "msg cmd file !!! origin %d, cmd %d\n", msg.origin, msg.cmd);
            break;
        }
    }
}

static void emptyQueue()
{
    MsgFrame msg;
    while (true) {
        int size = msgrcv(ownQueue, &msg, sizeof(msg), 0, IPC_NOWAIT);
        if (size == -1) {
            logcImpl(1, "Message/ServerMessage.cpp:600", "The message queue has been emptied");
            break;
        }
    }
}

static void askSystemConfig()
{
    MSG_FRAME_EMPTY(MSG_ORIGIN_WEB_SERVER, 1804);
    sendToMaster(&frame, size);
}

static void askUpdataPara()
{
    MSG_FRAME_EMPTY(MSG_ORIGIN_WEB_SERVER, 1806);
    sendToMaster(&frame, size);
}

static void askDeviceState()
{
    MSG_FRAME_EMPTY(MSG_ORIGIN_WEB_SERVER, 1818);
    sendToMaster(&frame, size);
}

static void askPrefers()
{
    MsgFrame delayImage;
    MSG_FRAME_FILL_EMPTY(delayImage, MSG_ORIGIN_WEB_SERVER, 1821);
    size_t delayImageSize = offsetof(MsgFrame, data);
    sendToMaster(&delayImage, delayImageSize);
    MsgFrame powerLoss;
    MSG_FRAME_FILL_EMPTY(powerLoss, MSG_ORIGIN_WEB_SERVER, 1826);
    size_t powerLossSize = offsetof(MsgFrame, data);
    sendToMaster(&powerLoss, powerLossSize);
    MsgFrame aiControl;
    MSG_FRAME_FILL_EMPTY(aiControl, MSG_ORIGIN_WEB_SERVER, 1830);
    size_t aiControlSize = offsetof(MsgFrame, data);
    sendToMaster(&aiControl, aiControlSize);
}

static void askAutoPidPrefer(int)
{
    TempAutoPidPreferList list = TEMP_AUTO_PID_PREFER_LIST__INIT;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1823, temp_auto_pid_prefer_list, &list);
    sendToMaster(&frame, size);
}

static void *messageThread(void *)
{
    masterQueue = msgget(MASTER_QUEUE_KEY, IPC_CREAT | 0666);
    if (masterQueue == -1) {
        logcImpl(3, "Message/ServerMessage.cpp:681", "errno = %s\n", strerror(errno));
        logcImpl(3, "Message/ServerMessage.cpp:682", "create manager msg queue fail\n");
    }
    ownQueue = msgget(OWN_QUEUE_KEY, IPC_CREAT | 0666);
    if (ownQueue == -1) {
        logcImpl(3, "Message/ServerMessage.cpp:687", "errno = %s\n", strerror(errno));
        logcImpl(3, "Message/ServerMessage.cpp:688", "create manager msg queue fail\n");
    }
    webrtcQueue = msgget(WEBRTC_QUEUE_KEY, IPC_CREAT | 0666);
    if (webrtcQueue == -1) {
        logcImpl(3, "Message/ServerMessage.cpp:693", "errno = %s\n", strerror(errno));
        logcImpl(3, "Message/ServerMessage.cpp:694", "create manager msg queue fail\n");
    }
    emptyQueue();
    askSystemConfig();
    askUpdataPara();
    askDeviceState();
    askPrefers();
    askAutoPidPrefer(1);
    askAutoPidPrefer(2);
    multiColorInit();
    while (true) {
        procMessage();
        usleep(10000);
    }
}

static void *httpThread(void *)
{
    Httpd httpd;
    httpd.start();
    return NULL;
}

static void *watchThread(void *)
{
    logcImpl(1, "Message/ServerMessage.cpp:733", "start get gcode file info");
    if (!inotifytools_initialize()) {
        logcImpl(2, "Message/ServerMessage.cpp:736", "%s\n", strerror(inotifytools_error()));
    }
    while (true) {
        if (access(FileManagerGetLocalGcodeFileInfoPath(), F_OK) == 0) {
            break;
        }
        usleep(10000);
    }
    if (!inotifytools_watch_recursively(FileManagerGetLocalGcodeFileInfoPath(), IN_CLOSE_WRITE)) {
        logcImpl(2, "Message/ServerMessage.cpp:747", "inotifytools_watch_recursively failed\n");
    }
    if (!inotifytools_watch_recursively(FileManagerGetPrintHistoryRecordPath(), IN_CLOSE_WRITE)) {
        logcImpl(2, "Message/ServerMessage.cpp:752", "inotifytools_watch_recursively failed\n");
    }
    if (!inotifytools_watch_file(FileManagerGetDelayImageInfoPath(), IN_CLOSE_WRITE)) {
        logcImpl(2, "Message/ServerMessage.cpp:757", "inotifytools_watch_file failed\n");
    }
    logcImpl(1, "Message/ServerMessage.cpp:762", "test sync local file info");
    logcImpl(1, "Message/ServerMessage.cpp:764", "start listening path");
    while (true) {
        struct inotify_event *event = inotifytools_next_event(-1);
        if (event == NULL) {
            sleep(2);
            logcImpl(3, "Message/ServerMessage.cpp:771", "File monitoring fails\n");
            continue;
        }
        char path[256] = {0};
        snprintf(path, sizeof(path), "%s%s", inotifytools_filename_from_wd(event->wd), event->name);
        logcImpl(1, "Message/ServerMessage.cpp:778", "change path = %s", path);
        std::string text = "";
        switch (event->mask) {
        case IN_CLOSE_WRITE:
            if (strstr(path, FileManagerGetLocalGcodePath())) {
                logcImpl(1, "Message/ServerMessage.cpp:788", "test sync local file info");
                text = CommondProc::GetInstance()->getGcodeFiles(FileManagerGetLocalGcodeFileInfoPath());
            } else if (strstr(path, FileManagerGetPrintHistoryRecordPath())) {
                text = CommondProc::GetInstance()->getHistory();
            } else if (strstr(path, FileManagerGetDelayImageInfoPath())) {
                text = CommondProc::GetInstance()->getElapseVideos();
            }
            break;
        default:
            logcImpl(1, "Message/ServerMessage.cpp:797", "event->mask = %d\n", event->mask);
            break;
        }
        if (text.size() != 0) {
            WebSocket::GetInstance()->sendAll(text);
        }
    }
}

pthread_t *ServerMessageInit(void *arg)
{
    logcImpl(1, "Message/ServerMessage.cpp:815", "Web server init");
    int ret = pthread_create(&messageThreadId, NULL, messageThread, NULL);
    if (ret != 0) {
        logcImpl(3, "Message/ServerMessage.cpp:819", "create pthread error!\n");
        return NULL;
    }
    pthread_t http;
    ret = pthread_create(&http, NULL, httpThread, arg);
    if (ret != 0) {
        logcImpl(3, "Message/ServerMessage.cpp:826", "create pthread error!\n");
        return NULL;
    }
    pthread_t watch;
    ret = pthread_create(&watch, NULL, watchThread, arg);
    if (ret != 0) {
        logcImpl(3, "Message/ServerMessage.cpp:834", "create pthread error!\n");
    }
    return &messageThreadId;
}

int sendToSelf(const MsgFrame *frame, size_t size)
{
    if (ownQueue == -1) {
        logcImpl(2, "Message/ServerMessage.cpp:850", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(ownQueue, frame, size, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "Message/ServerMessage.cpp:857", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

int sendToMaster(const MsgFrame *frame, size_t size)
{
    if (masterQueue == -1) {
        logcImpl(2, "Message/ServerMessage.cpp:873", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(masterQueue, frame, size, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "Message/ServerMessage.cpp:880", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

int sendMsgToWebrtc(const MsgFrame *frame, size_t size)
{
    if (webrtcQueue == -1) {
        logcImpl(2, "Message/ServerMessage.cpp:890", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(webrtcQueue, frame, size, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "Message/ServerMessage.cpp:897", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

int ServerMessageRelease()
{
    SystemCmdShmRelease(&printObjectShm);
    SystemCmdShmRelease(&deviceStateShm);
    return 0;
}
