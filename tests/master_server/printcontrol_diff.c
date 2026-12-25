/* Replay of the klippy client: preloaded into stock master-server under qemu-arm, this constructor points the entries
 * of the 16 stock functions the klippy client calls at recording stubs, interposes the libc calls it scripts, runs
 * every scenario on stock's code and on ours (each on its own list, lock, buffer and watchdog) and compares traces,
 * returns and the state left behind. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <json-c/json.h>
#include <link.h>
#include <pthread.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <unistd.h>

#include "AppModeSdPrint.h"
#include "AppPrint.h"
#include "Controller.h"
#include "GcodeCmdResAnl.h"
#include "PrintControl.h"
#include "ShareState.h"
#include "SocketKlipper.h"
#include "logc.h"

#include "Control/PrintControl.c"

/* The path to a serial printer names these; no scenario here reaches it. */
ManagerHandle *mainUpgradeHandle, *mainControllerHandle, *mainAppHandle, *mainWebHandle, *mainSysTransferHandle,
    *mainWifiHandle, *mainBurnHandle, *mainDisplayHandle, *mainAppointmentHandle, *mainAudioHandle;
const ProtobufCMessageDescriptor control_range__descriptor, gcode_photo_info_res__descriptor;

extern void *__libc_malloc(size_t size);

typedef struct {
    const char *name;
    struct ring_link *head;
    pthread_rwlock_t *lock;
    unsigned char *cond;
    int *watchdog;
    size_t *fill;
    char *buffer;
    void (*reset)(void);
    bool (*expired)(void);
    int (*count)(void);
    int (*queue)(char *, struct json_object *, unsigned int, int);
    int (*del)(KlipperRequest);
    int (*flush)(void);
    void *(*cmd)(void *);
    int (*recvData)(char *, int);
    void *(*recv)(void *);
    int (*init)(void);
    uintptr_t queueLo, queueHi;
} Side;

static Side sides[2] = {
    {"stock", (struct ring_link *)0x250740, (pthread_rwlock_t *)0x250748, (unsigned char *)0x250710, (int *)0x2507ec,
     (size_t *)0x254aa0, (char *)0x254aa4, (void (*)(void))0xa37ac, (bool (*)(void))0xa37d4, (int (*)(void))0xa39dc,
     (int (*)(char *, struct json_object *, unsigned int, int))0xa9e0c, (int (*)(KlipperRequest))0xaa0f4,
     (int (*)(void))0xaa25c, (void *(*)(void *))0xaa37c, (int (*)(char *, int))0xaa590, (void *(*)(void *))0xaab34,
     (int (*)(void))0xaabdc, 0xa9e0c, 0xaa0f4},
    {"ours", &sendGcodeList, &sendGcodeListLock, (unsigned char *)&serialSendCond, &klipperRecvWatchdog,
     &klipperRecvLen, klipperRecvBuffer, PrintControlResetRecvWatchdog, PrintControlRecvWatchdogExpired,
     PrintControlCountRequests, PrintControlQueueRequest, PrintControlDeleteRequest, PrintControlFlushRequests,
     KlipperCMD, PrintControlRecvData, KlipperRecv, PrintKlipperInit, 0, 0},
};

typedef struct {
    unsigned char waiting, resends;
    int origin, code, id;
    const char *text;
} Spec;

typedef struct {
    const char *data;
    long len;
} Chunk;

/* The script of one scenario: what each stub answers, consumed in call order. */
typedef struct {
    const bool *connected;
    int nConnected;
    const int *connect;
    int nConnect;
    const Chunk *reads;
    int nReads;
    int turns;
    const int *creates;
    int nCreates;
    int failMalloc;
} Script;

static const Side *side;
static Script script;
static int connectedAt, connectAt, readAt, turnAt, createAt, mallocAt, timeAt;
static jmp_buf loopEnd;
static char trace[1 << 22];

static void record(const char *format, ...)
{
    size_t used = strlen(trace);
    va_list ap;

    va_start(ap, format);
    vsnprintf(trace + used, sizeof(trace) - used, format, ap);
    va_end(ap);
    used = strlen(trace);
    snprintf(trace + used, sizeof(trace) - used, "\n");
}

static void fatal(const char *what)
{
    printf("ERROR %s\n", what);
    fflush(stdout);
    _exit(2);
}

