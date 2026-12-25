/* Replay of UpgradeManager.c: preloaded into stock master-server under qemu-arm, this constructor runs stock's
 * UpgradeManager (0x11c904, 0x11c9a0, 0x11ca54) and ours per scenario, each side in its own forked child, on scripted
 * queues, files, U disk listings and stock state, compares the two traces and exits before main. Shell commands, file
 * writes, removals and copies are recorded and never run; every trace ends with their counts. */
#define _GNU_SOURCE
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <json-c/json.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/msg.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "CopyFile.h"
#include "DataTrackingActivation.h"
#include "DataTrackingFirmware.h"
#include "FileManager.h"
#include "MasterServer.pb-c.h"
#include "MsgFrame.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "UpgradeManager.h"
#include "logc.h"

#define STOCK(type, address) ((type)(uintptr_t)(address))

typedef ManagerHandle *(*InitFn)(void *arg);
typedef int (*SendFn)(void *msg, size_t size);
typedef int (*CreateFn)(pthread_t *thread, const pthread_attr_t *attr, void *(*start)(void *), void *arg);

static const InitFn stockInit = STOCK(InitFn, 0x11c904);
static const SendFn stockPost = STOCK(SendFn, 0x11c9a0);
static const SendFn stockSend = STOCK(SendFn, 0x11ca54);

typedef struct {
    uint8_t data[1024];
    size_t len;
} Buf;

typedef struct {
    int cmd;
    int origin;
    const Buf *payload;
    long size; /* msgrcv's return when not 0; else 0x10 + the payload */
    int err;
} Frame;

typedef struct {
    const char *path;
    const char *text; /* json_object_from_file parses it; NULL: the file exists but does not parse */
} File;

typedef struct {
    const char *name;
    int ids[2];
    int getErr;
    int createErr;
    const Frame *drain;
    int nDrain;
    const Frame *loop;
    int nLoop;
    int klipperReady;
    int printing;
    const char *sysVersion;
    const char *stVersion;
    int model;
    const char *modelStr;
    int screensaver;
    const File *files;
    int nFiles;
    int statFails;
    int shmStatus;
    int shellOk;
    int writeFails;
    int removeFails;
    int readyAfter;
    unsigned int handles; /* bit n: the handle of origin 11 + n is set */
    int sendRet;
    const char *hardware; /* hwVersion and hw1Version when set */
} Scenario;

static Buf hello, world, garbage, localAll, localSystem, localUnknown, mcuTwo, mcuEmpty, startOta, startSd, startNone,
    resultAll, resultPartial, mcuHigh;

static const char *const udisk[] = {
    "CR0CN240110C10_R_202609191409_ota_img_V1.1.7.0.img",
    "CR0CN240110C10_ota_img_V1.1.8.3.img",
    "CR0CN240110C10_ota_img_V1.1.8.1.img",
    ".CR0CN240110C10_ota_img_V9.9.9.9.img",
    "CR0CN240110C10_noversion.img",
    "CR0CN240110C10_HW1_ota_img_V1.0.5.bin",
    "CR0CN240110C10_HW1_ota_img_V1.0.1.bin",
    ".CR0CN240110C10_HW1_ota_img_V9.9.9.bin",
    "cfs0_050_G32-cfs0_000_150.bin",
    "cfs0_050_G32-cfs0_000_160.bin",
    "cfs0_050_G32-cfs0_bad.bin",
    "cfs0_050_G30-cfs0_000_120.bin",
    "noz0_130_G30_ota_img_V2.0.1.bin",
    "readme.txt",
};

static const char boxShm[] = "{\"Material\":{\"info\":[{\"boxID\":\"T2\",\"uuid\":[9,9]},"
                             "{\"boxID\":\"T1\",\"uuid\":[1,2,171]},{\"boxID\":\"T1\",\"uuid\":[]},"
                             "{\"boxID\":\"T3\",\"uuid\":[]},{\"boxID\":\"T4\",\"uuid\":[7,7]}]}}";

static const File udiskFiles[] = {
    {"/mnt/exUDISK", ""},
    {"/mnt/UDISK/creality/upgrade/", ""},
    {"/tmp/.485_mcu_version", "{\"CFSs\":[{\"uuid\":\"07 07\",\"version\":\"cfs0_050_G99-cfs0_000_100\"},"
                              "{\"uuid\":\"09 09\",\"version\":\"cfs0_050_G30-cfs0_000_130\"},"
                              "{\"uuid\":\"01 02 ab\",\"version\":\"cfs0_050_G32-cfs0_000_153\"}]}"},
};
static const File restartFull[] = {
    {"/mnt/UDISK/creality/upgrade/upgrade_info.json",
     "{\"upgrade\":1,\"ota\":1,\"dark\":0,\"sysVersion\":\"1.3.2.10\",\"start_ts\":5}"},
    {"/etc/sysConfig/defData/material", "{\"result\":{\"version\":\"7\"}}"},
    {"/mnt/UDISK/creality/userdata/box/material_database.json", "{\"result\":{\"version\":\"5\"}}"},
};
static const File restartOther[] = {
    {"/mnt/UDISK/creality/upgrade/upgrade_info.json", "{\"upgrade\":\"x\",\"ota\":\"y\",\"dark\":2,\"sysVersion\":\"1.1.0\"}"},
    {"/mnt/UDISK/creality/userdata/box/material_database.json", "{\"result\":{\"version\":\"5\"}}"},
};
static const File restartMaterial[] = {
    {"/mnt/UDISK/creality/upgrade/upgrade_info.json", "{\"sysVersion\":\"1.3.3.40\"}"},
    {"/etc/sysConfig/defData/material", "{\"result\":{\"version\":\"9\"}}"},
    {"/mnt/UDISK/creality/userdata/box/material_database.json", "{\"other\":1}"},
};
static const File restartBroken[] = {{"/mnt/UDISK/creality/upgrade/upgrade_info.json", NULL}};
static const File restartArray[] = {{"/mnt/UDISK/creality/upgrade/upgrade_info.json", "[1,2]"}};
static const File restartNoVersion[] = {{"/mnt/UDISK/creality/upgrade/upgrade_info.json", "{\"upgrade\":0}"}};

