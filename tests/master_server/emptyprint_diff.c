/* B replay: preloaded into stock master-server under qemu-arm, this constructor runs one script against stock's
 * EmptyPrintDetect.c (0xaaf10-0xab9dc) and the same script against ours, and compares the traces step by step: log
 * lines, fault calls, frames sent through the Controller slot, thread starts, each detector wait's length and
 * GetBoxId. The detector's 6 s waits are replaced by a gate the script opens one tick at a time; the world both sides
 * read (box enable, klipper ready, print state) is stock's own memory, written before each tick. Exits before main. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include "AppPrint.h"
#include "EmptyPrintDetect.h"
#include "Main.h"
#include "MasterServer.pb-c.h"
#include "MaterialDetect.h"
#include "MsgFrame.h"
#include "ShareState.h"
#include "logc.h"

#define STEPS 160
#define TRACE 4096
#define HANG_SECONDS 60

typedef struct {
    const char *name;
    void (*set)(bool);
    void (*reset)(void);
    void (*start)(void);
    void (*stop)(void);
    void (*setPos)(int, int, int);
    void (*setMileage)(int, double);
    void (*setBoxId)(int);
    void (*setUseUp)(char);
    int (*getBoxId)(void);
} Side;

static const Side sides[2] = {
    {"stock", (void (*)(bool))0xaaf10, (void (*)(void))0xaaf8c, (void (*)(void))0xab544, (void (*)(void))0xab640,
     (void (*)(int, int, int))0xab6c8, (void (*)(int, double))0xab7c4, (void (*)(int))0xab8a8,
     (void (*)(char))0xab93c, (int (*)(void))0xab9b8},
    {"ours", EmptyPrintDetectSet, EmptyPrintDetectReset, EmptyPrintDetectStart, EmptyPrintDetectStop,
     EmptyPrintDetectSetPos, EmptyPrintDetectSetMileage, EmptyPrintDetectSetBoxId, EmptyPrintDetectSetUseUp,
     EmptyPrintDetectGetBoxId},
};

enum { SET, RESET, START, STOP, POS, MILEAGE, BOX, USEUP, GETBOX, TICK, SLOT };

typedef struct {
    int op;
    int a, b, c;
    double v;
} Step;

/* SLOT 1 installs the recording handle in stock's Controller slot, SLOT 0 empties it. */
#define DO(o) {.op = (o)}
#define DO1(o, x) {.op = (o), .a = (x)}
#define POSAT(e, x, y) {.op = POS, .a = (e), .b = (x), .c = (y)}
#define MILE(box, value) {.op = MILEAGE, .a = (box), .v = (value)}
#define TICKW(boxEnable, klipperReady, printState) {.op = TICK, .a = (boxEnable), .b = (klipperReady), .c = (printState)}

static const Step script[] = {
    DO(GETBOX), DO1(SET, 1), DO1(SET, 0), DO(START), DO1(SET, 1), DO1(BOX, 2), DO(GETBOX), DO(START), DO(START),
    TICKW(1, 1, 0), POSAT(1000, 10, 10), TICKW(1, 1, 0), POSAT(2000, 10, 10), TICKW(1, 1, 0),
    POSAT(17000, 11, 10), MILE(2, 5.0), TICKW(1, 1, 0), POSAT(32000, 12, 10), MILE(2, 5.0), TICKW(1, 1, 0),
    POSAT(47000, 13, 10), MILE(3, 7.5), TICKW(1, 1, 0), POSAT(62000, 14, 10), TICKW(1, 1, 0),
    POSAT(77000, 15, 10), TICKW(1, 1, 1), POSAT(92000, 16, 10), TICKW(1, 1, 1), POSAT(107000, 17, 10),
    TICKW(1, 1, 1), POSAT(122000, 18, 10), TICKW(1, 1, 1), DO(RESET), DO1(SLOT, 1),
    POSAT(137000, 19, 10), TICKW(1, 1, 1),
    POSAT(152000, 20, 10), TICKW(1, 1, 1),
    POSAT(167000, 21, 10), TICKW(1, 1, 1),
    POSAT(182000, 22, 10), TICKW(1, 1, 1),
    POSAT(197000, 23, 10), TICKW(1, 1, 1),
    POSAT(212000, 24, 10), TICKW(1, 1, 1),
    POSAT(227000, 25, 10), TICKW(1, 1, 1),
    POSAT(242000, 26, 10), TICKW(1, 1, 1),
    POSAT(257000, 26, 10), POSAT(257000, 26, 10), POSAT(257000, 26, 10), TICKW(1, 1, 1), POSAT(272000, 27, 10),
    TICKW(1, 1, 1), POSAT(287000, 28, 10), TICKW(1, 1, 1), DO1(USEUP, 0), POSAT(302000, 29, 10), TICKW(1, 1, 1),
    MILE(2, 6.0), POSAT(317000, 30, 10), TICKW(1, 1, 1),
    POSAT(240000, 27, 11), TICKW(1, 0, 1), POSAT(220000, 28, 11), TICKW(0, 1, 1), DO1(USEUP, 1), TICKW(1, 1, 1),
    DO1(USEUP, 0), POSAT(INT_MIN, 29, 11), TICKW(1, 1, 1), POSAT(INT_MAX, 30, 11), TICKW(1, 1, 1),
    DO1(BOX, 0), POSAT(5, 31, 11), TICKW(1, 1, 1), DO1(BOX, -1), TICKW(1, 1, 1), DO1(BOX, 4), DO(GETBOX),
    POSAT(9000, 32, 12), DO(STOP), DO(STOP), POSAT(1, 1, 1), MILE(4, 1.0), DO1(USEUP, 1), DO(START),
    TICKW(1, 1, 1), POSAT(30000, 33, 12), TICKW(1, 1, 1), DO1(SLOT, 0), DO(STOP), DO(RESET), DO1(SET, 0),
    DO1(SET, 1),
};

