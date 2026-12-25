/* The message queues to master-server and to the video program. web-server 1.1.8.0's Message/ServerMessage.h. Names are
 * ours. GPLv3. */
#ifndef SERVER_MESSAGE_H
#define SERVER_MESSAGE_H

#include <pthread.h>
#include <stddef.h>

#include "MsgFrame.h"

/* What goes to master-server; its answer carries the next number. */
enum WebCommand {
    WEB_CONTROL_PRINT = 1802,
    WEB_SHOW_TEXT = 1846,
};

pthread_t *ServerMessageInit(void *arg);
int ServerMessageRelease();
int sendToSelf(const MsgFrame *frame, size_t size);
int sendToMaster(const MsgFrame *frame, size_t size);
int sendMsgToWebrtc(const MsgFrame *frame, size_t size);

#endif
