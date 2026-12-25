/* What the system reports over ubus: USB drive, network cable, cameras, laser and a scanner at the USB port, passed on
 * into the shared state; and a local socket that turns on a debug setting. master-server 1.1.8.0's
 * SysTransfer/SysTransfer.c (0x11542c-0x117510), 1:1 reference in stock's function order. GPLv3. */
#include "SysTransfer.h"

#include <errno.h>
#include <json-c/json.h>
#include <libubox/blobmsg_json.h>
#include <libubus.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "FileManager.h"
#include "MasterServer.pb-c.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "SystemServer.pb-c.h"
#include "logc.h"

/* Not from pthread.h: with _GNU_SOURCE the socket calls take another type, which gives other code than stock's. */
int pthread_setname_np(pthread_t thread, const char *name);

enum { SYSTRANSFER_QUEUE = 0x010540f1, QUEUE_FLAGS = 0x3b6 };

static int sysTransferQueue = -1;
static ManagerHandle sysTransferHandle;
static struct ubus_context *ubusContext;

static int SysTransferSend(void *msg, size_t len);

static void SysTransferOnTest(MsgFrame *msg)
{
    ManagerTest *request = manager_test__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "SysTransfer/SysTransfer.c:60", "unpack failed\n");
        return;
    }
    logcImpl(1, "SysTransfer/SysTransfer.c:64", "dialogue = %s\n", request->dialogue);
    manager_test__free_unpacked(request, NULL);
}

static void SysTransferDispatch(void)
{
    MsgFrame msg;
    ssize_t size = msgrcv(sysTransferQueue, &msg, sizeof(msg), 0, 0);
    if (size > 0) {
        logcImpl(1, "SysTransfer/SysTransfer.c:80", "package len = %ld, origin %d, cmd %d, message len %ld", size,
                 msg.origin, msg.cmd, msg.len);
        switch (msg.cmd) {
        case 5000:
            SysTransferOnTest(&msg);
            break;
        default:
            logcImpl(2, "SysTransfer/SysTransfer.c:88", "msg cmd file !!! origin %d, cmd %d\n", msg.origin, msg.cmd);
            break;
        }
    }
}

static void *SysTransferThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "SysTransfer");
    sysTransferQueue = msgget(SYSTRANSFER_QUEUE, QUEUE_FLAGS);
    if (sysTransferQueue == -1) {
        logcImpl(3, "SysTransfer/SysTransfer.c:108", "errno = %s\n", strerror(errno));
        logcImpl(3, "SysTransfer/SysTransfer.c:109", "create manager msg queue fail\n");
    }
    while (1) {
        SysTransferDispatch();
        usleep(10000);
    }
    return NULL;
}

static void OnKeyboardState(char *text)
{
    struct json_object *root = json_tokener_parse(text);
    if (root == NULL) {
        return;
    }
    logcImpl(1, "SysTransfer/SysTransfer.c:131", "get scanner connect state\n");
    if (json_object_is_type(root, json_type_object)) {
        struct json_object *usbKeyboardPlugged = json_object_object_get(root, "usb_keyboard_plugged");
        if (usbKeyboardPlugged != NULL && json_object_is_type(usbKeyboardPlugged, json_type_int)) {
            int plugged = json_object_get_int(usbKeyboardPlugged);
            logcImpl(1, "SysTransfer/SysTransfer.c:138", "scanner plugged = %d\n", plugged);
            ShareStateSetScannerPlugged(plugged);
        } else {
            logcImpl(2, "SysTransfer/SysTransfer.c:141", "plugged Obj fail\n");
        }
    }
    json_object_put(root);
}

static void OnLaserState(char *text)
{
    struct json_object *root = json_tokener_parse(text);
    if (root == NULL) {
        return;
    }
    logcImpl(1, "SysTransfer/SysTransfer.c:157", "get laser connect state\n");
    if (json_object_is_type(root, json_type_object)) {
        struct json_object *laserPlugged = json_object_object_get(root, "laser_plugged");
        if (laserPlugged != NULL && json_object_is_type(laserPlugged, json_type_int)) {
            int plugged = json_object_get_int(laserPlugged);
            logcImpl(1, "SysTransfer/SysTransfer.c:164", "laser plugged = %d\n", plugged);
            ShareStateSetLaserIsExist(plugged);
        } else {
            logcImpl(2, "SysTransfer/SysTransfer.c:167", "plugged Obj fail\n");
        }
    }
    json_object_put(root);
}

