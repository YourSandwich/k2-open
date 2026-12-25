/* The burn-server channel of master-server 1.1.7.0 (Burn/BurnManager.c), 1:1 reference: a thread that drains, then
 * serves queue A (0x010540ea) and answers only the two test dialogues; sends go to A or B. */
#include "BurnManager.h"

#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <sys/msg.h>
#include <unistd.h>

#include "MasterServer.pb-c.h"
#include "SystemServer.pb-c.h"
#include "logc.h"

#define BURN_QUEUE_IN 0x010540ea
#define BURN_QUEUE_OUT 0x01054112
#define BURN_QUEUE_FLAGS 0x3b6
#define BURN_MSG_TEXT 0x2010
#define BURN_CMD_SERVER_TEST 0x5dd
#define BURN_CMD_MANAGER_TEST 5000

typedef struct {
    long mtype;
    int origin;
    int cmd;
    size_t len;
    uint8_t data[BURN_MSG_TEXT - 16];
} BurnMsg;

_Static_assert(sizeof(BurnMsg) == BURN_MSG_TEXT, "stock frame size");

static int burnQueueIn = -1;
static int burnQueueOut = -1;
static BurnManagerHandle burnHandle;

static void BurnManagerServerTest(BurnMsg *msg)
{
    ServerTest *test = server_test__unpack(NULL, msg->len, msg->data);

    if (test == NULL) {
        logcImpl(2, "Burn/BurnManager.c:42", "unpack failed\n");
        return;
    }
    logcImpl(1, "Burn/BurnManager.c:46", "dialogue = %s\n", test->dialogue);
    server_test__free_unpacked(test, NULL);
}

static void BurnManagerManagerTest(BurnMsg *msg)
{
    ManagerTest *test = manager_test__unpack(NULL, msg->len, msg->data);

    if (test == NULL) {
        logcImpl(2, "Burn/BurnManager.c:60", "unpack failed\n");
        return;
    }
    logcImpl(1, "Burn/BurnManager.c:64", "dialogue = %s\n", test->dialogue);
    manager_test__free_unpacked(test, NULL);
}

static void BurnManagerRecv(void)
{
    BurnMsg msg;
    ssize_t size;

    /* As stock: the text size also counts mtype, so a full message runs 4 bytes past msg, over size before it is set. */
    size = msgrcv(burnQueueIn, &msg, BURN_MSG_TEXT, 0, 0);
    if (size > 0) {
        logcImpl(1, "Burn/BurnManager.c:80", "package len = %ld, origin %d, cmd %d, message len %ld", size, msg.origin,
                 msg.cmd, msg.len);
        switch (msg.cmd) {
        case BURN_CMD_SERVER_TEST:
            BurnManagerServerTest(&msg);
            break;
        case BURN_CMD_MANAGER_TEST:
            BurnManagerManagerTest(&msg);
            break;
        default:
            logcImpl(2, "Burn/BurnManager.c:90", "msg cmd file !!! origin %d, cmd %d\n", msg.origin, msg.cmd);
            break;
        }
    }
}

static void BurnManagerClearQueue(void)
{
    BurnMsg msg;
    ssize_t size;

    while (1) {
        size = msgrcv(burnQueueIn, &msg, BURN_MSG_TEXT, 0, IPC_NOWAIT);
        if (size == -1) {
            logcImpl(1, "Burn/BurnManager.c:110", "The message queue has been emptied");
            break;
        }
    }
}

static void *BurnManagerThread(void *arg)
{
    (void)arg;
    burnQueueIn = msgget(BURN_QUEUE_IN, BURN_QUEUE_FLAGS);
    if (burnQueueIn == -1) {
        logcImpl(3, "Burn/BurnManager.c:128", "errno = %s\n", strerror(errno));
        logcImpl(3, "Burn/BurnManager.c:129", "create manager msg queue fail\n");
    }
    burnQueueOut = msgget(BURN_QUEUE_OUT, BURN_QUEUE_FLAGS);
    if (burnQueueOut == -1) {
        logcImpl(3, "Burn/BurnManager.c:134", "errno = %s\n", strerror(errno));
        logcImpl(3, "Burn/BurnManager.c:135", "create manager msg queue fail\n");
    }
    BurnManagerClearQueue();
    for (;;) {
        BurnManagerRecv();
        usleep(10000);
    }
    return NULL;
}

BurnManagerHandle *BurnManagerInit(void *arg)
{
    int ret;

    logcImpl(1, "Burn/BurnManager.c:157", "burn manager init");
    ret = pthread_create(&burnHandle.thread, NULL, BurnManagerThread, arg);
    if (ret != 0) {
        logcImpl(3, "Burn/BurnManager.c:161", "create pthread error!\n");
        return NULL;
    }
    burnHandle.post = BurnManagerPost;
    return &burnHandle;
}

int BurnManagerPost(void *msg, size_t size)
{
    int ret;

    if (burnQueueIn == -1) {
        logcImpl(2, "Burn/BurnManager.c:179", "message queue or semaphore not created\n");
        return -1;
    }
    ret = msgsnd(burnQueueIn, msg, size, IPC_NOWAIT);
    if (ret == -1)
        logcImpl(2, "Burn/BurnManager.c:186", "send msg fail, %s\n", strerror(errno));
    return ret;
}

int BurnManagerSendToServer(void *msg, size_t size)
{
    int ret;

    if (burnQueueOut == -1) {
        logcImpl(2, "Burn/BurnManager.c:202", "message queue or semaphore not created\n");
        return -1;
    }
    ret = msgsnd(burnQueueOut, msg, size, IPC_NOWAIT);
    if (ret == -1)
        logcImpl(2, "Burn/BurnManager.c:209", "send msg fail, %s\n", strerror(errno));
    return ret;
}

int BurnManagerExceptionHandleSemPost(void)
{
    return 0;
}
