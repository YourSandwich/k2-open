/* The MultiColor model's calls into the C files, by their stock 1.1.8.0 entry. ShareState.h comes
 * through its own header; PrintControl.h does not, it is for the C files. GPLv3. */
#ifndef OPEN_CONTRACTS_HPP
#define OPEN_CONTRACTS_HPP

#include <string>

#include "EmptyPrintDetect.h"
#include "JsonGet.hpp"
#include "ShareState.h"

extern "C" {
int PrintControlQueueRequest(char *method, struct json_object *params, unsigned int replyCode,
                             int origin);      /* 0xa9e0c, PrintControl.c */
void cfs_box_info_set(unsigned char box, const char *sn, const char *fw_version, const char *type,
                      const char *uuid); /* 0x44450, DataTrackingCFS.c */
void cfs_box_status_changed(unsigned char box, const char *prev_status, const char *status, const char *sn,
                            const char *fw_version, const char *type,
                            const char *uuid);                         /* 0x44544, DataTrackingCFS.c */
void cfs_slots_report_all(void);                                       /* 0x44bb0, DataTrackingCFS.c */
void cfs_drying_report(unsigned char box, int *report);                /* 0x47924, DataTrackingCFS.c */
void cfs_slot_changed(unsigned char box, int slot, BoxSlotInfo *before,
                      BoxSlotInfo *after); /* 0x44a50, DataTrackingCFS.c */
}

#endif
