/* Replay of SerialPort.c: preloaded into stock master-server 1.1.8.0 under qemu-arm, this constructor runs stock's
 * SerialPort.c entries by address and ours (this file includes SerialPort.c, so its static functions are reachable)
 * per scenario, each side in its own forked child, on a scripted serial port (fd 77) and netlink socket (fd 88);
 * compares the two traces, child status included, and exits before main. Nothing opens a device or a socket. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <sys/resource.h>
#include <sys/wait.h>

#include "SerialPort.c"

#define SERIAL_FD 77
#define NETLINK_FD 88
#define STOCK(type, address) ((type)(uintptr_t)(address))

typedef int (*SetOptFn)(int fd, int speed, int bits, int parity, int stop);

enum Op { OPEN, GETFD, READ, WRITE, REOPEN, SETOPT, NETLINK, LISTENER, PARSE };

typedef struct {
    enum Op op;
    int speed, bits, parity, stop; /* SETOPT's arguments */
} Step;

typedef struct {
    const char *name;
    const Step *steps;
    int nSteps;
    int openFails, fcntlFails, isTty, getattrFails, setattrFails;
    const int *selects; /* select's returns, in order; past the end 1 */
    int nSelects;
    const int *writes; /* write's returns as a part of the length (1 all, 0 one byte short); past the end 1 */
    int nWrites;
    const int *netlink; /* socket, setsockopt, setsockopt, bind: 0 succeeds, -1 fails; past the end 0 */
    int nNetlink;
    const char *const *uevents; /* recv's messages, then recv ends the child */
    int nUevents;
} Scenario;

static const Step openAll[] = {{GETFD, 0, 0, 0, 0}, {OPEN, 0, 0, 0, 0}, {GETFD, 0, 0, 0, 0}, {READ, 0, 0, 0, 0},
                               {WRITE, 0, 0, 0, 0}, {REOPEN, 0, 0, 0, 0}, {GETFD, 0, 0, 0, 0}};
static const Step openOnly[] = {{OPEN, 0, 0, 0, 0}, {GETFD, 0, 0, 0, 0}};
static const Step ioAll[] = {{OPEN, 0, 0, 0, 0}, {READ, 0, 0, 0, 0}, {READ, 0, 0, 0, 0}, {READ, 0, 0, 0, 0},
                             {WRITE, 0, 0, 0, 0}, {WRITE, 0, 0, 0, 0}, {GETFD, 0, 0, 0, 0}, {REOPEN, 0, 0, 0, 0},
                             {GETFD, 0, 0, 0, 0}};
static const Step setOpts[] = {
    {SETOPT, 2400, 8, 'N', 1},   {SETOPT, 4800, 8, 'N', 1},   {SETOPT, 9600, 8, 'N', 1},   {SETOPT, 19200, 8, 'N', 1},
    {SETOPT, 38400, 8, 'N', 1},  {SETOPT, 57600, 8, 'N', 1},  {SETOPT, 115200, 8, 'N', 1}, {SETOPT, 230400, 8, 'N', 1},
    {SETOPT, 1234, 8, 'N', 1},   {SETOPT, 115200, 7, 'N', 1}, {SETOPT, 115200, 9, 'N', 1}, {SETOPT, 115200, 8, 'E', 1},
    {SETOPT, 115200, 8, 'e', 1}, {SETOPT, 115200, 8, 'O', 1}, {SETOPT, 115200, 8, 'o', 1}, {SETOPT, 115200, 8, 'n', 1},
    {SETOPT, 115200, 8, 'X', 1}, {SETOPT, 115200, 8, 'N', 2}, {SETOPT, 115200, 8, 'N', 3}, {SETOPT, 9600, 7, 'E', 2},
};
static const Step netlinkOnly[] = {{NETLINK, 0, 0, 0, 0}};
static const Step listenerOnly[] = {{LISTENER, 0, 0, 0, 0}};
static const Step parseOnly[] = {{PARSE, 0, 0, 0, 0}};
static const Step openThenParse[] = {{OPEN, 0, 0, 0, 0}, {PARSE, 0, 0, 0, 0}};

