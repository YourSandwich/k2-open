/* What other parts call in master-server 1.1.8.0's Control/GcodeCmdResAnl.c: the reply switch, the console line and status parsers, the fault classifier,
 * the answers to screen, app and web page, and the older serial printer's lines. Names are ours: stock is stripped. */
#ifndef GCODECMDRESANL_H
#define GCODECMDRESANL_H

#include <stdbool.h>

#include "PrintControl.h"
#include "ShareState.h"

struct json_object;

/* The bytes of a print's preview a client asks for: the layer it is at, first and last. */
typedef struct GcodeImageRange {
    unsigned int current;
    unsigned int start;
    unsigned int end;
} GcodeImageRange;

void GcodeCmdResAnlSetQueryConfigfile(bool query);          /* 0x5f480: the handshake asks for the configfile */
bool GcodeCmdResAnlGetQueryConfigfile(void);                /* 0x5f4b4 */
void GcodeCmdResAnlSetPowerLossCheck(bool check);           /* 0x5f4d8: the first full status looks for a stopped print */
bool GcodeCmdResAnlGetPowerLossCheck(void);                 /* 0x5f50c */
int GcodeCmdResAnlGetFanPercent(double value, unsigned int fan); /* 0x5f934 */
int GcodeCmdResAnlResetLevelPoints(void);                   /* 0x5fa78: the count in "auto level; num = %d" (:3481) */
int GcodeCmdResAnlSetPidTime(int seconds);                  /* 0x5faa4: how long a PID calibration takes */
void GcodeCmdResAnlSetImageRange(GcodeImageRange range);    /* 0x5fb1c */
GcodeImageRange GcodeCmdResAnlGetImageRange(void);          /* 0x5fb58 */
int GcodeCmdResAnlListGcodeFiles(char *path, int sort, char *outFile); /* 0x6a9c0, :1846 */

/* klippy */
int GcodeCmdResAnlClassifyFault(char *msg, bool resend, unsigned char resendsLeft); /* 0x70110 */
int GcodeCmdResAnlProcessGcodeResponse(struct json_object *params);                 /* 0x71770 */
int GcodeCmdResAnlProcessStatusUpdate(struct json_object *params);                  /* 0x7736c */
int GcodeCmdResAnlReplySwitch(KlipperRequest *request, struct json_object *reply);  /* 0x8e74c */
int GcodeCmdResAnlProcessNotification(struct json_object *msg);                     /* 0x8f224 */
void GcodeCmdResAnlEndDevState(void);                                               /* 0x7170c */
void GcodeCmdResAnlSendPrintFilePath(PrintInfo *info);                              /* 0x725fc */
int GcodeCmdResAnlPrintState(PrintInfo *info, struct json_object *status);          /* 0x7287c */
int GcodeCmdResAnlKlipperState(PrintInfo *info, struct json_object *status);        /* 0x72f3c */
int GcodeCmdResAnlUpdatePrintEstimate(PrintInfo info);                              /* 0x73318 */
unsigned int GcodeCmdResAnlGetPrintLayers(PrintInfo info);                          /* 0x8f350, :8212 */
unsigned int GcodeCmdResAnlGetCurrentLayer(PrintInfo info);                         /* 0x8f490: nothing calls it */
double GcodeCmdResAnlGetPrintProgress(PrintInfo info);                              /* 0x8f640 */
unsigned int GcodeCmdResAnlGetRemainTime(PrintInfo info);                           /* 0x8f808 */
double GcodeCmdResAnlGetPrintSpeed(PrintInfo info);                                 /* 0x8fa00 */
double GcodeCmdResAnlGetFlowRate(PrintInfo info);                                   /* 0x8fa68 */
int GcodeCmdResAnlReadHistoryRecord(PrintInfo *info);                               /* 0x8fc40, :8410 */

/* Tell the screen, the app and the web page how a calibration goes on: 2 while it runs. */
int GcodeCmdResAnlAnswerResonance(int result);   /* 0x70840: command 6093 */
int GcodeCmdResAnlAnswerBeltTension(int result); /* 0x70a60: 6123 */
int GcodeCmdResAnlAnswerCutter(int result);      /* 0x70c80: 6125 */
int GcodeCmdResAnlAnswerZCalibrate(int result);  /* 0x70ea0: 6154 */
int GcodeCmdResAnlAnswerBoxRetry(int result);    /* 0x710c0: 6127 */
int GcodeCmdResAnlAnswerAutoLevel(int result);   /* 0x712e0: 6027 */

/* The CFS as this file reads it, beside multiColor.cpp: MultiColorControl.c calls the last two, nothing the first two. */
int GcodeCmdResAnlUpdateSlotMap(void);                                           /* 0x75e18 */
void GcodeCmdResAnlKeepBoxObject(PrintInfo *info, struct json_object *object);   /* 0x76804 */
void GcodeCmdResAnlParseMaterial(void);                                          /* 0x76dd8 */
void GcodeCmdResAnlParseRackMaterial(struct json_object *rack);                  /* 0x772ec */

/* The older serial printer: each takes a line that came and returns 0 when it was its own, -1 when not. */
int GcodeCmdResAnlSerialReplySwitch(SerialRequest request, char *data, int len, int result); /* 0x6db4c */
int GcodeCmdResAnlSerialTemps(char *data, int len, int result);                              /* 0x69b18 */
int GcodeCmdResAnlSerialPrintLine(unsigned int cmd, char *data, int len);                    /* 0x6ebfc */
int GcodeCmdResAnlSerialLineRequest(char *data, int len, int *lineNumber);                   /* 0x6ec70 */
int GcodeCmdResAnlSerialLineRepeat(char *data, int len, unsigned int lineNumber);            /* 0x6ed44 */
int GcodeCmdResAnlSerialPrintDone(char *data, int len);                                      /* 0x6ede0 */
int GcodeCmdResAnlSerialAutoReport(char *data, int len);                                     /* 0x6efdc */
int GcodeCmdResAnlSerialAutoLevelProgress(unsigned int cmd, char *data, int len);            /* 0x6f558 */
int GcodeCmdResAnlSerialAutoPidProgress(unsigned int cmd, char *data, int len);              /* 0x6f778 */
int GcodeCmdResAnlSerialWaitResume(char *data, int len);                                     /* 0x6fd54 */
int GcodeCmdResAnlSerialWaitFilament(char *data, int len);                                   /* 0x6fee8 */
int GcodeCmdResAnlSerialWaitHeat(char *data, int len);                                       /* 0x6ff54 */
int GcodeCmdResAnlSerialBoardStart(char *data, int len);                                     /* 0x70038 */
int GcodeCmdResAnlSerialBoardHalt(char *data, int len);                                      /* 0x700a4 */

#endif
