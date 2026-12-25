/* Which fault codes reach the popup: the calls master-server 1.1.8.0's Control/FaultCodeFilterManager.c offers. Names a
 * log line gives are stock's, all others ours (stock is stripped). GPLv3. */
#ifndef FAULTCODEFILTERMANAGER_H
#define FAULTCODEFILTERMANAGER_H

#include <stdbool.h>

#include "MsgFrame.h"
#include "ShareState.h"
#include "ShareStatePicture.h"

/* What the user or the printer must do before the popup of a code may come again (FaultCodeFilterManager.c:1105). */
enum FaultRecovery {
    FAULT_RECOVERY_NONE,
    FAULT_RECOVERY_SELF,
    FAULT_RECOVERY_RETRY,
    FAULT_RECOVERY_CLOSE_POPUP,
    FAULT_RECOVERY_POWER_CYCLE
};

/* The operation after which a code that was shown and closed may be shown again (0x9a3d8). */
enum FaultTrigger {
    FAULT_TRIGGER_NONE,
    FAULT_TRIGGER_ANY,
    FAULT_TRIGGER_PRINT,
    FAULT_TRIGGER_NOZZLE_HEAT,
    FAULT_TRIGGER_NOZZLE_HEAT_OR_RESUME,
    FAULT_TRIGGER_BED_HEAT,
    FAULT_TRIGGER_CHAMBER_HEAT,
    FAULT_TRIGGER_AXIS_MOVE,
    FAULT_TRIGGER_NOT_CLEAR
};

int FaultCodeFilterManagerInit(void);                                    /* 0x9a694: 0 when it runs */
void FaultCodeFilterManagerDeinit(void);                                 /* 0x9a9ac */
void FaultCodeFilterManagerUpdateStatus(ShareStatePicture *picture);     /* 0x9afa0 */
void FaultCodeFilterManagerResetRules(void);                             /* 0x9b3a0 */
void FaultCodeFilterManagerExpire(void);                                 /* 0x9b488: forgets what was closed an hour ago */
void FaultCodeFilterManagerPowerCycled(void);                            /* 0x9b66c */
void FaultCodeFilterManagerSelfRecovered(unsigned int code);                      /* 0x9b734 */
void FaultCodeFilterManagerRetried(unsigned int code);                            /* 0x9b7c8 */
int FaultCodeFilterManagerGetRecovery(unsigned int code);                         /* 0x9b85c */
int FaultCodeFilterManagerResetRule(unsigned int code);                           /* 0x9b8d8 */
int FaultCodeFilterManagerSetRule(unsigned int code, int trigger, int recovery);  /* 0x9b9f0 */
unsigned long long FaultFilterNowMs(void); /* 0x9a154: the clock object's time */
bool FaultCodeCheckForErrorManager(int *code, char *msg, char *value, bool *isProcessed); /* 0x9c258: show the popup? */
int ProcessTriEndMessageForFilter(MsgFrame *msg);                        /* 0x9da3c: a command from screen, app or web */
bool FaultCodeFilterManagerGetLastFault(DeviceStateFault *fault);        /* 0x9e2e4 */
void FaultCodeFilterManagerSetAutoReset(bool on);                        /* 0x9e3ac */
bool FaultCodeFilterManagerGetAutoReset(void);                           /* 0x9e40c */

#endif
