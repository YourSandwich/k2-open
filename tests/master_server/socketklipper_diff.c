/* Replay of SocketKlipper.c: preloaded into stock master-server under qemu-arm, this constructor runs stock's ten
 * SocketKlipper.c functions (0x51e4c-0x52e48) by address and ours on the same inputs, each side on its own fd, flag
 * and client table, and compares returns, log lines, that state and every byte the peers see; the 8898 bridge runs
 * per side in a fresh network namespace with a scripted TCP session. sleep, select's timeout and pthread_create are
 * recorded, not waited on or started, outside the bridge sessions. Exits before main. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <net/if.h>
#include <poll.h>
#include <sched.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include "SocketKlipper.c"

typedef struct {
    const char *name;
    bool (*isConnected)(void);
    int (*closeFd)(int fd);
    int (*create)(void);
    ssize_t (*readFrom)(void *buf, size_t size);
    int (*writeTo)(void *buf, size_t size);
    int (*connectTo)(void);
    int (*disconnect)(void);
    int (*forward)(void *buf, int len);
    void *(*thread)(void);
    int (*start)(void);
    int *fd;
    unsigned char *connected;
    int *clients;
} Side;

static Side stock = {
    "stock", (bool (*)(void))0x51e4c, (int (*)(int))0x51e70, (int (*)(void))0x51f44,
    (ssize_t (*)(void *, size_t))0x52154, (int (*)(void *, size_t))0x52324, (int (*)(void))0x52448,
    (int (*)(void))0x52498, (int (*)(void *, int))0x524f8, (void *(*)(void))0x52578, (int (*)(void))0x52e48,
    (int *)0x23f188, (unsigned char *)0x24d958, (int *)0x464670,
};
static Side ours = {
    "ours", SocketKlipperIsConnected, SocketKlipperClose, SocketKlipperCreate, SocketKlipperRead,
    SocketKlipperWrite, SocketKlipperConnect, SocketKlipperDisconnect, SocketKlipperForwardDebug,
    (void *(*)(void))SocketKlipperDebugThread, SocketKlipperStartDebugThread,
    &klipperSockFd, (unsigned char *)&klipperConnected, remoteDebugClientFds,
};

static char logLine[16384];
static int logFd = -1;
static int recordSelect = 1;
static int threadResult;
static char dir[80];

/* A harness step that fails names itself and ends the run on 2, or, inside a bridge side's child or grandchild, on
 * HARNESS_FAILED, which that side's parent turns into 2: both sides failing alike must not read as a match. */
#define HARNESS_FAILED 125

static int forkedSide;
static const char *caseName = "";

static void harnessFailed(const char *step)
{
    printf("ERROR %s: %s\n", caseName, step);
    fflush(stdout);
    _exit(forkedSide ? HARNESS_FAILED : 2);
}

static void note(const char *format, ...)
{
    char line[4600];
    size_t used = strlen(logLine);
    va_list ap;
    int n;

    va_start(ap, format);
    n = vsnprintf(line, sizeof(line), format, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= sizeof(line))
        harnessFailed("a log line longer than its buffer");
    if (logFd >= 0) {
        if (write(logFd, line, (size_t)n) != n)
            harnessFailed("the bridge log write");
        return;
    }
    if (used + (size_t)n >= sizeof(logLine))
        harnessFailed("the case's log past its buffer");
    snprintf(logLine + used, sizeof(logLine) - used, "%s", line);
}

void logcImpl(int level, const char *location, const char *format, ...)
{
    char text[4096];
    va_list ap;

    va_start(ap, format);
    vsnprintf(text, sizeof(text), format, ap);
    va_end(ap);
    note("[%d %s] %s|", level, location, text);
}

unsigned int sleep(unsigned int seconds)
{
    note("[sleep %u]", seconds);
    return 0;
}

