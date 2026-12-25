/* The Unix socket to klippy's API (/tmp/klippy_uds) and the TCP 8898 remote debug bridge that copies klippy's bytes
 * both ways when the debug_mode flag file exists (master-server 1.1.8.0 0x51e4c-0x52f04, ten functions in stock's order). */
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdbool.h>
#include <string.h>
#include <strings.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "FileManager.h"
#include "SocketKlipper.h"
#include "logc.h"

#define REMOTE_DEBUG_FULL_MSG "The number of clients joined by the server has reached the maximum value and cannot join!\n"

static int klipperSockFd = -1;
static bool klipperConnected;
int remoteDebugClientFds[8];

bool SocketKlipperIsConnected(void)
{
    return klipperConnected;
}

int SocketKlipperClose(int fd)
{
    int rc;

    rc = shutdown(fd, SHUT_RDWR);
    if (rc < 0) {
        logcImpl(3, "Control/SocketKlipper.c:50", "rc = %d; shutdown error, %s\n", rc, strerror(errno));
        return -1;
    }
    rc = close(fd);
    if (rc < 0) {
        logcImpl(3, "Control/SocketKlipper.c:57", "rc = %d; close error, %s\n", rc, strerror(errno));
        return -1;
    }
    return 0;
}

int SocketKlipperCreate(void)
{
    int sockFd;
    int rc;
    struct sockaddr_un clientAddr;
    struct sockaddr_un serverAddr;

    if (klipperSockFd != -1) {
        SocketKlipperClose(klipperSockFd);
        klipperSockFd = -1;
        klipperConnected = false;
    }
    unlink(FileManagerGetTmpKlippyClientPath());
    sockFd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sockFd == -1) {
        logcImpl(3, "Control/SocketKlipper.c:84", "create socket error\n");
        return -1;
    }
    logcImpl(1, "Control/SocketKlipper.c:87", "create klipper socket = %d", sockFd);
    clientAddr.sun_family = AF_UNIX;
    strcpy(clientAddr.sun_path, FileManagerGetTmpKlippyClientPath());
    rc = bind(sockFd, (struct sockaddr *)&clientAddr, sizeof(clientAddr));
    if (rc == -1) {
        logcImpl(3, "Control/SocketKlipper.c:95", "bind socket error, %s\n", strerror(errno));
        SocketKlipperClose(sockFd);
        sockFd = -1;
        return -1;
    }
    serverAddr.sun_family = AF_UNIX;
    strcpy(serverAddr.sun_path, FileManagerGetTmpKlippyUdsPath());
    rc = connect(sockFd, (struct sockaddr *)&serverAddr, sizeof(serverAddr));
    if (rc == -1) {
        logcImpl(3, "Control/SocketKlipper.c:107", "connect error, %s\n", strerror(errno));
        SocketKlipperClose(sockFd);
        sockFd = -1;
        return -1;
    }
    klipperSockFd = sockFd;
    klipperConnected = true;
    return 0;
}

ssize_t SocketKlipperRead(void *buf, size_t size)
{
    fd_set readFds;
    struct timeval timeout;
    int ret;
    ssize_t len;

    if (!klipperConnected) {
        logcImpl(3, "Control/SocketKlipper.c:149", "klipper socket fail\n");
        sleep(2);
        return -1;
    }
    FD_ZERO(&readFds);
    FD_SET(klipperSockFd, &readFds);
    timeout.tv_sec = 10;
    timeout.tv_usec = 0;
    ret = select(klipperSockFd + 1, &readFds, NULL, NULL, &timeout);
    if (ret != 0) {
        len = read(klipperSockFd, buf, size);
        if (len == -1) {
            logcImpl(3, "Control/SocketKlipper.c:170", "receive data error, %s\n", strerror(errno));
            return -1;
        }
        SocketKlipperForwardDebug(buf, len);
        return len;
    }
    return -1;
}

int SocketKlipperWrite(void *buf, size_t size)
{
    ssize_t len;

    if (!klipperConnected) {
        logcImpl(3, "Control/SocketKlipper.c:189", "klipper socket fail\n");
        return -1;
    }
    len = write(klipperSockFd, buf, size);
    if (len == 0) {
        logcImpl(2, "Control/SocketKlipper.c:196", "send buffer full\n");
        return -1;
    }
    if (len == -1) {
        logcImpl(3, "Control/SocketKlipper.c:201", "send data error, %s\n", strerror(errno));
        return -1;
    }
    if (size != (size_t)len) {
        logcImpl(2, "Control/SocketKlipper.c:206", "send data error = %s", (char *)buf);
        return -1;
    }
    return 0;
}

int SocketKlipperConnect(void)
{
    int rc;

    rc = SocketKlipperCreate();
    if (rc < 0) {
        logcImpl(3, "Control/SocketKlipper.c:223", "create klipper socket fail\n");
        return -1;
    }
    return 0;
}

int SocketKlipperDisconnect(void)
{
    logcImpl(2, "Control/SocketKlipper.c:236",
             "Actively disconnect the socket connection and wait for reconnection!\n\n\n");
    SocketKlipperClose(klipperSockFd);
    klipperSockFd = -1;
    klipperConnected = false;
    return 0;
}

int SocketKlipperForwardDebug(void *buf, int len)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (remoteDebugClientFds[i] != 0)
            send(remoteDebugClientFds[i], buf, len, 0);
    }
    return 0;
}