static const Frame drainTwo[] = {{5000, 18, &world, 0, 0}, {0x641, 22, &hello, 0, 0}};
static const Frame dialogues[] = {
    {0x641, 22, &hello, 0, 0}, {5000, 18, &world, 0, 0}, {0x641, 22, &garbage, 0, 0}, {5000, 22, &garbage, 0, 0},
    {0x644, 22, NULL, 0, 0}, {0x1389, 22, NULL, 0, 0}, {0x1391, 20, NULL, 0, 0}, {0x1391, 20, NULL, 0, 0},
    {0x138a, 20, NULL, 0, 0}, {0x17c7, 20, NULL, 0, 0}, {0x213a, 20, NULL, 0, 0}, {0x139f, 20, NULL, 0, 0},
    {0x1234, 20, NULL, 0, 0}, {0, 0, NULL, -2, 0}, {0, 0, NULL, -1, EINTR},
};
static const Frame bareHello[] = {{0x644, 22, NULL, 0, 0}};
static const Frame askMcu[] = {{0x1391, 20, NULL, 0, 0}};
static const Frame localFrames[] = {
    {0x196c, 18, &localAll, 0, 0}, {0x196c, 22, &localSystem, 0, 0}, {0x196c, 11, &localSystem, 0, 0},
    {0x196c, 15, &localUnknown, 0, 0}, {0x196c, 18, &garbage, 0, 0},
};
static const Frame localSystemFrame[] = {{0x196c, 17, &localSystem, 0, 0}};
static const Frame localAllFrame[] = {{0x196c, 17, &localAll, 0, 0}};
static const Frame mcuHighFrame[] = {{0x1977, 20, &mcuHigh, 0, 0}};
static const Frame mcuFrames[] = {
    {0x1977, 20, &mcuTwo, 0, 0}, {0x1977, 20, &mcuTwo, 0, 0}, {0x1977, 20, &mcuEmpty, 0, 0},
    {0x1977, 20, &garbage, 0, 0},
};
static const Frame startOtaFrames[] = {{0x196e, 15, &startOta, 0, 0}, {0x196e, 15, &garbage, 0, 0}};
static const Frame startSdFrames[] = {{0x196e, 15, &startSd, 0, 0}, {0x196e, 15, &startNone, 0, 0}};
static const Frame resultAllFrames[] = {{0x643, 22, &resultAll, 0, 0}};
static const Frame resultPartialFrames[] = {{0x643, 22, &resultPartial, 0, 0}, {0x643, 22, &garbage, 0, 0}};

#define FILES(f) f, (int)(sizeof(f) / sizeof(f[0]))
#define FRAMES(f) f, (int)(sizeof(f) / sizeof(f[0]))
#define K2 "1.1.7.0", "1", 0x3f6, "GS-04"

