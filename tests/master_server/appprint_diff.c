/* Replay of AppPrint.c's faults that write a board's firmware: preloaded into stock master-server under qemu-arm, this
 * constructor hands the same faults to stock's AppPrintSetFault (0xfa148) and to ours and compares the traces: log lines,
 * shell commands, sleeps, threads, frames to the controller. No command runs: system() is the recorder below. The
 * thread's body runs after the call that starts it. Exits before main. */
#include "AppPrint.c"

#include <stdarg.h>
#include <sys/mman.h>
#include <sys/syscall.h>

#define TRACE 8192

typedef struct {
    int code;
    const char *msg;
    const char *versions; /* /tmp/.mcu_version; NULL when the file is missing */
    int uptime;           /* s since power-on */
    bool noThread;        /* pthread_create fails */
    bool noController;
} Case;

typedef void (*SetFault)(int code, char *msg, char *value, int errOverride);

static char traces[2][TRACE];
static char *trace = traces[0];
static const Case *current; /* NULL while the start-up code of the other libraries runs */
static void *(*threadBody)(void *);
static void *threadArg;

static void note(const char *format, ...)
{
    size_t used = strlen(trace);
    va_list ap;

    va_start(ap, format);
    vsnprintf(trace + used, TRACE - used, format, ap);
    va_end(ap);
}

void logcImpl(int level, const char *location, const char *format, ...)
{
    char text[1024];
    va_list ap;

    va_start(ap, format);
    vsnprintf(text, sizeof(text), format, ap);
    va_end(ap);
    note("[%d %s] %s|", level, location, text);
}

int system(const char *cmd)
{
    note("system(%s)|", cmd);
    return 0;
}

unsigned int sleep(unsigned int seconds)
{
    note("sleep(%u)|", seconds);
    return 0;
}

int pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*start)(void *), void *arg)
{
    note("create(%s, %s, %d)|", attr == NULL ? "NULL" : "attr", arg == NULL ? "NULL" : "arg", current->noThread);
    *thread = 7;
    if (current->noThread)
        return 11;
    threadBody = start;
    threadArg = arg;
    return 0;
}

int pthread_detach(pthread_t thread)
{
    note("detach(%lu)|", (unsigned long)thread);
    return 0;
}

int pthread_setname_np(pthread_t thread, const char *name)
{
    (void)thread;
    note("name(%s)|", name);
    return 0;
}

int clock_gettime(clockid_t clock, struct timespec *now)
{
    if (current == NULL) /* one of them waits until the clock moves */
        return (int)syscall(SYS_clock_gettime, clock, now);
    now->tv_sec = current->uptime;
    now->tv_nsec = 0;
    return 0;
}

struct json_object *json_object_from_file(const char *path)
{
    note("read(%s)|", path);
    return current->versions != NULL ? json_tokener_parse(current->versions) : NULL;
}

/* The end of every fault that has no cure of its own. */
bool FaultCodeCheckForErrorManager(int *code, char *msg, char *value, bool *isProcessed)
{
    note("check(%d, %s, %s, %d)|", *code, msg, value != NULL ? value : "NULL", *isProcessed);
    return false;
}

void GcodeCmdResAnlSetQueryConfigfile(bool query)
{
    note("query(%d)|", query);
}

void GcodeCmdResAnlSetPowerLossCheck(bool check)
{
    note("powerLoss(%d)|", check);
}

void PrintControlClearSerialPending(void)
{
    note("clearPending|");
}

int PrintControlFlushRequests(void)
{
    note("flush|");
    return 0;
}

int SocketKlipperDisconnect(void)
{
    note("disconnect|");
    return 0;
}

struct timespec SystemCmdGetClock(void)
{
    return ((struct timespec(*)(void))0x1a78bc)();
}

/* Stock calls these inside its own program: their first words become a jump to the recorders above. */
static const struct {
    uint32_t entry;
    void *recorder;
} redirects[] = {
    {0x9c258, (void *)FaultCodeCheckForErrorManager},      {0x5f480, (void *)GcodeCmdResAnlSetQueryConfigfile},
    {0x5f4d8, (void *)GcodeCmdResAnlSetPowerLossCheck},    {0xa38bc, (void *)PrintControlClearSerialPending},
    {0xaa25c, (void *)PrintControlFlushRequests},          {0x52498, (void *)SocketKlipperDisconnect},
};

