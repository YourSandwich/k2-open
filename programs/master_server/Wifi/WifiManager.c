/* The queue to wifi-server, the program that runs the wireless network: passes the screen's questions on and the answers
 * back, and asks for the address every half minute. master-server 1.1.8.0's Wifi/WifiManager.c (0x127f64-0x129cf8),
 * 1:1 reference in stock's function order. In stock's log a "Res" is a question, an "Ans" its answer. GPLv3. */
#define _GNU_SOURCE
#include "WifiManager.h"

#include <errno.h>
#include <pthread.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <unistd.h>

#include "DataTrackingActivation.h"
#include "MasterServer.pb-c.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "ShareState.h"
#include "SystemServer.pb-c.h"
#include "logc.h"

enum { WIFI_QUEUE_IN = 0x010540e7, WIFI_QUEUE_OUT = 0x0105410f, QUEUE_FLAGS = 0x3b6, POLL_TICKS = 3000 };

static int wifiQueueIn = -1;
static int wifiQueueOut = -1;
static ManagerHandle wifiHandle;
static int wifiPollTicks;

static int WifiSend(void *msg, size_t len);
static int WifiSendToServer(void *msg, size_t len);

static void WifiOnServerTest(MsgFrame *msg)
{
    ServerTest *request = server_test__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Wifi/WifiManager.c:50", "unpack failed\n");
        return;
    }
    logcImpl(1, "Wifi/WifiManager.c:54", "dialogue = %s\n", request->dialogue);
    server_test__free_unpacked(request, NULL);
}

static void WifiOnManagerTest(MsgFrame *msg)
{
    ManagerTest *request = manager_test__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Wifi/WifiManager.c:68", "unpack failed\n");
        return;
    }
    logcImpl(1, "Wifi/WifiManager.c:72", "dialogue = %s\n", request->dialogue);
    manager_test__free_unpacked(request, NULL);
}

static void UserControlScanWifiAns(MsgFrame *msg)
{
    logcImpl(1, "Wifi/WifiManager.c:84", "User Control Scan Wifi Ans");
    NetworksInfo *request = networks_info__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Wifi/WifiManager.c:87", "unpack failed\n");
        return;
    }
    if (request->n_list == 0) {
        logcImpl(2, "Wifi/WifiManager.c:91", "Hotspot not scanned\n");
    } else {
        logcImpl(1, "Wifi/WifiManager.c:94", "user scan wifi list size = %d", request->n_list);
        logcImpl(1, "Wifi/WifiManager.c:95", "num / usage / frequency / signal / ssid / bssid");
        for (int i = 0; (size_t)i < request->n_list; i++) {
            logcImpl(1, "Wifi/WifiManager.c:103", "[%d]\t%d\t%s\t%s\t%s\t%s", i + 1, request->list[i]->wifiusage,
                     request->list[i]->frequer.data, request->list[i]->signal.data, request->list[i]->ssid.data,
                     request->list[i]->bssid.data);
        }
        logcImpl(1, "Wifi/WifiManager.c:105", "=====================================================\n");
    }
    MSG_FRAME_COPY(MSG_ORIGIN_WIFI, 8101, msg);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    networks_info__free_unpacked(request, NULL);
}

static void UserControlConnectNetworkAns(MsgFrame *msg)
{
    logcImpl(1, "Wifi/WifiManager.c:121", "User Control Connect Network Ans");
    GeneralRes *request = general_res__unpack(NULL, msg->len, msg->data);
    if (request != NULL) {
        DataTrackingActivationNetworkResult(request->result, NULL);
        if (request->result == 1) {
            MSG_FRAME_EMPTY(MSG_ORIGIN_WIFI, 108);
            WifiSendToServer(&frame, size);
        }
        general_res__free_unpacked(request, NULL);
    }
    MSG_FRAME_COPY(MSG_ORIGIN_WIFI, 8103, msg);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
}

static void UserControlConnectSaveNetworkAns(MsgFrame *msg)
{
    logcImpl(1, "Wifi/WifiManager.c:147", "User Control Connect Save Network Ans");
    GeneralRes *request = general_res__unpack(NULL, msg->len, msg->data);
    if (request != NULL) {
        DataTrackingActivationNetworkResult(request->result, NULL);
        if (request->result == 1) {
            MSG_FRAME_EMPTY(MSG_ORIGIN_WIFI, 108);
            WifiSendToServer(&frame, size);
        }
        general_res__free_unpacked(request, NULL);
    }
    MSG_FRAME_COPY(MSG_ORIGIN_WIFI, 8105, msg);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
}