static const Scenario scenarios[] = {
    {.name = "local info, other hardware", .ids = {101, 102}, .loop = localAllFrame, .nLoop = 1, .klipperReady = 1,
     .sysVersion = "1.1.7.0", .stVersion = "1", .model = 0x3f6, .modelStr = "GS-04", .files = udiskFiles, .nFiles = 3,
     .shmStatus = 1, .shellOk = 1, .handles = 0x7ff, .hardware = "CR0CN999"},
    {.name = "local info, no version", .ids = {101, 102}, .loop = localSystemFrame, .nLoop = 1, .klipperReady = 1,
     .sysVersion = "", .stVersion = "1", .model = 0x3f6, .modelStr = "GS-04", .files = udiskFiles, .nFiles = 3,
     .shmStatus = 1, .shellOk = 1, .handles = 0x7ff},
    {.name = "mcu version above the image", .ids = {101, 102}, .loop = mcuHighFrame, .nLoop = 1, .klipperReady = 1,
     .sysVersion = "1.1.7.0", .stVersion = "1", .model = 0x3fa, .modelStr = "", .files = udiskFiles, .nFiles = 3,
     .shmStatus = 1, .shellOk = 1, .handles = 0x7ff},
    {"thread start fails", {101, 102}, 0, EAGAIN, NULL, 0, NULL, 0, 1, 0, K2, 1, NULL, 0, 0, 1, 1, 0, 0, 0, 0x7ff, 0, NULL},
    {"queues fail", {-1, -1}, EACCES, 0, NULL, 0, FRAMES(bareHello), 1, 0, K2, 1, NULL, 0, 0, 1, 1, 0, 0, 0, 0x7ff, 0, NULL},
    {"dialogues", {101, 102}, 0, 0, FRAMES(drainTwo), FRAMES(dialogues), 1, 0, K2, 1, NULL, 0, 0, 1, 1, 0, 0, 0, 0x200,
     -1, NULL},
    {"mcu not ready", {101, 102}, 0, 0, NULL, 0, FRAMES(askMcu), 0, 0, K2, 1, NULL, 0, 0, 1, 1, 0, 0, 0, 0x7ff, 0, NULL},
    {"local info", {101, 102}, 0, 0, NULL, 0, FRAMES(localFrames), 1, 0, K2, 1, FILES(udiskFiles), 0, 1, 1, 0, 0, 0,
     0x7fe, 0, NULL},
    {"local info, lstat fails", {101, 102}, 0, 0, NULL, 0, FRAMES(localAllFrame), 1, 0, K2, 1, FILES(udiskFiles), 1,
     1, 1, 0, 0, 0, 0x7ff, 0, NULL},
    {"model 0x3eb, field 1", {101, 102}, 0, 0, NULL, 0, FRAMES(localSystemFrame), 1, 0, "1.3.4.0", "1", 0x3eb, "", 0,
     FILES(udiskFiles), 0, 1, 1, 0, 0, 0, 0x7ff, 0, NULL},
    {"model 0x3ec, field 0", {101, 102}, 0, 0, NULL, 0, FRAMES(localSystemFrame), 1, 0, "1.3.4.0", "0", 0x3ec, "", 0,
     FILES(udiskFiles), 0, 1, 1, 0, 0, 0, 0x7ff, 0, NULL},
    {"model 0x3f0", {101, 102}, 0, 0, NULL, 0, FRAMES(localSystemFrame), 1, 0, "1.1.9.0", "1", 0x3f0, "", 0,
     FILES(udiskFiles), 0, 1, 1, 0, 0, 0, 0x7ff, 0, NULL},
    {"model 0x3f7 Z2", {101, 102}, 0, 0, NULL, 0, FRAMES(localSystemFrame), 1, 0, "1.1.9.0", "1", 0x3f7, "Z2", 0,
     FILES(udiskFiles), 0, 1, 1, 0, 0, 0, 0x7ff, 0, NULL},
    {"model 0x3f7 other", {101, 102}, 0, 0, NULL, 0, FRAMES(localSystemFrame), 1, 0, "1.1.9.0", "1", 0x3f7, "Z1", 0,
     FILES(udiskFiles), 0, 1, 1, 0, 0, 0, 0x7ff, 0, NULL},
    {"model 0x3fa", {101, 102}, 0, 0, NULL, 0, FRAMES(localSystemFrame), 1, 0, "1.1.9.0", "1", 0x3fa, "", 0,
     FILES(udiskFiles), 0, 1, 1, 0, 0, 0, 0x7ff, 0, NULL},
    {"model 0x3ed", {101, 102}, 0, 0, NULL, 0, FRAMES(localSystemFrame), 1, 0, "1.1.9.0", "1", 0x3ed, "", 0,
     FILES(udiskFiles), 0, 1, 1, 0, 0, 0, 0x7ff, 0, NULL},
    {"no U disk", {101, 102}, 0, 0, NULL, 0, FRAMES(localSystemFrame), 1, 0, K2, 1, NULL, 0, 0, 1, 1, 0, 0, 0, 0x7ff, 0, NULL},
    {"mcu versions", {101, 102}, 0, 0, NULL, 0, FRAMES(mcuFrames), 1, 0, K2, 1, FILES(udiskFiles), 0, 1, 1, 0, 0, 0,
     0x7ff, 0, NULL},
    {"start, ota, printing", {101, 102}, 0, 0, NULL, 0, FRAMES(startOtaFrames), 0, 1, K2, 1, FILES(udiskFiles), 0, 1, 1,
     0, 0, 0, 0x7ff, 0, NULL},
    {"start, sd", {101, 102}, 0, 0, NULL, 0, FRAMES(startSdFrames), 1, 0, K2, 1, FILES(udiskFiles), 0, 0, 1, 0, 0, 0,
     0x7ff, 0, NULL},
    {"result, all done", {101, 102}, 0, 0, NULL, 0, FRAMES(resultAllFrames), 1, 0, K2, 1, NULL, 0, 0, 1, 0, 1, 1, 0,
     0x7ff, 0, NULL},
    {"result, partial", {101, 102}, 0, 0, NULL, 0, FRAMES(resultPartialFrames), 1, 0, K2, 1, FILES(udiskFiles), 0, 1, 1,
     0, 0, 0, 0x77f, 0, NULL},
    {"restart, full", {101, 102}, 0, 0, NULL, 0, NULL, 0, 1, 0, "1.3.3.5", "1", 0x3f7, "Z2", 0, FILES(restartFull), 0, 1,
     1, 0, 0, 2, 0x7ff, 0, NULL},
    {"restart, other types", {101, 102}, 0, 0, NULL, 0, NULL, 0, 1, 0, "1.1.7.0", "1", 0x3f5, "", 30,
     FILES(restartOther), 0, 1, 0, 0, 0, 0, 0x7ff, 0, NULL},
    {"restart, material", {101, 102}, 0, 0, NULL, 0, NULL, 0, 1, 0, "1.3.3.40", "1", 0x3f6, "", 30,
     FILES(restartMaterial), 0, 1, 1, 0, 1, 0, 0x0ff, 0, NULL},
    {"restart, broken file", {101, 102}, 0, 0, NULL, 0, NULL, 0, 1, 0, K2, 1, FILES(restartBroken), 0, 1, 1, 0, 0, 0,
     0x7ff, 0, NULL},
    {"restart, array", {101, 102}, 0, 0, NULL, 0, NULL, 0, 1, 0, K2, 1, FILES(restartArray), 0, 1, 1, 0, 1, 0, 0x7ff, 0, NULL},
    {"restart, no sysVersion", {101, 102}, 0, 0, NULL, 0, NULL, 0, 1, 0, K2, 1, FILES(restartNoVersion), 0, 1, 1, 0, 0,
     0, 0x7ff, 0, NULL},
};

static const Scenario *current;
static int traceFd = -1;
static int outside;
static int drainIndex, loopIndex, getIndex, readyCalls, sendRet;
static int notRunSystem, notRunPopen, notRunRemove, notRunUnlink, notRunRename, notRunMkdir, notRunShell,
    notRunWrite, notRunCopy;
static pthread_mutex_t startGate = PTHREAD_MUTEX_INITIALIZER;
static void *(*threadStart)(void *);
static void *threadArg;

/* A harness step that fails inside a forked side names itself and exits HARNESS_FAILED, which the parent turns into
 * a failed run (exit 2): both sides failing alike must not read as a match. */
#define HARNESS_FAILED 125

static void sideFailed(const char *step)
{
    printf("ERROR %s\n", step);
    fflush(stdout);
    _exit(HARNESS_FAILED);
}

static void record(const char *format, ...)
{
    char line[16384];
    va_list ap;
    int n;

    va_start(ap, format);
    n = vsnprintf(line, sizeof(line) - 1, format, ap);
    va_end(ap);
    if (n < 0 || traceFd < 0)
        return;
    if ((size_t)n > sizeof(line) - 2)
        sideFailed("a trace line longer than its buffer");
    line[n++] = '\n';
    if (write(traceFd, line, (size_t)n) != n)
        sideFailed("the trace write");
}

static void hex(char *out, size_t size, const void *data, size_t len)
{
    const uint8_t *bytes = data;
    size_t i;

    out[0] = '\0';
    for (i = 0; i < len && 2 * i + 3 <= size; i++)
        snprintf(out + 2 * i, 3, "%02x", bytes[i]);
}

static void put(Buf *b, const void *data, size_t len)
{
    if (b->len + len > sizeof(b->data)) {
        printf("ERROR a test message is too long\n");
        fflush(stdout);
        _exit(2);
    }
    memcpy(b->data + b->len, data, len);
    b->len += len;
}

static void putVarint(Buf *b, uint32_t value)
{
    uint8_t byte;

    while (value >= 0x80) {
        byte = (uint8_t)(value | 0x80);
        put(b, &byte, 1);
        value >>= 7;
    }
    byte = (uint8_t)value;
    put(b, &byte, 1);
}

static void putInt(Buf *b, uint32_t field, uint32_t value)
{
    putVarint(b, field << 3);
    putVarint(b, value);
}