static const int selectsMixed[] = {0, 1, -1};
static const int writesMixed[] = {1, 0};
static const int netlinkSocketFails[] = {-1};
static const int netlinkFirstOptFails[] = {0, -1};
static const int netlinkSecondOptFails[] = {0, 0, -1};
static const int netlinkBindFails[] = {0, 0, 0, -1};
static const char *const ueventsAdd[] = {"add@/devices/platform/usb/ttyACM0"};
static const char *const ueventsNone[] = {""};

#define LIST(a) a, (int)(sizeof(a) / sizeof(a[0]))
#define NONE NULL, 0

static const Scenario scenarios[] = {
    {"open fails", LIST(openAll), 1, 0, 0, 0, 0, NONE, NONE, NONE, NONE},
    {"fcntl fails, no tty", LIST(openOnly), 0, 1, 0, 0, 0, NONE, NONE, NONE, NONE},
    {"tty, setup read fails", LIST(openOnly), 0, 0, 1, 1, 0, NONE, NONE, NONE, NONE},
    {"tty, setup write fails", LIST(openOnly), 0, 0, 1, 0, 1, NONE, NONE, NONE, NONE},
    {"tty, read and write", LIST(ioAll), 0, 0, 1, 0, 0, LIST(selectsMixed), LIST(writesMixed), NONE, NONE},
    {"set options", LIST(setOpts), 0, 0, 1, 0, 0, NONE, NONE, NONE, NONE},
    {"set options, read fails", LIST(setOpts), 0, 0, 1, 1, 0, NONE, NONE, NONE, NONE},
    {"set options, write fails", LIST(setOpts), 0, 0, 1, 0, 1, NONE, NONE, NONE, NONE},
    {"netlink", LIST(netlinkOnly), 0, 0, 1, 0, 0, NONE, NONE, NONE, NONE},
    {"netlink, socket fails", LIST(netlinkOnly), 0, 0, 1, 0, 0, NONE, NONE, LIST(netlinkSocketFails), NONE},
    {"netlink, first option fails", LIST(netlinkOnly), 0, 0, 1, 0, 0, NONE, NONE, LIST(netlinkFirstOptFails), NONE},
    {"netlink, second option fails", LIST(netlinkOnly), 0, 0, 1, 0, 0, NONE, NONE, LIST(netlinkSecondOptFails), NONE},
    {"netlink, bind fails", LIST(netlinkOnly), 0, 0, 1, 0, 0, NONE, NONE, LIST(netlinkBindFails), NONE},
    {"listener, no socket", LIST(listenerOnly), 0, 0, 1, 0, 0, NONE, NONE, LIST(netlinkSocketFails), NONE},
    {"listener, bind fails", LIST(listenerOnly), 0, 0, 1, 0, 0, NONE, NONE, LIST(netlinkBindFails), NONE},
    {"listener, empty receives", LIST(listenerOnly), 0, 0, 1, 0, 0, NONE, NONE, NONE, LIST(ueventsNone)},
    {"listener, a uevent", LIST(listenerOnly), 0, 0, 1, 0, 0, NONE, NONE, NONE, LIST(ueventsAdd)},
    {"parse a uevent", LIST(parseOnly), 0, 0, 1, 0, 0, NONE, NONE, NONE, NONE},
    {"open, then parse", LIST(openThenParse), 0, 0, 1, 0, 0, NONE, NONE, NONE, NONE},
};

static const Scenario *current;
static int traceFd = -1;
static int selectIndex, writeIndex, netlinkIndex, ueventIndex;

static ssize_t realWrite(int fd, const void *buf, size_t n)
{
    return STOCK(ssize_t(*)(int, const void *, size_t), dlsym(RTLD_NEXT, "write"))(fd, buf, n);
}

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
    char line[1024];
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
    if (realWrite(traceFd, line, (size_t)n) != n)
        sideFailed("the trace write");
}