static void UserControlGetWifiInfoAns(MsgFrame *msg)
{
    logcImpl(1, "Wifi/WifiManager.c:172", "User Control Get Wifi Info Ans");
    NetworksInfo *request = networks_info__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Wifi/WifiManager.c:175", "unpack failed\n");
        return;
    }
    logcImpl(1, "Wifi/WifiManager.c:179", "wifi state, state: %d", request->status);
    ShareStateSetWifiState(request->status);
    if (request->has_ssid && request->has_ip) {
        logcImpl(1, "Wifi/WifiManager.c:182", "wifi change, ssid = [%s], get connect ip = %s\n", request->ssid.data,
                 request->ip.data);
    }
    if (request->has_ip && request->ip.data != NULL && request->ip.len != 0) {
        DataTrackingActivationNetworkIp((char *)request->ip.data);
    }
    MSG_FRAME_COPY(MSG_ORIGIN_WIFI, 8107, msg);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    MSG_SEND(MSG_ORIGIN_APP, frame, size);
    networks_info__free_unpacked(request, NULL);
}

static void UserControlDisconnectNetworkAns(MsgFrame *msg)
{
    logcImpl(1, "Wifi/WifiManager.c:201", "User Control Disconnect Networ kAns");
    MSG_FRAME_COPY(MSG_ORIGIN_WIFI, 8109, msg);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
}

static void UserControlRemoveNetworkAns(MsgFrame *msg)
{
    logcImpl(1, "Wifi/WifiManager.c:214", "User Control Remove Network Ans");
    MSG_FRAME_COPY(MSG_ORIGIN_WIFI, 8111, msg);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
}

static void UserControlScanWifiRes(MsgFrame *msg)
{
    logcImpl(1, "Wifi/WifiManager.c:227", "User Control Scan wifi Res");
    MSG_FRAME_COPY(MSG_ORIGIN_WIFI, 102, msg);
    WifiSendToServer(&frame, size);
}

static void UserControlConnectNetworkRes(MsgFrame *msg)
{
    logcImpl(1, "Wifi/WifiManager.c:240", "User Control Connect Network Res");
    DataTrackingActivationNetworkStart(0);
    MSG_FRAME_COPY(MSG_ORIGIN_WIFI, 104, msg);
    WifiSendToServer(&frame, size);
}

static void UserControlConnectSaveNetworkRes(MsgFrame *msg)
{
    logcImpl(1, "Wifi/WifiManager.c:254", "User Control Connect Save Network Res");
    DataTrackingActivationNetworkStart(0);
    MSG_FRAME_COPY(MSG_ORIGIN_WIFI, 106, msg);
    WifiSendToServer(&frame, size);
}

static void UserControlGetWifiInfoRes(MsgFrame *msg)
{
    logcImpl(1, "Wifi/WifiManager.c:268", "User Control Get Wifi Info Res");
    MSG_FRAME_COPY(MSG_ORIGIN_WIFI, 108, msg);
    WifiSendToServer(&frame, size);
}

static void UserControlDisconnectNetworkRes(MsgFrame *msg)
{
    logcImpl(1, "Wifi/WifiManager.c:281", "User Control Disconnect Network Res");
    MSG_FRAME_COPY(MSG_ORIGIN_WIFI, 110, msg);
    WifiSendToServer(&frame, size);
}

static void UserControlRemoveNetworkRes(MsgFrame *msg)
{
    logcImpl(1, "Wifi/WifiManager.c:294", "User Control Remove Network Res");
    MSG_FRAME_COPY(MSG_ORIGIN_WIFI, 112, msg);
    WifiSendToServer(&frame, size);
}

