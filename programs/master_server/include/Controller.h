/* The command hub: master-server 1.1.8.0's Control/Controller.c, the calls other parts use, by stock entry (1.1.7.0's
 * in brackets). Names are ours: stock is stripped. GPLv3. */
#ifndef CONTROLLER_H
#define CONTROLLER_H

#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>

#include "Main.h"

#ifdef __cplusplus
extern "C" {
#endif

/* How far a print's start got. */
typedef enum ControllerPhase {
    CONTROLLER_PHASE_NONE = 0,
    CONTROLLER_PHASE_PREPARING = 1,
    CONTROLLER_PHASE_PRINTING = 2, /* handed to klippy */
    CONTROLLER_PHASE_WAITING = 3,  /* for the user */
    CONTROLLER_PHASE_GO_ON = 4     /* the user said so */
} ControllerPhase;

void ControllerSetPhase(int phase);                           /* 0xe5e24 (0xe31c4) */
int ControllerGetPhase(void);                                 /* 0xe5f84 (0xe32b8) */
void ControllerSaveWorkInfo(void);                            /* 0xe7c2c */
int ControllerLoadingInProgress(void);                        /* 0xe8540 (0xe5864): loading or unloading is at 1-99 */
ManagerHandle *ControllerInit(void *arg);                     /* 0xee564 (0xeb884) */
int ControllerSend(void *msg, size_t len);                    /* 0xee608 (0xeb928): msgsnd to the Controller queue */
int ControllerExceptionHandleSemPost(void);                   /* 0xee6bc, Controller.c:2086 */
int ControllerWriteObjectShm(const char *text, size_t len);   /* 0xee714: the print objects' shared memory */
int ControllerReadObjectShm(char *buf, int size);             /* 0xee758 */
int ControllerWriteMaterialShm(const char *text, size_t len); /* 0xee790 (0xebab0): the material box's */
int ControllerReadMaterialShm(char *buf, int size);           /* 0xee7d4 */
int ControllerWriteMaintainShm(const char *text, size_t len); /* 0xee80c: the maintenance counters' */
int ControllerReadMaintainShm(char *buf, int size);           /* 0xee850 */
int ControllerReportPowerLossFile(const char *path);          /* 0xee888: fault 115, "exist power loss file" */
int ControllerSyncPost(char *json, int mtype);                /* 0xee958 (0xebc78): to the waiter of mtype */
ssize_t ControllerSyncRecv(void *buf, long mtype, int flags); /* 0xeea30 (0xebd50) */

/* Stock carries these with no caller. */
int ControllerCmdSyncWait(void);              /* 0xe60b4 */
void ControllerGcodeScript(char *script);     /* 0xe6194 */
void ControllerMethod(char *method);          /* 0xe61f0 */
void ControllerResetChangedPassword(void);    /* 0xee200 */

#ifdef __cplusplus
}
#endif

#endif
