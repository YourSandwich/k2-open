/* Usage record of a system update: the calls master-server 1.1.8.0's Control/DataTrackingFirmware.c offers, by stock
 * entry. Names are ours (stock is stripped). GPLv3. */
#ifndef DATATRACKINGFIRMWARE_H
#define DATATRACKINGFIRMWARE_H

#include <stdbool.h>

struct json_object;

/* 0xaee74: an update starts; current NULL or "": the installed version, target NULL or "": the same as current */
void DataTrackingFirmwareStart(const char *method, bool manual, const char *current, const char *target);
void DataTrackingFirmwareAddFields(struct json_object *info);   /* 0xaefec: the update's fields for the info file */
void DataTrackingFirmwareResult(bool success, bool reboot);     /* 0xaf17c: key553, unless a reboot follows */
void DataTrackingFirmwareAfterReboot(struct json_object *info); /* 0xaf2e0: key553 "success" from the info file */

#endif
