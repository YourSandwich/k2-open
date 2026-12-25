/* PastaDetectV2 replay: preloaded into stock master-server 1.1.8.0 under qemu-arm-static, its constructor runs every
 * step on stock's functions by address and on ours (this unit includes PastaDetectV2.c, so its statics compare too):
 * the action, return values, log records and the 0x58-byte state must be equal. Steps: a script over every branch,
 * then the corpus (K2_PD_CORPUS) of a unit log, where stock's record must also equal the logged text. GPLv3. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

#include "PastaDetectV2.c"

_Static_assert(sizeof(PastaDetectV2State) == 0x58, "stock's state is 0x58 bytes");

#define STOCK_STATE ((const unsigned char *)0x24d900)
#define STOCK_ADAPTER 0x41df0u
#define LOG_MAX 4096

typedef enum {
    OP_INIT, OP_RESET, OP_DEINIT, OP_CONDITIONS, OP_THRESHOLDS, OP_SET_PAUSED, OP_GET_PAUSED, OP_TICK, OP_RESULT,
    OP_RESUME, OP_PRINT_END, OP_STOP, OP_GET_STATE, OP_STATE_NAME, OP_ENTER_QUIET, OP_AI_MODE, OP_ADAPTER, OP_AI_NAME,
} Op;

typedef struct {
    Op op;
    uint64_t now;
    bool null;
    PastaDetectV2Conditions c;
    PastaDetectV2Thresholds t;
    PastaDetectV2Result r;
    int arg;
    const char *name;
} Step;

typedef struct {
    PastaDetectV2Action action;
    int value;
    const char *text;
    char logs[LOG_MAX];
    unsigned char state[0x58];
    unsigned char scratch[0x58];
} Outcome;

static char logs[LOG_MAX];
static size_t logLen;
static char lastText[512];
static int logRecords;
static bool adapterAnswer;
static int steps;
static int mismatches;

void logcImpl(int level, const char *location, const char *format, ...)
{
    va_list ap;
    int n;

    va_start(ap, format);
    vsnprintf(lastText, sizeof(lastText), format, ap);
    va_end(ap);
    n = snprintf(logs + logLen, sizeof(logs) - logLen, "%d %s %s\n", level, location, lastText);
    logLen = n < 0 || (size_t)n >= sizeof(logs) - logLen ? sizeof(logs) - 1 : logLen + (size_t)n;
    logRecords++;
}

bool PastaDetectV2AdapterCanAlarm(void)
{
    return adapterAnswer;
}

static void redirectStockAdapter(void)
{
    uint32_t *code = (uint32_t *)STOCK_ADAPTER;
    uintptr_t page = (uintptr_t)code & ~(uintptr_t)(sysconf(_SC_PAGESIZE) - 1);

    if (mprotect((void *)page, (uintptr_t)(code + 2) - page, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
        printf("ERROR mprotect 0x%x\n", STOCK_ADAPTER);
        fflush(stdout);
        _exit(2);
    }
    code[0] = 0xe51ff004; /* ldr pc, [pc, #-4] */
    code[1] = (uint32_t)(uintptr_t)PastaDetectV2AdapterCanAlarm;
    __builtin___clear_cache((char *)code, (char *)(code + 2));
}

