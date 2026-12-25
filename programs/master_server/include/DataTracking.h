/* Print data tracking records (key608, key610, key701, key703, key705-key707, key709, key710, key713, key714):
 * master-server 1.1.8.0's Control/DataTracking.c, 1:1 reference. Names are ours (stock is stripped) or the unit's own
 * log names. GPLv3. */
#ifndef DATATRACKING_H
#define DATATRACKING_H

#include "ShareState.h"

struct json_object;

void DataTrackingKey608(void);
void DataTrackingKey701Proc(struct json_object *job);
void DataTrackingPrintEnd(void);
void DataTrackingSetErrorCode(DeviceStateFault fault);
void DataTrackingHeartbeatTick(void); /* 1.1.8.0 0x4e904: DataTrackingHeartbeat.c */
void DataTrackingPrintStart(void);
void DataTrackingEnvSnapshot(int interval);
void DataTrackingKey709(struct json_object *data);
void DataTrackingKey710(struct json_object *data);
void DataTrackingMotorError(int code, char *msg, const char *value, char *method);
void DataTrackingClearMotorCache(void);
void DataTrackingRequestMotorParam(void);
void DataTrackingRequestMotorUuid(void);
void DataTrackingUpdataKey713(struct json_object *data);
void DataTrackingUpdataKey703(DeviceStateFault fault, int errorType);
void DataTrackingPrintFinish(void);
void DataTrackingCapture(int kind);
void DataTrackingFromTestFile(void);
void DataTrackingFromFile(void);
void DataTrackingSendKey714(unsigned int stage, unsigned int event, int status);

#endif
