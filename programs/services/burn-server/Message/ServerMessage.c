/* Message/ServerMessage.c of stock 1.1.8.0's burn-server, 0x12688-0x12b34: answers master-server's test message. There
 * is no order to engrave in it. GPLv3. */
#include "ServerMessage.h"

#include <errno.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <unistd.h>

#include "BurnServer.pb-c.h"
#define MSG_FRAME_NUMBER unsigned int
#include "MsgFrame.h"
#include "SystemServer.pb-c.h"
#include "logc.h"

enum { QUEUE_IN = 0x01054112, QUEUE_OUT = 0x010540ea, QUEUE_FLAGS = 0x3b6 };
enum { MSG_ORIGIN_BURN_SERVER = 54 };
enum { MSG_SERVER_TEST = 1500, MSG_SERVER_TEST_REPLY = 1501, MSG_MANAGER_TEST = 5000 };

static int queueIn = -1;
static int queueOut = -1;
static pthread_t messageThread;

static void HandleServerTest(MsgFrame *msg)
{
    ServerTest *test = server_test__unpack(NULL, msg->len, msg->data);
    if (test == NULL) {
        logcImpl(2, "Message/ServerMessage.c:39", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:43", "dialogue = %s\n", test->dialogue);
    server_test__free_unpacked(test, NULL);
    ServerTest reply = SERVER_TEST__INIT;
    reply.dialogue = "I am burn server!";
    unsigned char packed[MSG_FRAME_DATA] = {0};
    size_t len = server_test__pack(&reply, packed);
    MsgFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.mtype = 1;
    frame.origin = MSG_ORIGIN_BURN_SERVER;
    frame.cmd = MSG_SERVER_TEST_REPLY;
    frame.len = len;
    memcpy(frame.data, packed, len < MSG_FRAME_DATA ? len : MSG_FRAME_DATA);
    SendToManager(&frame, len + offsetof(MsgFrame, data));
}

static void HandleManagerTest(MsgFrame *msg)
{
    ManagerTest *test = manager_test__unpack(NULL, msg->len, msg->data);
    if (test == NULL) {
        logcImpl(2, "Message/ServerMessage.c:67", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:71", "dialogue = %s\n", test->dialogue);
    manager_test__free_unpacked(test, NULL);
}

static void HandleMessage(void)
{
    MsgFrame msg;
    int length = msgrcv(queueIn, &msg, sizeof(msg), 0, 0);
    if (length <= 0) {
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:87", "package len = %ld, origin %d, cmd %d, message len %ld", length,
             msg.origin, msg.cmd, msg.len);
    switch (msg.cmd) {
    case MSG_SERVER_TEST:
        HandleServerTest(&msg);
        break;
    case MSG_MANAGER_TEST:
        HandleManagerTest(&msg);
        break;
    default:
        logcImpl(2, "Message/ServerMessage.c:97", "msg cmd file !!! origin %d, cmd %d\n", msg.origin, msg.cmd);
        break;
    }
}

static void EmptyQueue(void)
{
    MsgFrame msg;
    while (msgrcv(queueIn, &msg, sizeof(msg), 0, IPC_NOWAIT) != -1) {
    }
    logcImpl(1, "Message/ServerMessage.c:117", "The message queue has been emptied");
}

static void *MessageThread(void *arg)
{
    (void)arg;
    queueOut = msgget(QUEUE_OUT, QUEUE_FLAGS);
    if (queueOut == -1) {
        logcImpl(3, "Message/ServerMessage.c:135", "errno = %s\n", strerror(errno));
        logcImpl(3, "Message/ServerMessage.c:136", "create manager msg queue fail\n");
    }
    queueIn = msgget(QUEUE_IN, QUEUE_FLAGS);
    if (queueIn == -1) {
        logcImpl(3, "Message/ServerMessage.c:141", "errno = %s\n", strerror(errno));
        logcImpl(3, "Message/ServerMessage.c:142", "create manager msg queue fail\n");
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
    logcImpl(1, "Message/ServerMessage.c:164", "burn server init");
    if (pthread_create(&messageThread, NULL, MessageThread, arg) != 0) {
        logcImpl(3, "Message/ServerMessage.c:169", "create pthread error!\n");
        return NULL;
    }
    return &messageThread;
}

int ServerMessageSend(void *msg, size_t len)
{
    if (queueIn == -1) {
        logcImpl(2, "Message/ServerMessage.c:186", "message queue or semaphore not created\n");
        return -1;
    }
    int sent = msgsnd(queueIn, msg, len, IPC_NOWAIT);
    if (sent == -1) {
        logcImpl(2, "Message/ServerMessage.c:193", "send msg fail, %s\n", strerror(errno));
    }
    return sent;
}

int SendToManager(void *msg, size_t len)
{
    if (queueOut == -1) {
        logcImpl(2, "Message/ServerMessage.c:209", "message queue or semaphore not created\n");
        return -1;
    }
    int sent = msgsnd(queueOut, msg, len, IPC_NOWAIT);
    if (sent == -1) {
        logcImpl(2, "Message/ServerMessage.c:216", "send msg fail, %s\n", strerror(errno));
    }
    return sent;
}

int ServerMessageRelease(void)
{
    return 0;
}
