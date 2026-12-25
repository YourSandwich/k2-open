/* The program's start and end: it starts every manager in stock's order, waits for them, and cleans up on a fatal
 * signal. master-server 1.1.8.0's UserMain/Main.c (0x11cb28-0x11d288), 1:1 reference in stock's function order.
 * GPLv3. */
#include "Main.h"

#include <execinfo.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "AppManager.h"
#include "Appointment.h"
#include "AudioManager.h"
#include "BurnManager.h"
#include "Controller.h"
#include "DataTracking.h"
#include "DisplayManager.h"
#include "EmptyPrintDetect.h"
#include "FileManager.h"
#include "PrintfManager.h"
#include "ShareState.h"
#include "SysTransfer.h"
#include "UpgradeManager.h"
#include "WebManager.h"
#include "WifiManager.h"
#include "logc.h"
#include "memCheck.h"

enum { MEMORY_CHECK_SECONDS = 60, MEMORY_LIMIT_KB = 153600, MEMORY_FAULT_CODE = 12023 };

ManagerHandle *mainUpgradeHandle;
ManagerHandle *mainControllerHandle;
ManagerHandle *mainAppHandle;
ManagerHandle *mainWebHandle;
ManagerHandle *mainSysTransferHandle;
ManagerHandle *mainWifiHandle;
ManagerHandle *mainBurnHandle;
ManagerHandle *mainDisplayHandle;
ManagerHandle *mainAppointmentHandle;
ManagerHandle *mainAudioHandle;

static void DumpBacktrace(int sig)
{
    void *addresses[100];
    char **symbols;
    unsigned int count;
    unsigned int i;

    count = backtrace(addresses, 100);
    symbols = backtrace_symbols(addresses, count);
    logcImpl(3, "UserMain/Main.c:53", "Received signal %d:\n", sig);
    for (i = 0; i < count; i++)
        logcImpl(3, "UserMain/Main.c:55", "%s\n", symbols[i]);
    free(symbols);
}

static void blackbox_handler(int sig)
{
    logcImpl(1, "UserMain/Main.c:67", "Enter blackbox_handler: ");
    logcImpl(1, "UserMain/Main.c:68", "Got signal name %s, num %d; exiting ...", strsignal(sig), sig);
    if (sig == SIGHUP || sig == SIGPIPE || sig == SIGUSR2 || sig == SIGUSR1) {
        logcImpl(0, "UserMain/Main.c:72", "ignore signal :%d\r\n", sig);
        return;
    }
    if (sig == SIGABRT || sig == SIGSEGV)
        DumpBacktrace(sig);
    AppointmentExceptionHandleSemPost();
    SysTransferExceptionHandleSemPost();
    AudioManagerExceptionHandleSemPost();
    AppManagerExceptionHandleSemPost();
    WebManagerExceptionHandleSemPost();
    UpgradeManagerExceptionHandleSemPost();
    BurnManagerExceptionHandleSemPost();
    ControllerExceptionHandleSemPost();
    DisplayManagerExceptionHandleSemPost();
    PrintfManagerExceptionHandleSemPost();
    WifiManagerExceptionHandleSemPost();
    EmptyPrintDetectStop();
    logcImpl(3, "UserMain/Main.c:90", "EXIT:!!!\n\n");
    exit(1);
}

static void CatchSignals(void)
{
    signal(SIGBUS, blackbox_handler);
    signal(SIGFPE, blackbox_handler);
    signal(SIGHUP, blackbox_handler);
    signal(SIGILL, blackbox_handler);
    signal(SIGINT, blackbox_handler);
    signal(SIGABRT, blackbox_handler);
    signal(SIGPIPE, blackbox_handler);
    signal(SIGQUIT, blackbox_handler);
    signal(SIGSEGV, blackbox_handler);
    signal(SIGSYS, blackbox_handler);
    signal(SIGTERM, blackbox_handler);
    signal(SIGTRAP, blackbox_handler);
    signal(SIGUSR1, blackbox_handler);
    signal(SIGUSR2, blackbox_handler);
}

static void ClearTmpDir(void)
{
    char cmd[512];

    memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "rm -rf %s", FileManagerGetCrealityTmpPath());
    system(cmd);
}

static void MemoryExceeded(void)
{
    DeviceStateFault fault;

    memset(&fault, 0, sizeof(fault));
    fault.code = MEMORY_FAULT_CODE;
    DataTrackingUpdataKey703(fault, 0);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    CatchSignals();
    FileManagerInit();
    ClearTmpDir();
    FileManagerMakeWorkDirs();
    logcSetLogLevel(0);
    logcSetFileName(FileManagerGetLogPath(), "master-server");
    logcSetHeaderPattern("[{YmdHMSF}]-[{l}]-[{t}]-[{s}] ");
    logcSetThreadName("main_thread");
    logcStartPollingThread(1000000000);
    logcImpl(1, "UserMain/Main.c:159", "master-server start !!!\n");
    ShareStateInit();
    logcImpl(1, "UserMain/Main.c:161", "starting master...");
    mainWifiHandle = WifiManagerInit(NULL);
    mainDisplayHandle = DisplayManagerInit(NULL);
    mainAudioHandle = AudioManagerInit(NULL);
    mainAppHandle = AppManagerInit(NULL);
    mainWebHandle = WebManagerInit(NULL);
    mainUpgradeHandle = UpgradeManagerInit(NULL);
    mainBurnHandle = (ManagerHandle *)BurnManagerInit(NULL);
    mainControllerHandle = ControllerInit(NULL);
    mainAppointmentHandle = AppointmentInit(NULL);
    mainSysTransferHandle = SysTransferInit(NULL);
    MemCheckStart(MEMORY_CHECK_SECONDS, MEMORY_LIMIT_KB, MemoryExceeded);
    pthread_join(mainWifiHandle->thread, NULL);
    logcImpl(1, "UserMain/Main.c:175", "Release wifiManager thread resources!");
    pthread_join(mainDisplayHandle->thread, NULL);
    logcImpl(1, "UserMain/Main.c:178", "Release displayManager thread resources!");
    pthread_join(mainAudioHandle->thread, NULL);
    logcImpl(1, "UserMain/Main.c:181", "Release audioManager thread resources!");
    pthread_join(mainAppHandle->thread, NULL);
    logcImpl(1, "UserMain/Main.c:184", "Release appManager thread resources!");
    pthread_join(mainWebHandle->thread, NULL);
    logcImpl(1, "UserMain/Main.c:187", "Release webManager thread resources!");
    pthread_join(mainUpgradeHandle->thread, NULL);
    logcImpl(1, "UserMain/Main.c:190", "Release upgradeManager thread resources!");
    pthread_join(mainBurnHandle->thread, NULL);
    logcImpl(1, "UserMain/Main.c:193", "Release burnManager thread resources!");
    pthread_join(mainControllerHandle->thread, NULL);
    logcImpl(1, "UserMain/Main.c:196", "Release controller thread resources!");
    pthread_join(mainAppointmentHandle->thread, NULL);
    logcImpl(1, "UserMain/Main.c:199", "Release appointment thread resources!");
    pthread_join(mainSysTransferHandle->thread, NULL);
    logcImpl(1, "UserMain/Main.c:202", "Release sysTransfer thread resources!");
    return 0;
}
