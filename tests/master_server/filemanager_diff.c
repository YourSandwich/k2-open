/* FileManager.c replay: preloaded into stock master-server 1.1.8.0 under qemu-arm (bwrap: /mnt and /tmp scratch), this
 * constructor runs stock's FileManager.c entries by address and ours on the same inputs: the table through every
 * getter, the work dirs, writes, reads and sizes. Each case's results, file bytes, log lines and shell commands are
 * compared; commands are recorded with a scripted result and never run. */
#define _GNU_SOURCE
#include <ftw.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "FileManager.h"

#define STOCK(type, address) ((type)(uintptr_t)(address))

typedef int (*IntFn)(void);
typedef unsigned int (*WriteFn)(const char *path, const char *data, int size);
typedef unsigned int (*ReadFn)(const char *path, char *buf, unsigned int size);
typedef int (*SizeFn)(const char *path);
typedef const char *(*GetFn)(void);

typedef struct Api {
    IntFn init;
    IntFn makeWorkDirs;
    WriteFn write;
    ReadFn read;
    SizeFn size;
} Api;

#define GETTER(entry, fn, bytes) static const char *wrap_##fn(void) { return fn(); }
#include "getters.inc"
#undef GETTER

static const struct {
    uintptr_t stock;
    GetFn ours;
    size_t bytes;
    const char *name;
} getters[] = {
#define GETTER(entry, fn, bytes) {entry, wrap_##fn, bytes, #fn},
#include "getters.inc"
#undef GETTER
};

static const Api api[2] = {
    {STOCK(IntFn, 0x1a2f5c), STOCK(IntFn, 0x1a4a50), STOCK(WriteFn, 0x1a4c18), STOCK(ReadFn, 0x1a4ce8),
     STOCK(SizeFn, 0x1a4dd8)},
    {FileManagerInit, FileManagerMakeWorkDirs, FileManagerWriteFile, FileManagerReadFile, FileManagerGetFileSize},
};

static unsigned char obs[2][1 << 17];
static size_t obsLen[2];
static int side;
static int popenFails;
static int total;
static int mismatches;

static void put(const void *data, size_t n)
{
    if (obsLen[side] + n > sizeof(obs[side])) {
        printf("observation overflow\n");
        fflush(stdout);
        _exit(2);
    }
    memcpy(obs[side] + obsLen[side], data, n);
    obsLen[side] += n;
}

static void putf(const char *format, ...)
{
    char text[1200];
    va_list ap;
    int n;

    va_start(ap, format);
    n = vsnprintf(text, sizeof(text), format, ap);
    va_end(ap);
    put(text, n < 0 ? 0 : (size_t)n < sizeof(text) ? (size_t)n : sizeof(text) - 1);
}

void logcImpl(int level, const char *location, const char *format, ...)
{
    char text[1024];
    va_list ap;

    va_start(ap, format);
    vsnprintf(text, sizeof(text), format, ap);
    va_end(ap);
    putf("log %d %s %s|", level, location, text);
}

FILE *popen(const char *command, const char *type)
{
    int fds[2];

    putf("popen %s %s|", command, type);
    if (popenFails || pipe(fds) != 0)
        return NULL;
    close(fds[1]);
    return fdopen(fds[0], "r");
}

int pclose(FILE *stream)
{
    putf("pclose|");
    fclose(stream);
    return 0;
}

/* Fills the stack the called entry's frame will take, so a value it reads unset reads the same on both sides. */
__attribute__((noinline)) static void paintStack(void)
{
    unsigned char area[0x4000];

    memset(area, 0xa5, sizeof(area));
    __asm__ volatile("" : : "r"(area) : "memory");
}

static int removeEntry(const char *path, const struct stat *st, int flag, struct FTW *ftw)
{
    (void)st;
    (void)flag;
    (void)ftw;
    return remove(path);
}

static void removeTree(const char *path)
{
    nftw(path, removeEntry, 16, FTW_DEPTH | FTW_PHYS);
}

static void writeBytes(const char *path, const void *data, size_t n)
{
    FILE *fp = fopen(path, "wb");

    if (fp == NULL || fwrite(data, 1, n, fp) != n || fclose(fp) != 0) {
        printf("fixture write failed: %s\n", path);
        fflush(stdout);
        _exit(2);
    }
}

static void putFile(const char *path)
{
    static unsigned char bytes[8192];
    FILE *fp = fopen(path, "rb");
    size_t n;

    if (fp == NULL) {
        putf("file %s absent|", path);
        return;
    }
    n = fread(bytes, 1, sizeof(bytes), fp);
    fclose(fp);
    putf("file %s %zu|", path, n);
    put(bytes, n);
}

static void putDirs(void)
{
    static const char *const dirs[] = {"/mnt/UDISK/creality/tmp/pointCloud/", "/tmp/creality",
                                       "/mnt/UDISK/creality/gui/config"};
    struct stat st;
    size_t i;

    for (i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++)
        putf("dir %s %d|", dirs[i], stat(dirs[i], &st) == 0 && S_ISDIR(st.st_mode));
}