static void hex(char *out, size_t size, const void *data, size_t len)
{
    const unsigned char *bytes = data;
    size_t i;

    out[0] = '\0';
    for (i = 0; i < len && 2 * i + 3 <= size; i++)
        snprintf(out + 2 * i, 3, "%02x", bytes[i]);
}

static int next(const int *list, int n, int *index, int fallback)
{
    int value = *index < n ? list[*index] : fallback;

    (*index)++;
    return value;
}

void logcImpl(int level, const char *location, const char *format, ...)
{
    char text[1024];
    va_list ap;

    va_start(ap, format);
    vsnprintf(text, sizeof(text), format, ap);
    va_end(ap);
    record("log %d %s [%s]", level, location, text);
}

int open(const char *path, int flags, ...)
{
    va_list ap;
    mode_t mode;

    mode = 0;
    if (flags & O_CREAT) {
        va_start(ap, flags);
        mode = (mode_t)va_arg(ap, int);
        va_end(ap);
    }
    if (current == NULL || path[0] != '\0')
        return STOCK(int (*)(const char *, int, ...), dlsym(RTLD_NEXT, "open"))(path, flags, mode);
    record("open [%s] flags=0x%x -> %d", path, (unsigned int)flags, current->openFails ? -1 : SERIAL_FD);
    if (current->openFails) {
        errno = ENOENT;
        return -1;
    }
    return SERIAL_FD;
}

int fcntl(int fd, int cmd, ...)
{
    va_list ap;
    long arg;

    va_start(ap, cmd);
    arg = va_arg(ap, long);
    va_end(ap);
    if (fd != SERIAL_FD)
        return STOCK(int (*)(int, int, ...), dlsym(RTLD_NEXT, "fcntl"))(fd, cmd, arg);
    record("fcntl %d %d %ld -> %d", fd, cmd, arg, current->fcntlFails ? -1 : 0);
    return current->fcntlFails ? -1 : 0;
}

int isatty(int fd)
{
    if (fd != SERIAL_FD)
        return STOCK(int (*)(int), dlsym(RTLD_NEXT, "isatty"))(fd);
    record("isatty %d -> %d", fd, current->isTty);
    return current->isTty;
}

int tcgetattr(int fd, struct termios *t)
{
    if (fd != SERIAL_FD)
        return STOCK(int (*)(int, struct termios *), dlsym(RTLD_NEXT, "tcgetattr"))(fd, t);
    record("tcgetattr %d -> %d", fd, current->getattrFails ? -1 : 0);
    memset(t, 0x5a, sizeof(*t));
    return current->getattrFails ? -1 : 0;
}

int tcsetattr(int fd, int when, const struct termios *t)
{
    char text[2 * sizeof(*t) + 1];

    if (fd != SERIAL_FD)
        return STOCK(int (*)(int, int, const struct termios *), dlsym(RTLD_NEXT, "tcsetattr"))(fd, when, t);
    hex(text, sizeof(text), t, sizeof(*t));
    record("tcsetattr %d %d %s -> %d", fd, when, text, current->setattrFails ? -1 : 0);
    return current->setattrFails ? -1 : 0;
}

int tcflush(int fd, int queue)
{
    if (fd != SERIAL_FD)
        return STOCK(int (*)(int, int), dlsym(RTLD_NEXT, "tcflush"))(fd, queue);
    record("tcflush %d %d", fd, queue);
    return 0;
}

ssize_t write(int fd, const void *buf, size_t n)
{
    char text[256];
    ssize_t ret;

    if (fd != SERIAL_FD)
        return realWrite(fd, buf, n);
    ret = next(current->writes, current->nWrites, &writeIndex, 1) ? (ssize_t)n : (ssize_t)n - 1;
    hex(text, sizeof(text), buf, n);
    record("write %d %s -> %zd", fd, text, ret);
    return ret;
}

ssize_t read(int fd, void *buf, size_t n)
{
    static const char reply[] = "ok\n";

    if (fd != SERIAL_FD)
        return STOCK(ssize_t(*)(int, void *, size_t), dlsym(RTLD_NEXT, "read"))(fd, buf, n);
    record("read %d %zu -> %zu", fd, n, sizeof(reply) - 1);
    memcpy(buf, reply, sizeof(reply) - 1);
    return (ssize_t)sizeof(reply) - 1;
}

