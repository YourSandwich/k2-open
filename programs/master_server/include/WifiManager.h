/* The queue to wifi-server: master-server 1.1.8.0's Wifi/WifiManager.c, the calls other parts use, by stock entry.
 * Names are ours (stock is stripped). GPLv3. */
#ifndef WIFIMANAGER_H
#define WIFIMANAGER_H

#include "Main.h"

ManagerHandle *WifiManagerInit(void *arg);   /* 0x129a90 */
int WifiManagerExceptionHandleSemPost(void); /* 0x129cdc: called when the program dies; does nothing */

#endif
