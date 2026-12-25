/* ShareState.c replay: preloaded into stock master-server under qemu-arm, this constructor seeds stock's state
 * (0x23ff60..0x246c44) and ours with the same sentinel bytes, runs each of stock's functions by address and ours on
 * the same arguments, compares the state, the returns and one trace of the calls out (logcImpl, the shm wrapper,
 * 0x31120, 0x9afa0 and the manager sends all reach the same recorders), prints each mismatch, exits before main. */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "ShareState.c"

#define STOCK_SHM ((unsigned char *)0x23ff60)
#define STOCK_UPDATA ((unsigned char *)0x23ff78)
#define STOCK_UPDATA_LOCK ((pthread_rwlock_t *)0x245380)
#define STOCK_DEVICE ((unsigned char *)0x2453a0)
#define STOCK_DEVICE_LOCK ((pthread_rwlock_t *)0x246c18)
#define STOCK_FLAG ((unsigned char *)0x246c38)
#define STOCK_LIST ((struct ring_link *)0x246c3c)
#define STOCK_LIST_LOCK ((pthread_rwlock_t *)0x246c44)
#define STOCK_DISPLAY_SLOT ((ManagerHandle **)0x464744)
#define STOCK_APP_SLOT ((ManagerHandle **)0x464730)
#define STOCK_WEB_SLOT ((ManagerHandle **)0x464734)
#define SMARTLED_ENABLED ((volatile unsigned char *)0x455230)

ManagerHandle *mainDisplayHandle;
ManagerHandle *mainAppHandle;
ManagerHandle *mainWebHandle;

static char trace[8192];
static size_t traceLen;

static void append(const char *format, va_list ap)
{
    int n = vsnprintf(trace + traceLen, sizeof(trace) - traceLen, format, ap);
    if (n > 0 && (size_t)n < sizeof(trace) - traceLen)
        traceLen += (size_t)n;
}

__attribute__((format(printf, 1, 2))) static void record(const char *format, ...)
{
    va_list ap;
    va_start(ap, format);
    append(format, ap);
    va_end(ap);
}

void logcImpl(int level, const char *location, const char *format, ...)
{
    va_list ap;
    record("log %d %s ", level, location);
    va_start(ap, format);
    append(format, ap);
    va_end(ap);
    record("\n");
}

static uint32_t fnv(const void *bytes, size_t n)
{
    const unsigned char *b = bytes;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++)
        h = (h ^ b[i]) * 16777619u;
    return h;
}

/* What the recorders below hand back; seeded per run, the same for both sides. */
static SystemCmdShm openResult;
static int shmResult;
static SystemConfig configResult;
static UpdataPara updataArg;

SystemCmdShm SystemCmdShmOpen(const char *semName, const char *shmName, size_t size, char create)
{
    record("open %s %s %#zx %d\n", semName, shmName, size, create);
    return openResult;
}

int SystemCmdShmWrite(SystemCmdShm *shm, const void *src, int n)
{
    record("write shm %08x n %d data %08x\n", fnv(shm, sizeof(*shm)), n,
           n >= 0 && (size_t)n <= sizeof(ShareStatePicture) ? fnv(src, (size_t)n) : 0u);
    return shmResult;
}

int SystemCmdShmRelease(SystemCmdShm *shm)
{
    record("release shm %08x\n", fnv(shm, sizeof(*shm)));
    return shmResult;
}

SystemConfig SaveFileGetSystemConfig(void)
{
    record("config\n");
    return configResult;
}

void DataTrackingPrintLifecycleStage(int stage)
{
    record("prepare stage tracking %d\n", stage);
}

void FaultCodeFilterManagerUpdateStatus(ShareStatePicture *picture)
{
    record("filter %08x\n", fnv(picture, sizeof(ShareStatePicture)));
}

static int recordSend(const char *manager, const void *msg, size_t len)
{
    record("send %s len %zu frame %08x\n", manager, len, fnv(msg, sizeof(MsgFrame)));
    return 0;
}