static void OnUdiskState(char *text)
{
    struct json_object *root = json_tokener_parse(text);
    if (root == NULL) {
        return;
    }
    logcImpl(1, "SysTransfer/SysTransfer.c:183", "get udisk mount state");
    if (json_object_is_type(root, json_type_object)) {
        struct json_object *udisks = json_object_object_get(root, "udisks");
        if (udisks != NULL && json_object_is_type(udisks, json_type_object)) {
            struct json_object *udisk = json_object_object_get(udisks, "udisk_0");
            if (udisk != NULL && json_object_is_type(udisk, json_type_object)) {
                char *path = FileManagerGetMntExUDISKPath();
                memset(path, 0, strlen(path));
                struct json_object *mount = json_object_object_get(udisk, "mount");
                if (mount != NULL && json_object_is_type(mount, json_type_int)) {
                    int mounted = json_object_get_int(mount);
                    logcImpl(1, "SysTransfer/SysTransfer.c:201", "udisk mount = %d", mounted);
                    ShareStateSetUdiskMounted(mounted, 0);
                    ShareStateSetScanFileProgress(1, 1);
                } else {
                    logcImpl(2, "SysTransfer/SysTransfer.c:205", "mount Obj fail\n");
                }
                struct json_object *pathObj = json_object_object_get(udisk, "path");
                if (pathObj != NULL && json_object_is_type(pathObj, json_type_string)) {
                    memcpy(path, json_object_get_string(pathObj), json_object_get_string_len(pathObj));
                    logcImpl(1, "SysTransfer/SysTransfer.c:212", "updata udisk path = %s", path);
                } else {
                    logcImpl(2, "SysTransfer/SysTransfer.c:214", "path Obj fail\n");
                }
                ShareStateSetUdiskPath(path);
                SendString sendString = SEND_STRING__INIT;
                sendString.str.data = (uint8_t *)path;
                sendString.str.len = strlen(path);
                MSG_FRAME_PACK(MSG_ORIGIN_SYSTRANSFER, 5005, send_string, &sendString);
                MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
            } else {
                logcImpl(2, "SysTransfer/SysTransfer.c:228", "udisk_0 Obj fail\n");
            }
        } else {
            logcImpl(2, "SysTransfer/SysTransfer.c:230", "udisks Obj fail\n");
        }
    }
    json_object_put(root);
}

static void OnEthernetState(char *text)
{
    struct json_object *root = json_tokener_parse(text);
    if (root == NULL) {
        return;
    }
    logcImpl(1, "SysTransfer/SysTransfer.c:246", "get ethernet connect state");
    if (json_object_is_type(root, json_type_object)) {
        struct json_object *pluggedObj = json_object_object_get(root, "plugged");
        if (pluggedObj != NULL && json_object_is_type(pluggedObj, json_type_int)) {
            int plugged = json_object_get_int(pluggedObj);
            logcImpl(1, "SysTransfer/SysTransfer.c:253", "ethernet plugged = %d", plugged);
            ShareStateSetEthernetPlugged(plugged);
            MSG_FRAME_EMPTY(MSG_ORIGIN_SYSTRANSFER, 8106);
            MSG_SEND(MSG_ORIGIN_WIFI, frame, size);
        } else {
            logcImpl(2, "SysTransfer/SysTransfer.c:260", "plugged Obj fail\n");
        }
    }
    json_object_put(root);
}

