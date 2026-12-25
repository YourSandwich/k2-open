/* The queue to the LAN page: master-server 1.1.8.0's Web/WebManager.c, the calls other parts use, by stock entry.
 * Names are ours (stock is stripped). GPLv3. */
#ifndef WEBMANAGER_H
#define WEBMANAGER_H

#include "Main.h"

ManagerHandle *WebManagerInit(void *arg);   /* 0x127d44 */
int WebManagerExceptionHandleSemPost(void); /* 0x127f48: called when the program dies; does nothing */

#endif
