/* Replay of BurnManager.c: preloaded into stock master-server under qemu-arm, this constructor runs stock's
 * BurnManager (0x41718, 0x417b4, 0x41868) and ours on the same scripted queues, with the pb-c calls forwarded to
 * stock's, compares the two traces (queue calls, thread starts, sleeps, log lines, return values) per scenario, and
 * exits before main. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/msg.h>
#include <unistd.h>

#include "BurnManager.h"
#include "MasterServer.pb-c.h"
#include "SystemServer.pb-c.h"
#include "logc.h"

typedef void *(*InitFn)(void *arg);
typedef int (*SendFn)(void *msg, size_t size);
typedef int (*CreateFn)(pthread_t *thread, const pthread_attr_t *attr, void *(*start)(void *), void *arg);

static const InitFn stockInit = (InitFn)0x41718;
static const SendFn stockPost = (SendFn)0x417b4;
static const SendFn stockSend = (SendFn)0x41868;

typedef struct {
    long size;
    int err;
    int cmd;
    const uint8_t *payload;
    long len;
} RecvStep;

typedef struct {
    const char *name;
    int ids[2];
    int getErr;
    const RecvStep *drain;
    int nDrain;
    const RecvStep *loop;
    int nLoop;
    int runThread;
    int createErr;
} Scenario;

static const uint8_t hello[] = {0x0a, 0x05, 'h', 'e', 'l', 'l', 'o'};
static const uint8_t world[] = {0x0a, 0x05, 'w', 'o', 'r', 'l', 'd'};
static const uint8_t other[] = {0x08, 0x01};
static const uint8_t garbage[] = {0xff, 0xff, 0xff};

static const RecvStep okDrain[] = {
    {0x10 + sizeof(world), 0, 5000, world, sizeof(world)},
    {0x10 + sizeof(hello), 0, 0x5dd, hello, sizeof(hello)},
};
static const RecvStep okLoop[] = {
    {0x10 + sizeof(hello), 0, 0x5dd, hello, sizeof(hello)},
    {0x10 + sizeof(world), 0, 5000, world, sizeof(world)},
    {0x10 + sizeof(other), 0, 6003, other, sizeof(other)},
    {0x10 + sizeof(garbage), 0, 0x5dd, garbage, sizeof(garbage)},
    {0x10 + sizeof(garbage), 0, 5000, garbage, sizeof(garbage)},
    {0x10, 0, 0x5dd, NULL, 0},
    {0x10, 0, 5000, NULL, 0},
    {0, 0, 0, NULL, 0},
    {-1, EINTR, 0, NULL, 0},
};
static const RecvStep failLoop[] = {
    {0x10 + sizeof(world), 0, 5000, world, sizeof(world)},
};

static const Scenario scenarios[] = {
    {"senders before init", {-1, -1}, 0, NULL, 0, NULL, 0, 0, 0},
    {"queues open", {101, 102}, 0, okDrain, 2, okLoop, 9, 1, 0},
    {"msgget fails", {-1, -1}, EACCES, NULL, 0, failLoop, 1, 1, 0},
    {"thread start fails", {-1, -1}, 0, NULL, 0, NULL, 0, 1, EAGAIN},
};

static const Scenario *current;
static int getIndex, drainIndex, loopIndex, sendRet, sendErr;
static char trace[65536];
static pthread_mutex_t traceLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t startGate = PTHREAD_MUTEX_INITIALIZER;
static void *(*threadStart)(void *);
static void *threadArg;

static void record(const char *format, ...)
{
    size_t used;
    va_list ap;

    pthread_mutex_lock(&traceLock);
    used = strlen(trace);
    va_start(ap, format);
    vsnprintf(trace + used, sizeof(trace) - used, format, ap);
    va_end(ap);
    used = strlen(trace);
    snprintf(trace + used, sizeof(trace) - used, "\n");
    pthread_mutex_unlock(&traceLock);
}

void logcImpl(int level, const char *location, const char *format, ...)
{
    char text[1024];
    va_list ap;

    va_start(ap, format);
    vsnprintf(text, sizeof(text), format, ap);
    va_end(ap);
    record("log %d %s [%s]", level, location, text);
}

ServerTest *server_test__unpack(ProtobufCAllocator *allocator, size_t len, const uint8_t *data)
{
    return ((ServerTest * (*)(ProtobufCAllocator *, size_t, const uint8_t *))0x1a9a84)(allocator, len, data);
}

void server_test__free_unpacked(ServerTest *message, ProtobufCAllocator *allocator)
{
    ((void (*)(ServerTest *, ProtobufCAllocator *))0x1a9a9c)(message, allocator);
}

ManagerTest *manager_test__unpack(ProtobufCAllocator *allocator, size_t len, const uint8_t *data)
{
    return ((ManagerTest * (*)(ProtobufCAllocator *, size_t, const uint8_t *))0x2aba8)(allocator, len, data);
}

void manager_test__free_unpacked(ManagerTest *message, ProtobufCAllocator *allocator)
{
    ((void (*)(ManagerTest *, ProtobufCAllocator *))0x2abe8)(message, allocator);
}

int msgget(key_t key, int flags)
{
    int id = current->ids[getIndex++ % 2];

    record("msgget key=0x%08x flags=0x%x -> %d", (unsigned int)key, (unsigned int)flags, id);
    if (id == -1)
        errno = current->getErr;
    return id;
}

ssize_t msgrcv(int id, void *buf, size_t size, long type, int flags)
{
    static const RecvStep drained = {-1, ENOMSG, 0, NULL, 0};
    const RecvStep *step;
    uint8_t *frame = buf;
    int head[3];

    if (flags & IPC_NOWAIT) {
        step = drainIndex < current->nDrain ? &current->drain[drainIndex++] : &drained;
    } else if (loopIndex < current->nLoop) {
        step = &current->loop[loopIndex++];
    } else {
        record("thread ends");
        pthread_exit(NULL);
    }
    record("msgrcv id=%d size=0x%zx type=%ld flags=0x%x -> %ld", id, size, type, (unsigned int)flags, step->size);
    if (step->size > 0) {
        *(long *)frame = 1;
        head[0] = 16;
        head[1] = step->cmd;
        head[2] = (int)step->len;
        memcpy(frame + sizeof(long), head, sizeof(head));
        if (step->len > 0)
            memcpy(frame + sizeof(long) + sizeof(head), step->payload, (size_t)step->len);
    } else if (step->size == -1) {
        errno = step->err;
    }
    return step->size;
}

int msgsnd(int id, const void *buf, size_t size, int flags)
{
    const unsigned int *words = buf;

    record("msgsnd id=%d size=%zu flags=0x%x head=%08x %08x %08x %08x -> %d", id, size, (unsigned int)flags, words[0],
           words[1], words[2], words[3], sendRet);
    if (sendRet == -1)
        errno = sendErr;
    return sendRet;
}

int usleep(useconds_t usec)
{
    record("usleep %u", (unsigned int)usec);
    return 0;
}

/* The thread waits until its creator has recorded the init's return, so that line and the thread's first calls
 * keep one order in both traces. */
