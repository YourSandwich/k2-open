/* Message/ServerMessage.cpp of stock 1.1.8.0's app-server: the queues to master-server and to the camera's web server. Names but the file's are ours. GPLv3. */
#ifndef SERVERMESSAGE_H
#define SERVERMESSAGE_H

#include <pthread.h>
#include <stddef.h>

/* Not used here: stock has their constants in every file that includes this one. */
#include <memory>
#include <condition_variable>
#include <mutex>
#include <regex>

pthread_t *ServerMessageInit();
void ServerMessageStop();
int SendToManager(void *msg, size_t size);
int SendToWebrtc(void *msg, size_t size);
int ServerMessageRelease();
int CreateBindQrCode();
int HandleCloudState(int state);

#endif
