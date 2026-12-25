/* Message/ServerMessage.c of stock 1.1.8.0's wifi-server: takes master-server's orders from its queue and hands them to
 * wifiServerWpa_T113.c. GPLv3. */
#include "ServerMessage.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/wait.h>
#include <unistd.h>

#include <json-c/json.h>

#include "FileManager.h"
#define MSG_FRAME_NUMBER unsigned int
#include "MsgFrame.h"
#include "SystemServer.pb-c.h"
#include "WifiServer.pb-c.h"
#include "WifiServerAddress.h" /* written by gen_address.py */
#include "logc.h"
#include "wifiServerWpa_T113.h"

enum { QUEUE_IN = 0x0105410f, QUEUE_OUT = 0x010540e7, QUEUE_FLAGS = 0x3b6 };
enum {
    MSG_SERVER_TEST = 100,
    MSG_SERVER_TEST_REPLY,
    MSG_SCAN,
    MSG_CONNECT = 104,
    MSG_CONNECT_SAVED = 106,
    MSG_GET_INFO = 108,
    MSG_DISCONNECT = 110,
    MSG_REMOVE = 112,
    MSG_MANAGER_TEST = 5000,
};

static int queueIn = -1;
static int queueOut = -1;
static pthread_t messageThread;

int PingCloud(void)
{
    int server;
    int isAgreed;
    struct json_object *root = json_object_from_file(FileManagerGetSystemConfigPath());
    if (root == NULL) {
        return -1;
    }
    struct json_object *user = json_object_object_get(root, "user_info");
    if (user != NULL) {
        struct json_object *setting = json_object_object_get(user, "deploy_setting");
        if (setting != NULL) {
            server = json_object_get_int(setting);
        } else {
            server = 0;
        }
        struct json_object *agreed = json_object_object_get(user, "agree_privacy");
        if (agreed != NULL) {
            isAgreed = json_object_get_int(agreed);
        } else {
            isAgreed = 0;
        }
    } else {
        server = 0;
        isAgreed = 0;
    }
    json_object_put(root);
    if (isAgreed == 0) {
        return -1;
    }
    pid_t pid = vfork();
    if (pid < 0) {
        logcImpl(3, "Message/ServerMessage.c:107", "vfork error");
        return -2;
    }
    if (pid == 0) {
        int null = open("/dev/null", O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (null == 0) {
            logcImpl(3, "Message/ServerMessage.c:117", "open /dev/null fail\n");
            return -2;
        }
        dup2(null, 1);
        close(null);
        char host[256];
        memset(host, 0, sizeof(host));
        switch (server) {
        default:
            strcat(host, "api.crealitycloud.cn");
            break;
        case 2:
            strcat(host, "api.crealitycloud.com");
            break;
        case 3:
            strcat(host, "admin-pre.crealitycloud.cn");
            break;
        case 4:
            strcat(host, "admin-pre.crealitycloud.com");
            break;
        case 5:
            strcat(host, "api-dev.crealitycloud.cn");
            break;
        case 6:
            strcat(host, TEST_SERVER);
            break;
        }
        if (execlp("ping", "ping", "-c", "1", host, NULL) < 0) {
            logcImpl(3, "Message/ServerMessage.c:130", "execlp error\n");
            dup2(1, 1);
            return -2;
        }
        dup2(1, 1);
    }
    int status;
    waitpid(pid, &status, 0);
    return status != 0 ? -1 : 0;
}

static void HandleServerTest(MsgFrame *msg)
{
    ServerTest *test = server_test__unpack(NULL, msg->len, msg->data);
    if (test == NULL) {
        logcImpl(2, "Message/ServerMessage.c:156", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:160", "dialogue = %s\n", test->dialogue);
    server_test__free_unpacked(test, NULL);
    ServerTest reply = SERVER_TEST__INIT;
    reply.dialogue = "I am wifi server!";
    unsigned char packed[MSG_FRAME_DATA] = {0};
    size_t len = server_test__pack(&reply, packed);
    MsgFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.mtype = 1;
    frame.origin = MSG_ORIGIN_WIFI_SERVER;
    frame.cmd = MSG_SERVER_TEST_REPLY;
    frame.len = len;
    memcpy(frame.data, packed, len < MSG_FRAME_DATA ? len : MSG_FRAME_DATA);
    SendToManager(&frame, len + offsetof(MsgFrame, data));
}

static void HandleScan(void)
{
    logcImpl(1, "Message/ServerMessage.c:182", "Wifi Scan Network List Req");
    UserScanNetworks();
}

static void HandleConnect(MsgFrame *msg)
{
    NetworksInfo *info = networks_info__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.c:196", "unpack failed\n");
        return;
    }
    int security = info->has_encrypttype ? (int)info->encrypttype : -1;
    if (!info->has_ssid || info->ssid.data == NULL || info->ssid.data[0] == 0) {
        logcImpl(2, "Message/ServerMessage.c:204", "Wifi Connect Network skip: invalid ssid\n");
        networks_info__free_unpacked(info, NULL);
        return;
    }
    char *password = NULL;
    if (info->has_pass && info->pass.data != NULL && info->pass.len != 0 && info->pass.data[0] != 0) {
        password = (char *)info->pass.data;
    }
    logcImpl(1, "Message/ServerMessage.c:215", "Wifi Connect Network ssid = %s, pass = %s", info->ssid.data,
             password != NULL ? password : "(none)");
    UserConnectNetworks((char *)info->ssid.data, password, security);
    networks_info__free_unpacked(info, NULL);
}

static void HandleConnectSaved(MsgFrame *msg)
{
    NetworksInfo *info = networks_info__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.c:231", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:235", "Wifi Connect Save Network ssid = %s", info->ssid.data);
    UserConnectSavedNetworks((char *)info->ssid.data);
    networks_info__free_unpacked(info, NULL);
}

static void HandleGetInfo(void)
{
    logcImpl(1, "Message/ServerMessage.c:249", "Wifi Get Device Wifi Info Req");
    UserGetDeviceWifiInfo();
}

static void HandleDisconnect(void)
{
    logcImpl(1, "Message/ServerMessage.c:261", "Wifi Disconnect Network Req");
    UserDisconnectNetworks();
}

static void HandleRemove(MsgFrame *msg)
{
    NetworksInfo *info = networks_info__unpack(NULL, msg->len, msg->data);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.c:275", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:279", "Wifi Remove Network ssid = %s", info->ssid.data);
    UserRemoveNetworks((char *)info->ssid.data, info->ssid.len);
    networks_info__free_unpacked(info, NULL);
}

