/* The part of Main.c other parts call: the manager handle table at 0x45b520..0x45b544 that Main fills at start
 * (0x116898). Names are ours: stock is stripped. */
#ifndef MAIN_H
#define MAIN_H

#include <pthread.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* What each manager's init returns (0x10ec0c for Display); a slot stays NULL until its manager started. */
typedef struct ManagerHandle {
    pthread_t thread;
    int (*send)(void *msg, size_t len); /* posts a frame into the manager's inbox (MsgFrame.h) */
} ManagerHandle;

#ifndef __cplusplus
_Static_assert(offsetof(ManagerHandle, send) == 0x04, "stock offset");
#endif

/* Ten separate globals 4 bytes apart, not an array: stock loads each by its own address (0xa9308: movw/movt 0x45b524,
 * ldr [r3]), where an array element compiles to the base address plus an offset. */
extern ManagerHandle *mainUpgradeHandle;     /* 0x45b520 */
extern ManagerHandle *mainControllerHandle;  /* 0x45b524 */
extern ManagerHandle *mainAppHandle;         /* 0x45b528 */
extern ManagerHandle *mainWebHandle;         /* 0x45b52c */
extern ManagerHandle *mainSysTransferHandle; /* 0x45b530 */
extern ManagerHandle *mainWifiHandle;        /* 0x45b534 */
extern ManagerHandle *mainBurnHandle;        /* 0x45b538 */
extern ManagerHandle *mainDisplayHandle;     /* 0x45b53c */
extern ManagerHandle *mainAppointmentHandle; /* 0x45b540 */
extern ManagerHandle *mainAudioHandle;       /* 0x45b544 */

#ifdef __cplusplus
}
#endif

#endif
