/* Print core replay, preloaded into stock master-server under qemu-arm-static in its own namespaces (print_replay.sh).
 * It replaces main, runs stock's controlManager thread, hooks stock's klippy enqueue 0xa7d04 (requests recorded, sync
 * ones answered from the plan through stock's 0xebc78), injects the plan's inbound commands and state changes behind
 * corpus barriers, and records requests, log lines, manager frames and shell commands to $K2_PR_OUT, each with its
 * thread's start routine. No shell command runs. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/mman.h>
#include <sys/msg.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#define STOCK_ENQUEUE 0xa7d04u
#define STOCK_SYNC_POST 0xebc78u
#define STOCK_PATH_TABLE_INIT 0x19c57cu
#define STOCK_SHARESTATE_INIT 0x3e768u
#define STOCK_CONTROL_THREAD 0xeb564u
#define STOCK_CONTROL_SEND 0xeb928u
#define STOCK_CONTROL_HANDLE 0x44c150u
#define STOCK_CONTROL_QUEUE 0x236364u
#define STOCK_SET_STATE 0xec154u
#define STOCK_SET_MODE 0xec0c8u
#define STOCK_PARSE_CONFIGFILE 0x28e94u
#define STOCK_CAMERA_STATE 0x10f96cu
#define STOCK_PACK_MUTABLE 0x1a537cu
#define STOCK_PACK_GCODECMD 0x2ace4u
#define DESC_MUTABLE 0x1fd2e0u
#define DESC_GCODECMD 0x1af5ccu
#define KLIPPY_UDS "/tmp/klippy_uds"
#define STOCK_KLIPPY_NOT_READY 0x44da34u
#define STREAM_POLLS 16
#define MAX_STEPS 256
#define MAX_REPLIES 512
#define MAX_POPENS 512
#define MAX_LINE (1 << 20)
#define POLL_US 1000
#define BARRIER_POLLS 120000
#define QUIET_POLLS 3000
#define QUIET_CAP_POLLS 60000
#define MAX_OUT_LINES 200000
#define MAX_HANDSHAKES 64
#define SETTLE_POLLS 2000

struct Bytes {
    size_t len;
    unsigned char *data;
};

/* protobuf-c layouts as master-server's descriptors give them (MutableTypeData sizeof 64, GcodeCmd sizeof 24) */
struct Mutable {
    const void *desc;
    unsigned n_unknown;
    void *unknown;
    int has_bool_v, bool_v, has_int_v, int_v, has_double_v;
    double double_v;
    int has_bytes_v;
    struct Bytes bytes_v;
    int has_extension;
    struct Bytes extension;
};
struct GcodeCmd {
    const void *desc;
    unsigned n_unknown;
    void *unknown;
    int has_cmdStr;
    struct Bytes cmdStr;
};

enum StepKind { STEP_IN, STEP_STATE, STEP_MODE };
struct Step {
    enum StepKind kind;
    long line;
    long long epoch_us;
    int origin, cmd, value;
    char payload_kind;
    int int_v;
    struct Bytes bytes;
    int need_req, need_sync;
};
struct Reply {
    int mtype;
    long long epoch_us;
    char *text;
    int used;
};
struct Popen {
    char *prefix;
    struct Bytes out;
    int used;
};
struct Manager {
    uint32_t thread;
    int (*send)(void *msg, size_t len);
};
struct Start {
    void *(*fn)(void *);
    void *arg;
};

static struct Step steps[MAX_STEPS];
static int n_steps, end_req, end_sync;
static struct Reply replies[MAX_REPLIES];
static int n_replies;
static struct Popen popens[MAX_POPENS];
static int n_popens;
static char *config_text, *stream_text, *camera_text, *cut_tag;
static char *handshake_states[MAX_HANDSHAKES], *handshake_messages[MAX_HANDSHAKES];
static int n_handshakes;
static long long start_epoch_us = -1;
static volatile int cut_reached;
static pthread_mutex_t klippy_lock = PTHREAD_MUTEX_INITIALIZER;
static int klippy_fd = -1;
static int (*stock_enqueue)(const char *method, void *params, int mtype, int origin);
static volatile int handshakes_answered, handshake_success_logged, klippy_ready_logged, req_base, sync_base,
    inbound_seen;