void logcImpl(int level, const char *location, const char *format, ...)
{
    char text[8192];
    va_list ap;

    va_start(ap, format);
    vsnprintf(text, sizeof(text), format, ap);
    va_end(ap);
    record("log %d %s [%s]", level, location, text);
}

static const char *jsonText(struct json_object *obj)
{
    return obj != NULL ? json_object_to_json_string_ext(obj, JSON_C_TO_STRING_PLAIN) : "NULL";
}

bool SocketKlipperIsConnected(void)
{
    bool v = script.nConnected > 0 ? script.connected[connectedAt < script.nConnected ? connectedAt : script.nConnected - 1]
                                   : true;

    connectedAt++;
    record("SocketKlipperIsConnected -> %d", v);
    return v;
}

int SocketKlipperConnect(void)
{
    int v = connectAt < script.nConnect ? script.connect[connectAt] : 0;

    connectAt++;
    record("SocketKlipperConnect -> %d", v);
    return v;
}

int SocketKlipperDisconnect(void)
{
    record("SocketKlipperDisconnect");
    return 0;
}

int SocketKlipperWrite(void *buf, size_t size)
{
    record("SocketKlipperWrite %zu [%.*s]", size, (int)size, (const char *)buf);
    return 0;
}

ssize_t SocketKlipperRead(void *buf, size_t size)
{
    const Chunk *c;
    long n;

    if (readAt >= script.nReads) {
        record("SocketKlipperRead end of script");
        longjmp(loopEnd, 1);
    }
    c = &script.reads[readAt++];
    n = c->len < 0 ? c->len : (c->len < (long)size ? c->len : (long)size);
    if (n > 0)
        memcpy(buf, c->data, n);
    record("SocketKlipperRead %zu -> %ld", size, n);
    return n;
}

int SocketKlipperStartDebugThread(void)
{
    record("SocketKlipperStartDebugThread");
    return 0;
}

void ShareStateSetKlipperReady(int ready)
{
    record("ShareStateSetKlipperReady %d", ready);
}

void ShareStateSetConfigReady(int ready)
{
    record("ShareStateSetConfigReady %d", ready);
}

int AppPrintSetHandshakePending(char pending)
{
    record("AppPrintSetHandshakePending %d", pending);
    return 0;
}

void GcodeCmdResAnlSetQueryConfigfile(bool query)
{
    record("GcodeCmdResAnlSetQueryConfigfile %d", query);
}

void GcodeCmdResAnlSetPowerLossCheck(bool check)
{
    record("GcodeCmdResAnlSetPowerLossCheck %d", check);
}

int GcodeCmdResAnlClassifyFault(char *msg, bool resend, unsigned char resendsLeft)
{
    int v = strstr(msg, "G28") != NULL ? 2 : 0;

    record("GcodeCmdResAnlClassifyFault [%s] %u %u -> %d", msg, resend, resendsLeft, v);
    return v;
}

int GcodeCmdResAnlProcessNotification(struct json_object *msg)
{
    record("GcodeCmdResAnlProcessNotification %.300s", jsonText(msg));
    return 0;
}

int GcodeCmdResAnlReplySwitch(KlipperRequest *r, struct json_object *reply)
{
    record("GcodeCmdResAnlReplySwitch req waiting=%u resends=%u t=%d/%d origin=%d code=%d id=%d len=%zu reply %.300s",
           r->waiting, r->resends, r->timeout, r->timeoutReload, r->origin, r->replyCode, r->id, r->textLen,
           jsonText(reply));
    return 0;
}

int ControllerSyncPost(char *json, int mtype)
{
    record("ControllerSyncPost %d %.300s", mtype, json);
    return 0;
}

void SdPrintGcodeScript(char *script)
{
    record("SdPrintGcodeScript %s", script);
}

static const struct {
    uintptr_t address;
    void *stub;
} patches[] = {
    {0x51e4c, (void *)SocketKlipperIsConnected},
    {0x52448, (void *)SocketKlipperConnect},
    {0x52498, (void *)SocketKlipperDisconnect},
    {0x52324, (void *)SocketKlipperWrite},
    {0x52154, (void *)SocketKlipperRead},
    {0x52e48, (void *)SocketKlipperStartDebugThread},
    {0x3ecc4, (void *)ShareStateSetKlipperReady},
    {0x3ed08, (void *)ShareStateSetConfigReady},
    {0xf26bc, (void *)AppPrintSetHandshakePending},
    {0x5f480, (void *)GcodeCmdResAnlSetQueryConfigfile},
    {0x5f4d8, (void *)GcodeCmdResAnlSetPowerLossCheck},
    {0x70110, (void *)GcodeCmdResAnlClassifyFault},
    {0x8f224, (void *)GcodeCmdResAnlProcessNotification},
    {0x8e74c, (void *)GcodeCmdResAnlReplySwitch},
    {0xee958, (void *)ControllerSyncPost},
    {0x90454, (void *)SdPrintGcodeScript},
};
#define PATCHES (sizeof(patches) / sizeof(patches[0]))

