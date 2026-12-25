/* Colour match differential: preloaded into stock master-server under qemu-arm, this constructor runs one side
 * (K2_CM_SIDE stock: stock's colour match by its 1.1.8.0 entries; ours: programs/master_server/Control/MultiColor) through
 * K2_CM_CASES generated cases from one seed, writes a trace (calls, results, logs, rewritten files) and exits before
 * main. */
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>

#include <string>

#include "FileManager.h"
#include "ShareState.h"
#include "colorMatch.hpp"
#include "colourDistance.h"
#include "open_contracts.hpp"

static FILE *trace;
static char localPath[512], udiskPath[512], listPath[512];
static int udiskMounted;
static uint32_t seed;

static void fail(const char *what)
{
    fprintf(stderr, "colormatch_diff: %s\n", what);
    _exit(2);
}

static void crashed(int sig, siginfo_t *info, void *context)
{
    const mcontext_t &m = ((ucontext_t *)context)->uc_mcontext;
    char line[128];
    int n = snprintf(line, sizeof line, "colormatch_diff: signal %d at pc %#lx lr %#lx address %p\n", sig, m.arm_pc,
                     m.arm_lr, info->si_addr);
    if (n > 0 && write(2, line, (size_t)n < sizeof line ? (size_t)n : sizeof line - 1) < 0)
        _exit(4);
    int maps = open("/proc/self/maps", O_RDONLY);
    char buf[4096];
    ssize_t got;
    while (maps >= 0 && (got = read(maps, buf, sizeof buf)) > 0)
        if (write(2, buf, (size_t)got) < 0)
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

/* Each stock entry below is overwritten with "ldr pc, [pc, #-4]; .word stub", so stock's own calls land in the stub. */
static void patch(uintptr_t entry, void (*target)())
{
    uintptr_t page = entry & ~(uintptr_t)0xfff;
    if (mprotect((void *)page, 0x2000, PROT_READ | PROT_WRITE | PROT_EXEC) != 0)
        fail("mprotect");
    uint32_t *p = (uint32_t *)entry;
    p[0] = 0xe51ff004;
    p[1] = (uint32_t)(uintptr_t)target;
    __builtin___clear_cache((char *)p, (char *)(p + 2));
}

extern "C" {
char *FileManagerGetMntSDCARDPath(void)
{
    return (char *)"/mnt/UDISK/creality/local_gcode";
}

char *FileManagerGetLocalGcodeFileInfoPath(void)
{
    return localPath;
}

char *FileManagerGetUdiskGcodeFileInfoPath(void)
{
    return udiskPath;
}

DeviceState ShareStateGetDeviceState(void)
{
    DeviceState state;
    memset(&state, 0, sizeof state);
    state.udiskMounted[0] = udiskMounted;
    return state;
}
}

struct side {
    void (*add)(colorMatch *, std::string, const std::string &, const std::string &, bool);
    void (*snapshot)(colorMatch *);
    void (*update)(colorMatch *, std::string, const std::string &, const std::string &);
    bool (*remove)(colorMatch *, std::string);
    bool (*removeBox)(colorMatch *, const std::string &);
    std::string (*getMatchResult)(colorMatch *, const std::string &, const std::string &);
    void (*setDirty)(colorMatch *);
    void (*request)(colorMatch *, const char *, int *);
    void (*dump)(colorMatch *);
    double (*distance)(const char *, const char *);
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

static const char *const PALETTE[] = {"000000", "ffffff", "ff0000", "00ff00", "0000ff", "fe0000", "7f7f7f",
                                      "123456", "abcdef", "c0c0c0", "800080", "ffa500"};
static const char *const TYPES[] = {"PLA", "PETG", "ABS", "PLA-CF", "TPU", ""};

static std::string rgb(void)
{
    char buf[8];
    if (pick(3) == 0)
        snprintf(buf, sizeof buf, "%06x", (unsigned)(next() & 0xffffff));
    else
        snprintf(buf, sizeof buf, "%s", PALETTE[pick(sizeof PALETTE / sizeof *PALETTE)]);
    return buf;
}

/* The box's form is '#0rrggbb', a gcode file's '#rrggbb'; a few of each kind are malformed. */
static std::string colour(bool box)
{
    switch (pick(16)) {
    case 0: return "";
    case 1: return box ? "#" + rgb() : "#0" + rgb();
    case 2: return box ? "#0zz" + rgb().substr(2) : "#zz" + rgb().substr(2);
    case 3: return box ? "-0ffffff" : "-ffffff";
    case 4: return box ? "#0" + rgb() + "0" : "#" + rgb() + "0";
    default: return box ? "#0" + rgb() : "#" + rgb();
    }
}

static std::string type(void)
{
    return TYPES[pick(sizeof TYPES / sizeof *TYPES)];
}

static std::string slotKey(void)
{
    if (pick(20) == 0)
        return pick(2) ? "X" : "";
    std::string key = "T";
    key += (char)('0' + pick(6));
    key += (char)('A' + pick(5));
    return key;
}

static std::string joined(int n, bool colours, bool box)
{
    std::string s;
    for (int i = 0; i < n; i++) {
        if (i > 0)
            s += ';';
        if (pick(8) == 0)
            continue;
        s += colours ? colour(box) : type();
    }
    return s;
}

static void fileEntry(FILE *f, int depth)
{
    int n = pick(5);
    fputc('[', f);
    for (int i = 0; i < n; i++) {
        if (i > 0)
            fputc(',', f);
        if (depth < 2 && pick(5) == 0) {
            fputs("{\"type\":4,\"name\":\"dir\",\"file\":", f);
            fileEntry(f, depth + 1);
            fputc('}', f);
            continue;
        }
        int parts = pick(4);
        const char *root = pick(4) == 0 ? "/mnt/exUDISK/gcode" : "/mnt/UDISK/creality/local_gcode";
        fprintf(f, "{\"type\":1,\"path\":\"%s/f%u.gcode\",\"name\":\"f%u.gcode\"", root, next() % 100, next() % 100);
        if (pick(10) != 0)
            fprintf(f, ",\"materialColors\":\"%s\"", joined(parts, true, false).c_str());
        if (pick(10) != 0)
            fprintf(f, ",\"material\":\"%s\"", joined(parts + (pick(6) == 0), false, false).c_str());
        fputc('}', f);
    }
    fputc(']', f);
}

static void writeList(const char *path)
{
    if (pick(8) == 0) {
        unlink(path);
        return;
    }
    FILE *f = fopen(path, "w");
    if (f == NULL)
        fail("open a list file");
    fileEntry(f, 0);
    fclose(f);
}

static void showFile(const char *tag, const char *path)
{
    FILE *f = fopen(path, "r");
    fprintf(trace, "%s ", tag);
    if (f == NULL) {
        fputs("(none)\n", trace);
        return;
    }
    char buf[1024];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf - 1, f)) > 0) {
        buf[n] = 0;
        text(buf);
    }
    fclose(f);
    fputc('\n', trace);
}

