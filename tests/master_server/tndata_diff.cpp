/* Slot data parser differential: preloaded into stock master-server under qemu-arm, this constructor runs one side
 * (K2_TD_SIDE stock: the factories' 1.1.8.0 entries; ours: programs/master_server/Control/CppModule) through K2_TD_CASES
 * generated cases from one seed, writes a trace (calls, results, logs, exceptions) and exits before main. */
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>
#include <unistd.h>

#include <exception>
#include <string>

#include "open_contracts.hpp"
#include "tnDataBridge.h"

static FILE *trace;
static char dbPath[512], tnPath[512];
static uint32_t seed;

static void fail(const char *what)
{
    fprintf(stderr, "tndata_diff: %s\n", what);
    _exit(2);
}

static void crashed(int sig, siginfo_t *info, void *context)
{
    const mcontext_t &m = ((ucontext_t *)context)->uc_mcontext;
    char line[128];
    int n = snprintf(line, sizeof line, "tndata_diff: signal %d at pc %#lx lr %#lx address %p\n", sig, m.arm_pc,
                     m.arm_lr, info->si_addr);
    if (n > 0 && write(2, line, (size_t)n < sizeof line ? (size_t)n : sizeof line - 1) < 0)
        _exit(4);
    _exit(3);
}

/* Non-printing bytes as \xNN, so a hostile string cannot break the trace's line structure. */
static void text(const char *s)
{
    if (s == NULL) {
        fputs("(null)", trace);
        return;
    }
    for (; *s; s++)
        if (*s >= 0x20 && *s < 0x7f && *s != '\\')
            fputc(*s, trace);
        else
            fprintf(trace, "\\x%02x", (unsigned char)*s);
}

static void bits(double d)
{
    uint64_t b;
    memcpy(&b, &d, sizeof b);
    fprintf(trace, "%016llx", (unsigned long long)b);
}

extern "C" void logcImpl(int level, const char *location, const char *format, ...)
{
    char buf[4096];
    va_list ap;
    va_start(ap, format);
    vsnprintf(buf, sizeof buf, format, ap);
    va_end(ap);
    fprintf(trace, "LOG %d ", level);
    text(location);
    fputc(' ', trace);
    text(buf);
    fputc('\n', trace);
}

JsonCppUtility::JsonCppUtility()
{
    ((void (*)(JsonCppUtility *))0x12ab1c)(this);
}

JsonCppUtility::~JsonCppUtility()
{
    ((void (*)(JsonCppUtility *))0x12ab40)(this);
}

bool JsonCppUtility::readJsonFromFile(const std::string &path, Json::Value &root)
{
    return ((bool (*)(const std::string &, Json::Value &))0x12a4f4)(path, root);
}

struct side {
    MaterialDatabaseHandle *(*material)(const char *path);
    TnDataHandle *(*paFile)(const char *path, const char *databasePath);
};

static uint32_t next(void)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

static uint32_t pick(uint32_t n)
{
    return next() % n;
}

static const char *const TYPES[] = {"PLA", "PETG", "ABS", "TPU", ""};
static const char *const PRESSURE[] = {"0.04", "0.025", "1e-2", "-1", "abc", ""};

static void writeDatabase(void)
{
    FILE *f = fopen(dbPath, "w");
    if (f == NULL)
        fail("open the database file");
    switch (pick(20)) {
    case 0: fclose(f); unlink(dbPath); return;
    case 1: fputs("{\"result\": {\"list\": [", f); fclose(f); return;
    case 2: fputs("{\"result\": {\"list\": 5}}", f); fclose(f); return;
    }
    int n = pick(9);
    fputs("{\"result\": {\"list\": [", f);
    for (int i = 0; i < n; i++) {
        fprintf(f, "%s{\"base\": {\"id\": ", i > 0 ? ", " : "");
        if (pick(40) == 0)
            fputs("{\"x\": 1}", f);
        else
            fprintf(f, "\"%u\"", pick(6));
        fprintf(f, ", \"name\": \"Name%u\", \"meterialType\": \"%s\"}", pick(9), TYPES[pick(5)]);
        if (pick(5) != 0) {
            fputs(", \"kvParam\": {", f);
            if (pick(4) != 0)
                fprintf(f, "\"pressure_advance\": \"%s\"", PRESSURE[pick(pick(8) == 0 ? 6 : 4)]);
            fputc('}', f);
        }
        fputc('}', f);
    }
    fputs("]}}", f);
    fclose(f);
}