static uint32_t original[PATCHES][2];

int gettimeofday(struct timeval *tv, struct timezone *tz)
{
    (void)tz;
    tv->tv_sec = 1763370000 + 37 * timeAt;
    tv->tv_usec = (123457 * (timeAt + 1)) % 1000000;
    timeAt++;
    record("gettimeofday -> %ld.%06ld", (long)tv->tv_sec, (long)tv->tv_usec);
    return 0;
}

void *malloc(size_t size)
{
    uintptr_t from = (uintptr_t)__builtin_return_address(0);

    if (side != NULL && from >= side->queueLo && from < side->queueHi) {
        mallocAt++;
        if (mallocAt == script.failMalloc) {
            record("malloc %zu from queue -> NULL", size);
            return NULL;
        }
    }
    return __libc_malloc(size);
}

int usleep(useconds_t usec)
{
    record("usleep %u", (unsigned int)usec);
    if (turnAt++ >= script.turns)
        longjmp(loopEnd, 1);
    return 0;
}

unsigned int sleep(unsigned int seconds)
{
    record("sleep %u", seconds);
    return 0;
}

int pthread_setname_np(pthread_t thread, const char *name)
{
    (void)thread;
    record("pthread_setname_np %s", name);
    return 0;
}

int pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*start)(void *), void *arg)
{
    int v = createAt < script.nCreates ? script.creates[createAt] : 0;

    (void)attr;
    (void)arg;
    createAt++;
    record("pthread_create %s -> %d",
           side != NULL && start == side->recv ? "KlipperRecv" : side != NULL && start == side->cmd ? "KlipperCMD" : "other", v);
    *thread = 0;
    return v;
}

static int writeEntry(uintptr_t address, const uint32_t words[2])
{
    long page = sysconf(_SC_PAGESIZE);
    uintptr_t start = address & ~(uintptr_t)(page - 1);
    size_t span = address + 8 > start + page ? 2 * page : page;

    if (mprotect((void *)start, span, PROT_READ | PROT_WRITE | PROT_EXEC) != 0)
        return -1;
    memcpy((void *)address, words, 8);
    __builtin___clear_cache((char *)address, (char *)address + 8);
    return mprotect((void *)start, span, PROT_READ | PROT_EXEC);
}

static void patchAll(void)
{
    size_t i;

    for (i = 0; i < PATCHES; i++) {
        uint32_t jump[2] = {0xe51ff004, (uint32_t)(uintptr_t)patches[i].stub};

        memcpy(original[i], (void *)patches[i].address, 8);
        if (writeEntry(patches[i].address, jump) != 0)
            fatal("an entry could not be patched");
    }
}

static void restoreAll(void)
{
    size_t i;

    for (i = 0; i < PATCHES; i++)
        if (writeEntry(patches[i].address, original[i]) != 0 ||
            memcmp((void *)patches[i].address, original[i], 8) != 0)
            fatal("an entry could not be restored");
}

/* The shim walks and builds lists on its own, bounded, so a mutant of our ring.h copy cannot change the scenario. */
static KlipperRequest *entryOf(struct ring_link *node)
{
    return (KlipperRequest *)((char *)node - offsetof(KlipperRequest, list));
}

static void clearList(const Side *s)
{
    struct ring_link *node = s->head->next;
    int steps = 0;

    while (node != NULL && node != s->head && steps++ < 10000) {
        struct ring_link *next = node->next;

        free(entryOf(node)->text);
        free(entryOf(node));
        node = next;
    }
    s->head->next = s->head;
    s->head->prev = s->head;
}

static void addTail(struct ring_link *node, struct ring_link *head)
{
    node->next = head;
    node->prev = head->prev;
    head->prev->next = node;
    head->prev = node;
}

