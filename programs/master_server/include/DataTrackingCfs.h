/* Usage records of the CFS: master-server 1.1.8.0's Control/DataTrackingCFS.c, the calls other parts use, by stock
 * entry. Names are ours (stock is stripped). GPLv3. */
#ifndef DATATRACKINGCFS_H
#define DATATRACKINGCFS_H

#include <stdbool.h>

#include "ShareState.h"

/* What the box says about one of its two drying cabins, as Control/MultiColor/box.cpp fills it. */
typedef struct CfsDryReport {
    int cabin; /* 1 left, 2 right, 3 both */
    int mode;
    int targetTemp;
    int temp;
    int humidity;
    int totalMin;
    int leftMin;
    int progress; /* % */
    int autoDry;
    int autoHumidity;
    int fanOn;
    int reason; /* why it ended: 0 done */
} CfsDryReport;

const char *DataTrackingCfsBoxSn(unsigned char box); /* 0x43430 */
void cfs_box_info_set(unsigned char box, const char *sn, const char *version, const char *type,
                      const char *uuid); /* 0x44450 */
bool DataTrackingCfsIsConnected(void);   /* 0x444bc */
void cfs_box_status_changed(unsigned char index, const char *lastState, const char *state, const char *sn,
                            const char *version, const char *type, const char *uuid);        /* 0x44544: key557 */
void cfs_slot_changed(unsigned char box, int slot, BoxMaterial *before, BoxMaterial *after); /* 0x44a50: key558-560 */
void cfs_slots_report_all(void);                                       /* 0x44bb0: key560 for every filled slot */
void DataTrackingCfsMarkFeedFailed(void);                              /* 0x455d0 */
void DataTrackingCfsPrintEnd(void);                                    /* 0x45910: key559 for every filled slot */
void cfs_drying_report(unsigned char box, const CfsDryReport *report); /* 0x47924: key562, key563 */

/* One loading or unloading by hand: action is "load" or "unload", slot "T1A" to "T4D". Its end sends key558. */
void DataTrackingCfsActionStart(const char *action, const char *slot); /* 0x45264 */
bool DataTrackingCfsActionStartSelected(const char *action);           /* 0x45340: the slot that is loaded now */
void DataTrackingCfsActionEnd(int progress);                           /* 0x45774 */

void DataTrackingCfsDryMode(unsigned char box, int store, int mode, int temp, int time, int humidity, int autoDry,
                            int autoDehumidify); /* 0x471d8 */

#endif
