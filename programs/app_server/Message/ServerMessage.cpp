/* Message/ServerMessage.cpp of stock 1.1.8.0's app-server, 0x5d010-0x5f758: takes master-server's messages, hands each to its
 * part, and asks for the printer's state at the start. Names but the file's are ours. GPLv3. */
#include "ServerMessage.h"

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <unistd.h>

#include <iostream>
#include <string>

#include "CxyQrCode.h"
#include "CxySelfChecking.h"
#include "FileManager.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "ShareStatePicture.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "crealityCloud.h"
#include "deviceinfo.h"
#include "getmethod.h"
#include "log.h"
#include "logc.h"
#include "multiColor.h"
#include "printinfo.h"
#include "systemconfig.h"
#include "upgrade.h"
#include "video.h"

enum { QUEUE_TO_MANAGER = 0x010540eb, QUEUE_IN = 0x01054115, QUEUE_TO_WEBRTC = 0x01054117, QUEUE_FLAGS = 0x3b6 };
enum { CLOUD_OFFLINE, CLOUD_CONNECTING, CLOUD_CONNECTED, CLOUD_BINDING, CLOUD_BOUND };

static int queueToManager = -1;
static int queueIn = -1;
static int queueToWebrtc = -1;
static bool running = true;
static pthread_t messageThread;
static SystemCmdShm stateShm;

static void SendCloudReady()
{
    MSG_FRAME_EMPTY(MSG_ORIGIN_APP_SERVER, 1002);
    SendToManager(&frame, size);
}

static void HandleCloudReset(MsgFrame *)
{
    int ret = crealitycloud_reset(GetCloudServer());
    GeneralRes res = GENERAL_RES__INIT;
    res.result = ret;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1142, general_res, &res);
    SendToManager(&frame, size);
}

static void HandleSelfTest(MsgFrame *msg)
{
    GeneralRes *res = general_res__unpack(NULL, msg->len, msg->data);
    if (res == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:61", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.cpp:64", "resonance result = %d", res->result);
    general_res__free_unpacked(res, NULL);
}

static void HandleResonance(MsgFrame *msg)
{
    GeneralRes *res = general_res__unpack(NULL, msg->len, msg->data);
    if (res == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:73", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.cpp:76", "resonance result = %d", res->result);
    if (res->result == 1) {
        SetChatteringOpt(2);
    } else if (res->result == 2) {
        SetChatteringOpt(1);
    } else if (res->result == 0) {
        SetChatteringOpt(0);
    }
    if (res->result == 1 || res->result == 0) {
        SelfChecking::GetInstance()->endChecking(CHECKING_RESONANCE);
    }
    general_res__free_unpacked(res, NULL);
}

static void HandleAutoLevel(MsgFrame *msg)
{
    ReportAutoLevelRes *res = report_auto_level_res__unpack(NULL, msg->len, msg->data);
    if (res == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:92", "unpack failed\n");
        return;
    }
    if (res->has_result) {
        logcImpl(1, "Message/ServerMessage.cpp:97", "autolevel result %d \n", res->result);
    }
    if (res->has_result && (res->result == 0 || res->result == 1)) {
        SelfChecking::GetInstance()->endChecking(CHECKING_LEVEL);
    }
    report_auto_level_res__free_unpacked(res, NULL);
}

static void HandlePowerLoss(MsgFrame *msg)
{
    PowerLossPrefer *prefer = power_loss_prefer__unpack(NULL, msg->len, msg->data);
    if (prefer == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:108", "unpack failed\n");
        return;
    }
    if (prefer->has_sw) {
        logcImpl(1, "Message/ServerMessage.cpp:114", "power loss prefer sw = %d", prefer->sw);
    }
    power_loss_prefer__free_unpacked(prefer, NULL);
}

static void HandleControlPrint(MsgFrame *msg)
{
    AppControlPrint *answer = app_control_print__unpack(NULL, msg->len, msg->data);
    if (answer == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:124", "unpack failed\n");
        return;
    }
    if (answer->has_result) {
        logcImpl(1, "Message/ServerMessage.cpp:131", "report app control print result = %d", answer->result);
    } else if (answer->refreshmaterial) {
        logcImpl(1, "Message/ServerMessage.cpp:135", "refresh rfid material result");
    }
    app_control_print__free_unpacked(answer, NULL);
}

