/* The steps every master-server manager takes to hand a frame to another one. They are macros because stock compiles
 * them into each place that sends, and logs a whole reply switch under one line number. GPLv3. */
#ifndef MSGSEND_H
#define MSGSEND_H

#include <string.h>

#include "Main.h"
#include "MsgFrame.h"

#define MSG_FRAME_FILL(frame, sender, command, bytes, count)                                                          \
    memset(&frame, 0, sizeof(frame));                                                                                 \
    frame.mtype = 1;                                                                                                  \
    frame.origin = sender;                                                                                            \
    frame.cmd = command;                                                                                              \
    frame.len = count;                                                                                                \
    memcpy(frame.data, bytes, count < MSG_FRAME_DATA ? count : MSG_FRAME_DATA)

#define MSG_FRAME_FILL_EMPTY(frame, sender, command)                                                                  \
    memset(&frame, 0, sizeof(frame));                                                                                 \
    frame.mtype = 1;                                                                                                  \
    frame.origin = sender;                                                                                            \
    frame.cmd = command;                                                                                              \
    frame.len = 0

/* The three frames a manager builds: a message packed, msg's own payload passed on, no payload. Each declares frame and
 * size where it stands. */
#define MSG_FRAME_PACK(sender, command, type, message)                                                                \
    unsigned char packed[MSG_FRAME_DATA] = {0};                                                                       \
    size_t len = type##__pack(message, packed);                                                                       \
    MSG_FRAME_PACKED(sender, command)

/* The second half of it, for a message that is sent more than once. */
#define MSG_FRAME_PACKED(sender, command)                                                                             \
    MsgFrame frame;                                                                                                   \
    MSG_FRAME_FILL(frame, sender, command, packed, len);                                                              \
    size_t size = len + offsetof(MsgFrame, data)

#define MSG_FRAME_COPY(sender, command, msg)                                                                          \
    MsgFrame frame;                                                                                                   \
    MSG_FRAME_FILL(frame, sender, command, msg->data, msg->len);                                                      \
    size_t size = msg->len + offsetof(MsgFrame, data)

#define MSG_FRAME_EMPTY(sender, command)                                                                              \
    MsgFrame frame;                                                                                                   \
    MSG_FRAME_FILL_EMPTY(frame, sender, command);                                                                     \
    size_t size = offsetof(MsgFrame, data)

/* Gives the frame to the manager that origin to names; location is the log's "file:line". A slot is NULL until its
 * manager runs, and the frame is then dropped. */
#define MSG_REPLY(to, frame, size, location)                                                                          \
    switch (to) {                                                                                                     \
    case MSG_ORIGIN_WIFI:                                                                                             \
        if (mainWifiHandle != NULL) {                                                                                 \
            mainWifiHandle->send(&frame, size);                                                                       \
        }                                                                                                             \
        break;                                                                                                        \
    case MSG_ORIGIN_DISPLAY:                                                                                          \
        if (mainDisplayHandle != NULL) {                                                                              \
            mainDisplayHandle->send(&frame, size);                                                                    \
        }                                                                                                             \
        break;                                                                                                        \
    case MSG_ORIGIN_AUDIO:                                                                                            \
        if (mainAudioHandle != NULL) {                                                                                \
            mainAudioHandle->send(&frame, size);                                                                      \
        }                                                                                                             \
        break;                                                                                                        \
    case MSG_ORIGIN_APP:                                                                                              \
        if (mainAppHandle != NULL) {                                                                                  \
            mainAppHandle->send(&frame, size);                                                                        \
        }                                                                                                             \
        break;                                                                                                        \
    case MSG_ORIGIN_WEB:                                                                                              \
        if (mainWebHandle != NULL) {                                                                                  \
            mainWebHandle->send(&frame, size);                                                                        \
        }                                                                                                             \
        break;                                                                                                        \
    case MSG_ORIGIN_UPGRADE:                                                                                          \
        if (mainUpgradeHandle != NULL) {                                                                              \
            mainUpgradeHandle->send(&frame, size);                                                                    \
        }                                                                                                             \
        break;                                                                                                        \
    case MSG_ORIGIN_BURN:                                                                                             \
        if (mainBurnHandle != NULL) {                                                                                 \
            mainBurnHandle->send(&frame, size);                                                                       \
        }                                                                                                             \
        break;                                                                                                        \
    case MSG_ORIGIN_CONTROLLER:                                                                                       \
        if (mainControllerHandle != NULL) {                                                                           \
            mainControllerHandle->send(&frame, size);                                                                 \
        }                                                                                                             \
        break;                                                                                                        \
    case MSG_ORIGIN_APPOINTMENT:                                                                                      \
        if (mainAppointmentHandle != NULL) {                                                                          \
            mainAppointmentHandle->send(&frame, size);                                                                \
        }                                                                                                             \
        break;                                                                                                        \
    case MSG_ORIGIN_SYSTRANSFER:                                                                                      \
        if (mainSysTransferHandle != NULL) {                                                                          \
            mainSysTransferHandle->send(&frame, size);                                                                \
        }                                                                                                             \
        break;                                                                                                        \
    default:                                                                                                          \
        logcImpl(2, location, "Unable to find the source of the message! origin = [%d]", to);                         \
        break;                                                                                                        \
    }

/* To a manager known beforehand. Stock runs the same switch over the constant, which leaves its mark in the code. */
#define MSG_SEND(to, frame, size) MSG_REPLY(to, frame, size, NULL)

#endif