static void setup(const Side *s, const Spec *specs, int nSpecs, int watchdog, size_t prefill)
{
    int i;

    clearList(s);
    if (pthread_rwlock_init(s->lock, NULL) != 0)
        fatal("rwlock init");
    memset(s->cond, 0, sizeof(pthread_cond_t));
    s->cond[0x11] = 0x5a;
    *s->watchdog = watchdog;
    memset(s->buffer, 0, 0x200000);
    memset(s->buffer, 'p', prefill);
    *s->fill = prefill;
    for (i = 0; i < nSpecs; i++) {
        KlipperRequest *req = __libc_malloc(sizeof(*req));
        size_t len = strlen(specs[i].text);

        if (req == NULL || (req->text = __libc_malloc(len + 2)) == NULL)
            fatal("no memory for a record");
        memcpy(req->text, specs[i].text, len);
        req->text[len] = 0x03;
        req->text[len + 1] = '\0';
        req->textLen = len + 1;
        req->waiting = specs[i].waiting;
        req->resends = specs[i].resends;
        req->timeout = 100;
        req->timeoutReload = 100;
        req->origin = specs[i].origin;
        req->replyCode = specs[i].code;
        req->id = specs[i].id;
        addTail(&req->list, s->head);
    }
    connectedAt = connectAt = readAt = turnAt = createAt = mallocAt = timeAt = 0;
    trace[0] = '\0';
}

static void snapshot(const Side *s, char *out, size_t size)
{
    struct ring_link *node = s->head->next;
    struct ring_link *prev = s->head;
    size_t used;
    uint64_t h = 0xcbf29ce484222325ULL;
    size_t i;
    int steps = 0;

    for (i = 0; i < 0x200000; i++)
        h = (h ^ (unsigned char)s->buffer[i]) * 0x100000001b3ULL;
    used = snprintf(out, size, "watchdog=%d fill=%zu buffer=%016llx cond17=%u list:", *s->watchdog, *s->fill,
                    (unsigned long long)h, s->cond[0x11]);
    while (node != NULL && node != s->head && steps++ < 10000 && used < size) {
        KlipperRequest *req = entryOf(node);

        used += snprintf(out + used, size - used, " [%u %u %d %d %d %d %d %zu %s %.*s]", req->waiting, req->resends,
                         req->timeout, req->timeoutReload, req->origin, req->replyCode, req->id, req->textLen,
                         node->prev == prev ? "linked" : "prev-broken", (int)req->textLen,
                         req->text != NULL ? req->text : "(null)");
        prev = node;
        node = node->next;
    }
    if (used < size)
        snprintf(out + used, size - used, " end %s%s", node == s->head ? "head" : "lost",
                 s->head->prev == prev ? "" : " head-prev-broken");
}

typedef int (*Action)(const Side *s, const void *arg);

static int cases, bad;

static void run(const char *name, const Spec *specs, int nSpecs, int watchdog, size_t prefill, const Script *sc,
                Action action, const void *arg)
{
    static char stockTrace[sizeof(trace)];
    static char stockState[1 << 20];
    static char ourState[1 << 20];
    int ret[2], k, same = 1;

    script = *sc;
    patchAll();
    for (k = 0; k < 2; k++) {
        side = &sides[k];
        setup(side, specs, nSpecs, watchdog, prefill);
        ret[k] = action(side, arg);
        snapshot(side, k == 0 ? stockState : ourState, sizeof(stockState));
        if (k == 0)
            memcpy(stockTrace, trace, strlen(trace) + 1);
        side = NULL;
    }
    restoreAll();
    if (getenv("K2_K1_DUMP") != NULL && strstr(getenv("K2_K1_DUMP"), name) != NULL)
        printf("DUMP %s stock trace:\n%s\nDUMP %s stock state: %s\n", name, stockTrace, name, stockState);
    if (ret[0] != ret[1]) {
        printf("  return stock %d ours %d\n", ret[0], ret[1]);
        same = 0;
    }
    if (strcmp(stockTrace, trace) != 0) {
        size_t i = 0, line = 0;

        while (stockTrace[i] != '\0' && stockTrace[i] == trace[i])
            if (stockTrace[i++] == '\n')
                line = i;
        printf("  trace differs\n    stock %.400s\n    ours  %.400s\n", stockTrace + line, trace + line);
        same = 0;
    }
    if (strcmp(stockState, ourState) != 0) {
        printf("  state differs\n    stock %.400s\n    ours  %.400s\n", stockState, ourState);
        same = 0;
    }
    printf("%s %s return=%d trace=%zu state=%zu\n", same ? "OK" : "MISMATCH", name, ret[1], strlen(trace),
           strlen(ourState));
    fflush(stdout);
    cases++;
    bad += !same;
}

