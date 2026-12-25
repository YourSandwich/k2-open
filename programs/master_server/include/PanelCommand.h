/* What DisplayManager.c, AppManager.c and WebManager.c do alike with a control message: each field that is set becomes one
 * command to Controller.c. Macros, because stock has the same words in each place. origin is the queue's own. GPLv3. */
#ifndef PANELCOMMAND_H
#define PANELCOMMAND_H

#include "MasterServer.pb-c.h"
#include "MsgSend.h"
#include "SystemServer.pb-c.h"

/* smartLed.c's; without the parameter, for stock's callers hand their int over unconverted: they saw no declaration. */
void SmartLedUserSetLightState(); /* 0xe14c0 */

/* A field that is a message of its own goes on as it is. */
#define PANEL_MESSAGE(origin, command, type, message)                                                                 \
    MSG_FRAME_PACK(origin, command, type, message);                                                                   \
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size)

/* A text. */
#define PANEL_TEXT(origin, command, text)                                                                             \
    GcodeCmd cmd = GCODE_CMD__INIT;                                                                                   \
    cmd.has_cmdstr = 1;                                                                                               \
    cmd.cmdstr.data = text.data;                                                                                      \
    cmd.cmdstr.len = text.len;                                                                                        \
    PANEL_MESSAGE(origin, command, gcode_cmd, &cmd)

/* A number. */
#define PANEL_NUMBER(origin, command, number)                                                                         \
    MutableTypeData value = MUTABLE_TYPE_DATA__INIT;                                                                  \
    value.has_int_v = 1;                                                                                              \
    value.int_v = number;                                                                                             \
    PANEL_MESSAGE(origin, command, mutable_type_data, &value)

/* No more than that it is set. */
#define PANEL_SIGNAL(origin, command)                                                                                 \
    MSG_FRAME_EMPTY(origin, command);                                                                                 \
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size)

/* A command without a parameter, of two the one that value asks for. */
#define PANEL_CHOICE(origin, value, commandIfSet, commandIfNot)                                                       \
    GcodeCmd cmd = GCODE_CMD__INIT;                                                                                   \
    unsigned char packed[MSG_FRAME_DATA] = {0};                                                                       \
    size_t len = gcode_cmd__pack(&cmd, packed);                                                                       \
    if (value != 0) {                                                                                                 \
        PANEL_PACKED(origin, commandIfSet);                                                                           \
    } else {                                                                                                          \
        PANEL_PACKED(origin, commandIfNot);                                                                           \
    }

#define PANEL_PACKED(origin, command)                                                                                 \
    MSG_FRAME_PACKED(origin, command);                                                                                \
    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size)

#endif
