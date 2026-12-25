/* Replay of gcode_point.c: preloaded into stock master-server under qemu-arm, this constructor runs stock's
 * gcode_point.c functions (0x29388-0x2a6f0) and ours on $K2_GPT_LIST's files, injected allocation failures and fixed
 * value sets, comparing returns, lists, range, whole JSON files and logs; exits before main. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <link.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include "FileManager.h"
#include "ShareState.h"
#include "gcode_point.h"
#include "logc.h"

#define STOCK(type, address) ((type)(address))

typedef GcodePoint *(*ParseFn)(char *, GcodePointData *);
typedef int (*LineFn)(char *);
typedef void (*ListFn)(struct ring_link *);
typedef struct ring_link *(*ReadFn)(char *, float);
typedef double (*PairFn)(double, double);
typedef void (*RangeFn)(float *, int);
typedef int (*GetRangeFn)(float *, float *, float *, float *);
typedef int (*VoidFn)(void);
typedef void (*OffsetFn)(float, float, float);
typedef int (*FileFn)(char *, float);
typedef int (*InterpFn)(struct ring_link *, int, float, struct ring_link *);

static char logText[1 << 16];
static int logCut;
static char stockLog[sizeof(logText)];
static char ourJson[256];
static char *stockJson;
static int cases, bad;

typedef struct {
    int rc;
    int logCut;
    int fixtureOk;
    int failSeen;
    char range[96];
    char log[sizeof(logText)];
} SideResult;

typedef struct {
    FileFn layer;
    GetRangeFn get;
    VoidFn valid;
    InterpFn interp;
    uintptr_t readFrom, readTo, allocFrom, allocTo;
} Side;

static SideResult *sideResults;
static Side sides[2] = {
    {STOCK(FileFn, 0x2a6f0), STOCK(GetRangeFn, 0x2a358), STOCK(VoidFn, 0x2a3d8), STOCK(InterpFn, 0x29708), 0x29b68,
     0x2a088, 0x29260, 0x292f4},
    {GcodePointGetFirstLayer, GcodePointGetRange, GcodePointRangeValid, GcodePointInterpolate, 0, 0, 0, 0},
};

/* What a forked side runs: a layer case (path, segment length) or Interpolate on points, the Nth malloc inside Alloc
 * failing when failAt is set. */
static struct {
    char *path;
    float segmentLen;
    int failAt;
    struct ring_link *points;
} job;

extern void *__libc_malloc(size_t size);
extern void __libc_free(void *ptr);

/* Stock's walk reads the list head as a point, 12 bytes from 0x30 before its malloc(8) block: heap bytes (pointers and
 * zeros here). In a forked layer child, ReadFirstLayer's two head mallocs (by call site, each side's own) get these
 * points' links, so both sides read knownPoint; every other block comes from glibc. */
static const GcodePointData knownPoint = {.x = 1.5f, .y = 2.5f, .z = 3.5f};
static GcodePoint fixture[2];
static uintptr_t fixtureFrom, fixtureTo, failFrom, failTo;
static int fixtureTaken = -1, failAt, failSeen;

void *malloc(size_t size)
{
    uintptr_t caller = (uintptr_t)__builtin_return_address(0);

    if (failAt > 0 && caller >= failFrom && caller < failTo && ++failSeen == failAt)
        return NULL;
    if (fixtureTaken >= 0 && fixtureTaken < 2 && caller >= fixtureFrom && caller < fixtureTo &&
        size == sizeof(struct ring_link)) {
        fixture[fixtureTaken].data = knownPoint;
        return &fixture[fixtureTaken++].list;
    }
    return __libc_malloc(size);
}

void free(void *ptr)
{
    if (ptr == &fixture[0].list || ptr == &fixture[1].list)
        return;
    __libc_free(ptr);
}