int select(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds, struct timeval *timeout)
{
    int ret;

    if (current == NULL || nfds != SERIAL_FD + 1)
        return STOCK(int (*)(int, fd_set *, fd_set *, fd_set *, struct timeval *), dlsym(RTLD_NEXT, "select"))(
            nfds, readfds, writefds, exceptfds, timeout);
    ret = next(current->selects, current->nSelects, &selectIndex, 1);
    record("select %d set=%d %p %p timeout=%ld.%06ld -> %d", nfds, FD_ISSET(SERIAL_FD, readfds) ? 1 : 0,
           (void *)writefds, (void *)exceptfds, (long)timeout->tv_sec, (long)timeout->tv_usec, ret);
    return ret;
}

unsigned int sleep(unsigned int seconds)
{
    if (current == NULL)
        return STOCK(unsigned int (*)(unsigned int), dlsym(RTLD_NEXT, "sleep"))(seconds);
    record("sleep %u", seconds);
    return 0;
}

int usleep(useconds_t usec)
{
    if (current == NULL)
        return STOCK(int (*)(useconds_t), dlsym(RTLD_NEXT, "usleep"))(usec);
    record("usleep %u", (unsigned int)usec);
    return 0;
}

int close(int fd)
{
    if (fd != SERIAL_FD && fd != NETLINK_FD && fd != -1)
        return STOCK(int (*)(int), dlsym(RTLD_NEXT, "close"))(fd);
    record("close %d", fd);
    return 0;
}

pid_t getpid(void)
{
    if (current == NULL)
        return STOCK(pid_t(*)(void), dlsym(RTLD_NEXT, "getpid"))();
    return 4242;
}

int socket(int domain, int type, int protocol)
{
    int ret;

    if (current == NULL || domain != AF_NETLINK)
        return STOCK(int (*)(int, int, int), dlsym(RTLD_NEXT, "socket"))(domain, type, protocol);
    ret = next(current->netlink, current->nNetlink, &netlinkIndex, 0) ? -1 : NETLINK_FD;
    record("socket %d %d %d -> %d", domain, type, protocol, ret);
    return ret;
}

int setsockopt(int fd, int level, int name, const void *value, socklen_t len)
{
    int ret;

    if (fd != NETLINK_FD)
        return STOCK(int (*)(int, int, int, const void *, socklen_t), dlsym(RTLD_NEXT, "setsockopt"))(fd, level, name,
                                                                                                    value, len);
    ret = next(current->netlink, current->nNetlink, &netlinkIndex, 0);

    record("setsockopt %d %d %d %d len=%u -> %d", fd, level, name, *(const int *)value, (unsigned int)len, ret);
    return ret;
}

/* With _GNU_SOURCE, glibc declares bind's address as the transparent union __CONST_SOCKADDR_ARG. */
int bind(int fd, __CONST_SOCKADDR_ARG addr, socklen_t len)
{
    char text[64];
    int ret;

    if (fd != NETLINK_FD)
        return STOCK(int (*)(int, __CONST_SOCKADDR_ARG, socklen_t), dlsym(RTLD_NEXT, "bind"))(fd, addr, len);
    ret = next(current->netlink, current->nNetlink, &netlinkIndex, 0);
    hex(text, sizeof(text), addr.__sockaddr__, len);
    record("bind %d %s len=%u -> %d", fd, text, (unsigned int)len, ret);
    return ret;
}

ssize_t recv(int fd, void *buf, size_t n, int flags)
{
    const char *message;
    size_t len;

    if (fd != NETLINK_FD)
        return STOCK(ssize_t(*)(int, void *, size_t, int), dlsym(RTLD_NEXT, "recv"))(fd, buf, n, flags);
    if (ueventIndex >= current->nUevents) {
        record("recv %d ends the run", fd);
        _exit(0);
    }
    message = current->uevents[ueventIndex++];
    len = strlen(message);
    record("recv %d %zu %d -> %zu", fd, n, flags, len);
    if (len == 0)
        return 0;
    memcpy(buf, message, len + 1);
    return (ssize_t)len;
}

