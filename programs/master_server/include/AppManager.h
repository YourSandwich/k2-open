/* The queue to the cloud app: master-server 1.1.8.0's App/AppManager.c, the calls other parts use, by stock entry.
 * Names are ours (stock is stripped). GPLv3. */
#ifndef APPMANAGER_H
#define APPMANAGER_H

#include "Main.h"

ManagerHandle *AppManagerInit(void *arg);   /* 0x24fd0 */
int AppManagerExceptionHandleSemPost(void); /* 0x251d8: called when the program dies; does nothing */

#endif