void logcImpl(int level, const char *location, const char *format, ...)
{
    size_t used = strlen(logText);
    va_list ap;
    int n;

    n = snprintf(logText + used, sizeof(logText) - used, "[%d %s] ", level, location);
    if (n < 0 || (size_t)n >= sizeof(logText) - used) {
        logCut = 1;
        return;
    }
    used += n;
    va_start(ap, format);
    n = vsnprintf(logText + used, sizeof(logText) - used, format, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= sizeof(logText) - used)
        logCut = 1;
}

UpdataPara ShareStateGetUpdataPara(void)
{
    return STOCK(UpdataPara (*)(void), 0x3eb34)();
}

char *FileManagerGetPointCloudGcodeReductionPointPath(void)
{
    return ourJson;
}

static void startStock(void)
{
    logText[0] = '\0';
    logCut = 0;
}

static void startOurs(void)
{
    memcpy(stockLog, logText, sizeof(logText));
    logText[0] = '\0';
}

static int report(int same, const char *what, const char *name, const char *detail)
{
    size_t at = 0;

    if (same && (strcmp(stockLog, logText) != 0 || logCut))
        same = 0;
    if (same) {
        printf("OK %s %s | %s\n", what, name, detail);
    } else {
        while (stockLog[at] != '\0' && stockLog[at] == logText[at])
            at++;
        printf("MISMATCH %s %s | %s | logs%s from byte %zu: stock [%.160s] ours [%.160s]\n", what, name, detail,
               logCut ? " (cut)" : "", at, stockLog + at, logText + at);
    }
    cases++;
    bad += !same;
    return same;
}

static int sameList(struct ring_link *a, struct ring_link *b, char *why, size_t size)
{
    struct ring_link *x, *y;
    int i = 0;

    if (a == NULL || b == NULL) {
        snprintf(why, size, "lists %s/%s", a != NULL ? "set" : "NULL", b != NULL ? "set" : "NULL");
        return a == b;
    }
    for (x = a->next, y = b->next; x != a && y != b; x = x->next, y = y->next, i++) {
        if (memcmp(&RING_RECORD(x, GcodePoint, list)->data, &RING_RECORD(y, GcodePoint, list)->data,
                   sizeof(GcodePointData)) != 0) {
            snprintf(why, size, "point %d differs", i);
            return 0;
        }
    }
    snprintf(why, size, x != a || y != b ? "lengths differ after %d points" : "%d points", i);
    return x == a && y == b;
}

static char *readFile(const char *path, size_t *length)
{
    char *text = NULL;
    FILE *fp = fopen(path, "rb");

    *length = 0;
    if (fp == NULL)
        return NULL;
    text = malloc(1 << 22);
    if (text != NULL)
        *length = fread(text, 1, (1 << 22) - 1, fp);
    fclose(fp);
    if (text != NULL)
        text[*length] = '\0';
    return text;
}

/* Byte for byte, the last row too: the list head read as a point, the fixture's known point on both sides. */
static int sameJson(char *why, size_t size)
{
    size_t stockLength, ourLength;
    char *stock = readFile(stockJson, &stockLength);
    char *ours = readFile(ourJson, &ourLength);
    char *last;
    int x = 0, y = 0, z = 0, same;

    if (stock == NULL || ours == NULL) {
        snprintf(why, size, "json %s/%s", stock != NULL ? "written" : "absent", ours != NULL ? "written" : "absent");
        same = stock == ours;
    } else {
        same = stockLength == ourLength && memcmp(stock, ours, ourLength) == 0;
        last = strrchr(stock, '[');
        if (last == NULL || sscanf(last, "[ %d , %d , %d", &x, &y, &z) != 3)
            x = y = z = 0;
        snprintf(why, size, "json %zu/%zu bytes, stock last row [%d, %d, %d]", stockLength, ourLength, x, y, z);
    }
    free(stock);
    free(ours);
    return same;
}

