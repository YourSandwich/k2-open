/* Upstream's numbers as armcc gets them: stock returns -RT_ETIMEOUT as -117 (0x0801dac4), 110 past armcc's 7. GPLv3. */
#ifndef PORT_SYS_ERRNO_H
#define PORT_SYS_ERRNO_H

#pragma push_macro("__ARMCC_VERSION")
#define __ARMCC_VERSION 5060960
#include "extension/sys/errno.h"
#pragma pop_macro("__ARMCC_VERSION")

#endif
