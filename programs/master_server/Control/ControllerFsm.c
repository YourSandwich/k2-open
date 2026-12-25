/* The mode machine: one thread runs the current mode (idle, print) every 10 ms and changes over when another is asked
 * for. master-server 1.1.8.0's Control/ControllerFsm.c (0x9f21c-0x9f6b8), 1:1 reference in stock's function order.
 * GPLv3. */
#define _GNU_SOURCE
#include "ControllerFsm.h"

#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>

#include "AiMode.h"
#include "AppModeAutoPrint.h"
#include "AppModeIdle.h"
#include "AppModeSdPrint.h"
#include "logc.h"

typedef struct FsmMode {
    ControllerMode mode;
    void (*enter)(void);
    void (*run)(void);
    void (*exit)(void);
} FsmMode;

static struct {
    ControllerMode current;
    ControllerMode next;
    FsmMode *modes;
} fsm;

static FsmMode fsmModes[] = {
    {CONTROLLER_MODE_IDLE, AppModeIdleEnter, AppModeIdleRun, AppModeIdleExit},
    {CONTROLLER_MODE_SD_PRINT, AppModeSdPrintEnter, AppModeSdPrintRun, AppModeSdPrintExit},
    {CONTROLLER_MODE_AUTO_PRINT, AppModeAutoPrintEnter, AppModeAutoPrintRun, AppModeAutoPrintExit},
};

static void FsmSetup(FsmMode *modes)
{
    fsm.current = CONTROLLER_MODE_IDLE;
    fsm.next = CONTROLLER_MODE_IDLE;
    fsm.modes = modes;
}

static void FsmTick(void)
{
    if (fsm.current != fsm.next) {
        fsm.modes[fsm.current].exit();
        fsm.modes[fsm.next].enter();
        fsm.current = fsm.next;
    }
    fsm.modes[fsm.current].run();
}

static void *FsmThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "controlFsm");
    while (1) {
        FsmTick();
        usleep(10000);
    }
    return NULL;
}

int ControllerFsmInit(void)
{
    pthread_t thread;
    int ret;

    FsmSetup(fsmModes);
    ret = pthread_create(&thread, NULL, FsmThread, NULL);
    if (ret != 0) {
        logcImpl(3, "Control/ControllerFsm.c:108", "create pthread error!\n");
        return -1;
    }
    return 0;
}

/* The table has no end mark: a mode it does not hold is looked for past its end, up to the first word above 2. */
void ControllerFsmSetMode(ControllerMode mode)
{
    uint8_t i = 0;

    for (i = 0; fsm.modes[i].mode <= CONTROLLER_MODE_AUTO_PRINT; i++) {
        if (mode == fsm.modes[i].mode) {
            fsm.next = fsm.modes[i].mode;
            return;
        }
    }
}