static void rangeOf(GetRangeFn get, VoidFn valid, char *out, size_t size)
{
    float v[4];
    int rc = get(&v[0], &v[1], &v[2], &v[3]);
    unsigned int bits[4];

    memcpy(bits, v, sizeof(bits));
    snprintf(out, size, "rc=%d range=%08x,%08x,%08x,%08x valid=%d", rc, bits[0], bits[1], bits[2], bits[3], valid());
}

/* Runs one side's body in a child forked from the parent's state, so both sides see the same heap, with the failure
 * mode armed for that side's own Alloc; results come back through shared memory, a crash as the wait status. */
static int inChild(int s, void (*body)(const Side *, SideResult *))
{
    SideResult *r = &sideResults[s];
    pid_t pid;
    int status;

    memset(r, 0, sizeof(*r));
    fflush(stdout);
    pid = fork();
    if (pid == 0) {
        logText[0] = '\0';
        logCut = 0;
        failFrom = sides[s].allocFrom;
        failTo = sides[s].allocTo;
        failAt = job.failAt;
        body(&sides[s], r);
        r->failSeen = failSeen;
        memcpy(r->log, logText, sizeof(r->log));
        r->logCut = logCut;
        _exit(0);
    }
    if (pid < 0 || waitpid(pid, &status, 0) != pid) {
        printf("ERROR no child for side %d\n", s);
        fflush(stdout);
        _exit(2);
    }
    return status;
}

/* The fixture armed for this side's own ReadFirstLayer; its heads must be taken exactly when the file opens. */
static void layerBody(const Side *side, SideResult *r)
{
    FILE *fp;
    int taken;

    fixtureFrom = side->readFrom;
    fixtureTo = side->readTo;
    fixtureTaken = 0;
    r->rc = side->layer(job.path, job.segmentLen);
    taken = fixtureTaken;
    fixtureTaken = -1;
    rangeOf(side->get, side->valid, r->range, sizeof(r->range));
    fp = job.path != NULL ? fopen(job.path, "r") : NULL;
    r->fixtureOk = (taken == 2) == (fp != NULL);
}

static int layerSide(int s)
{
    int status = inChild(s, layerBody);

    if (WIFEXITED(status) && !sideResults[s].fixtureOk) {
        printf("ERROR layer case of %s, side %d: the fixture's heads not taken exactly when the file opens\n",
               job.path != NULL ? job.path : "(NULL)", s);
        fflush(stdout);
        _exit(2);
    }
    return status;
}

/* Interpolate on job.points into a fresh list; the output points' data bytes are summed (FNV-1a) with their count. */
static void interpBody(const Side *side, SideResult *r)
{
    struct ring_link out, *at;
    unsigned int sum = 2166136261u;
    size_t i;
    int count = 0;

    ring_clear(&out);
    r->rc = side->interp(job.points, 2, job.segmentLen, &out);
    for (at = out.next; at != &out; at = at->next, count++)
        for (i = 0; i < sizeof(GcodePointData); i++)
            sum = (sum ^ ((const unsigned char *)&RING_RECORD(at, GcodePoint, list)->data)[i]) * 16777619u;
    snprintf(r->range, sizeof(r->range), "out %d points, fnv %08x", count, sum);
}

/* Both children's results: their logs into report()'s buffers, then status, return and range or output compared. */
static int sameSides(int stockStatus, int ourStatus, const char *extra, char *detail, size_t size)
{
    memcpy(stockLog, sideResults[0].log, sizeof(stockLog));
    memcpy(logText, sideResults[1].log, sizeof(logText));
    logCut = sideResults[0].logCut || sideResults[1].logCut;
    snprintf(detail, size, "status %#x/%#x rc %d/%d %s | stock %s | ours %s", stockStatus, ourStatus, sideResults[0].rc,
             sideResults[1].rc, extra, sideResults[0].range, sideResults[1].range);
    return stockStatus == ourStatus && sideResults[0].rc == sideResults[1].rc &&
           strcmp(sideResults[0].range, sideResults[1].range) == 0;
}

