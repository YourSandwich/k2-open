/* Replay of ConfigAnl.c: preloaded into stock master-server under qemu-arm, this constructor runs stock's 0x28e9c and
 * ours on every configfile reply of $K2_CA_LIST from the same starting state (log lines, the shared state both wrote,
 * ConfigAnl.c's 17 objects through each side's getters), then the getters' addresses and the release. */
#include <json-c/json.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ConfigAnl.h"
#include "FileManager.h"
#include "ShareState.h"
#include "SystemCmd.h"
#include "logc.h"

typedef int (*ParseConfigfile)(struct json_object *result);

static const struct {
    const char *name;
    unsigned long address;
    size_t size;
} regions[] = {
    {"updataPara", 0x23ff78, sizeof(UpdataPara)},
    {"gcodePath", 0x24653c, 0x100},
    {"configReady", 0x2453a4, 4},
    {"sdcardPath", 0x45e738, 0x400},
};
#define REGIONS (sizeof(regions) / sizeof(regions[0]))

static char logText[1 << 18];
static unsigned char saved[REGIONS][sizeof(UpdataPara)];
static unsigned char stockAfter[REGIONS][sizeof(UpdataPara)];

void logcImpl(int level, const char *location, const char *format, ...)
{
    size_t used = strlen(logText);
    va_list ap;

    snprintf(logText + used, sizeof(logText) - used, "[%d %s] ", level, location);
    used = strlen(logText);
    va_start(ap, format);
    vsnprintf(logText + used, sizeof(logText) - used, format, ap);
    va_end(ap);
    used = strlen(logText);
    snprintf(logText + used, sizeof(logText) - used, "|");
}

UpdataPara ShareStateGetUpdataPara(void)
{
    return ((UpdataPara (*)(void))0x3eb34)();
}

void ShareStateSetUpdataPara(UpdataPara para)
{
    ((void (*)(UpdataPara))0x3ead4)(para);
}

void ShareStateSetGcodePath(char *path)
{
    ((void (*)(char *))0x3fe00)(path);
}

void ShareStateSetConfigReady(int ready)
{
    ((void (*)(int))0x3ed08)(ready);
}

char *FileManagerGetMntSDCARDPath(void)
{
    return ((char *(*)(void))0x1a51a0)();
}

int SystemCmdRegexMatch(const char *text, const char *pattern, SystemCmdMatch *matches, unsigned int max)
{
    return ((int (*)(const char *, const char *, SystemCmdMatch *, unsigned int))0x1a7af0)(text, pattern, matches, max);
}

struct json_object *SystemCmdJsonGet(struct json_object *obj, const char *key, int type)
{
    return ((struct json_object *(*)(struct json_object *, const char *, int))0x1a8308)(obj, key, type);
}

static const char *text(const char *s)
{
    return s != NULL ? s : "(null)";
}

static const char *array(struct json_object *a)
{
    return a != NULL ? json_object_to_json_string(a) : "(null)";
}

/* ConfigAnl.c's objects in stock's order, reached on each side through its own getter. Value objects start each case
 * at a sentinel on both sides (forcedLeveling at 1), so a missing store shows; pointers carry over (case *_again). */