static void OnCameraState(char *text)
{
    struct json_object *root = json_tokener_parse(text);
    if (root == NULL) {
        return;
    }
    logcImpl(1, "SysTransfer/SysTransfer.c:276", "get camera connect state");
    if (json_object_is_type(root, json_type_object)) {
        struct json_object *cameras = json_object_object_get(root, "cameras");
        if (cameras != NULL && json_object_is_type(cameras, json_type_object)) {
            struct json_object *cameraMain = json_object_object_get(cameras, "camera_main");
            if (cameraMain != NULL && json_object_is_type(cameraMain, json_type_object)) {
                struct json_object *onlineObj = json_object_object_get(cameraMain, "online");
                if (onlineObj != NULL && json_object_is_type(onlineObj, json_type_int)) {
                    int online = json_object_get_int(onlineObj);
                    logcImpl(1, "SysTransfer/SysTransfer.c:291", "camera_main online = %d", online);
                    ShareStateSetCameraIsExist(online, 0);
                    char *mark = "/tmp/camera_main";
                    if (online == 1) {
                        if (access(mark, F_OK) != 0) {
                            system("touch /tmp/camera_main");
                        }
                        char model[32] = {0};
                        if (SaveFileGetCameraModel(0, model, sizeof(model)) == 0) {
                            SaveFileUpdateCamDetectConfig(model);
                        }
                    } else if (access(mark, F_OK) == 0) {
                        remove(mark);
                    }
                } else {
                    logcImpl(2, "SysTransfer/SysTransfer.c:308", "online Obj fail\n");
                }
            } else {
                logcImpl(2, "SysTransfer/SysTransfer.c:310", "camera_main Obj fail\n");
            }
            struct json_object *cameraSub = json_object_object_get(cameras, "camera_sub");
            if (cameraSub != NULL && json_object_is_type(cameraSub, json_type_object)) {
                struct json_object *onlineObj = json_object_object_get(cameraSub, "online");
                if (onlineObj != NULL && json_object_is_type(onlineObj, json_type_int)) {
                    int online = json_object_get_int(onlineObj);
                    logcImpl(1, "SysTransfer/SysTransfer.c:320", "camera_sub online = %d", online);
                    ShareStateSetCameraIsExist(online, 1);
                } else {
                    logcImpl(2, "SysTransfer/SysTransfer.c:323", "online Obj fail\n");
                }
            } else {
                logcImpl(2, "SysTransfer/SysTransfer.c:325", "camera_sub Obj fail\n");
            }
        } else {
            logcImpl(2, "SysTransfer/SysTransfer.c:327", "cameras Obj fail\n");
        }
    }
    json_object_put(root);
}

static int KeyboardEvent(struct ubus_context *ctx, struct ubus_object *obj, struct ubus_request_data *req,
                         const char *method, struct blob_attr *msg)
{
    (void)ctx;
    (void)obj;
    (void)req;
    (void)method;
    if (msg == NULL) {
        return -1;
    }
    char *text = blobmsg_format_json_indent(msg, true, 0);
    logcImpl(1, "SysTransfer/SysTransfer.c:345", "\n%s\n", text);
    OnKeyboardState(text);
    free(text);
    return 0;
}

static void KeyboardReply(struct ubus_request *req, int type, struct blob_attr *msg)
{
    (void)req;
    (void)type;
    if (msg == NULL) {
        return;
    }
    char *text = blobmsg_format_json_indent(msg, true, 0);
    logcImpl(1, "SysTransfer/SysTransfer.c:362", "\n%s\n", text);
    OnKeyboardState(text);
    free(text);
}

static struct ubus_subscriber keyboardSubscriber = {.cb = KeyboardEvent};

static void SubscribeKeyboard(void)
{
    uint32_t id;
    if (ubus_lookup_id(ubusContext, "usb_keyboard", &id) != 0) {
        logcImpl(2, "SysTransfer/SysTransfer.c:385", "Failed to look up usb_keyboard object\n");
        return;
    }
    ubus_invoke(ubusContext, id, "status", NULL, KeyboardReply, NULL, 1000);
    int ret = ubus_register_subscriber(ubusContext, &keyboardSubscriber);
    if (ret != 0) {
        logcImpl(2, "SysTransfer/SysTransfer.c:393", "Failed to add ubus_register_subscriber: %s\n",
                 ubus_strerror(ret));
    }
    ret = ubus_subscribe(ubusContext, &keyboardSubscriber, id);
    if (ret != 0) {
        logcImpl(2, "SysTransfer/SysTransfer.c:397", "Failed to ubus_subscribe: %s\n", ubus_strerror(ret));
    }
}