static int sendDisplay(void *msg, size_t len) { return recordSend("display", msg, len); }
static int sendApp(void *msg, size_t len) { return recordSend("app", msg, len); }
static int sendWeb(void *msg, size_t len) { return recordSend("web", msg, len); }

static ManagerHandle displayRecorder = {.send = sendDisplay};
static ManagerHandle appRecorder = {.send = sendApp};
static ManagerHandle webRecorder = {.send = sendWeb};

/* Stock calls these by bl; each entry becomes `ldr pc, [pc, #-4]` and the recorder's address. */
static const struct {
    uintptr_t entry;
    uintptr_t recorder;
} patches[] = {
    {0x1a8484, (uintptr_t)SystemCmdShmOpen},
    {0x1a86c4, (uintptr_t)SystemCmdShmWrite},
    {0x1a87c8, (uintptr_t)SystemCmdShmRelease},
    {0x31120, (uintptr_t)SaveFileGetSystemConfig},
    {0x9afa0, (uintptr_t)FaultCodeFilterManagerUpdateStatus},
    {0xf0dc8, (uintptr_t)DataTrackingPrintLifecycleStage},
};

static void fatal(const char *what)
{
    printf("ERROR %s\n", what);
    fflush(stdout);
    _exit(2);
}

static void patchEntries(void)
{
    long page = sysconf(_SC_PAGESIZE);
    if (page <= 0)
        fatal("no page size");
    for (size_t i = 0; i < sizeof(patches) / sizeof(patches[0]); i++) {
        uint32_t jump[2] = {0xe51ff004, (uint32_t)patches[i].recorder};
        uintptr_t start = patches[i].entry & ~((uintptr_t)page - 1);
        size_t span = patches[i].entry + sizeof(jump) > start + (uintptr_t)page ? 2 * (size_t)page : (size_t)page;
        if (mprotect((void *)start, span, PROT_READ | PROT_WRITE | PROT_EXEC) != 0)
            fatal("a stock entry could not be made writable");
        memcpy((void *)patches[i].entry, jump, sizeof(jump));
        __builtin___clear_cache((char *)patches[i].entry, (char *)patches[i].entry + sizeof(jump));
        if (mprotect((void *)start, span, PROT_READ | PROT_EXEC) != 0)
            fatal("a stock entry could not be made read-only again");
    }
}

static void setHandles(int mask)
{
    *STOCK_DISPLAY_SLOT = mainDisplayHandle = mask & 1 ? &displayRecorder : NULL;
    *STOCK_APP_SLOT = mainAppHandle = mask & 2 ? &appRecorder : NULL;
    *STOCK_WEB_SLOT = mainWebHandle = mask & 4 ? &webRecorder : NULL;
}

/* Fills the stack the called function's frame will take, so the 4 bytes stock leaves unwritten in the picture
 * (ShareState.c) read the same on both sides. */
__attribute__((noinline)) static void paintStack(void)
{
    unsigned char area[0x10000];
    memset(area, 0xa5, sizeof(area));
    __asm__ volatile("" : : "r"(area) : "memory");
}

void SmartLedSetDeviceState(int state)
{
    ((void (*)(int))0xe1298)(state);
}

void SmartLedSetErrorState(char state)
{
    ((void (*)(char))0xe132c)(state);
}

enum Kind { SET_INT, SET_UINT, SET_INT_INT, SET_INT_UINT, SET_UCHAR, SET_DOUBLE, SET_STR, SET_AXES, SET_FAULT,
            GET_UPDATA, GET_DEVICE, GET_FAULT, GET_UCHAR,
            SHM_RELEASE, SHM_WRITE, GET_PICTURE, INIT, SET_UPDATA };

typedef struct {
    uintptr_t stock;
    void *ours;
    enum Kind kind;
    const char *name;
} Case;

