/* Usage records of the self-tests: the calls master-server 1.1.8.0's Control/DataTrackingSelfTest.c offers, by stock
 * entry. Names are ours (stock is stripped). GPLv3. */
#ifndef DATATRACKINGSELFTEST_H
#define DATATRACKINGSELFTEST_H

#include "DataTrackingKeys.h"

/* The self-test before a print. */
void DataTrackingSelfTestReset(void);                /* 0x9eba4 */
void DataTrackingSelfTestBegin(const char *start);   /* 0x9ebfc */
void DataTrackingSelfTestMarkFailed(void);           /* 0x9ecf0 */
void DataTrackingSelfTestEnd(TrackingResult result); /* 0x9ed74: key509 */
/* The self-test of a new printer. */
void DataTrackingSelfTestBootBegin(void);                /* 0x9ef70 */
void DataTrackingSelfTestBootEnd(TrackingResult result); /* 0x9f010: key509 */

#endif