static int LaserEvent(struct ubus_context *ctx, struct ubus_object *obj, struct ubus_request_data *req,
                      const char *method, struct blob_attr *msg)
{
    (void)ctx;
    (void)obj;
    (void)req;
    (void)method;
    if (msg == NULL) {
        return -1;
    }
    char *text = blobmsg_format_json_indent(msg, true, 0);
    logcImpl(1, "SysTransfer/SysTransfer.c:411", "\n%s\n", text);
    OnLaserState(text);
    free(text);
    return 0;
}

static void LaserReply(struct ubus_request *req, int type, struct blob_attr *msg)
{
    (void)req;
    (void)type;
    if (msg == NULL) {
        return;
    }
    char *text = blobmsg_format_json_indent(msg, true, 0);
    logcImpl(1, "SysTransfer/SysTransfer.c:428", "\n%s\n", text);
    OnLaserState(text);
    free(text);
}

static struct ubus_subscriber laserSubscriber = {.cb = LaserEvent};

static void SubscribeLaser(void)
{
    uint32_t id;
    if (ubus_lookup_id(ubusContext, "laser", &id) != 0) {
        logcImpl(2, "SysTransfer/SysTransfer.c:451", "Failed to look up laser object\n");
        return;
    }
    ubus_invoke(ubusContext, id, "status", NULL, LaserReply, NULL, 1000);
    int ret = ubus_register_subscriber(ubusContext, &laserSubscriber);
    if (ret != 0) {
        logcImpl(2, "SysTransfer/SysTransfer.c:459", "Failed to add ubus_register_subscriber: %s\n",
                 ubus_strerror(ret));
    }
    ret = ubus_subscribe(ubusContext, &laserSubscriber, id);
    if (ret != 0) {
        logcImpl(2, "SysTransfer/SysTransfer.c:463", "Failed to ubus_subscribe: %s\n", ubus_strerror(ret));
    }
}

static int UdiskEvent(struct ubus_context *ctx, struct ubus_object *obj, struct ubus_request_data *req,
                      const char *method, struct blob_attr *msg)
{
    (void)ctx;
    (void)obj;
    (void)req;
    (void)method;
    if (msg == NULL) {
        return -1;
    }
    char *text = blobmsg_format_json_indent(msg, true, 0);
    logcImpl(1, "SysTransfer/SysTransfer.c:477", "\n%s", text);
    OnUdiskState(text);
    free(text);
    return 0;
}

static void UdiskReply(struct ubus_request *req, int type, struct blob_attr *msg)
{
    (void)req;
    (void)type;
    if (msg == NULL) {
        return;
    }
    char *text = blobmsg_format_json_indent(msg, true, 0);
    logcImpl(1, "SysTransfer/SysTransfer.c:494", "\n%s", text);
    OnUdiskState(text);
    free(text);
}

static struct ubus_subscriber udiskSubscriber = {.cb = UdiskEvent};

static void SubscribeUdisk(void)
{
    uint32_t id;
    if (ubus_lookup_id(ubusContext, "udisk", &id) != 0) {
        logcImpl(3, "SysTransfer/SysTransfer.c:517", "Failed to look up udisk object\n");
        return;
    }
    ubus_invoke(ubusContext, id, "status", NULL, UdiskReply, NULL, 1000);
    int ret = ubus_register_subscriber(ubusContext, &udiskSubscriber);
    if (ret != 0) {
        logcImpl(3, "SysTransfer/SysTransfer.c:525", "Failed to add ubus_register_subscriber: %s\n",
                 ubus_strerror(ret));
    }
    ret = ubus_subscribe(ubusContext, &udiskSubscriber, id);
    if (ret != 0) {
        logcImpl(3, "SysTransfer/SysTransfer.c:529", "Failed to ubus_subscribe: %s\n", ubus_strerror(ret));
    }
}