static struct {
    const char *name;
    unsigned long getter, address;
    size_t size;
    enum { VALUE, STRING, ARRAY, UNUSED } kind;
    unsigned char fill;
    unsigned char *stock, *ours;
} objects[] = {
    {"forcedLeveling", 0x26aa8, 0x23fab0, 1, VALUE, 1, NULL, NULL},
    {"nozzleMcuSerial", 0x26ac8, 0x23fab4, 4, STRING, 0, NULL, NULL},
    {"levelingMcuSerial", 0x26ae8, 0x23fab8, 4, STRING, 0, NULL, NULL},
    {"extruder", 0x26b08, 0x23fac0, sizeof(ConfigAnlExtruder), VALUE, 0xa5, NULL, NULL},
    {"bedMaxTemp", 0x26b28, 0x23fad0, 8, VALUE, 0xa5, NULL, NULL},
    {"loadMaterialGcode", 0x26b48, 0x23fad8, 4, ARRAY, 0, NULL, NULL},
    {"quitMaterialGcode", 0x26b68, 0x23fadc, 4, ARRAY, 0, NULL, NULL},
    {"boxLoadMaterialGcode", 0x26b88, 0x23fae0, 4, ARRAY, 0, NULL, NULL},
    {"boxQuitMaterialGcode", 0x26ba8, 0x23fae4, 4, ARRAY, 0, NULL, NULL},
    {"printCalibrationGcode", 0x26bc8, 0x23fae8, 4, ARRAY, 0, NULL, NULL},
    {"laserOffset", 0x26be8, 0x23faec, sizeof(ConfigAnlLaserOffset), VALUE, 0xa5, NULL, NULL},
    {"hotendFanHeaterTemp", 0x26c08, 0x23faf8, 4, VALUE, 0xa5, NULL, NULL},
    {"fanFeedback", 0x26c28, 0x23fafc, 1, VALUE, 0xa5, NULL, NULL},
    {"stepperX", 0x26c48, 0x23fb00, sizeof(ConfigAnlStepper), VALUE, 0xa5, NULL, NULL},
    {"stepperY", 0x26c68, 0x23fb10, sizeof(ConfigAnlStepper), VALUE, 0xa5, NULL, NULL},
    {"stepperZ", 0x26c88, 0x23fb20, sizeof(ConfigAnlStepper), VALUE, 0xa5, NULL, NULL},
    {"unused", 0x26ca8, 0x23fb30, 0x40, UNUSED, 0, NULL, NULL},
};
#define OBJECTS (sizeof(objects) / sizeof(objects[0]))

static void findObjects(void)
{
    void *ours[OBJECTS] = {
        ConfigAnlGetForcedLeveling(),       ConfigAnlGetNozzleMcuSerial(),       ConfigAnlGetLevelingMcuSerial(),
        ConfigAnlGetExtruder(),             ConfigAnlGetBedMaxTemp(),            ConfigAnlGetLoadMaterialGcode(),
        ConfigAnlGetQuitMaterialGcode(),    ConfigAnlGetBoxLoadMaterialGcode(),  ConfigAnlGetBoxQuitMaterialGcode(),
        ConfigAnlGetPrintCalibrationGcode(), ConfigAnlGetLaserOffset(),          ConfigAnlGetHotendFanHeaterTemp(),
        ConfigAnlGetFanFeedback(),          ConfigAnlGetStepperX(),              ConfigAnlGetStepperY(),
        ConfigAnlGetStepperZ(),             ConfigAnlGetUnused(),
    };
    size_t i;

    for (i = 0; i < OBJECTS; i++) {
        objects[i].stock = ((void *(*)(void))objects[i].getter)();
        objects[i].ours = ours[i];
    }
}

static void fill(int stockSide)
{
    size_t i;

    for (i = 0; i < OBJECTS; i++) {
        if (objects[i].kind == VALUE)
            memset(stockSide ? objects[i].stock : objects[i].ours, objects[i].fill, objects[i].size);
    }
}

static int compareObjects(void)
{
    const char *stockText, *ourText;
    size_t i, b;
    int bad = 0;

    for (i = 0; i < OBJECTS; i++) {
        if (objects[i].kind == STRING || objects[i].kind == ARRAY) {
            stockText = objects[i].kind == STRING ? text(*(char **)objects[i].stock)
                                                  : array(*(struct json_object **)objects[i].stock);
            ourText = objects[i].kind == STRING ? text(*(char **)objects[i].ours)
                                                : array(*(struct json_object **)objects[i].ours);
            if (strcmp(stockText, ourText) != 0) {
                printf("  %s differs\n    stock %.300s\n    ours  %.300s\n", objects[i].name, stockText, ourText);
                bad = 1;
            }
        } else if (memcmp(objects[i].stock, objects[i].ours, objects[i].size) != 0) {
            printf("  %s differs\n    stock ", objects[i].name);
            for (b = 0; b < objects[i].size; b++)
                printf("%02x", objects[i].stock[b]);
            printf("\n    ours  ");
            for (b = 0; b < objects[i].size; b++)
                printf("%02x", objects[i].ours[b]);
            printf("\n");
            bad = 1;
        }
    }
    return bad;
}

static struct json_object *load(const char *path)
{
    struct json_object *obj = NULL;
    char *buf = NULL;
    FILE *fp = fopen(path, "r");
    long size;