static FILE *out;
static pthread_mutex_t out_lock = PTHREAD_MUTEX_INITIALIZER;
static volatile int seen_req, seen_sync, out_lines, overflowed;
static long long clock_base_us, clock_base_mono_us;
static pthread_mutex_t clock_lock = PTHREAD_MUTEX_INITIALIZER;
static __thread uintptr_t thread_start;

static void *next(const char *symbol)
{
    void *p = dlsym(RTLD_NEXT, symbol);
    if (p == NULL) {
        fprintf(stderr, "print_replay: no %s\n", symbol);
        _exit(3);
    }
    return p;
}

static void put_hex(const unsigned char *data, size_t len)
{
    size_t i;
    if (len == 0)
        fputc('-', out);
    for (i = 0; i < len; i++)
        fprintf(out, "%02x", data[i]);
}

/* No cancellation point while out_lock is held: stock cancels its threads, and its own logger has none there. */
static void record(const char *kind, const char *a, const char *b, const unsigned char *text, size_t len)
{
    char thread[24] = "replay";
    int cancel;
    if (thread_start != 0)
        snprintf(thread, sizeof(thread), "0x%" PRIxPTR, thread_start);
    pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &cancel);
    pthread_mutex_lock(&out_lock);
    if (out_lines < MAX_OUT_LINES) {
        fprintf(out, "%s\t%d\t%s\t%s\t%s\t", kind, out_lines, thread, a, b);
        put_hex(text, len);
        fputc('\n', out);
        out_lines++;
    } else if (!overflowed) {
        fprintf(out, "OVERFLOW\t%d\treplay\t-\t-\t-\n", out_lines);
        overflowed = 1;
    }
    pthread_mutex_unlock(&out_lock);
    pthread_setcancelstate(cancel, &cancel);
}

static long long mono_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
}

static long long virtual_us(void)
{
    long long v;
    pthread_mutex_lock(&clock_lock);
    v = clock_base_us + (mono_us() - clock_base_mono_us);
    pthread_mutex_unlock(&clock_lock);
    return v;
}

/* Forward only: stock reads the clock on several threads and never sees it go back. */
static void advance_clock(long long epoch_us)
{
    long long mono;
    pthread_mutex_lock(&clock_lock);
    mono = mono_us();
    if (epoch_us > clock_base_us + (mono - clock_base_mono_us)) {
        clock_base_us = epoch_us;
        clock_base_mono_us = mono;
    }
    pthread_mutex_unlock(&clock_lock);
}

/* ---- interposed library calls ---- */

int gettimeofday(struct timeval *tv, struct timezone *tz)
{
    long long v = virtual_us();
    (void)tz;
    tv->tv_sec = (time_t)(v / 1000000);
    tv->tv_usec = (suseconds_t)(v % 1000000);
    return 0;
}

time_t time(time_t *t)
{
    time_t v = (time_t)(virtual_us() / 1000000);
    if (t != NULL)
        *t = v;
    return v;
}

int usleep(useconds_t us)
{
    static int (*real)(useconds_t);
    if (real == NULL)
        real = (int (*)(useconds_t))next("usleep");
    return real(us > 2000 ? 2000 : us);
}

unsigned int sleep(unsigned int s)
{
    (void)s;
    usleep(2000);
    return 0;
}

static void *trampoline(void *p)
{
    struct Start s = *(struct Start *)p;
    free(p);
    thread_start = (uintptr_t)s.fn;
    return s.fn(s.arg);
}

int pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*fn)(void *), void *arg)
{
    static int (*real)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);
    struct Start *s = malloc(sizeof(*s));
    int rc;
    if (real == NULL)
        real = (int (*)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *))next("pthread_create");
    if (s == NULL)
        return EAGAIN;
    s->fn = fn;
    s->arg = arg;
    rc = real(thread, attr, trampoline, s);
    if (rc != 0)
        free(s);
    return rc;
}