static void HandlePosition(MsgFrame *msg)
{
    AxisPositionInfo *position = axis_position_info__unpack(NULL, msg->len, msg->data);
    if (position == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:144", "unpack failed\n");
        return;
    }
    char text[100];
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "X%.2f Y%.2f Z%.2f", position->x / 100.0, position->y / 100.0, position->z / 100.0);
    std::string current = text;
    crealitycloud_updateattr(ATTR_TELEMETRY, "curPosition", &current);
    logcImpl(1, "Message/ServerMessage.cpp:152", "cur local = %s", current.c_str());
    axis_position_info__free_unpacked(position, NULL);
}

static void HandleFileList(MsgFrame *msg)
{
    GetGcodeFIleList *list = get_gcode_file_list__unpack(NULL, msg->len, msg->data);
    if (list == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:160", "unpack failed\n");
        return;
    }
    std::string path = (char *)list->path.data;
    logcImpl(1, "Message/ServerMessage.cpp:168", "file path = %s", path.c_str());
    get_gcode_file_list__free_unpacked(list, NULL);
}

static void HandleUserInfo(MsgFrame *)
{
    GeneralRes res = GENERAL_RES__INIT;
    if (crealitycloud_download_userinfo() == 0) {
        res.result = 1;
        logcImpl(1, "Message/ServerMessage.cpp:179", "Get user info success!");
    } else {
        res.result = 0;
    }
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1136, general_res, &res);
    SendToManager(&frame, size);
}

static void HandleUploadVideo(MsgFrame *msg)
{
    SendString *text = send_string__unpack(NULL, msg->len, msg->data);
    if (text == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:195", "unpack failed\n");
        return;
    }
    std::string path((char *)text->str.data, text->str.len);
    logcImpl(1, "Message/ServerMessage.cpp:200", "voide file path = %s", path.c_str());
    Video_Upload_Local(path);
    send_string__free_unpacked(text, NULL);
}

static void HandleVideoReady(MsgFrame *msg)
{
    SendString *text = send_string__unpack(NULL, msg->len, msg->data);
    if (text == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:210", "unpack failed\n");
        return;
    }
    std::string path((char *)text->str.data, text->str.len);
    logcImpl(1, "Message/ServerMessage.cpp:215", "voide file path = %s", path.c_str());
    ProcVideoAddPrintid(path);
    send_string__free_unpacked(text, NULL);
}

static void HandleUploadLog(MsgFrame *msg)
{
    SendString *text = send_string__unpack(NULL, msg->len, msg->data);
    if (text == NULL) {
        logcImpl(2, "Message/ServerMessage.cpp:227", "unpack failed\n");
        return;
    }
    if (text->str.len && strcmp((char *)text->str.data, "stop") == 0) {
        Log_Upload_Stop();
    } else {
        int ret = Log_Upload_Local();
        logcImpl(1, "Message/ServerMessage.cpp:235", "response = %d", ret);
    }
    send_string__free_unpacked(text, NULL);
}

#define READ_STATE(picture)                                                                                            \
    if (stateShm.status != 1) {                                                                                        \
        stateShm = SystemCmdShmOpen("/device_state_sem", "/device_state_shm", 0, 0);                                   \
    }                                                                                                                  \
    ShareStatePicture picture = {};                                                                                    \
    SystemCmdShmRead(&stateShm, &picture, sizeof(picture))

static void HandleDeviceState(MsgFrame *)
{
    READ_STATE(picture);
    UpdateDeviceState(picture.deviceState);
}

static void HandleUpdataPara(MsgFrame *)
{
    READ_STATE(picture);
    UpdateUpdataPara(picture.updataPara);
}

static void HandleSystemConfig(MsgFrame *)
{
    READ_STATE(picture);
    UpdateSystemConfig(picture.systemConfig);
}

int CreateBindQrCode()
{
    std::string server = GetServerCode();
    std::string text = "https://qr.creality.com/scan-code?n=" + GetDeviceName() + "&e=" + server;
    logcImpl(0, "Message/ServerMessage.cpp:280", "qrcode Info = %s", text.c_str());
    CxyQrCode qrCode;
    int ret = qrCode.Create(FileManagerGetTmpBindQrcodePath(), text.c_str(), text.length());
    if (ret != 0) {
        logcImpl(2, "Message/ServerMessage.cpp:284", "Failed to create QR code\n");
    }
    return 0;
}

