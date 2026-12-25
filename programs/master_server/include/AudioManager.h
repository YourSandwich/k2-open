/* The queue to audio-server: master-server 1.1.8.0's Audio/AudioManager.c, the calls other parts use, by stock entry.
 * Names are ours (stock is stripped). GPLv3. */
#ifndef AUDIOMANAGER_H
#define AUDIOMANAGER_H

#include "Main.h"

ManagerHandle *AudioManagerInit(void *arg);   /* 0x26884 */
int AudioManagerExceptionHandleSemPost(void); /* 0x26a88: called when the program dies; does nothing */

#endif