static void array(FILE *f, const char *key, int n, int kind)
{
    fprintf(f, "\"%s\": [", key);
    for (int i = 0; i < n; i++) {
        if (i > 0)
            fputs(", ", f);
        switch (pick(12)) {
        case 0: fputs("\"-1\"", f); break;
        case 1: fputs("\"\"", f); break;
        case 2: fprintf(f, "%u", pick(100)); break;
        case 3: fputs(pick(10) == 0 ? "{\"o\": 1}" : "\"x\"", f); break;
        default:
            if (kind == 0)
                fprintf(f, "\"0%06X\"", pick(0x1000000));
            else if (kind == 1)
                fprintf(f, "\"1%u\"", pick(6));
            else
                fprintf(f, "\"v%u\"", pick(9));
        }
    }
    fputc(']', f);
}

static void writeTnData(void)
{
    FILE *f = fopen(tnPath, "w");
    if (f == NULL)
        fail("open the slot data file");
    if (pick(20) == 0) {
        fclose(f);
        unlink(tnPath);
        return;
    }
    fputs("{\"base_data\": {", f);
    int boxes = pick(5);
    for (int b = 0; b < boxes; b++) {
        int n = pick(5);
        fprintf(f, "%s\"%s%u\": {", b > 0 ? ", " : "", pick(8) == 0 ? "X" : "T", b + 1);
        array(f, "vender", n, 2);
        fputs(", ", f);
        array(f, "remain_len", pick(4) == 0 ? n - (n > 0) : n, 2);
        fputs(", ", f);
        array(f, "color_value", n, 0);
        fputs(", ", f);
        array(f, "material_type", n, 1);
        fputc('}', f);
    }
    fputs("}, \"tnn_map\": {", f);
    int keys = pick(8);
    for (int k = 0; k < keys; k++)
        fprintf(f, "%s\"T%u%c\": \"T%u%c\"", k > 0 ? ", " : "", 1 + pick(4), 'A' + pick(4), 1 + pick(4),
                'A' + pick(4));
    fputs("}}", f);
    fclose(f);
}

static std::string tCommand(void)
{
    static const char *const ODD[] = {"T", "", "Tx", "T-1", "T99", "t3"};
    if (pick(6) == 0)
        return ODD[pick(6)];
    return "T" + std::to_string(pick(20));
}

static std::string key(void)
{
    static const char *const ODD[] = {"T1", "T1AB", "X1A", "T0A", "T5A", "T1@", "T1E", ""};
    if (pick(4) == 0)
        return ODD[pick(8)];
    std::string k = "T";
    k += (char)('1' + pick(4));
    k += (char)('A' + pick(4));
    return k;
}

#define GUARDED(tag, ...)                                                                                             \
    try {                                                                                                             \
        __VA_ARGS__                                                                                                   \
    } catch (std::exception & e) {                                                                                    \
        fprintf(trace, "%s THROW ", tag);                                                                             \
        text(e.what());                                                                                               \
        fputc('\n', trace);                                                                                           \
    }

