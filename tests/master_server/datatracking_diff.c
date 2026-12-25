/* DataTracking replay: preloaded into stock master-server 1.1.8.0 under qemu-arm-static, its constructor runs every
 * step on stock's functions by address and on ours (this unit includes DataTracking.c); each callee of the unit,
 * stock's through a trampoline, and each import it reaches the outside with is this file's recorder. GPLv3. */
#define _GNU_SOURCE
#include "DataTracking.c"

#include <errno.h>
#include <stdarg.h>
#include <sys/mman.h>

#define NOTES_MAX 32768
/* A line of master-server 1.1.8.0's own log for the unit (149 times in a boot), from the step that comes last. */
#define UNIT_LINE "dataTracking moto params, code:2798 num:5"
#define STOCK(type, addr) (*(type *)(addr))

typedef enum {
    OP_TO_LOWER, OP_CLEAR_MERGE, OP_BUILD_UUID, OP_MERGE, OP_PREFIX, OP_UPDATE_LAYER, OP_CAPTURE_LAYER,
    OP_CAPTURE_STAGE, OP_KEY610_DATA, OP_CAPTURE_THREAD, OP_GET_USED, OP_GET_COLOR_ID, OP_BOX_MATERIALS,
    OP_RACK_MATERIALS, OP_GET_TNN, OP_MATERIALS, OP_START_WAY, OP_KEY608_DATA, OP_KEY701_DATA, OP_BOX_ENV, OP_PERCENT,
    OP_KEY706_DATA, OP_KEY705_DATA, OP_KEY703_DATA, OP_BOX_STATUS, OP_KEY707_DATA, OP_TAKE_KEY701, OP_KEY608,
    OP_KEY701_PROC, OP_PRINT_END, OP_SET_ERROR, OP_PRINT_START, OP_ENV, OP_KEY705, OP_KEY709, OP_KEY710,
    OP_MOTOR_ERROR, OP_CLEAR_MOTOR, OP_REQ_PARAM, OP_REQ_UUID, OP_KEY713, OP_KEY703, OP_PRINT_FINISH, OP_CAPTURE,
    OP_FROM_TEST, OP_FROM_FILE, OP_KEY714_DATA, OP_SEND_KEY714,
} Op;

typedef struct {
    Op op;
    int a;             /* kind, code, size, interval, stage */
    int b;             /* errorType, event, upper, arg; 1 = a NULL buffer for the string helpers */
    int c;             /* status */
    const char *text;  /* src, colorId, boxId, fileName, value, the fault's msg */
    const char *text2; /* materialId, method */
    const char *json;  /* the op's object or array */
    const char *map;
    const char *used;
    double total;
    float percent;
    const char *box;    /* material_box_info.json's text, NULL: no file */
    const char *record; /* the key701 record file's or test file's text, NULL: no file */
    const char *para;   /* UpdataPara's JSON text */
    const char *photo;  /* the capture's file name, NULL: the capture fails */
    int accessResult;
    bool createFail;
    bool recordFail;
    bool boxEnable;
    long now;
    int number;
    int startWay;
    const char *cloud;
    const char *gcode;
    unsigned int layer;
    int progress;
    int faultCode;
    int temps;
    int fan;
    int cutoff;
    int pos;
    double flow;
    bool pre; /* set the statics below on both sides before the step */
    int preLayer;
    int preNumber;
    int preCaptureTime;
    bool preRunning;
    unsigned long long preEnvTime;
    const char *preUuid;
    const char *preModify;
    const char *preTnn;
    const char *preJob;
    const char *preErrors;
} Step;

typedef struct {
    long long value;
    char text[512];
    char notes[NOTES_MAX];
    char statics[4096];
    bool full;
} Outcome;

static const Step *env;
static DeviceState fakeState;
static PrintInfo fakeInfo;
static UpdataPara fakePara;
static SystemConfig fakeConfig;
static char notes[NOTES_MAX];
static size_t notesLen;
static bool notesFull;
static int steps;
static int mismatches;

static void report(const char *format, ...)
{
    va_list ap;

    va_start(ap, format);
    vfprintf(stdout, format, ap);
    va_end(ap);
}

static void vnote(const char *format, va_list ap)
{
    int n = vsnprintf(notes + notesLen, sizeof(notes) - notesLen, format, ap);

    if (n < 0 || (size_t)n >= sizeof(notes) - notesLen) {
        notesFull = true;
        notesLen = sizeof(notes) - 1;
        return;
    }
    notesLen += (size_t)n;
}

static void note(const char *format, ...)
{
    va_list ap;

    va_start(ap, format);
    vnote(format, ap);
    va_end(ap);
}

static const char *text(json_object *obj)
{
    return obj != NULL ? json_object_to_json_string(obj) : "-";
}

void logcImpl(int level, const char *location, const char *format, ...)
{
    va_list ap;

    note("log %d %s ", level, location);
    va_start(ap, format);
    vnote(format, ap);
    va_end(ap);
    note("\n");
}

int printf(const char *format, ...)
{
    va_list ap;

    note("printf ");
    va_start(ap, format);
    vnote(format, ap);
    va_end(ap);
    return 0;
}

time_t time(time_t *t)
{
    note("time\n");
    if (t != NULL)
        *t = env->now;
    return env->now;
}

int access(const char *path, int mode)
{
    note("access %s %d\n", path, mode);
    return env->accessResult;
}

int pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*start)(void *), void *arg)
{
    (void)thread;
    (void)attr;
    note("thread create %d\n", (int)arg);
    if (env->createFail)
        return EAGAIN;
    start(arg);
    return 0;
}

int pthread_detach(pthread_t thread)
{
    (void)thread;
    note("thread detach\n");
    return 0;
}

int pthread_setname_np(pthread_t thread, const char *name)
{
    (void)thread;
    note("thread name %s\n", name);
    return 0;
}

