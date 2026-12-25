/* The queue to the screen: master-server 1.1.8.0's Display/DisplayManager.c, the calls other parts use, by stock entry.
 * Names are ours (stock is stripped). GPLv3. */
#ifndef DISPLAYMANAGER_H
#define DISPLAYMANAGER_H

#include "Main.h"

ManagerHandle *DisplayManagerInit(void *arg);   /* 0x11520c */
int DisplayManagerExceptionHandleSemPost(void); /* 0x115410: called when the program dies; does nothing */

#endif