static void redirect(void)
{
    uintptr_t size = (uintptr_t)sysconf(_SC_PAGESIZE);

    for (size_t i = 0; i < sizeof(redirects) / sizeof(redirects[0]); i++) {
        uint32_t *code = (uint32_t *)(uintptr_t)redirects[i].entry;
        uintptr_t page = (uintptr_t)code & ~(size - 1);

        if (mprotect((void *)page, (uintptr_t)(code + 2) - page, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
            printf("ERROR mprotect %#x\n", redirects[i].entry);
            fflush(stdout);
            _exit(2);
        }
        code[0] = 0xe51ff004; /* ldr pc, [pc, #-4] */
        code[1] = (uint32_t)(uintptr_t)redirects[i].recorder;
        __builtin___clear_cache((char *)code, (char *)(code + 2));
    }
}

static int recordSend(void *msg, size_t len)
{
    const int *head = msg;

    note("send(%zu: %d %d %d %d)|", len, head[0], head[1], head[2], head[3]);
    return 0;
}

static ManagerHandle controller = {0, recordSend};

#define FULL "{\"mcu0\": {\"version\": \"1\"}, \"noz0\": {\"version\": \"2\"}, \"bed0\": {\"version\": \"3\"}}"
#define PAST "Rescheduled timer in the past"

static const Case cases[] = {
    /* which codes start it, and for which board */
    {2342, "none", FULL, 100, false, false},
    {2343, "main", FULL, 100, false, false},
    {2344, "nozzle", FULL, 100, false, false},
    {2345, "bed", FULL, 100, false, false},
    {2346, "none", FULL, 100, false, false},
    {2297, "none", FULL, 100, false, false},
    {2298, "restart", FULL, 100, false, false},
    {2298, "restart", FULL, 100, false, true},
    {2299, "none", FULL, 100, false, false},
    {2002, "none", FULL, 100, false, false},
    {2003, "ignored", FULL, 100, false, false},
    {2004, "none", FULL, 100, false, false},
    {0, "", FULL, 100, false, false},
    /* the timer in the past: only in the first minute, the last board named wins, none named keeps the one before */
    {2092, "'mcu' " PAST, FULL, 5, false, false},
    {2093, "'mcu' " PAST, FULL, 5, false, false},
    {2093, PAST, FULL, 5, false, false},
    {2093, "'mcu nozzle_mcu' " PAST, FULL, 5, false, false},
    {2093, PAST, FULL, 5, false, false},
    {2093, "'mcu leveling_mcu' " PAST, FULL, 5, false, false},
    {2093, "'mcu' 'mcu nozzle_mcu' " PAST, FULL, 5, false, false},
    {2093, "'mcu leveling_mcu' 'mcu nozzle_mcu' 'mcu' " PAST, FULL, 5, false, false},
    {2093, "'mcu' " PAST, FULL, 59, false, false},
    {2093, "'mcu nozzle_mcu' " PAST, FULL, 60, false, false},
    {2093, "'mcu nozzle_mcu' " PAST, FULL, 61, false, false},
    {2094, "'mcu' " PAST, FULL, 5, false, false},
    /* no thread */
    {2343, "main", FULL, 100, true, false},
    {2093, "'mcu leveling_mcu' " PAST, FULL, 5, true, false},
    /* what holds it back: the version file is there and does not name the board's version */
    {2343, "main", NULL, 100, false, false},
    {2344, "nozzle", NULL, 100, false, false},
    {2345, "bed", NULL, 100, false, false},
    {2343, "main", "{}", 100, false, false},
    {2344, "nozzle", "{}", 100, false, false},
    {2345, "bed", "{}", 100, false, false},
    {2343, "main", "{\"mcu0\": {}}", 100, false, false},
    {2344, "nozzle", "{\"noz0\": {}}", 100, false, false},
    {2345, "bed", "{\"bed0\": {}}", 100, false, false},
    {2343, "main", "{\"mcu0\": {\"version\": \"\"}}", 100, false, false},
    {2344, "nozzle", "{\"noz0\": {\"version\": \"\"}}", 100, false, false},
    {2345, "bed", "{\"bed0\": {\"version\": \"\"}}", 100, false, false},
    {2343, "main", "{\"mcu0\": {\"version\": \"1\"}}", 100, false, false},
    {2344, "nozzle", "{\"noz0\": {\"version\": \"2\"}}", 100, false, false},
    {2345, "bed", "{\"bed0\": {\"version\": \"3\"}}", 100, false, false},
};

#define CASES (sizeof(cases) / sizeof(cases[0]))

static void run(SetFault setFault, const char *handshake)
{
    *(ManagerHandle *volatile *)0x46472c = current->noController ? NULL : &controller;
    threadBody = NULL;
    setFault(current->code, (char *)current->msg, NULL, 0);
    if (threadBody != NULL)
        note("thread returns %p|", threadBody(threadArg));
    note("handshake %d", *handshake);
}

__attribute__((constructor)) static void replay(void)
{
    int bad = 0, flashes = 0;

    redirect();
    for (size_t i = 0; i < CASES; i++) {
        current = &cases[i];
        memset(traces, 0, sizeof(traces));
        trace = traces[0];
        run((SetFault)0xfa148, (const char *)0x456c3c);
        trace = traces[1];
        run(AppPrintSetFault, &isHandshakePending);
        int same = strcmp(traces[0], traces[1]) == 0;
        bad += !same;
        flashes += strstr(traces[0], "system(FORCE=") != NULL;
        printf("%s case %zu | stock %s | ours %s\n", same ? "OK" : "MISMATCH", i, traces[0], traces[1]);
    }
    printf("COVERAGE flashes %d\n", flashes);
    printf("TOTAL %zu MISMATCH %d\n", CASES, bad);
    fflush(stdout);
    _exit(bad != 0 || flashes == 0);
}
