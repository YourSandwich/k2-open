/* Print pause, end and error reports (key523, key527, key528): master-server 1.1.8.0's
 * Control/DataTrackingPrintControl.c, 1:1 reference. Names are ours (stock is stripped). GPLv3. */
#ifndef DATATRACKINGPRINTCONTROL_H
#define DATATRACKINGPRINTCONTROL_H

#include <stdbool.h>

void DataTrackingPrintControlStart(void);
void DataTrackingPrintControlSetUserStop(void);
bool DataTrackingPrintControlGetUserStop(void);
bool DataTrackingPrintControlEndReported(void);
void DataTrackingPrintControlMarkEnd(void);
void DataTrackingPrintControlResumed(void);
void DataTrackingPrintControlPause(const char *reason);
void DataTrackingPrintControlCancel(void);
void DataTrackingPrintControlError(const char *reason);
void DataTrackingPrintControlKlipperLost(void);

#endif