#define C(entry, fn, kind) {entry, (void *)fn, kind, #fn}
static const Case cases[] = {
    C(0x3e798, ShareStateShmRelease, SHM_RELEASE),
    C(0x3e7b8, ShareStateShmWrite, SHM_WRITE),
    C(0x3e854, ShareStateGetPicture, GET_PICTURE),
    C(0x3e8f8, ShareStateInit, INIT),           /* and 0x3e704, 0x3e578 */
    C(0x3ead4, ShareStateSetUpdataPara, SET_UPDATA), /* and 0x3e980 */
    C(0x3eb34, ShareStateGetUpdataPara, GET_UPDATA),
    C(0x3ebd0, ShareStateGetNozzleDiameterReady, GET_UCHAR),
    C(0x3ebf8, ShareStateSetNozzleDiameterReady, SET_UCHAR),
    C(0x3ec2c, ShareStateGetDeviceState, GET_DEVICE),
    C(0x3ecc4, ShareStateSetKlipperReady, SET_INT),
    C(0x3ed08, ShareStateSetConfigReady, SET_INT),
    C(0x3ed4c, ShareStateSetUdiskMounted, SET_INT_INT),
    C(0x3ed9c, ShareStateSetEthernetPlugged, SET_INT),
    C(0x3ede0, ShareStateSetCameraIsExist, SET_INT_INT),
    C(0x3ee38, ShareStateSetLaserIsExist, SET_INT),
    C(0x3ee7c, ShareStateSetScannerPlugged, SET_INT),
    C(0x3eec0, ShareStateSetDeviceStatus, SET_INT),
    C(0x3ef38, ShareStateForceDeviceStatus, SET_INT),
    C(0x3ef7c, ShareStateSetDevMode, SET_INT),
    C(0x3efc0, ShareStateSetPrintState, SET_INT),
    C(0x3f004, ShareStateSetNozzleTemp, SET_INT_INT),
    C(0x3f05c, ShareStateSetNozzleTarget, SET_INT_INT),
    C(0x3f0ac, ShareStateSetNozzlePower, SET_INT_INT),
    C(0x3f104, ShareStateSetExtruderTemperatureWait, SET_INT),
    C(0x3f148, ShareStateSetBedTemp, SET_INT_INT),
    C(0x3f1a0, ShareStateSetBedTarget, SET_INT_INT),
    C(0x3f1f0, ShareStateSetBedPower, SET_INT_INT),
    C(0x3f248, ShareStateSetBedTemperatureWait, SET_INT),
    C(0x3f28c, ShareStateSetChamberHeaterTemp, SET_INT_INT),
    C(0x3f2e4, ShareStateSetChamberTarget, SET_INT_INT),
    C(0x3f33c, ShareStateSetChamberPower, SET_INT_INT),
    C(0x3f394, ShareStateSetChamberTemp, SET_INT_INT),
    C(0x3f3ec, ShareStateSetFanState, SET_INT_INT),
    C(0x3f43c, ShareStateSetFanSpeed, SET_INT_INT),
    C(0x3f48c, ShareStateSetFanPercentage, SET_INT_INT),
    C(0x3f4dc, ShareStateSetMotorReady, SET_INT),
    C(0x3f520, ShareStateSetUnused07c, SET_INT),
    C(0x3f564, ShareStateSetWifiState, SET_INT),
    C(0x3f5a8, ShareStateSetPauseStatus, SET_INT),
    C(0x3f5ec, ShareStateSetMaterialDetector, SET_INT_INT),
    C(0x3f63c, ShareStateSetMaterialDetect, SET_INT),
    C(0x3f688, ShareStateSetBestFlowPercentage, SET_DOUBLE),
    C(0x3f6d8, ShareStateSetPrintSpeed, SET_INT),
    C(0x3f71c, ShareStateSetPrintFlow, SET_INT),
    C(0x3f760, ShareStateSetRealTimeSpeed, SET_INT),
    C(0x3f7a4, ShareStateSetRealTimeFlow, SET_INT),
    C(0x3f7e8, ShareStateSetPrintTime, SET_UINT),
    C(0x3f82c, ShareStateSetRemainTime, SET_INT),
    C(0x3f870, ShareStateSetFilamentUsed, SET_UINT),
    C(0x3f8b4, ShareStateSetPrintProgress, SET_INT),
    C(0x3f8f8, ShareStateSetCurrentLayer, SET_INT),
    C(0x3f93c, ShareStateSetLayerCount, SET_INT),
    C(0x3f980, ShareStateSetUnused144, SET_INT),
    C(0x3f9c4, ShareStateSetFault, SET_FAULT),
    C(0x3fa3c, ShareStateSetFaultPopup, SET_FAULT),
    C(0x3fa9c, ShareStateGetFault, GET_FAULT),
    C(0x3fb18, ShareStateGetFaultPopup, GET_FAULT),
    C(0x3fb98, ShareStateSetRepoPlrStatus, SET_INT),
    C(0x3fbe4, ShareStateSetLivePosition, SET_AXES),
    C(0x3fc38, ShareStateSetPosition, SET_AXES),
    C(0x3fc8c, ShareStateSetHomed, SET_AXES),
    C(0x3fce0, ShareStateSetAutoLevelProgress, SET_INT),
    C(0x3fd24, ShareStateSetAutoPidProgress, SET_INT),
    C(0x3fd68, ShareStateSetKlipperStatus, SET_INT),
    C(0x3fdb4, ShareStateSetKlipperPrint, SET_INT),
    C(0x3fe00, ShareStateSetGcodePath, SET_STR),
    C(0x3fe5c, ShareStateSetUdiskPath, SET_STR),
    C(0x3feb8, ShareStateSetQmodeFlag, SET_INT),
    C(0x3ff04, ShareStateSetPrepareStage, SET_INT),
    C(0x3ff58, ShareStateSetLoadMaterial, SET_INT),
    C(0x3ffa4, ShareStateSetQuitMaterial, SET_INT),
    C(0x3fff0, ShareStateSetMqttState, SET_INT),
    C(0x4003c, ShareStateSetExportLogProgress, SET_INT),
    C(0x40088, ShareStateSetScanFileProgress, SET_INT_INT),
    C(0x400e4, ShareStateSetExportLogState, SET_INT),
    C(0x40130, ShareStateSetBeltCurTension, SET_INT_INT),
    C(0x40180, ShareStateSetCutState, SET_UCHAR),
    C(0x401d0, ShareStateSetCutPosX, SET_DOUBLE),
    C(0x40220, ShareStateSetPresState, SET_UCHAR),
    C(0x40270, ShareStateSetPresData, SET_STR),
    C(0x402cc, ShareStateSetZEndstopPin, SET_INT_UINT),
    C(0x40320, ShareStateSetBedSteadyRemainTime, SET_INT),
    C(0x4036c, ShareStateSetPeripheralReady, SET_INT),
};