void exit(int status)
{
    if (current == NULL)
        STOCK(void (*)(int), dlsym(RTLD_NEXT, "exit"))(status);
    record("exit %d", status);
    _exit(status);
}

size_t fwrite(const void *data, size_t size, size_t count, FILE *stream)
{
    if (stream != stderr)
        return STOCK(size_t(*)(const void *, size_t, size_t, FILE *), dlsym(RTLD_NEXT, "fwrite"))(data, size, count,
                                                                                                  stream);
    record("stderr [%.*s]", (int)(size * count), (const char *)data);
    return count;
}

static void runStep(const Step *step, int ours)
{
    static const char gcode[] = "G28\n";
    char buf[0x400];
    ssize_t len = -7, ret;

    switch (step->op) {
    case OPEN:
        record("open returns %d", ours ? SerialPortOpen() : STOCK(int (*)(void), 0xade94)());
        break;
    case GETFD:
        record("fd %d", ours ? SerialPortGetFd() : STOCK(int (*)(void), 0xade70)());
        break;
    case READ:
        ret = ours ? SerialPortRead(buf, &len) : STOCK(ssize_t(*)(void *, ssize_t *), 0xadc14)(buf, &len);
        record("read returns %zd len %zd", ret, len);
        break;
    case WRITE:
        record("write returns %zd", ours ? SerialPortWrite(gcode, sizeof(gcode) - 1)
                                         : STOCK(ssize_t(*)(const void *, size_t), 0xadda0)(gcode, sizeof(gcode) - 1));
        break;
    case REOPEN:
        record("reopen returns %d", ours ? SerialPortReopen() : STOCK(int (*)(void), 0xae0fc)());
        break;
    case SETOPT:
        record("setopt %d %d %c %d returns %d", step->speed, step->bits, step->parity, step->stop,
               (ours ? SerialPortSetOpt : STOCK(SetOptFn, 0xad708))(SERIAL_FD, step->speed, step->bits,
                                                                    (char)step->parity, step->stop));
        break;
    case NETLINK:
        record("netlink returns %d", ours ? SerialPortNetlinkSocket() : STOCK(int (*)(void), 0xae14c)());
        break;
    case LISTENER:
        record("listener returns %d", ours ? SerialPortUsbListener() : STOCK(int (*)(void), 0xae444)());
        break;
    case PARSE:
        if (ours)
            SerialPortParseUevent("remove@/devices/tty");
        else
            STOCK(void (*)(const char *), 0xae290)("remove@/devices/tty");
        record("parse returned");
        break;
    }
}

static char traces[2][1 << 18];

/* One side in a forked child: both start from the same untouched globals, and a crash ends only that child; its
 * status closes the trace. */
static void runChild(int ours, char *trace, size_t size)
{
    int fds[2], status, i, cut;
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
        for (i = 0; i < current->nSteps; i++)
            runStep(&current->steps[i], ours);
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

    /* Core limit 0: qemu then writes no guest core into the scratch for the uevent scenarios' signal 11s. */
    if (setrlimit(RLIMIT_CORE, &(const struct rlimit){0, 0}) != 0) {
        printf("ERROR no zero core limit for the forked sides\n");
        fflush(stdout);
        _exit(2);
    }
    for (i = 0; i < n; i++) {
        current = &scenarios[i];
        selectIndex = writeIndex = netlinkIndex = ueventIndex = 0;
        runChild(0, traces[0], sizeof(traces[0]));
        runChild(1, traces[1], sizeof(traces[1]));
        same = strcmp(traces[0], traces[1]) == 0;
        mismatches += !same;
        printf("%s %s\n--- stock\n%s--- ours\n%s", same ? "OK" : "MISMATCH", current->name, traces[0], traces[1]);
    }
    printf("TOTAL %zu MISMATCH %d\n", n, mismatches);
    fflush(stdout);
    _exit(mismatches == 0 ? 0 : 1);
}
