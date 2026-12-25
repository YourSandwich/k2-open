/* The System V message frame every master-server manager queue carries, and the origin ids senders put in it. Names are ours: stock is stripped.
 * Only the tag MsgHeadBuf_t is Creality's: app-server's type names hold it. GPLv3. */
#ifndef MSGFRAME_H
#define MSGFRAME_H

#include <stddef.h>

#define MSG_FRAME_DATA 0x2000

#ifndef MSG_FRAME_NUMBER /* the type of origin and cmd: unsigned in stock's small servers */
#define MSG_FRAME_NUMBER int
#endif

/* Receivers call msgrcv(q, frame, 0x2010, 0, 0); senders pass len + 0x10 as msgsnd's size, so every frame carries
 * 4 bytes past its payload, as stock's do. */
typedef struct MsgHeadBuf_t {
    long mtype;                         /* +0x00: always 1 on the managers' queues */
    MSG_FRAME_NUMBER origin;            /* +0x04: MsgOrigin */
    MSG_FRAME_NUMBER cmd;               /* +0x08 */
    unsigned int len;                   /* +0x0c: payload bytes, unsigned (0xa92c0 stores it unconverted) */
    unsigned char data[MSG_FRAME_DATA]; /* +0x10: packed protobuf-c message, ASCII text or nothing */
} MsgFrame;

#ifndef __cplusplus
_Static_assert(offsetof(MsgFrame, origin) == 0x04, "stock offset");
_Static_assert(offsetof(MsgFrame, cmd) == 0x08, "stock offset");
_Static_assert(offsetof(MsgFrame, len) == 0x0c, "stock offset");
_Static_assert(offsetof(MsgFrame, data) == 0x10, "stock offset");
_Static_assert(sizeof(MsgFrame) == 0x2010, "stock size");
#endif

typedef enum MsgOrigin {
    MSG_ORIGIN_WIFI = 11,
    MSG_ORIGIN_AUDIO = 12,
    MSG_ORIGIN_BURN = 14,
    MSG_ORIGIN_APP = 15,
    MSG_ORIGIN_UPGRADE = 16,
    MSG_ORIGIN_WEB = 17,
    MSG_ORIGIN_DISPLAY = 18,
    MSG_ORIGIN_APPOINTMENT = 19,
    MSG_ORIGIN_CONTROLLER = 20, /* and every module that posts as Controller */
    MSG_ORIGIN_SYSTRANSFER = 21,
    MSG_ORIGIN_STATE = 22,      /* the state publishers: ShareState 0x3e7f0, SaveFile.c */
    MSG_ORIGIN_WIFI_SERVER = 51,
    MSG_ORIGIN_DISPLAY_SERVER = 56,
    MSG_ORIGIN_APP_SERVER = 57,
    MSG_ORIGIN_WEB_SERVER = 58
} MsgOrigin;

#endif
