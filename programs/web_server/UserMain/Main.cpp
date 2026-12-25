/* web-server 1.1.8.0's UserMain/Main.cpp (0xe5a28-0xe5ea4). GPLv3. */
#include <execinfo.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <iostream>

#include "Client/factoryData.h"
#include "DataManager/multiColor/multiColor.h"
#include "Message/ServerMessage.h"
#include "FileManager.h"
#include "logc.h"
extern "C" {
#include "memCheck.h"
}

enum { MEMORY_CHECK_SECONDS = 60, MEMORY_LIMIT_KB = 153600 };

static void dumpBacktrace(int sig)
{
    void *addresses[100];
    size_t count = backtrace(addresses, 100);
    char **symbols = backtrace_symbols(addresses, count);
    logcImpl(3, "UserMain/Main.cpp:37", "Received signal %d:\n", sig);
    for (size_t i = 0; i < count; i++) {
        logcImpl(3, "UserMain/Main.cpp:39", "%s\n", symbols[i]);
    }
    free(symbols);
}

static void blackbox_handler(int sig)
{
    logcImpl(1, "UserMain/Main.cpp:51", "Enter blackbox_handler: ");
    logcImpl(1, "UserMain/Main.cpp:52", "Got signal name %s, num %d; exiting ...", strsignal(sig), sig);
    if (sig == SIGHUP || sig == SIGPIPE || sig == SIGUSR2 || sig == SIGUSR1) {
        logcImpl(0, "UserMain/Main.cpp:56", "ignore signal :%d\r\n", sig);
        return;
    }
    if (sig == SIGABRT || sig == SIGSEGV) {
        dumpBacktrace(sig);
    }
    ServerMessageRelease();
    multiColorRelease();
    logcImpl(3, "UserMain/Main.cpp:65", "EXIT:!!!\n\n");
    exit(1);
}

static void InitSignals()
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

static int MakeConfigFolder();

int main(int, char **)
{
    InitSignals();
    FileManagerInit();
    FileManagerMakeWorkDirs();
    logcSetLogLevel(0);
    logcSetFileName(FileManagerGetLogPath(), "web-server");
    logcSetHeaderPattern("[{YmdHMSF}]-[{l}]-[{t}]-[{s}] ");
    logcSetThreadName("main_thread");
    logcStartPollingThread(1000000000);
    MakeConfigFolder();
    pthread_t *thread = ServerMessageInit(NULL);
    MemCheckStart(MEMORY_CHECK_SECONDS, MEMORY_LIMIT_KB, NULL);
    pthread_join(*thread, NULL);
    logcImpl(1, "UserMain/Main.cpp:120", "Release serverMessagehandle thread resources!");
    return 0;
}

static int MakeConfigFolder()
{
    if (access(FileManagerGetConfigPath(), F_OK) != 0) {
        char command[300] = {0};
        snprintf(command, sizeof(command), "mkdir -p %s", FileManagerGetConfigPath());
        system(command);
    }
    return 0;
}