static void fileCase(char *path, float segmentLen)
{
    static float sentinel[3] = {7.5f, -3.25f, 0};
    char why[256], body[512], detail[640];
    struct ring_link *stockList, *ourList;
    int stockStatus, ourStatus, same;

    startStock();
    stockList = STOCK(ReadFn, 0x29b68)(path, segmentLen);
    startOurs();
    ourList = GcodePointReadFirstLayer(path, segmentLen);
    same = sameList(stockList, ourList, why, sizeof(why));
    snprintf(detail, sizeof(detail), "seg=%g %s", segmentLen, why);
    report(same, "read", path != NULL ? path : "(NULL)", detail);
    if (stockList != NULL) {
        STOCK(ListFn, 0x292f4)(stockList);
        free(stockList);
    }
    GcodePointListFree(ourList);
    free(ourList);

    STOCK(RangeFn, 0x2a118)(sentinel, 1);
    GcodePointRange(sentinel, 1);
    unlink(stockJson);
    unlink(ourJson);
    job.path = path;
    job.segmentLen = segmentLen;
    job.failAt = 0;
    stockStatus = layerSide(0);
    ourStatus = layerSide(1);
    same = sameJson(why, sizeof(why));
    same = sameSides(stockStatus, ourStatus, why, body, sizeof(body)) && same;
    snprintf(detail, sizeof(detail), "seg=%g %s", segmentLen, body);
    report(same, "layer", path != NULL ? path : "(NULL)", detail);
}

/* Allocation failures, injected: the Nth malloc inside Alloc returns NULL on both sides. In a layer case that is
 * Parse's NULL, so ReadFirstLayer closes the file and returns NULL; Interpolate checks only its first Alloc (:214, -1),
 * so a NULL 2nd or 11th stores through NULL on both sides, one signal. Each row also checks its path was reached. */
static void allocCases(char *path)
{
    static const int readAt[] = {1, 2, 5}, interpAt[] = {1, 2, 11};
    static GcodePoint input[3];
    char why[256], body[512], name[32], detail[640];
    int i, stockStatus, ourStatus, same, reached;

    for (i = 0; i < 3; i++) {
        job.path = path;
        job.segmentLen = 1;
        job.failAt = readAt[i];
        unlink(stockJson);
        unlink(ourJson);
        stockStatus = layerSide(0);
        ourStatus = layerSide(1);
        same = sameJson(why, sizeof(why));
        same = sameSides(stockStatus, ourStatus, why, body, sizeof(body)) && same;
        reached = sideResults[0].failSeen >= readAt[i] && strstr(stockLog, "gcode_point.c:62") != NULL;
        snprintf(name, sizeof(name), "read N=%d", readAt[i]);
        snprintf(detail, sizeof(detail), "%s %s", reached ? "reached" : "NOT REACHED", body);
        report(same && reached, "alloc", name, detail);
    }
    ring_clear(&input[0].list);
    input[1].data = (GcodePointData){.x = 0, .y = 0, .z = 0.2f, .extrude = 1};
    input[2].data = (GcodePointData){.x = 10, .y = 0, .z = 0.2f, .extrude = 1};
    ring_put_last(&input[1].list, &input[0].list);
    ring_put_last(&input[2].list, &input[0].list);
    job.points = &input[0].list;
    job.segmentLen = 1;
    for (i = 0; i < 3; i++) {
        job.failAt = interpAt[i];
        stockStatus = inChild(0, interpBody);
        ourStatus = inChild(1, interpBody);
        same = sameSides(stockStatus, ourStatus, "", body, sizeof(body));
        reached = interpAt[i] == 1 ? sideResults[0].rc == -1 && strstr(stockLog, "gcode_point.c:214") != NULL
                                   : WIFSIGNALED(stockStatus);
        snprintf(name, sizeof(name), "interp N=%d", interpAt[i]);
        snprintf(detail, sizeof(detail), "%s %s", reached ? "reached" : "NOT REACHED", body);
        report(same && reached, "alloc", name, detail);
    }
}

