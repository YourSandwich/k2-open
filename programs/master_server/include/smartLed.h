/* The light inside the printer: the calls master-server 1.1.8.0's Control/smartLed.c offers, by stock entry; names from
 * its log texts ("smartLed set device state"). Stock is stripped. GPLv3.
 * SmartLedSwitch and SmartLedUserSetLightState are not here: their callers in stock saw no declaration. */
#ifndef SMARTLED_H
#define SMARTLED_H

#include <stdbool.h>

void SmartLedInit(bool smart, bool state); /* 0xe11c8 */
void SmartLedSetDeviceState(int state);    /* 0xe1298: 0 is idle */
void SmartLedSetErrorState(char state);    /* 0xe132c */
void SmartLedCheck(void);                  /* 0xe13dc: light off after 20 idle minutes */

#endif
