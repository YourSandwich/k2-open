/* Replay of Control/AppModeSdPrint.c: preloaded into stock master-server under qemu-arm, this constructor runs
 * stock's functions by address and ours on the same sync-queue replies, link flag, device state and parameters, with
 * the entries of the other parts layers 3 and 4 call pointed at shared recording stubs, and compares returns, log
 * lines and stub calls in order, klippy requests (ids masked), the replies left, threads and waits; exits before
 * main. Ours is included so the replay reaches its file-static state. */

#include "AppModeSdPrint.c"

#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/mman.h>

#include "ring.h"

#define REPLY "{\"id\":123,\"result\":{}}"
#define ERROR_REPLY "{\"id\":123,\"error\":{\"message\":\"fail\"}}"
#define SLEEP_LIMIT 100000UL
#define DETECT_LIMIT 1000

_Static_assert(sizeof(AiControlPrefer) == 0x94, "stock's memset size (0x93d9c)");

typedef struct BigMsg {
    long mtype;
    char text[0x2010];
} BigMsg;

struct Case;
typedef void (*CaseFn)(bool ours, const struct Case *c);

struct Case {
    char name[96];
    CaseFn fn;
    int a, b, c, d, e;
    char *text;
};

typedef struct Side {
    pthread_t *printReady;
    pthread_t *stopReady;
    char *stopBusy;
} Side;

static const Side stockSide = {(pthread_t *)0x24da58, (pthread_t *)0x24da5c, (char *)0x24da60};
static const Side oursSide = {&printReadyThread, &stopReadyThread, &stopReadyBusy};
static const Side *side;

static int *const stockSyncQueue = (int *)0x23f368;
static struct ring_link *const stockCmdList = (struct ring_link *)0x250740;
static bool *const stockLinkUp = (bool *)0x24d958;
static DeviceState *const stockStatus = (DeviceState *)0x2453a0;
static UpdataPara *const stockUpdataPara = (UpdataPara *)0x23ff78;

static CmdSyncRecv_t (*const stockRecv)(void) = (CmdSyncRecv_t (*)(void))0x901b0;
static int (*const stockWait)(void) = (int (*)(void))0x902bc;
static int (*const stockTimeout)(int) = (int (*)(int))0x90314;
static void (*const stockFlush)(void) = (void (*)(void))0x903cc;
static void (*const stockScript)(char *) = (void (*)(char *))0x90454;
static void (*const stockFastScript)(char *) = (void (*)(char *))0x904b0;
static void (*const stockMethod)(char *) = (void (*)(char *))0x9050c;
static void (*const stockReset)(void) = (void (*)(void))0x90544;

const ProtobufCMessageDescriptor ai_control_prefer__descriptor = {.name = "AiControlPrefer"};
/* The preparation thread needs these to load; no case runs it, because it is stock's word for word. */
const ProtobufCMessageDescriptor gcode_cmd__descriptor, multi_fan__descriptor;
ManagerHandle *mainControllerHandle;

static struct {
    int phase;
    int devState;
    int devMode;
    int loadingRounds;
    int motorError;
    int createFails;
    unsigned long stageAt;
    unsigned long busyClearAt;
    unsigned long phase4At;
    unsigned long runDisAt;
    unsigned long zAt;
    int zAfter;
    double runDis;
    int cancelAt;
    int detect[8];
    int faultAtDetect;
    int faultTo;
    int runDisAtDetect;
    unsigned long long clockStep;
    int powerLoss;
    int sysCmd[2];
    int chute;
    int plate;
    int bedMesh;
    int waitBedSteady;
    bool forcedLeveling;
    struct {
        int sw, firstfloor, datacollect, flowdetect, flowEm, opt, pmOpt;
    } ai;
    char flowPath[600];
} script;

static PrintInfo printInfo;
static char logText[65536];
static char result[131072];
static char scratchDir[512];
static unsigned long sleeps, sleptUs, clockNow, injectAt;
static unsigned long long clockMs;
static int loadingCalls, cancelCalls, detectCalls, sysCmdCalls;

static void finish(int code)
{
    if (msgctl(*stockSyncQueue, IPC_RMID, NULL) == 0)
        printf("QUEUE_REMOVED\n");
    fflush(stdout);
    _exit(code);
}

static void note(const char *format, ...)
{
    size_t used = strlen(logText);
    va_list ap;

    va_start(ap, format);
    vsnprintf(logText + used, sizeof(logText) - used, format, ap);
    va_end(ap);
}

/* Stock's :1027 line passes two ints to "%.2f"; it is printed by the types passed. */
void logcImpl(int level, const char *location, const char *format, ...)
{
    size_t used = strlen(logText);
    va_list ap;

    snprintf(logText + used, sizeof(logText) - used, "[%d %s] ", level, location);
    used = strlen(logText);
    va_start(ap, format);
    if (strcmp(location, "Control/AppModeSdPrint.c:1027") == 0) {
        int x = va_arg(ap, int);
        int y = va_arg(ap, int);
        double modelX = va_arg(ap, double);
        double modelY = va_arg(ap, double);
        double need = va_arg(ap, double);

        snprintf(logText + used, sizeof(logText) - used, "<%s> ints %d %d doubles %a %a %a", format, x, y, modelX,
                 modelY, need);
    } else {
        vsnprintf(logText + used, sizeof(logText) - used, format, ap);
    }
    va_end(ap);
}

ssize_t ControllerSyncRecv(void *buf, long mtype, int flags)
{
    return ((ssize_t (*)(void *, long, int))0xeea30)(buf, mtype, flags);
}

int PrintControlQueueRequest(char *method, struct json_object *params, unsigned int replyCode, int origin)
{
    return ((int (*)(char *, struct json_object *, int, int))0xa9e0c)(method, params, replyCode, origin);
}

int PrintControlFlushRequests(void)
{
    return ((int (*)(void))0xaa25c)();
}

bool SocketKlipperIsConnected(void)
{
    return ((bool (*)(void))0x51e4c)();
}

DeviceState ShareStateGetDeviceState(void)
{
    return ((DeviceState (*)(void))0x3ec2c)();
}

UpdataPara ShareStateGetUpdataPara(void)
{
    return ((UpdataPara (*)(void))0x3eb34)();
}

void ShareStateSetUpdataPara(UpdataPara para)
{
    ((void (*)(UpdataPara))0x3ead4)(para);
}

char AppFuncModuleReplyHasError(char *reply)
{
    return ((char (*)(char *))0xbdeac)(reply);
}

struct json_object *SystemCmdJsonGet(struct json_object *obj, const char *key, int type)
{
    return ((struct json_object * (*)(struct json_object *, const char *, int))0x1a8308)(obj, key, type);
}

static void post(long mtype, const char *text)
{
    CmdSyncRecv_t msg;

    memset(&msg, 0, sizeof(msg));
    msg.mtype = mtype;
    snprintf(msg.buf, sizeof(msg.buf), "%s", text);
    if (msgsnd(*stockSyncQueue, &msg, strlen(msg.buf) + 5, IPC_NOWAIT) != 0) {
        printf("ERROR msgsnd\n");
        finish(2);
    }
}

int usleep(useconds_t us)
{
    sleeps++;
    sleptUs += us;
    if (sleeps == injectAt)
        post(5002, REPLY);
    if (sleeps == script.stageAt)
        stockStatus->prepareStage = 100;
    if (sleeps == script.busyClearAt)
        *side->stopBusy = 0;
    if (sleeps == script.phase4At)
        script.phase = 4;
    if (sleeps == script.runDisAt)
        printInfo.runDis = script.runDis;
    if (sleeps == script.zAt)
        stockStatus->position.z = script.zAfter;
    if (sleeps > SLEEP_LIMIT) {
        printf("ERROR a wait did not end within %lu sleeps\n", SLEEP_LIMIT);
        finish(3);
    }
    return 0;
}