json_object *json_object_from_file(const char *path)
{
    const char *content = strcmp(path, "BOX") == 0 ? env->box : env->record;

    note("from file %s\n", path);
    return content != NULL ? json_tokener_parse(content) : NULL;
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

UpdataPara ShareStateGetUpdataPara(void)
{
    note("para\n");
    return fakePara;
}

SystemConfig SaveFileGetSystemConfig(void)
{
    note("config\n");
    return fakeConfig;
}

void DataTrackingPrintControlStart(void)
{
    note("print control start\n");
}

bool MaterialDetectGetBoxEnable(void)
{
    note("box enable\n");
    return env->boxEnable;
}

int PrintControlQueueRequest(char *method, struct json_object *params, unsigned int replyCode, int origin)
{
    note("request %s %s %d %d\n", method, text(params), replyCode, origin);
    json_object_put(params);
    return 0;
}

intptr_t DataTrackingFieldOrZero(struct json_object *obj, const char *key)
{
    json_object *value = obj != NULL ? json_object_object_get(obj, key) : NULL;

    note("field or zero %s\n", key);
    return (intptr_t)(value != NULL ? json_object_get(value) : json_object_new_int(0));
}

struct json_object *DataTrackingFieldOrEmpty(struct json_object *obj, const char *key)
{
    json_object *value = obj != NULL ? json_object_object_get(obj, key) : NULL;

    note("field or empty %s\n", key);
    return value != NULL ? json_object_get(value) : json_object_new_string("");
}

char *DataTrackingPrintId(void)
{
    static char id[] = "DN0_7";

    note("print id\n");
    return id;
}

intptr_t DataTrackingNewRecord(struct json_object *data, const char *code)
{
    json_object *record;

    note("record %s %s\n", code, text(data));
    if (env->recordFail) {
        json_object_put(data);
        return 0;
    }
    record = json_object_new_object();
    json_object_object_add(record, "code", json_object_new_string(code));
    json_object_object_add(record, "data", data);
    return (intptr_t)record;
}

void DataTrackingPutFile(struct json_object *record, const char *prefix)
{
    note("put file %s %s\n", prefix, text(record));
}

void DataTrackingPut(int key, const char *code, struct json_object *data)
{
    note("put %d %s %s\n", key, code, text(data));
    json_object_put(data);
}

char *FileManagerGetMaterialBoxInfoPath(void)
{
    static char path[] = "BOX";

    note("box path\n");
    return path;
}

char *FileManagerGetConfigPrinterInfoPath(void)
{
    static char path[] = "RECORD";

    note("record path\n");
    return path;
}

char *FileManagerGetGuiConfigPath(void)
{
    static char path[] = "DIR";

    note("dir\n");
    return path;
}

char *CommonCameraCapture(int camera, const char *tag, const char *prefix, const char *dir)
{
    static char name[64];

    note("camera %d %s %s %s\n", camera, tag, prefix, dir);
    if (env->photo == NULL)
        return NULL;
    snprintf(name, sizeof(name), "%s", env->photo);
    return name;
}

static void redirect(uintptr_t entry, void *to)
{
    uint32_t *code = (uint32_t *)entry;
    uintptr_t page = entry & ~(uintptr_t)(sysconf(_SC_PAGESIZE) - 1);

    if (mprotect((void *)page, entry + 8 - page, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
        report("ERROR mprotect 0x%x\n", (unsigned)entry);
        fflush(stdout);
        _exit(2);
    }
    code[0] = 0xe51ff004; /* ldr pc, [pc, #-4] */
    code[1] = (uint32_t)(uintptr_t)to;
    __builtin___clear_cache((char *)code, (char *)(code + 2));
}

static json_object *parsed(const char *json)
{
    return json != NULL ? json_tokener_parse(json) : NULL;
}

static void replace(json_object **slot, const char *json)
{
    if (*slot != NULL)
        json_object_put(*slot);
    *slot = parsed(json);
}

static void prestate(bool stock, const Step *st)
{
    if (!st->pre)
        return;
    if (stock) {
        STOCK(int, 0x455294) = st->preLayer;
        STOCK(int, 0x455298) = st->preNumber;
        STOCK(int, 0x455290) = st->preCaptureTime;
        STOCK(bool, 0x45528c) = st->preRunning;
        STOCK(unsigned long long, 0x4552a0) = st->preEnvTime;
        replace(&STOCK(json_object *, 0x45526c), st->preUuid);
        replace(&STOCK(json_object *, 0x455270), st->preModify);
        replace(&STOCK(json_object *, 0x455268), st->preTnn);
        replace(&STOCK(json_object *, 0x455260), st->preJob);
        replace(&STOCK(json_object *, 0x455264), st->preErrors);
        return;
    }
    printLayer = st->preLayer;
    printNumber = st->preNumber;
    lastCaptureTime = st->preCaptureTime;
    captureRunning = st->preRunning;
    lastEnvTime = st->preEnvTime;
    replace(&uuidMap, st->preUuid);
    replace(&modifyData, st->preModify);
    replace(&tnnMap, st->preTnn);
    replace(&key701Job, st->preJob);
    replace(&errorCodes, st->preErrors);
}

static void statics(bool stock, char *out, size_t size)
{
    if (stock)
        snprintf(out, size, "layer %d number %d capture %d running %d env %llu job %s errors %s tnn %s uuid %s modify %s",
                 STOCK(int, 0x455294), STOCK(int, 0x455298), STOCK(int, 0x455290), STOCK(bool, 0x45528c),
                 STOCK(unsigned long long, 0x4552a0), text(STOCK(json_object *, 0x455260)),
                 text(STOCK(json_object *, 0x455264)), text(STOCK(json_object *, 0x455268)),
                 text(STOCK(json_object *, 0x45526c)), text(STOCK(json_object *, 0x455270)));
    else
        snprintf(out, size, "layer %d number %d capture %d running %d env %llu job %s errors %s tnn %s uuid %s modify %s",
                 printLayer, printNumber, lastCaptureTime, captureRunning, lastEnvTime, text(key701Job),
                 text(errorCodes), text(tnnMap), text(uuidMap), text(modifyData));
}

static void environment(const Step *st)
{
    PrintInfoJob *job = (PrintInfoJob *)((char *)&fakeInfo + 0x298);

    env = st;
    memset(&fakeState, 0, sizeof(fakeState));
    memset(&fakeInfo, 0, sizeof(fakeInfo));
    memset(&fakePara, 0, sizeof(fakePara));
    memset(&fakeConfig, 0, sizeof(fakeConfig));
    fakeInfo.startTime = st->number;
    fakeInfo.startWay = st->startWay;
    snprintf(job->cloudPrintTaskId, sizeof(job->cloudPrintTaskId), "%s", st->cloud != NULL ? st->cloud : "");
    snprintf(job->gcodePrintId, sizeof(job->gcodePrintId), "%s", st->gcode != NULL ? st->gcode : "");
    fakeState.currentLayer = st->layer;
    fakeState.printProgress = st->progress;
    fakeState.fault.code = st->faultCode;
    fakeState.chamberHeaterTemp[0] = st->temps;
    fakeState.nozzleTemp[0] = st->temps + 1;
    fakeState.bedTemp[0] = st->temps + 2;
    for (int i = 0; i < 5; i++)
        fakeState.fanPercentage[i] = st->fan + i;
    fakeState.materialDetect = st->cutoff;
    fakeState.livePosition = (ShareStateAxes){st->pos, st->pos + 1, st->pos + 2, 0};
    fakeState.bestFlowPercentage = st->flow;
    snprintf(fakePara.bedMesh, sizeof(fakePara.bedMesh), "%s", st->para != NULL ? st->para : "");
    snprintf(fakeConfig.dn, sizeof(fakeConfig.dn), "DN0");
}

static void run(bool stock, const Step *st, Outcome *out)
{
    json_object *input;
    json_object *map;
    json_object *used;
    json_object *result = NULL;
    char buffer[64];
    char *dst;
    double total = st->total;
    unsigned int printType = 7;
    DeviceStateFault fault;
    const char *prefix;

    memset(out, 0, sizeof(*out));
    prestate(stock, st);
    environment(st);
    notesLen = 0;
    notes[0] = '\0';
    notesFull = false;
    input = parsed(st->json);
    map = parsed(st->map);
    used = parsed(st->used);
    memset(buffer, 'x', sizeof(buffer) - 1);
    buffer[sizeof(buffer) - 1] = '\0';
    dst = st->b == 1 ? NULL : buffer;
    memset(&fault, 0, sizeof(fault));
    fault.code = st->a;
    snprintf(fault.msg, sizeof(fault.msg), "%s", st->text != NULL ? st->text : "");
    switch (st->op) {
    case OP_TO_LOWER:
        stock ? ((void (*)(const char *, char *, size_t))0xe1528)(st->text, dst, st->a)
              : DataTrackingStrToLower(st->text, dst, st->a);
        snprintf(out->text, sizeof(out->text), "%s", buffer);
        break;
    case OP_CLEAR_MERGE:
        stock ? ((void (*)(void))0xe1620)() : ClearMotorMergeCache();
        break;
    case OP_BUILD_UUID:
        dst = st->c == 1 ? NULL : buffer;
        stock ? ((void (*)(json_object *, char *, size_t, bool))0xe16b8)(input, dst, st->a, st->b)
              : BuildUuidHexFromIntArray(input, dst, st->a, st->b);
        snprintf(out->text, sizeof(out->text), "%s", buffer);
        break;
    case OP_MERGE:
        stock ? ((void (*)(void))0xe1880)() : MergeMotorDataAndUpload();
        break;
    case OP_PREFIX:
        prefix = stock ? ((const char *(*)(int))0xe1d60)(st->a) : DataTrackingCapturePrefix(st->a);
        if (st->a >= 0 && st->a <= 6)
            snprintf(out->text, sizeof(out->text), "%s", prefix);
        else
            out->value = (intptr_t)prefix;
        break;
    case OP_UPDATE_LAYER:
        stock ? ((void (*)(void))0xe1dd0)() : DataTrackingUpdateLayer();
        break;
    case OP_CAPTURE_LAYER:
        out->value = stock ? ((int (*)(int))0xe1e80)(st->a) : DataTrackingCaptureLayer(st->a);
        break;
    case OP_CAPTURE_STAGE:
        out->value = stock ? ((int (*)(int))0xe1f48)(st->a) : DataTrackingCaptureStage(st->a);
        break;
    case OP_KEY610_DATA:
        result = stock ? ((json_object * (*)(int, const char *))0xe1fd4)(st->a, st->text)
                       : DataTrackingKey610Data(st->a, st->text);
        break;
    case OP_CAPTURE_THREAD:
        out->value = (intptr_t)(stock ? ((void *(*)(void *))0xe23c4)((void *)st->a)
                                      : DataTrackingCaptureThread((void *)st->a));
        break;
    case OP_GET_USED: {
        double got = stock ? ((double (*)(const char *, json_object *))0xe24e4)(st->text, used)
                           : getUsed(st->text, used);

        snprintf(out->text, sizeof(out->text), "%a", got);
        break;
    }
    case OP_GET_COLOR_ID:
        out->value = stock ? ((bool (*)(const char *, const char *, json_object *, json_object *, double *))0xe261c)(
                                 st->text, st->text2, map, used, &total)
                           : getColorId(st->text, st->text2, map, used, &total);
        snprintf(out->text, sizeof(out->text), "%a", total);
        break;
    case OP_BOX_MATERIALS:
        result = stock ? ((json_object * (*)(json_object *, json_object *, json_object *))0xe27bc)(input, map, used)
                       : DataTrackingBoxMaterials(input, map, used);
        break;
    case OP_RACK_MATERIALS:
        result = stock ? ((json_object * (*)(json_object *))0xe2c48)(input) : DataTrackingRackMaterials(input);
        break;
    case OP_GET_TNN:
        stock ? ((void (*)(void))0xe2d60)() : getTnnMap();
        break;
    case OP_MATERIALS:
        result = stock ? ((json_object * (*)(json_object *, unsigned int *))0xe2e98)(used, &printType)
                       : DataTrackingMaterials(used, &printType);
        out->value = printType;
        break;
    case OP_START_WAY:
        result = json_object_new_object();
        stock ? ((void (*)(json_object *))0xe3044)(result) : DataTrackingStartWay(result);
        break;
    case OP_KEY608_DATA:
        result = stock ? ((json_object * (*)(void))0xe313c)() : DataTrackingKey608Data();
        break;
    case OP_KEY701_DATA:
        result = stock ? ((json_object * (*)(json_object *))0xe31d4)(input) : DataTrackingKey701Data(input);
        break;
    case OP_BOX_ENV:
        result = stock ? ((json_object * (*)(json_object *))0xe387c)(input) : DataTrackingBoxEnv(input);
        break;
    case OP_PERCENT:
        result = stock ? ((json_object * (*)(float))0xe38f4)(st->percent) : DataTrackingPercent(st->percent);
        break;
    case OP_KEY706_DATA:
        result = stock ? ((json_object * (*)(void))0xe3930)() : DataTrackingKey706Data();
        break;
    case OP_KEY705_DATA:
        result = stock ? ((json_object * (*)(void))0xe4080)() : DataTrackingKey705Data();
        break;
    case OP_KEY703_DATA:
        result = stock ? ((json_object * (*)(DeviceStateFault, int))0xe4140)(fault, st->b)
                       : DataTrackingKey703Data(fault, st->b);
        break;
    case OP_BOX_STATUS:
        result = json_object_new_object();
        out->value = stock ? ((int (*)(json_object *, json_object *))0xe4244)(input, result)
                           : DataTrackingBoxStatus(input, result);
        break;
    case OP_KEY707_DATA:
        result = stock ? ((json_object * (*)(void))0xe46d0)() : DataTrackingKey707Data();
        break;
    case OP_TAKE_KEY701:
        result = stock ? ((json_object * (*)(void))0xe48c0)() : DataTrackingTakeKey701Job();
        break;
    case OP_KEY608:
        stock ? ((void (*)(void))0xe4930)() : DataTrackingKey608();
        break;
    case OP_KEY701_PROC:
        stock ? ((void (*)(json_object *))0xe49d8)(input) : DataTrackingKey701Proc(input);
        break;
    case OP_PRINT_END:
        stock ? ((void (*)(void))0xe4a74)() : DataTrackingPrintEnd();
        break;
    case OP_SET_ERROR:
        stock ? ((void (*)(DeviceStateFault))0xe4b1c)(fault) : DataTrackingSetErrorCode(fault);
        break;
    case OP_PRINT_START:
        stock ? ((void (*)(void))0xe4c2c)() : DataTrackingPrintStart();
        break;
    case OP_ENV:
        stock ? ((void (*)(int))0xe4cbc)(st->a) : DataTrackingEnvSnapshot(st->a);
        break;
    case OP_KEY705:
        stock ? ((void (*)(void))0xe4e50)() : DataTrackingKey705();
        break;
    case OP_KEY709:
        stock ? ((void (*)(json_object *))0xe4ed0)(input) : DataTrackingKey709(input);
        break;
    case OP_KEY710:
        stock ? ((void (*)(json_object *))0xe4f68)(input) : DataTrackingKey710(input);
        break;
    case OP_MOTOR_ERROR:
        stock ? ((void (*)(int, int, const char *, char *))0xe5094)(st->a, st->b, st->text, (char *)st->text2)
              : DataTrackingMotorError(st->a, (char *)(intptr_t)st->b, st->text, (char *)st->text2);
        break;
    case OP_CLEAR_MOTOR:
        stock ? ((void (*)(void))0xe52e4)() : DataTrackingClearMotorCache();
        break;
    case OP_REQ_PARAM:
        stock ? ((void (*)(void))0xe5310)() : DataTrackingRequestMotorParam();
        break;
    case OP_REQ_UUID:
        stock ? ((void (*)(void))0xe5360)() : DataTrackingRequestMotorUuid();
        break;
    case OP_KEY713:
        stock ? ((void (*)(json_object *))0xe53b0)(input) : DataTrackingUpdataKey713(input);
        break;
    case OP_KEY703:
        stock ? ((void (*)(DeviceStateFault, int))0xe56a4)(fault, st->b) : DataTrackingUpdataKey703(fault, st->b);
        break;
    case OP_PRINT_FINISH:
        stock ? ((void (*)(void))0xe57bc)() : DataTrackingPrintFinish();
        break;
    case OP_CAPTURE:
        stock ? ((void (*)(int))0xe584c)(st->a) : DataTrackingCapture(st->a);
        break;
    case OP_FROM_TEST:
        stock ? ((void (*)(void))0xe59d4)() : DataTrackingFromTestFile();
        break;
    case OP_FROM_FILE:
        stock ? ((void (*)(void))0xe5a60)() : DataTrackingFromFile();
        break;
    case OP_KEY714_DATA:
        result = stock ? ((json_object * (*)(unsigned int, unsigned int, int))0xe5ac4)(st->a, st->b, st->c)
                       : DataTrackingKey714Data(st->a, st->b, st->c);
        break;
    case OP_SEND_KEY714:
        stock ? ((void (*)(unsigned int, unsigned int, int))0xe5bac)(st->a, st->b, st->c)
              : DataTrackingSendKey714(st->a, st->b, st->c);
        break;
    }
    if (result != NULL) {
        note("out %s\n", text(result));
        json_object_put(result);
    }
    if (input != NULL) {
        note("input after %s\n", text(input));
        json_object_put(input);
    }
    if (map != NULL)
        json_object_put(map);
    if (used != NULL)
        json_object_put(used);
    memcpy(out->notes, notes, sizeof(out->notes));
    out->full = notesFull;
    statics(stock, out->statics, sizeof(out->statics));
}

static void step(size_t index, const Step *st, const char *unitLine)
{
    static Outcome a, b;
    const char *bad = NULL;

    run(true, st, &a);
    run(false, st, &b);
    steps++;
    if (a.full || b.full)
        bad = "notes full";
    else if (a.value != b.value)
        bad = "value";
    else if (strcmp(a.text, b.text) != 0)
        bad = "text";
    else if (strcmp(a.notes, b.notes) != 0)
        bad = "calls";
    else if (strcmp(a.statics, b.statics) != 0)
        bad = "statics";
    else if (unitLine != NULL && strstr(a.notes, unitLine) == NULL)
        bad = "unit log line";
    if (bad == NULL)
        return;
    mismatches++;
    report("MISMATCH step %zu op %d: %s\n  stock: value %lld text %s\n  %s\n%s  ours:  value %lld text %s\n  %s\n%s",
           index, (int)st->op, bad, a.value, a.text, a.statics, a.notes, b.value, b.text, b.statics, b.notes);
}

#define S(op_, ...) {.op = (op_), __VA_ARGS__}
#define PRE(...) .pre = true, __VA_ARGS__
#define USED "[\"1.5\",\"2.25\",\"x\",4,\"9.5\"]"
#define MAP "{\"T1A\":\"T1A\",\"T1C\":\"T1A\",\"T2D\":\"T1B\",\"T1B\":5}"
#define SLOTS                                                                                                          \
    "[{\"materialId\":\"A\",\"times\":3,\"filamentId\":\"F1\",\"brand\":\"B\",\"name\":\"N\",\"materialType\":\"PLA\","  \
    "\"color\":\"#fff\",\"rfid\":2},{\"materialId\":\"B\",\"rfid\":0},{\"materialId\":\"C\",\"times\":\"x\",\"rfid\":"    \
    "\"2\"},{\"times\":1},{\"materialId\":5},{\"materialId\":\"A\",\"rfid\":1}]"
#define BOXES                                                                                                          \
    "[{\"boxID\":\"T1\",\"state\":\"connect\",\"sn\":\"S1\",\"filament\":\"f\",\"type\":\"cfs\",\"temperature\":\"25\"," \
    "\"dry_and_humidity\":\"40\",\"list\":" SLOTS "},{\"boxID\":\"T2\",\"state\":\"disconnect\"},{\"state\":"            \
    "\"connect\"},{\"boxID\":3,\"state\":\"connect\"},{\"boxID\":\"T3\",\"state\":\"connect\",\"list\":{}},{\"boxID\":" \
    "\"\",\"state\":\"connect\",\"list\":[]},{\"boxID\":\"T4\",\"state\":1}]"
#define RACK "{\"filamentId\":\"R1\",\"brand\":\"RB\",\"name\":\"RN\",\"materialType\":\"PETG\",\"color\":\"#000\"}"
#define BOX_FILE(state, enable)                                                                                        \
    "{\"Material\":{\"state\":" state ",\"enable\":" enable ",\"info\":" BOXES ",\"tnn_map\":" MAP "},"               \
    "\"rackMaterial\":" RACK "}"
#define BOX_ON BOX_FILE("\"connect\"", "1")
#define JOB                                                                                                            \
    "{\"end_time\":100.5,\"filament_used\":12.3,\"filename\":\"a.gcode\",\"print_duration\":50,\"start_time\":40,"     \
    "\"status\":\"completed\",\"error_msg\":\"\",\"total_duration\":60,\"metadata\":{\"estimated_time\":70,"           \
    "\"filament_total\":1000,\"filament_weight_total\":3.5,\"first_layer_bed_temp\":60,\"first_layer_extr_temp\":220," \
    "\"first_layer_height\":0.2,\"gcode_end_byte\":9,\"gcode_start_byte\":1,\"layer_count\":10,\"layer_height\":0.2,"  \
    "\"modified\":5,\"object_height\":2,\"size\":11,\"slicer\":\"S\",\"slicer_version\":\"1\",\"uuid\":\"U\","         \
    "\"model_info\":{\"MaterialType\":\"PLA\",\"MaterialName\":\"P\",\"MAXX\":1,\"MAXY\":2,\"MAXZ\":3,\"MINX\":0,"     \
    "\"MINY\":0,\"MINZ\":0},\"filament_used_g\":" USED "}}"
#define PARA "{\"probed_matrix\":[[0.1,0.2],[0.3,0.4]]}"
#define UUIDS "{\"dev_uuid\":{\"x\":[1,2,171,255,0,16,32,48],\"y\":[],\"z\":\"n\",\"e\":[256],\"z1\":[\"a\"]}}"
#define PARAMS                                                                                                         \
    "{\"x\":[{\"run_current\":1,\"stepper\":\"sx\"},{\"hold\":2,\"\":3},7],\"y\":[{\"c\":3}],\"e\":[{\"stepper\":5}],"   \
    "\"z\":{},\"q\":[{\"d\":4}]}"

static const Step script[] = {
    /* the string helpers */
    S(OP_TO_LOWER, .text = "T1AbC", .a = 64), S(OP_TO_LOWER, .text = "ABCDEF", .a = 4),
    S(OP_TO_LOWER, .text = "", .a = 8), S(OP_TO_LOWER, .text = NULL, .a = 8), S(OP_TO_LOWER, .text = "AB", .a = 0),
    S(OP_TO_LOWER, .text = "AB", .a = 8, .b = 1), S(OP_TO_LOWER, .text = "A", .a = 1),
    S(OP_BUILD_UUID, .json = "[1,171,255,256,-1,\"x\",16,0]", .a = 64),
    S(OP_BUILD_UUID, .json = "[1,171,255,256,-1,\"x\",16,0]", .a = 64, .b = 1),
    S(OP_BUILD_UUID, .json = "[1,2,3,4]", .a = 5), S(OP_BUILD_UUID, .json = "[1,2,3,4]", .a = 4),
    S(OP_BUILD_UUID, .json = "[1,2,3,4]", .a = 2), S(OP_BUILD_UUID, .json = "[1,2]", .a = 0),
    S(OP_BUILD_UUID, .json = "[1,2]", .a = 8, .c = 1), S(OP_BUILD_UUID, .json = NULL, .a = 8),
    S(OP_BUILD_UUID, .json = "{}", .a = 8), S(OP_BUILD_UUID, .json = "[]", .a = 8),
    S(OP_BUILD_UUID, .json = "[1,2,171,255,0,16,32,48]", .a = 64, .b = 1),
    /* the capture kinds, layer and stage */
    S(OP_PREFIX, .a = 0), S(OP_PREFIX, .a = 1), S(OP_PREFIX, .a = 2), S(OP_PREFIX, .a = 3), S(OP_PREFIX, .a = 4),
    S(OP_PREFIX, .a = 5), S(OP_PREFIX, .a = 6), S(OP_PREFIX, .a = 7), S(OP_PREFIX, .a = -1),
    S(OP_UPDATE_LAYER, PRE(.preNumber = 5, .preLayer = 3, .preCaptureTime = 9), .number = 5),
    S(OP_UPDATE_LAYER, .number = 6), S(OP_UPDATE_LAYER, .number = 6, .layer = 7),
    S(OP_UPDATE_LAYER, .number = 6, .layer = 0x80000000u), S(OP_UPDATE_LAYER, .number = 6, .layer = 0),
    S(OP_CAPTURE_LAYER, PRE(.preNumber = 1, .preLayer = 4), .number = 1, .a = 3),
    S(OP_CAPTURE_LAYER, PRE(.preNumber = 1, .preLayer = 4), .number = 1, .a = 4),
    S(OP_CAPTURE_LAYER, PRE(.preNumber = 1, .preLayer = 4), .number = 1, .a = 6),
    S(OP_CAPTURE_LAYER, PRE(.preNumber = 1, .preLayer = 4), .number = 1, .a = 1),
    S(OP_CAPTURE_LAYER, PRE(.preNumber = 1, .preLayer = 4), .number = 1, .a = 5),
    S(OP_CAPTURE_LAYER, PRE(.preNumber = 1, .preLayer = 4), .number = 1, .a = 3, .layer = 2),
    S(OP_CAPTURE_LAYER, PRE(.preNumber = 1, .preLayer = 0), .number = 1, .a = 3),
    S(OP_CAPTURE_LAYER, PRE(.preNumber = 1, .preLayer = 4), .number = 2, .a = 3),
    S(OP_CAPTURE_STAGE, PRE(.preNumber = 1, .preLayer = 0), .number = 1, .a = 0),
    S(OP_CAPTURE_STAGE, .number = 1, .a = 1), S(OP_CAPTURE_STAGE, .number = 1, .a = 1, .layer = 3),
    S(OP_CAPTURE_STAGE, .number = 1, .a = 2), S(OP_CAPTURE_STAGE, .number = 1, .a = 3),
    S(OP_CAPTURE_STAGE, .number = 1, .a = 4), S(OP_CAPTURE_STAGE, .number = 1, .a = 5),
    S(OP_CAPTURE_STAGE, .number = 1, .a = 6), S(OP_CAPTURE_STAGE, .number = 1, .a = 7),
    S(OP_CAPTURE_STAGE, .number = 1, .a = -2),
    S(OP_KEY610_DATA, PRE(.preNumber = 12, .preLayer = 5), .a = 0, .text = "p.jpg", .number = 12, .startWay = 3,
      .cloud = "C1", .gcode = "G1"),
    S(OP_KEY610_DATA, .a = 1, .text = "p.jpg", .number = 12, .startWay = 4, .cloud = "C1"),
    S(OP_KEY610_DATA, .a = 2, .text = "p.jpg", .number = 12, .startWay = 1, .cloud = "C1", .gcode = "G1"),
    S(OP_KEY610_DATA, .a = 3, .text = "p.jpg", .number = 12, .startWay = 3, .layer = 9),
    S(OP_KEY610_DATA, .a = 4, .text = "p.jpg", .number = 12, .startWay = 5, .cloud = "C1"),
    S(OP_KEY610_DATA, .a = 5, .text = "p.jpg", .number = 12),
    S(OP_KEY610_DATA, .a = 6, .text = "p.jpg", .number = 13, .gcode = "G2"),
    S(OP_KEY610_DATA, .a = 9, .text = "q.jpg", .number = 13),
    S(OP_CAPTURE_THREAD, PRE(.preRunning = true), .a = 2, .photo = "p.jpg", .number = 3),
    S(OP_CAPTURE_THREAD, PRE(.preRunning = true), .a = 5, .photo = NULL, .number = 3),
    /* the material reads */
    S(OP_GET_USED, .text = "T1A", .used = USED), S(OP_GET_USED, .text = "T1B", .used = USED),
    S(OP_GET_USED, .text = "T1C", .used = USED), S(OP_GET_USED, .text = "T1D", .used = USED),
    S(OP_GET_USED, .text = "T2D", .used = USED), S(OP_GET_USED, .text = "T2A", .used = USED),
    S(OP_GET_USED, .text = "T1A", .used = "{}"),
    S(OP_GET_USED, .text = "T1A", .used = NULL), S(OP_GET_USED, .text = NULL, .used = USED),
    S(OP_GET_COLOR_ID, .text = "T1", .text2 = "A", .map = MAP, .used = USED, .total = 0.5),
    S(OP_GET_COLOR_ID, .text = "T1", .text2 = "B", .map = MAP, .used = USED, .total = 0.25),
    S(OP_GET_COLOR_ID, .text = "T1", .text2 = "C", .map = MAP, .used = USED),
    S(OP_GET_COLOR_ID, .text = "T12", .text2 = "A", .map = MAP, .used = USED),
    S(OP_GET_COLOR_ID, .text = "T1", .text2 = "AB", .map = MAP, .used = USED),
    S(OP_GET_COLOR_ID, .text = "T1", .text2 = "A", .map = NULL, .used = USED),
    S(OP_GET_COLOR_ID, .text = "T1", .text2 = "A", .map = "[]", .used = USED),
    S(OP_BOX_MATERIALS, .json = BOXES, .map = MAP, .used = USED), S(OP_BOX_MATERIALS, .json = NULL, .map = MAP),
    S(OP_BOX_MATERIALS, .json = "{}", .map = MAP), S(OP_BOX_MATERIALS, .json = BOXES, .map = NULL, .used = USED),
    S(OP_RACK_MATERIALS, .json = RACK), S(OP_RACK_MATERIALS, .json = NULL), S(OP_RACK_MATERIALS, .json = "{}"),
    S(OP_GET_TNN, PRE(.preTnn = "{\"old\":1}"), .box = BOX_ON), S(OP_GET_TNN, .box = NULL),
    S(OP_GET_TNN, PRE(.preTnn = MAP), .box = "{\"Material\":{}}"), S(OP_GET_TNN, .box = "{}"),
    S(OP_GET_TNN, .box = "{\"Material\":{\"tnn_map\":[1]}}"),
    S(OP_MATERIALS, PRE(.preTnn = MAP), .used = USED, .box = BOX_ON),
    S(OP_MATERIALS, PRE(.preTnn = MAP), .used = USED, .box = BOX_FILE("\"connect\"", "0")),
    S(OP_MATERIALS, PRE(.preTnn = MAP), .used = USED, .box = BOX_FILE("\"disconnect\"", "1")),
    S(OP_MATERIALS, PRE(.preTnn = MAP), .used = USED, .box = BOX_FILE("\"connect\"", "\"1\"")),
    S(OP_MATERIALS, PRE(.preTnn = MAP), .used = USED, .box = BOX_FILE("5", "1")),
    S(OP_MATERIALS, PRE(.preTnn = MAP), .used = USED, .box = BOX_FILE("\"connect\"", "2")),
    S(OP_MATERIALS, .used = USED, .box = "{\"rackMaterial\":" RACK "}"), S(OP_MATERIALS, .box = NULL),
    S(OP_MATERIALS, .box = "{\"Material\":{\"enable\":0}}"),
    S(OP_START_WAY, .startWay = 0), S(OP_START_WAY, .startWay = 1), S(OP_START_WAY, .startWay = 2),
    S(OP_START_WAY, .startWay = 3), S(OP_START_WAY, .startWay = 4), S(OP_START_WAY, .startWay = 5),
    S(OP_START_WAY, .startWay = 6), S(OP_START_WAY, .startWay = 7), S(OP_START_WAY, .startWay = 8),
    S(OP_KEY608_DATA, .number = 5),
    S(OP_KEY701_DATA, PRE(.preTnn = MAP, .preErrors = "[2798,3]"), .json = JOB, .box = BOX_ON, .startWay = 5,
      .number = 9),
    S(OP_KEY701_DATA, PRE(.preTnn = MAP), .json = JOB, .box = BOX_FILE("\"connect\"", "0"), .startWay = 7),
    S(OP_KEY701_DATA, .json = "{}", .box = NULL), S(OP_KEY701_DATA, .json = "{\"metadata\":{}}", .box = "{}"),
    S(OP_BOX_ENV, .json = "{\"temperature\":\"25\",\"dry_and_humidity\":40}"), S(OP_BOX_ENV, .json = NULL),
    S(OP_PERCENT, .percent = 50.0f), S(OP_PERCENT, .percent = 0.0f), S(OP_PERCENT, .percent = -1.0f),
    S(OP_PERCENT, .percent = 12345.5f),
    S(OP_KEY706_DATA, .box = BOX_ON, .temps = 3512, .fan = 10, .cutoff = 1, .pos = 100, .flow = 95.5, .layer = 7,
      .progress = 4567, .faultCode = 2798, .para = PARA),
    S(OP_KEY706_DATA, .box = BOX_ON, .temps = -150, .fan = -3, .pos = -7, .flow = -1, .progress = -99,
      .para = "{\"probed_matrix\":{}}"),
    S(OP_KEY706_DATA, .box = NULL, .para = ""), S(OP_KEY706_DATA, .box = "{\"Material\":{\"info\":{}}}", .para = "{x"),
    S(OP_KEY706_DATA, .box = "{}", .para = "{\"a\":1}"),
    S(OP_KEY705_DATA, .boxEnable = true, .number = 4), S(OP_KEY705_DATA, .number = 4),
    S(OP_KEY703_DATA, .a = 2798, .b = 3, .text = "motor fault", .number = 4),
    S(OP_BOX_STATUS, .json = BOXES), S(OP_BOX_STATUS, .json = NULL), S(OP_BOX_STATUS, .json = "{}"),
    S(OP_KEY707_DATA, .box = BOX_ON, .number = 8), S(OP_KEY707_DATA, .box = BOX_FILE("\"connect\"", "0")),
    S(OP_KEY707_DATA, .box = BOX_FILE("\"disconnect\"", "1")), S(OP_KEY707_DATA, .box = NULL),
    S(OP_KEY707_DATA, .box = "{}"),
    /* the reports and their state */
    S(OP_TAKE_KEY701, PRE(.preJob = JOB)), S(OP_TAKE_KEY701),
    S(OP_KEY608, .number = 3), S(OP_KEY608, .accessResult = -1), S(OP_KEY608, .recordFail = true),
    S(OP_KEY701_PROC, .json = JOB), S(OP_KEY701_PROC, .json = "{\"a\":1}"), S(OP_KEY701_PROC, .json = NULL),
    S(OP_KEY701_PROC, .json = JOB), S(OP_PRINT_END, .box = BOX_ON, .number = 21, .startWay = 2),
    S(OP_PRINT_END, .box = BOX_ON), S(OP_KEY701_PROC, .json = JOB), S(OP_PRINT_END, .recordFail = true),
    S(OP_SET_ERROR, PRE(.preErrors = "[]"), .a = 2798), S(OP_SET_ERROR, .a = 2798), S(OP_SET_ERROR, .a = 5),
    S(OP_SET_ERROR, .a = 0), S(OP_SET_ERROR, PRE(.preErrors = NULL), .a = 5),
    S(OP_SET_ERROR, PRE(.preErrors = NULL), .a = 0),
    S(OP_PRINT_START, PRE(.preErrors = "[1]", .preLayer = 3, .preCaptureTime = 4), .box = BOX_ON, .number = 77),
    S(OP_PRINT_START, .box = NULL, .number = 78, .recordFail = true),
    S(OP_ENV, PRE(.preEnvTime = 0), .now = 1000, .a = 600), S(OP_ENV, .now = 1500, .a = 600),
    S(OP_ENV, .now = 1600, .a = 600), S(OP_ENV, .now = 1600, .a = 0), S(OP_ENV, .now = 70000, .a = 600),
    S(OP_ENV, PRE(.preEnvTime = 2000), .now = 1000, .a = 600), S(OP_ENV, PRE(.preEnvTime = 2000), .now = 2600, .a = -1),
    S(OP_ENV, PRE(.preEnvTime = 2000), .now = 62000, .a = 60000), S(OP_ENV, PRE(.preEnvTime = 2000), .now = 62001),
    S(OP_ENV, PRE(.preEnvTime = 2000), .now = 2600, .a = 600, .recordFail = true),
    S(OP_KEY705, .number = 3), S(OP_KEY705, .recordFail = true),
    S(OP_KEY709, .json = "{\"k\":1}"), S(OP_KEY709, .json = NULL), S(OP_KEY709, .json = "[2]", .recordFail = true),
    S(OP_KEY710, .json = "{\"unpacked\":[1,2,255,300],\"x\":1}"), S(OP_KEY710, .json = "{\"unpacked\":\"no\"}"),
    S(OP_KEY710, .json = "{}"), S(OP_KEY710, .json = NULL), S(OP_KEY710, .json = "{\"unpacked\":[]}"),
    S(OP_MOTOR_ERROR, .a = 2798, .text = "[\"x\"]", .text2 = "motor_err_detail_data"),
    S(OP_MOTOR_ERROR, .a = 2798, .b = 9, .text = "[\"y\"]", .text2 = "motor_err_detail_data"),
    S(OP_MOTOR_ERROR, .a = 1, .text = "[\"z\",\"x\"]", .text2 = "motor_cut_detail_data"),
    S(OP_MOTOR_ERROR, .a = 2, .text = "[\"z1\"]", .text2 = "m"), S(OP_MOTOR_ERROR, .a = 3, .text = "[\"w\"]", .text2 = "m"),
    S(OP_MOTOR_ERROR, .a = 4, .text = "[]", .text2 = "m"), S(OP_MOTOR_ERROR, .a = 5, .text = "[1]", .text2 = "m"),
    S(OP_MOTOR_ERROR, .a = 6, .text = "{}", .text2 = "m"), S(OP_MOTOR_ERROR, .a = 7, .text = "bad", .text2 = "m"),
    S(OP_MOTOR_ERROR, .a = 8, .text = NULL, .text2 = "m"),
    S(OP_CLEAR_MOTOR, PRE(.preUuid = "{\"x\":\"AB\"}", .preModify = "{}")), S(OP_CLEAR_MOTOR), S(OP_CLEAR_MERGE),
    S(OP_REQ_PARAM), S(OP_REQ_UUID),
    S(OP_MERGE, PRE(.preUuid = "{\"x\":\"0102\",\"y\":\"\",\"e\":5,\"q\":\"0A\"}", .preModify = PARAMS)),
    S(OP_MERGE, PRE(.preUuid = "{\"z\":\"01\"}", .preModify = PARAMS)), S(OP_MERGE, PRE(.preModify = PARAMS)),
    S(OP_MERGE, PRE(.preUuid = "{}")), S(OP_MERGE, PRE(.preUuid = "[1]", .preModify = "{}")),
    S(OP_MERGE, PRE(.preUuid = "{}", .preModify = "[1]")),
    S(OP_MERGE, PRE(.preUuid = "{\"x\":\"0102\"}", .preModify = PARAMS), .recordFail = true),
    S(OP_KEY713, .pre = true, .json = UUIDS), S(OP_KEY713, .json = PARAMS), S(OP_KEY713, .json = PARAMS),
    S(OP_KEY713, .json = UUIDS), S(OP_KEY713, .json = NULL), S(OP_KEY713, .json = "[1]"),
    S(OP_KEY713, .json = "{\"dev_uuid\":[1]}"), S(OP_KEY713, .json = "{\"dev_uuid\":{\"x\":[1]}}"),
    S(OP_KEY703, .a = 2798, .b = 2, .text = "msg", .number = 5), S(OP_KEY703, .a = -1, .b = 0, .text = ""),
    S(OP_KEY703, .a = 3, .b = 1, .text = "m", .recordFail = true),
    S(OP_PRINT_FINISH, .box = BOX_ON, .number = 6), S(OP_PRINT_FINISH, .box = NULL),
    S(OP_PRINT_FINISH, .box = BOX_ON, .recordFail = true),
    S(OP_CAPTURE, PRE(.preNumber = 5), .a = 2, .number = 5, .now = 100, .photo = "p.jpg"),
    S(OP_CAPTURE, PRE(.preNumber = 5), .a = 2, .number = 5, .now = 305, .photo = "p.jpg"),
    S(OP_CAPTURE, PRE(.preNumber = 5, .preCaptureTime = 1000), .a = 2, .number = 5, .now = 1299, .photo = "p.jpg"),
    S(OP_CAPTURE, PRE(.preNumber = 5, .preCaptureTime = 1000), .a = 2, .number = 5, .now = 1300, .photo = "p.jpg"),
    S(OP_CAPTURE, PRE(.preNumber = 0), .a = 2, .number = 0, .now = 5000, .photo = "p.jpg"),
    S(OP_CAPTURE, PRE(.preNumber = 5, .preRunning = true), .a = 0, .number = 5, .now = 7000, .photo = "p.jpg"),
    S(OP_CAPTURE, PRE(.preNumber = 5), .a = 0, .number = 5, .now = 7000, .photo = "p.jpg", .layer = 4),
    S(OP_CAPTURE, PRE(.preNumber = 5), .a = 6, .number = 5, .now = 7000, .photo = "p.jpg"),
    S(OP_CAPTURE, PRE(.preNumber = 5), .a = 3, .number = 5, .now = 7000, .photo = NULL),
    S(OP_CAPTURE, PRE(.preNumber = 5), .a = 2, .number = 5, .now = 7000, .createFail = true),
    S(OP_CAPTURE, PRE(.preNumber = 4), .a = 1, .number = 5, .now = 7000, .photo = "p.jpg", .layer = 2),
    /* no test file, or jobs not an array, crashes stock and ours alike (json-c reads a NULL array): not replayed */
    S(OP_FROM_TEST, .pre = true, .record = "{\"data\":{\"jobs\":[" JOB "]}}", .box = BOX_ON, .number = 2),
    S(OP_FROM_TEST, .record = "{\"data\":{\"jobs\":[]}}"),
    S(OP_FROM_FILE, .record = JOB, .box = BOX_ON, .number = 2), S(OP_FROM_FILE, .record = NULL),
    S(OP_KEY714_DATA, .a = 2, .b = 4, .c = 1), S(OP_KEY714_DATA, .a = -1, .b = 0, .c = 0),
    S(OP_KEY714_DATA, .a = 3, .b = 7, .c = 5), S(OP_SEND_KEY714, .a = 2, .b = 4, .c = 1),
    S(OP_SEND_KEY714, .a = 0, .b = 1, .c = 0),
    /* the unit log's call comes last */
    S(OP_MOTOR_ERROR, .a = 2798, .text = "[ \"e\" ]", .text2 = "motor_err_detail_data"),
};

__attribute__((constructor)) static void replay(void)
{
    static const struct {
        uintptr_t entry;
        void *to;
    } patches[] = {
        {0x31120, (void *)SaveFileGetSystemConfig},
        {0x3eb34, (void *)ShareStateGetUpdataPara},
        {0x3ec2c, (void *)ShareStateGetDeviceState},
        {0x403b8, (void *)ShareStateGetPrintInfo},
        {0x4ee00, (void *)DataTrackingPrintControlStart},
        {0x9eb80, (void *)MaterialDetectGetBoxEnable},
        {0xa9e0c, (void *)PrintControlQueueRequest},
        {0xaf888, (void *)DataTrackingFieldOrZero},
        {0xaf8ec, (void *)DataTrackingFieldOrEmpty},
        {0xaf954, (void *)DataTrackingPrintId},
        {0xafa34, (void *)DataTrackingNewRecord},
        {0xafcbc, (void *)DataTrackingPutFile},
        {0xafde0, (void *)DataTrackingPut},
        {0x1a5074, (void *)FileManagerGetMaterialBoxInfoPath},
        {0x1a5224, (void *)FileManagerGetConfigPrinterInfoPath},
        {0x1a5230, (void *)FileManagerGetGuiConfigPath},
        {0x1ad730, (void *)CommonCameraCapture},
    };
    size_t count = sizeof(script) / sizeof(script[0]);

    for (size_t i = 0; i < sizeof(patches) / sizeof(patches[0]); i++)
        redirect(patches[i].entry, patches[i].to);
    for (size_t i = 0; i < count; i++)
        step(i, &script[i], i + 1 == count ? UNIT_LINE : NULL);
    report("TOTAL %d MISMATCH %d\n", steps, mismatches);
    fflush(stdout);
    _exit(mismatches != 0);
}