    if (fp == NULL)
        return NULL;
    if (fseek(fp, 0, SEEK_END) == 0 && (size = ftell(fp)) >= 0 && fseek(fp, 0, SEEK_SET) == 0 &&
        (buf = calloc(1, size + 1)) != NULL && fread(buf, 1, size, fp) == (size_t)size)
        obj = json_tokener_parse(buf);
    free(buf);
    fclose(fp);
    return obj;
}

static int replay(const char *path)
{
    static char stockLog[sizeof(logText)];
    struct json_object *result = load(path);
    int same = 1;
    size_t r;

    if (result == NULL) {
        printf("MISMATCH %s unreadable json\n", path);
        return 1;
    }
    for (r = 0; r < REGIONS; r++)
        memcpy(saved[r], (void *)regions[r].address, regions[r].size);
    fill(1);
    logText[0] = '\0';
    ((ParseConfigfile)0x28e9c)(result);
    memcpy(stockLog, logText, sizeof(stockLog));
    for (r = 0; r < REGIONS; r++) {
        memcpy(stockAfter[r], (void *)regions[r].address, regions[r].size);
        memcpy((void *)regions[r].address, saved[r], regions[r].size);
    }
    fill(0);
    logText[0] = '\0';
    ConfigAnlParseConfigfile(result);
    if (strcmp(stockLog, logText) != 0) {
        printf("  log differs\n    stock %.600s\n    ours  %.600s\n", stockLog, logText);
        same = 0;
    }
    for (r = 0; r < REGIONS; r++) {
        if (memcmp(stockAfter[r], (void *)regions[r].address, regions[r].size) != 0) {
            printf("  %s differs\n", regions[r].name);
            same = 0;
        }
    }
    if (compareObjects())
        same = 0;
    printf("%s %s log=%zu bytes\n", same ? "OK" : "MISMATCH", path, strlen(stockLog));
    json_object_put(result);
    return !same;
}

static int getterCases(void)
{
    size_t i;
    int bad = 0, same;

    for (i = 0; i < OBJECTS; i++) {
        same = (unsigned long)objects[i].stock == objects[i].address;
        printf("%s getter 0x%lx %s stock %p\n", same ? "OK" : "MISMATCH", objects[i].getter, objects[i].name,
               (void *)objects[i].stock);
        bad += !same;
    }
    return bad;
}

/* Which macro arrays each side's release puts: one extra reference taken before, dropped after (1 = freed now). */
static int releaseCase(void)
{
    char freed[2][6] = {"", ""};
    int rc[2], side, same;
    size_t i, n;

    for (side = 0; side < 2; side++) {
        struct json_object *arrays[5];

        for (i = 5, n = 0; i <= 9; i++, n++) {
            arrays[n] = *(struct json_object **)(side == 0 ? objects[i].stock : objects[i].ours);
            if (arrays[n] != NULL)
                json_object_get(arrays[n]);
        }
        rc[side] = side == 0 ? ((int (*)(void))0x28fac)() : ConfigAnlRelease();
        for (n = 0; n < 5; n++)
            freed[side][n] = arrays[n] == NULL ? '-' : '0' + json_object_put(arrays[n]);
    }
    same = rc[0] == rc[1] && strcmp(freed[0], freed[1]) == 0;
    printf("%s release rc %d/%d freed %s/%s (load quit boxLoad boxQuit printCalibration)\n", same ? "OK" : "MISMATCH",
           rc[0], rc[1], freed[0], freed[1]);
    return !same;
}

__attribute__((constructor)) static void replayMain(void)
{
    const char *list = getenv("K2_CA_LIST");
    char path[4096];
    int cases = 0, bad = 0;
    FILE *fp;

    if (list == NULL || (fp = fopen(list, "r")) == NULL) {
        printf("ERROR no readable K2_CA_LIST\n");
        fflush(stdout);
        _exit(2);
    }
    findObjects();
    while (fgets(path, sizeof(path), fp) != NULL) {
        path[strcspn(path, "\n")] = '\0';
        bad += replay(path);
        cases++;
    }
    fclose(fp);
    bad += getterCases();
    bad += releaseCase();
    cases += OBJECTS + 1;
    printf("TOTAL %d MISMATCH %d\n", cases, bad);
    fflush(stdout);
    _exit(bad != 0);
}