static void parseCases(void)
{
    static const char *const lines[] = {
        "G1 X10 Y20 E0.5\n", "G1 X10;c\n", "G1 X1 ; comment E5\n", "G1 E-0.8\n", "G1 E0\n", "G1 Xnan Yinf E1e3\n",
        "G1  X1   Y2\n", "G1\tX1\tY2 E1\n", "G0 F3000 Z0.4\n", "G1 G1 X5\n", "G1 x5 Y-3 e2\n", "G1 X1e400\n",
        "G1 X0x1p3 E.5\n", "G1 A1 B2 Z3\n", "G1 X\n", "G1 E0.0000001\n", "G11\n", "G1 E1 E-1\n", "", ";\n",
        "G1 X1 Y2 Z3 E4 F5\r\n",
    };
    GcodePointData previous;
    char stockLine[128], ourLine[128], detail[64];
    GcodePoint *stockPoint, *ourPoint;
    size_t i;

    memset(&previous, 0x5a, sizeof(previous));
    previous.x = 1.5f;
    previous.y = 2.5f;
    previous.z = 0.2f;
    previous.e = 0.1f;
    previous.f = 3000.0f;
    previous.g = -1.0f;
    for (i = 0; i < sizeof(lines) / sizeof(lines[0]); i++) {
        snprintf(stockLine, sizeof(stockLine), "%s", lines[i]);
        snprintf(ourLine, sizeof(ourLine), "%s", lines[i]);
        startStock();
        stockPoint = STOCK(ParseFn, 0x2946c)(stockLine, &previous);
        startOurs();
        ourPoint = GcodePointParse(ourLine, &previous);
        snprintf(detail, sizeof(detail), "line %zu", i);
        report(stockPoint != NULL && ourPoint != NULL && memcmp(stockPoint, ourPoint, sizeof(GcodePoint)) == 0,
               "parse", detail, "point bytes");
        free(stockPoint);
        free(ourPoint);
    }
}

static void moveCases(void)
{
    static const char *const lines[] = {"G0 X1", "G1", "G10", "G11", "G2 X1", "G28", "g1 x1", " G1 X1", "", "G",
                                        "M104 S200", "G92 E0", "G01 X1"};
    char detail[64], line[32];
    int stockRc, ourRc;
    size_t i;

    for (i = 0; i < sizeof(lines) / sizeof(lines[0]); i++) {
        snprintf(line, sizeof(line), "%s", lines[i]);
        startStock();
        stockRc = STOCK(LineFn, 0x296a0)(line);
        startOurs();
        ourRc = GcodePointIsMove(line);
        snprintf(detail, sizeof(detail), "\"%s\" %d/%d", lines[i], stockRc, ourRc);
        report(stockRc == ourRc, "move", "line", detail);
    }
}

static void pairCases(void)
{
    static const double pairs[][2] = {{1, 2},      {2, 1},      {NAN, 1},   {1, NAN}, {-0.0, 0.0},
                                      {0.0, -0.0}, {INFINITY, -INFINITY}, {NAN, NAN}, {3, 3}};
    unsigned long long bits[4];
    double results[4];
    char detail[128];
    size_t i;

    for (i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++) {
        startStock();
        results[0] = STOCK(PairFn, 0x2a088)(pairs[i][0], pairs[i][1]);
        results[1] = STOCK(PairFn, 0x2a0d0)(pairs[i][0], pairs[i][1]);
        startOurs();
        results[2] = GcodePointMax(pairs[i][0], pairs[i][1]);
        results[3] = GcodePointMin(pairs[i][0], pairs[i][1]);
        memcpy(bits, results, sizeof(bits));
        snprintf(detail, sizeof(detail), "pair %zu max %llx/%llx min %llx/%llx", i, bits[0], bits[2], bits[1], bits[3]);
        report(bits[0] == bits[2] && bits[1] == bits[3], "maxmin", "pair", detail);
    }
}

