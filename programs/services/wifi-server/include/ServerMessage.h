/* Message/ServerMessage.c of stock 1.1.8.0's wifi-server: its two queues, and the test whether Creality's cloud answers.
 * Names but the file's and ServerMessageInit are made up. GPLv3. */
#ifndef SERVERMESSAGE_H
#define SERVERMESSAGE_H

#include <pthread.h>
#include <stddef.h>

int PingCloud(void);                          /* 0x12ba8: 0 when it answers; without the user's consent it is not asked */
pthread_t *ServerMessageInit(void *arg);      /* 0x12db8: the thread that reads the queue, NULL on a failure */
int ServerMessageSend(void *msg, size_t len); /* 0x12e58: into its own queue; nothing calls it */
int SendToManager(void *msg, size_t len);     /* 0x12edc: to master-server */
int ServerMessageRelease(void);               /* 0x13468: ends wpa_supplicant and with it this program */

#endif
