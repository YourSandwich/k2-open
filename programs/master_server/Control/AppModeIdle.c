/* The idle mode: what master-server does every 10 ms while nothing prints. master-server 1.1.8.0's
 * Control/AppModeIdle.c (0x1004f0-0x1007a4), 1:1 reference in stock's function order. GPLv3. */
#include "AppModeIdle.h"

#include "AiMode.h"
#include "AppPrint.h"
#include "DataTracking.h"
#include "ShareState.h"
#include "logc.h"
#include "smartLed.h"

void AppModeIdleEnter(void)
{
    logcImpl(1, "Control/AppModeIdle.c:19", "enter app mode idle");
    AppPrintEnterIdle();
    ShareStateSetDeviceStatus(0);
}

void AppModeIdleRun(void)
{
    AppPrintUpdateFaultCodes();
    AppPrintModeTick();
    DataTrackingEnvSnapshot(3600);
    SmartLedCheck();
}

void AppModeIdleExit(void)
{
    logcImpl(1, "Control/AppModeIdle.c:45", "exit app mode idle\n");
    ShareStateSetDeviceStatus(1);
}