static void runCase(const side &s, int index)
{
    fprintf(trace, "CASE %d\n", index);
    writeDatabase();
    writeTnData();
    MaterialDatabaseHandle *db = NULL;
    GUARDED("MATERIAL", db = s.material(dbPath);)
    for (int i = 0; db != NULL && i < 6; i++) {
        std::string id = std::to_string(pick(7)), type = TYPES[pick(5)];
        GUARDED("TYPE", char *r = db->getMaterialType(db, id.c_str()); fprintf(trace, "TYPE %s ", id.c_str());
                text(r); fputc('\n', trace); free(r);)
        GUARDED("NAME", char *r = db->getMaterialName(db, id.c_str()); fprintf(trace, "NAME %s ", id.c_str());
                text(r); fputc('\n', trace); free(r);)
        GUARDED("PA", fprintf(trace, "PA %s ", id.c_str()); bits(db->getPressureAdvance(db, id.c_str()));
                fputc('\n', trace);)
        GUARDED("PATYPE", fprintf(trace, "PATYPE %s ", type.c_str());
                bits(db->getPressureAdvanceByType(db, type.c_str())); fputc('\n', trace);)
    }
    if (db != NULL && pick(4) == 0) {
        db->dump(db);
        fflush(stdout);
        fputs("DUMPDB\n", trace);
    }
    if (db != NULL)
        db->destroy(db);
    TnDataHandle *tn = NULL;
    GUARDED("PAFILE", tn = s.paFile(tnPath, dbPath);)
    for (int i = 0; tn != NULL && i < 8; i++) {
        std::string t = tCommand(), k = key();
        GUARDED("SLOT", SlotDataC slot = tn->getSlotData(tn, t.c_str()); fputs("SLOT ", trace); text(t.c_str());
                fputs(" -> ", trace); text(slot.vender); fputc('|', trace); text(slot.remainLength); fputc('|', trace);
                text(slot.colorValue); fputc('|', trace); text(slot.materialType); fputc('|', trace);
                text(slot.materialName); fputc('|', trace); bits(slot.pressureAdvance); fputc('\n', trace);
                free(slot.vender); free(slot.remainLength); free(slot.colorValue); free(slot.materialType);
                free(slot.materialName);)
        GUARDED("MAPPED", char *r = tn->getMappedKey(tn, t.c_str()); fputs("MAPPED ", trace); text(t.c_str());
                fputs(" -> ", trace); text(r); fputc('\n', trace); free(r);)
        GUARDED("TCMD", char *r = tn->keyToTCommand(tn, k.c_str()); fputs("TCMD ", trace); text(k.c_str());
                fputs(" -> ", trace); text(r); fputc('\n', trace); free(r);)
    }
    if (tn != NULL && pick(3) == 0) {
        tn->dump(tn);
        fputs("DUMPTN\n", trace);
    }
    if (tn != NULL)
        tn->destroy(tn);
}

__attribute__((constructor)) static void diffMain(void)
{
    const char *sideName = getenv("K2_TD_SIDE"), *dir = getenv("K2_TD_DIR"), *tracePath = getenv("K2_TD_TRACE");
    const char *cases = getenv("K2_TD_CASES"), *seedText = getenv("K2_TD_SEED");
    if (sideName == NULL || dir == NULL || tracePath == NULL || cases == NULL || seedText == NULL)
        fail("K2_TD_SIDE, K2_TD_DIR, K2_TD_TRACE, K2_TD_CASES and K2_TD_SEED are required");
    const side stockSide = {(MaterialDatabaseHandle * (*)(const char *))0x17e978,
                            (TnDataHandle * (*)(const char *, const char *))0x17ee4c};
    const side oursSide = {new_material, new_pa_file};
    const side *s = strcmp(sideName, "stock") == 0 ? &stockSide : strcmp(sideName, "ours") == 0 ? &oursSide : NULL;
    int n = atoi(cases);
    if (s == NULL || n <= 0 || n > 100000)
        fail("K2_TD_SIDE is stock or ours, K2_TD_CASES 1..100000");
    if (snprintf(dbPath, sizeof dbPath, "%s/material_database.json", dir) >= (int)sizeof dbPath ||
        snprintf(tnPath, sizeof tnPath, "%s/tn_data.json", dir) >= (int)sizeof tnPath)
        fail("K2_TD_DIR is too long");
    trace = fopen(tracePath, "w");
    if (trace == NULL)
        fail("open the trace");
    setvbuf(trace, NULL, _IOLBF, 0);
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = crashed;
    sa.sa_flags = SA_SIGINFO;
    for (int sig : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT})
        sigaction(sig, &sa, NULL);
    seed = (uint32_t)strtoul(seedText, NULL, 0) | 1;
    for (int i = 0; i < n; i++)
        runCase(*s, i);
    fprintf(trace, "END %d cases\n", n);
    fclose(trace);
    fflush(stdout);
    fflush(stderr);
    _exit(0);
}