static int EthernetEvent(struct ubus_context *ctx, struct ubus_object *obj, struct ubus_request_data *req,
                         const char *method, struct blob_attr *msg)
{
    (void)ctx;
    (void)obj;
    (void)req;
    (void)method;
    if (msg == NULL) {
        return -1;
    }
    char *text = blobmsg_format_json_indent(msg, true, 0);
    logcImpl(1, "SysTransfer/SysTransfer.c:544", "\n%s", text);
    OnEthernetState(text);
    free(text);
    return 0;
}

static void EthernetReply(struct ubus_request *req, int type, struct blob_attr *msg)
{
    (void)req;
    (void)type;
    if (msg == NULL) {
        return;
    }
    char *text = blobmsg_format_json_indent(msg, true, 0);
    logcImpl(1, "SysTransfer/SysTransfer.c:561", "\n%s", text);
    OnEthernetState(text);
    free(text);
}

static struct ubus_subscriber ethernetSubscriber = {.cb = EthernetEvent};

static void SubscribeEthernet(void)
{
    uint32_t id;
    if (ubus_lookup_id(ubusContext, "ethernet", &id) != 0) {
        logcImpl(3, "SysTransfer/SysTransfer.c:584", "Failed to look up ethernet object\n");
        return;
    }
    ubus_invoke(ubusContext, id, "status", NULL, EthernetReply, NULL, 1000);
    int ret = ubus_register_subscriber(ubusContext, &ethernetSubscriber);
    if (ret != 0) {
        logcImpl(3, "SysTransfer/SysTransfer.c:592", "Failed to add ubus_register_subscriber: %s\n",
                 ubus_strerror(ret));
    }
    ret = ubus_subscribe(ubusContext, &ethernetSubscriber, id);
    if (ret != 0) {
        logcImpl(3, "SysTransfer/SysTransfer.c:596", "Failed to ubus_subscribe: %s\n", ubus_strerror(ret));
    }
}

static int CameraEvent(struct ubus_context *ctx, struct ubus_object *obj, struct ubus_request_data *req,
                       const char *method, struct blob_attr *msg)
{
    (void)ctx;
    (void)obj;
    (void)req;
    (void)method;
    if (msg == NULL) {
        return -1;
    }
    char *text = blobmsg_format_json_indent(msg, true, 0);
    logcImpl(1, "SysTransfer/SysTransfer.c:611", "\n%s", text);
    OnCameraState(text);
    free(text);
    return 0;
}

static void CameraReply(struct ubus_request *req, int type, struct blob_attr *msg)
{
    (void)req;
    (void)type;
    if (msg == NULL) {
        return;
    }
    char *text = blobmsg_format_json_indent(msg, true, 0);
    logcImpl(1, "SysTransfer/SysTransfer.c:628", "\n%s", text);
    OnCameraState(text);
    free(text);
}

static struct ubus_subscriber cameraSubscriber = {.cb = CameraEvent};

static void SubscribeCamera(void)
{
    uint32_t id;
    if (ubus_lookup_id(ubusContext, "camera", &id) != 0) {
        logcImpl(3, "SysTransfer/SysTransfer.c:651", "Failed to look up camera object\n");
        return;
    }
    ubus_invoke(ubusContext, id, "status", NULL, CameraReply, NULL, 1000);
    int ret = ubus_register_subscriber(ubusContext, &cameraSubscriber);
    if (ret != 0) {
        logcImpl(3, "SysTransfer/SysTransfer.c:659", "Failed to add ubus_register_subscriber: %s\n",
                 ubus_strerror(ret));
    }
    ret = ubus_subscribe(ubusContext, &cameraSubscriber, id);
    if (ret != 0) {
        logcImpl(3, "SysTransfer/SysTransfer.c:663", "Failed to ubus_subscribe: %s\n", ubus_strerror(ret));
    }
}

static void *PeripheralThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "Peripheral");
    while (!SaveFileIsInitDone()) {
        usleep(10000);
    }
    sleep(2);
    char *path = NULL;
    uloop_init();
    ubusContext = ubus_connect(path);
    if (ubusContext == NULL) {
        logcImpl(3, "SysTransfer/SysTransfer.c:686", "Failed to connect to ubus\n");
        return NULL;
    }
    ubus_add_uloop(ubusContext);
    SubscribeUdisk();
    SubscribeEthernet();
    SubscribeCamera();
    SubscribeLaser();
    SubscribeKeyboard();
    ShareStateSetPeripheralReady(1);
    uloop_run();
    ubus_free(ubusContext);
    uloop_done();
    return NULL;
}