int select(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds, struct timeval *timeout)
{
    static int (*real)(int, fd_set *, fd_set *, fd_set *, struct timeval *);
    struct timeval none = {0, 0};

    if (real == NULL)
        real = (int (*)(int, fd_set *, fd_set *, fd_set *, struct timeval *))dlsym(RTLD_NEXT, "select");
    if (timeout == NULL || !recordSelect)
        return real(nfds, readfds, writefds, exceptfds, timeout);
    note("[select nfds %d timeout %ld.%06ld]", nfds, (long)timeout->tv_sec, (long)timeout->tv_usec);
    return real(nfds, readfds, writefds, exceptfds, &none);
}

int pthread_create(pthread_t *tid, const pthread_attr_t *attr, void *(*fn)(void *), void *arg)
{
    note("[pthread_create %s arg %p]",
         fn == (void *(*)(void *))0x52578 || fn == (void *(*)(void *))SocketKlipperDebugThread ? "debug thread" : "?",
         arg);
    (void)tid;
    (void)attr;
    return threadResult;
}

static int realThread(pthread_t *tid, void *(*fn)(void *), void *arg)
{
    int (*real)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);

    real = (int (*)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *))dlsym(RTLD_NEXT, "pthread_create");
    return real(tid, NULL, fn, arg);
}

char *FileManagerGetDebugModePath(void)
{
    return ((char *(*)(void))0x1a51dc)();
}

char *FileManagerGetTmpKlippyClientPath(void)
{
    return ((char *(*)(void))0x1a55fc)();
}

char *FileManagerGetTmpKlippyUdsPath(void)
{
    return ((char *(*)(void))0x1a5608)();
}

static void setPaths(const char *client, const char *server, const char *debug)
{
    snprintf((char *)0x463138, 256, "%s/%s", dir, client);
    snprintf((char *)0x463238, 256, "%s/%s", dir, server);
    snprintf((char *)0x45ec38, 256, "%s/%s", dir, debug);
}

static void setState(Side *s, int fd, int connected, const int clients[8])
{
    int i;

    *s->fd = fd;
    *s->connected = (unsigned char)connected;
    for (i = 0; i < 8; i++)
        s->clients[i] = clients != NULL ? clients[i] : 0;
}

static void describeState(Side *s, char *out, size_t size)
{
    size_t used;
    int i;

    snprintf(out, size, "fd=%d%s connected=%u clients=", *s->fd,
             *s->fd >= 0 && fcntl(*s->fd, F_GETFD) == -1 ? "(closed)" : "", *s->connected);
    for (i = 0; i < 8; i++) {
        used = strlen(out);
        snprintf(out + used, size - used, "%d%s", s->clients[i], i < 7 ? "," : "");
    }
}

static void peerRead(int fd, char *out, size_t size)
{
    char buf[8192];
    struct pollfd p = {fd, POLLIN, 0};
    ssize_t n;
    size_t used = strlen(out);

    if (poll(&p, 1, 0) <= 0) {
        snprintf(out + used, size - used, " peer%d:none", fd);
        return;
    }
    n = recv(fd, buf, sizeof(buf) - 1, MSG_DONTWAIT);
    if (n < 0) {
        snprintf(out + used, size - used, " peer%d:err%d", fd, errno);
        return;
    }
    buf[n] = '\0';
    snprintf(out + used, size - used, " peer%d:%zd'%.64s'", fd, n, buf);
}

static void closeFrom(int lowest)
{
    int fd;

    for (fd = lowest; fd < 64; fd++)
        close(fd);
}

static int lowestFree(void)
{
    int fd = dup(0);

    close(fd);
    return fd;
}

static int listener(const char *name)
{
    struct sockaddr_un a;
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);

    memset(&a, 0, sizeof(a));
    a.sun_family = AF_UNIX;
    snprintf(a.sun_path, sizeof(a.sun_path), "%s/%s", dir, name);
    unlink(a.sun_path);
    if (bind(fd, (struct sockaddr *)&a, sizeof(a)) != 0 || listen(fd, 5) != 0) {
        printf("ERROR %s: the klippy listener\n", caseName);
        fflush(stdout);
        _exit(8);
    }
    return fd;
}

/* One case: what the side did, in a line. Every fd the case opens sits at or above `base` and is closed after. */
typedef void (*Case)(Side *s, char *out, size_t size);