static void putBytes(Buf *b, uint32_t field, const void *data, size_t len)
{
    putVarint(b, field << 3 | 2);
    putVarint(b, (uint32_t)len);
    put(b, data, len);
}

static void putStr(Buf *b, uint32_t field, const char *text)
{
    putBytes(b, field, text, strlen(text));
}

static void putSub(Buf *b, uint32_t field, const Buf *sub)
{
    putBytes(b, field, sub->data, sub->len);
}

/* UpgradeInfo: 1 deviceType, 3 version, 4 name, 6 manual, 7 url, 10 state, 12 dark; NULL or -1 leaves one out. */
static void putInfo(Buf *list, uint32_t field, int type, const char *version, const char *name, const char *url,
                    int state, int dark)
{
    Buf info = {.len = 0};

    putInt(&info, 1, (uint32_t)type);
    if (version != NULL)
        putStr(&info, 3, version);
    if (name != NULL)
        putStr(&info, 4, name);
    if (url != NULL)
        putStr(&info, 7, url);
    if (state >= 0)
        putInt(&info, 10, (uint32_t)state);
    if (dark >= 0)
        putInt(&info, 12, (uint32_t)dark);
    putSub(list, field, &info);
}

static void putMcu(Buf *list, int type, const char *software, const char *hardware)
{
    Buf version = {.len = 0};

    putInt(&version, 1, (uint32_t)type);
    if (software != NULL)
        putStr(&version, 2, software);
    if (hardware != NULL)
        putStr(&version, 3, hardware);
    putSub(list, 1, &version);
}

static void buildMessages(void)
{
    static const uint8_t junk[] = {0xff, 0xff, 0xff};

    putStr(&hello, 1, "hello");
    putStr(&world, 1, "world");
    put(&garbage, junk, sizeof(junk));
    putInfo(&localAll, 2, 0, NULL, NULL, NULL, -1, -1);
    putInfo(&localAll, 2, 1, NULL, NULL, NULL, -1, -1);
    putInfo(&localAll, 2, 4, NULL, NULL, NULL, -1, -1);
    putInfo(&localAll, 2, 2, NULL, NULL, NULL, -1, -1);
    putInfo(&localAll, 2, 5, NULL, NULL, NULL, -1, -1);
    putInfo(&localAll, 2, 7, NULL, NULL, NULL, -1, -1);
    putInfo(&localSystem, 2, 0, NULL, NULL, NULL, -1, -1);
    putInfo(&localUnknown, 2, 6, NULL, NULL, NULL, -1, -1);
    putMcu(&mcuTwo, 2, "2.0.0", "noz0_130_G30");
    putMcu(&mcuTwo, 3, NULL, "noz0_130_G30");
    putMcu(&mcuHigh, 2, "9.0.0", "noz0_130_G30");
    putInfo(&startOta, 1, 0, "1.1.8.3", "CR0CN240110C10_ota_img_V1.1.8.3.img", NULL, -1, 1);
    putInfo(&startOta, 1, 4, NULL, "cfs.bin", NULL, -1, 0);
    putInfo(&startSd, 2, 4, "", "cfs0_050_G32-cfs0_000_160.bin", NULL, -1, -1);
    putInfo(&startSd, 2, 1, "1.0.5", "hw1.bin", NULL, -1, -1);
    putInfo(&startSd, 2, 0, "1.1.8.3", NULL, NULL, -1, -1);
    putInfo(&startSd, 2, 0, "1.1.8.4", NULL, NULL, -1, -1);
    putInfo(&resultAll, 2, 0, NULL, NULL, "http://x", 7, 1);
    putInfo(&resultAll, 2, 4, NULL, NULL, NULL, 9, -1);
    putInfo(&resultAll, 2, 1, NULL, NULL, NULL, 7, -1);
    putInfo(&resultAll, 2, 6, NULL, NULL, NULL, -1, -1);
    putInfo(&resultPartial, 2, 4, NULL, NULL, NULL, 3, -1);
    putInfo(&resultPartial, 2, 0, NULL, NULL, NULL, 7, -1);
    putInfo(&resultPartial, 2, 2, NULL, NULL, NULL, 7, -1);
}

static const File *findFile(const char *path)
{
    int i;

    for (i = 0; i < current->nFiles; i++)
        if (strcmp(current->files[i].path, path) == 0)
            return &current->files[i];
    return NULL;
}

/* 0x11bc68 logs three uint64_t values with %ld, which reads r3: stock's non-PIC code leaves the high word there, as
 * our -fno-pie build does (0x11c268 against ours), but this PIC build does not; these lines record the value passed. */
void logcImpl(int level, const char *location, const char *format, ...)
{
    char text[4096];
    va_list ap;

    va_start(ap, format);
    if (strstr(format, "VerInt = %ld") != NULL)
        snprintf(text, sizeof(text), "%s with 0x%016llx", format, va_arg(ap, unsigned long long));
    else
        vsnprintf(text, sizeof(text), format, ap);
    va_end(ap);
    record("log %d %s [%s]", level, location, text);
}

int msgget(key_t key, int flags)
{
    if (current == NULL)
        return STOCK(int (*)(key_t, int), dlsym(RTLD_NEXT, "msgget"))(key, flags);
    int id = current->ids[getIndex++ % 2];

    record("msgget key=0x%08x flags=0x%x -> %d", (unsigned int)key, (unsigned int)flags, id);
    if (id == -1)
        errno = current->getErr;
    return id;
}

ssize_t msgrcv(int id, void *buf, size_t size, long type, int flags)
{
    static const Frame drained = {0, 0, NULL, -1, ENOMSG};
    const Frame *frame;
    MsgFrame *out = buf;
    long ret;

    if (current == NULL)
        return STOCK(ssize_t(*)(int, void *, size_t, long, int), dlsym(RTLD_NEXT, "msgrcv"))(id, buf, size, type,
                                                                                         flags);
    if (flags & IPC_NOWAIT) {
        frame = drainIndex < current->nDrain ? &current->drain[drainIndex++] : &drained;
    } else if (loopIndex < current->nLoop) {
        frame = &current->loop[loopIndex++];
    } else {
        record("thread ends");
        pthread_exit(NULL);
    }
    ret = frame->size == -2 ? 0 : frame->size != 0 ? frame->size : 0x10 + (long)(frame->payload ? frame->payload->len : 0);
    record("msgrcv id=%d size=0x%zx type=%ld flags=0x%x -> %ld", id, size, type, (unsigned int)flags, ret);
    if (ret > 0) {
        out->mtype = 1;
        out->origin = frame->origin;
        out->cmd = frame->cmd;
        out->len = frame->payload ? (unsigned int)frame->payload->len : 0;
        if (frame->payload)
            memcpy(out->data, frame->payload->data, frame->payload->len);
    } else if (ret == -1) {
        errno = frame->err;
    }
    return ret;
}