static const int intArgs[] = {0, 1, 2, 3, -1, 0x7fffffff};
static const int indexArgs[] = {-1, 0, 1, 2}; /* every array has a field on both sides inside the block */
static const unsigned char ucharArgs[] = {0, 1, 0xff};
static const double doubleArgs[] = {0.0, 98.5, -1.0};
static char strArgs[4][0x420];
static const size_t strLens[4] = {0, 7, 0xff, 0x180};
static const int shmResults[] = {0, -1, (int)sizeof(ShareStatePicture)};
static const int openStatuses[] = {1, 0, -1, 2}; /* 1 is stock's "created" */

static uint32_t lcg;

static void seed(uint32_t s, int deviceStatus)
{
    unsigned char *ours[] = {(unsigned char *)&updataPara, (unsigned char *)&deviceState, (unsigned char *)&nozzleDiameterReady,
                             (unsigned char *)&shareStateShm, (unsigned char *)&prepareStepList,
                             (unsigned char *)&openResult, (unsigned char *)&shmResult,
                             (unsigned char *)&configResult, (unsigned char *)&updataArg};
    unsigned char *stock[] = {STOCK_UPDATA, STOCK_DEVICE, STOCK_FLAG, STOCK_SHM, (unsigned char *)STOCK_LIST,
                              (unsigned char *)&openResult, (unsigned char *)&shmResult,
                              (unsigned char *)&configResult, (unsigned char *)&updataArg};
    size_t sizes[] = {sizeof(updataPara), sizeof(deviceState), 1, sizeof(shareStateShm), sizeof(prepareStepList),
                      sizeof(openResult), sizeof(shmResult), sizeof(configResult), sizeof(updataArg)};

    lcg = s;
    for (size_t b = 0; b < sizeof(sizes) / sizeof(sizes[0]); b++) {
        for (size_t i = 0; i < sizes[b]; i++) {
            lcg = lcg * 1103515245u + 12345u;
            stock[b][i] = ours[b][i] = (unsigned char)(lcg >> 16);
        }
    }
    if (deviceStatus >= 0) {
        memcpy(STOCK_DEVICE + offsetof(DeviceState, deviceStatus), &deviceStatus, sizeof(int));
        deviceState.deviceStatus = deviceStatus;
    }
}