static void finish(Side *s, char *out, size_t size, long ret)
{
    char state[256];
    size_t used = strlen(out);

    describeState(s, state, sizeof(state));
    snprintf(out + used, size - used, " ret=%ld %s log=[%s]", ret, state, logLine);
}

static void caseIsConnected(Side *s, char *out, size_t size)
{
    char line[64];

    setState(s, -1, 0, NULL);
    snprintf(out, size, "flag0->%d", s->isConnected());
    setState(s, -1, 1, NULL);
    snprintf(line, sizeof(line), " flag1->%d", s->isConnected());
    strncat(out, line, size - strlen(out) - 1);
    finish(s, out, size, 0);
}

static void caseCloseSocket(Side *s, char *out, size_t size)
{
    int sv[2];
    long ret;

    socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
    setState(s, -1, 0, NULL);
    ret = s->closeFd(sv[0]);
    snprintf(out, size, "closed=%d", fcntl(sv[0], F_GETFD) == -1);
    peerRead(sv[1], out, size);
    finish(s, out, size, ret);
}

static void caseClosePipe(Side *s, char *out, size_t size)
{
    int p[2];
    long ret;

    if (pipe(p) != 0)
        _exit(8);
    setState(s, -1, 0, NULL);
    ret = s->closeFd(p[0]);
    snprintf(out, size, "stillOpen=%d", fcntl(p[0], F_GETFD) != -1);
    finish(s, out, size, ret);
}

static void caseCloseBad(Side *s, char *out, size_t size)
{
    setState(s, -1, 0, NULL);
    out[0] = '\0';
    finish(s, out, size, s->closeFd(60));
}

static void caseCreateOk(Side *s, char *out, size_t size)
{
    int l = listener("klippy_uds");
    int a;
    long ret;
    struct stat st;

    setPaths("klippy_client", "klippy_uds", "debug_mode");
    setState(s, -1, 0, NULL);
    ret = s->create();
    a = accept(l, NULL, NULL);
    snprintf(out, size, "accepted=%d clientPathSocket=%d", a >= 0,
             stat((char *)0x463138, &st) == 0 && S_ISSOCK(st.st_mode));
    finish(s, out, size, ret);
}

static void caseCreateReplaces(Side *s, char *out, size_t size)
{
    int l = listener("klippy_uds");
    int sv[2];
    long ret;

    socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
    setPaths("klippy_client", "klippy_uds", "debug_mode");
    setState(s, sv[0], 1, NULL);
    ret = s->create();
    snprintf(out, size, "old fd %d, its peer sees", sv[0]);
    peerRead(sv[1], out, size);
    finish(s, out, size, ret);
    close(l);
}

static void caseCreateNoServer(Side *s, char *out, size_t size)
{
    setPaths("klippy_client", "no_such_server", "debug_mode");
    setState(s, -1, 0, NULL);
    out[0] = '\0';
    finish(s, out, size, s->create());
}

static void caseCreateNoClientDir(Side *s, char *out, size_t size)
{
    int l = listener("klippy_uds");

    setPaths("missing_dir/klippy_client", "klippy_uds", "debug_mode");
    setState(s, -1, 0, NULL);
    out[0] = '\0';
    finish(s, out, size, s->create());
    close(l);
}

static void caseCreateNoFd(Side *s, char *out, size_t size)
{
    struct rlimit old, low;
    int l = listener("klippy_uds");
    long ret;

    setPaths("klippy_client", "klippy_uds", "debug_mode");
    setState(s, -1, 0, NULL);
    getrlimit(RLIMIT_NOFILE, &old);
    low = old;
    low.rlim_cur = (rlim_t)lowestFree();
    setrlimit(RLIMIT_NOFILE, &low);
    ret = s->create();
    setrlimit(RLIMIT_NOFILE, &old);
    out[0] = '\0';
    finish(s, out, size, ret);
    close(l);
}

