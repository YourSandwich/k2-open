/* DataTrackingPrintControl replay: preloaded into stock master-server 1.1.8.0 under qemu-arm-static, its constructor
 * runs every step on stock's functions by address and on ours (this unit includes DataTrackingPrintControl.c); each
 * callee of the unit, stock's through a trampoline, is this file's recorder over the step's inputs. GPLv3. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "DataTrackingPrintControl.c"

#define STOCK_FLAGS ((const unsigned char *)0x24d8f8)
#define NOTES_MAX 2048
/* A line of master-server 1.1.8.0's own log for the unit (148 times in a boot), from the step that comes last. */
#define UNIT_LINE "DataTrackingPrintControl key528 klipper lost skip: end already reported"

typedef enum {
    OP_START, OP_SET_USER_STOP, OP_GET_USER_STOP, OP_END_REPORTED, OP_MARK_END, OP_RESUMED, OP_PRINTING, OP_HAS_E,
    OP_RUNOUT, OP_PAUSE_REASON, OP_ERROR_REASON, OP_SUM, OP_STATS, OP_PAUSE, OP_CANCEL, OP_ERROR, OP_KLIPPER_LOST,
} Op;

typedef struct {
    Op op;
    const char *text;
    int code;
    const char *faultText;
    int progress;
    unsigned int layer;
    int materialDetect;
    int detector0;
    int detector1;
    int deviceStatus;
    int klipperPrint;
    int printState;
    unsigned int start0;
    unsigned int start4;
    double printDuration;
    double filamentUsed;
    double filamentLength;
    double filamentWeight;
    const char *weights;
    uint64_t now;
    bool multiColor;
    int64_t sessionStart;
    bool active;
} Step;

typedef struct {
    long long value;
    const char *text;
    char notes[NOTES_MAX];
    unsigned char flags[3];
} Outcome;

static const Step *env;
static DeviceState fakeState;
static PrintInfo fakeInfo;
static char notes[NOTES_MAX];
static size_t notesLen;
static char lastLog[256];
static int steps;
static int mismatches;

static void note(const char *format, ...)
{
    va_list ap;
    int n;

    va_start(ap, format);
    n = vsnprintf(notes + notesLen, sizeof(notes) - notesLen, format, ap);
    va_end(ap);
    notesLen = n < 0 || (size_t)n >= sizeof(notes) - notesLen ? sizeof(notes) - 1 : notesLen + (size_t)n;
}

void logcImpl(int level, const char *location, const char *format, ...)
{
    va_list ap;

    va_start(ap, format);
    vsnprintf(lastLog, sizeof(lastLog), format, ap);
    va_end(ap);
    note("log %d %s %s\n", level, location, lastLog);
}

DeviceState ShareStateGetDeviceState(void)
{
    note("state\n");
    return fakeState;
}

PrintInfo *ShareStateGetPrintInfo(void)
{
    note("info\n");
    return &fakeInfo;
}

uint64_t DataTrackingNowMs(void)
{
    note("now\n");
    return env->now;
}

bool DataTrackingIsMultiColor(const char *colorMap)
{
    note("multicolor %s\n", colorMap);
    return env->multiColor;
}

int64_t DataTrackingPrintLifecycleStartMs(void)
{
    note("session start\n");
    return env->sessionStart;
}

bool DataTrackingPrintLifecycleActive(void)
{
    note("session active\n");
    return env->active;
}

void DataTrackingKey523(const char *pauseReason, int64_t pauseTimestamp, float progressAtPause, int layerAtPause)
{
    note("key523 %s %lld %a %d\n", pauseReason, (long long)pauseTimestamp, (double)progressAtPause, layerAtPause);
}

