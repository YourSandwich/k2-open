/* The queue to audio-server, the program that plays sounds: for a sound number it sends the path of a file or, on
 * printers with a buzzer, the lengths of the beeps. master-server 1.1.8.0's Audio/AudioManager.c (0x25d94-0x26aa8),
 * 1:1 reference in stock's function order. GPLv3. */
#define _GNU_SOURCE
#include "AudioManager.h"

#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <unistd.h>

#include "FileManager.h"
#include "MasterServer.pb-c.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "SaveFile.h"
#include "SystemServer.pb-c.h"
#include "logc.h"

enum { AUDIO_QUEUE_IN = 0x010540e8, AUDIO_QUEUE_OUT = 0x01054110, QUEUE_FLAGS = 0x3b6 };

static int audioQueueIn = -1;
static int audioQueueOut = -1;
static ManagerHandle audioHandle;
/* Seconds a beep and the pause after it last, in turn. Nothing plays the first one. */
static float beepUnused[6] __attribute__((unused)) = {0.2f, 0.1f, 0.2f, 0.2f, 30.0f, 0.15f};
static float beepError[7] = {0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f};
static float beepSlow[5] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
static float beepDone[5] = {0.4f, 0.3f, 0.4f, 0.3f, 0.4f};

static int AudioSend(void *msg, size_t len);
static int AudioSendToServer(void *msg, size_t len);

static const char *AudioLanguageFolder(int language)
{
    switch (language) {
    case 0:
        return "chinese";
    case 1:
        return "english";
    case 2:
        return "german";
    case 3:
        return "spanish";
    case 4:
        return "french";
    case 5:
        return "italian";
    case 6:
        return "portuguese";
    case 7:
        return "russian";
    case 8:
        return "turkish";
    case 9:
        return "japan";
    case 10:
        return "korean";
    }
    return "chinese";
}

static const char *AudioFileName(int number)
{
    switch (number) {
    case 1:
        switch (SaveFileGetSystemConfig().soundEffect) {
        case 1:
            return "1.sound_button_technology.wav";
        case 2:
            return "1.sound_button_smart.wav";
        case 3:
            return "1.sound_button_short.wav";
        case 4:
            return "1.sound_button_crisp.wav";
        }
        break;
    case 2:
        return "1.button_beep.wav";
    case 3:
        return "1.button_beep.wav";
    case 4:
        return "1.button_beep.wav";
    case 5:
        return "1.button_beep.wav";
    case 6:
        return "1.button_beep.wav";
    default:
        logcImpl(2, "Audio/AudioManager.c:101", "no such audio file path!\n\n");
        break;
    }
    return NULL;
}

static void AudioOnServerTest(MsgFrame *msg)
{
    ServerTest *request = server_test__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Audio/AudioManager.c:117", "unpack failed\n");
        return;
    }
    logcImpl(1, "Audio/AudioManager.c:121", "dialogue = %s\n", request->dialogue);
    server_test__free_unpacked(request, NULL);
}

static void AudioOnManagerTest(MsgFrame *msg)
{
    ManagerTest *request = manager_test__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Audio/AudioManager.c:135", "unpack failed\n");
        return;
    }
    logcImpl(1, "Audio/AudioManager.c:139", "dialogue = %s\n", request->dialogue);
    manager_test__free_unpacked(request, NULL);
}

static void AudioSetBeep(unsigned int number, VoiceCommands *voice)
{
    switch (number) {
    case 1:
    case 2:
        break;
    case 3:
        voice->n_beep = 5;
        voice->beep = beepSlow;
        break;
    case 4:
        voice->n_beep = 5;
        voice->beep = beepDone;
        break;
    case 5:
        voice->n_beep = 5;
        voice->beep = beepDone;
        break;
    case 6:
        voice->n_beep = 7;
        voice->beep = beepError;
        break;
    default:
        break;
    }
}