static void caseReadDown(Side *s, char *out, size_t size)
{
    char buf[64] = "untouched";
    long ret;

    setState(s, -1, 0, NULL);
    ret = s->readFrom(buf, sizeof(buf));
    snprintf(out, size, "buf='%s'", buf);
    finish(s, out, size, ret);
}

static void readWith(Side *s, char *out, size_t size, const char *pending, size_t want, int closePeer)
{
    int sv[2], d1[2], d2[2];
    int clients[8] = {0};
    char buf[256];
    long ret;

    socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
    socketpair(AF_UNIX, SOCK_STREAM, 0, d1);
    socketpair(AF_UNIX, SOCK_STREAM, 0, d2);
    clients[0] = d1[0];
    clients[5] = d2[0];
    if (pending != NULL && send(sv[1], pending, strlen(pending), 0) < 0)
        _exit(8);
    if (closePeer)
        close(sv[1]);
    setState(s, sv[0], 1, clients);
    memset(buf, '.', sizeof(buf));
    buf[sizeof(buf) - 1] = '\0';
    ret = s->readFrom(buf, want);
    snprintf(out, size, "buf='%.32s'", buf);
    peerRead(d1[1], out, size);
    peerRead(d2[1], out, size);
    finish(s, out, size, ret);
}

static void caseReadData(Side *s, char *out, size_t size)
{
    readWith(s, out, size, "{\"id\": 1}\x03", 200, 0);
}

static void caseReadShort(Side *s, char *out, size_t size)
{
    readWith(s, out, size, "0123456789", 4, 0);
}

static void caseReadIdle(Side *s, char *out, size_t size)
{
    readWith(s, out, size, NULL, 200, 0);
}

static void caseReadEof(Side *s, char *out, size_t size)
{
    readWith(s, out, size, NULL, 200, 1);
}

static void caseReadError(Side *s, char *out, size_t size)
{
    int l = listener("klippy_uds");
    struct sockaddr_un a;
    int c = socket(AF_UNIX, SOCK_STREAM, 0);
    char buf[64];

    memset(&a, 0, sizeof(a));
    a.sun_family = AF_UNIX;
    snprintf(a.sun_path, sizeof(a.sun_path), "%s/klippy_uds", dir);
    if (connect(c, (struct sockaddr *)&a, sizeof(a)) != 0)
        _exit(8);
    setState(s, l, 1, NULL);
    out[0] = '\0';
    finish(s, out, size, s->readFrom(buf, sizeof(buf)));
}

static void caseWriteDown(Side *s, char *out, size_t size)
{
    setState(s, -1, 0, NULL);
    out[0] = '\0';
    finish(s, out, size, s->writeTo("x", 1));
}

static void writeWith(Side *s, char *out, size_t size, size_t len, int closePeer, int fill)
{
    static char frame[300000];
    int sv[2];
    long ret;
    size_t i;

    socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
    for (i = 0; i < sizeof(frame); i++)
        frame[i] = (char)('a' + i % 26);
    frame[len < sizeof(frame) ? len : sizeof(frame) - 1] = '\0';
    if (closePeer)
        close(sv[1]);
    if (fill) {
        fcntl(sv[0], F_SETFL, O_NONBLOCK);
        while (send(sv[0], frame, 1000, MSG_DONTWAIT) > 0)
            ;
        if (recv(sv[1], frame + sizeof(frame) / 2, 5000, 0) < 0)
            _exit(8);
    }
    setState(s, sv[0], 1, NULL);
    ret = s->writeTo(frame, len);
    out[0] = '\0';
    if (!closePeer && !fill)
        peerRead(sv[1], out, size);
    finish(s, out, size, ret);
}

static void caseWriteOk(Side *s, char *out, size_t size)
{
    writeWith(s, out, size, 26, 0, 0);
}

static void caseWriteEmpty(Side *s, char *out, size_t size)
{
    writeWith(s, out, size, 0, 0, 0);
}

static void caseWriteBrokenPipe(Side *s, char *out, size_t size)
{
    writeWith(s, out, size, 26, 1, 0);
}

static void caseWritePartial(Side *s, char *out, size_t size)
{
    writeWith(s, out, size, 200000, 0, 1);
}