time_t time(time_t *out)
{
    clockNow++;
    if (out != NULL)
        *out = (time_t)clockNow;
    return (time_t)clockNow;
}

static const char *routineName(void *(*start)(void *))
{
    if ((uintptr_t)start == 0x943f8 || start == PrintReadyThread)
        return "printReady";
    if ((uintptr_t)start == 0x998cc || start == StopReadyThread)
        return "stopReady";
    return "unknown";
}

static const char *handleName(const pthread_t *thread)
{
    return thread == side->printReady ? "printReady" : thread == side->stopReady ? "stopReady" : "other";
}

int pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*start)(void *), void *arg)
{
    note("{create %s %s attr %s arg %s -> %d} ", handleName(thread), routineName(start), attr ? "set" : "NULL",
         arg ? "set" : "NULL", script.createFails ? 11 : 0);
    if (script.createFails)
        return 11;
    *thread = (pthread_t)0x1234;
    return 0;
}

int pthread_detach(pthread_t thread)
{
    note("{detach %#lx} ", (unsigned long)thread);
    return 0;
}

int pthread_cancel(pthread_t thread)
{
    note("{cancel %#lx} ", (unsigned long)thread);
    return 0;
}

int pthread_join(pthread_t thread, void **ret)
{
    note("{join %#lx %s} ", (unsigned long)thread, ret ? "set" : "NULL");
    return 0;
}

int pthread_setname_np(pthread_t thread, const char *name)
{
    note("{setname %s %s} ", thread == pthread_self() ? "self" : "other", name);
    return 0;
}