static void runCase(const side &s, int index)
{
    for (int i = 0; i < 20; i++) {
        std::string a = colour(false), b = colour(true);
        const char *pa = pick(30) == 0 ? NULL : a.c_str(), *pb = pick(30) == 0 ? NULL : b.c_str();
        if (pick(10) == 0)
            pb = pa;
        double d = s.distance(pa, pb);
        uint64_t bits;
        memcpy(&bits, &d, sizeof bits);
        fputs("DIST ", trace);
        text(pa);
        fputc(' ', trace);
        text(pb);
        fprintf(trace, " %016llx\n", (unsigned long long)bits);
    }
    colorMatch *m = new colorMatch;
    fprintf(trace, "CASE %d\n", index);
    for (int op = 0; op < 30; op++) {
        uint32_t r = pick(100);
        if (r < 40) {
            std::string k = slotKey(), c = colour(true), t = type();
            bool f = pick(2);
            s.add(m, k, c, t, f);
            fputs("ADD ", trace);
            text(k.c_str());
            fputc(' ', trace);
            text(c.c_str());
            fputc(' ', trace);
            text(t.c_str());
            fprintf(trace, " %d\n", f);
        } else if (r < 48) {
            std::string k = slotKey();
            bool removed = s.remove(m, k);
            fputs("REMOVE ", trace);
            text(k.c_str());
            fprintf(trace, " -> %d\n", removed);
        } else if (r < 53) {
            std::string b = slotKey().substr(0, pick(4));
            bool removed = s.removeBox(m, b);
            fputs("REMOVEBOX ", trace);
            text(b.c_str());
            fprintf(trace, " -> %d\n", removed);
        } else if (r < 58) {
            std::string k = slotKey(), c = colour(true), t = type();
            s.update(m, k, c, t);
            fputs("UPDATE ", trace);
            text(k.c_str());
            fputc('\n', trace);
        } else if (r < 63) {
            s.setDirty(m);
            fputs("DIRTY\n", trace);
        } else if (r < 70) {
            s.snapshot(m);
            fputs("SNAPSHOT\n", trace);
        } else if (r < 85) {
            int n = pick(6);
            std::string c = joined(n, true, false), t = joined(pick(6) == 0 ? n + 1 : n, false, false);
            std::string result = s.getMatchResult(m, c, t);
            fputs("RESULT ", trace);
            text(c.c_str());
            fputc('|', trace);
            text(t.c_str());
            fputs(" -> ", trace);
            text(result.c_str());
            fputc('\n', trace);
        } else if (r < 98) {
            bool given = pick(3) != 0;
            int count = (int)pick(3);
            udiskMounted = pick(2);
            writeList(given ? listPath : localPath);
            if (!given)
                writeList(udiskPath);
            s.request(m, given ? listPath : NULL, pick(5) == 0 ? NULL : &count);
            fprintf(trace, "REQUEST %s udisk %d count %d\n", given ? "path" : "null", udiskMounted, count);
            showFile("FILE", given ? listPath : localPath);
            if (!given)
                showFile("UDISK", udiskPath);
        } else {
            s.dump(m);
            fputs("DUMP\n", trace);
        }
    }
    delete m;
}