static void run(bool stock, const Step *st, Outcome *out)
{
    memset(out, 0, sizeof(*out));
    logLen = 0;
    logs[0] = '\0';
    logRecords = 0;
    switch (st->op) {
    case OP_INIT:
        stock ? ((void (*)(void))0x50cc4)() : PastaDetectV2Init();
        break;
    case OP_RESET:
        stock ? ((void (*)(void))0x50d68)() : PastaDetectV2Reset();
        break;
    case OP_DEINIT:
        stock ? ((void (*)(void))0x50dd0)() : PastaDetectV2Deinit();
        break;
    case OP_CONDITIONS:
        stock ? ((void (*)(const PastaDetectV2Conditions *))0x50e54)(st->null ? NULL : &st->c)
              : PastaDetectV2SetConditions(st->null ? NULL : &st->c);
        break;
    case OP_THRESHOLDS:
        stock ? ((void (*)(const PastaDetectV2Thresholds *))0x50ee8)(st->null ? NULL : &st->t)
              : PastaDetectV2SetThresholds(st->null ? NULL : &st->t);
        break;
    case OP_SET_PAUSED:
        stock ? ((void (*)(void))0x50f70)() : PastaDetectV2SetPaused();
        break;
    case OP_GET_PAUSED:
        out->value = stock ? ((bool (*)(void))0x50fdc)() : PastaDetectV2GetPaused();
        break;
    case OP_TICK:
        out->action = stock ? ((PastaDetectV2Action (*)(uint64_t))0x51054)(st->now) : PastaDetectV2Tick(st->now);
        break;
    case OP_RESULT:
        out->action = stock ? ((PastaDetectV2Action (*)(const PastaDetectV2Result *, uint64_t))0x517ac)(
                                  st->null ? NULL : &st->r, st->now)
                            : PastaDetectV2OnResult(st->null ? NULL : &st->r, st->now);
        break;
    case OP_RESUME:
        out->action = stock ? ((PastaDetectV2Action (*)(uint64_t))0x51a9c)(st->now) : PastaDetectV2OnResume(st->now);
        break;
    case OP_PRINT_END:
        out->action = stock ? ((PastaDetectV2Action (*)(void))0x51c40)() : PastaDetectV2PrintEnd();
        break;
    case OP_STOP:
        out->action = stock ? ((PastaDetectV2Action (*)(void))0x51d14)() : PastaDetectV2Stop();
        break;
    case OP_GET_STATE:
        out->value = stock ? ((int (*)(void))0x51d3c)() : PastaDetectV2GetState();
        break;
    case OP_STATE_NAME:
        out->text = stock ? ((const char *(*)(int))0x51db4)(st->arg) : PastaDetectV2StateName(st->arg);
        break;
    case OP_ENTER_QUIET:
        stock ? ((void (*)(void *, uint64_t))0x5047c)(out->scratch, st->now)
              : PastaDetectV2EnterQuiet((PastaDetectV2State *)out->scratch, st->now);
        break;
    case OP_AI_MODE:
        out->value = stock ? ((int (*)(const char *))0x500c0)(st->name) : AiModeFromName(st->name);
        break;
    case OP_ADAPTER:
        adapterAnswer = st->arg != 0;
        break;
    case OP_AI_NAME:
        out->text = stock ? ((const char *(*)(int))0x4fff8)(st->arg) : AiModeName(st->arg);
        break;
    }
    memcpy(out->logs, logs, sizeof(out->logs));
    memcpy(out->state, stock ? STOCK_STATE : (const unsigned char *)&pasta, sizeof(out->state));
}

static void printOutcome(const char *side, const Outcome *o)
{
    size_t n = strlen(o->logs);

    printf("  %s: code %d hits %d value %d text %s\n%s%s", side, o->action.code, o->action.hits, o->value,
           o->text != NULL ? o->text : "-", o->logs, n > 0 && o->logs[n - 1] != '\n' ? "\n" : "");
}