static void HandleManagerTest(MsgFrame *msg)
{
    ManagerTest *test = manager_test__unpack(NULL, msg->len, msg->data);
    if (test == NULL) {
        logcImpl(2, "Message/ServerMessage.c:295", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:299", "dialogue = %s\n", test->dialogue);
    manager_test__free_unpacked(test, NULL);
}

static void HandleMessage(void)
{
    MsgFrame msg;
    int length = msgrcv(queueIn, &msg, sizeof(msg), 0, 0);
    if (length <= 0) {
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:314", "package len = %ld, origin %d, cmd %d, message len %ld", length,
             msg.origin, msg.cmd, msg.len);
    switch (msg.cmd) {
    case MSG_SERVER_TEST:
        HandleServerTest(&msg);
        break;
    case MSG_SCAN:
        HandleScan();
        break;
    case MSG_CONNECT:
        HandleConnect(&msg);
        break;
    case MSG_CONNECT_SAVED:
        HandleConnectSaved(&msg);
        break;
    case MSG_GET_INFO:
        HandleGetInfo();
        break;
    case MSG_DISCONNECT:
        HandleDisconnect();
        break;
    case MSG_REMOVE:
        HandleRemove(&msg);
        break;
    case MSG_MANAGER_TEST:
        HandleManagerTest(&msg);
        break;
    default:
        logcImpl(2, "Message/ServerMessage.c:330", "msg cmd file !!! origin %d, cmd %d\n", msg.origin, msg.cmd);
        break;
    }
}

static void EmptyQueue(void)
{
    MsgFrame msg;
    while (msgrcv(queueIn, &msg, sizeof(msg), 0, IPC_NOWAIT) != -1) {
    }
    logcImpl(1, "Message/ServerMessage.c:350", "The message queue has been emptied");
}

static void *MessageThread(void *arg)
{
    (void)arg;
    queueOut = msgget(QUEUE_OUT, QUEUE_FLAGS);
    if (queueOut == -1) {
        logcImpl(3, "Message/ServerMessage.c:368", "errno = %s\n", strerror(errno));
        logcImpl(3, "Message/ServerMessage.c:369", "create manager msg queue fail\n");
    }
    queueIn = msgget(QUEUE_IN, QUEUE_FLAGS);
    if (queueIn == -1) {
        logcImpl(3, "Message/ServerMessage.c:374", "errno = %s\n", strerror(errno));
        logcImpl(3, "Message/ServerMessage.c:375", "create manager msg queue fail\n");
    }
    EmptyQueue();
    while (1) {
        HandleMessage();
        usleep(10000);
    }
    return NULL;
}

pthread_t *ServerMessageInit(void *arg)
{
    pthread_t stateThread;
    logcImpl(1, "Message/ServerMessage.c:397", "wifi server init");
    if (pthread_create(&messageThread, NULL, MessageThread, arg) != 0) {
        logcImpl(3, "Message/ServerMessage.c:402", "create pthread error!\n");
        return NULL;
    }
    if (pthread_create(&stateThread, NULL, CheckWifiStateThread, arg) != 0) {
        logcImpl(3, "Message/ServerMessage.c:411", "create pthread error!\n");
    }
    return &messageThread;
}

int ServerMessageSend(void *msg, size_t len)
{
    if (queueIn == -1) {
        logcImpl(2, "Message/ServerMessage.c:427", "message queue or semaphore not created\n");
        return -1;
    }
    int sent = msgsnd(queueIn, msg, len, IPC_NOWAIT);
    if (sent == -1) {
        logcImpl(2, "Message/ServerMessage.c:434", "send msg fail, %s\n", strerror(errno));
    }
    return sent;
}

int SendToManager(void *msg, size_t len)
{
    if (queueOut == -1) {
        logcImpl(2, "Message/ServerMessage.c:450", "message queue or semaphore not created\n");
        return -1;
    }
    int sent = msgsnd(queueOut, msg, len, IPC_NOWAIT);
    if (sent == -1) {
        logcImpl(2, "Message/ServerMessage.c:457", "send msg fail, %s\n", strerror(errno));
    }
    return sent;
}

int ServerMessageRelease(void)
{
    WifiRelease();
    return 0;
}
