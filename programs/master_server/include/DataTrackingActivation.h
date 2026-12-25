/* Usage records of the first use: the calls master-server 1.1.8.0's Control/DataTrackingActivation.c offers, by stock
 * entry. Names are ours (stock is stripped). GPLv3. */
#ifndef DATATRACKINGACTIVATION_H
#define DATATRACKINGACTIVATION_H

#include <stdbool.h>

#include "DataTrackingKeys.h"

void DataTrackingActivationFirstStart(void);                          /* 0x532ec: key500, once in a printer's life */
void DataTrackingActivationLanguage(int selected, int previous);      /* 0x533ac: key501 */
void DataTrackingActivationPrivacyAgreed(void);                       /* 0x53478: key502 */
void DataTrackingActivationNetworkStart(TrackingNetwork type);        /* 0x534d4: key503 */
void DataTrackingActivationNetworkResult(int result, const char *ip); /* 0x5354c: key504 or key505 */
void DataTrackingActivationNetworkIp(const char *ip);                 /* 0x53760: key504, once the address is known */
void DataTrackingActivationUser(void);                                /* 0x53838: key506 */
void DataTrackingActivationUpdateStart(const char *method);           /* 0x539e8: "ota" or "tf_card" */
void DataTrackingActivationUpdateResult(bool available);              /* 0x53a88: key507 */

#endif