__attribute__((constructor)) static void diffMain(void)
{
    const char *sideName = getenv("K2_CM_SIDE"), *dir = getenv("K2_CM_DIR"), *tracePath = getenv("K2_CM_TRACE");
    const char *cases = getenv("K2_CM_CASES"), *seedText = getenv("K2_CM_SEED");
    if (sideName == NULL || dir == NULL || tracePath == NULL || cases == NULL || seedText == NULL)
        fail("K2_CM_SIDE, K2_CM_DIR, K2_CM_TRACE, K2_CM_CASES and K2_CM_SEED are required");
    const side stockSide = {
        (void (*)(colorMatch *, std::string, const std::string &, const std::string &, bool))0x18cc2c,
        (void (*)(colorMatch *))0x18cd6c,
        (void (*)(colorMatch *, std::string, const std::string &, const std::string &))0x18cf50,
        (bool (*)(colorMatch *, std::string))0x18cff4,
        (bool (*)(colorMatch *, const std::string &))0x18d0b8,
        (std::string(*)(colorMatch *, const std::string &, const std::string &))0x18d828,
        (void (*)(colorMatch *))0x18ddfc,
        (void (*)(colorMatch *, const char *, int *))0x18e60c,
        (void (*)(colorMatch *))0x18e6d4,
        (double (*)(const char *, const char *))0x104d80,
    };

    const side oursSide = {
        [](colorMatch *m, std::string k, const std::string &c, const std::string &t, bool f) { m->add(k, c, t, f); },
        [](colorMatch *m) { m->snapshot(); },
        [](colorMatch *m, std::string k, const std::string &c, const std::string &t) { m->update(k, c, t); },
        [](colorMatch *m, std::string k) { return m->remove(k); },
        [](colorMatch *m, const std::string &b) { return m->removeBox(b); },
        [](colorMatch *m, const std::string &c, const std::string &t) { return m->getMatchResult(c, t); },
        [](colorMatch *m) { m->setDirty(); },
        [](colorMatch *m, const char *p, int *n) { m->request(p, n); },
        [](colorMatch *m) { m->dump(); },
        colourDistance,
    };

    const side *s = strcmp(sideName, "stock") == 0 ? &stockSide : strcmp(sideName, "ours") == 0 ? &oursSide : NULL;
    int n = atoi(cases);
    if (s == NULL || n <= 0 || n > 100000)
        fail("K2_CM_SIDE is stock or ours, K2_CM_CASES 1..100000");
    if (snprintf(localPath, sizeof localPath, "%s/local.json", dir) >= (int)sizeof localPath ||
        snprintf(udiskPath, sizeof udiskPath, "%s/udisk.json", dir) >= (int)sizeof udiskPath ||
        snprintf(listPath, sizeof listPath, "%s/list.json", dir) >= (int)sizeof listPath)
        fail("K2_CM_DIR is too long");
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
    patch(0x1a51a0, (void (*)())FileManagerGetMntSDCARDPath);
    patch(0x1a5134, (void (*)())FileManagerGetLocalGcodeFileInfoPath);
    patch(0x1a5164, (void (*)())FileManagerGetUdiskGcodeFileInfoPath);
    patch(0x3ec2c, (void (*)())ShareStateGetDeviceState);
    seed = (uint32_t)strtoul(seedText, NULL, 0) | 1;
    for (int i = 0; i < n; i++)
        runCase(*s, i);
    fprintf(trace, "END %d cases\n", n);
    fclose(trace);
    _exit(0);
}
