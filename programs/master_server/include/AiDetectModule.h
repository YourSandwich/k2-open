/* Flow and pressure advance by the camera: master-server 1.1.8.0's Control/AiDetectModule.c, the calls other parts use,
 * by stock entry. Names are ours (stock is stripped) except the two its log gives. GPLv3. */
#ifndef AIDETECTMODULE_H
#define AIDETECTMODULE_H

#include "ShareState.h"
#include "SystemServer.pb-c.h"
#include "std_thread_pool_task.h"

struct json_object;

/* One picture for the thread pool: what yolo_attention gets. */
typedef struct FlowImageJob {
    char imagePath[256];
    char type[50];
    char userDataDir[256];
    char result;
    char debug;
} FlowImageJob;

/* One thing the camera program saw. */
typedef struct AiDetection {
    int num;
    int label;
    float prob;
    float rectX;
    float rectY;
    float rectWidth;
    float rectHeight;
} AiDetection;

/* Write the calibration's gcode for the printed file: 0 when it is done. */
int FlowPa_ExtractAndSetGcodeParams(AiControlPrefer *prefer, char *gcodePath, float originX, float originY,
                                    double *bedTemp, int *index, char *materialName, char *colorValue,
                                    double *value); /* 0x49b1c */
int FlowEm_ExtractAndSetGcodeParams(char *gcodePath, float originX, float originY, double *flowRatio, int *layers,
                                    int *index, char *materialName, char *colorValue, double *value); /* 0x4b05c */
void AiDetectParseLoadAi(struct json_object *root, LoadAi *loadAi); /* 0x4c4d4 */
void AiDetectLogLoadAi(LoadAi *loadAi);                             /* 0x4c9a0 */
void AiDetectWaste(LoadAi *loadAi); /* 0x4cfd0: a second hit in a row raises fault 119 and pauses the print */
int AiDetectKlipperRuns(void);      /* 0x4c3f0: 1 when klippy.py is in the process list, 0 when not, -1 on an error */
double AiDetectFlowImage(char *imagePath, char *type, char *userDataDir, char result,
                         char debug);                     /* 0x4d7ac, AiDetectModule.c:1625: the pressure advance */
void AiDetectFlowImageJob(ThreadWork *work);              /* 0x4da48: AiDetectFlowImage for a FlowImageJob */

#endif