static void caseWriteBadFd(Side *s, char *out, size_t size)
{
    setState(s, 60, 1, NULL);
    out[0] = '\0';
    finish(s, out, size, s->writeTo("x", 1));
}

static void caseConnectOk(Side *s, char *out, size_t size)
{
    int l = listener("klippy_uds");

    setPaths("klippy_client", "klippy_uds", "debug_mode");
    setState(s, -1, 0, NULL);
    out[0] = '\0';
    finish(s, out, size, s->connectTo());
    close(l);
}

static void caseConnectFail(Side *s, char *out, size_t size)
{
    setPaths("klippy_client", "no_such_server", "debug_mode");
    setState(s, -1, 0, NULL);
    out[0] = '\0';
    finish(s, out, size, s->connectTo());
}

static void caseDisconnect(Side *s, char *out, size_t size)
{
    int sv[2];
    long ret;

    socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
    setState(s, sv[0], 1, NULL);
    ret = s->disconnect();
    out[0] = '\0';
    peerRead(sv[1], out, size);
    finish(s, out, size, ret);
}

static void caseDisconnectTwice(Side *s, char *out, size_t size)
{
    setState(s, -1, 0, NULL);
    out[0] = '\0';
    finish(s, out, size, s->disconnect());
}

static void caseForward(Side *s, char *out, size_t size)
{
    int a[2], b[2], c[2];
    int clients[8] = {0};
    long ret;

    socketpair(AF_UNIX, SOCK_STREAM, 0, a);
    socketpair(AF_UNIX, SOCK_STREAM, 0, b);
    socketpair(AF_UNIX, SOCK_STREAM, 0, c);
    close(c[1]);
    clients[0] = a[0];
    clients[3] = c[0];
    clients[7] = b[0];
    setState(s, -1, 0, clients);
    ret = s->forward("klippy bytes", 12);
    out[0] = '\0';
    peerRead(a[1], out, size);
    peerRead(b[1], out, size);
    finish(s, out, size, ret);
}

static void startWith(Side *s, char *out, size_t size, int flag, int result)
{
    char path[600];

    setPaths("klippy_client", "klippy_uds", "debug_mode");
    snprintf(path, sizeof(path), "%s/debug_mode", dir);
    unlink(path);
    if (flag)
        close(open(path, O_CREAT | O_WRONLY, 0600));
    threadResult = result;
    setState(s, -1, 0, NULL);
    out[0] = '\0';
    finish(s, out, size, s->start());
    unlink(path);
}

static void caseStartNoFlag(Side *s, char *out, size_t size)
{
    startWith(s, out, size, 0, 0);
}

static void caseStartFlag(Side *s, char *out, size_t size)
{
    startWith(s, out, size, 1, 0);
}

static void caseStartFails(Side *s, char *out, size_t size)
{
    startWith(s, out, size, 1, 11);
}

/* The bridge, per side in a child of its own network namespace: a grandchild runs the side's thread body on a fresh
 * thread stack and a reader thread on the side's read function (klippy's receive thread); the child drives TCP
 * clients from fixed ports and records what every peer gets; the grandchild's log lines go to a file. */
static Side *bridgeSide;
static int *forwardsDone; /* shared with the grandchild: how many of klippy's messages have gone to every client */

static void *readerBody(void *arg)
{
    char buf[4096];

    (void)arg;
    while (1) {
        if (bridgeSide->readFrom(buf, sizeof(buf)) > 0)
            __atomic_add_fetch(forwardsDone, 1, __ATOMIC_SEQ_CST);
    }
    return NULL;
}

static void *bridgeBody(void *arg)
{
    (void)arg;
    return bridgeSide->thread();
}

static void loUp(void)
{
    struct ifreq r;
    int fd = socket(AF_INET, SOCK_DGRAM, 0);

    memset(&r, 0, sizeof(r));
    strcpy(r.ifr_name, "lo");
    if (ioctl(fd, SIOCGIFFLAGS, &r) != 0)
        harnessFailed("lo's flags");
    r.ifr_flags |= IFF_UP;
    if (ioctl(fd, SIOCSIFFLAGS, &r) != 0)
        harnessFailed("lo up");
    close(fd);
}

