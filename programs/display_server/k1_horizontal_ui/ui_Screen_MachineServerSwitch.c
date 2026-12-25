/* k1_horizontal_ui/ui_Screen_MachineServerSwitch.c of display-server 1.1.8.0 (0xb281c-0xb3850). GPLv3. Writes to the key box. */
#include "ui_Screen_MachineServerSwitch.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "commu_thread.h"
#include "FileManager.h"
#include "logc.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "SystemCmd.h"
#include "ui_Screen_Widgets.h"

typedef struct KeyboxValue {
    char *name;
    int *number;
} KeyboxValue;

typedef struct KeyboxTarget {
    char *name;
    const int *number;
} KeyboxTarget;

static char *serverNames[3] = {"国内版", "国际版", "未设置"};
static int wantedServer;
static int isSwitching;
static bool isAsking;
static int waited;
static int retries;
static bool hadUdisk;

static bool FileHasText(const char *path, const char *text);
static void SwitchAccepted(void);
static void SwitchDeclined(void);

static char *ServerName(int server)
{
    switch (server) {
    default:
        return serverNames[2];
    case 1:
        return serverNames[0];
    case 2:
        return serverNames[1];
    }
}

int SetServer(int server)
{
    char text[32];
    switch (server) {
    default:
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:65", "set CN Server\n");
        snprintf(text, sizeof(text), "v2%d", 2);
        SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 4, text);
        SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 3, "n1");
        SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 3, "p1");
        break;
    case 2:
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:72", "set COM Server\n");
        snprintf(text, sizeof(text), "v2%d", 2);
        SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 4, text);
        SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 3, "n1");
        SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 3, "p2");
        break;
    }
    return 1;
}

int WriteServerKeybox(const int *option, const int *deploy, const int *local, const int *config)
{
    int done = 0;
    char cmd[128];
    char output[32] = {0};
    KeyboxTarget settings[4] = {
        {"server_opt", option}, {"deploy_setting", deploy}, {"server_local", local}, {"server_config", config}};
    for (int i = 0; (unsigned int)i < sizeof(settings) / sizeof(settings[0]); i++) {
        if (settings[i].number != NULL) {
            snprintf(cmd, sizeof(cmd), "%s %s  | awk -F '='  '{ print $2}' | tr -d ' '", "/usr/bin/keybox -r ",
                     settings[i].name);
            memset(output, 0, sizeof(output));
            if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:113",
                         "Keybox get Server Setting:%s  Faild!\n", settings[i].name);
                goto write;
            }
            char *end = NULL;
            errno = 0;
            long number = strtol(output, &end, 10);
            if (errno != 0 || end == output || *end != 0) {
                logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:124",
                         "Keybox parse Server Setting:%s Failed! resBuf=%s\n", settings[i].name, output);
                goto write;
            }
            if (number == *settings[i].number) {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:136",
                         "Keybox get Server Setting:%s = %d , to Set %d Same!\n", settings[i].name, number,
                         *settings[i].number);
                done++;
                continue;
            }
        write:
            snprintf(cmd, sizeof(cmd), "%s %s %d", "/usr/bin/keybox -w ", settings[i].name, *settings[i].number);
            memset(output, 0, sizeof(output));
            if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:145",
                         "Keybox set Server Setting:%s  Faild!\n", settings[i].name);
            } else {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:149",
                         "Keybox set Server Setting:%s = %d (cmdKeyBox:%s)  Success?[ resBuf:%s ]\n", settings[i].name,
                         *settings[i].number, cmd, output);
                done++;
            }
        }
    }
    return done;
}

int ReadServerKeybox(int *option, int *deploy, int *local, int *config)
{
    int done = 0;
    char cmd[128];
    char output[32] = {0};
    KeyboxValue settings[4] = {
        {"server_opt", option}, {"deploy_setting", deploy}, {"server_local", local}, {"server_config", config}};
    for (int i = 0; (unsigned int)i < sizeof(settings) / sizeof(settings[0]); i++) {
        if (settings[i].number == NULL) {
            continue;
        }
        snprintf(cmd, sizeof(cmd), "%s %s  | awk -F '='  '{ print $2}' | tr -d ' '", "/usr/bin/keybox -r ",
                 settings[i].name);
        memset(output, 0, sizeof(output));
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:188",
                     "Keybox get Server Setting:%s  Faild!\n", settings[i].name);
            continue;
        }
        char *end = NULL;
        errno = 0;
        long number = strtol(output, &end, 10);
        if (errno != 0 || end == output || *end != 0) {
            logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:199",
                     "Keybox parse Server Setting:%s Failed! resBuf=%s\n", settings[i].name, output);
            continue;
        }
        if (number < 0) {
            logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:205",
                     "Keybox value out of range for %s: %ld\n", settings[i].name, number);
            continue;
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:209", "Keybox get Server Setting:%s = %ld\n",
                 settings[i].name, number);
        *settings[i].number = number;
        done++;
    }
    return done;
}