static void compare(const char *name)
{
    total++;
    if (obsLen[0] == obsLen[1] && memcmp(obs[0], obs[1], obsLen[0]) == 0)
        return;
    mismatches++;
    printf("MISMATCH %s: stock %zu bytes, ours %zu bytes\n  stock: %.300s\n  ours:  %.300s\n", name, obsLen[0],
           obsLen[1], (const char *)obs[0], (const char *)obs[1]);
}

static void begin(void)
{
    obsLen[0] = obsLen[1] = 0;
}

static void caseTable(void)
{
    size_t i;
    const char *p;

    begin();
    for (side = 0; side < 2; side++) {
        paintStack();
        putf("init %d|", api[side].init());
    }
    compare("init");
    for (i = 0; i < sizeof(getters) / sizeof(getters[0]); i++) {
        begin();
        for (side = 0; side < 2; side++) {
            p = side == 0 ? STOCK(GetFn, getters[i].stock)() : getters[i].ours();
            put(p, getters[i].bytes != 0 ? getters[i].bytes : strlen(p) + 1);
        }
        compare(getters[i].name);
    }
}

static void caseWorkDirs(const char *name, int present, int fails)
{
    begin();
    for (side = 0; side < 2; side++) {
        removeTree("/mnt/UDISK/creality");
        removeTree("/tmp/creality");
        if (present) {
            mkdir("/mnt/UDISK/creality", 0755);
            mkdir("/mnt/UDISK/creality/tmp", 0755);
            mkdir("/mnt/UDISK/creality/tmp/pointCloud", 0755);
            mkdir("/mnt/UDISK/creality/gui", 0755);
            mkdir("/mnt/UDISK/creality/gui/config", 0755);
            mkdir("/tmp/creality", 0755);
        }
        popenFails = fails;
        paintStack();
        putf("dirs %d|", api[side].makeWorkDirs());
        popenFails = 0;
        putDirs();
    }
    compare(name);
}

static void caseWrite(const char *name, const char *path, int size)
{
    static const char before[] = "previous file content, longer than the shortest writes\n";
    static char data[6000];
    size_t i;

    for (i = 0; i < sizeof(data); i++)
        data[i] = (char)(i * 7 + 3);
    begin();
    for (side = 0; side < 2; side++) {
        writeBytes("/tmp/fm/w.bin", before, sizeof(before) - 1);
        paintStack();
        putf("write %u|", api[side].write(path, data, size));
        putFile(path);
    }
    compare(name);
}

static void caseRead(const char *name, const char *path, unsigned int size)
{
    static char buf[4096 + 64];

    begin();
    for (side = 0; side < 2; side++) {
        memset(buf, 0xa5, sizeof(buf));
        paintStack();
        putf("read %u|", api[side].read(path, buf, size));
        put(buf, size + 64);
    }
    compare(name);
}

static void caseSize(const char *name, const char *path)
{
    begin();
    for (side = 0; side < 2; side++) {
        paintStack();
        putf("size %d|", api[side].size(path));
    }
    compare(name);
}

__attribute__((constructor)) static void run(void)
{
    static const int writes[] = {0, 1, 1023, 1024, 1025, 2049, 5000};
    static const unsigned int files[] = {0, 1, 100, 1023, 1024, 1025, 3000};
    static const unsigned int buffers[] = {1, 2, 64, 1024, 1025, 4096};
    static char bytes[3000];
    char name[96];
    size_t i, j;

    removeTree("/tmp/fm");
    mkdir("/tmp/fm", 0755);
    caseTable();
    caseWorkDirs("dirs absent", 0, 0);
    caseWorkDirs("dirs present", 1, 0);
    caseWorkDirs("dirs absent, popen fails", 0, 1);
    for (i = 0; i < sizeof(writes) / sizeof(writes[0]); i++) {
        snprintf(name, sizeof(name), "write %d bytes over an older file", writes[i]);
        caseWrite(name, "/tmp/fm/w.bin", writes[i]);
    }
    caseWrite("write into a missing dir", "/tmp/fm/none/w.bin", 10);
    for (i = 0; i < sizeof(bytes); i++)
        bytes[i] = (char)(i * 13 + 1);
    for (i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        writeBytes("/tmp/fm/r.bin", bytes, files[i]);
        for (j = 0; j < sizeof(buffers) / sizeof(buffers[0]); j++) {
            snprintf(name, sizeof(name), "read a %u-byte file into %u bytes", files[i], buffers[j]);
            caseRead(name, "/tmp/fm/r.bin", buffers[j]);
        }
        snprintf(name, sizeof(name), "size of a %u-byte file", files[i]);
        caseSize(name, "/tmp/fm/r.bin");
    }
    caseRead("read a missing file", "/tmp/fm/none.bin", 64);
    caseSize("size of NULL", NULL);
    caseSize("size of a missing file", "/tmp/fm/none.bin");
    printf("TOTAL %d MISMATCH %d\n", total, mismatches);
    fflush(stdout);
    _exit(mismatches == 0 ? 0 : 1);
}