void logcImpl(int level, const char *location, const char *format, ...)
{
    static char text[65536];
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    char lv[12];
    va_list ap;
    int n, cancel;
    pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, &cancel);
    pthread_mutex_lock(&lock);
    va_start(ap, format);
    n = vsnprintf(text, sizeof(text), format, ap);
    va_end(ap);
    snprintf(lv, sizeof(lv), "%d", level);
    record("LOG", lv, location, (const unsigned char *)text, n < 0 ? 0 : (size_t)n < sizeof(text) ? (size_t)n : sizeof(text) - 1);
    if (strcmp(location, "Control/GcodeCmdResAnl.c:3788") == 0) {
        klippy_ready_logged = 1;
    } else if (strcmp(location, "Control/Controller.c:1840") == 0) {
        inbound_seen++;
    } else if (strcmp(location, "Control/GcodeCmdResAnl.c:6009") == 0) {
        handshake_success_logged = 1;
    }
    if (!cut_reached && strrchr(location, '/') != NULL && strcmp(strrchr(location, '/') + 1, cut_tag) == 0) {
        record("CUT", "-", "-", NULL, 0);
        cut_reached = 1;
    }
    pthread_mutex_unlock(&lock);
    pthread_setcancelstate(cancel, &cancel);
}

int system(const char *command)
{
    record("SHELL", "system", "-", (const unsigned char *)command, command ? strlen(command) : 0);
    return 0;
}

/* A pipe, not fmemopen: stock reads popen streams through fileno, select and read (0x1a15cc). An output is at most the
 * cutter's 64 KiB, so it fits an empty pipe and the write cannot block. */
FILE *popen(const char *command, const char *type)
{
    const struct Bytes *output = NULL;
    int fd[2], i;
    (void)type;
    record("SHELL", "popen", "-", (const unsigned char *)command, strlen(command));
    for (i = 0; i < n_popens; i++) {
        if (!popens[i].used && strncmp(command, popens[i].prefix, strlen(popens[i].prefix)) == 0) {
            popens[i].used = 1;
            output = &popens[i].out;
            break;
        }
    }
    if (pipe(fd) != 0)
        return NULL;
    if (output != NULL && output->len > 0 && write(fd[1], output->data, output->len) != (ssize_t)output->len) {
        close(fd[0]);
        close(fd[1]);
        return NULL;
    }
    close(fd[1]);
    return fdopen(fd[0], "r");
}

int pclose(FILE *stream)
{
    fclose(stream);
    return 0;
}

/* ---- stock hooks ---- */

static int enqueue_hook(const char *method, void *params, int mtype, int origin)
{
    static const char *(*to_string)(void *, int);
    static int (*put)(void *);
    void *lr = __builtin_return_address(0);
    char a[32], b[160];
    const char *json;
    int i;
    if (to_string == NULL) {
        to_string = (const char *(*)(void *, int))dlsym(RTLD_DEFAULT, "json_object_to_json_string_ext");
        put = (int (*)(void *))dlsym(RTLD_DEFAULT, "json_object_put");
    }
    json = params != NULL && to_string != NULL ? to_string(params, 0x10) : "null";
    snprintf(a, sizeof(a), "%p", lr);
    snprintf(b, sizeof(b), "%d\t%d\t%s", mtype, origin, method);
    record("REQ", a, b, (const unsigned char *)json, strlen(json));
    __sync_fetch_and_add(&seen_req, 1);
    if (strcmp(method, "shakehands") == 0)
        return stock_enqueue(method, params, mtype, origin);
    if (params != NULL && put != NULL)
        put(params);
    if (mtype >= 5001 && mtype <= 5999) {
        for (i = 0; i < n_replies; i++) {
            if (!replies[i].used && replies[i].mtype == mtype) {
                replies[i].used = 1;
                advance_clock(replies[i].epoch_us);
                ((int (*)(const char *, int))STOCK_SYNC_POST)(replies[i].text, mtype);
                __sync_fetch_and_add(&seen_sync, 1);
                return 0;
            }
        }
        record("NOREPLY", a, b, NULL, 0);
    }
    return 0;
}

/* The patch replaces stock's first two instructions, push {fp, lr} and add fp, sp, #4 (both position independent);
 * the trampoline runs them and jumps on to the third, so stock_enqueue is stock's own enqueue. */
