/* Camera, network, laser and USB events: master-server 1.1.8.0's SysTransfer/SysTransfer.c, the calls other parts use, by stock entry.
 * Names are ours (stock is stripped). GPLv3. */
#ifndef SYSTRANSFER_H
#define SYSTRANSFER_H

#include "Main.h"

ManagerHandle *SysTransferInit(void *arg);   /* 0x117308 */
int SysTransferExceptionHandleSemPost(void); /* 0x1174f4: called when the program dies; does nothing */

#endif
