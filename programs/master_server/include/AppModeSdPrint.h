/* SD print mode: master-server 1.1.8.0's Control/AppModeSdPrint.c, 1:1 reference, the calls other parts use.
 * Function names are ours (stock is stripped); entries are 1.1.7.0's. GPLv3. */
#ifndef APPMODESDPRINT_H
#define APPMODESDPRINT_H

#include <stdbool.h>

typedef struct CmdSyncRecv_t {
    long mtype;
    char buf[4096];
} CmdSyncRecv_t;

CmdSyncRecv_t CmdSyncRecv(void);
int CmdSyncWait(void);
int DelaySelfCalibrationGenericReplyTimeout(int timeout);
void CmdSyncFlush(void);
void SdPrintGcodeScript(char *script);
void SdPrintGcodeFastScript(char *script);
void SdPrintMethod(char *method);
void SdPrintResetKlipperStatus(void);
bool SdPrintNeedWaitBedSteady(void);
void *PrintReadyThread(void *arg);
void AppModeSdPrintEnter(void);
void AppModeSdPrintRun(void);
void *StopReadyThread(void *arg);
void AppModeSdPrintStop(void);
void AppModeSdPrintExit(void);

#endif