static void WatchSwitch(lv_timer_t *timer)
{
    int period = timer->period;
    int serverOpt = GetConfig().serverOpt;
    int serverLocal = GetConfig().serverLocal;
    int configValue = GetConfig().serverConfig;
    int deployValue = GetConfig().deploySetting;
    bool isDone = 0;
    if (serverOpt == 2) {
        if (serverLocal == 1 && wantedServer == 1) {
            if (WriteServerKeybox(&serverOpt, &deployValue, &serverLocal, &configValue) > 0) {
                isDone = 1;
            }
        } else if (serverLocal == 2 && wantedServer == 2) {
            if (WriteServerKeybox(&serverOpt, &deployValue, &serverLocal, &configValue) > 0) {
                isDone = 1;
            }
        } else {
            isDone = 0;
        }
    }
    if (!isDone) {
        if (waited + period <= 2000) {
            waited += period;
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:271",
                     "gTimeoutCount :%d  singal_timeout_ms:%d server_local:%d server_opt:%x curr_setting:%d\n", waited,
                     2000, serverLocal, serverOpt, wantedServer, wantedServer);
            return;
        }
        if (retries <= 1) {
            waited = 0;
            retries++;
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:279",
                     "gTimeoutRetryTimes :%d  singal_timeout_ms:%d\n", retries, 3);
            SetServer(wantedServer);
            return;
        }
        ShowMsgbox("切换失败", NULL, 2000, lv_scr_act());
    } else {
        ShowMsgbox("切换成功", NULL, 1000, lv_scr_act());
    }
    isSwitching = 0;
    lv_timer_del(timer);
    if (isAsking) {
        CloseSelftestMsgbox();
        isAsking = 0;
    }
}

static void SwitchAccepted(void)
{
    if (isSwitching == 0) {
        isSwitching = 1;
        SetServer(wantedServer);
        lv_timer_create(WatchSwitch, 2000, NULL);
        ShowMsgbox("切换中...", NULL, 3000, lv_scr_act());
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:316", "server config set success");
    }
    waited = 0;
    retries = 0;
}

static void SwitchDeclined(void)
{
    wantedServer = 0;
    CloseSelftestMsgbox();
    isAsking = 0;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:327", "server config cancel");
}

void CheckServerConfigFile(bool udisk)
{
    int server = 0;
    int option = GetConfig().serverOpt;
    int local = 0;
    int current = 0;
    char text[128] = {0};
    if (udisk != hadUdisk) {
        hadUdisk = udisk;
        if (udisk) {
            if (access(FileManagerGetMntExUDISKCustomServerConfigPath(), F_OK) != 0) {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:348", "udisk server config not exist:%s",
                         FileManagerGetMntExUDISKCustomServerConfigPath());
            } else {
                if (FileHasText(FileManagerGetMntExUDISKCustomServerConfigPath(), "Server.CN")) {
                    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:354", "udisk server config is CN");
                    server = 1;
                } else if (FileHasText(FileManagerGetMntExUDISKCustomServerConfigPath(), "Server.COM")) {
                    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:359", "udisk server config is COM");
                    server = 2;
                } else {
                    return;
                }
                if (ReadServerKeybox(&option, NULL, NULL, NULL) > 0) {
                    local = GetConfig().serverLocal;
                    int config = GetConfig().serverConfig;
                    if (config == 1) {
                        switch (local) {
                        case 1:
                            current = 1;
                            break;
                        case 2:
                            current = 2;
                            break;
                        default:
                            current = 0;
                            break;
                        }
                    } else {
                        current = 0;
                    }
                } else {
                    current = 0;
                }
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineServerSwitch.c:401",
                         "udisk server config is %s current:%s", ServerName(server), ServerName(current));
                if (server != current) {
                    MsgboxAction actions[2] = {SwitchDeclined, SwitchAccepted};
                    snprintf(text, sizeof(text), "当前服务器为%s，是否切换为%s?", ServerName(current),
                             ServerName(server));
                    wantedServer = server;
                    isAsking = 1;
                    ShowSelftestMsgbox(textTips[0], text, textCancel_1[0], textOK_3[0], actions);
                }
            }
        }
    }
}

static bool FileHasText(const char *path, const char *text)
{
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        return 0;
    }
    char line[128];
    while (fgets(line, 128, file) != NULL) {
        if (strstr(line, text) != NULL) {
            fclose(file);
            return 1;
        }
    }
    fclose(file);
    return 0;
}
