/* master-server 1.1.8.0's Control/AppFuncModule.c: the calls other parts make, by stock entry. Names are ours: stock is
 * stripped. GPLv3. */
#ifndef APPFUNCMODULE_H
#define APPFUNCMODULE_H

#include <stdbool.h>

#include "SystemServer.pb-c.h"

struct json_object;

typedef void (*GcodeMacroCallback)(int progress);

bool AppFuncModuleGetCancel(void);                                                          /* 0xb5f6c */
void AppFuncModuleSetCancel(bool cancel);                                                   /* 0xb5f90 */
void AppFuncModuleSetMacroRunning(bool running);                                            /* 0xb5fc4 */
void AppFuncModuleGetLaserOffset(float *x, float *y, float *z);                             /* 0xbb7a0 */
char AppFuncModuleReplyHasError(char *reply);                                               /* 0xbdeac */
int AppFuncModuleIsNozzleCameraExist(void);                                                 /* 0xca2b4 */
double AppFuncModuleGetFilePressureAdvance(AiControlPrefer *prefer);                        /* 0xd3b18 */
int AppFuncModuleStartFlowDetect(AiControlPrefer *prefer, char showStages, double *result); /* 0xd3cb4 */
int AppFuncModuleStartFlowEmDetect(char showStages, double *result);                        /* 0xd3df8 */
int AppFuncModuleLaserCalibration(void);                                                    /* 0xd3ea0 */
int AppFuncModuleLaserScanBed(void);                                                        /* 0xd3f48 */
int AppFuncModuleLaserTest(int cmd);                                                        /* 0xdb210 */
int AppFuncModuleAiDetectTest(int cmd);                                                     /* 0xdb4a8 */
void AppFuncModuleSendLaserVersion(void);                                                   /* 0xdb658 */
int AppFuncModuleFirstLayerDetect(char showStages);                                         /* 0xdb8b0 */
int AppFuncModuleAddGcodeMacro(struct json_object *gcodes, GcodeMacroCallback callback);    /* 0xdb968 */
void AppFuncModuleInit(void);                                                               /* 0xdbfd8 */
long long AppFuncModuleNowMs(void);                                                         /* 0xb5ff8 */
void AppFuncModuleReset(void);                                                              /* 0xdc004 */

#endif
