/* Usage records of a print's steps: master-server 1.1.8.0's Control/DataTrackingPrintLifecycle.c, the calls other
 * parts use, by stock entry. Names are ours (stock is stripped), after its log texts. GPLv3. */
#ifndef DATATRACKINGPRINTLIFECYCLE_H
#define DATATRACKINGPRINTLIFECYCLE_H

#include <stdbool.h>
#include <stdint.h>

#include "DataTrackingKeys.h"

void DataTrackingPrintLifecycleTaskStarted(void);        /* 0xf099c: key512 */
void DataTrackingPrintLifecyclePreparationStarted(void); /* 0xf0c64: key513 */
void DataTrackingPrintLifecycleStage(int stage);         /* 0xf0dc8: times the preparation's steps */
void DataTrackingPrintLifecyclePreparationCompleted(TrackingResult result, char *cause); /* 0xf0e80: key514 */
void DataTrackingPrintLifecyclePrintStarted(void);              /* 0xf133c: key515, once the first layer is there */
void DataTrackingPrintLifecycleLayer(int lastLayer, int layer); /* 0xf168c: key516 when the second layer begins */
void DataTrackingPrintLifecycleSlot(int box, const char *before, const char *after); /* 0xf1814: key518, uncalled */
void DataTrackingPrintLifecycleBoxFault(int key, char *values, char *msg);           /* 0xf1bc0: key518 "failed" */
void DataTrackingPrintLifecycleToolheadFault(int key, char *values, char *msg);      /* 0xf1c6c: the same, uncalled */
int64_t DataTrackingPrintLifecycleStartMs(void);                                     /* 0xf1d18: of the first layer */
bool DataTrackingPrintLifecycleActive(void);                                         /* 0xf1d40 */
void DataTrackingPrintLifecycleCompleted(void);                                      /* 0xf1d94: key520 */

#endif