static void recordFrame(const char *who, const void *msg, size_t size)
{
    const MsgFrame *frame = msg;
    char text[2 * MSG_FRAME_DATA + 1];
    size_t len = size > 0x10 ? size - 0x10 : 0;

    hex(text, sizeof(text), frame->data, len < MSG_FRAME_DATA ? len : MSG_FRAME_DATA);
    record("%s size=%zu head=%ld %d %d %u data=%s", who, size, frame->mtype, frame->origin, frame->cmd, frame->len,
           text);
}

int msgsnd(int id, const void *buf, size_t size, int flags)
{
    char who[64];

    if (current == NULL)
        return STOCK(int (*)(int, const void *, size_t, int), dlsym(RTLD_NEXT, "msgsnd"))(id, buf, size, flags);
    snprintf(who, sizeof(who), "msgsnd id=%d flags=0x%x -> %d", id, (unsigned int)flags, sendRet);
    recordFrame(who, buf, size);
    if (sendRet == -1)
        errno = EAGAIN;
    return sendRet;
}

#define HANDLE(name, origin)                                                                                       \
    static int send##name(void *msg, size_t size)                                                                   \
    {                                                                                                               \
        recordFrame("send " #name, msg, size);                                                                      \
        return 0;                                                                                                   \
    }                                                                                                               \
    static ManagerHandle fake##name = {0, send##name};
HANDLE(Wifi, 11)
HANDLE(Audio, 12)
HANDLE(Burn, 14)
HANDLE(App, 15)
HANDLE(Upgrade, 16)
HANDLE(Web, 17)
HANDLE(Display, 18)
HANDLE(Appointment, 19)
HANDLE(Controller, 20)
HANDLE(SysTransfer, 21)

int usleep(useconds_t usec)
{
    if (current == NULL)
        return STOCK(int (*)(useconds_t), dlsym(RTLD_NEXT, "usleep"))(usec);
    record("usleep %u", (unsigned int)usec);
    return 0;
}

int pthread_setname_np(pthread_t thread, const char *name)
{
    (void)thread;
    record("pthread_setname_np %s", name);
    return 0;
}

/* The thread waits until its creator has recorded the init's return, so that line and the thread's first calls keep
 * one order in both traces. */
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

    if (current == NULL)
        return real == NULL ? ENOSYS : real(thread, attr, start, arg);
    if (current->createErr != 0) {
        ret = current->createErr;
    } else {
        threadStart = start;
        threadArg = arg;
        ret = real == NULL ? ENOSYS : real(thread, attr, gatedStart, NULL);
    }
    record("pthread_create attr=%p arg=%p -> %d", (const void *)attr, arg, ret);
    return ret;
}

int access(const char *path, int mode)
{
    int (*real)(const char *, int);
    int ret;

    if (current == NULL) {
        real = (int (*)(const char *, int))dlsym(RTLD_NEXT, "access");
        return real == NULL ? -1 : real(path, mode);
    }
    ret = findFile(path) != NULL ? 0 : -1;
    record("access %s %d -> %d", path, mode, ret);
    if (ret == -1)
        errno = ENOENT;
    return ret;
}

struct json_object *json_object_from_file(const char *path)
{
    if (current == NULL)
        return STOCK(struct json_object * (*)(const char *), dlsym(RTLD_NEXT, "json_object_from_file"))(path);
    const File *file = findFile(path);

    record("json_object_from_file %s -> %s", path, file == NULL ? "missing" : file->text == NULL ? "broken" : "text");
    return file == NULL || file->text == NULL ? NULL : json_tokener_parse(file->text);
}

int json_object_to_file_ext(const char *path, struct json_object *obj, int flags)
{
    if (current == NULL) {
        outside++;
        errno = EPERM;
        return -1;
    }
    notRunWrite++;
    record("NOT RUN write %s flags=%d %s", path, flags, json_object_to_json_string_ext(obj, JSON_C_TO_STRING_PLAIN));
    return current->writeFails ? -1 : 0;
}

int remove(const char *path)
{
    if (current == NULL) {
        outside++;
        errno = EPERM;
        return -1;
    }
    notRunRemove++;
    record("NOT RUN remove %s", path);
    if (current->removeFails) {
        errno = ENOENT;
        return -1;
    }
    return 0;
}

int unlink(const char *path)
{
    if (current == NULL) {
        outside++;
        errno = EPERM;
        return -1;
    }
    notRunUnlink++;
    record("NOT RUN unlink %s", path);
    return 0;
}

int rename(const char *from, const char *to)
{
    if (current == NULL) {
        outside++;
        errno = EPERM;
        return -1;
    }
    notRunRename++;
    record("NOT RUN rename %s %s", from, to);
    return 0;
}

int mkdir(const char *path, mode_t mode)
{
    if (current == NULL) {
        outside++;
        errno = EPERM;
        return -1;
    }
    notRunMkdir++;
    record("NOT RUN mkdir %s %o", path, (unsigned int)mode);
    return 0;
}

int system(const char *command)
{
    if (current == NULL) {
        outside++;
        errno = EPERM;
        return -1;
    }
    notRunSystem++;
    record("NOT RUN system %s", command);
    return 0;
}

FILE *popen(const char *command, const char *type)
{
    if (current == NULL) {
        outside++;
        errno = EPERM;
        return NULL;
    }
    notRunPopen++;
    record("NOT RUN popen %s %s", command, type);
    errno = ENOSYS;
    return NULL;
}