static int tcpClient(int port, FILE *ev)
{
    struct sockaddr_in me, srv;
    struct pollfd none = {-1, 0, 0};
    int fd = -1, one = 1, tries;

    memset(&me, 0, sizeof(me));
    me.sin_family = AF_INET;
    me.sin_port = htons((unsigned short)port);
    me.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    memset(&srv, 0, sizeof(srv));
    srv.sin_family = AF_INET;
    srv.sin_port = htons(8898);
    srv.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    for (tries = 0; tries < 1000; tries++) {
        fd = socket(AF_INET, SOCK_STREAM, 0);
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
        if (bind(fd, (struct sockaddr *)&me, sizeof(me)) == 0 &&
            connect(fd, (struct sockaddr *)&srv, sizeof(srv)) == 0)
            return fd;
        close(fd);
        poll(&none, 0, 10);
    }
    fprintf(ev, "client %d connect failed errno %d\n", port, errno);
    return -1;
}

static void expect(FILE *ev, const char *who, int fd, size_t want)
{
    char buf[8192];
    size_t got = 0;
    ssize_t n;
    struct pollfd p = {fd, POLLIN, 0};
    unsigned long sum = 0;
    size_t i;

    while (got < want && poll(&p, 1, 10000) > 0) {
        n = recv(fd, buf + got, want - got, 0);
        if (n <= 0)
            break;
        got += (size_t)n;
    }
    for (i = 0; i < got; i++)
        sum = sum * 31 + (unsigned char)buf[i];
    fprintf(ev, "%s got %zu of %zu sum %lx head '%.*s'\n", who, got, want, sum, (int)(got < 40 ? got : 40), buf);
}

static char sessionLog[600];

static void waitLog(FILE *ev, const char *marker)
{
    char text[65536];
    struct pollfd none = {-1, 0, 0};
    size_t n;
    FILE *f;
    int tries;

    for (tries = 0; tries < 1000; tries++) {
        if ((f = fopen(sessionLog, "r")) != NULL) {
            n = fread(text, 1, sizeof(text) - 1, f);
            fclose(f);
            text[n] = '\0';
            if (strstr(text, marker) != NULL)
                return;
        }
        poll(&none, 0, 10);
    }
    fprintf(ev, "no '%s' in the log within 10 s\n", marker);
}

static void sendAll(FILE *ev, int fd, const char *data, size_t len)
{
    ssize_t n = send(fd, data, len, 0);

    if (n != (ssize_t)len)
        fprintf(ev, "send of %zu on fd %d gave %zd errno %d\n", len, fd, n, errno);
}

/* A client that joins while the forward loop still runs gets the message or not, by chance: wait the loop out. */
static void broadcast(FILE *ev, int kpeer, const char *data, int nth)
{
    struct pollfd none = {-1, 0, 0};
    int tries;

    sendAll(ev, kpeer, data, 2);
    for (tries = 0; tries < 10000; tries++) {
        if (__atomic_load_n(forwardsDone, __ATOMIC_SEQ_CST) >= nth)
            return;
        poll(&none, 0, 1);
    }
    fprintf(ev, "'%s' not forwarded within 10 s\n", data);
}