static int doReset(const Side *s, const void *arg)
{
    (void)arg;
    s->reset();
    return 0;
}

static int doExpired(const Side *s, const void *arg)
{
    (void)arg;
    return s->expired();
}

static int doCount(const Side *s, const void *arg)
{
    (void)arg;
    return s->count();
}

typedef struct {
    const char *method;
    const char *params;
    int code, origin;
} QueueArg;

static int doQueue(const Side *s, const void *arg)
{
    const QueueArg *q = arg;

    return s->queue((char *)q->method, q->params != NULL ? json_tokener_parse(q->params) : NULL, q->code, q->origin);
}

static int doDelete(const Side *s, const void *arg)
{
    KlipperRequest r;

    memset(&r, 0x33, sizeof(r));
    r.id = *(const int *)arg;
    return s->del(r);
}

static int doFlush(const Side *s, const void *arg)
{
    (void)arg;
    return s->flush();
}

static int doCmd(const Side *s, const void *arg)
{
    (void)arg;
    if (setjmp(loopEnd) == 0)
        s->cmd(NULL);
    return 0;
}

static int doRecv(const Side *s, const void *arg)
{
    (void)arg;
    if (setjmp(loopEnd) == 0)
        s->recv(NULL);
    return 0;
}

static int doRecvData(const Side *s, const void *arg)
{
    const Script *sc = arg;
    char *copy;
    int i;

    for (i = 0; i < sc->nReads; i++) {
        record("feed %ld", sc->reads[i].len);
        if ((copy = __libc_malloc(sc->reads[i].len + 1)) == NULL)
            fatal("no memory for a chunk");
        memcpy(copy, sc->reads[i].data, sc->reads[i].len);
        copy[sc->reads[i].len] = '\0';
        record("recvData -> %d", s->recvData(copy, sc->reads[i].len));
        free(copy);
    }
    return 0;
}

static int doInit(const Side *s, const void *arg)
{
    (void)arg;
    return s->init();
}

static char *slurp(const char *path, long *len)
{
    FILE *fp = fopen(path, "rb");
    char *buf = NULL;

    if (fp == NULL)
        fatal("cannot open a corpus file");
    if (fseek(fp, 0, SEEK_END) != 0 || (*len = ftell(fp)) < 0 || fseek(fp, 0, SEEK_SET) != 0 ||
        (buf = __libc_malloc(*len + 1)) == NULL || fread(buf, 1, *len, fp) != (size_t)*len)
        fatal("cannot read a corpus file");
    buf[*len] = '\0';
    fclose(fp);
    return buf;
}

#define N(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define CHUNKS(...) ((const Chunk[]){__VA_ARGS__})
#define LIT(s) {s, (long)sizeof(s) - 1}

static const Script none;