int scandir(const char *dir, struct dirent ***list, int (*filter)(const struct dirent *),
            int (*compare)(const struct dirent **, const struct dirent **))
{
    struct dirent **entries = malloc(sizeof(udisk) / sizeof(udisk[0]) * sizeof(*entries));
    struct dirent *entry;
    size_t i;
    int n = 0;

    if (current == NULL) {
        free(entries);
        return STOCK(int (*)(const char *, struct dirent ***, int (*)(const struct dirent *),
                             int (*)(const struct dirent **, const struct dirent **)),
                     dlsym(RTLD_NEXT, "scandir"))(dir, list, filter, compare);
    }
    if (entries == NULL)
        sideFailed("the scandir stub's list");
    for (i = 0; i < sizeof(udisk) / sizeof(udisk[0]); i++) {
        entry = calloc(1, sizeof(*entry));
        if (entry == NULL)
            sideFailed("the scandir stub's entry");
        snprintf(entry->d_name, sizeof(entry->d_name), "%s", udisk[i]);
        if (filter == NULL || filter(entry))
            entries[n++] = entry;
        else
            free(entry);
    }
    if (compare != NULL)
        qsort(entries, (size_t)n, sizeof(*entries), (int (*)(const void *, const void *))compare);
    record("scandir %s -> %d", dir, n);
    *list = entries;
    return n;
}

/* A failing lstat leaves a fixed pattern in the buffer: stock then logs and stores st_size unread (CANDIDATE). */
int __lxstat(int version, const char *path, struct stat *buf)
{
    if (current == NULL || strncmp(path, "/mnt/", 5) != 0)
        return STOCK(int (*)(int, const char *, struct stat *), dlsym(RTLD_NEXT, "__lxstat"))(version, path, buf);
    record("lstat %d %s", version, path);
    if (current->statFails) {
        memset(buf, 0x5a, sizeof(*buf));
        errno = ENOENT;
        return -1;
    }
    memset(buf, 0, sizeof(*buf));
    buf->st_size = 145660416;
    return 0;
}

int __xstat(int version, const char *path, struct stat *buf)
{
    if (current == NULL || strncmp(path, "/mnt/", 5) != 0)
        return STOCK(int (*)(int, const char *, struct stat *), dlsym(RTLD_NEXT, "__xstat"))(version, path, buf);
    record("stat %d %s", version, path);
    return __lxstat(version, path, buf);
}

DeviceState ShareStateGetDeviceState(void)
{
    DeviceState state;

    memset(&state, 0, sizeof(state));
    state.klipperReady = current->klipperReady;
    state.devMode = current->printing;
    record("ShareStateGetDeviceState");
    return state;
}

void ShareStateSetDeviceStatus(int status)
{
    record("ShareStateSetDeviceStatus %d", status);
}

SystemConfig SaveFileGetSystemConfig(void)
{
    SystemConfig config;

    memset(&config, 0, sizeof(config));
    snprintf(config.sysVersion, sizeof(config.sysVersion), "%s", current->sysVersion);
    snprintf(config.fwVersion, sizeof(config.fwVersion), "%s", "1.0.2");
    snprintf(config.hwVersion, sizeof(config.hwVersion), "%s", current->hardware ? current->hardware : "CR0CN240110C10");
    snprintf(config.hw1Version, sizeof(config.hw1Version), "%s",
             current->hardware ? current->hardware : "CR0CN240110C10_HW1");
    snprintf(config.stVersion, sizeof(config.stVersion), "%s", current->stVersion);
    config.model = current->model;
    snprintf(config.modelStr, sizeof(config.modelStr), "%s", current->modelStr);
    config.screensaver = current->screensaver;
    record("SaveFileGetSystemConfig");
    return config;
}

static void recordMessage(const char *who, const ProtobufCMessage *message, uintptr_t descriptor, size_t size)
{
    char text[2 * 0x200 + 1];

    hex(text, sizeof(text), (const uint8_t *)message + sizeof(*message), size - sizeof(*message));
    record("%s descriptor %s fields=%s", who, (uintptr_t)message->descriptor == descriptor ? "stock's" : "other", text);
}

int SaveFileSetAiControlPrefer(AiControlPrefer *ai)
{
    recordMessage("SaveFileSetAiControlPrefer", &ai->base, 0x204888, sizeof(*ai));
    return 1;
}

int SaveFileUpdateSystemConfig(SystemConfigProto *config)
{
    recordMessage("SaveFileUpdateSystemConfig", &config->base, 0x204a8c, sizeof(*config));
    return 1;
}

bool SaveFileIsInitDone(void)
{
    int ready = readyCalls++ >= current->readyAfter;

    record("SaveFileIsInitDone -> %d", ready);
    return (bool)ready;
}

void DataTrackingActivationUpdateStart(const char *method)
{
    record("DataTrackingActivationUpdateStart %s", method);
}

void DataTrackingActivationUpdateResult(bool available)
{
    record("DataTrackingActivationUpdateResult %d", available);
}

void DataTrackingFirmwareStart(const char *method, bool manual, const char *currentVersion, const char *target)
{
    record("DataTrackingFirmwareStart %s %d %s %s", method, manual, currentVersion, target == NULL ? "(null)" : target);
}

void DataTrackingFirmwareAddFields(struct json_object *info)
{
    record("DataTrackingFirmwareAddFields %s", json_object_to_json_string_ext(info, JSON_C_TO_STRING_PLAIN));
}

void DataTrackingFirmwareResult(bool success, bool system)
{
    record("DataTrackingFirmwareResult %d %d", success, system);
}

void DataTrackingFirmwareAfterReboot(struct json_object *info)
{
    record("DataTrackingFirmwareAfterReboot %s", json_object_to_json_string_ext(info, JSON_C_TO_STRING_PLAIN));
}

int CopyFileWithProgress(const char *from, const char *to, void (*progress)(int percent, int arg), int arg)
{
    notRunCopy++;
    record("NOT RUN copy %s %s %d %d", from, to, progress != NULL, arg);
    return 0;
}

bool SystemCmdGetOutput(const char *cmd, char *out, int size)
{
    notRunShell++;
    record("NOT RUN shell %s size=%d", cmd, size);
    snprintf(out, (size_t)size, "%s", current->shellOk ? "" : "sh: failed");
    return (bool)current->shellOk;
}

SystemCmdShm SystemCmdShmOpen(const char *semName, const char *shmName, size_t size, char create)
{
    SystemCmdShm shm;

    memset(&shm, 0, sizeof(shm));
    shm.status = current->shmStatus;
    record("SystemCmdShmOpen %s %s %zu %d -> %d", semName, shmName, size, create, shm.status);
    return shm;
}

int SystemCmdShmRead(SystemCmdShm *shm, void *dst, int n)
{
    int len = (int)sizeof(boxShm) < n ? (int)sizeof(boxShm) : n;

    record("SystemCmdShmRead status=%d n=%d", shm->status, n);
    memcpy(dst, boxShm, (size_t)len);
    return len;
}