void *SocketKlipperDebugThread()
{
    int rc;
    int retry;
    unsigned int zeroIndex;
    int maxFd;
    int i;
    int slot;
    int k;
    int j;
    int recvLen;
    int serverFd;
    int maxRetry;
    fd_set *zeroSet;
    int ready;
    int clientFd;
    struct sockaddr_in serverAddr;
    int reuse;
    char fullMessage[4096];
    char buffer[4096];
    fd_set readFds;
    struct sockaddr_in clientAddr;
    socklen_t clientAddrLen;

    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(8898);
    serverAddr.sin_addr.s_addr = htonl(INADDR_ANY);
    bzero(&(serverAddr.sin_zero), 8);
    serverFd = socket(AF_INET, SOCK_STREAM, 0);
    if (serverFd == -1) {
        logcImpl(3, "Control/SocketKlipper.c:285", "remote debug socket error: %s\n", strerror(errno));
        return (void *)1;
    }
    reuse = 1;
    if (setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) == -1)
        logcImpl(2, "Control/SocketKlipper.c:291", "remote debug setsockopt SO_REUSEADDR error: %s\n",
                 strerror(errno));
    maxRetry = 5;
    rc = -1;
    for (retry = 0; retry < maxRetry; retry++) {
        rc = bind(serverFd, (struct sockaddr *)&serverAddr, sizeof(serverAddr));
        if (rc == 0)
            break;
        logcImpl(2, "Control/SocketKlipper.c:303", "remote debug bind error (retry %d/%d): %s\n", retry + 1, maxRetry,
                 strerror(errno));
        if (retry + 1 < maxRetry)
            sleep(1);
    }
    if (rc == -1) {
        close(serverFd);
        logcImpl(3, "Control/SocketKlipper.c:310", "remote debug bind failed after %d retries\n", maxRetry);
        return (void *)1;
    }
    if (listen(serverFd, 5) == -1) {
        logcImpl(3, "Control/SocketKlipper.c:316", "remote debug listen error: %s\n", strerror(errno));
        close(serverFd);
        return (void *)1;
    }
    zeroSet = &readFds;
    for (zeroIndex = 0; zeroIndex < sizeof(fd_set) / sizeof(__fd_mask); zeroIndex++)
        __FDS_BITS(zeroSet)[zeroIndex] = 0;
    maxFd = -1;
    while (1) {
        FD_SET(serverFd, &readFds);
        if (maxFd < serverFd)
            maxFd = serverFd;
        for (i = 0; i < 8; i++) {
            if (remoteDebugClientFds[i] != 0) {
                FD_SET(remoteDebugClientFds[i], &readFds);
                if (maxFd < remoteDebugClientFds[i])
                    maxFd = remoteDebugClientFds[i];
            }
        }
        ready = select(maxFd + 1, &readFds, NULL, NULL, NULL);
        if (ready < 0) {
            logcImpl(3, "Control/SocketKlipper.c:351", "remote debug select fail\n");
            continue;
        }
        if (FD_ISSET(serverFd, &readFds)) {
            clientFd = accept(serverFd, (struct sockaddr *)&clientAddr, &clientAddrLen);
            logcImpl(1, "Control/SocketKlipper.c:362", "new connection clientSockFd = %d", clientFd);
            if (clientFd > 0) {
                slot = -1;
                for (k = 0; k < 8; k++) {
                    if (remoteDebugClientFds[k] == 0) {
                        slot = k;
                        remoteDebugClientFds[k] = clientFd;
                        break;
                    }
                }
                if (slot >= 0) {
                    logcImpl(1, "Control/SocketKlipper.c:377", "new client (%d) join success %s:%d", slot,
                             inet_ntoa(clientAddr.sin_addr), ntohs(clientAddr.sin_port));
                } else {
                    bzero(fullMessage, 4096);
                    strcpy(fullMessage, REMOTE_DEBUG_FULL_MSG);
                    send(clientFd, fullMessage, 4096, 0);
                    logcImpl(1, "Control/SocketKlipper.c:383", "client connec max, new client join fail %s:%d\n",
                             inet_ntoa(clientAddr.sin_addr), ntohs(clientAddr.sin_port));
                }
            }
        }
        for (j = 0; j < 8; j++) {
            if (remoteDebugClientFds[j] != 0 && FD_ISSET(remoteDebugClientFds[j], &readFds)) {
                bzero(buffer, 4096);
                recvLen = recv(remoteDebugClientFds[j], buffer, 4096, 0);
                if (recvLen > 0) {
                    if (recvLen > 4096)
                        recvLen = 4096;
                    /* Stock's terminator, kept: after a 4096-byte read it lands on fullMessage's first byte, which
                     * is zeroed before its only use. */
                    buffer[recvLen] = '\0';
                    SocketKlipperWrite(buffer, recvLen);
                } else if (recvLen < 0) {
                    logcImpl(2, "Control/SocketKlipper.c:405", "client (%d) recv fail\n", j);
                } else {
                    FD_CLR(remoteDebugClientFds[j], &readFds);
                    remoteDebugClientFds[j] = 0;
                    logcImpl(1, "Control/SocketKlipper.c:410", "client (%d) exit\n", j);
                }
            }
        }
    }
}

int SocketKlipperStartDebugThread(void)
{
    int rc;
    pthread_t tid;

    if (access(FileManagerGetDebugModePath(), F_OK) != 0) {
        logcImpl(2, "Control/SocketKlipper.c:430", "No Create Klipper Remote Debug Thread");
        return 0;
    }
    logcImpl(1, "Control/SocketKlipper.c:433", "Create Klipper Remote Debug Thread");
    rc = pthread_create(&tid, NULL, SocketKlipperDebugThread, NULL);
    if (rc != 0) {
        logcImpl(3, "Control/SocketKlipper.c:439", "create pthread error!\n");
        return -1;
    }
    return 0;
}
