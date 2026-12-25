/* What goes to the printer: master-server 1.1.8.0's Control/PrintControl.c, by stock entry. Names are ours (stock is
 * stripped) except KlipperCMD and KlipperRecv, which stock sets, and PrintKlipperInit, its log. GPLv3. */
#ifndef PRINTCONTROL_H
#define PRINTCONTROL_H

#include <assert.h>
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>

#include <protobuf-c/protobuf-c.h>

#include "ring.h"

struct json_object;

typedef struct KlipperRequest {
    unsigned char waiting;
    unsigned char resends;
    int timeout;
    int timeoutReload;
    int origin;
    unsigned int replyCode;
    unsigned int id;
    char *text;
    size_t textLen;
    struct ring_link list;
} KlipperRequest;

static_assert(offsetof(KlipperRequest, timeout) == 0x04, "stock offset");
static_assert(offsetof(KlipperRequest, replyCode) == 0x10, "stock offset");
static_assert(offsetof(KlipperRequest, text) == 0x18, "stock offset");
static_assert(offsetof(KlipperRequest, list) == 0x20, "stock offset");
static_assert(sizeof(KlipperRequest) == 0x28, "stock size");

/* A gcode command to the older serial printer; its answers go to GcodeCmdResAnl.c by value. */
typedef struct SerialRequest {
    bool waiting;
    unsigned char resends;
    int timeout;
    int timeLeft; /* in 100 ms; starts at timeout */
    int origin;
    unsigned int cmd;
    int tag;
    char gcode[100];
    struct ring_link list;
} SerialRequest;

static_assert(offsetof(SerialRequest, origin) == 0x0c, "stock offset");
static_assert(offsetof(SerialRequest, gcode) == 0x18, "stock offset");
static_assert(sizeof(SerialRequest) == 0x84, "stock size");

void PrintControlResetRecvWatchdog(void);   /* 0xa37ac */
bool PrintControlRecvWatchdogExpired(void); /* 0xa37d4 */
int PrintControlCountRequests(void);        /* 0xa39dc */
int PrintControlQueueRequest(char *method, struct json_object *params, unsigned int replyCode, int origin); /* 0xa9e0c */
int PrintControlDeleteRequest(KlipperRequest request);                                                      /* 0xaa0f4 */
int PrintControlFlushRequests(void);                                                                        /* 0xaa25c */
void *KlipperCMD();                                                                                         /* 0xaa37c */
int PrintControlRecvData(char *data, int len);                                                              /* 0xaa590 */
void *KlipperRecv();                                                                                        /* 0xaab34 */
int PrintKlipperInit(void);                                                                                 /* 0xaabdc */

/* The serial printer's side. */
void PrintControlClearSerialPending(void);                                              /* 0xa38bc */
int PrintControlSendGcode(char *cmd, int len);                                          /* 0xa38e0 */
int PrintControlQueueGcode(unsigned int cmd, int arg, ProtobufCBinaryData *text, int tag);       /* 0xa3a60 */
int PrintControlQueueGcodeFirst(unsigned int cmd, int arg, ProtobufCBinaryData *text, int tag);  /* 0xa3bf8 */
int PrintControlQueueGcodeSecond(unsigned int cmd, int arg, ProtobufCBinaryData *text, int tag); /* 0xa3d90 */
int PrintControlDropQueuedTypes(void);                                                  /* 0xa40c8 */
int PrintControlClearSendList(void);                                                    /* 0xa41fc */
int PrintSerialInit(void);                                                              /* 0xa4600: nothing calls it */
int PrintControlGetThumbnail(char *path, int origin, int result);                       /* 0xa5380 */
void PrintControlWriteMsg(int fd, struct json_object *msg);                             /* 0xa85ec */
int PrintControlSetFileSum(char *path, int sum);                                        /* 0xa8b58 */
int PrintControlGetFileSum(char *path);                                                 /* 0xa8e18 */
int PrintControlFlush(void);                                                            /* 0xa9530 */

#endif
