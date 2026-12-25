/* Message/ServerMessage.c of stock 1.1.8.0's audio-server: takes master-server's orders for beeps and sound files from
 * its queue and plays them one after the other in a thread of its own. GPLv3. */
#include "ServerMessage.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <unistd.h>

#include "AudioServer.pb-c.h"
#include "FileManager.h"
#define MSG_FRAME_NUMBER unsigned int
#include "MsgFrame.h"
#include "SystemServer.pb-c.h"
#include "logc.h"
#include "qlist.h"

enum { QUEUE_IN = 0x01054110, QUEUE_OUT = 0x010540e8, QUEUE_FLAGS = 0x3b6 };
enum { MSG_ORIGIN_AUDIO_SERVER = 52 };
enum { MSG_SERVER_TEST = 800, MSG_SERVER_TEST_REPLY = 801, MSG_VOICE = 802, MSG_MANAGER_TEST = 5000 };
enum { VOICE_BEEPS, VOICE_FILE };
enum { VOICES_MAX = 20 };

typedef struct Voice {
    int type;
    int count; /* of beeps */
    float beep[256]; /* seconds of sound and of silence in turn */
    char path[4096];
} Voice;

static int queueIn = -1;
static int queueOut = -1;
static qlist_t *voices;
static pthread_t messageThread;