static void session(int kpeer, FILE *ev, int variant)
{
    static char big[5000];
    int c[12];
    int i;
    struct linger hard = {1, 0};

    if (variant == 1) {
        expect(ev, "nothing-expected klippy", kpeer, 1);
        return;
    }
    c[0] = tcpClient(41001, ev);
    sendAll(ev, c[0], "a1", 2);
    expect(ev, "klippy<-a", kpeer, 2);
    broadcast(ev, kpeer, "k1", 1);
    expect(ev, "a<-klippy", c[0], 2);
    c[1] = tcpClient(41002, ev);
    sendAll(ev, c[1], "b1", 2);
    expect(ev, "klippy<-b", kpeer, 2);
    broadcast(ev, kpeer, "k2", 2);
    expect(ev, "a<-klippy", c[0], 2);
    expect(ev, "b<-klippy", c[1], 2);
    for (i = 2; i < 8; i++) {
        c[i] = tcpClient(41001 + i, ev);
        sendAll(ev, c[i], "cc", 2);
        expect(ev, "klippy<-c", kpeer, 2);
    }
    c[8] = tcpClient(41009, ev);
    expect(ev, "ninth<-full", c[8], 4096);
    close(c[0]);
    waitLog(ev, "client (0) exit");
    c[9] = tcpClient(41010, ev);
    sendAll(ev, c[9], "j1", 2);
    expect(ev, "klippy<-j", kpeer, 2);
    memset(big, 'x', sizeof(big));
    sendAll(ev, c[1], big, 4096);
    expect(ev, "klippy<-b4096", kpeer, 4096);
    sendAll(ev, c[1], big, 5000);
    expect(ev, "klippy<-b5000", kpeer, 5000);
    setsockopt(c[2], SOL_SOCKET, SO_LINGER, &hard, sizeof(hard));
    close(c[2]);
    waitLog(ev, "client (2) exit");
    c[10] = tcpClient(41011, ev);
    sendAll(ev, c[10], "l1", 2);
    expect(ev, "klippy<-l", kpeer, 2);
    broadcast(ev, kpeer, "k3", 3);
    expect(ev, "b<-klippy", c[1], 2);
    expect(ev, "l<-klippy", c[10], 2);
}

