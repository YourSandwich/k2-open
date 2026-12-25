/* Commands turned into gcode: master-server 1.1.8.0's Control/PrintfManager.c, the calls other parts use, by stock
 * entry. Names are ours (stock is stripped) except the one its log gives. GPLv3. */
#ifndef PRINTFMANAGER_H
#define PRINTFMANAGER_H

#include "MsgFrame.h"

int PrintfManagerCommand(MsgFrame frame);      /* 0x5e614: the frame by value; always 0 */
int PrintfManagerInit(void);                   /* 0x5f050, PrintfManager.c:2783 */
int PrintfManagerExceptionHandleSemPost(void); /* 0x5f080, PrintfManager.c:2797 */

#endif