static void rangeCases(void)
{
    static float rows[][9] = {
        {1, 2, 0},       {0.0001f, 0.0001f, 0}, {0.00011f, 0.00011f, 0}, {NAN, 5, 0}, {-1, -1, 0, 5, 6, 0},
        {5, 6, 0, -1, -1, 0, 3, NAN, 0}, {INFINITY, -INFINITY, 0, 1, 1, 0}, {2, 3, 0, 9, 9, 0},
    };
    static const int counts[] = {1, 1, 1, 1, 2, 3, 2, 0};
    char stockRange[96], ourRange[96], detail[256];
    size_t i;

    for (i = 0; i < sizeof(counts) / sizeof(counts[0]); i++) {
        startStock();
        STOCK(RangeFn, 0x2a118)(rows[i], counts[i]);
        rangeOf(STOCK(GetRangeFn, 0x2a358), STOCK(VoidFn, 0x2a3d8), stockRange, sizeof(stockRange));
        startOurs();
        GcodePointRange(rows[i], counts[i]);
        rangeOf(GcodePointGetRange, GcodePointRangeValid, ourRange, sizeof(ourRange));
        snprintf(detail, sizeof(detail), "set %zu stock %s ours %s", i, stockRange, ourRange);
        report(strcmp(stockRange, ourRange) == 0, "range", "rows", detail);
    }
}

static void checkCases(void)
{
    static const struct {
        float maxX, maxY, moveX, moveY;
        int devX, devY;
    } sets[] = {
        {100, 100, 0, 0, 30000, 30000}, {350, 100, 0, 0, 30000, 30000}, {300, 100, 0, 0, 30000, 30000},
        {299.99f, 299.99f, 0, 0, 30000, 30000}, {100, 300, 0, 0, 30000, 30000}, {290, 100, -20, 0, 30000, 30000},
        {NAN, 100, 0, 0, 30000, 30000}, {100, NAN, 0, 0, 30000, 30000}, {299.5f, 0, 0, 0, 29999, 29999},
        {-1.5f, -2, 0, 0, -150, -150}, {0, 0, 0, 0, 0, 0}, {350, 350, 60, 60, 30000, 30000},
        {250, 100, 0, 0, 20000, 30000}, {100, 250, 0, 0, 20000, 30000}, {100, 250, 0, 0, 30000, 20000},
        {100, 290, 0, -20, 30000, 30000},
    };
    UpdataPara *shared = STOCK(UpdataPara *, 0x23ff78);
    float row[3];
    char detail[128];
    int stockRc, ourRc;
    size_t i;

    for (i = 0; i < sizeof(sets) / sizeof(sets[0]); i++) {
        shared->stepperXMax = sets[i].devX;
        shared->stepperYMax = sets[i].devY;
        row[0] = sets[i].maxX;
        row[1] = sets[i].maxY;
        row[2] = 0;
        startStock();
        STOCK(RangeFn, 0x2a118)(row, 1);
        STOCK(OffsetFn, 0x2a488)(sets[i].moveX, sets[i].moveY, 1.0f);
        stockRc = STOCK(VoidFn, 0x2a4e0)();
        startOurs();
        GcodePointRange(row, 1);
        GcodePointSetMoveOffset(sets[i].moveX, sets[i].moveY, 1.0f);
        ourRc = GcodePointCheckMoveOffset();
        snprintf(detail, sizeof(detail), "set %zu rc %d/%d", i, stockRc, ourRc);
        report(stockRc == ourRc, "check", "offsets", detail);
    }
}