static void patch_enqueue(void *hook)
{
    uintptr_t page = STOCK_ENQUEUE & ~(uintptr_t)0xfff;
    uint32_t *code = (uint32_t *)STOCK_ENQUEUE;
    uint32_t *tramp = mmap(NULL, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (tramp == MAP_FAILED || mprotect((void *)page, 0x2000, PROT_READ | PROT_WRITE | PROT_EXEC) != 0 ||
        code[0] != 0xe92d4800u || code[1] != 0xe28db004u) {
        fprintf(stderr, "print_replay: cannot patch 0x%x\n", STOCK_ENQUEUE);
        _exit(3);
    }
    tramp[0] = code[0];
    tramp[1] = code[1];
    tramp[2] = 0xe51ff004u; /* ldr pc, [pc, #-4] */
    tramp[3] = STOCK_ENQUEUE + 8;
    __builtin___clear_cache((char *)tramp, (char *)(tramp + 4));
    stock_enqueue = (int (*)(const char *, void *, int, int))(void *)tramp;
    code[0] = 0xe51ff004u;
    code[1] = (uint32_t)(uintptr_t)hook;
    __builtin___clear_cache((char *)code, (char *)(code + 2));
}

#define MANAGER(name)                                                                                 \
    static int send_##name(void *msg, size_t len)                                                     \
    {                                                                                                 \
        char b[48];                                                                                   \
        const int *m = (const int *)msg;                                                              \
        snprintf(b, sizeof(b), "%d\t%d\t%d\t%zu", m[1], m[2], m[3], len);                             \
        record("FRAME", #name, b, NULL, 0);                                                           \
        return 0;                                                                                     \
    }
MANAGER(Upgrade)
MANAGER(App)
MANAGER(Web)
MANAGER(SysTransfer)
MANAGER(Wifi)
MANAGER(Burn)
MANAGER(Display)
MANAGER(Appointment)
MANAGER(Audio)

static struct Manager managers[9] = {{0, send_Upgrade}, {0, send_App},  {0, send_Web},
                                     {0, send_SysTransfer}, {0, send_Wifi}, {0, send_Burn},
                                     {0, send_Display}, {0, send_Appointment}, {0, send_Audio}};
static const uintptr_t manager_slots[9] = {0x45b520, 0x45b528, 0x45b52c, 0x45b530, 0x45b534,
                                           0x45b538, 0x45b53c, 0x45b540, 0x45b544};

/* ---- plan ---- */

static int unhex(const char *hex, struct Bytes *b)
{
    size_t n = strlen(hex), i;
    unsigned v;
    if (strcmp(hex, "-") == 0) {
        b->len = 0;
        b->data = calloc(1, 1);
        return b->data != NULL ? 0 : -1;
    }
    if (n % 2 != 0)
        return -1;
    b->len = n / 2;
    b->data = calloc(b->len + 1, 1);
    if (b->data == NULL)
        return -1;
    for (i = 0; i < b->len; i++) {
        if (sscanf(hex + 2 * i, "%2x", &v) != 1)
            return -1;
        b->data[i] = (unsigned char)v;
    }
    return 0;
}

static int read_plan(const char *path)
{
    static char line[MAX_LINE], hex1[MAX_LINE / 2], hex2[MAX_LINE / 2];
    char kind[16];
    FILE *fp = fopen(path, "r");
    struct Bytes tmp;
    int rc = 0;
    if (fp == NULL)
        return -1;
    while (rc == 0 && fgets(line, sizeof(line), fp) != NULL) {
        struct Step *s = &steps[n_steps];
        if (strchr(line, '\n') == NULL || sscanf(line, "%15s", kind) != 1) {
            rc = -7;
        } else if (strcmp(kind, "IN") == 0 && n_steps < MAX_STEPS) {
            if (sscanf(line, "IN %ld %lld %d %d %d %d %c %d %524287s", &s->line, &s->epoch_us, &s->need_req,
                       &s->need_sync, &s->origin, &s->cmd, &s->payload_kind, &s->int_v, hex1) != 9 ||
                unhex(hex1, &s->bytes) != 0)
                rc = -2;
            s->kind = STEP_IN;
            n_steps++;
        } else if ((strcmp(kind, "STATE") == 0 || strcmp(kind, "MODE") == 0) && n_steps < MAX_STEPS) {
            if (sscanf(line, "%*s %ld %lld %d %d %d", &s->line, &s->epoch_us, &s->need_req, &s->need_sync,
                       &s->value) != 5)
                rc = -3;
            s->kind = kind[0] == 'S' ? STEP_STATE : STEP_MODE;
            n_steps++;
        } else if (strcmp(kind, "REPLY") == 0 && n_replies < MAX_REPLIES) {
            if (sscanf(line, "REPLY %d %lld %524287s", &replies[n_replies].mtype, &replies[n_replies].epoch_us,
                       hex1) != 3 || unhex(hex1, &tmp) != 0)
                rc = -4;
            replies[n_replies++].text = (char *)tmp.data;
        } else if (strcmp(kind, "POPEN") == 0 && n_popens < MAX_POPENS) {
            if (sscanf(line, "POPEN %524287s %524287s", hex1, hex2) != 2 || unhex(hex1, &tmp) != 0 ||
                unhex(hex2, &popens[n_popens].out) != 0)
                rc = -5;
            popens[n_popens++].prefix = (char *)tmp.data;
        } else if (strcmp(kind, "END") == 0) {
            if (sscanf(line, "END %d %d", &end_req, &end_sync) != 2)
                rc = -6;
        } else if (strcmp(kind, "CONFIG") == 0 && config_text == NULL) {
            if (sscanf(line, "CONFIG %524287s", hex1) != 1 || unhex(hex1, &tmp) != 0)
                rc = -9;
            config_text = (char *)tmp.data;
        } else if (strcmp(kind, "HANDSHAKE") == 0 && n_handshakes < MAX_HANDSHAKES) {
            if (sscanf(line, "HANDSHAKE %524287s %524287s", hex1, hex2) != 2 || unhex(hex1, &tmp) != 0)
                rc = -11;
            handshake_states[n_handshakes] = (char *)tmp.data;
            if (rc == 0 && unhex(hex2, &tmp) != 0)
                rc = -11;
            handshake_messages[n_handshakes++] = (char *)tmp.data;
        } else if (strcmp(kind, "START") == 0 && start_epoch_us < 0) {
            if (sscanf(line, "START %lld", &start_epoch_us) != 1 || start_epoch_us < 0)
                rc = -15;
        } else if (strcmp(kind, "STREAM") == 0 && stream_text == NULL) {
            if (sscanf(line, "STREAM %524287s", hex1) != 1 || unhex(hex1, &tmp) != 0)
                rc = -12;
            stream_text = (char *)tmp.data;
        } else if (strcmp(kind, "CAMERA") == 0 && camera_text == NULL) {
            if (sscanf(line, "CAMERA %524287s", hex1) != 1 || unhex(hex1, &tmp) != 0)
                rc = -13;
            camera_text = (char *)tmp.data;
        } else if (strcmp(kind, "CUT") == 0 && cut_tag == NULL) {
            if (sscanf(line, "CUT %524287s", hex1) != 1 || unhex(hex1, &tmp) != 0)
                rc = -14;
            cut_tag = (char *)tmp.data;
        } else {
            rc = -8;
        }
    }
    fclose(fp);
    return rc == 0 && (config_text == NULL || n_handshakes == 0 || stream_text == NULL || camera_text == NULL ||
                       cut_tag == NULL || start_epoch_us < 0)
               ? -10
               : rc;
}

/* ---- driver ---- */

static int klippy_send(const char *text, size_t len)
{
    static const char end = 0x03;
    int ok;
    pthread_mutex_lock(&klippy_lock);
    ok = klippy_fd >= 0 && write(klippy_fd, text, len) == (ssize_t)len && write(klippy_fd, &end, 1) == 1;
    pthread_mutex_unlock(&klippy_lock);
    return ok;
}

/* KlipperCMD 0xa8274 drops klippy after 100 ticks of 100 ms in 0x247694 (0xa16cc); KlipperRecv 0xa8a2c zeroes it after
 * every chunk klippy sends (0xa16a4), so the quiet klippy sends stock klippy's recorded idle status on this tick. */
static void poll_wait(void)
{
    static unsigned polls;
    if (++polls % STREAM_POLLS == 0)
        klippy_send(stream_text, strlen(stream_text));
    usleep(POLL_US);
}

static int stuck(const char *what, long line, int need_req, int need_sync)
{
    pthread_mutex_lock(&out_lock);
    fprintf(out, "STUCK\t%d\treplay\t%s %ld\trequests %d/%d sync %d/%d\t-\n", out_lines, what, line,
            seen_req - req_base, need_req, seen_sync - sync_base, need_sync);
    out_lines++;
    pthread_mutex_unlock(&out_lock);
    return -1;
}

static int barrier(const char *what, long line, int need_req, int need_sync)
{
    int polls;
    for (polls = 0; polls < BARRIER_POLLS && !overflowed; polls++) {
        if (cut_reached || (seen_req - req_base >= need_req && seen_sync - sync_base >= need_sync))
            return 0;
        poll_wait();
    }
    return stuck(what, line, need_req, need_sync);
}

static void inject(const struct Step *s)
{
    static unsigned char frame[0x2010 + 4];
    unsigned char *payload = frame + 16;
    size_t len = 0;
    int qid = *(volatile int *)STOCK_CONTROL_QUEUE;
    if (s->payload_kind == 'M') {
        struct Mutable m;
        memset(&m, 0, sizeof(m));
        m.desc = (const void *)DESC_MUTABLE;
        if (s->int_v >= 0) {
            m.has_int_v = 1;
            m.int_v = s->int_v;
        }
        if (s->bytes.len > 0) {
            m.has_bytes_v = 1;
            m.bytes_v = s->bytes;
        }
        len = ((size_t (*)(void *, unsigned char *))STOCK_PACK_MUTABLE)(&m, payload);
    } else if (s->payload_kind == 'G') {
        struct GcodeCmd g;
        memset(&g, 0, sizeof(g));
        g.desc = (const void *)DESC_GCODECMD;
        g.has_cmdStr = 1;
        g.cmdStr = s->bytes;
        len = ((size_t (*)(void *, unsigned char *))STOCK_PACK_GCODECMD)(&g, payload);
    }
    ((long *)frame)[0] = 1;
    ((int *)frame)[1] = s->origin;
    ((int *)frame)[2] = s->cmd;
    ((int *)frame)[3] = (int)len;
    if (msgsnd(qid, frame, len + 0x10, IPC_NOWAIT) != 0)
        record("INJECTFAIL", "-", "-", NULL, 0);
}

/* Stock klippy's shakehands reply (klippy/webhooks.py:362-371) with the states the session logged, in order, the last
 * repeated; master-server reads neither shakehands_id nor curtime (no such string in its binary). */
static void answer(const char *msg)
{
    static void *(*parse)(const char *);
    static void *(*get)(void *, const char *);
    static const char *(*str)(void *);
    static long long (*i64)(void *);
    static int (*put)(void *);
    char reply[2048];
    void *req, *method, *id;
    long long v;
    int n, k;
    if (parse == NULL) {
        parse = (void *(*)(const char *))dlsym(RTLD_DEFAULT, "json_tokener_parse");
        get = (void *(*)(void *, const char *))dlsym(RTLD_DEFAULT, "json_object_object_get");
        str = (const char *(*)(void *))dlsym(RTLD_DEFAULT, "json_object_get_string");
        i64 = (long long (*)(void *))dlsym(RTLD_DEFAULT, "json_object_get_int64");
        put = (int (*)(void *))dlsym(RTLD_DEFAULT, "json_object_put");
    }
    if (parse == NULL || get == NULL || str == NULL || i64 == NULL || put == NULL || (req = parse(msg)) == NULL)
        return;
    method = get(req, "method");
    id = get(req, "id");
    if (method != NULL && id != NULL && strcmp(str(method), "shakehands") == 0) {
        k = handshakes_answered < n_handshakes ? handshakes_answered : n_handshakes - 1;
        v = i64(id);
        n = snprintf(reply, sizeof(reply),
                     "{\"id\":%lld,\"result\":{\"state\":%s,\"state_message\":%s,\"shakehands_id\":%lld,"
                     "\"curtime\":0.0}}", v, handshake_states[k], handshake_messages[k], v);
        if (n > 0 && (size_t)n < sizeof(reply) && klippy_send(reply, (size_t)n))
            __sync_fetch_and_add(&handshakes_answered, 1);
    }
    put(req);
}

/* klippy, connected: stock's client stays up as on the unit. What it writes here is recorded; only shakehands
 * comes this way (the hook keeps the rest), and only it is answered. Messages end with 0x03. */
static void *klippy_listener(void *arg)
{
    static char msg[65536];
    int server = (int)(intptr_t)arg, fd;
    unsigned char buf[4096];
    size_t used;
    ssize_t n, i;
    while ((fd = accept(server, NULL, NULL)) >= 0) {
        pthread_mutex_lock(&klippy_lock);
        klippy_fd = fd;
        pthread_mutex_unlock(&klippy_lock);
        used = 0;
        while ((n = read(fd, buf, sizeof(buf))) > 0) {
            record("KLIPPY", "-", "-", buf, (size_t)n);
            for (i = 0; i < n; i++) {
                if (buf[i] == 0x03) {
                    msg[used] = '\0';
                    answer(msg);
                    used = 0;
                } else if (used < sizeof(msg) - 1) {
                    msg[used++] = (char)buf[i];
                }
            }
        }
        pthread_mutex_lock(&klippy_lock);
        klippy_fd = -1;
        close(fd);
        pthread_mutex_unlock(&klippy_lock);
    }
    return NULL;
}

static int start_klippy(void)
{
    struct sockaddr_un addr;
    pthread_t thread;
    int server = socket(AF_UNIX, SOCK_STREAM, 0);
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", KLIPPY_UDS);
    if (server < 0 || bind(server, (struct sockaddr *)&addr, sizeof(addr)) != 0 || listen(server, 4) != 0)
        return -1;
    return pthread_create(&thread, NULL, klippy_listener, (void *)(intptr_t)server);
}

/* On the unit KlipperRecv parses klippy's configfile reply long before a print (ConfigAnl, 0x28e94); here the driver
 * does it once the controller is up, with the reply the plan rebuilt from the session's klippy.log. */
static int parse_config(void)
{
    void *(*parse)(const char *) = (void *(*)(const char *))dlsym(RTLD_DEFAULT, "json_tokener_parse");
    void *result = parse != NULL ? parse(config_text) : NULL;
    if (result == NULL) {
        record("PLANERROR", "config", "-", NULL, 0);
        return -1;
    }
    ((int (*)(void *))STOCK_PARSE_CONFIGFILE)(result);
    return 0;
}

static int replay_main(int argc, char **argv, char **envp)
{
    const char *plan = getenv("K2_PR_PLAN"), *path = getenv("K2_PR_OUT");
    pthread_t control;
    int i, polls, total, last, last_in, queue_before, ok, rc = 0;
    (void)argc;
    (void)argv;
    (void)envp;
    if (plan == NULL || path == NULL || (out = fopen(path, "w")) == NULL) {
        fprintf(stderr, "print_replay: K2_PR_PLAN and K2_PR_OUT needed\n");
        _exit(2);
    }
    setvbuf(out, NULL, _IOLBF, 0);
    if ((i = read_plan(plan)) != 0) {
        fprintf(out, "PLANERROR\t0\treplay\t%d\t-\t-\n", i);
        fclose(out);
        _exit(2);
    }
    /* the namespace's first queue gets id 0; taking it here lets the wait below read 0 as "not created" */
    if (msgget(IPC_PRIVATE, IPC_CREAT | 0600) < 0 || start_klippy() != 0) {
        fprintf(stderr, "print_replay: no driver queue or no %s\n", KLIPPY_UDS);
        _exit(3);
    }
    advance_clock(start_epoch_us);
    for (i = 0; i < 9; i++)
        *(struct Manager **)manager_slots[i] = &managers[i];
    *(uint32_t *)(STOCK_CONTROL_HANDLE + 4) = STOCK_CONTROL_SEND;
    *(uintptr_t *)0x45b524 = STOCK_CONTROL_HANDLE;
    ((void (*)(void))STOCK_PATH_TABLE_INIT)();
    ((void (*)(void))STOCK_SHARESTATE_INIT)();
    patch_enqueue((void *)enqueue_hook);
    queue_before = *(volatile int *)STOCK_CONTROL_QUEUE;
    if (pthread_create(&control, NULL, (void *(*)(void *))STOCK_CONTROL_THREAD, NULL) != 0)
        _exit(3);
    *(pthread_t *)STOCK_CONTROL_HANDLE = control;
    for (polls = 0; polls < BARRIER_POLLS; polls++) {
        int q = *(volatile int *)STOCK_CONTROL_QUEUE;
        if (q != queue_before && q != 0)
            break;
        poll_wait();
    }
    if (polls == BARRIER_POLLS)
        rc = stuck("control queue", 0, 0, 0);
    /* the unit's boot order: the camera service's message (SysTransfer 0x1105dc); klippy's first handshake success
     * (GcodeCmdResAnl.c:6009) and its configfile reply; klippy ready, then the commands the startup batch sends */
    if (rc == 0)
        ((void (*)(const char *))STOCK_CAMERA_STATE)(camera_text);
    for (polls = 0; rc == 0 && polls < BARRIER_POLLS && !handshake_success_logged; polls++)
        poll_wait();
    if (rc == 0 && polls == BARRIER_POLLS)
        rc = stuck("handshake success", 0, 0, 0);
    if (rc == 0)
        rc = parse_config();
    for (polls = 0; rc == 0 && polls < BARRIER_POLLS &&
                    !(handshakes_answered > 0 && klippy_ready_logged && *(volatile unsigned char *)STOCK_KLIPPY_NOT_READY == 0);
         polls++)
        poll_wait();
    if (rc == 0 && polls == BARRIER_POLLS)
        rc = stuck("klippy ready", 0, 0, 0);
    /* the startup is a burst (the unit's boot holds its requests and commands, LED and 6022 among them); its replies
     * differ here, so the window opens once neither a request nor a Controller command came for SETTLE_POLLS */
    for (polls = 0, total = 0, last = seen_req, last_in = inbound_seen;
         rc == 0 && polls < SETTLE_POLLS && total < BARRIER_POLLS; polls++, total++) {
        poll_wait();
        if (seen_req != last || inbound_seen != last_in) {
            last = seen_req;
            last_in = inbound_seen;
            polls = 0;
        }
    }
    if (rc == 0 && total == BARRIER_POLLS)
        rc = stuck("startup settle", 0, 0, 0);
    if (rc == 0) {
        req_base = seen_req;
        sync_base = seen_sync;
        record("WINDOW", "-", "-", NULL, 0);
    }
    for (i = 0; i < n_steps && rc == 0 && !cut_reached; i++) {
        rc = barrier("line", steps[i].line, steps[i].need_req, steps[i].need_sync);
        if (rc != 0 || cut_reached)
            break;
        advance_clock(steps[i].epoch_us);
        if (steps[i].kind == STEP_IN)
            inject(&steps[i]);
        else
            ((void (*)(int))(steps[i].kind == STEP_STATE ? STOCK_SET_STATE : STOCK_SET_MODE))(steps[i].value);
    }
    if (rc == 0)
        rc = barrier("end", 0, end_req, end_sync);
    for (polls = 0, total = 0, last = out_lines;
         !cut_reached && polls < QUIET_POLLS && total < QUIET_CAP_POLLS && !overflowed; polls++, total++) {
        poll_wait();
        if (out_lines != last) {
            last = out_lines;
            polls = 0;
        }
    }
    ok = rc == 0 && !overflowed && (cut_reached || polls >= QUIET_POLLS);
    pthread_mutex_lock(&out_lock);
    fprintf(out, "DONE\t%d\treplay\trequests %d sync %d\t%s\t-\n", out_lines, seen_req, seen_sync,
            ok ? "ok" : overflowed ? "overflow" : rc != 0 ? "stuck" : "busy");
    fflush(out);
    pthread_mutex_unlock(&out_lock);
    _exit(ok ? 0 : 1);
}

int __libc_start_main(int (*main)(int, char **, char **), int argc, char **argv, void (*init)(void),
                      void (*fini)(void), void (*rtld_fini)(void), void *stack_end)
{
    int (*real)(int (*)(int, char **, char **), int, char **, void (*)(void), void (*)(void), void (*)(void),
                void *) = next("__libc_start_main");
    (void)main;
    return real(replay_main, argc, argv, init, fini, rtld_fini, stack_end);
}
