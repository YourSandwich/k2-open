/* UserMain/Main.c of stock 1.1.8.0's audio-server: signals, logger, the message thread. GPLv3. */
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>

#include "FileManager.h"
#include "ServerMessage.h"
#include "logc.h"

static void blackbox_handler(int sig)
{
    logcImpl(1, "UserMain/Main.c:30", "Enter blackbox_handler: ");
    logcImpl(1, "UserMain/Main.c:31", "Got signal name %s, num %d; exiting ...", strsignal(sig), sig);
    if (sig != SIGPIPE && sig != SIGHUP && sig != SIGUSR1 && sig != SIGUSR2) {
        ServerMessageRelease();
        logcImpl(3, "UserMain/Main.c:40", "EXIT:!!!\n\n");
        exit(1);
    }
    logcImpl(0, "UserMain/Main.c:35", "ignore signal :%d\r\n", sig);
}

int main(void)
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
    FileManagerInit();
    FileManagerMakeWorkDirs();
    logcSetFileName(FileManagerGetLogPath(), "audio-server");
    logcSetLogLevel(0);
    logcSetHeaderPattern("[{YmdHMSF}]-[{l}]-[{t}]-[{s}] ");
    logcSetThreadName("main_thread");
    logcStartPollingThread(1000000000);
    pthread_t *thread = ServerMessageInit(NULL);
    if (thread != NULL) {
        pthread_join(*thread, NULL);
        logcImpl(3, "UserMain/Main.c:94", "Release serverMessagehandle thread resources!");
    } else {
        logcImpl(3, "UserMain/Main.c:96", "ServerMessageInit failed!");
    }
    return 0;
}