int HandleCloudState(int state)
{
    SetCloudState(state);
    int value;
    switch (state) {
    case CLOUD_OFFLINE:
        value = 6;
        break;
    case CLOUD_CONNECTING:
        value = 1;
        break;
    case CLOUD_CONNECTED:
        value = 2;
        break;
    case CLOUD_BINDING:
        value = 4;
        CreateBindQrCode();
        UserGetMaterialList(NULL);
        SendCloudReady();
        break;
    case CLOUD_BOUND:
        value = 4;
        break;
    default:
        value = 6;
        break;
    }
    logcImpl(1, "Message/ServerMessage.cpp:321", "mqtt connect state = %d", state);
    MutableTypeData data = MUTABLE_TYPE_DATA__INIT;
    data.has_int_v = 1;
    data.int_v = value;
    MSG_FRAME_PACK(MSG_ORIGIN_APP, 1006, mutable_type_data, &data);
    SendToManager(&frame, size);
    return 0;
}

static void HandleWebrtc(MsgFrame *msg)
{
    std::string text((char *)msg->data, msg->len);
    if (text == "ping") {
        logcImpl(1, "Message/ServerMessage.cpp:338", "receive webrtc connect msg");
        MsgFrame frame;
        MSG_FRAME_FILL(frame, 0, 0, "pong", 4);
        size_t size = 4 + offsetof(MsgFrame, data);
        SendToWebrtc(&frame, size);
        int value = 1;
        crealitycloud_updateattr(ATTR_STATE, "webrtcV2", &value);
    } else {
        crealitycloud_sendattr(text);
    }
}

static void HandlePrintObjects(MsgFrame *)
{
    UpdatePrintObjects();
}

static void HandleMessage()
{
    MsgFrame msg;
    ssize_t count = msgrcv(queueIn, &msg, sizeof(msg), 0, 0);
    if (count > 0) {
        switch (msg.cmd) {
        case 1131:
            HandleUploadLog(&msg);
            break;
        case 1003:
            HandleVideoReady(&msg);
            break;
        case 1133:
            HandleUploadVideo(&msg);
            break;
        case 1121:
            HandleDelayImage(&msg);
            break;
        case 1125:
            HandleAiControl(&msg);
            break;
        case 1128:
            HandleAutoLevel(&msg);
            break;
        case 1129:
            HandleResonance(&msg);
            break;
        case 1138:
            HandleNetworks(&msg);
            break;
        case 1109:
            HandleDeviceState(&msg);
            break;
        case 1004:
            HandlePrintWork(&msg);
            break;
        case 1105:
            HandleSystemConfig(&msg);
            break;
        case 1107:
            HandleUpdataPara(&msg);
            break;
        case 1141:
            HandleCloudReset(&msg);
            break;
        case 1140:
            HandleSelfTest(&msg);
            break;
        case 1114:
            HandleUpgradeCheck(&msg, true);
            break;
        case 1116:
            HandleUpgradeStart(&msg);
            break;
        case 1118:
            HandleUpgradeStop(&msg);
            break;
        case 1001:
            HandleUpgradeState(&msg);
            break;
        case 1002:
            HandleUpgradeReboot(&msg);
            break;
        case 1123:
            HandlePowerLoss(&msg);
            break;
        case 1103:
            HandleControlPrint(&msg);
            break;
        case 1111:
            HandleFileList(&msg);
            break;
        case 1113:
            HandlePosition(&msg);
            break;
        case 1135:
            HandleUserInfo(&msg);
            break;
        case 1148:
            HandleMaterialBoxes(&msg);
            break;
        case 1149:
            HandleModifyMaterial(&msg);
            break;
        case 1151:
            HandleMaterialBoxConfig(&msg);
            break;
        case 1154:
            UserGetMaterialList(&msg);
            break;
        case 1144:
            HandlePrintObjects(&msg);
            break;
        case 1099:
            HandleWebrtc(&msg);
            break;
        case 1100:
            break;
        default:
            logcImpl(2, "Message/ServerMessage.cpp:405", "msg cmd file !!! origin %d, cmd %d\n", msg.origin, msg.cmd);
            break;
        }
    }
}

static void EmptyQueue()
{
    MsgFrame msg;
    while (true) {
        int count = msgrcv(queueIn, &msg, sizeof(msg), 0, IPC_NOWAIT);
        if (count == -1) {
            logcImpl(1, "Message/ServerMessage.cpp:425", "The message queue has been emptied");
            break;
        }
    }
}

