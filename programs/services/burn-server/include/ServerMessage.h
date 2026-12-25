/* Message/ServerMessage.c of stock 1.1.8.0's burn-server: its two queues and the thread that reads them. Names but the
 * file's and ServerMessageInit are made up. GPLv3. */
#ifndef SERVERMESSAGE_H
#define SERVERMESSAGE_H

#include <pthread.h>
#include <stddef.h>

pthread_t *ServerMessageInit(void *arg);          /* 0x126e4: the thread that reads the queue, NULL on a failure */
int ServerMessageSend(void *msg, size_t len);     /* 0x12750: into its own queue; nothing calls it */
int SendToManager(void *msg, size_t len);         /* 0x127d4: to master-server */
int ServerMessageRelease(void);                   /* 0x12b2c: does nothing */

#endif
