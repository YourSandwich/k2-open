/* Control/SocketKlipper.c: the socket to klippy's API and the TCP 8898 remote debug bridge (master-server
 * 0x51074-0x52070). The names are ours: stock is stripped and its log text names no function. */
#ifndef SOCKETKLIPPER_H
#define SOCKETKLIPPER_H

#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>

bool SocketKlipperIsConnected(void);
int SocketKlipperClose(int fd);
int SocketKlipperCreate(void);
ssize_t SocketKlipperRead(void *buf, size_t size);
int SocketKlipperWrite(void *buf, size_t size);
int SocketKlipperConnect(void);
int SocketKlipperDisconnect(void);
int SocketKlipperForwardDebug(void *buf, int len);
void *SocketKlipperDebugThread();
int SocketKlipperStartDebugThread(void);

#endif
