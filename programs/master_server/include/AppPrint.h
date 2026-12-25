/* What other files ask master-server 1.1.8.0's Control/AppPrint.c, by stock entry. Names are ours (stock is stripped)
 * where no log line gives them. GPLv3. */
#ifndef APPPRINT_H
#define APPPRINT_H

#include <stdbool.h>
#include <stdint.h>

#include "ShareState.h"

typedef struct AppPrintFault {
    DeviceStateFault fault;
    struct {
        int resumed; /* set when the user resumes after fault 109 */
    } user;
} AppPrintFault;

/* Device states, for AppPrintSetDevState. */
enum {
    DEV_STATE_IDLE = 0,
    DEV_STATE_PRINTING = 1,
    DEV_STATE_PAUSED = 2,
    DEV_STATE_FINISHED = 3,
    DEV_STATE_FAILED = 4,
    DEV_STATE_STOPPED = 5,
    DEV_STATE_DOWNLOADING = 6,
    DEV_STATE_STARTING = 10,
    DEV_STATE_PAUSING = 11,
    DEV_STATE_RESUMING = 12,
    DEV_STATE_STOPPING = 13
};

void AppPrintSetDevMode(unsigned int mode);     /* 0xf2330, log AppPrint.c:158 */
int AppPrintGetDevMode(void);                   /* 0xf237c */
void AppPrintSetDevState(unsigned int state);   /* 0xf23bc, log AppPrint.c:182 */
int AppPrintGetDevState(void);                  /* 0xf2400 */
void AppPrintSetLastFault(AppPrintFault fault); /* 0xf2440 */
AppPrintFault AppPrintGetLastFault(void);       /* 0xf2484 */
void AppPrintEnterIdle(void);                   /* 0xf2504: the resume after fault 109 is over */
void AppPrintClearFaultCodes(void);             /* 0xf2578: the list of a print's faults */
int AppPrintHasMotorError(void);                /* 0xf25b4: a code from 2781 to 2830 in that list */
void AppPrintRequestMorphRefresh(void);         /* 0xf2668 */
int AppPrintOnCmd5006(void);                    /* 0xf2690: sets a number nothing reads */
int AppPrintSetHandshakePending(char pending);  /* 0xf26bc: ask klippy "shakehands" once a second */
void AppPrintMorphTick(void);                   /* 0xf5068: how long the bed has been hot; nothing calls it */
void AppPrintModeTick(void);                    /* 0xf56cc: every mode calls it, every 10 ms */
void AppPrintUpdateFaultCodes(void);            /* 0xf6fe0: tells the clients what changed in the device's state */

/* Requests to klippy. */
int AppPrintQueryObjects(char *object); /* 0xf8200 */
int AppPrintQueryConfigfile(void);      /* 0xf826c */
int AppPrintSetTimelapse(void);         /* 0xf8898: nothing calls it */
int AppPrintSendRackMaterial(void);     /* 0xf8d54 */
void AppPrintStartupBatch(void);        /* 0xf9498: what klippy is told after each connection */

void AppPrintReportPowerLoss(void); /* 0xf909c */
void AppPrintNewLogFile(void);        /* 0xf94ec */
int AppPrintRetryHome(void *arg);     /* 0xf9ca8 */
/* 0xfa148: code 0 takes the fault away; errOverride replaces an unknown error number. */
void AppPrintSetFault(int code, char *msg, char *value, int errOverride);

/* The files of a print. */
void AppPrintRemoveDelayVideo(void);                  /* 0xfa3e0 */
void AppPrintRemoveAiImages(void);                    /* 0xfa45c */
void AppPrintRemoveWorkInfo(void);                    /* 0xfa564 */
void AppPrintUpdateTotalTime(void);                   /* 0xfa584 */
void AppPrintUpdateTotalMaterial(void);               /* 0xfa650 */
char *AppPrintGetDelayImageCover(void);               /* 0xfa72c */
int AppPrintCreateDelayImage(void);                   /* 0xfb518: the timelapse's video, in a thread */
int AppPrintWaitBedSteady(void);                      /* 0xfb6ec: how long a print waits for the bed, 0 for not at all */
int AppPrintUploadHistory(char update);               /* 0xfb894: 0 adds a record, else the newest one is brought up to date */
int AppPrintCopyCameraImages(int mode);               /* 0xfbf70 */

/* What the camera sees: 0 for nothing, -1 a foreign body, -2 no plate, -3 both. */
void AppPrintOnResume(void);                                /* 0xfeed4: one more look for spaghetti */
void AppPrintStartWarp(int camera);                         /* 0xff06c */
void AppPrintStartBlob(int camera);                         /* 0xff100 */
void AppPrintStartModelDetach(int camera);                  /* 0xff194 */
int AppPrintAiDetectForeignBody(int camera, float *prob);   /* 0xff228 */
int AppPrintAiDetectPlateMissing(int camera);               /* 0xff720 */
int AppPrintAiDetectDirt(int camera);                       /* 0xff988: 1 when it is dirty */
int AppPrintAiDetectChuteBlock(int camera);                 /* 0xffbf8: 1 when it is full */
int AppPrintCaptureScreen(void);                            /* 0xfff54 */
int AppPrintGetPhotoInterval(unsigned int layers, int *interval); /* 0xfffec: layers from one picture to the next */
void AppPrintCleanLayerImages(void);                        /* 0x100120 */
int AppPrintCaptureLayer(int layer);                        /* 0x100440 */

#endif