#define STUB_VOID(name) \
    void name(void) { note("{" #name "} "); }
#define STUB_VOID_INT(name) \
    void name(int v) { note("{" #name " %d} ", v); }
#define STUB_VOID_UNSIGNED(name) \
    void name(unsigned int v) { note("{" #name " %u} ", v); }
#define STUB_PATH(name) \
    char *name(void) { note("{" #name "} "); return "/fake/" #name; }

STUB_VOID(AppPrintRequestMorphRefresh)
STUB_VOID(MaterialDetectPrintStart)
STUB_VOID(MaterialDetectPrintEnd)
STUB_VOID(AppPrintClearFaultCodes)
STUB_VOID(AppPrintUpdateFaultCodes)
STUB_VOID(AppPrintModeTick)
STUB_VOID(ShareStateClearPrepareSteps)
STUB_VOID(ShareStateSyncPrepareStepArrayToPrintState)
STUB_VOID(PrintControlClearSerialPending)
STUB_VOID(EmptyPrintDetectStop)
STUB_VOID(DataTrackingPrintEnd)
STUB_VOID(AppPrintRemoveWorkInfo)
STUB_VOID(AppPrintUpdateTotalTime)
STUB_VOID(AppPrintUpdateTotalMaterial)
STUB_VOID(DataTrackingPrintFinish)
STUB_VOID(DataTrackingCfsPrintEnd)
STUB_VOID_INT(ControllerSetPhase)
STUB_VOID_UNSIGNED(ShareStateAddPrepareStep)
STUB_VOID_UNSIGNED(ShareStateSetPrepareStage)
STUB_VOID_INT(ShareStateSetPrepareStepIndex)
STUB_VOID_INT(DataTrackingCapture)
STUB_VOID_UNSIGNED(AppPrintSetDevState)
STUB_VOID_UNSIGNED(AppPrintSetDevMode)
STUB_PATH(FileManagerGetMaterialBoxInfoPath)
STUB_PATH(FileManagerGetTnDataPath)
STUB_PATH(FileManagerGetLocalGcodeFileInfoPath)
STUB_PATH(FileManagerGetPrinterCfgPath)

void DataTrackingEnvSnapshot(int interval)
{
    note("{DataTrackingEnvSnapshot %d} ", interval);
}

void AppFuncModuleSetCancel(bool cancel)
{
    note("{AppFuncModuleSetCancel %d} ", cancel);
}

bool AppFuncModuleGetCancel(void)
{
    cancelCalls++;
    note("{AppFuncModuleGetCancel} ");
    return script.cancelAt != 0 && cancelCalls >= script.cancelAt;
}

void DataTrackingSendKey714(unsigned int stage, unsigned int event, int status)
{
    note("{DataTrackingSendKey714 %u %u %d} ", stage, event, status);
}

int ControllerGetPhase(void)
{
    note("{ControllerGetPhase} ");
    return script.phase;
}

int AppPrintGetDevState(void)
{
    note("{AppPrintGetDevState} ");
    return script.devState;
}

int AppPrintGetDevMode(void)
{
    note("{AppPrintGetDevMode} ");
    return script.devMode;
}

int ControllerLoadingInProgress(void)
{
    loadingCalls++;
    note("{ControllerLoadingInProgress} ");
    return loadingCalls <= script.loadingRounds;
}

int AppPrintHasMotorError(void)
{
    note("{AppPrintHasMotorError} ");
    return script.motorError;
}

int AppPrintCreateDelayImage(void)
{
    note("{AppPrintCreateDelayImage} ");
    return 0;
}

int AppPrintUploadHistory(char arg)
{
    note("{AppPrintUploadHistory %d} ", arg);
    return 0;
}

PrintInfo *ShareStateGetPrintInfo(void)
{
    note("{ShareStateGetPrintInfo} ");
    return &printInfo;
}

void AppPrintSetFault(int code, char *msg, char *value, int errOverride)
{
    note("{AppPrintSetFault %#x %s %s %d} ", code, msg, value != NULL ? value : "NULL", errOverride);
}

int AppPrintWaitBedSteady(void)
{
    note("{AppPrintWaitBedSteady} ");
    return script.waitBedSteady;
}

int AppPrintCopyCameraImages(int arg)
{
    note("{AppPrintCopyCameraImages %d} ", arg);
    return 0;
}

int AppPrintAiDetectForeignBody(int arg, float *size)
{
    int call = detectCalls++;

    note("{AppPrintAiDetectForeignBody %d} ", arg);
    if (detectCalls > DETECT_LIMIT) {
        printf("ERROR the detection loop did not end within %d detections\n", DETECT_LIMIT);
        finish(3);
    }
    *size = 1.5f + (float)call;
    if (detectCalls == script.faultAtDetect)
        stockStatus->fault.code = script.faultTo;
    if (detectCalls == script.runDisAtDetect)
        printInfo.runDis = script.runDis;
    return script.detect[call < 8 ? call : 7];
}

int AppPrintAiDetectPlateMissing(int arg)
{
    note("{AppPrintAiDetectPlateMissing %d} ", arg);
    return script.plate;
}

int AppPrintAiDetectChuteBlock(int arg)
{
    note("{AppPrintAiDetectChuteBlock %d} ", arg);
    return script.chute;
}

bool SystemCmdGetOutput(const char *cmd, char *out, int size)
{
    int call = sysCmdCalls++;

    note("{SystemCmdGetOutput %s %d %s} ", cmd, size, out[0] == '\0' ? "empty" : "set");
    return call < 2 && script.sysCmd[call];
}

bool *ConfigAnlGetForcedLeveling(void)
{
    note("{ConfigAnlGetForcedLeveling} ");
    return &script.forcedLeveling;
}

static unsigned long long fakeNowMs(TimeUtils *clock)
{
    (void)clock;
    note("{nowMs} ");
    clockMs += script.clockStep;
    return clockMs;
}

static TimeUtils fakeClock = {.nowMs = fakeNowMs};

TimeUtils *TimeUtilsCreate(void)
{
    note("{TimeUtilsCreate} ");
    return &fakeClock;
}

void TimeUtilsDestroy(TimeUtils *clock)
{
    note("{TimeUtilsDestroy %s} ", clock == &fakeClock ? "same" : "other");
}

SystemConfig SaveFileGetSystemConfig(void)
{
    SystemConfig settings;

    note("{SaveFileGetSystemConfig} ");
    memset(&settings, 0, sizeof(settings));
    return settings;
}

int SaveFileGetAiControlPrefer(AiControlPrefer *ai)
{
    const unsigned char *fields = (const unsigned char *)ai + sizeof(ai->base);
    const void *descriptor = ai->base.descriptor;
    size_t i, nonzero = 0;

    for (i = 0; i < sizeof(*ai) - sizeof(ai->base); i++)
        nonzero += fields[i] != 0;
    note("{SaveFileGetAiControlPrefer %s base %u %s nonzero %zu} ",
         (uintptr_t)descriptor == 0x204888 || descriptor == &ai_control_prefer__descriptor ? "AiControlPrefer" : "other",
         ai->base.n_unknown_fields, ai->base.unknown_fields == NULL ? "NULL" : "set", nonzero);
    ai->sw = script.ai.sw;
    ai->firstfloor = script.ai.firstfloor;
    ai->datacollect = script.ai.datacollect;
    ai->flowdetect = script.ai.flowdetect;
    ai->flow_em_detect = script.ai.flowEm;
    ai->optimalheight = script.ai.opt;
    ai->platemissing_optimal_height = script.ai.pmOpt;
    return 1;
}

int SaveFileSetZPos(double z)
{
    note("{SaveFileSetZPos %a} ", z);
    return 0;
}

long long AppFuncModuleNowMs(void)
{
    note("{AppFuncModuleNowMs} ");
    return 0;
}

int PowerLossCheckMaterials(const char *filePath, const char *fileInfoPath, const char *tnDataPath, const char *materialPath)
{
    note("{PowerLossCheckMaterials %s %s %s %s} ", filePath, fileInfoPath, tnDataPath, materialPath);
    return script.powerLoss;
}

char *FileManagerGetPrintParaConfigPath(void)
{
    note("{FileManagerGetPrintParaConfigPath} ");
    return script.flowPath;
}

bool SystemCmdFileContains(const char *path, const char *text)
{
    note("{SystemCmdFileContains %s %s} ", path, text);
    return script.bedMesh;
}

static const struct {
    uintptr_t address;
    void *stub;
} patches[] = {
    {0xf2668, (void *)AppPrintRequestMorphRefresh},
    {0x9ea0c, (void *)MaterialDetectPrintStart},
    {0x9eae8, (void *)MaterialDetectPrintEnd},
    {0xf2578, (void *)AppPrintClearFaultCodes},
    {0xf6fe0, (void *)AppPrintUpdateFaultCodes},
    {0xf56cc, (void *)AppPrintModeTick},
    {0x407b8, (void *)ShareStateClearPrepareSteps},
    {0x40aa8, (void *)ShareStateSyncPrepareStepArrayToPrintState},
    {0xa38bc, (void *)PrintControlClearSerialPending},
    {0xab640, (void *)EmptyPrintDetectStop},
    {0xe4a74, (void *)DataTrackingPrintEnd},
    {0xfa564, (void *)AppPrintRemoveWorkInfo},
    {0xfa584, (void *)AppPrintUpdateTotalTime},
    {0xfa650, (void *)AppPrintUpdateTotalMaterial},
    {0xe57bc, (void *)DataTrackingPrintFinish},
    {0x45910, (void *)DataTrackingCfsPrintEnd},
    {0xe5e24, (void *)ControllerSetPhase},
    {0x40734, (void *)ShareStateAddPrepareStep},
    {0x3ff04, (void *)ShareStateSetPrepareStage},
    {0x40f68, (void *)ShareStateSetPrepareStepIndex},
    {0xe584c, (void *)DataTrackingCapture},
    {0xf23bc, (void *)AppPrintSetDevState},
    {0xf2330, (void *)AppPrintSetDevMode},
    {0x1a5074, (void *)FileManagerGetMaterialBoxInfoPath},
    {0x1a50a4, (void *)FileManagerGetTnDataPath},
    {0x1a5134, (void *)FileManagerGetLocalGcodeFileInfoPath},
    {0x1a5254, (void *)FileManagerGetPrinterCfgPath},
    {0x1a52fc, (void *)FileManagerGetPrintParaConfigPath},
    {0xe4cbc, (void *)DataTrackingEnvSnapshot},
    {0xb5f90, (void *)AppFuncModuleSetCancel},
    {0xb5f6c, (void *)AppFuncModuleGetCancel},
    {0xe5bac, (void *)DataTrackingSendKey714},
    {0xe5f84, (void *)ControllerGetPhase},
    {0xf2400, (void *)AppPrintGetDevState},
    {0xf237c, (void *)AppPrintGetDevMode},
    {0xe8540, (void *)ControllerLoadingInProgress},
    {0xf25b4, (void *)AppPrintHasMotorError},
    {0xfb518, (void *)AppPrintCreateDelayImage},
    {0xfb894, (void *)AppPrintUploadHistory},
    {0x403b8, (void *)ShareStateGetPrintInfo},
    {0xfa148, (void *)AppPrintSetFault},
    {0xfb6ec, (void *)AppPrintWaitBedSteady},
    {0xfbf70, (void *)AppPrintCopyCameraImages},
    {0xff228, (void *)AppPrintAiDetectForeignBody},
    {0xff720, (void *)AppPrintAiDetectPlateMissing},
    {0xffbf8, (void *)AppPrintAiDetectChuteBlock},
    {0x1a7fac, (void *)SystemCmdGetOutput},
    {0x26aa8, (void *)ConfigAnlGetForcedLeveling},
    {0x1af4e0, (void *)TimeUtilsCreate},
    {0x1af55c, (void *)TimeUtilsDestroy},
    {0x31120, (void *)SaveFileGetSystemConfig},
    {0x37648, (void *)SaveFileGetAiControlPrefer},
    {0x3bd44, (void *)SaveFileSetZPos},
    {0xb5ff8, (void *)AppFuncModuleNowMs},
    {0x12d3c8, (void *)PowerLossCheckMaterials},
    {0x1a8e18, (void *)SystemCmdFileContains},
};

static void patchAll(void)
{
    long page = sysconf(_SC_PAGESIZE);
    size_t i;

    for (i = 0; i < sizeof(patches) / sizeof(patches[0]); i++) {
        uintptr_t address = patches[i].address;
        uintptr_t start = address & ~(uintptr_t)(page - 1);
        size_t span = address + 8 > start + page ? 2 * (size_t)page : (size_t)page;
        uint32_t jump[2] = {0xe51ff004, (uint32_t)(uintptr_t)patches[i].stub};

        if (mprotect((void *)start, span, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
            printf("ERROR an entry could not be made writable\n");
            finish(2);
        }
        memcpy((void *)address, jump, sizeof(jump));
        __builtin___clear_cache((char *)address, (char *)address + sizeof(jump));
        if (mprotect((void *)start, span, PROT_READ | PROT_EXEC) != 0) {
            printf("ERROR an entry could not be sealed\n");
            finish(2);
        }
    }
}

static int takeAll(long mtype)
{
    BigMsg msg;
    int n = 0;

    while (msgrcv(*stockSyncQueue, &msg, sizeof(msg.text), mtype, IPC_NOWAIT) >= 0)
        n++;
    return n;
}

static void appendf(const char *format, ...)
{
    size_t used = strlen(result);
    va_list ap;

    va_start(ap, format);
    vsnprintf(result + used, sizeof(result) - used, format, ap);
    va_end(ap);
}

static void appendEscaped(const char *text, size_t len)
{
    size_t i;

    for (i = 0; i < len; i++) {
        unsigned char ch = (unsigned char)text[i];

        if (ch == '\n')
            appendf("\\n");
        else if (ch < 0x20 || ch >= 0x7f)
            appendf("\\x%02x", ch);
        else
            appendf("%c", ch);
    }
}

/* The request id is the send time ((sec % 1000) * 1e6 + usec), so only its digits are masked. */
static void appendRequests(void)
{
    size_t logUsed = strlen(logText);
    struct ring_link *p;

    appendf(" req=[");
    for (p = stockCmdList->next; p != stockCmdList; p = p->next) {
        const unsigned char *node = (const unsigned char *)p - 0x20;
        const char *text = *(char *const *)(node + 0x18);
        int len = *(const int *)(node + 0x1c);
        const char *id = strstr(text, "\"id\":");
        const char *rest = id != NULL ? id + 5 : text;
        int digits = 0;

        while (rest[digits] == '-' || (rest[digits] >= '0' && rest[digits] <= '9'))
            digits++;
        appendf("{%d %d %d %d o%d m%d len-id=%d} ", node[0], node[1], *(const int *)(node + 4),
                *(const int *)(node + 8), *(const int *)(node + 0xc), *(const int *)(node + 0x10), len - digits);
        if (id != NULL)
            appendEscaped(text, (size_t)(id + 5 - text));
        appendEscaped(rest + digits, strlen(rest + digits));
        appendf("; ");
    }
    appendf("]");
    PrintControlFlushRequests();
    logText[logUsed] = '\0';
}

static void postAll(const char *const *replies, size_t count)
{
    size_t i;

    for (i = 0; i < count && replies[i] != NULL; i++)
        post(5002, replies[i]);
}

static void recvCase(bool ours, const struct Case *c)
{
    CmdSyncRecv_t msg;
    int i;

    for (i = 0; i < c->a; i++)
        post(c->b, REPLY);
    msg = ours ? CmdSyncRecv() : stockRecv();
    appendf("mtype=%ld buf=", msg.mtype);
    appendEscaped(msg.buf, strlen(msg.buf));
}

static void waitCase(bool ours, const struct Case *c)
{
    int i;

    for (i = 0; i < c->a; i++)
        post(5002, REPLY);
    injectAt = (unsigned long)c->b;
    appendf("ret=%d", ours ? CmdSyncWait() : stockWait());
}

static void timeoutCase(bool ours, const struct Case *c)
{
    int i;

    for (i = 0; i < c->a; i++)
        post(5002, REPLY);
    injectAt = (unsigned long)c->b;
    appendf("ret=%d", ours ? DelaySelfCalibrationGenericReplyTimeout(c->c) : stockTimeout(c->c));
}

static void flushCase(bool ours, const struct Case *c)
{
    int i;

    for (i = 0; i < c->a; i++)
        post(5002, REPLY);
    for (i = 0; i < c->b; i++)
        post(5003, REPLY);
    if (ours)
        CmdSyncFlush();
    else
        stockFlush();
}

static void sendCase(bool ours, const struct Case *c)
{
    if (c->a == 0)
        ours ? SdPrintGcodeScript(c->text) : stockScript(c->text);
    else if (c->a == 1)
        ours ? SdPrintGcodeFastScript(c->text) : stockFastScript(c->text);
    else
        ours ? SdPrintMethod(c->text) : stockMethod(c->text);
}

static void resetCase(bool ours, const struct Case *c)
{
    *stockLinkUp = c->a != 0;
    stockStatus->klipperStatus = c->b;
    stockUpdataPara->axisOffset.z = c->c;
    post(5002, REPLY);
    post(5002, REPLY);
    post(5002, REPLY);
    if (ours)
        SdPrintResetKlipperStatus();
    else
        stockReset();
}

static void powerLossCase(bool ours, const struct Case *c)
{
    script.powerLoss = c->a;
    stockStatus->materialDetect = c->b;
    appendf("ret=%d", ours ? SdPrintPowerLossCheck(printInfo.filePath)
                           : ((int (*)(char *))0x900d4)(printInfo.filePath));
}

static const char *const tcmdColors[] = {"T1A2B3C", "T1A2B3C", "T1A2B3C", "", "12345678", "T1A"};

static void tcmdCase(bool ours, const struct Case *c)
{
    snprintf(stockUpdataPara->colorToMaterial, sizeof(stockUpdataPara->colorToMaterial), "%s", tcmdColors[c->a]);
    if (c->b != 0)
        injectAt = (unsigned long)c->b;
    else
        post(5002, c->text);
    appendf("ret=%d", ours ? SdPrintManualTcmd() : ((int (*)(void))0x906d0)());
}

static const char *const flowFiles[] = {
    NULL,
    "[1, 2]",
    "{\"x\": 1}",
    "{\"flow_detect\": {\"PLA\": {\"min\": 0.03, \"max\": 0.06, \"optimal\": 0.045}}}",
    "{\"flow_detect\": {\"other\": {\"min\": 0.02, \"max\": 0.05, \"optimal\": 0.035}}}",
    "{\"flow_detect\": {\"ABS\": {}}}",
    "{\"flow_detect\": {\"PLA\": {\"min\": 1, \"max\": 0.06, \"optimal\": 0.045}}}",
    "{\"flow_detect\": 5}",
    "{\"flow_detect\": {\"PLA\": {\"min\": 0.03, \"max\": 0.06}}}",
    "{\"flow_detect\": {\"PLA\": 7, \"other\": {\"min\": 0.02, \"max\": 0.05, \"optimal\": 0.035}}}",
};
static const double flowCurrents[] = {0.045, 0.07, 0.03, __builtin_nan("")};

static void writeScratch(const char *path, const char *text)
{
    FILE *file = fopen(path, "w");

    if (file == NULL || fputs(text, file) < 0 || fclose(file) != 0) {
        printf("ERROR %s could not be written\n", path);
        finish(2);
    }
}

static void flowCase(bool ours, const struct Case *c)
{
    double current = flowCurrents[c->b];

    snprintf(script.flowPath, sizeof(script.flowPath), "%s/%s", scratchDir,
             flowFiles[c->a] != NULL ? "flow.json" : "missing.json");
    if (flowFiles[c->a] != NULL)
        writeScratch(script.flowPath, flowFiles[c->a]);
    snprintf(printInfo.printMaterial, sizeof(printInfo.printMaterial), "%s", "PLA");
    appendf("ret=%a", ours ? GetFlowDetectEffectiveValue(current) : ((double (*)(double))0x90844)(current));
}

static const double moveDistances[] = {0.0, 5e-7, -5e-7, 1e-6, -12.5, 1e300, __builtin_nan(""), -0.0};

static void safeMoveCase(bool ours, const struct Case *c)
{
    double dis = moveDistances[c->a];

    if (c->b != 0)
        injectAt = (unsigned long)c->b;
    else
        post(5002, REPLY);
    appendf("ret=%d", ours ? SendSafeMoveZaxes(dis, 6.0) : ((int (*)(double, double))0x90c80)(dis, 6.0));
}

static const double positions[] = {0.0, 123.456, -1e300, __builtin_nan("")};

static void setPositionCase(bool ours, const struct Case *c)
{
    double z = positions[c->a];

    if (c->b != 0)
        injectAt = (unsigned long)c->b;
    else
        post(5002, REPLY);
    appendf("ret=%d", ours ? SdPrintSetPositionZ(z) : ((int (*)(double))0x90e68)(z));
}

typedef struct ForeignScenario {
    const char *name;
    int homedX, homedY, homedZ, fault, z117c, cancelAt, opt, dataCollect;
    int detect[8];
    int faultAtDetect, runDisAtDetect;
    unsigned long runDisAt;
    unsigned long long clockStep;
    const char *replies[8];
} ForeignScenario;

static const ForeignScenario foreign[] = {
    {"blind_clear", 1, 1, 1, 0, 200000, 0, 100, 0, {0}, 0, 3, 0, 1, {REPLY, REPLY, REPLY, REPLY}},
    {"blind_foreign", 1, 1, 1, 0, 200000, 0, 100, 0, {-1, -1, -1}, 0, 0, 2, 1, {REPLY, REPLY, REPLY, REPLY}},
    {"blind_plate", 1, 1, 1, 0, 200000, 0, 100, 1, {-2, -2, -2}, 0, 0, 1, 1, {REPLY, REPLY, REPLY, REPLY}},
    {"blind_both", 1, 1, 1, 0, 200000, 0, 100, 0, {-3, -3}, 0, 0, 3, 1, {REPLY, REPLY, REPLY, REPLY}},
    {"blind_alternating", 1, 1, 1, 0, 200000, 0, 100, 0, {-1, -2, -1, -2, -1, -2, 0, -3}, 0, 6, 0, 1,
     {REPLY, REPLY, REPLY, REPLY}},
    {"blind_foreign_then_plate", 1, 1, 1, 0, 200000, 0, 100, 0, {-1, -3, -2}, 0, 0, 2, 1, {REPLY, REPLY, REPLY, REPLY}},
    {"blind_timeout", 1, 1, 1, 0, 200000, 0, 100, 0, {0}, 0, 0, 0, 40000, {REPLY, REPLY, REPLY, REPLY}},
    {"blind_fault_change", 1, 1, 1, 5, 200000, 0, 100, 0, {0}, 2, 0, 0, 1, {REPLY, REPLY, REPLY, REPLY}},
    {"blind_cancel_in_loop", 1, 1, 1, 0, 200000, 4, 100, 1, {0}, 0, 0, 0, 1, {REPLY, REPLY, REPLY, REPLY}},
    {"not_blind_high_opt", 1, 1, 1, 0, 200000, 0, 300, 1, {-1}, 0, 0, 0, 1, {REPLY, REPLY}},
    {"not_blind_short_move", 1, 1, 1, 0, 100500, 0, 100, 0, {-2}, 0, 0, 0, 1, {REPLY, REPLY}},
    {"blind_exactly_one", 1, 1, 1, 0, 101000, 0, 100, 0, {-3}, 0, 0, 0, 1, {REPLY, REPLY}},
    {"home_x", 0, 1, 1, 0, 200000, 0, 100, 0, {0}, 0, 2, 0, 1, {REPLY, REPLY, REPLY, REPLY}},
    {"home_y_error", 1, 0, 1, 0, 200000, 0, 100, 0, {0}, 0, 2, 0, 1, {ERROR_REPLY, REPLY, REPLY, REPLY}},
    {"home_cancel", 0, 0, 1, 0, 200000, 1, 100, 0, {0}, 0, 0, 0, 1, {REPLY, REPLY}},
    {"zdown_fault", 1, 1, 0, 0x92f, 200000, 0, 100, 0, {0}, 0, 0, 0, 1, {REPLY, REPLY}},
    {"zdown_cancel", 1, 1, 0, 0, 200000, 1, 100, 0, {0}, 0, 0, 0, 1, {REPLY, REPLY}},
    {"zdown_set_position_cancel", 1, 1, 0, 0, 200000, 2, 100, 0, {0}, 0, 0, 0, 1, {REPLY, REPLY, REPLY}},
    {"zdown_blind", 1, 1, 0, 0, 200000, 0, 100, 0, {0, -1}, 0, 2, 0, 1, {REPLY, REPLY, REPLY, REPLY, REPLY, REPLY}},
    {"box_error", 1, 1, 1, 0, 200000, 0, 100, 0, {0}, 0, 2, 0, 1, {ERROR_REPLY, REPLY, REPLY}},
    {"box_cancel", 1, 1, 1, 0, 200000, 1, 100, 0, {0}, 0, 0, 0, 1, {REPLY, REPLY}},
};

static void foreignCase(bool ours, const struct Case *c)
{
    const ForeignScenario *s = &foreign[c->a];
    double z = -1.0;
    float size = -1.0f;
    int ret;

    stockStatus->homed.x = s->homedX;
    stockStatus->homed.y = s->homedY;
    stockStatus->homed.z = s->homedZ;
    stockStatus->fault.code = s->fault;
    stockStatus->position.z = s->z117c;
    stockUpdataPara->stepperXMax = 35050;
    stockUpdataPara->stepperYMax = 32099;
    stockUpdataPara->stepperZMax = 30000;
    script.cancelAt = s->cancelAt;
    script.ai.opt = s->opt;
    script.ai.datacollect = s->dataCollect;
    memcpy(script.detect, s->detect, sizeof(script.detect));
    script.faultAtDetect = s->faultAtDetect;
    script.faultTo = 7;
    script.runDisAtDetect = s->runDisAtDetect;
    script.runDisAt = s->runDisAt;
    script.runDis = 5.5;
    script.clockStep = s->clockStep;
    postAll(s->replies, sizeof(s->replies) / sizeof(s->replies[0]));
    ret = ours ? AiDetectForeignBodyRun(7, &z, &size) : ((int (*)(int, double *, float *))0x91d20)(7, &z, &size);
    appendf("ret=%d z=%a size=%a", ret, z, (double)size);
}

typedef struct PlateScenario {
    const char *name;
    double z;
    int pmOpt, cancelAt, plate, dataCollect;
    unsigned long runDisAt;
    unsigned long long clockStep;
} PlateScenario;

static const PlateScenario plates[] = {
    {"exist", 200.0, 100, 0, 0, 0, 3, 1},
    {"missing", 200.0, 100, 0, -2, 0, 3, 1},
    {"missing_collect", 200.0, 100, 0, -2, 1, 1, 1},
    {"other_result", 200.0, 100, 0, -1, 1, 2, 1},
    {"timeout", 200.0, 100, 0, -2, 1, 0, 40000},
    {"cancel", 200.0, 100, 2, -2, 0, 0, 1},
    {"below_optimal", 50.0, 100, 0, -2, 0, 2, 1},
    {"at_optimal", 100.0, 100, 0, -2, 0, 2, 1},
    {"nan_z", __builtin_nan(""), 100, 0, -2, 0, 2, 1},
};

static void plateCase(bool ours, const struct Case *c)
{
    const PlateScenario *s = &plates[c->a];

    stockUpdataPara->stepperXMax = 35050;
    stockUpdataPara->stepperYMax = 32099;
    stockUpdataPara->stepperZMax = 30000;
    script.ai.pmOpt = s->pmOpt;
    script.ai.datacollect = s->dataCollect;
    script.cancelAt = s->cancelAt;
    script.plate = s->plate;
    script.runDisAt = s->runDisAt;
    script.runDis = -3.25;
    script.clockStep = s->clockStep;
    post(5002, REPLY);
    post(5002, REPLY);
    post(5002, REPLY);
    appendf("ret=%d", ours ? AiDetectPlateMissingRun(9, s->z) : ((int (*)(int, double))0x92b68)(9, s->z));
}

typedef struct StrainScenario {
    const char *name;
    const char *reply;
    unsigned long injectAt, phase4At;
    int cancelAt;
} StrainScenario;

#define STRAIN(det, board) \
    "{\"id\":1,\"result\":{\"platform_det_status\":" det ",\"platform_board_status\":" board "}}"

static const StrainScenario strains[] = {
    {"ok", STRAIN("true", "true"), 0, 0, 0},
    {"plate_missing_resume", STRAIN("true", "false"), 0, 3, 0},
    {"plate_missing_cancel", STRAIN("true", "false"), 0, 0, 2},
    {"plate_missing_resume_now", STRAIN("true", "false"), 0, 0, 0},
    {"abnormal_resume", STRAIN("false", "true"), 0, 2, 0},
    {"abnormal_cancel", STRAIN("false", "false"), 0, 0, 1},
    {"error_reply", ERROR_REPLY, 0, 0, 0},
    {"no_result", "{\"id\":1}", 0, 0, 0},
    {"result_not_object", "{\"id\":1,\"result\":3}", 0, 0, 0},
    {"board_missing", "{\"id\":1,\"result\":{\"platform_det_status\":true}}", 0, 0, 0},
    {"det_not_bool", STRAIN("1", "true"), 0, 0, 0},
    {"no_reply_cancel", NULL, 0, 0, 3},
    {"late_reply", NULL, 2, 0, 0},
    {"not_json", "not json", 0, 0, 0},
};

static void strainCase(bool ours, const struct Case *c)
{
    const StrainScenario *s = &strains[c->a];

    script.phase = c->a == 3 ? 4 : 0;
    script.phase4At = s->phase4At;
    script.cancelAt = s->cancelAt;
    if (s->reply != NULL)
        post(5002, s->reply);
    else if (s->injectAt != 0)
        injectAt = s->injectAt;
    appendf("ret=%d", ours ? StrainGaugeDetectPlateMissingRun() : ((int (*)(void))0x93040)());
}

static void chuteCase(bool ours, const struct Case *c)
{
    stockUpdataPara->stepperXMax = c->c;
    stockUpdataPara->stepperYMax = 32099;
    stockUpdataPara->stepperZMax = 30000;
    script.sysCmd[0] = c->a;
    script.sysCmd[1] = c->b;
    script.chute = c->d;
    post(5002, REPLY);
    appendf("ret=%d", ours ? AiDetectWasteChuteBlockRun(4) : ((int (*)(int))0x934bc)(4));
}

static void zChangeCase(bool ours, const struct Case *c)
{
    stockStatus->position.z = c->b;
    script.zAt = 1;
    script.zAfter = c->c;
    appendf("ret=%a", ours ? SdPrintZPositionChange(c->a) : ((double (*)(int))0x937d4)(c->a));
}

static const char *const beltReplies[] = {
    "{\"id\":1,\"result\":{\"target_error\":0}}", "{\"id\":1,\"result\":{\"target_error\":2}}",
    "{\"id\":1,\"result\":{}}", ERROR_REPLY, "{\"id\":1,\"result\":{\"target_error\":\"0\"}}", "nonsense", NULL,
};

static void beltTestCase(bool ours, const struct Case *c)
{
    if (beltReplies[c->a] != NULL)
        post(5002, beltReplies[c->a]);
    else
        injectAt = 2;
    appendf("ret=%d", ours ? SdPrintBeltMdlTest("mdlx") : ((int (*)(char *))0x938c8)("mdlx"));
}

static void beltCheckCase(bool ours, const struct Case *c)
{
    int i;

    stockStatus->homed.x = c->a;
    stockStatus->homed.y = c->b;
    for (i = 0; i < (c->a && c->b ? 3 : 4); i++)
        post(5002, REPLY);
    post(5002, beltReplies[c->c]);
    post(5002, beltReplies[c->d]);
    for (i = 0; i < 3; i++)
        post(5002, REPLY);
    appendf("ret=%d", ours ? SdPrintBeltMdlCheck() : ((int (*)(void))0x93a64)());
}

typedef struct BedScenario {
    const char *name;
    int bedX, bedY;
    double modelX, modelY, need;
} BedScenario;

static const BedScenario beds[] = {
    {"above", 350, 350, 200.0, 200.0, 0.3},
    {"below", 350, 350, 100.0, 100.0, 0.3},
    {"equal", 100, 100, 50.0, 50.0, 0.25},
    {"zero_bed", 0, 0, 10.0, 10.0, 0.3},
    {"zero_both", 0, 0, 0.0, 0.0, 0.3},
    {"nan_need", 350, 350, 200.0, 200.0, __builtin_nan("")},
};

static void setBed(const BedScenario *s)
{
    stockUpdataPara->bedSizeX = s->bedX;
    stockUpdataPara->bedSizeY = s->bedY;
    stockUpdataPara->prtouchV3.need_steady_regional = s->need;
    printInfo.modelSizeX = s->modelX;
    printInfo.modelSizeY = s->modelY;
}

static void needWaitCase(bool ours, const struct Case *c)
{
    setBed(&beds[c->a]);
    appendf("ret=%d", ours ? SdPrintNeedWaitBedSteady() : ((bool (*)(void))0x93b74)());
}

typedef struct MeshScenario {
    const char *name;
    int bedMesh, selfTest, flow, flowEm, wait, bed, fileWait, calibrate;
    bool forced;
} MeshScenario;

static const MeshScenario meshes[] = {
    {"no_mesh", 0, 0, 0, 0, 0, 1, 0, 0, true},
    {"mesh_2", 2, 1, 1, 1, 1, 0, 1, 1, false},
    {"self_test_no_flow", 1, 1, 0, 0, 0, 1, 0, 0, true},
    {"self_test_flow", 1, 1, 1, 0, 1, 0, 0, 0, true},
    {"self_test_em", 1, 2, 0, 1, 0, 1, 1, 0, false},
    {"wait_steady", 1, 0, 0, 0, 1, 0, 0, 1, false},
    {"wait_not_needed", 1, 0, 0, 0, 1, 1, 0, 0, false},
    {"file_wait", 1, 0, 1, 1, 0, 1, 1, 1, false},
    {"calibrated", 1, 0, 0, 0, 0, 1, 0, 1, true},
    {"not_forced", 1, 0, 0, 0, -1, 1, 0, 0, false},
    {"forced", 1, 0, 0, 0, 0, 1, 0, 0, true},
};

static void setMesh(const MeshScenario *s)
{
    script.bedMesh = s->bedMesh;
    printInfo.withSelfTest = s->selfTest;
    script.ai.flowdetect = s->flow;
    script.ai.flowEm = s->flowEm;
    script.waitBedSteady = s->wait;
    setBed(&beds[s->bed]);
    printInfo.isWaitBedSteady = s->fileWait != 0;
    printInfo.bedMeshCalibrateState = s->calibrate != 0;
    script.forcedLeveling = s->forced;
}

static void meshCase(bool ours, const struct Case *c)
{
    setMesh(&meshes[c->a]);
    appendf("ret=%d", ours ? SdPrintBedMeshMode() : ((int (*)(void))0x93d9c)());
}

typedef struct PrepareScenario {
    const char *name;
    int fluidd, powerLoss, check, f1458, f14, sw, elevated, f12c, low, high;
    const char *version;
    int mesh, laser, firstFloor;
} PrepareScenario;

static const PrepareScenario prepares[] = {
    {"fluidd", 1, 1, 0, 1, 1, 1, 1, 6000, 50, 60, "prtouch_v2", 0, 1, 1},
    {"power_loss_resume", 0, 1, 0, 1, 1, 1, 0, 6000, 50, 60, "prtouch_v2", 0, 1, 1},
    {"power_loss_cfs_missing", 0, 1, -1, 0, 1, 1, 0, 6000, 50, 60, "prtouch_v3", 0, 1, 1},
    {"power_loss_fresh", 0, 1, 0, 0, 1, 1, 0, 6000, 50, 60, "prtouch_v2", 2, 1, 1},
    {"all_steps", 0, 0, 0, 0, 1, 1, 0, 6000, 50, 60, "prtouch_v2", 5, 1, 1},
    {"elevated_below_low", 0, 0, 0, 0, 0, 1, 1, 4999, 50, 60, "prtouch_v3", 3, 0, 1},
    {"elevated_below_high", 0, 0, 0, 0, 1, 0, 1, 5899, 50, 60, "prtouch_v3", 4, 1, 0},
    {"elevated_at_high", 0, 0, 0, 0, 1, 1, 1, 6150, 50, 60, "prtouch_v1", 2, 1, 1},
    {"elevated_above_high", 0, 0, 0, 0, 1, 1, 1, 6299, 50, 60, "prtouch", 2, 1, 1},
    {"elevated_negative", 0, 0, 0, 0, 1, 1, 1, -150, -1, 1, "", 1, 1, 1},
    {"self_test_not_elevated", 0, 0, 0, 0, 0, 0, 0, 6000, 50, 60, "prtouch_v3", 3, 0, 0},
    {"mesh_zero", 0, 0, 0, 0, 1, 1, 0, 6000, 50, 60, "prtouch_v22", 8, 1, 1},
};

static void prepareCase(bool ours, const struct Case *c)
{
    const PrepareScenario *s = &prepares[c->a];

    setMesh(&meshes[s->mesh]);
    printInfo.fluiddStart = s->fluidd;
    printInfo.powerLossStart = s->powerLoss;
    script.powerLoss = s->check;
    stockStatus->materialDetect = s->f1458;
    stockStatus->cameraIsExist[0] = s->f14;
    script.ai.sw = s->sw;
    stockUpdataPara->prtouchV3.elevated_chamber_temp = s->elevated != 0;
    stockStatus->chamberTemp[0] = s->f12c;
    printInfo.printerParam.bedSteadyTemp[0] = s->low;
    printInfo.printerParam.bedSteadyTemp[1] = s->high;
    snprintf(stockUpdataPara->prtouchVersion, sizeof(stockUpdataPara->prtouchVersion), "%s", s->version);
    stockStatus->laserIsExist = s->laser;
    script.ai.firstfloor = s->firstFloor;
    appendf("ret=%d", ours ? SdPrintBuildPrepareSteps() : ((int (*)(void))0x93fcc)());
}

static void enterCase(bool ours, const struct Case *c)
{
    printInfo.withSelfTest = c->a;
    printInfo.powerLossStart = c->b;
    printInfo.fluiddStart = c->c;
    script.createFails = c->d;
    post(5002, REPLY);
    post(5002, REPLY);
    if (ours)
        AppModeSdPrintEnter();
    else
        ((void (*)(void))0x99728)();
}

static void runCase(bool ours, const struct Case *c)
{
    script.devState = c->a;
    stockStatus->currentLayer = (unsigned int)c->b;
    if (ours)
        AppModeSdPrintRun();
    else
        ((void (*)(void))0x9985c)();
}

static void stopReadyCase(bool ours, const struct Case *c)
{
    int i;

    stockStatus->klipperPrint = c->a;
    script.devMode = c->b;
    script.loadingRounds = c->c;
    stockStatus->prepareStage = c->d ? 7 : 100;
    script.stageAt = c->d ? 3 : 0;
    injectAt = c->e == 1 ? 400 : 0;
    for (i = 0; i < c->e; i++)
        post(5002, REPLY);
    appendf("ret=%s", (ours ? StopReadyThread(NULL) : ((void *(*)(void *))0x998cc)(NULL)) == NULL ? "NULL" : "set");
}

static void stopCase(bool ours, const struct Case *c)
{
    *side->stopBusy = (char)c->a;
    script.createFails = c->b;
    if (ours)
        AppModeSdPrintStop();
    else
        ((void (*)(void))0x99b1c)();
}

static void exitCase(bool ours, const struct Case *c)
{
    int i;

    script.phase = c->a & 3;
    stockStatus->klipperStatus = c->a & 4 ? 1 : 3;
    *stockLinkUp = (c->a & 8) == 0;
    script.motorError = c->b;
    stockStatus->printProgress = c->c ? 10000 : 5000;
    stockUpdataPara->axisOffset.z = c->c ? 250 : 0;
    *side->stopBusy = (char)(c->d != 0);
    script.busyClearAt = (unsigned long)c->d;
    *side->printReady = (pthread_t)0x777;
    memset(stockUpdataPara->colorToMaterial, 0xaa, sizeof(stockUpdataPara->colorToMaterial));
    for (i = 0; i < 8; i++)
        post(5002, REPLY);
    if (ours)
        AppModeSdPrintExit();
    else
        ((void (*)(void))0x99bd0)();
    for (i = 0; i < (int)sizeof(stockUpdataPara->colorToMaterial); i++)
        if (stockUpdataPara->colorToMaterial[i] != 0)
            break;
    appendf("exitClear zero up to %d", i);
}

/* 0x93b74 hands ints to "%.2f", so it logs a stack word that nobody wrote: both sides find a zero there. */
static void clearStack(void)
{
    char stale[0x40000];

    memset(stale, 0, sizeof(stale));
}

static void side_run(bool ours, const struct Case *c, char *out, size_t size)
{
    int left5002, left5003;

    side = ours ? &oursSide : &stockSide;
    takeAll(0);
    sleeps = sleptUs = clockNow = injectAt = 0;
    clockMs = 0;
    loadingCalls = cancelCalls = detectCalls = sysCmdCalls = 0;
    memset(&script, 0, sizeof(script));
    printInfo.runDis = 0;
    *side->printReady = 0;
    *side->stopReady = 0;
    *side->stopBusy = 0;
    result[0] = '\0';
    logText[0] = '\0';
    clearStack();
    c->fn(ours, c);
    appendRequests();
    appendf(" log=[");
    appendEscaped(logText, strlen(logText));
    left5002 = takeAll(5002);
    left5003 = takeAll(5003);
    appendf("] left=%d/%d/%d sleeps=%lu us=%lu clock=%lu runDis=%a handles=%#lx/%#lx busy=%d", left5002, left5003,
            takeAll(0), sleeps, sleptUs, clockNow, printInfo.runDis, (unsigned long)*side->printReady,
            (unsigned long)*side->stopReady, *side->stopBusy);
    snprintf(out, size, "%s", result);
}

static int compare(const struct Case *c)
{
    static char stockOut[sizeof(result)], oursOut[sizeof(result)];
    bool same;

    side_run(false, c, stockOut, sizeof(stockOut));
    side_run(true, c, oursOut, sizeof(oursOut));
    same = strcmp(stockOut, oursOut) == 0;
    printf("%s %s | stock %s | ours %s\n", same ? "OK" : "MISMATCH", c->name, stockOut, oursOut);
    return same ? 0 : 1;
}

static int run(const char *name, CaseFn fn, int a, int b, int c, int d, int e, char *text)
{
    struct Case k;

    memset(&k, 0, sizeof(k));
    snprintf(k.name, sizeof(k.name), "%s", name);
    k.fn = fn;
    k.a = a;
    k.b = b;
    k.c = c;
    k.d = d;
    k.e = e;
    k.text = text;
    return compare(&k);
}

static const struct Case fixed[] = {
    {"recv_empty", recvCase, 0, 5002, 0, 0, 0, NULL},
    {"recv_reply", recvCase, 1, 5002, 0, 0, 0, NULL},
    {"recv_other_mtype", recvCase, 1, 5003, 0, 0, 0, NULL},
    {"recv_two", recvCase, 2, 5002, 0, 0, 0, NULL},
    {"wait_ready", waitCase, 1, 0, 0, 0, 0, NULL},
    {"wait_late", waitCase, 0, 3, 0, 0, 0, NULL},
    {"timeout_reply", timeoutCase, 1, 0, 5, 0, 0, NULL},
    {"timeout_none", timeoutCase, 0, 0, 5, 0, 0, NULL},
    {"timeout_late", timeoutCase, 0, 2, 5, 0, 0, NULL},
    {"timeout_zero", timeoutCase, 0, 0, 0, 0, 0, NULL},
    {"timeout_negative", timeoutCase, 0, 0, -1, 0, 0, NULL},
    {"flush", flushCase, 3, 1, 0, 0, 0, NULL},
    {"flush_empty", flushCase, 0, 0, 0, 0, 0, NULL},
    {"script", sendCase, 0, 0, 0, 0, 0, "G28 Z"},
    {"script_escapes", sendCase, 0, 0, 0, 0, 0, "SET \"a\" \\ / x\n y"},
    {"script_empty", sendCase, 0, 0, 0, 0, 0, ""},
    {"fast_script", sendCase, 1, 0, 0, 0, 0, "M112"},
    {"method", sendCase, 2, 0, 0, 0, 0, "fast/stop"},
    {"method_slash", sendCase, 2, 0, 0, 0, 0, "pause_resume/cancel"},
    {"power_loss_resume", powerLossCase, 0, 1, 0, 0, 0, NULL},
    {"power_loss_fresh", powerLossCase, 0, 0, 0, 0, 0, NULL},
    {"power_loss_cfs_missing", powerLossCase, -1, 1, 0, 0, 0, NULL},
    {"power_loss_other", powerLossCase, 3, 1, 0, 0, 0, NULL},
    {"power_loss_minus2", powerLossCase, -2, 0, 0, 0, 0, NULL},
    {"tcmd_result", tcmdCase, 0, 0, 0, 0, 0, REPLY},
    {"tcmd_no_result", tcmdCase, 1, 0, 0, 0, 0, ERROR_REPLY},
    {"tcmd_late", tcmdCase, 2, 3, 0, 0, 0, NULL},
    {"tcmd_empty", tcmdCase, 3, 0, 0, 0, 0, REPLY},
    {"tcmd_eight", tcmdCase, 4, 0, 0, 0, 0, REPLY},
    {"tcmd_three", tcmdCase, 5, 0, 0, 0, 0, REPLY},
    {"set_position_zero", setPositionCase, 0, 0, 0, 0, 0, NULL},
    {"set_position_late", setPositionCase, 1, 2, 0, 0, 0, NULL},
    {"set_position_huge", setPositionCase, 2, 0, 0, 0, 0, NULL},
    {"set_position_nan", setPositionCase, 3, 0, 0, 0, 0, NULL},
    {"chute_ok", chuteCase, 1, 1, 35050, 3, 0, NULL},
    {"chute_on_fail", chuteCase, 0, 1, 34999, -1, 0, NULL},
    {"chute_off_fail", chuteCase, 1, 0, -35150, 0, 0, NULL},
    {"chute_both_fail", chuteCase, 0, 0, 99, 2, 0, NULL},
    {"z_change_up", zChangeCase, 5, 1000, 1500, 0, 0, NULL},
    {"z_change_down", zChangeCase, 0, 1000, 500, 0, 0, NULL},
    {"z_change_none", zChangeCase, 7, -2000, -2000, 0, 0, NULL},
    {"z_change_odd", zChangeCase, 1, 1, 2, 0, 0, NULL},
    {"belt_check_homed", beltCheckCase, 1, 1, 0, 0, 0, NULL},
    {"belt_check_home_x_fail_x", beltCheckCase, 0, 1, 1, 0, 0, NULL},
    {"belt_check_home_y_fail_y", beltCheckCase, 1, 0, 0, 2, 0, NULL},
    {"belt_check_error_x", beltCheckCase, 1, 1, 3, 0, 0, NULL},
};

static const int resetLink[] = {0, 1};
static const int resetStatus[] = {3, 2};
static const int resetZ[] = {0, 1234, -50, 1, -1000000};

#define COUNT(array) ((int)(sizeof(array) / sizeof((array)[0])))

__attribute__((constructor)) static void replay(void)
{
    char name[96];
    const char *dir = getenv("K2_SDPRINT_DIR");
    int id = msgget(IPC_PRIVATE, 0600);
    int cases = 0, bad = 0, i, j, k;

    if (id < 0 || dir == NULL || snprintf(scratchDir, sizeof(scratchDir), "%s", dir) >= (int)sizeof(scratchDir)) {
        printf("ERROR msgget or K2_SDPRINT_DIR\n");
        fflush(stdout);
        _exit(2);
    }
    *stockSyncQueue = id;
    printf("QUEUE %d\n", id);
    fflush(stdout);
    stockCmdList->next = stockCmdList;
    stockCmdList->prev = stockCmdList;
    patchAll();
    snprintf(printInfo.filePath, sizeof(printInfo.filePath), "%s",
             "/mnt/UDISK/printer_data/gcodes/k2_test.gcode");
    for (i = 0; i < COUNT(fixed); i++, cases++)
        bad += compare(&fixed[i]);
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 2; j++) {
            for (k = 0; k < 5; k++, cases++) {
                snprintf(name, sizeof(name), "reset_link%d_status%d_z%d", resetLink[i], resetStatus[j], resetZ[k]);
                bad += run(name, resetCase, resetLink[i], resetStatus[j], resetZ[k], 0, 0, NULL);
            }
        }
    }
    for (i = 0; i < COUNT(flowFiles); i++) {
        for (j = 0; j < COUNT(flowCurrents); j++, cases++) {
            snprintf(name, sizeof(name), "flow_file%d_current%d", i, j);
            bad += run(name, flowCase, i, j, 0, 0, 0, NULL);
        }
    }
    for (i = 0; i < COUNT(moveDistances); i++) {
        for (j = 0; j < 2; j++, cases++) {
            snprintf(name, sizeof(name), "safe_move_%d%s", i, j ? "_late" : "");
            bad += run(name, safeMoveCase, i, j ? 3 : 0, 0, 0, 0, NULL);
        }
    }
    for (i = 0; i < COUNT(foreign); i++, cases++) {
        snprintf(name, sizeof(name), "foreign_%s", foreign[i].name);
        bad += run(name, foreignCase, i, 0, 0, 0, 0, NULL);
    }
    for (i = 0; i < COUNT(plates); i++, cases++) {
        snprintf(name, sizeof(name), "plate_%s", plates[i].name);
        bad += run(name, plateCase, i, 0, 0, 0, 0, NULL);
    }
    for (i = 0; i < COUNT(strains); i++, cases++) {
        snprintf(name, sizeof(name), "strain_%s", strains[i].name);
        bad += run(name, strainCase, i, 0, 0, 0, 0, NULL);
    }
    for (i = 0; i < COUNT(beltReplies); i++, cases++) {
        snprintf(name, sizeof(name), "belt_test_%d", i);
        bad += run(name, beltTestCase, i, 0, 0, 0, 0, NULL);
    }
    for (i = 0; i < COUNT(beds); i++, cases++) {
        snprintf(name, sizeof(name), "need_wait_%s", beds[i].name);
        bad += run(name, needWaitCase, i, 0, 0, 0, 0, NULL);
    }
    for (i = 0; i < COUNT(meshes); i++, cases++) {
        snprintf(name, sizeof(name), "mesh_%s", meshes[i].name);
        bad += run(name, meshCase, i, 0, 0, 0, 0, NULL);
    }
    for (i = 0; i < COUNT(prepares); i++, cases++) {
        snprintf(name, sizeof(name), "prepare_%s", prepares[i].name);
        bad += run(name, prepareCase, i, 0, 0, 0, 0, NULL);
    }
    for (i = 0; i < 6; i++, cases++) {
        snprintf(name, sizeof(name), "enter_%d", i);
        bad += run(name, enterCase, i & 1, (i >> 1) & 1, i == 4, i == 5, 0, NULL);
    }
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 4; j++, cases++) {
            snprintf(name, sizeof(name), "run_state%d_layer%d", i, (int[]){0, 1, 2, -1}[j]);
            bad += run(name, runCase, i == 0 ? 1 : 3, (int[]){0, 1, 2, -1}[j], 0, 0, 0, NULL);
        }
    }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++, cases++) {
            snprintf(name, sizeof(name), "stop_ready_print%d_v%d", i, j);
            bad += run(name, stopReadyCase, i, j & 1, (j & 2) ? 2 : 0, j == 3, j == 2 ? 1 : 3, NULL);
        }
    }
    for (i = 0; i < 4; i++, cases++) {
        snprintf(name, sizeof(name), "stop_busy%d_fail%d", i & 1, i >> 1);
        bad += run(name, stopCase, i & 1, i >> 1, 0, 0, 0, NULL);
    }
    for (i = 0; i < 32; i++, cases++) {
        int flags = (i & 1 ? 2 : 0) | (i & 2 ? 4 : 0) | (i & 4 ? 8 : 0);

        snprintf(name, sizeof(name), "exit_%d", i);
        bad += run(name, exitCase, flags, (i >> 3) & 1, (i >> 4) & 1, i == 31 ? 2 : 0, 0, NULL);
    }
    printf("TOTAL %d MISMATCH %d\n", cases, bad);
    finish(bad != 0);
}
