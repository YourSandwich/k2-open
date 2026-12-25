/* Message/ServerMessage.c of stock 1.1.8.0's upgrade-server: its two queues and the updates it runs. Names but the
 * file's and ServerMessageInit are made up. GPLv3. */
#ifndef SERVERMESSAGE_H
#define SERVERMESSAGE_H

#include <pthread.h>
#include <stddef.h>

pthread_t *ServerMessageInit(void *arg);          /* 0x12c64: the thread that reads the queue, NULL on a failure */
int ServerMessageSend(void *msg, size_t len);     /* 0x12cd0: into its own queue; nothing calls it */
int SendToManager(void *msg, size_t len);         /* 0x12d54: to master-server */
unsigned short CountCrc16(const char *path);      /* 0x1294c: of a CFS image, 0 when it cannot be read */
int ServerMessageRelease(void);                   /* 0x13fb4: lets go of master-server's shared memory */

#endif