/* Returns stock's single log text when the step logged exactly one record, else NULL. */
static const char *step(const char *where, const Step *st)
{
    static Outcome a, b;
    static char stockText[512];
    const char *bad = NULL;

    run(true, st, &a);
    snprintf(stockText, sizeof(stockText), "%s", lastText);
    int stockRecords = logRecords;
    run(false, st, &b);
    steps++;
    if (a.action.code != b.action.code || memcmp(&a.action.threshold, &b.action.threshold, sizeof(float)) != 0 ||
        a.action.hits != b.action.hits || a.action.flag != b.action.flag)
        bad = "action";
    else if (a.value != b.value)
        bad = "value";
    else if ((a.text == NULL) != (b.text == NULL) || (a.text != NULL && strcmp(a.text, b.text) != 0))
        bad = "text";
    else if (strcmp(a.logs, b.logs) != 0)
        bad = "logs";
    else if (memcmp(a.state, b.state, sizeof(a.state)) != 0)
        bad = "state";
    else if (memcmp(a.scratch, b.scratch, sizeof(a.scratch)) != 0)
        bad = "scratch";
    if (bad != NULL) {
        mismatches++;
        printf("MISMATCH %s op %d: %s\n", where, (int)st->op, bad);
        printOutcome("stock", &a);
        printOutcome("ours", &b);
    }
    return stockRecords == 1 ? stockText : NULL;
}

#define ALL_ON true, true, true, true, true, true, true
#define S(op_, ...) {.op = (op_), __VA_ARGS__}
#define TICK(n) S(OP_TICK, .now = (n))
#define HIT(n, hc, mp) S(OP_RESULT, .now = (n), .r = {true, true, (hc), 4, 0.5f, (mp), true})
#define MISS(n) S(OP_RESULT, .now = (n), .r = {true, false, 0, 2, 0.5f, 0.125f, false})
#define COND(...) S(OP_CONDITIONS, .c = {__VA_ARGS__})
#define Q 1200000ULL