/* ShareStateInit must set every lock byte: both sides' locks start as this pattern, and are made valid again after
 * the run so a broken init cannot hang the cases after it. */
static void paintLocks(void)
{
    pthread_rwlock_t *locks[] = {STOCK_UPDATA_LOCK, STOCK_DEVICE_LOCK, STOCK_LIST_LOCK,
                                 &updataParaLock, &deviceStateLock, &prepareStepListLock};
    for (size_t i = 0; i < sizeof(locks) / sizeof(locks[0]); i++)
        memset(locks[i], 0x5a, sizeof(*locks[i]));
}

static void resetLocks(void)
{
    pthread_rwlock_t *locks[] = {STOCK_UPDATA_LOCK, STOCK_DEVICE_LOCK, STOCK_LIST_LOCK,
                                 &updataParaLock, &deviceStateLock, &prepareStepListLock};
    for (size_t i = 0; i < sizeof(locks) / sizeof(locks[0]); i++)
        if (pthread_rwlock_init(locks[i], NULL) != 0)
            fatal("a lock could not be reset");
}

typedef struct {
    unsigned char shm[sizeof(SystemCmdShm)];
    unsigned char updata[sizeof(UpdataPara)];
    unsigned char device[sizeof(DeviceState)];
    unsigned char flag;
    unsigned char locks[3][sizeof(pthread_rwlock_t)];
    uintptr_t list[2]; /* next, prev; 1 where it points at the head itself */
    unsigned char ret[sizeof(ShareStatePicture)];
    size_t retLen;
    char trace[sizeof(trace)];
} Outcome;

static Outcome stockOut, oursOut;

static void capture(Outcome *out, const unsigned char *shm, const unsigned char *updata, const unsigned char *device,
                    unsigned char flag, pthread_rwlock_t *const locks[3], const struct ring_link *list)
{
    memcpy(out->shm, shm, sizeof(out->shm));
    memcpy(out->updata, updata, sizeof(out->updata));
    memcpy(out->device, device, sizeof(out->device));
    out->flag = flag;
    for (size_t i = 0; i < 3; i++)
        memcpy(out->locks[i], locks[i], sizeof(out->locks[i]));
    out->list[0] = list->next == list ? 1 : (uintptr_t)list->next;
    out->list[1] = list->prev == list ? 1 : (uintptr_t)list->prev;
}