static void AudioOnPlay(MsgFrame *msg)
{
    AudioNum *request = audio_num__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Audio/AudioManager.c:188", "unpack failed\n");
        return;
    }
    SystemConfig config = SaveFileGetSystemConfig();
    logcImpl(1, "Audio/AudioManager.c:193", "sound_sw = %d", config.soundSw);
    if (config.soundSw != 0) {
        logcImpl(1, "Audio/AudioManager.c:196", "sound num = %d", request->data);
        char path[256] = {0};
        VoiceCommands voice = VOICE_COMMANDS__INIT;
        switch (config.model) {
        case 1014:
        case 1015:
        case 1017:
            AudioSetBeep(request->data, &voice);
            break;
        case 1001:
            snprintf(path, sizeof(path), "%s/%s/%s", FileManagerGetDefaultAudioPath(),
                     AudioLanguageFolder(config.language), AudioFileName(request->data));
            logcImpl(1, "Audio/AudioManager.c:215", "sound file path data = %s", path);
            voice.has_audio = 1;
            voice.audio.data = (uint8_t *)path;
            voice.audio.len = strlen(path) + 1;
            break;
        default:
            break;
        }
        MSG_FRAME_PACK(MSG_ORIGIN_AUDIO, 802, voice_commands, &voice);
        AudioSendToServer(&frame, size);
    }
    audio_num__free_unpacked(request, NULL);
}

static void AudioDispatch(void)
{
    MsgFrame msg;
    ssize_t size = msgrcv(audioQueueIn, &msg, sizeof(msg), 0, 0);
    if (size > 0) {
        if (msg.cmd != 5009 && msg.cmd != 5002 && msg.cmd != 6087 && msg.cmd != 8506 && msg.cmd != 5023) {
            logcImpl(1, "Audio/AudioManager.c:252", "package len = %ld, origin %d, cmd %d, message len %ld", size,
                     msg.origin, msg.cmd, msg.len);
        }
        switch (msg.cmd) {
        case 801:
            AudioOnServerTest(&msg);
            break;
        case 5000:
            AudioOnManagerTest(&msg);
            break;
        case 5007:
            AudioOnPlay(&msg);
            break;
        default:
            logcImpl(2, "Audio/AudioManager.c:264", "msg cmd file !!! origin %d, cmd %d\n", msg.origin, msg.cmd);
            break;
        }
    }
}

static void AudioEmptyQueue(void)
{
    MsgFrame msg;
    ssize_t size;
    while (1) {
        size = msgrcv(audioQueueIn, &msg, sizeof(msg), 0, IPC_NOWAIT);
        if (size == -1) {
            logcImpl(1, "Audio/AudioManager.c:284", "The message queue has been emptied");
            break;
        }
    }
}

static void *AudioThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "AudioManager");
    audioQueueIn = msgget(AUDIO_QUEUE_IN, QUEUE_FLAGS);
    if (audioQueueIn == -1) {
        logcImpl(3, "Audio/AudioManager.c:303", "errno = %s\n", strerror(errno));
        logcImpl(3, "Audio/AudioManager.c:304", "create manager msg queue fail\n");
    }
    audioQueueOut = msgget(AUDIO_QUEUE_OUT, QUEUE_FLAGS);
    if (audioQueueOut == -1) {
        logcImpl(3, "Audio/AudioManager.c:309", "errno = %s\n", strerror(errno));
        logcImpl(3, "Audio/AudioManager.c:310", "create manager msg queue fail\n");
    }
    AudioEmptyQueue();
    while (1) {
        AudioDispatch();
        usleep(10000);
    }
    return NULL;
}

ManagerHandle *AudioManagerInit(void *arg)
{
    logcImpl(1, "Audio/AudioManager.c:332", "audio manager init");
    int ret = pthread_create(&audioHandle.thread, NULL, AudioThread, arg);
    if (ret != 0) {
        logcImpl(3, "Audio/AudioManager.c:336", "create pthread error!\n");
        return NULL;
    }
    audioHandle.send = AudioSend;
    return &audioHandle;
}

static int AudioSend(void *msg, size_t len)
{
    if (audioQueueIn == -1) {
        logcImpl(2, "Audio/AudioManager.c:354", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(audioQueueIn, msg, len, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "Audio/AudioManager.c:361", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

static int AudioSendToServer(void *msg, size_t len)
{
    if (audioQueueOut == -1) {
        logcImpl(2, "Audio/AudioManager.c:377", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(audioQueueOut, msg, len, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "Audio/AudioManager.c:384", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

int AudioManagerExceptionHandleSemPost(void)
{
    return 0;
}
