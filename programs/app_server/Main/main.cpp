/* Main/main.cpp of stock 1.1.8.0's app-server, 0x5c180-0x5ce88: starts the logs, the queues and the link to Creality's cloud. It
 * connects only after the user has agreed to the privacy agreement. GPLv3. */
#include <execinfo.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <iostream>
#include <string>

#include "CxyQrCode.h"
#include "DiskInfo.h"
#include "FileManager.h"
#include "Information/printIdProc.h"
#include "ServerMessage.h"
#include "crealityCloud.h"
#include "deviceinfo.h"
#include "getmethod.h"
#include "log.h"
#include "logc.h"
#include "memCheck.h"
#include "multiColor.h"
#include "printinfo.h"
#include "setmethod.h"
#include "systemconfig.h"
#include "upgrade.h"

#define MOST_FRAMES 100

static bool stopping;

static void PrintBacktrace(int sig)
{
    void *frames[MOST_FRAMES];
    size_t count = backtrace(frames, MOST_FRAMES);
    char **names = backtrace_symbols(frames, count);
    logcImpl(3, "Main/main.cpp:35", "Received signal %d:\n", sig);
    for (size_t i = 0; i < count; i++) {
        logcImpl(3, "Main/main.cpp:37", "%s\n", names[i]);
    }
    free(names);
}

static void HandleSignal(int sig)
{
    logcImpl(1, "Main/main.cpp:44", "Got signal name %s, num %d; exiting ...", strsignal(sig), sig);
    if (sig == SIGHUP || sig == SIGPIPE || sig == SIGUSR2 || sig == SIGUSR1) {
        logcImpl(0, "Main/main.cpp:48", "ignore signal :%d\r\n", sig);
        return;
    }
    if (sig == SIGABRT || sig == SIGSEGV) {
        PrintBacktrace(sig);
    }
    stopping = true;
    ServerMessageRelease();
    ReleaseMaterialBoxes();
    ReleasePrintObjects();
    exit(1);
}

static void SetSignals()
{
    signal(SIGBUS, HandleSignal);
    signal(SIGFPE, HandleSignal);
    signal(SIGHUP, HandleSignal);
    signal(SIGILL, HandleSignal);
    signal(SIGINT, HandleSignal);
    signal(SIGABRT, HandleSignal);
    signal(SIGPIPE, HandleSignal);
    signal(SIGQUIT, HandleSignal);
    signal(SIGSEGV, HandleSignal);
    signal(SIGSYS, HandleSignal);
    signal(SIGTERM, HandleSignal);
    signal(SIGTRAP, HandleSignal);
    signal(SIGUSR1, HandleSignal);
    signal(SIGUSR2, HandleSignal);
}

static int CreateServiceQrCode()
{
    std::string server = crealitycloud_get_user_server();
    logcImpl(0, "Main/main.cpp:91", "qrcode Info = %s", server.c_str());
    CxyQrCode qrCode;
    int failed = qrCode.Create(FileManagerGetTmpUserServiceQrcodePath(), server.c_str(), server.length());
    if (failed) {
        logcImpl(2, "Main/main.cpp:95", "Failed to create QR code\n");
    }
    return 0;
}

static bool cloudLibInit()
{
    CREALITYCLOUD_INIT_PARAM param;
    param.filePath = FileManagerGetCloudPath();
    param.sn = GetDeviceName();
    param.mac = GetDeviceMac();
    param.model = GetModelName();
    param.productionSn = GetProductionSn();
    param.systemVersion = GetSystemVersion();
    param.hardwareVersion = GetHardwareVersion();
    param.osVersion = GetOsVersion();
    param.language = GetCloudLanguage();
    param.platform = "10";
    param.deviceType = 9;
    param.iotType = 2;
    param.server = GetCloudServer();
    logcImpl(1, "Main/main.cpp:120", "crealitycloud_init start language:%d", param.language);
    if (crealitycloud_init(param)) {
        return false;
    }
    return true;
}

bool cloudLibStart()
{
    crealitycloud_start([](int state) { HandleCloudState(state); });
    CreateServiceQrCode();
    logcImpl(1, "Main/main.cpp:135", "crealitycloud_init success !!!\n");
    return true;
}

static void Register()
{
    if (access(FileManagerGetTmpCrealityPath(), F_OK) != 0) {
        mkdir(FileManagerGetTmpCrealityPath(), 0700);
    }
    if (access(FileManagerGetConfigPath(), F_OK) != 0) {
        mkdir(FileManagerGetConfigPath(), 0700);
    }
    RegisterDeviceInfo();
    Log_Upload_Init();
    RegisterPrintInfo();
    RegisterSystemConfig();
    Upgrade_Init();
    GetMethod_Init();
    SetMethod_Init();
    RegisterMaterialBoxes();
}

int main(int, char **)
{
    logcImpl(1, "Main/main.cpp:166", "creality cloud start !!!\n");
    SetSignals();
    DiskInfoInit();
    FileManagerInit();
    FileManagerMakeWorkDirs();
    logcSetFileName(FileManagerGetLogPath(), "app-server");
    logcSetLogLevel(0);
    logcSetHeaderPattern("[{YmdHMSF}]-[{l}]-[{t}]-[{s}] ");
    logcSetThreadName("main_thread");
    logcStartPollingThread(1000000000);
    Register();
    pthread_t *thread = ServerMessageInit();
    while (!cloudLibInit()) {
        if (stopping) {
            break;
        }
        sleep(1);
    }
    std::string printId = printIdProc::getPrintId();
    crealitycloud_set_printid(printId);
    while (!GetAgreePrivacy()) {
        if (stopping) {
            break;
        }
        logcImpl(2, "Main/main.cpp:197", "The user has not agreed to the privacy agreement\n");
        sleep(1);
    }
    cloudLibStart();
    MemCheckStart(60, 150 * 1024, NULL);
    pthread_join(*thread, NULL);
    crealitycloud_uninit();
    logcImpl(1, "Main/main.cpp:205", "Release serverMessagehandle thread resources!");
    return 0;
}