static void caseBridge(Side *s, char *out, size_t size, int variant)
{
    char evPath[600], logPath[600];
    int sv[2], status = 0, blocker = -1, clients[8] = {0};
    pid_t child, grand;
    FILE *ev, *f;
    pthread_t t1, t2;
    struct sockaddr_in a;
    size_t used;
    int ch;

    snprintf(evPath, sizeof(evPath), "%s/%s_bridge%d_events.txt", dir, s->name, variant);
    snprintf(logPath, sizeof(logPath), "%s/%s_bridge%d_log.txt", dir, s->name, variant);
    snprintf(sessionLog, sizeof(sessionLog), "%s", logPath);
    unlink(logPath);
    fflush(stdout);
    forwardsDone = mmap(NULL, sizeof(*forwardsDone), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (forwardsDone == MAP_FAILED)
        harnessFailed("the shared counter");
    child = fork();
    if (child == 0) {
        forkedSide = 1;
        if (unshare(CLONE_NEWNET) != 0)
            harnessFailed("the bridge's network namespace");
        loUp();
        if (variant == 1) {
            blocker = socket(AF_INET, SOCK_STREAM, 0);
            memset(&a, 0, sizeof(a));
            a.sin_family = AF_INET;
            a.sin_port = htons(8898);
            if (bind(blocker, (struct sockaddr *)&a, sizeof(a)) != 0)
                harnessFailed("the port blocker's bind");
        }
        socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
        setState(s, sv[0], 1, clients);
        ev = fopen(evPath, "w");
        setvbuf(ev, NULL, _IONBF, 0);
        grand = fork();
        if (grand == 0) {
            close(sv[1]);
            logFd = open(logPath, O_CREAT | O_TRUNC | O_WRONLY | O_APPEND, 0600);
            recordSelect = 0;
            bridgeSide = s;
            realThread(&t1, readerBody, NULL);
            realThread(&t2, bridgeBody, NULL);
            pthread_join(t2, NULL);
            note("[thread returned]");
            while (1)
                pause();
        }
        close(sv[0]);
        session(sv[1], ev, variant);
        fclose(ev);
        kill(grand, SIGKILL);
        waitpid(grand, &status, 0);
        _exit(WIFEXITED(status) && WEXITSTATUS(status) == HARNESS_FAILED ? HARNESS_FAILED : 0);
    }
    waitpid(child, &status, 0);
    munmap(forwardsDone, sizeof(*forwardsDone));
    if (WIFEXITED(status) && WEXITSTATUS(status) == HARNESS_FAILED) {
        printf("ERROR bridge%d: the %s side's harness step failed\n", variant, s->name);
        fflush(stdout);
        _exit(2);
    }
    snprintf(out, size, "child=%d events=[", status);
    if ((f = fopen(evPath, "r")) != NULL) {
        while ((ch = fgetc(f)) != EOF && (used = strlen(out)) < size - 2) {
            out[used] = ch == '\n' ? ';' : (char)ch;
            out[used + 1] = '\0';
        }
        fclose(f);
    }
    strncat(out, "] log=[", size - strlen(out) - 1);
    if ((f = fopen(logPath, "r")) != NULL) {
        while ((ch = fgetc(f)) != EOF && (used = strlen(out)) < size - 2) {
            out[used] = (char)ch;
            out[used + 1] = '\0';
        }
        fclose(f);
    }
    strncat(out, "]", size - strlen(out) - 1);
    (void)blocker;
}

static void caseBridgeSession(Side *s, char *out, size_t size)
{
    caseBridge(s, out, size, 0);
}

static void caseBridgeBindBusy(Side *s, char *out, size_t size)
{
    caseBridge(s, out, size, 1);
}

static int compare(const char *what, Case fn)
{
    static char stockSide[65536], oursSide[65536];
    int base = lowestFree(), same;

    caseName = what;
    logLine[0] = '\0';
    fn(&stock, stockSide, sizeof(stockSide));
    closeFrom(base);
    logLine[0] = '\0';
    fn(&ours, oursSide, sizeof(oursSide));
    closeFrom(base);
    if (strlen(stockSide) >= sizeof(stockSide) - 2 || strlen(oursSide) >= sizeof(oursSide) - 2) {
        printf("ERROR %s: a side's output fills its buffer\n", what);
        fflush(stdout);
        _exit(2);
    }
    same = strcmp(stockSide, oursSide) == 0;
    printf("%s %s | stock %s | ours %s\n", same ? "OK" : "MISMATCH", what, stockSide, oursSide);
    return same ? 0 : 1;
}

__attribute__((constructor)) static void replayMain(void)
{
    static const struct {
        const char *name;
        Case fn;
    } cases[] = {
        {"isConnected", caseIsConnected},       {"close.socket", caseCloseSocket},
        {"close.pipe", caseClosePipe},          {"close.bad", caseCloseBad},
        {"create.ok", caseCreateOk},            {"create.replaces", caseCreateReplaces},
        {"create.noServer", caseCreateNoServer}, {"create.noClientDir", caseCreateNoClientDir},
        {"create.noFd", caseCreateNoFd},        {"read.down", caseReadDown},
        {"read.data", caseReadData},            {"read.short", caseReadShort},
        {"read.idle", caseReadIdle},            {"read.eof", caseReadEof},
        {"read.error", caseReadError},          {"write.down", caseWriteDown},
        {"write.ok", caseWriteOk},              {"write.empty", caseWriteEmpty},
        {"write.brokenPipe", caseWriteBrokenPipe}, {"write.partial", caseWritePartial},
        {"write.badFd", caseWriteBadFd},        {"connect.ok", caseConnectOk},
        {"connect.fail", caseConnectFail},      {"disconnect", caseDisconnect},
        {"disconnect.twice", caseDisconnectTwice}, {"forward", caseForward},
        {"start.noFlag", caseStartNoFlag},      {"start.flag", caseStartFlag},
        {"start.fails", caseStartFails},        {"bridge.session", caseBridgeSession},
        {"bridge.bindBusy", caseBridgeBindBusy},
    };
    const char *scratch = getenv("K2_SK_DIR");
    unsigned int i;
    int bad = 0;

    if (scratch == NULL || strlen(scratch) > 70) {
        printf("ERROR no usable K2_SK_DIR\n");
        fflush(stdout);
        _exit(2);
    }
    snprintf(dir, sizeof(dir), "%s", scratch);
    signal(SIGPIPE, SIG_IGN);
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
        bad += compare(cases[i].name, cases[i].fn);
    printf("TOTAL %u MISMATCH %d\n", i, bad);
    fflush(stdout);
    _exit(bad != 0);
}