static void printCases(void)
{
    static const float values[][5] = {{1, 2, 3, 4, 5}, {NAN, -INFINITY, 0.0001f, -0.0f, 1e30f}, {-7.25f, 0, 0, 0, 0}};
    struct ring_link head;
    GcodePoint *point;
    size_t i;

    ring_clear(&head);
    for (i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
        point = GcodePointAlloc();
        if (point == NULL)
            break;
        point->data.x = values[i][0];
        point->data.y = values[i][1];
        point->data.z = values[i][2];
        point->data.e = values[i][3];
        point->data.f = values[i][4];
        ring_put_last(&point->list, &head);
    }
    startStock();
    STOCK(ListFn, 0x29388)(&head);
    STOCK(ListFn, 0x29388)(NULL);
    startOurs();
    GcodePointListPrint(&head);
    GcodePointListPrint(NULL);
    report(i == sizeof(values) / sizeof(values[0]), "print", "list", "3 points and NULL");
    GcodePointListFree(&head);
}

/* Our function's address range from its dynamic symbol; 0 when the symbol or its size is missing. */
static int ownRange(void *fn, uintptr_t *from, uintptr_t *to)
{
    Dl_info info;
    const ElfW(Sym) *sym = NULL;

    if (dladdr1(fn, &info, (void **)&sym, RTLD_DL_SYMENT) == 0 || sym == NULL || sym->st_size == 0)
        return 0;
    *from = (uintptr_t)info.dli_saddr;
    *to = (uintptr_t)info.dli_saddr + sym->st_size;
    return 1;
}

__attribute__((constructor)) static void replayMain(void)
{
    const char *list = getenv("K2_GPT_LIST");
    const char *stockPath = getenv("K2_GPT_STOCK_JSON");
    const char *ourPath = getenv("K2_GPT_OUR_JSON");
    char *failFile = getenv("K2_GPT_FAIL_FILE");
    char line[4096], *path;
    float segmentLen;
    FILE *fp;

    stockJson = STOCK(char *(*)(void), 0x1a544c)();
    sideResults = mmap(NULL, 2 * sizeof(SideResult), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    /* Core limit 0: qemu then writes no guest core into the repo root for the forked sides' expected SIGSEGVs. */
    if (sideResults == MAP_FAILED || setrlimit(RLIMIT_CORE, &(const struct rlimit){0, 0}) != 0 ||
        !ownRange((void *)GcodePointReadFirstLayer, &sides[1].readFrom, &sides[1].readTo) ||
        !ownRange((void *)GcodePointAlloc, &sides[1].allocFrom, &sides[1].allocTo)) {
        printf("ERROR no shared memory or core limit for the forked cases, or no symbol size for our ReadFirstLayer "
               "or Alloc\n");
        fflush(stdout);
        _exit(2);
    }
    if (list == NULL || stockPath == NULL || ourPath == NULL || failFile == NULL || strlen(stockPath) >= 256 ||
        strlen(ourPath) >= sizeof(ourJson) || (fp = fopen(list, "r")) == NULL) {
        printf("ERROR need K2_GPT_LIST, K2_GPT_FAIL_FILE and K2_GPT_STOCK_JSON/K2_GPT_OUR_JSON under 256 bytes\n");
        fflush(stdout);
        _exit(2);
    }
    strcpy(stockJson, stockPath);
    strcpy(ourJson, ourPath);
    while (fgets(line, sizeof(line), fp) != NULL) {
        line[strcspn(line, "\n")] = '\0';
        segmentLen = strtof(line, &path);
        path += strspn(path, " ");
        fileCase(strcmp(path, "NULL") == 0 ? NULL : path, segmentLen);
    }
    fclose(fp);
    allocCases(failFile);
    parseCases();
    moveCases();
    pairCases();
    rangeCases();
    checkCases();
    printCases();
    printf("TOTAL %d MISMATCH %d\n", cases, bad);
    fflush(stdout);
    _exit(bad != 0);
}