static const Step script[] = {
    S(OP_GET_STATE), S(OP_GET_PAUSED), S(OP_STATE_NAME, .arg = 0), S(OP_STATE_NAME, .arg = 1),
    S(OP_STATE_NAME, .arg = 2), S(OP_STATE_NAME, .arg = 3), S(OP_STATE_NAME, .arg = 4), S(OP_STATE_NAME, .arg = 5),
    S(OP_STATE_NAME, .arg = 6), S(OP_STATE_NAME, .arg = -1), S(OP_AI_MODE, .name = "ai_fault_mode"),
    S(OP_AI_MODE, .name = "ai_foreign_objects_mode"), S(OP_AI_MODE, .name = "ai_warp_mode"),
    S(OP_AI_MODE, .name = "ai_blob_mode"), S(OP_AI_MODE, .name = "ai_zwjc_mode"),
    S(OP_AI_MODE, .name = "ai_waste_mode"), S(OP_AI_MODE, .name = "ai_cuo_mode"),
    S(OP_AI_MODE, .name = "ai_plate_missing_mode"), S(OP_AI_MODE, .name = "ai_max_mode"),
    S(OP_AI_MODE, .name = "ai_other_mode"), S(OP_AI_NAME, .arg = -1), S(OP_AI_NAME, .arg = 0), S(OP_AI_NAME, .arg = 1),
    S(OP_AI_NAME, .arg = 2), S(OP_AI_NAME, .arg = 3), S(OP_AI_NAME, .arg = 4), S(OP_AI_NAME, .arg = 5),
    S(OP_AI_NAME, .arg = 6), S(OP_AI_NAME, .arg = 7), S(OP_AI_NAME, .arg = 8), S(OP_AI_NAME, .arg = 9),
    S(OP_ENTER_QUIET, .now = 5000), S(OP_INIT), S(OP_INIT),
    S(OP_CONDITIONS), TICK(1000), COND(ALL_ON), S(OP_THRESHOLDS, .t = {1, 0.5f, 0.55f, 0.65f}),
    S(OP_CONDITIONS, .null = true), S(OP_THRESHOLDS, .null = true),
    /* Step1: start, 20 s interval, pending, null and invalid results, a miss, a hit */
    TICK(2000), TICK(21999), TICK(22000), TICK(30000), S(OP_RESULT, .now = 30000, .null = true),
    S(OP_RESULT, .now = 30000, .r = {false, true, 1, 1, 0.5f, 0.9f, true}), TICK(42000), MISS(43000), TICK(62000),
    HIT(63000, 2, 0.8f),
    /* Step2: review and confirm thresholds, the adapter refusing, an invalid result, three hits to the fault */
    TICK(66999), TICK(67000), HIT(68000, 3, 0.85f), TICK(72000), S(OP_ADAPTER, .arg = 0), HIT(73000, 1, 0.7f),
    TICK(80000), TICK(100000), HIT(101000, 1, 0.9f), TICK(105000),
    S(OP_RESULT, .now = 106000, .r = {false, false, 0, 0, 0.5f, 0.0f, false}), TICK(126000), HIT(127000, 1, 0.9f),
    TICK(132000), HIT(133000, 2, 0.9f), TICK(138000), S(OP_ADAPTER, .arg = 1), HIT(139000, 3, 0.95f), TICK(160000),
    S(OP_GET_PAUSED), S(OP_SET_PAUSED), S(OP_GET_PAUSED), S(OP_GET_STATE),
    /* Step6 with the AI busy, then a miss back to Step1 that clears the fault on the next miss */
    COND(true, true, true, true, true, true, false), S(OP_RESUME, .now = 170000), TICK(171000), COND(ALL_ON),
    TICK(172000), MISS(173000), TICK(193000), MISS(194000),
    /* a second fault, Step6 hit, the quiet period's phases and its end while working */
    TICK(214000), HIT(215000, 1, 0.9f), TICK(220000), HIT(221000, 1, 0.9f), TICK(226000), HIT(227000, 1, 0.9f),
    S(OP_SET_PAUSED), S(OP_RESUME, .now = 230000), HIT(231000, 2, 0.9f), TICK(250000), TICK(251000),
    MISS(252000), TICK(272000), HIT(273000, 1, 0.9f), TICK(277999), TICK(278000), HIT(279000, 1, 0.9f),
    TICK(284000), HIT(285000, 1, 0.9f), TICK(305000), HIT(306000, 1, 0.9f), TICK(311000), MISS(312000),
    TICK(332000), S(OP_RESULT, .now = 333000, .r = {false, true, 1, 1, 0.5f, 0.9f, true}),
    TICK(231000 + Q - 1), TICK(231000 + Q),
    /* the quiet period's end while not printing */
    TICK(1500000), HIT(1501000, 1, 0.9f), TICK(1506000), HIT(1507000, 1, 0.9f), TICK(1512000),
    HIT(1513000, 1, 0.9f), S(OP_SET_PAUSED), S(OP_RESUME, .now = 1520000), HIT(1521000, 1, 0.9f),
    COND(true, false, true, true, true, true, true), TICK(1521000 + Q - 1), TICK(1521000 + Q),
    /* not printing in Step1 with a fault raised, in the fault state, a session lost there, a resume ignored */
    COND(ALL_ON), TICK(3000000), MISS(3001000), TICK(3021000), HIT(3022000, 1, 0.9f), TICK(3027000),
    HIT(3028000, 1, 0.9f), TICK(3033000), HIT(3034000, 1, 0.9f), S(OP_SET_PAUSED), S(OP_RESUME, .now = 3040000),
    MISS(3041000), COND(true, false, true, true, true, true, true), TICK(3042000), COND(ALL_ON), TICK(3050000),
    TICK(3070000), HIT(3071000, 1, 0.9f), TICK(3076000), HIT(3077000, 1, 0.9f), TICK(3082000),
    HIT(3083000, 1, 0.9f), COND(true, false, true, true, true, true, true), TICK(3090000),
    COND(true, true, false, true, true, true, true), TICK(3091000), S(OP_RESUME, .now = 3092000),
    /* print end with and without a fault, stop, reset, deinit twice, init */
    COND(ALL_ON), TICK(3100000), TICK(3120000), HIT(3121000, 1, 0.9f), TICK(3126000), HIT(3127000, 1, 0.9f),
    TICK(3132000), HIT(3133000, 1, 0.9f), S(OP_PRINT_END), S(OP_PRINT_END), S(OP_STOP), S(OP_RESET), S(OP_DEINIT),
    S(OP_DEINIT), S(OP_INIT),
    /* elapsed 0: a start at 0 ms, then a tick before the last detection */
    COND(ALL_ON), TICK(0), TICK(20000), MISS(21000), TICK(10000), S(OP_GET_STATE),
};

