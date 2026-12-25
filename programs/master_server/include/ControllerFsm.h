/* The mode machine: master-server 1.1.8.0's Control/ControllerFsm.c, 1:1 reference. Names are ours (stock is
 * stripped). GPLv3. */
#ifndef CONTROLLERFSM_H
#define CONTROLLERFSM_H

typedef enum ControllerMode {
    CONTROLLER_MODE_IDLE = 0,
    CONTROLLER_MODE_SD_PRINT = 1,
    CONTROLLER_MODE_AUTO_PRINT = 2
} ControllerMode;

int ControllerFsmInit(void);                  /* 0x9f590: starts the thread; -1 when it cannot */
void ControllerFsmSetMode(ControllerMode mode); /* 0x9f600: the thread changes over at its next tick */

#endif
