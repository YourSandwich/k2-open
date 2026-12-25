/* Message/ServerMessage.c of stock 1.1.8.0's audio-server: its two queues and its player. Names but the file's and
 * ServerMessageInit are made up. GPLv3. */
#ifndef SERVERMESSAGE_H
#define SERVERMESSAGE_H

#include <pthread.h>
#include <stddef.h>

pthread_t *ServerMessageInit(void *arg);      /* 0x12a50: the thread that reads the queue, NULL on a failure */
int ServerMessageSend(void *msg, size_t len); /* 0x12aec: into its own queue; nothing calls it */
int SendToManager(void *msg, size_t len);     /* 0x12b70: to master-server */
int ServerMessageRelease(void);               /* 0x13170: does nothing */

#endif