static void synthetic(void)
{
    static const Spec three[] = {
        {1, 1, 0, 2003, 111, "{\"id\":111,\"method\":\"info\"}"},
        {0, 1, 0x12, 2009, 222, "{\"id\":222,\"method\":\"objects/subscribe\"}"},
        {1, 0, 0x14, 5002, 333, "{\"id\":333,\"method\":\"gcode/script\"}"},
    };
    static Spec many[50];
    static char texts[50][32];
    static const QueueArg queue = {"objects/query", "{\"objects\":{\"configfile\":null},\"x\":\"a/b\"}", 2006, 0x12};
    static const QueueArg queueNull = {"info", NULL, 2003, 0};
    static const bool up[] = {true};
    static const bool down[] = {false};
    static const bool upThenDown[] = {true, false, false};
    static const int fail[] = {-1, -1, 0};
    static const int ok[] = {0};
    static const int createFail1[] = {11, 0};
    static const int createFail2[] = {0, 11};
    static const int ids[] = {222, 999, 111, 333};
    static const int watchdogs[] = {0, 98, 99, 100, 150};
    static char full[2048];
    char name[64];
    int i;
    Script sc;

    for (i = 0; i < 50; i++) {
        snprintf(texts[i], sizeof(texts[i]), "{\"id\":%d}", 1000 + i);
        many[i] = (Spec){1, 1, 0, 2000, 1000 + i, texts[i]};
    }
    run("reset", three, 3, 77, 0, &none, doReset, NULL);
    for (i = 0; i < N(watchdogs); i++) {
        snprintf(name, sizeof(name), "expired_%d", watchdogs[i]);
        run(name, NULL, 0, watchdogs[i], 0, &none, doExpired, NULL);
    }
    run("count_0", NULL, 0, 0, 0, &none, doCount, NULL);
    run("count_3", three, 3, 0, 0, &none, doCount, NULL);
    run("queue", three, 3, 0, 0, &none, doQueue, &queue);
    run("queue_null_params", NULL, 0, 0, 0, &none, doQueue, &queueNull);
    run("queue_49", many, 49, 0, 0, &none, doQueue, &queue);
    run("queue_full", many, 50, 0, 0, &none, doQueue, &queue);
    sc = none;
    sc.failMalloc = 1;
    run("queue_record_malloc_fails", three, 3, 0, 0, &sc, doQueue, &queue);
    sc.failMalloc = 2;
    run("queue_text_malloc_fails", three, 3, 0, 0, &sc, doQueue, &queue);
    for (i = 0; i < N(ids); i++) {
        snprintf(name, sizeof(name), "delete_%d", ids[i]);
        run(name, three, 3, 0, 0, &none, doDelete, &ids[i]);
    }
    run("delete_empty", NULL, 0, 0, 0, &none, doDelete, &ids[0]);
    run("delete_only", three, 1, 0, 0, &none, doDelete, &ids[2]);
    run("flush", three, 3, 0, 0, &none, doFlush, NULL);
    run("flush_empty", NULL, 0, 0, 0, &none, doFlush, NULL);
    sc = none;
    sc.connected = up;
    sc.nConnected = 1;
    sc.turns = 4;
    run("cmd_sends_one_per_turn", three, 3, 0, 0, &sc, doCmd, NULL);
    run("cmd_watchdog_98", three, 3, 98, 0, &sc, doCmd, NULL);
    sc.connected = upThenDown;
    sc.nConnected = 3;
    sc.connect = fail;
    sc.nConnect = 3;
    sc.turns = 4;
    run("cmd_watchdog_99_reconnects", three, 3, 99, 0, &sc, doCmd, NULL);
    sc.connected = down;
    sc.nConnected = 1;
    sc.connect = ok;
    sc.nConnect = 1;
    sc.turns = 2;
    run("cmd_down_reconnect_ok", three, 3, 5, 0, &sc, doCmd, NULL);
    sc = none;
    sc.nCreates = 0;
    run("init", NULL, 0, 3, 0, &sc, doInit, NULL);
    run("init_over_records", three, 3, 0, 0, &sc, doInit, NULL);
    sc.creates = createFail1;
    sc.nCreates = 2;
    run("init_recv_create_fails", NULL, 0, 0, 0, &sc, doInit, NULL);
    sc.creates = createFail2;
    run("init_cmd_create_fails", NULL, 0, 0, 0, &sc, doInit, NULL);
    memset(full, ' ', sizeof(full));
    memcpy(full, "{\"id\":111,\"result\":{}}", 22);
    full[sizeof(full) - 1] = 0x03;
    sc = none;
    sc.reads = CHUNKS(LIT(""), {"", -1}, LIT("{\"id\":222,\"result\":{\"a\":1}}\x03"), {full, sizeof(full)});
    sc.nReads = 4;
    run("recv_thread", three, 3, 40, 0, &sc, doRecv, NULL);
}