static void WifiDispatch(void)
{
    MsgFrame msg;
    ssize_t size = msgrcv(wifiQueueIn, &msg, sizeof(msg), 0, 0);
    if (size > 0) {
        logcImpl(1, "Wifi/WifiManager.c:311", "package len = %ld, origin %d, cmd %d, message len %ld", size, msg.origin,
                 msg.cmd, msg.len);
        switch ((unsigned int)msg.cmd) {
        case 101:
            WifiOnServerTest(&msg);
            break;
        case 103:
            UserControlScanWifiAns(&msg);
            break;
        case 105:
            UserControlConnectNetworkAns(&msg);
            break;
        case 107:
            UserControlConnectSaveNetworkAns(&msg);
            break;
        case 109:
            UserControlGetWifiInfoAns(&msg);
            break;
        case 111:
            UserControlDisconnectNetworkAns(&msg);
            break;
        case 113:
            UserControlRemoveNetworkAns(&msg);
            break;
        case 8100:
            UserControlScanWifiRes(&msg);
            break;
        case 8102:
            UserControlConnectNetworkRes(&msg);
            break;
        case 8104:
            UserControlConnectSaveNetworkRes(&msg);
            break;
        case 8106:
            UserControlGetWifiInfoRes(&msg);
            break;
        case 8108:
            UserControlDisconnectNetworkRes(&msg);
            break;
        case 8110:
            UserControlRemoveNetworkRes(&msg);
            break;
        case 5000:
            WifiOnManagerTest(&msg);
            break;
        default:
            logcImpl(2, "Wifi/WifiManager.c:334", "msg cmd file !!! origin %d, cmd %d\n", msg.origin, msg.cmd);
            break;
        }
    }
}

static void WifiEmptyQueue(void)
{
    MsgFrame msg;
    ssize_t size;
    while (1) {
        size = msgrcv(wifiQueueIn, &msg, sizeof(msg), 0, IPC_NOWAIT);
        if (size == -1) {
            logcImpl(1, "Wifi/WifiManager.c:354", "The message queue has been emptied");
            break;
        }
    }
}

static void *WifiThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "WifiManager");
    wifiQueueIn = msgget(WIFI_QUEUE_IN, QUEUE_FLAGS);
    if (wifiQueueIn == -1) {
        logcImpl(3, "Wifi/WifiManager.c:373", "errno = %s\n", strerror(errno));
        logcImpl(3, "Wifi/WifiManager.c:374", "create manager msg queue fail\n");
    }
    wifiQueueOut = msgget(WIFI_QUEUE_OUT, QUEUE_FLAGS);
    if (wifiQueueOut == -1) {
        logcImpl(3, "Wifi/WifiManager.c:379", "errno = %s\n", strerror(errno));
        logcImpl(3, "Wifi/WifiManager.c:380", "create manager msg queue fail\n");
    }
    WifiEmptyQueue();
    while (1) {
        WifiDispatch();
        usleep(10000);
    }
    return NULL;
}

static int WifiPollInfo(void)
{
    wifiPollTicks++;
    if (wifiPollTicks >= POLL_TICKS) {
        wifiPollTicks = 0;
        if (ShareStateGetDeviceState().wifiState == 1 || ShareStateGetDeviceState().wifiState == 3) {
            MSG_FRAME_EMPTY(MSG_ORIGIN_WIFI, 108);
            WifiSendToServer(&frame, size);
        }
    }
    return 0;
}

static void *WifiPollThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "WifiRun");
    while (1) {
        WifiPollInfo();
        usleep(10000);
    }
    return NULL;
}

ManagerHandle *WifiManagerInit(void *arg)
{
    logcImpl(1, "Wifi/WifiManager.c:439", "wifi manager init");
    int ret = pthread_create(&wifiHandle.thread, NULL, WifiThread, arg);
    if (ret != 0) {
        logcImpl(3, "Wifi/WifiManager.c:443", "create pthread error!\n");
        return NULL;
    }
    pthread_t vc;
    ret = pthread_create(&vc, NULL, WifiPollThread, arg);
    if (ret != 0) {
        logcImpl(3, "Wifi/WifiManager.c:452", "create pthread error!\n");
        return NULL;
    }
    wifiHandle.send = WifiSend;
    return &wifiHandle;
}

static int WifiSend(void *msg, size_t len)
{
    if (wifiQueueIn == -1) {
        logcImpl(2, "Wifi/WifiManager.c:471", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(wifiQueueIn, msg, len, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "Wifi/WifiManager.c:478", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

static int WifiSendToServer(void *msg, size_t len)
{
    if (wifiQueueOut == -1) {
        logcImpl(2, "Wifi/WifiManager.c:494", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(wifiQueueOut, msg, len, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "Wifi/WifiManager.c:501", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

int WifiManagerExceptionHandleSemPost(void)
{
    return 0;
}