static void call(const Case *c, void *fn, int a0, int a1, double d, const char *s, const DeviceStateFault *f,
                 Outcome *out)
{
    traceLen = 0;
    trace[0] = '\0';
    out->retLen = 0;
    paintStack();
    switch (c->kind) {
    case SET_INT: ((void (*)(int))fn)(a0); break;
    case SET_UINT: ((void (*)(unsigned int))fn)((unsigned int)a0); break;
    case SET_INT_INT: ((void (*)(int, int))fn)(a0, a1); break;
    case SET_INT_UINT: ((void (*)(int, unsigned int))fn)(a0, (unsigned int)a1); break;
    case SET_UCHAR: ((void (*)(unsigned char))fn)((unsigned char)a0); break;
    case SET_DOUBLE: ((void (*)(double))fn)(d); break;
    case SET_STR: ((void (*)(char *))fn)((char *)s); break;
    case SET_AXES: ((void (*)(ShareStateAxes))fn)((ShareStateAxes){a0, a1, a0 + 7, a1 - 7}); break;
    case SET_FAULT: ((void (*)(DeviceStateFault))fn)(*f); break;
    case GET_UPDATA: {
        UpdataPara r = ((UpdataPara(*)(void))fn)();
        memcpy(out->ret, &r, sizeof(r));
        out->retLen = sizeof(r);
        break;
    }
    case GET_DEVICE: {
        DeviceState r = ((DeviceState(*)(void))fn)();
        memcpy(out->ret, &r, sizeof(r));
        out->retLen = sizeof(r);
        break;
    }
    case GET_FAULT: {
        DeviceStateFault r = ((DeviceStateFault(*)(void))fn)();
        memcpy(out->ret, &r, sizeof(r));
        out->retLen = sizeof(r);
        break;
    }
    case GET_UCHAR:
        out->ret[0] = ((unsigned char (*)(void))fn)();
        out->retLen = 1;
        break;
    case SHM_RELEASE: case SHM_WRITE: {
        shmResult = a0;
        int r = ((int (*)(void))fn)();
        memcpy(out->ret, &r, sizeof(r));
        out->retLen = sizeof(r);
        break;
    }
    case GET_PICTURE: {
        ShareStatePicture r = ((ShareStatePicture(*)(void))fn)();
        memcpy(out->ret, &r, sizeof(r));
        out->retLen = sizeof(r);
        break;
    }
    case INIT:
        openResult.status = a0;
        ((void (*)(void))fn)();
        break;
    case SET_UPDATA:
        setHandles(a0);
        ((void (*)(UpdataPara))fn)(updataArg);
        setHandles(0);
        break;
    }
    memcpy(out->trace, trace, traceLen + 1);
}

static int mismatches, runs;

static void runOne(const Case *c, uint32_t s, int status, int a0, int a1, double d, const char *str,
                   const DeviceStateFault *f)
{
    pthread_rwlock_t *const stockLocks[3] = {STOCK_UPDATA_LOCK, STOCK_DEVICE_LOCK, STOCK_LIST_LOCK};
    pthread_rwlock_t *const oursLocks[3] = {&updataParaLock, &deviceStateLock, &prepareStepListLock};

    seed(s, status);
    if (c->kind == INIT)
        paintLocks();
    call(c, (void *)c->stock, a0, a1, d, str, f, &stockOut);
    capture(&stockOut, STOCK_SHM, STOCK_UPDATA, STOCK_DEVICE, *STOCK_FLAG, stockLocks, STOCK_LIST);
    seed(s, status);
    if (c->kind == INIT)
        paintLocks();
    call(c, c->ours, a0, a1, d, str, f, &oursOut);
    capture(&oursOut, (unsigned char *)&shareStateShm, (unsigned char *)&updataPara, (unsigned char *)&deviceState,
            nozzleDiameterReady, oursLocks, &prepareStepList);
    if (c->kind == INIT)
        resetLocks();
    runs++;
    const char *what = memcmp(stockOut.shm, oursOut.shm, sizeof(stockOut.shm)) ? "shm handle"
                       : memcmp(stockOut.updata, oursOut.updata, sizeof(UpdataPara)) ? "UpdataPara"
                       : memcmp(stockOut.device, oursOut.device, sizeof(DeviceState)) ? "DeviceState"
                       : stockOut.flag != oursOut.flag ? "flag 0x246c38"
                       : memcmp(stockOut.locks, oursOut.locks, sizeof(stockOut.locks)) ? "locks"
                       : memcmp(stockOut.list, oursOut.list, sizeof(stockOut.list)) ? "list head"
                       : stockOut.retLen != oursOut.retLen || memcmp(stockOut.ret, oursOut.ret, stockOut.retLen)
                           ? "return"
                       : strcmp(stockOut.trace, oursOut.trace) ? "log trace" : NULL;
    if (what) {
        mismatches++;
        printf("MISMATCH %#lx %s seed %u args %d %d: %s\n", (unsigned long)c->stock, c->name, s, a0, a1, what);
    }
}