int SystemCmdShmClose(SystemCmdShm *shm)
{
    record("SystemCmdShmClose status=%d", shm->status);
    return 0;
}

int SystemCmdRegexMatch(const char *text, const char *pattern, SystemCmdMatch *matches, unsigned int max)
{
    return STOCK(int (*)(const char *, const char *, SystemCmdMatch *, unsigned int), 0x1a7af0)(text, pattern, matches,
                                                                                              max);
}

struct json_object *SystemCmdJsonGet(struct json_object *obj, const char *key, int type)
{
    return STOCK(struct json_object * (*)(struct json_object *, const char *, int), 0x1a8308)(obj, key, type);
}

uint64_t SystemCmdVersionToNumber(const char *version)
{
    return STOCK(uint64_t(*)(const char *), 0x1a8ca8)(version);
}

int SystemCmdVersionNewer(const char *currentVersion, const char *next)
{
    return STOCK(bool (*)(const char *, const char *), 0x1a8de4)(currentVersion, next);
}

#define GETTER(name, address)                                                                                      \
    char *name(void)                                                                                                \
    {                                                                                                               \
        return STOCK(char *(*)(void), address)();                                                                   \
    }
GETTER(FileManagerGetMntExUDISKPath, 0x1a5194)
GETTER(FileManagerGetUpgradePath, 0x1a4fcc)
GETTER(FileManagerGetUpgradeInfoPath, 0x1a4fd8)
GETTER(FileManagerGetSystemVersionPath, 0x1a4ea0)
GETTER(FileManagerGetCxswParamsPath, 0x1a4eb8)
GETTER(FileManagerGetLogConfigPath, 0x1a4f6c)
GETTER(FileManagerGetDeviceStructureConfigPath, 0x1a52e4)
GETTER(FileManagerGetPrintParaConfigPath, 0x1a52fc)
GETTER(FileManagerGetPrinterDataConfigPath, 0x1a5248)
GETTER(FileManagerGetPrinterCfgPath, 0x1a5254)
GETTER(FileManagerGetDefaultDefDataMaterialPath, 0x1a5398)
GETTER(FileManagerGetMaterialDatabasePath, 0x1a5098)
GETTER(FileManagerGetMaterialOptionPath, 0x1a53b0)
GETTER(FileManagerGetMaterialDryInfoPath, 0x1a53bc)
GETTER(FileManagerGetBoxUsrMaterialPath, 0x1a50b0)
GETTER(FileManagerGetLocalGcodePath, 0x1a5128)
GETTER(FileManagerGetUdiskGcodePath, 0x1a5158)
GETTER(FileManagerGetDotUdiskGcodePath, 0x1a5188)

ServerTest *server_test__unpack(ProtobufCAllocator *allocator, size_t len, const uint8_t *data)
{
    return STOCK(ServerTest * (*)(ProtobufCAllocator *, size_t, const uint8_t *), 0x1a9a84)(allocator, len, data);
}

void server_test__free_unpacked(ServerTest *message, ProtobufCAllocator *allocator)
{
    STOCK(void (*)(ServerTest *, ProtobufCAllocator *), 0x1a9a9c)(message, allocator);
}

ManagerTest *manager_test__unpack(ProtobufCAllocator *allocator, size_t len, const uint8_t *data)
{
    return STOCK(ManagerTest * (*)(ProtobufCAllocator *, size_t, const uint8_t *), 0x2aba8)(allocator, len, data);
}

void manager_test__free_unpacked(ManagerTest *message, ProtobufCAllocator *allocator)
{
    STOCK(void (*)(ManagerTest *, ProtobufCAllocator *), 0x2abe8)(message, allocator);
}

CurMcuVersionList *cur_mcu_version_list__unpack(ProtobufCAllocator *allocator, size_t len, const uint8_t *data)
{
    return STOCK(CurMcuVersionList * (*)(ProtobufCAllocator *, size_t, const uint8_t *), 0x2bc60)(allocator, len, data);
}

void cur_mcu_version_list__free_unpacked(CurMcuVersionList *message, ProtobufCAllocator *allocator)
{
    STOCK(void (*)(CurMcuVersionList *, ProtobufCAllocator *), 0x2bca0)(message, allocator);
}

void upgrade_info__init(UpgradeInfo *message)
{
    STOCK(void (*)(UpgradeInfo *), 0x1a962c)(message);
}

size_t upgrade_info_list__pack(const UpgradeInfoList *message, uint8_t *out)
{
    return STOCK(size_t(*)(const UpgradeInfoList *, uint8_t *), 0x1ab880)(message, out);
}

UpgradeInfoList *upgrade_info_list__unpack(ProtobufCAllocator *allocator, size_t len, const uint8_t *data)
{
    return STOCK(UpgradeInfoList * (*)(ProtobufCAllocator *, size_t, const uint8_t *), 0x1ab8f0)(allocator, len, data);
}

void upgrade_info_list__free_unpacked(UpgradeInfoList *message, ProtobufCAllocator *allocator)
{
    STOCK(void (*)(UpgradeInfoList *, ProtobufCAllocator *), 0x1ab908)(message, allocator);
}

size_t upgrade_reboot_sync__pack(const UpgradeRebootSync *message, uint8_t *out)
{
    return STOCK(size_t(*)(const UpgradeRebootSync *, uint8_t *), 0x1acd40)(message, out);
}

typedef struct {
    uintptr_t address;
    void *stub;
} Patch;

static const Patch patches[] = {
    {0x3ec2c, (void *)ShareStateGetDeviceState}, {0x3eec0, (void *)ShareStateSetDeviceStatus},
    {0x31120, (void *)SaveFileGetSystemConfig},  {0x36ad0, (void *)SaveFileSetAiControlPrefer},
    {0x31240, (void *)SaveFileUpdateSystemConfig}, {0x2c9bc, (void *)SaveFileIsInitDone},
    {0x539e8, (void *)DataTrackingActivationUpdateStart},             {0x53a88, (void *)DataTrackingActivationUpdateResult},
    {0xaee74, (void *)DataTrackingFirmwareStart},             {0xaefec, (void *)DataTrackingFirmwareAddFields},
    {0xaf17c, (void *)DataTrackingFirmwareResult},             {0xaf2e0, (void *)DataTrackingFirmwareAfterReboot},
    {0x1a6b40, (void *)CopyFileWithProgress},    {0x1a7fac, (void *)SystemCmdGetOutput},
    {0x1a8484, (void *)SystemCmdShmOpen},        {0x1a8624, (void *)SystemCmdShmClose},
    {0x1a8754, (void *)SystemCmdShmRead},
};

