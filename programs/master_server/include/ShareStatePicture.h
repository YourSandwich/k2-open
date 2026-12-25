/* What master-server writes to /device_state_shm at each change: the system config, the display parameters and the device
 * state in one block. The config's slot ends in 4 bytes stock leaves unwritten. GPLv3. */
#ifndef SHARESTATEPICTURE_H
#define SHARESTATEPICTURE_H

#include <assert.h>
#include <stddef.h>

#include "SaveFile.h"
#include "ShareState.h"

typedef struct ShareStatePicture {
    SystemConfig systemConfig; /* SaveFile.c's 0x310b0 */
    UpdataPara updataPara;
    DeviceState deviceState;
} ShareStatePicture;

static_assert(offsetof(ShareStatePicture, updataPara) == 0x338, "stock offset");
static_assert(offsetof(ShareStatePicture, deviceState) == 0x5740, "stock offset");
static_assert(sizeof(ShareStatePicture) == 0x6fb8, "stock size");

#endif