static void runCase(const Case *c, uint32_t s)
{
    DeviceStateFault f;
    switch (c->kind) {
    case SET_INT:
    case SET_UINT:
        for (size_t i = 0; i < sizeof(intArgs) / sizeof(intArgs[0]); i++)
            for (int status = 1; status <= 2; status++)
                runOne(c, s + (uint32_t)i, status, intArgs[i], 0, 0, NULL, NULL);
        break;
    case SET_INT_INT:
    case SET_INT_UINT:
        for (size_t i = 0; i < sizeof(indexArgs) / sizeof(indexArgs[0]); i++)
            runOne(c, s + (uint32_t)i, -1, 5 + (int)i, indexArgs[i], 0, NULL, NULL);
        break;
    case SET_UCHAR:
        for (size_t i = 0; i < sizeof(ucharArgs); i++)
            runOne(c, s + (uint32_t)i, -1, ucharArgs[i], 0, 0, NULL, NULL);
        break;
    case SET_DOUBLE:
        for (size_t i = 0; i < sizeof(doubleArgs) / sizeof(doubleArgs[0]); i++)
            runOne(c, s + (uint32_t)i, -1, 0, 0, doubleArgs[i], NULL, NULL);
        break;
    case SET_STR:
        for (size_t i = 0; i < 4; i++)
            runOne(c, s + (uint32_t)i, -1, (int)strLens[i], 0, 0, strArgs[i], NULL);
        break;
    case SET_AXES:
        runOne(c, s, -1, 1, 2, 0, NULL, NULL);
        runOne(c, s + 1, -1, 0, 0, 0, NULL, NULL);
        break;
    case SET_FAULT:
        for (int code = 0; code <= 7; code += 7) {
            memset(&f, 0x3c + code, sizeof(f));
            f.code = code;
            runOne(c, s + (uint32_t)code, -1, code, 0, 0, NULL, &f);
        }
        break;
    case GET_UPDATA: case GET_DEVICE: case GET_FAULT: case GET_UCHAR: case GET_PICTURE:
        runOne(c, s, -1, 0, 0, 0, NULL, NULL);
        runOne(c, s + 1, -1, 0, 0, 0, NULL, NULL);
        break;
    case SHM_RELEASE: case SHM_WRITE:
        for (size_t i = 0; i < sizeof(shmResults) / sizeof(shmResults[0]); i++)
            runOne(c, s + (uint32_t)i, -1, shmResults[i], 0, 0, NULL, NULL);
        break;
    case INIT:
        for (size_t i = 0; i < sizeof(openStatuses) / sizeof(openStatuses[0]); i++)
            runOne(c, s + (uint32_t)i, -1, openStatuses[i], 0, 0, NULL, NULL);
        break;
    case SET_UPDATA:
        for (int mask = 0; mask < 8; mask++)
            runOne(c, s + (uint32_t)mask, -1, mask, 0, 0, NULL, NULL);
        break;
    }
}

__attribute__((constructor)) static void replay(void)
{
    if (*SMARTLED_ENABLED != 0) {
        printf("smartLed is enabled (0x455230 = %d): its LED path would run\n", *SMARTLED_ENABLED);
        fflush(stdout);
        _exit(3);
    }
    if (*STOCK_DISPLAY_SLOT != NULL || *STOCK_APP_SLOT != NULL || *STOCK_WEB_SLOT != NULL)
        fatal("a manager slot is set before main");
    patchEntries();
    for (size_t i = 0; i < 4; i++)
        for (size_t j = 0; j < strLens[i]; j++)
            strArgs[i][j] = (char)('a' + (i * 7 + j) % 26);
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
        runCase(&cases[i], 0x5eed0000u + (uint32_t)i * 64u);
    printf("TOTAL %d MISMATCH %d\n", runs, mismatches);
    fflush(stdout);
    _exit(mismatches == 0 ? 0 : 1);
}
