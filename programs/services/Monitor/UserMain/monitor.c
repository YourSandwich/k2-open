/* UserMain/monitor.c of stock 1.1.8.0's Monitor: every ten seconds at the latest it asks ps for each of Creality's
 * services and starts one that is gone. The names of functions and variables are made up. GPLv3. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <json-c/json.h>

#include "FileManager.h"
#include "SystemCmd.h"
#include "logc.h"

#define WEBRTC "/usr/bin/webrtc\\ " /* with the space escaped for the shell, or webrtc_local would be found as well */
#define LOG_MAIN "/usr/bin/log_main"

static char services[][64] = {
    "/usr/bin/master-server",  "/usr/bin/wifi-server",    "/usr/bin/audio-server", "/usr/bin/app-server",
    "/usr/bin/display-server", "/usr/bin/upgrade-server", "/usr/bin/web-server",   WEBRTC,
    "/usr/bin/webrtc_local",   LOG_MAIN,
};
static pthread_t monitorThread;

static void *Monitor(void *arg)
{
    (void)arg;
    char command[256];
    char restart[256];
    char output[1024];
    int seconds = 0;
    logcImpl(1, "UserMain/monitor.c:83", "Monitor Process statr");
    while (1) {
        if (access(FileManagerGetTmpMonitorExecuteRunPath(), F_OK) != 0) {
            seconds++;
            if (seconds <= 10) {
                sleep(1);
                continue;
            }
        }
        if (access(FileManagerGetTmpMonitorExecuteRunPath(), F_OK) == 0) {
            remove(FileManagerGetTmpMonitorExecuteRunPath());
        }
        for (int i = 0; i < (int)(sizeof(services) / sizeof(services[0])); i++) {
            memset(command, 0, sizeof(command));
            snprintf(command, sizeof(command), "ps -ef | grep %s | grep -v grep | wc -l", services[i]);
            memset(output, 0, sizeof(output));
            if (!SystemCmdGetOutput(command, output, sizeof(output)) || atoi(output) > 0) {
                continue;
            }
            memset(restart, 0, sizeof(restart));
            if (strcmp(services[i], WEBRTC) == 0) {
                strcpy(restart, "/etc/init.d/webrtc restart");
            } else if (strcmp(services[i], LOG_MAIN) == 0) {
                int isAgreed = 0;
                struct json_object *config = json_object_from_file(FileManagerGetSystemConfigPath());
                if (config != NULL) {
                    struct json_object *user = json_object_object_get(config, "user_info");
                    if (user != NULL) {
                        struct json_object *agreed = json_object_object_get(user, "agree_privacy");
                        if (agreed != NULL) {
                            isAgreed = json_object_get_int(agreed);
                        }
                    }
                    json_object_put(config);
                }
                if (isAgreed) {
                    strcpy(restart, "/usr/bin/report.sh restart");
                }
            } else {
                snprintf(restart, sizeof(restart), "%s &", services[i]);
            }
            if (strlen(restart) != 0) {
                logcImpl(2, "UserMain/monitor.c:120", "<%s> process restart !!!\n", restart);
            }
            system(restart);
        }
        seconds = 0;
    }
    return NULL;
}

int main(void)
{
    FileManagerInit();
    FileManagerMakeWorkDirs();
    logcSetLogLevel(0);
    logcSetFileName(FileManagerGetLogPath(), "Monitor");
    logcSetHeaderPattern("[{YmdHMSF}]-[{l}]-[{t}]-[{s}] ");
    logcStartPollingThread(1000000000);
    if (access(FileManagerGetUserAgreeRootPath(), F_OK) == 0) {
        system("/etc/init.d/dropbear restart");
    }
    pthread_create(&monitorThread, NULL, Monitor, NULL);
    pthread_join(monitorThread, NULL);
    return 0;
}