static void frames(void)
{
    static const Spec three[] = {
        {0, 1, 0, 2003, 111, "{\"id\":111,\"method\":\"info\"}"},
        {0, 1, 0x12, 2009, 222, "{\"id\":222,\"method\":\"objects/subscribe\"}"},
        {0, 0, 0x14, 5002, 333, "{\"id\":333,\"method\":\"gcode/script\"}"},
        {0, 1, 0x14, 5003, 444, "{\"id\":444,\"method\":\"gcode/fast_script\"}"},
    };
    static const char *g28 = "{\"id\":%d,\"error\":{\"error\":\"WebRequestError\",\"message\":\"Must home axis first: G28\"}}\x03";
    char a[256], b[256], c[256], d[256];
    Script sc = none;

    snprintf(a, sizeof(a), g28, 111);
    snprintf(b, sizeof(b), g28, 333);
    snprintf(c, sizeof(c), g28, 0);
    snprintf(d, sizeof(d), "%s", "{\"id\":444,\"error\":{\"error\":\"x\",\"message\":\"Timer too close\"}}\x03");
    sc.reads = CHUNKS({a, (long)strlen(a)}, {b, (long)strlen(b)}, {c, (long)strlen(c)}, {d, (long)strlen(d)});
    sc.nReads = 4;
    run("frames_errors", three, 4, 0, 0, &sc, doRecvData, &sc);
    sc.reads = CHUNKS(LIT("{\"id\":222,\"res"), LIT("ult\":{}}\x03{\"method\":\"process_status_update\",\"params\":{}}\x03"),
                      LIT("not json\x03{\"id\":\"111\"}\x03{\"id\":999,\"result\":{}}\x03{\"id\":0,\"result\":{}}\x03"),
                      LIT("{\"id\":444,\"result\":[]}\x03{\"id\":333,\"result\":{}}\x03"));
    sc.nReads = 4;
    run("frames_split_and_odd", three, 4, 0, 0, &sc, doRecvData, &sc);
    sc.reads = CHUNKS(LIT("{\"id\":111,\"result\":{}}\x03"));
    sc.nReads = 1;
    run("frames_overflow", three, 4, 0, 0x1fffff - 10, &sc, doRecvData, &sc);
    run("frames_fits", three, 4, 0, 0x1fffff - 30, &sc, doRecvData, &sc);
}

static void recorded(const char *stream, const char *requests)
{
    static Spec specs[4096];
    static char texts[4096][64];
    static Chunk chunks[1 << 15];
    long len, rlen, pos, at;
    char *data = slurp(stream, &len);
    char *req = slurp(requests, &rlen);
    char *line = strtok(req, "\n");
    int n = 0, k, sizes[] = {2048, 4096, 700};
    char name[64];
    Script sc = none;

    while (line != NULL && n < N(specs)) {
        int id, code;

        if (sscanf(line, "%d %d", &id, &code) == 2) {
            snprintf(texts[n], sizeof(texts[n]), "{\"id\":%d}", id);
            specs[n] = (Spec){0, 1, 0x12, code, id, texts[n]};
            n++;
        }
        line = strtok(NULL, "\n");
    }
    pos = 0;
    k = 0;
    while (pos < len && k < N(chunks)) {
        char *end = memchr(data + pos, 0x03, len - pos);

        at = end != NULL ? end - data + 1 : len;
        chunks[k++] = (Chunk){data + pos, at - pos};
        pos = at;
    }
    sc.reads = chunks;
    sc.nReads = k;
    run("recorded_one_frame_per_read", specs, n, 0, 0, &sc, doRecvData, &sc);
    for (int s = 0; s < N(sizes); s++) {
        k = 0;
        for (pos = 0; pos < len && k < N(chunks); pos += sizes[s])
            chunks[k++] = (Chunk){data + pos, len - pos < sizes[s] ? len - pos : sizes[s]};
        sc.nReads = k;
        snprintf(name, sizeof(name), "recorded_reads_of_%d", sizes[s]);
        run(name, specs, n, 0, 0, &sc, doRecvData, &sc);
    }
}

__attribute__((constructor)) static void replayMain(void)
{
    const char *stream = getenv("K2_K1_STREAM");
    const char *requests = getenv("K2_K1_REQUESTS");
    Dl_info info;
    const ElfW(Sym) *sym = NULL;

    if (dladdr1((void *)PrintControlQueueRequest, &info, (void **)&sym, RTLD_DL_SYMENT) == 0 || sym == NULL)
        fatal("no symbol size for PrintControlQueueRequest");
    sides[1].queueLo = (uintptr_t)PrintControlQueueRequest;
    sides[1].queueHi = sides[1].queueLo + sym->st_size;
    sides[0].queueHi = 0xaa0f4;
    for (int k = 0; k < 2; k++) {
        sides[k].head->next = sides[k].head;
        sides[k].head->prev = sides[k].head;
    }
    if ((char *)&sendGcodeList != (char *)(&serialSendCond + 1))
        fatal("serialSendCond does not lie right before our list, as it does in stock");
    if (stream == NULL || requests == NULL)
        fatal("K2_K1_STREAM and K2_K1_REQUESTS are needed");
    synthetic();
    frames();
    recorded(stream, requests);
    printf("TOTAL %d MISMATCH %d\n", cases, bad);
    fflush(stdout);
    _exit(bad != 0);
}