void DataTrackingKey527(bool isMultiColor, int64_t startTimestamp, int64_t completeTimestamp, int64_t printDuration,
                        int filamentUsed, int filamentTotalEstimated, int filamentWeightTotal, int totalLayersPrinted)
{
    note("key527 %d %lld %lld %lld %d %d %d %d\n", isMultiColor, (long long)startTimestamp,
         (long long)completeTimestamp, (long long)printDuration, filamentUsed, filamentTotalEstimated,
         filamentWeightTotal, totalLayersPrinted);
}

void DataTrackingKey528(const char *terminateReason, bool isMultiColor, int64_t startTimestamp,
                        int64_t completeTimestamp, int64_t printDuration, int filamentUsed, int filamentTotalEstimated,
                        int filamentWeightTotal, int totalLayersPrinted)
{
    note("key528 %s %d %lld %lld %lld %d %d %d %d\n", terminateReason, isMultiColor, (long long)startTimestamp,
         (long long)completeTimestamp, (long long)printDuration, filamentUsed, filamentTotalEstimated,
         filamentWeightTotal, totalLayersPrinted);
}

static void redirect(uintptr_t entry, void *to)
{
    uint32_t *code = (uint32_t *)entry;
    uintptr_t page = entry & ~(uintptr_t)(sysconf(_SC_PAGESIZE) - 1);

    if (mprotect((void *)page, entry + 8 - page, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
        printf("ERROR mprotect 0x%x\n", (unsigned)entry);
        fflush(stdout);
        _exit(2);
    }
    code[0] = 0xe51ff004; /* ldr pc, [pc, #-4] */
    code[1] = (uint32_t)(uintptr_t)to;
    __builtin___clear_cache((char *)code, (char *)(code + 2));
}

static void environment(const Step *st)
{
    PrintInfoJob *job = (PrintInfoJob *)((char *)&fakeInfo + 0x298);

    env = st;
    memset(&fakeState, 0, sizeof(fakeState));
    memset(&fakeInfo, 0, sizeof(fakeInfo));
    fakeState.fault.code = st->code;
    snprintf(fakeState.fault.value, sizeof(fakeState.fault.value), "%s", st->faultText ? st->faultText : "");
    fakeState.printProgress = st->progress;
    fakeState.currentLayer = st->layer;
    fakeState.materialDetect = st->materialDetect;
    fakeState.materialDetector[0] = st->detector0;
    fakeState.materialDetector[1] = st->detector1;
    fakeState.deviceStatus = st->deviceStatus;
    fakeState.klipperPrint = st->klipperPrint;
    fakeState.printState = st->printState;
    fakeInfo.printDuration = st->printDuration;
    fakeInfo.filamentUsedPeak = st->filamentUsed;
    job->printId = st->start0;
    job->startTime = st->start4;
    job->filamentLength = st->filamentLength;
    job->filamentWeight = st->filamentWeight;
    snprintf(job->multiColorMap, sizeof(job->multiColorMap), "map%d", st->code);
    snprintf(job->filamentWeights, sizeof(job->filamentWeights), "%s", st->weights ? st->weights : "");
}

static void run(bool stock, const Step *st, Outcome *out)
{
    int64_t start = 0, complete = 0, duration = 0;
    int used = 0, estimated = 0, weight = 0, layers = 0;
    bool multi = false;

    memset(out, 0, sizeof(*out));
    environment(st);
    notesLen = 0;
    notes[0] = '\0';
    switch (st->op) {
    case OP_START:
        stock ? ((void (*)(void))0x4ee00)() : DataTrackingPrintControlStart();
        break;
    case OP_SET_USER_STOP:
        stock ? ((void (*)(void))0x4ee48)() : DataTrackingPrintControlSetUserStop();
        break;
    case OP_GET_USER_STOP:
        out->value = stock ? ((bool (*)(void))0x4ee70)() : DataTrackingPrintControlGetUserStop();
        break;
    case OP_END_REPORTED:
        out->value = stock ? ((bool (*)(void))0x4ee94)() : DataTrackingPrintControlEndReported();
        break;
    case OP_MARK_END:
        stock ? ((void (*)(void))0x4eeb8)() : DataTrackingPrintControlMarkEnd();
        break;
    case OP_RESUMED:
        stock ? ((void (*)(void))0x4eef0)() : DataTrackingPrintControlResumed();
        break;
    case OP_PRINTING:
        out->value = stock ? ((bool (*)(void))0x4ef18)() : DataTrackingPrintControlPrinting();
        break;
    case OP_HAS_E:
        out->value = stock ? ((bool (*)(const char *))0x4f058)(st->text) : DataTrackingHasLoneE(st->text);
        break;
    case OP_RUNOUT:
        out->value = stock ? ((bool (*)(DeviceState))0x4f208)(fakeState) : DataTrackingRunoutDetected(fakeState);
        break;
    case OP_PAUSE_REASON:
        out->text = stock ? ((const char *(*)(const char *))0x4f270)(st->text) : DataTrackingPauseReason(st->text);
        break;
    case OP_ERROR_REASON:
        out->text = stock ? ((const char *(*)(const char *))0x4f470)(st->text) : DataTrackingErrorReason(st->text);
        break;
    case OP_SUM: {
        float sum = stock ? ((float (*)(const char *))0x4f544)(st->text) : DataTrackingSumNumbers(st->text);

        memcpy(&out->value, &sum, sizeof(sum));
        break;
    }
    case OP_STATS:
        if (stock)
            ((void (*)(bool *, int64_t *, int64_t *, int64_t *, int *, int *, int *, int *))0x4f670)(
                &multi, &start, &complete, &duration, &used, &estimated, &weight, &layers);
        else
            DataTrackingPrintStats(&multi, &start, &complete, &duration, &used, &estimated, &weight, &layers);
        note("stats %d %lld %lld %lld %d %d %d %d\n", multi, (long long)start, (long long)complete,
             (long long)duration, used, estimated, weight, layers);
        break;
    case OP_PAUSE:
        stock ? ((void (*)(const char *))0x4fb34)(st->text) : DataTrackingPrintControlPause(st->text);
        break;
    case OP_CANCEL:
        stock ? ((void (*)(void))0x4fca0)() : DataTrackingPrintControlCancel();
        break;
    case OP_ERROR:
        stock ? ((void (*)(const char *))0x4fe00)(st->text) : DataTrackingPrintControlError(st->text);
        break;
    case OP_KLIPPER_LOST:
        stock ? ((void (*)(void))0x4ff64)() : DataTrackingPrintControlKlipperLost();
        break;
    }
    memcpy(out->notes, notes, sizeof(out->notes));
    if (stock)
        memcpy(out->flags, STOCK_FLAGS, sizeof(out->flags));
    else
        memcpy(out->flags, (unsigned char[]){pauseReported, endReported, userStop}, sizeof(out->flags));
}

static void step(size_t index, const Step *st, const char *unitLine)
{
    static Outcome a, b;
    const char *bad = NULL;

    run(true, st, &a);
    run(false, st, &b);
    steps++;
    if (a.value != b.value)
        bad = "value";
    else if ((a.text == NULL) != (b.text == NULL) || (a.text != NULL && strcmp(a.text, b.text) != 0))
        bad = "text";
    else if (strcmp(a.notes, b.notes) != 0)
        bad = "calls";
    else if (memcmp(a.flags, b.flags, sizeof(a.flags)) != 0)
        bad = "flags";
    else if (unitLine != NULL && strstr(a.notes, unitLine) == NULL)
        bad = "unit log line";
    if (bad != NULL) {
        mismatches++;
        printf("MISMATCH step %zu op %d: %s\n  stock: value %lld text %s flags %d%d%d\n%s  ours:  value %lld text %s "
               "flags %d%d%d\n%s",
               index, (int)st->op, bad, a.value, a.text ? a.text : "-", a.flags[0], a.flags[1], a.flags[2], a.notes,
               b.value, b.text ? b.text : "-", b.flags[0], b.flags[1], b.flags[2], b.notes);
        if (b.notes[0] != '\0' && b.notes[strlen(b.notes) - 1] != '\n')
            printf("\n");
    }
}

#define S(op_, ...) {.op = (op_), __VA_ARGS__}
#define STATS(...) S(OP_STATS, .now = 1700000000123ULL, __VA_ARGS__)

static const Step script[] = {
    S(OP_START), S(OP_GET_USER_STOP), S(OP_SET_USER_STOP), S(OP_GET_USER_STOP), S(OP_END_REPORTED),
    /* the uncalled print-state check over each branch */
    S(OP_PRINTING), S(OP_PRINTING, .deviceStatus = 1), S(OP_PRINTING, .klipperPrint = 1),
    S(OP_PRINTING, .klipperPrint = 2), S(OP_PRINTING, .klipperPrint = 3), S(OP_PRINTING, .printState = 1),
    S(OP_PRINTING, .printState = 2), S(OP_PRINTING, .printState = 3), S(OP_PRINTING, .printState = 10),
    S(OP_PRINTING, .printState = 13), S(OP_PRINTING, .printState = 14), S(OP_PRINTING, .printState = 30),
    S(OP_PRINTING, .printState = 31), S(OP_PRINTING, .printState = 0), S(OP_PRINTING, .printState = -1),
    /* the token scan */
    S(OP_HAS_E, .text = NULL), S(OP_HAS_E, .text = ""), S(OP_HAS_E, .text = "e"), S(OP_HAS_E, .text = "E"),
    S(OP_HAS_E, .text = "[\"e\"]"), S(OP_HAS_E, .text = "a,e,b"), S(OP_HAS_E, .text = "'E'"),
    S(OP_HAS_E, .text = "abe"), S(OP_HAS_E, .text = "eb"), S(OP_HAS_E, .text = "x e)"), S(OP_HAS_E, .text = "(e "),
    S(OP_HAS_E, .text = "ee"), S(OP_HAS_E, .text = "temp e"), S(OP_HAS_E, .text = "none"),
    S(OP_RUNOUT), S(OP_RUNOUT, .materialDetect = 1), S(OP_RUNOUT, .materialDetect = 2), S(OP_RUNOUT, .detector0 = 1),
    S(OP_RUNOUT, .detector1 = 1), S(OP_RUNOUT, .detector0 = 2, .detector1 = 2),
    /* the pause reason over its codes, a given reason, the runout fallback */
    S(OP_PAUSE_REASON, .text = "given"), S(OP_PAUSE_REASON, .text = ""), S(OP_PAUSE_REASON, .code = 116),
    S(OP_PAUSE_REASON, .code = 126), S(OP_PAUSE_REASON, .code = 127), S(OP_PAUSE_REASON, .code = 125),
    S(OP_PAUSE_REASON, .code = 128), S(OP_PAUSE_REASON, .code = 528), S(OP_PAUSE_REASON, .code = 2845),
    S(OP_PAUSE_REASON, .code = 2945), S(OP_PAUSE_REASON, .code = 3245), S(OP_PAUSE_REASON, .code = 2946),
    S(OP_PAUSE_REASON, .code = 2783, .faultText = "[e]"), S(OP_PAUSE_REASON, .code = 2784, .faultText = "x"),
    S(OP_PAUSE_REASON, .code = 2785, .faultText = "a, E"), S(OP_PAUSE_REASON, .code = 2786, .faultText = "e"),
    S(OP_PAUSE_REASON, .code = 2789, .faultText = "e"), S(OP_PAUSE_REASON, .code = 2782, .faultText = "e"),
    S(OP_PAUSE_REASON, .code = 2789, .faultText = "ex", .detector1 = 1), S(OP_PAUSE_REASON, .code = 9, .detector0 = 1),
    S(OP_ERROR_REASON, .text = "given"), S(OP_ERROR_REASON), S(OP_ERROR_REASON, .code = 2780),
    S(OP_ERROR_REASON, .code = 2781), S(OP_ERROR_REASON, .code = 2797), S(OP_ERROR_REASON, .code = 2798),
    S(OP_ERROR_REASON, .code = -3),
    S(OP_SUM, .text = NULL), S(OP_SUM, .text = ""), S(OP_SUM, .text = "1.5,2.25;3"), S(OP_SUM, .text = " 4 / 5 "),
    S(OP_SUM, .text = "-1,2"), S(OP_SUM, .text = "abc"), S(OP_SUM, .text = "2,x,3"), S(OP_SUM, .text = ",,;"),
    /* the statistics: start, duration, filament total and used, layers */
    STATS(), STATS(.start4 = 1700000000, .start0 = 5), STATS(.start0 = 1699999999), STATS(.printDuration = 61.25),
    STATS(.sessionStart = 1700000000000LL), STATS(.sessionStart = 1700000000123LL), STATS(.sessionStart = -5),
    STATS(.filamentWeight = 12.4, .progress = 5000), STATS(.weights = "1.5,2.25;3", .progress = 20000),
    STATS(.weights = "10", .progress = -50), STATS(.weights = "10", .filamentLength = 100, .filamentUsed = 25),
    STATS(.weights = "10", .filamentLength = 100, .filamentUsed = 250), STATS(.weights = "10", .filamentUsed = 25),
    STATS(.weights = "10", .filamentLength = 100), STATS(.multiColor = true, .layer = 77),
    /* the reports and their flags; the unit log's line comes last */
    S(OP_START), S(OP_PAUSE, .text = "manual", .progress = 1234, .layer = 9, .now = 1000),
    S(OP_PAUSE, .text = NULL, .now = 2000), S(OP_RESUMED), S(OP_PAUSE, .text = "", .code = 2945, .progress = -1),
    S(OP_RESUMED), S(OP_PAUSE, .text = NULL, .progress = 30000, .detector0 = 1),
    S(OP_SET_USER_STOP), S(OP_CANCEL, .now = 5000, .start4 = 4, .weights = "3", .progress = 5000, .layer = 3),
    S(OP_CANCEL), S(OP_ERROR, .text = "x"), S(OP_START), S(OP_PAUSE, .text = "manual"),
    S(OP_ERROR, .text = NULL, .code = 2790, .now = 9000, .printDuration = 2.5, .filamentWeight = 7),
    S(OP_ERROR, .text = "again"), S(OP_START), S(OP_KLIPPER_LOST, .active = false), S(OP_KLIPPER_LOST, .active = true),
    S(OP_KLIPPER_LOST, .active = true), S(OP_START), S(OP_MARK_END), S(OP_END_REPORTED), S(OP_KLIPPER_LOST),
};

__attribute__((constructor)) static void replay(void)
{
    static const struct {
        uintptr_t entry;
        void *to;
    } patches[] = {
        {0x3ec2c, (void *)ShareStateGetDeviceState}, {0x403b8, (void *)ShareStateGetPrintInfo},
        {0xaf7c4, (void *)DataTrackingNowMs}, {0xaf9b4, (void *)DataTrackingIsMultiColor},
        {0xf1d18, (void *)DataTrackingPrintLifecycleStartMs}, {0xf1d40, (void *)DataTrackingPrintLifecycleActive},
        {0x130fe8, (void *)DataTrackingKey523}, {0x131328, (void *)DataTrackingKey527},
        {0x131440, (void *)DataTrackingKey528},
    };
    size_t count = sizeof(script) / sizeof(script[0]);

    for (size_t i = 0; i < sizeof(patches) / sizeof(patches[0]); i++)
        redirect(patches[i].entry, patches[i].to);
    for (size_t i = 0; i < count; i++)
        step(i, &script[i], i + 1 == count ? UNIT_LINE : NULL);
    printf("TOTAL %d MISMATCH %d\n", steps, mismatches);
    fflush(stdout);
    _exit(mismatches != 0);
}