_Static_assert(sizeof(script) / sizeof(script[0]) <= STEPS, "trace rows");

static struct {
    pthread_mutex_t lock;
    pthread_cond_t changed;
    int parks;
    bool open;
    bool created;
} gate = {PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, 0, false, false};

static char trace[2][STEPS][TRACE];
static int side;
static int step;
static int (*realTimedwait)(pthread_cond_t *, pthread_mutex_t *, const struct timespec *);
static int (*realCreate)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);
static int (*realSetname)(pthread_t, const char *);

/* The detector's thread and its creator write one trace; recursive, so that a creation is noted before the new thread
 * notes anything. */
static pthread_mutex_t traceLock = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;

static void note(const char *format, ...)
{
    char *out = trace[side][step];
    size_t used;
    va_list ap;

    pthread_mutex_lock(&traceLock);
    used = strlen(out);
    va_start(ap, format);
    vsnprintf(out + used, TRACE - used, format, ap);
    va_end(ap);
    pthread_mutex_unlock(&traceLock);
}

void logcImpl(int level, const char *location, const char *format, ...)
{
    char text[1024];
    va_list ap;

    va_start(ap, format);
    vsnprintf(text, sizeof(text), format, ap);
    va_end(ap);
    note("[%d %s] %s|", level, location, text);
}

bool MaterialDetectGetBoxEnable(void)
{
    return ((bool (*)(void))0x9eb80)();
}

DeviceState ShareStateGetDeviceState(void)
{
    return ((DeviceState(*)(void))0x3ec2c)();
}

int AppPrintGetDevState(void)
{
    return ((int (*)(void))0xf2400)();
}

void AppPrintSetFault(int code, char *msg, char *value, int errOverride)
{
    note("fault(%d, %s, %p, %d)|", code, msg, (void *)value, errOverride);
}

/* Stock's detector calls 0xfa148 directly; its fault path is AppPrint.c's and stateful (it reaches DataTracking,
 * which writes files), so both sides go to the recorder above: the first two words become ldr pc, [pc, #-4] and its
 * address. */
static void redirectStockFault(void)
{
    uint32_t *code = (uint32_t *)0xfa148;
    uintptr_t page = (uintptr_t)code & ~(uintptr_t)(sysconf(_SC_PAGESIZE) - 1);

    if (mprotect((void *)page, (uintptr_t)(code + 2) - page, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
        printf("ERROR mprotect 0xfa148\n");
        fflush(stdout);
        _exit(2);
    }
    code[0] = 0xe51ff004;
    code[1] = (uint32_t)(uintptr_t)AppPrintSetFault;
    __builtin___clear_cache((char *)code, (char *)(code + 2));
}

size_t gcode_cmd__pack(const GcodeCmd *message, uint8_t *out)
{
    return ((size_t(*)(const GcodeCmd *, uint8_t *))0x2acec)(message, out);
}

static int recordSend(void *msg, size_t len)
{
    const unsigned char *bytes = msg;
    size_t i;

    note("send(len %zu:", len);
    for (i = 0; i < len && i < 64; i++)
        note(" %02x", bytes[i]);
    note(")|");
    return 0;
}

static ManagerHandle recorder = {0, recordSend};

static void waitFor(bool (*done)(int), int arg)
{
    struct timespec deadline;

    clock_gettime(CLOCK_REALTIME, &deadline);
    deadline.tv_sec += HANG_SECONDS;
    while (!done(arg)) {
        if (realTimedwait(&gate.changed, &gate.lock, &deadline) == ETIMEDOUT) {
            printf("HANG side %s step %d\n", sides[side].name, step);
            fflush(stdout);
            _exit(1);
        }
    }
}

static bool parkedPast(int count)
{
    return gate.parks > count;
}

static bool released(int unused)
{
    (void)unused;
    return gate.open;
}

int pthread_cond_timedwait(pthread_cond_t *cond, pthread_mutex_t *mutex, const struct timespec *abstime)
{
    struct timespec now;

    clock_gettime(CLOCK_MONOTONIC, &now);
    note("wait(%lld s)|",
         ((abstime->tv_sec - now.tv_sec) * 1000LL + (abstime->tv_nsec - now.tv_nsec) / 1000000 + 500) / 1000);
    (void)cond;
    pthread_mutex_unlock(mutex);
    pthread_mutex_lock(&gate.lock);
    gate.parks++;
    pthread_cond_broadcast(&gate.changed);
    waitFor(released, 0);
    gate.open = false;
    pthread_mutex_unlock(&gate.lock);
    pthread_mutex_lock(mutex);
    return ETIMEDOUT;
}

int pthread_cond_signal(pthread_cond_t *cond)
{
    (void)cond;
    note("wake|");
    pthread_mutex_lock(&gate.lock);
    gate.open = true;
    pthread_cond_broadcast(&gate.changed);
    pthread_mutex_unlock(&gate.lock);
    return 0;
}

int pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*start)(void *), void *arg)
{
    int ret;

    pthread_mutex_lock(&traceLock);
    ret = realCreate(thread, attr, start, arg);
    note("create(%d)|", ret);
    pthread_mutex_unlock(&traceLock);
    gate.created = ret == 0;
    return ret;
}