static void HandleServerTest(MsgFrame *msg)
{
    ServerTest *test = server_test__unpack(NULL, msg->len, msg->data);
    if (test == NULL) {
        logcImpl(2, "Message/ServerMessage.c:60", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:64", "dialogue = %s\n", test->dialogue);
    server_test__free_unpacked(test, NULL);
    ServerTest reply = SERVER_TEST__INIT;
    reply.dialogue = "I am audio server!";
    unsigned char packed[MSG_FRAME_DATA] = {0};
    size_t len = server_test__pack(&reply, packed);
    MsgFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.mtype = 1;
    frame.origin = MSG_ORIGIN_AUDIO_SERVER;
    frame.cmd = MSG_SERVER_TEST_REPLY;
    frame.len = len;
    memcpy(frame.data, packed, len < MSG_FRAME_DATA ? len : MSG_FRAME_DATA);
    SendToManager(&frame, len + offsetof(MsgFrame, data));
}

static void HandleManagerTest(MsgFrame *msg)
{
    ManagerTest *test = manager_test__unpack(NULL, msg->len, msg->data);
    if (test == NULL) {
        logcImpl(2, "Message/ServerMessage.c:88", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:92", "dialogue = %s\n", test->dialogue);
    manager_test__free_unpacked(test, NULL);
}

static void HandleVoice(MsgFrame *msg)
{
    VoiceCommands *commands = voice_commands__unpack(NULL, msg->len, msg->data);
    if (commands == NULL) {
        logcImpl(2, "Message/ServerMessage.c:106", "unpack failed\n");
        return;
    }
    Voice *voice = malloc(sizeof(Voice));
    memset(voice, 0, sizeof(Voice));
    if (commands->beep != NULL) {
        logcImpl(1, "Message/ServerMessage.c:116", "beep size = %d", commands->n_beep);
        voice->type = VOICE_BEEPS;
        voice->count = commands->n_beep;
        memcpy(voice->beep, commands->beep, commands->n_beep * sizeof(float));
    } else if (commands->has_audio) {
        logcImpl(1, "Message/ServerMessage.c:123", "audio file name len = %d, path = %s\n", commands->audio.len,
                 commands->audio.data);
        voice->type = VOICE_FILE;
        memcpy(voice->path, commands->audio.data, commands->audio.len);
    } else {
        logcImpl(1, "Message/ServerMessage.c:128", "213156");
        free(voice);
    }
    voice_commands__free_unpacked(commands, NULL);
    if (voices->num >= voices->max) {
        logcImpl(2, "Message/ServerMessage.c:141", "voice buffer queue is full, voice is discarded\n");
        free(voice);
        return;
    }
        Q_MUTEX_ENTER(147, voices->qmutex);
        if (!qlist_addlast(voices, voice, sizeof(Voice))) {
            free(voice);
        }
        Q_MUTEX_LEAVE(151, voices->qmutex);
}

static void PlayNext(void)
{
    size_t size = 0;
    Voice *voice = qlist_popfirst(voices, &size);
    char command[4096];
    if (voice == NULL) {
        return;
    }
    switch (voice->type) {
    case VOICE_BEEPS:
        for (int i = 0; i < voice->count; i++) {
            if (i % 2 != 0) {
                usleep(voice->beep[i] * 1000.0f * 1000.0f);
            } else {
                snprintf(command, sizeof(command), "/usr/bin/beep.sh %f", voice->beep[i]);
                system(command);
            }
        }
        break;
    case VOICE_FILE:
        snprintf(command, sizeof(command), FileManagerGetAplayCmd(), voice->path);
        system(command);
        break;
    }
    qlist_release(voice);
}

static void HandleMessage(void)
{
    MsgFrame msg;
    int length = msgrcv(queueIn, &msg, sizeof(msg), 0, 0);
    if (length <= 0) {
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:205", "package len = %ld, origin %d, cmd %d, message len %ld", length,
             msg.origin, msg.cmd, msg.len);
    switch (msg.cmd) {
    case MSG_SERVER_TEST:
        HandleServerTest(&msg);
        break;
    case MSG_VOICE:
        HandleVoice(&msg);
        break;
    case MSG_MANAGER_TEST:
        HandleManagerTest(&msg);
        break;
    default:
        logcImpl(2, "Message/ServerMessage.c:217", "msg cmd file !!! origin %d, cmd %d\n", msg.origin, msg.cmd);
        break;
    }
}

static void EmptyQueue(void)
{
    MsgFrame msg;
    while (msgrcv(queueIn, &msg, sizeof(msg), 0, IPC_NOWAIT) != -1) {
    }
    logcImpl(1, "Message/ServerMessage.c:237", "The message queue has been emptied");
}

static void *MessageThread(void *arg)
{
    (void)arg;
    queueOut = msgget(QUEUE_OUT, QUEUE_FLAGS);
    if (queueOut == -1) {
        logcImpl(3, "Message/ServerMessage.c:255", "errno = %s\n", strerror(errno));
        logcImpl(3, "Message/ServerMessage.c:256", "create manager msg queue fail\n");
    }
    queueIn = msgget(QUEUE_IN, QUEUE_FLAGS);
    if (queueIn == -1) {
        logcImpl(3, "Message/ServerMessage.c:261", "errno = %s\n", strerror(errno));
        logcImpl(3, "Message/ServerMessage.c:262", "create manager msg queue fail\n");
    }
    EmptyQueue();
    while (1) {
        HandleMessage();
        usleep(10000);
    }
    return NULL;
}

static void *PlayThread(void *arg)
{
    (void)arg;
    voices = qlist(QLIST_THREADSAFE);
    qlist_setsize(voices, VOICES_MAX);
    while (1) {
        PlayNext();
        usleep(10000);
    }
    return NULL;
}

pthread_t *ServerMessageInit(void *arg)
{
    pthread_t playThread;
    logcImpl(1, "Message/ServerMessage.c:305", "audio server init");
    if (pthread_create(&messageThread, NULL, MessageThread, arg) != 0) {
        logcImpl(3, "Message/ServerMessage.c:310", "create pthread error!\n");
        return NULL;
    }
    if (pthread_create(&playThread, NULL, PlayThread, arg) != 0) {
        logcImpl(3, "Message/ServerMessage.c:319", "create pthread error!\n");
        return NULL;
    }
    return &messageThread;
}

int ServerMessageSend(void *msg, size_t len)
{
    if (queueIn == -1) {
        logcImpl(2, "Message/ServerMessage.c:336", "message queue or semaphore not created\n");
        return -1;
    }
    int sent = msgsnd(queueIn, msg, len, IPC_NOWAIT);
    if (sent == -1) {
        logcImpl(2, "Message/ServerMessage.c:343", "send msg fail, %s\n", strerror(errno));
    }
    return sent;
}

int SendToManager(void *msg, size_t len)
{
    if (queueOut == -1) {
        logcImpl(2, "Message/ServerMessage.c:359", "message queue or semaphore not created\n");
        return -1;
    }
    int sent = msgsnd(queueOut, msg, len, IPC_NOWAIT);
    if (sent == -1) {
        logcImpl(2, "Message/ServerMessage.c:366", "send msg fail, %s\n", strerror(errno));
    }
    return sent;
}

int ServerMessageRelease(void)
{
    return 0;
}