static int corpus(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[1024];
    int number = 0;

    if (f == NULL) {
        printf("ERROR corpus %s\n", path);
        return -1;
    }
    while (fgets(line, sizeof(line), f) != NULL) {
        Step st = {0};
        char *fields[5] = {0};
        int n = 0;
        int v[2] = {0};
        int bools[7] = {0};
        const char *text;

        number++;
        if (strchr(line, '\n') == NULL) {
            printf("ERROR corpus line %d: too long\n", number);
            fclose(f);
            return -1;
        }
        line[strcspn(line, "\n")] = '\0';
        if (line[0] == '#' || line[0] == '\0')
            continue;
        for (char *p = strtok(line, "\t"); p != NULL && n < 5; p = strtok(NULL, "\t"))
            fields[n++] = p;
        if (n >= 2 && strcmp(fields[0], "thresholds") == 0 &&
            sscanf(fields[1], "%d %f %f %f", &st.t.level, &st.t.step1, &st.t.review, &st.t.confirm) == 4) {
            st.op = OP_THRESHOLDS;
        } else if (n >= 2 && strcmp(fields[0], "conditions") == 0 &&
                   sscanf(fields[1], "%d %d %d %d %d %d %d", &bools[0], &bools[1], &bools[2], &bools[3], &bools[4],
                          &bools[5], &bools[6]) == 7) {
            st.op = OP_CONDITIONS;
            st.c = (PastaDetectV2Conditions){bools[0], bools[1], bools[2], bools[3], bools[4], bools[5], bools[6]};
        } else if (n == 4 && strcmp(fields[0], "tick") == 0 && sscanf(fields[1], "%llu", &st.now) == 1) {
            st.op = OP_TICK;
        } else if (n == 5 && strcmp(fields[0], "result") == 0 &&
                   sscanf(fields[1], "%d %d %d %d %f %f", &v[0], &v[1], &st.r.hitCount, &st.r.rawCount,
                          &st.r.threshold, &st.r.maxProb) == 6 &&
                   sscanf(fields[2], "%llu", &st.now) == 1) {
            st.op = OP_RESULT;
            st.r.valid = v[0];
            st.r.hit = v[1];
        } else {
            printf("ERROR corpus line %d: not a row\n", number);
            fclose(f);
            return -1;
        }
        text = step(fields[n - 1], &st);
        if ((st.op == OP_TICK || st.op == OP_RESULT) && (text == NULL || strcmp(text, fields[n - 2]) != 0)) {
            mismatches++;
            printf("MISMATCH %s: stock logged \"%s\", the unit \"%s\"\n", fields[n - 1], text ? text : "(none)",
                   fields[n - 2]);
        }
    }
    fclose(f);
    return 0;
}

__attribute__((constructor)) static void replay(void)
{
    const char *path = getenv("K2_PD_CORPUS");
    char where[32];

    redirectStockAdapter();
    for (size_t i = 0; i < sizeof(script) / sizeof(script[0]); i++) {
        snprintf(where, sizeof(where), "script %zu", i);
        step(where, &script[i]);
    }
    step("corpus reset", &(Step){.op = OP_RESET});
    if (path == NULL || corpus(path) != 0) {
        printf("ERROR no corpus\n");
        fflush(stdout);
        _exit(2);
    }
    printf("TOTAL %d MISMATCH %d\n", steps, mismatches);
    fflush(stdout);
    _exit(mismatches != 0);
}