int pthread_setname_np(pthread_t thread, const char *name)
{
    note("name(%s)|", name);
    return realSetname(thread, name);
}

static void world(int boxEnable, int klipperReady, int printState)
{
    *(volatile unsigned char *)0x464690 = (unsigned char)boxEnable;
    *(volatile int *)0x2453a0 = klipperReady;
    *(volatile int *)(0x2453a0 + 0x2c) = printState;
}

static void tick(void)
{
    int parks;

    pthread_mutex_lock(&gate.lock);
    parks = gate.parks;
    gate.open = true;
    pthread_cond_broadcast(&gate.changed);
    waitFor(parkedPast, parks);
    pthread_mutex_unlock(&gate.lock);
}

static void run(void)
{
    const Side *s = &sides[side];
    int parks;

    for (step = 0; step < (int)(sizeof(script) / sizeof(script[0])); step++) {
        const Step *t = &script[step];

        switch (t->op) {
        case SET: s->set(t->a); break;
        case RESET: s->reset(); break;
        case START:
            pthread_mutex_lock(&gate.lock);
            gate.created = false;
            parks = gate.parks;
            pthread_mutex_unlock(&gate.lock);
            s->start();
            pthread_mutex_lock(&gate.lock);
            if (gate.created)
                waitFor(parkedPast, parks);
            pthread_mutex_unlock(&gate.lock);
            break;
        case STOP: s->stop(); break;
        case POS: s->setPos(t->a, t->b, t->c); break;
        case MILEAGE: s->setMileage(t->a, t->v); break;
        case BOX: s->setBoxId(t->a); break;
        case USEUP: s->setUseUp((char)t->a); break;
        case GETBOX: note("box %d|", s->getBoxId()); break;
        case TICK: world(t->a, t->b, t->c); tick(); break;
        case SLOT: *(ManagerHandle *volatile *)0x46472c = t->a ? &recorder : NULL; break;
        }
    }
}

__attribute__((constructor)) static void replay(void)
{
    int steps = (int)(sizeof(script) / sizeof(script[0]));
    int bad = 0, faults = 0, sends = 0;
    int i;

    realTimedwait = dlsym(RTLD_NEXT, "pthread_cond_timedwait");
    realCreate = dlsym(RTLD_NEXT, "pthread_create");
    realSetname = dlsym(RTLD_NEXT, "pthread_setname_np");
    if (realTimedwait == NULL || realCreate == NULL || realSetname == NULL) {
        printf("ERROR dlsym\n");
        fflush(stdout);
        _exit(2);
    }
    redirectStockFault();
    for (side = 0; side < 2; side++) {
        world(0, 0, 0);
        run();
    }
    for (i = 0; i < steps; i++) {
        int same = strcmp(trace[0][i], trace[1][i]) == 0;

        faults += strstr(trace[0][i], "fault(") != NULL;
        sends += strstr(trace[0][i], "send(") != NULL;
        bad += !same;
        printf("%s step %d op %d | stock %s | ours %s\n", same ? "OK" : "MISMATCH", i, script[i].op, trace[0][i],
               trace[1][i]);
    }
    printf("COVERAGE faults %d sends %d\n", faults, sends);
    printf("TOTAL %d MISMATCH %d\n", steps, bad + (faults < 2) + (sends < 1));
    fflush(stdout);
    _exit(bad != 0 || faults < 2 || sends < 1);
}