static void *ListenSystemThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "ListenSystem");
    unlink("/tmp/sys_sock");
    struct sockaddr_un address;
    address.sun_family = AF_UNIX;
    strcpy(address.sun_path, "/tmp/sys_sock");
    int sock = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sock == -1) {
        logcImpl(2, "SysTransfer/SysTransfer.c:727", "create socket error %s", strerror(errno));
    } else {
        int bound = bind(sock, (struct sockaddr *)&address, sizeof(address));
        if (bound == -1) {
            logcImpl(2, "SysTransfer/SysTransfer.c:734", "remote debug bind error %s", strerror(errno));
        } else {
            int listening = listen(sock, 5);
            if (listening == -1) {
                logcImpl(2, "SysTransfer/SysTransfer.c:741", "remote debug listen error %s", strerror(errno));
            } else {
                /* As stock: the test below is always true. */
                while (1) {
                    struct sockaddr_un peer;
                    socklen_t length = sizeof(peer);
                    int client = accept(sock, (struct sockaddr *)&peer, &length);
                    logcImpl(1, "SysTransfer/SysTransfer.c:750", "new connection clientSockFd = %d\n", client);
                    if (client > 0) {
                        fd_set readable;
                        FD_ZERO(&readable);
                        FD_SET(client, &readable);
                        struct timeval wait;
                        wait.tv_sec = 0;
                        wait.tv_usec = 10000;
                        if (select(client + 1, &readable, NULL, NULL, &wait) != 0) {
                            char text[4096] = {0};
                            int count = recv(client, text, sizeof(text), 0);
                            if (count > 0) {
                                logcImpl(1, "SysTransfer/SysTransfer.c:769", "recvMsg = %s\n", text);
                                if ((strncmp(text, "console", 7) != 0 || strncmp(text, "ssh", 3) != 0) &&
                                    SaveFileGetSystemConfig().crealityNum != 1) {
                                    SystemConfigProto config = SYSTEM_CONFIG_PROTO__INIT;
                                    config.has_creality_num = 1;
                                    config.creality_num = 1;
                                    SaveFileUpdateSystemConfig(&config);
                                }
                            } else {
                                logcImpl(2, "SysTransfer/SysTransfer.c:779", "client recv fail\n");
                            }
                        } else {
                            logcImpl(2, "SysTransfer/SysTransfer.c:781", "recv time out\n\n");
                        }
                        close(client);
                    }
                }
            }
        }
    }
    if (sock > 0) {
        close(sock);
    }
    return NULL;
}

ManagerHandle *SysTransferInit(void *arg)
{
    logcImpl(1, "SysTransfer/SysTransfer.c:803", "SysTransfer init");
    int ret = pthread_create(&sysTransferHandle.thread, NULL, SysTransferThread, arg);
    if (ret != 0) {
        logcImpl(3, "SysTransfer/SysTransfer.c:807", "create pthread error!\n");
        return NULL;
    }
    sysTransferHandle.send = SysTransferSend;
    pthread_t peripheral;
    ret = pthread_create(&peripheral, NULL, PeripheralThread, arg);
    if (ret != 0) {
        logcImpl(3, "SysTransfer/SysTransfer.c:816", "create pthread error!\n");
        return NULL;
    }
    pthread_t listener;
    ret = pthread_create(&listener, NULL, ListenSystemThread, arg);
    if (ret != 0) {
        logcImpl(3, "SysTransfer/SysTransfer.c:824", "create pthread error!\n");
        return NULL;
    }
    pthread_detach(listener);
    return &sysTransferHandle;
}

static int SysTransferSend(void *msg, size_t len)
{
    if (sysTransferQueue == -1) {
        logcImpl(2, "SysTransfer/SysTransfer.c:842", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(sysTransferQueue, msg, len, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "SysTransfer/SysTransfer.c:849", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

int SysTransferExceptionHandleSemPost(void)
{
    return 0;
}