/* Stock's internal calls to these units cannot be interposed: each entry becomes `ldr pc, [pc, #-4]; .word stub`. */
static void patchAll(void)
{
    long page = sysconf(_SC_PAGESIZE);
    size_t i;

    for (i = 0; i < sizeof(patches) / sizeof(patches[0]); i++) {
        uintptr_t address = patches[i].address;
        uintptr_t start = address & ~(uintptr_t)(page - 1);
        size_t span = address + 8 > start + (uintptr_t)page ? 2 * (size_t)page : (size_t)page;
        uint32_t jump[2] = {0xe51ff004, (uint32_t)(uintptr_t)patches[i].stub};

        if (mprotect((void *)start, span, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
            printf("ERROR an entry could not be made writable\n");
            _exit(2);
        }
        memcpy((void *)address, jump, sizeof(jump));
        __builtin___clear_cache((char *)address, (char *)address + sizeof(jump));
        if (mprotect((void *)start, span, PROT_READ | PROT_EXEC) != 0) {
            printf("ERROR an entry could not be sealed\n");
            _exit(2);
        }
    }
}

static void setHandles(void)
{
    ManagerHandle *fakes[] = {&fakeWifi, &fakeAudio, NULL, &fakeBurn, &fakeApp, &fakeUpgrade,
                              &fakeWeb, &fakeDisplay, &fakeAppointment, &fakeController, &fakeSysTransfer};
    ManagerHandle **slots[] = {&mainWifiHandle, &mainAudioHandle, NULL, &mainBurnHandle, &mainAppHandle,
                               &mainUpgradeHandle, &mainWebHandle, &mainDisplayHandle, &mainAppointmentHandle,
                               &mainControllerHandle, &mainSysTransferHandle};
    size_t i;

    for (i = 0; i < sizeof(slots) / sizeof(slots[0]); i++)
        if (slots[i] != NULL)
            *slots[i] = current->handles & (1u << i) ? fakes[i] : NULL;
}

static void runSide(int ours)
{
    ManagerHandle *handle;
    SendFn post = ours ? UpgradeManagerPost : stockPost;
    SendFn send = ours ? UpgradeManagerSendToServer : stockSend;
    unsigned int frame[4] = {1, 16, 0x645, 0};

    setHandles();
    sendRet = current->sendRet;
    pthread_mutex_lock(&startGate);
    handle = ours ? UpgradeManagerInit(NULL) : stockInit(NULL);
    record("init returns %s, send %s", handle ? "a handle" : "NULL", handle && handle->send == post ? "set" : "unset");
    pthread_mutex_unlock(&startGate);
    if (handle != NULL)
        pthread_join(handle->thread, NULL);
    sendRet = 0;
    record("post returns %d", post(frame, 0x10));
    record("send returns %d", send(frame, 0x10));
    sendRet = -1;
    record("post returns %d", post(frame, 0x10));
    record("send returns %d", send(frame, 0x10));
    record("not run: system %d popen %d remove %d unlink %d rename %d mkdir %d shell %d write %d copy %d", notRunSystem,
           notRunPopen, notRunRemove, notRunUnlink, notRunRename, notRunMkdir, notRunShell, notRunWrite, notRunCopy);
}

static char traces[2][1 << 20];

/* One side in a forked child: the stock and our globals start from the same untouched state, and a crash ends only
 * that child; its status closes the trace. */
static void runChild(int ours, char *trace, size_t size)
{
    int fds[2], status, cut;
    size_t used = 0;
    ssize_t n;
    pid_t pid;
    char extra;

    if (pipe(fds) != 0 || (pid = fork()) < 0) {
        printf("ERROR no pipe or fork\n");
        _exit(2);
    }
    if (pid == 0) {
        close(fds[0]);
        traceFd = fds[1];
        runSide(ours);
        _exit(0);
    }
    close(fds[1]);
    while (used + 1 < size && (n = read(fds[0], trace + used, size - used - 1)) > 0)
        used += (size_t)n;
    cut = used + 1 >= size && read(fds[0], &extra, 1) > 0;
    close(fds[0]);
    trace[used] = '\0';
    if (waitpid(pid, &status, 0) != pid) {
        printf("ERROR waitpid\n");
        _exit(2);
    }
    if (cut || (WIFEXITED(status) && WEXITSTATUS(status) == HARNESS_FAILED)) {
        printf("ERROR %s: the %s side's %s\n", current->name, ours ? "ours" : "stock",
               cut ? "trace fills its buffer" : "harness step failed");
        fflush(stdout);
        _exit(2);
    }
    used = strlen(trace);
    snprintf(trace + used, size - used, WIFEXITED(status) ? "child exit %d\n" : "child signal %d\n",
             WIFEXITED(status) ? WEXITSTATUS(status) : WTERMSIG(status));
}

__attribute__((constructor)) static void replay(void)
{
    size_t i, n = sizeof(scenarios) / sizeof(scenarios[0]);
    int mismatches = 0, same;

    /* Core limit 0: qemu then writes no guest core into the scratch for the sysVersion case's crashes. */
    if (setrlimit(RLIMIT_CORE, &(const struct rlimit){0, 0}) != 0) {
        printf("ERROR no zero core limit for the forked sides\n");
        fflush(stdout);
        _exit(2);
    }
    STOCK(int (*)(void), 0x1a2f5c)();
    buildMessages();
    patchAll();
    for (i = 0; i < n; i++) {
        current = &scenarios[i];
        runChild(0, traces[0], sizeof(traces[0]));
        runChild(1, traces[1], sizeof(traces[1]));
        same = strcmp(traces[0], traces[1]) == 0;
        mismatches += !same;
        printf("%s %s\n--- stock\n%s--- ours\n%s", same ? "OK" : "MISMATCH", current->name, traces[0], traces[1]);
    }
    printf("TOTAL %zu MISMATCH %d\n", n, mismatches);
    printf("OUTSIDE refused %d\n", outside);
    fflush(stdout);
    _exit(mismatches == 0 ? 0 : 1);
}