static void AskSystemConfig()
{
    MSG_FRAME_EMPTY(MSG_ORIGIN_APP_SERVER, 1104);
    SendToManager(&frame, size);
}

static void AskUpdataPara()
{
    MSG_FRAME_EMPTY(MSG_ORIGIN_APP_SERVER, 1106);
    SendToManager(&frame, size);
}

static void AskDeviceState()
{
    MSG_FRAME_EMPTY(MSG_ORIGIN_APP_SERVER, 1108);
    SendToManager(&frame, size);
}

static void AskPrefers()
{
    MsgFrame delayImage;
    MSG_FRAME_FILL_EMPTY(delayImage, MSG_ORIGIN_APP_SERVER, 1120);
    size_t delayImageSize = offsetof(MsgFrame, data);
    SendToManager(&delayImage, delayImageSize);
    MsgFrame powerLoss;
    MSG_FRAME_FILL_EMPTY(powerLoss, MSG_ORIGIN_APP_SERVER, 1122);
    size_t powerLossSize = offsetof(MsgFrame, data);
    SendToManager(&powerLoss, powerLossSize);
    MsgFrame aiControl;
    MSG_FRAME_FILL_EMPTY(aiControl, MSG_ORIGIN_APP_SERVER, 1124);
    size_t aiControlSize = offsetof(MsgFrame, data);
    SendToManager(&aiControl, aiControlSize);
}

static void AskNetworks()
{
    MSG_FRAME_EMPTY(MSG_ORIGIN_APP_SERVER, 1137);
    SendToManager(&frame, size);
}

static void PingWebrtc()
{
    MsgFrame frame;
    MSG_FRAME_FILL(frame, 0, 0, "ping", 4);
    size_t size = 4 + offsetof(MsgFrame, data);
    SendToWebrtc(&frame, size);
}

static void *MessageThread(void *)
{
    queueToManager = msgget(QUEUE_TO_MANAGER, QUEUE_FLAGS);
    if (queueToManager == -1) {
        logcImpl(3, "Message/ServerMessage.cpp:513", "errno = %s\n", strerror(errno));
        logcImpl(3, "Message/ServerMessage.cpp:514", "create manager msg queue fail\n");
    }
    queueIn = msgget(QUEUE_IN, QUEUE_FLAGS);
    if (queueIn == -1) {
        logcImpl(3, "Message/ServerMessage.cpp:519", "errno = %s\n", strerror(errno));
        logcImpl(3, "Message/ServerMessage.cpp:520", "create manager msg queue fail\n");
    }
    queueToWebrtc = msgget(QUEUE_TO_WEBRTC, QUEUE_FLAGS);
    if (queueToWebrtc == -1) {
        logcImpl(3, "Message/ServerMessage.cpp:525", "errno = %s\n", strerror(errno));
        logcImpl(3, "Message/ServerMessage.cpp:526", "create manager msg queue fail\n");
    }
    EmptyQueue();
    AskSystemConfig();
    AskUpdataPara();
    AskDeviceState();
    AskPrefers();
    AskNetworks();
    HandleCloudState(CLOUD_OFFLINE);
    AskMaterialBoxConfig();
    AskMaterialBoxes();
    PingWebrtc();
    while (running) {
        HandleMessage();
        usleep(10000);
    }
    return NULL;
}

pthread_t *ServerMessageInit()
{
    logcImpl(1, "Message/ServerMessage.cpp:557", "app server init");
    running = true;
    int ret = pthread_create(&messageThread, NULL, MessageThread, NULL);
    if (ret != 0) {
        logcImpl(3, "Message/ServerMessage.cpp:563", "create pthread error!\n");
        return NULL;
    }
    return &messageThread;
}

void ServerMessageStop()
{
    running = false;
    queueToManager = -1;
    queueToWebrtc = -1;
}

int SendToManager(void *msg, size_t size)
{
    if (queueToManager == -1) {
        logcImpl(2, "Message/ServerMessage.cpp:587", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(queueToManager, msg, size, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "Message/ServerMessage.cpp:594", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

int SendToWebrtc(void *msg, size_t size)
{
    if (queueToWebrtc == -1) {
        logcImpl(2, "Message/ServerMessage.cpp:604", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(queueToWebrtc, msg, size, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "Message/ServerMessage.cpp:611", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

int ServerMessageRelease()
{
    SystemCmdShmRelease(&stateShm);
    return 0;
}