static void *gatedStart(void *unused)
{
    (void)unused;
    pthread_mutex_lock(&startGate);
    pthread_mutex_unlock(&startGate);
    return threadStart(threadArg);
}

int pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*start)(void *), void *arg)
{
    CreateFn real = (CreateFn)dlsym(RTLD_NEXT, "pthread_create");
    int ret;

    if (current != NULL && current->createErr != 0) {
        ret = current->createErr;
    } else {
        threadStart = start;
        threadArg = arg;
        ret = real == NULL ? ENOSYS : real(thread, attr, gatedStart, NULL);
    }
    record("pthread_create attr=%p arg=%p -> %d", (const void *)attr, arg, ret);
    return ret;
}

static void sends(SendFn post, SendFn send)
{
    unsigned int frame[8] = {1, 16, 6003, 0};
    int i;

    for (i = 0; i < 2; i++) {
        sendRet = i == 0 ? 0 : -1;
        sendErr = EAGAIN;
        record("post returns %d", post(frame, 0x10));
        record("send returns %d", send(frame, 0x10));
    }
}

static void runStock(void)
{
    pthread_t *handle;

    if (current->runThread) {
        pthread_mutex_lock(&startGate);
        handle = stockInit(NULL);
        record("init returns %s, post %s", handle ? "a handle" : "NULL",
               handle && ((SendFn *)handle)[1] == stockPost ? "set" : "unset");
        pthread_mutex_unlock(&startGate);
        if (handle)
            pthread_join(*handle, NULL);
    }
    sends(stockPost, stockSend);
}

static void runOurs(void)
{
    BurnManagerHandle *handle;

    if (current->runThread) {
        pthread_mutex_lock(&startGate);
        handle = BurnManagerInit(NULL);
        record("init returns %s, post %s", handle ? "a handle" : "NULL",
               handle && handle->post == BurnManagerPost ? "set" : "unset");
        pthread_mutex_unlock(&startGate);
        if (handle)
            pthread_join(handle->thread, NULL);
    }
    sends(BurnManagerPost, BurnManagerSendToServer);
}

static int compare(void (*stock)(void), void (*ours)(void))
{
    static char stockTrace[sizeof(trace)];
    int same;

    getIndex = drainIndex = loopIndex = 0;
    trace[0] = '\0';
    stock();
    memcpy(stockTrace, trace, sizeof(trace));
    getIndex = drainIndex = loopIndex = 0;
    trace[0] = '\0';
    ours();
    same = strcmp(stockTrace, trace) == 0;
    printf("%s %s\n", same ? "OK" : "MISMATCH", current->name);
    printf("--- stock\n%s--- ours\n%s", stockTrace, trace);
    return same;
}

__attribute__((constructor)) static void replay(void)
{
    size_t i, n = sizeof(scenarios) / sizeof(scenarios[0]);
    int mismatches = 0;

    for (i = 0; i < n; i++) {
        current = &scenarios[i];
        mismatches += !compare(runStock, runOurs);
    }
    printf("TOTAL %zu MISMATCH %d\n", n, mismatches);
    fflush(stdout);
    _exit(mismatches == 0 ? 0 : 1);
}
