/* The two message queues to master-server and the shared memories.
 * display-server 1.1.8.0's ServerMessage.c (0x13a98-0x34578), 1:1 reference. GPLv3. */
#include "ServerMessage.h"

#include <ctype.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/inotify.h>
#include <sys/msg.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "compress_file.h"
#include "CopyFile.h"
#include "custom.h"
#include "DiskInfo.h"
#include "FileManager.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "lvgl_horizontal_screen_interface.h"
#include "DisplayServer.pb-c.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "multiColor.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "ShareStatePicture.h"
#include "stock_data.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "ui_Screen_LaserPressureTest.h"
#include "ui_Screen_LaserTest.h"
#include "ui_Screen_MachineCameraFlowDetect.h"
#include "ui_Screen_MachineMcuVersion.h"
#include "ui_screen_multi_color_box.h"
#include "ui_screen_multi_color_common.h"
#include "ui_Screen_Widgets.h"

/* libinotifytools */
int inotifytools_initialize(void);
int inotifytools_error(void);
int inotifytools_watch_recursively(const char *path, int events);
int inotifytools_remove_watch_by_filename(const char *path);
char *inotifytools_filename_from_wd(int wd);
struct inotify_event *inotifytools_next_event(int timeout);

/* A list of texts behind something else; nobody frees one. */
typedef struct {
    int unknown[18];
    unsigned int count; /* 0x48 */
    char **texts;
} TextList;

typedef struct {
    unsigned char filamentDetect;
    unsigned char checkOnStart;
    unsigned char capacityUpdate;
    unsigned char autoRefill;
} CfsSwitches;

#define QUEUE_TO_SERVER 0x010540ee
#define QUEUE_FROM_SERVER 0x01054114
#define QUEUE_FLAGS (IPC_CREAT | 0666)

static int toServer = -1;
static int fromServer = -1;
static char askAutoRefill = 1; /* until the first box answers */
bool pagesReady = 0;
static SystemCmdShm printObjectShm;
static SystemCmdShm materialBoxShm;
static SystemCmdShm deviceStateShm;
static SystemCmdShm maintainShm;
static SystemConfig systemConfig;
static SystemConfig lastSystemConfig; /* as shown */
static UpdataPara updataPara;
static UpdataPara lastUpdataPara;
static DeviceState deviceState;
static DeviceState lastDeviceState;
static char folderPath[300]; /* the folder of the file list */
static UpgradeEntry onlineUpgrades[8];
static UpgradeEntry usbUpgrades[8];
static PrintRecord printRecord;
static CfsSwitches cfsSwitches;
static int fullScreenTicks; /* 10 ms each */
static int screenSaverTicks;
static void *unused1 __attribute__((unused));
static pthread_mutex_t lock;
static char exportLogFolder[256];
static bool logExporting;
static bool logExportCancelled;
static bool bootAnimationOff;
static bool upgradeRebootSynced;
static bool logUploading;
static int copyIndex;
static int copyCount;
static char copyPaths[100][4096]; /* files to copy or to delete */
static char *copyTarget;
static struct json_object *folderFiles; /* what is in it */
static int setItem;
static int setLength;
static char setText[200];
static int getItem;
static int getLength;
static char getText[200];
static unsigned long long lastTempLogMs;

static int GetUnknownErrorCode(void);
static void ShowSystemLanguage(int unused);
static void OnSystemConfig(MsgFrame *frame);
static void OnUpdataPara(MsgFrame *frame);
static void OnDeviceState(MsgFrame *frame);
static float SumFilamentWeights(const char *weights);
static void WatchUdisk(void);
static void StopLogPacking(void);
static void ReadAllMaterialInfo(const char *text);
static struct json_object *GetSortedFolder(char *path, int sort);
static void ShowHotbedWait(int unused);
static void ShowSmartLightSwitch(int unused);
static void ShowDarkUpgradeSwitch(int unused);

void ServerMessageLock(void)
{
    pthread_mutex_lock(&lock);
}

void ServerMessageUnlock(void)
{
    pthread_mutex_unlock(&lock);
}

static void EndBootAnimation(DeviceState state)
{
    if (bootAnimationOff) {
        return;
    }
    if (state.klipperReady != 0 || (state.fault.error > 0 && state.fault.error <= GetUnknownErrorCode())) {
        logcImpl(1, "Message/ServerMessage.c:148", "turn off boot animation\n");
        system("touch /tmp/load_done");
        bootAnimationOff = 1;
    }
}

SystemConfig GetSystemConfig(void)
{
    return systemConfig;
}

UpdataPara GetUpdataPara(void)
{
    return updataPara;
}

DeviceState GetDeviceState(void)
{
    return deviceState;
}

UpgradeEntry *GetOnlineUpgrades(void)
{
    return onlineUpgrades;
}

UpgradeEntry *GetUsbUpgrades(void)
{
    return usbUpgrades;
}

PrintRecord GetPrintRecord(void)
{
    return printRecord;
}

static int GetUnknownErrorCode(void)
{
    int ret = -1;
    struct json_object *root = json_object_from_file(FileManagerGetDefaultErrorCodeMapPath());
    if (root == NULL || !json_object_is_type(root, json_type_object)) {
        logcImpl(2, "Message/ServerMessage.c:175", "get config obj fail\n");
    } else {
        struct json_object *unknownError = json_object_object_get(root, "unknown_error");
        if (unknownError == NULL || !json_object_is_type(unknownError, json_type_int)) {
            logcImpl(2, "Message/ServerMessage.c:182", "get unknown error obj fail\n");
        } else {
            ret = json_object_get_int(unknownError);
        }
    }
    json_object_put(root);
    return ret;
}

static int ReadConfigSection(const char *section, char *text)
{
    int ret = -1;
    char *path = FileManagerGetPrinterCfgPath();
    if (access(path, F_OK) == 0) {
        FILE *file = fopen(path, "r");
        if (file == NULL) {
            logcImpl(3, "Message/ServerMessage.c:209", "open %s error", path);
            return ret;
        }
        bool found = 0;
        char line[2048] = {0};
        while (fgets(line, 2048, file) != NULL) {
            if (!found && strstr(line, section) != NULL) {
                found = 1;
                strcat(text, line);
                bzero(line, sizeof(line));
                continue;
            }
            if (found && strchr(line, '[') != NULL) {
                break;
            }
            if (found) {
                strcat(text, line);
            }
            bzero(line, sizeof(line));
        }
        if (found) {
            ret = 0;
        }
        fclose(file);
    }
    return ret;
}

static struct json_object *FindFileInfo(const char *path, int id, int *lines)
{
    logcImpl(1, "Message/ServerMessage.c:250", "get file info; cache path = %s, id = %d\n", path, id);
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(3, "Message/ServerMessage.c:254", "open %s error", path);
        return NULL;
    }
    struct json_object *found = NULL;
    int count = 0;
    char line[2048] = {0};
    while (fgets(line, 2048, file) != NULL) {
        count++;
        struct json_object *root = json_tokener_parse(line);
        if (root == NULL || !json_object_is_type(root, json_type_object)) {
            if (root != NULL) {
                json_object_put(root);
            }
            memset(line, 0, sizeof(line));
            continue;
        }
        struct json_object *fileId = json_object_object_get(root, "fileId");
        if (fileId == NULL || !json_object_is_type(fileId, json_type_int)) {
            json_object_put(root);
            memset(line, 0, sizeof(line));
            continue;
        }
        if (id == json_object_get_int(fileId)) {
            found = root;
            memset(line, 0, sizeof(line));
            break;
        }
        json_object_put(root);
        memset(line, 0, sizeof(line));
    }
    fclose(file);
    *lines = count;
    return found;
}

void DisGetPowerLossFile(void)
{
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 332);
    size_t length = 16;
    SendMessageToServer(&frame, length);
}

static void DisInitiativeSyncUpgradeReboot(void)
{
    if (upgradeRebootSynced) {
        return;
    }
    if (access("/tmp/load_done", F_OK) != 0) {
        return;
    }
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 348);
    size_t length = 16;
    SendMessageToServer(&frame, length);
    upgradeRebootSynced = 1;
}

void ServerMessageStart(void)
{
    ServerMessageLock();
    pagesReady = 1;
    OnSystemConfig(NULL);
    OnUpdataPara(NULL);
    OnDeviceState(NULL);
    if (systemConfig.language == 0) {
        ShowSystemLanguage(0);
    }
    ServerMessageUnlock();
}

static void ShowResult(SetItem item, unsigned int length, char *text)
{
    ShowPrinterResult(item, length, text);
}

static void ShowState(GetItem item, unsigned int length, char *text)
{
    extern int UndeclaredNowMs() __asm__("NowMs");
    if (item == UI_GET_DEVICE_STATE_PUSH && text != NULL &&
        (*text == 'e' || *text == 'c' || *text == 'n' || *text == '8')) {
    } else if (item == UI_GET_CUR_HOTEND_BED_TEMP) {
        if (UndeclaredNowMs() - lastTempLogMs > 1999) {
            logcImpl(1, "Message/ServerMessage.c:380", "Get temper data = %s\n", text);
            lastTempLogMs = UndeclaredNowMs();
        }
    } else if (item != UI_GET_CURRENT_WIFI_INFO && item != UI_GET_CUR_NOZZLE_XYZ_LOCAL) {
        logcImpl(1, "Message/ServerMessage.c:390", "Get response flag = %d, data = %s\n", item, text);
    }
    ShowPrinterState(item, length, text);
}

static void ShowAutoPowerOff(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "4%d", systemConfig.autoPowerOff);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowScreenValue(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "e%d", systemConfig.screenValue);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowFullScreen(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "j%d", systemConfig.fullScreen);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowScreensaver(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "b%d", systemConfig.screensaver);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowSoundSize(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "h%d", systemConfig.soundSize);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowSoundSwitch(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "a%d", systemConfig.soundSw);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowSoundEffect(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "i%d", systemConfig.soundEffect);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowSelfTestSwitch(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "9%d", systemConfig.selfTestSw);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowThemeMode(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "c%d", systemConfig.themeMode);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowWifiSwitch(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "2%d", systemConfig.wifiSw);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowLightSwitch(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "1%d", systemConfig.lightSw);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowLightValue(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "k%d", systemConfig.lightValue);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowSystemLanguage(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "%d", systemConfig.language);
    ShowState(UI_GET_CURRENT_LANGUAGE, strlen(text) + 1, text);
}

static void ShowBedSize(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "%d\t%d\t%d", systemConfig.bedLength, systemConfig.bedWidth, systemConfig.bedHeight);
    ShowState(UI_GET_HOT_BED_SIZE, strlen(text) + 1, text);
}

static void ShowDeviceInfo(int unused)
{
    (void)unused;
    char mac[32] = {0};
    snprintf(mac, sizeof(mac), "%c%c:%c%c:%c%c:%c%c:%c%c:%c%c", systemConfig.deviceMac[0], systemConfig.deviceMac[1],
             systemConfig.deviceMac[2], systemConfig.deviceMac[3], systemConfig.deviceMac[4], systemConfig.deviceMac[5],
             systemConfig.deviceMac[6], systemConfig.deviceMac[7], systemConfig.deviceMac[8], systemConfig.deviceMac[9],
             systemConfig.deviceMac[10], systemConfig.deviceMac[11]);
    char model[256] = {0};
    if (strcmp(systemConfig.modelStr, "CR-K1") == 0) {
        strcat(model, "K1");
    } else if (strcmp(systemConfig.modelStr, "CR-K1 Max") == 0) {
        strcat(model, "K1 Max");
    } else {
        strcat(model, systemConfig.modelStr);
    }
    double total = DiskInfoGetUserData(systemConfig.model).totalSize;
    double available = DiskInfoGetFreeSize(FileManagerGetMntUDISKPath()) >> 20;
    double used = total - available;
    char text[1000] = {0};
    snprintf(text, sizeof(text), "%s\t%s\t%s\t%s\t%d\t%s\t%s\t%f\t%f\t%s", model, systemConfig.hwVersion,
             systemConfig.fwVersion, systemConfig.sysVersion, systemConfig.totalTime, mac, systemConfig.website, total,
             used, systemConfig.deviceName);
    ShowState(UI_GET_DEVICE_ALL_INFO, strlen(text) + 1, text);
}

static void ShowTimeZone(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "m%s", systemConfig.timeZone);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowServerConfig(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "n%d", systemConfig.serverConfig);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowFactoryTestType(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "C%d", systemConfig.factoryTestType);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowUpgradeRemind(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "o%d", systemConfig.upgradeRemind);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowServerLocal(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "p%d", systemConfig.serverLocal);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowAgreePrivacy(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "q%d", systemConfig.agreePrivacy);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowDataCollect(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "s%d", systemConfig.dataCollect);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowBindQrcode(int unused)
{
    (void)unused;
    char text[300] = {0};
    if (access(FileManagerGetTmpBindQrcodePath(), F_OK) == 0) {
        logcImpl(1, "Message/ServerMessage.c:708", "device binding qrcode exist");
        snprintf(text, sizeof(text), "1%s", FileManagerGetTmpBindQrcodePath());
    } else {
        snprintf(text, sizeof(text), "1");
    }
    logcImpl(1, "Message/ServerMessage.c:715", "binding qrcode path = %s", text);
    ShowState(UI_GET_CXY_BINDING_QRCODE, strlen(text) + 1, text);
}

static void ShowUserServiceQrcode(int unused)
{
    (void)unused;
    char text[300] = {0};
    if (access(FileManagerGetTmpUserServiceQrcodePath(), F_OK) == 0) {
        logcImpl(1, "Message/ServerMessage.c:729", "user service qrcode exist");
        snprintf(text, sizeof(text), "2%s", FileManagerGetTmpUserServiceQrcodePath());
    } else {
        snprintf(text, sizeof(text), "2");
    }
    logcImpl(1, "Message/ServerMessage.c:736", "User Service qrcode path = %s", text);
    ShowState(UI_GET_CXY_BINDING_QRCODE, strlen(text) + 1, text);
}

SystemConfig GetConfig(void)
{
    return systemConfig;
}

int WaitForDeviceModel(void)
{
    int waited = 0;
    while (systemConfig.model == 0 && ++waited <= 500) {
        usleep(10000);
    }
    if (waited > 500) {
        logcImpl(3, "Message/ServerMessage.c:759", "get device model fail !!\n");
        logcImpl(3, "Message/ServerMessage.c:760", "EXIT:!!!\n\n");
        exit(1);
    }
    return 0;
}

static void ShowPowerLossSwitch(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "8%d", updataPara.powerLossSwitch);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowHomingOrigin(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "%.2f\t%.2f\t%.2f", (double)updataPara.homingOrigin.x / 100.0,
             (double)updataPara.homingOrigin.y / 100.0, (double)updataPara.homingOrigin.z / 100.0);
    ShowState(UI_GET_ORGIN_OFFSET_DATA, strlen(text) + 1, text);
}

static void ShowBedMesh(int unused)
{
    (void)unused;
    char text[1024] = {0};
    strcat(text, "7");
    char mesh[2048] = {0};
    ReadConfigSection("[bed_mesh default]", mesh);
    logcImpl(1, "Message/ServerMessage.c:816", "result = \n%s", mesh);
    const char *pattern = "[-|+]?[0-9]{1,2}.[0-9]{4,6}";
    SystemCmdMatch matches[200] = {0};
    int count = SystemCmdRegexMatch(mesh, pattern, matches, 200);
    double heights[count];
    bzero(heights, sizeof(heights));
    for (int i = 0; i < count; i++) {
        int length = matches[i].end - matches[i].start;
        char height[length + 1];
        bzero(&height, sizeof(height));
        memcpy(height, &mesh[matches[i].start], length);
        heights[i] = atof(height);
        snprintf(&text[strlen(text)], sizeof(text) - strlen(text), "%.2f\t", heights[i]);
    }
    text[strlen(text)] = 0;
    ShowState(UI_GET_AUTO_LEVELING_DATA, strlen(text) + 1, text);
}

static void ShowZAxisOffset(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "%.3f", (double)updataPara.axisOffset.z / 1000.0);
    ShowState(UI_GET_DEV_AXIS_RECOUP_DATA, strlen(text) + 1, text);
}

static void ShowMotionPara(int which)
{
    char text[100] = {0};
    switch (which) {
    case 1:
        snprintf(text, sizeof(text), "1%.2f\t%.2f\t%.2f\t%.2f", (double)updataPara.stepValue.x / 100.0,
                 (double)updataPara.stepValue.y / 100.0, (double)updataPara.stepValue.z / 100.0,
                 (double)updataPara.stepValue.e / 100.0);
        break;
    case 2:
        snprintf(text, sizeof(text), "2%d\t%d\t%d\t%d", updataPara.axisMaxAccel.x, updataPara.axisMaxAccel.y,
                 updataPara.axisMaxAccel.z, updataPara.axisMaxAccel.e);
        break;
    case 3:
        snprintf(text, sizeof(text), "3%.2f\t%.2f\t%.2f\t%.2f", (double)updataPara.axisMaxJerk.x / 100.0,
                 (double)updataPara.axisMaxJerk.y / 100.0, (double)updataPara.axisMaxJerk.z / 100.0,
                 (double)updataPara.axisMaxJerk.e / 100.0);
        break;
    case 4:
        snprintf(text, sizeof(text), "4%d\t%d\t%d\t%d", updataPara.axisMaxSpeed.x, updataPara.axisMaxSpeed.y,
                 updataPara.axisMaxSpeed.z, updataPara.axisMaxSpeed.e);
        break;
    }
    ShowState(UI_GET_DEV_SPORTS_PARAMETER, strlen(text) + 1, text);
}

static void ShowPidPara(int unused)
{
    (void)unused;
    char text[256] = {0};
    snprintf(text, sizeof(text), "%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f", (double)updataPara.hotendPid.p / 100.0,
             (double)updataPara.hotendPid.i / 100.0, (double)updataPara.hotendPid.d / 100.0,
             (double)updataPara.bedPid.p / 100.0, (double)updataPara.bedPid.i / 100.0,
             (double)updataPara.bedPid.d / 100.0);
    ShowState(UI_GET_TEMP_PID_PARA, strlen(text) + 1, text);
}

static void ShowLevelPoints(int unused)
{
    (void)unused;
    switch (updataPara.levelPointsX) {
    case 3:
        ShowState(UI_GET_AUTO_LEVELING_DATA, 3, "40");
        break;
    case 4:
        ShowState(UI_GET_AUTO_LEVELING_DATA, 3, "41");
        break;
    case 5:
        ShowState(UI_GET_AUTO_LEVELING_DATA, 3, "42");
        break;
    default:
        ShowState(UI_GET_AUTO_LEVELING_DATA, 3, "40");
        break;
    }
}

static void ShowFanFeedback(int unused)
{
    (void)unused;
    char text[256] = {0};
    snprintf(text, sizeof(text), "9%d", updataPara.fanFeedback);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void ShowDevicePrintState(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "0%d", deviceState.printState);
    ShowState(UI_GET_CURRENT_PRINT_STATE, strlen(text) + 1, text);
}

static void ShowTemps(int unused)
{
    (void)unused;
    char text[100] = {0};
    if (systemConfig.model == 1002) {
        snprintf(text, sizeof(text), "%d\t%d\t%d\t%d\t%d\t%d\t%d",
                 (int)((double)deviceState.nozzleTemp[0] / 100.0 + 0.5),
                 (int)((double)deviceState.bedTemp[1] / 100.0 + 0.5),
                 (int)((double)deviceState.nozzleTarget[0] / 100.0 + 0.5),
                 (int)((double)deviceState.bedTarget[1] / 100.0 + 0.5),
                 (int)((double)deviceState.chamberHeaterTemp[0] / 100.0 + 0.5),
                 (int)((double)deviceState.chamberTarget[0] / 100.0 + 0.5),
                 (int)((double)deviceState.chamberTemp[0] / 100.0 + 0.5));
    } else {
        snprintf(text, sizeof(text), "%d\t%d\t%d\t%d\t%d\t%d\t%d",
                 (int)((double)deviceState.nozzleTemp[0] / 100.0 + 0.5),
                 (int)((double)deviceState.bedTemp[0] / 100.0 + 0.5),
                 (int)((double)deviceState.nozzleTarget[0] / 100.0 + 0.5),
                 (int)((double)deviceState.bedTarget[0] / 100.0 + 0.5),
                 (int)((double)deviceState.chamberHeaterTemp[0] / 100.0 + 0.5),
                 (int)((double)deviceState.chamberTarget[0] / 100.0 + 0.5),
                 (int)((double)deviceState.chamberTemp[0] / 100.0 + 0.5));
    }
    ShowState(UI_GET_CUR_HOTEND_BED_TEMP, strlen(text) + 1, text);
}

static void ShowPrintProgress(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "1%d\t%d\t%d\t%d\t%d\t%d", deviceState.printTime, deviceState.remainTime,
             deviceState.printProgress / 100, deviceState.layerCount, deviceState.currentLayer,
             deviceState.filamentUsed);
    ShowState(UI_GET_CURRENT_PRINT_STATE, strlen(text) + 1, text);
}

static void ShowFanSpeeds(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "0%d\t%d\t%d", deviceState.fanPercentage[0], deviceState.fanPercentage[1],
             deviceState.fanPercentage[2]);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowUdiskState(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "4%d", deviceState.udiskMounted[0]);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void ShowFanStates(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "8%d\t%d\t%d\t%d", deviceState.fanSpeed[3], deviceState.fanSpeed[4],
             deviceState.fanSpeed[0], deviceState.fanSpeed[5]);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void ShowCameraState(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "5%d\t%d", deviceState.cameraIsExist[0], deviceState.cameraIsExist[1]);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void ShowQuietMode(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "l%d", deviceState.qmodeFlag);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowPrepareStage(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "16\t%d", deviceState.prepareStage);
    ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
}

static void ShowPrepareStepCount(int unused)
{
    (void)unused;
    if (deviceState.prepareStepCount > 0) {
        logcImpl(1, "Message/ServerMessage.c:1073", "SyncPrepareStep count=%d", deviceState.prepareStepCount);
        char text[12] = {0};
        snprintf(text, sizeof(text), "18\t%d", deviceState.prepareStepCount);
        ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
    } else {
        logcImpl(2, "Message/ServerMessage.c:1078", "[PrepareStep count=0");
    }
}

static void ShowPrepareStepIndex(int unused)
{
    (void)unused;
    int prepareStepIndex = deviceState.prepareStepIndex;
    if (prepareStepIndex > 0) {
        logcImpl(1, "Message/ServerMessage.c:1087", "PrepareStep index=%d, arrayValue=%d", prepareStepIndex,
                 deviceState.prepareStep[prepareStepIndex - 1]);
    } else {
        logcImpl(1, "Message/ServerMessage.c:1089", "PrepareStep index=%d", prepareStepIndex);
    }
    char text[12] = {0};
    snprintf(text, sizeof(text), "19\t%d", prepareStepIndex);
    ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
}

static void ShowLoadMaterialState(int unused)
{
    (void)unused;
    logcImpl(1, "Message/ServerMessage.c:1104", "loadMaterial = %d", deviceState.loadMaterial);
    char text[100] = {0};
    snprintf(text, sizeof(text), "1%d", deviceState.loadMaterial);
    ShowState(UI_SET_IN_AND_OUT_MATERIAL, strlen(text) + 1, text);
}

static void ShowQuitMaterialState(int unused)
{
    (void)unused;
    logcImpl(1, "Message/ServerMessage.c:1118", "quitMaterial = %d", deviceState.quitMaterial);
    char text[100] = {0};
    snprintf(text, sizeof(text), "2%d", deviceState.quitMaterial);
    ShowState(UI_SET_IN_AND_OUT_MATERIAL, strlen(text) + 1, text);
}

static void ShowPowerLossState(int unused)
{
    (void)unused;
    if (systemConfig.selfTestSw != 0) {
        return;
    }
    char text[100] = {0};
    snprintf(text, sizeof(text), "13\t%d\t%s", deviceState.repoPlrStatus, "");
    ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
}

static void ShowKlipperState(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "7%d", deviceState.klipperReady);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void ShowLaserState(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "a%d", deviceState.laserIsExist);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void DisSend366(void)
{
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 366);
    size_t length = 16;
    SendMessageToServer(&frame, length);
}

static void ShowLaserCalibration(int unused)
{
    (void)unused;
    char text[100] = {0};
    switch (deviceState.mqttState) {
    case 4:
        snprintf(text, sizeof(text), "b1");
        break;
    default:
        snprintf(text, sizeof(text), "b0");
        break;
    }
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void ShowScanProgress(int unused)
{
    (void)unused;
    logcImpl(1, "Message/ServerMessage.c:1195", "scanFilePro: sd = %d, udisk = %d", deviceState.scanFileProgress[0],
             deviceState.scanFileProgress[1]);
    char text[100] = {0};
    snprintf(text, sizeof(text), "d%d\t%d", deviceState.scanFileProgress[0], deviceState.scanFileProgress[1]);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void ShowBeltTension(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "f%d\t%d", deviceState.beltCurTension[0], deviceState.beltCurTension[1]);
    logcImpl(1, "Message/ServerMessage.c:1212", "printRunState.beltCurTension[0] : %d", deviceState.beltCurTension[0]);
    logcImpl(1, "Message/ServerMessage.c:1213", "printRunState.beltCurTension[1] : %d", deviceState.beltCurTension[1]);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void ShowCutState(int unused)
{
    (void)unused;
    logcImpl(1, "Message/ServerMessage.c:1224", "cutState = %d", deviceState.cutState);
    char text[100] = {0};
    snprintf(text, sizeof(text), "k%d", deviceState.cutState);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void ShowCutPosition(int unused)
{
    (void)unused;
    logcImpl(1, "Message/ServerMessage.c:1237", "cutPosX = %f", deviceState.cutPosX);
    char text[100] = {0};
    snprintf(text, sizeof(text), "j%f", deviceState.cutPosX);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void LogMaterialDetect(int unused)
{
    (void)unused;
    logcImpl(1, "Message/ServerMessage.c:1250", "report consumables = %d", deviceState.materialDetect);
}

static void ShowPresState(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "l%d", deviceState.presState);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void ShowPresData(int unused)
{
    (void)unused;
    char text[1200] = {0};
    snprintf(text, sizeof(text), "m%s", deviceState.presData);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void ShowAxisRange(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "1%d\t%d\t%d\t%d\t%d\t%d", 0, updataPara.bedSizeX, 0, updataPara.bedSizeY, 0,
             updataPara.bedSizeZ);
    ShowState(UI_GET_XYZ_AXIS_RANGE, strlen(text) + 1, text);
}

static void ShowCfsSwitch(char which)
{
    char text[16] = {0};
    char on = 0;
    logcImpl(
        1, "Message/ServerMessage.c:1304",
        "type : %c, materialBoxConfig: filament_detec %d,             filament_check_on_start %d, filament_auto_refill %d",
        which, cfsSwitches.filamentDetect, cfsSwitches.checkOnStart, cfsSwitches.autoRefill);
    switch (which) {
    case '0':
        on = cfsSwitches.filamentDetect;
        break;
    case '1':
        on = cfsSwitches.checkOnStart;
        break;
    case '2':
        on = cfsSwitches.capacityUpdate;
        break;
    case '3':
        on = cfsSwitches.autoRefill;
        break;
    default:
        break;
    }
    snprintf(text, sizeof(text), "%c%d", which, on);
    ShowState(UI_GET_MATERIAL_BOX_CONFIG, strlen(text) + 1, text);
}

static void ShowBedMeshInfo(int unused)
{
    (void)unused;
    char text[1028] = {0};
    strcat(text, "9");
    int length = strlen(updataPara.bedMesh) < 1024 ? strlen(updataPara.bedMesh) : 1024;
    strncpy(text + 1, updataPara.bedMesh, (unsigned int)length >= 1026 ? 1026 : length);
    ShowState(UI_GET_AUTO_LEVELING_DATA, strlen(text) + 1, text);
}

static void ShowLastZResult(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "i%f", updataPara.lastZResult);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void ShowNozzleSize(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "o%.3f", (double)updataPara.nozzleDiameter / 1000.0);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void LogCutRange(int unused)
{
    (void)unused;
    logcImpl(1, "Message/ServerMessage.c:1369", "check_cut_pos_x; max = %f, min = %f",
             updataPara.box.check_cut_pos_x_max, updataPara.box.check_cut_pos_x_min);
}

static void ShowMotorLock(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "d%d", deviceState.motorReady);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowAutoLevelResult(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "3%d", deviceState.autoLevelProgress);
    ShowResult(UI_SET_LEVELING_CONTROL, strlen(text) + 1, text);
}

static void ShowAutoPidResult(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "6%d", deviceState.autoPidProgress);
    ShowResult(UI_SET_AUTO_PID_PARA, strlen(text) + 1, text);
}

static void ShowPauseState(int unused)
{
    (void)unused;
    logcImpl(1, "Message/ServerMessage.c:1417", "Cur Puase Status = %d", deviceState.pauseStatus);
    char text[100] = {0};
    switch (deviceState.pauseStatus) {
    case 3:
        strcat(text, "06");
        ShowState(UI_GET_CURRENT_PRINT_STATE, strlen(text) + 1, text);
        break;
    case 4:
        strcat(text, "03");
        ShowState(UI_GET_CURRENT_PRINT_STATE, strlen(text) + 1, text);
        break;
    }
}

static void ShowFilamentSensorState(int unused)
{
    (void)unused;
    char text[100] = {0};
    if (updataPara.filamentSensorEnabled == 0) {
        strcat(text, "70");
        ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:1448", "materialStatus_1 = %d, materialStatus_2 = %d",
             deviceState.materialDetector[0], deviceState.materialDetector[1]);
    if (deviceState.materialDetector[0] == 0 && deviceState.materialDetector[1] == 0) {
        strcat(text, "71");
        ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
        return;
    }
    strcat(text, "74");
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

bool IsFilamentMissing(void)
{
    logcImpl(1, "Message/ServerMessage.c:1465", "materialStatus_1 = %d, materialStatus_2 = %d",
             deviceState.materialDetector[0], deviceState.materialDetector[1]);
    bool ret = 0;
    if (deviceState.materialDetector[0] == 0 && deviceState.materialDetector[1] == 0) {
        ret = 0;
    } else {
        ret = 1;
    }
    return ret;
}

static void ShowCrTouchState(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "5%d", deviceState.unused144);
    ShowState(UI_GET_AUTO_LEVELING_DATA, strlen(text) + 1, text);
}

static void ShowNozzlePosition(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "%.3f\t%.3f\t%.3f", (double)deviceState.livePosition.x / 1000.0,
             (double)deviceState.livePosition.y / 1000.0, (double)deviceState.livePosition.z / 1000.0);
    ShowState(UI_GET_CUR_NOZZLE_XYZ_LOCAL, strlen(text) + 1, text);
}

static void FormatPosition(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "%.2f\t%.2f\t%.2f", (double)deviceState.position.x / 1000.0,
             (double)deviceState.position.y / 1000.0, (double)deviceState.position.z / 1000.0);
}

static void ShowHomed(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "%d%d%d", deviceState.homed.x, deviceState.homed.y, deviceState.homed.z);
    ShowState(UI_GET_HOME_AXES_STATE, strlen(text) + 1, text);
}

static void ShowSpeed(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "%d", deviceState.printSpeed);
    ShowState(UI_GET_PRINT_DOUBLE_SPEED, strlen(text) + 1, text);
}

static void ShowFlow(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "%d", deviceState.printFlow);
    ShowState(UI_GET_PRINT_FLOW_PARA, strlen(text) + 1, text);
}

static void FormatKlipperStatus(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "%d", deviceState.klipperStatus);
}

static void LogKlipperPrint(int unused)
{
    (void)unused;
    logcImpl(1, "Message/ServerMessage.c:1574", "klipper print state = %d", deviceState.klipperPrint);
}

static void ShowFault(int unused)
{
    (void)unused;
    if (access(FileManagerGetStopErrorPath(), F_OK) == 0) {
        logcImpl(2, "Message/ServerMessage.c:1586", "Stop pushing popups to the screen\n");
        return;
    }
    char text[2048] = {0};
    snprintf(text, sizeof(text), "%d\t%d\t%s", deviceState.fault.code, deviceState.fault.error,
             deviceState.fault.value);
    ShowState(UI_SET_ERRORCODE_HANDLE, strlen(text) + 1, text);
}

static void StartFullScreen(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "%d", 1);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void StartScreensaver(int unused)
{
    (void)unused;
    char text[100] = {0};
    snprintf(text, sizeof(text), "%d", 2);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void ShowPrintRecord(int unused)
{
    (void)unused;
    char *found = strrchr(printRecord.fileName, '/');
    if (found != NULL) {
        found++;
    }
    char text[1024] = {0};
    snprintf(text, sizeof(text), "15\t%s\t%.2f\t%.2f\t%.2f\t%.2f\t%s\t%s", found,
             (double)(unsigned int)printRecord.startPixel / 100.0, (double)(unsigned int)printRecord.endPixel / 100.0,
             (double)(unsigned int)printRecord.modelHeight / 100.0,
             (double)(unsigned int)printRecord.layerHeight / 100.0, printRecord.photo, printRecord.software);
    ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
}

static void ShowFileListChange(unsigned char local, unsigned char folder, unsigned char changed)
{
    char text[32] = {0};
    snprintf(text, sizeof(text), "1a\t%d\t%d\t%d", local, folder, changed);
    ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
}

static void OnPowerLossFile(MsgFrame *frame)
{
    SendString *request = send_string__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:1666", "unpack failed\n");
        return;
    }
    char path[4096] = {0};
    memcpy(path, request->str.data, request->str.len);
    logcImpl(1, "Message/ServerMessage.c:1672", "Power loss file name = %s\n", path);
    if (request->str.len > 5 && pagesReady && systemConfig.selfTestSw == 0) {
        char *found = strrchr(path, '/');
        if (found != NULL) {
            found++;
            char text[100] = {0};
            snprintf(text, sizeof(text), "13\t%d\t%s", 1, found);
            ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
        } else {
            logcImpl(2, "Message/ServerMessage.c:1683", "Power Off Continue file name fail\n");
        }
    } else if (systemConfig.selfTestSw == 0) {
        char text[100] = {0};
        snprintf(text, sizeof(text), "13\t%d\t%s", 0, "");
        ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
    } else {
        logcImpl(2, "Message/ServerMessage.c:1690", "self_test_sw = %d\n", systemConfig.selfTestSw);
    }
    send_string__free_unpacked(request, NULL);
}

static void OnUpgradeReboot(MsgFrame *frame)
{
    UpgradeRebootSync *request = upgrade_reboot_sync__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:1704", "unpack failed\n");
        return;
    }
    char oldVersion[32] = {0};
    memcpy(oldVersion, request->oldversion.data, request->oldversion.len);
    logcImpl(1, "Message/ServerMessage.c:1711", "state = %d, oldVer = %s\n", request->state, oldVersion);
    if (request->state != 0) {
        logcImpl(1, "Message/ServerMessage.c:1716", "This is a system upgrade restart");
        logcImpl(1, "Message/ServerMessage.c:1717", "------machine model : %d", GetConfig().model);
        char isOlder = 0;
        if (GetConfig().model == 1013) {
            if (strcmp(oldVersion, "1.1.4.14") < 0) {
                isOlder = 1;
            }
        } else if ((GetConfig().model == 1014 || GetConfig().model == 1015 || GetConfig().model == 1017) &&
                   strcmp(oldVersion, "1.1.3.7") < 0) {
            isOlder = 1;
        }
        if (isOlder != 0) {
            ShowNewPrivacyPolicy();
        } else if (GetConfig().selfTestSw == 0) {
            TipsUserGoToLevel();
        }
    }
    upgrade_reboot_sync__free_unpacked(request, NULL);
}

static void OnPrintObjects(MsgFrame *frame)
{
    (void)frame;
    if (printObjectShm.status != 1) {
        printObjectShm = SystemCmdShmOpen("/print_object_sem", "/print_object_shm", 0, 0);
    }
    char text[1048580] = {0};
    strcat(text, "c");
    SystemCmdShmRead(&printObjectShm, &text[1], 1048578);
    if (pagesReady) {
        ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
    }
}

static void OnMaterialBox(MsgFrame *frame)
{
    (void)frame;
    if (materialBoxShm.status != 1) {
        materialBoxShm = SystemCmdShmOpen("/materail_box_sem", "/materail_box_shm", 0, 0);
    }
    char text[1048580] = {0};
    strcat(text, "e");
    SystemCmdShmRead(&materialBoxShm, &text[1], 1048578);
    if (pagesReady) {
        ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
    }
}

static void OnMaintain(MsgFrame *frame)
{
    (void)frame;
    if (maintainShm.status != 1) {
        maintainShm = SystemCmdShmOpen("/dev_maintain_sem", "/dev_maintain_shm", 0, 0);
    }
    char text[1048580] = {0};
    strcat(text, "n");
    SystemCmdShmRead(&maintainShm, &text[1], 1048578);
    if (pagesReady) {
        ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
    }
}

static void OnMaterialInfo(MsgFrame *frame)
{
    MutableTypeData *request = mutable_type_data__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:1824", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:1828", "sync modify material info");
    if (request->has_bytes_v) {
        char text[request->bytes_v.len + 1];
        memset(text, 0, sizeof(text));
        memcpy(text, request->bytes_v.data, request->bytes_v.len);
        logcImpl(1, "Message/ServerMessage.c:1834", "sync modify material info : %s", text);
        ParseMaterialChange(text);
    } else {
        logcImpl(2, "Message/ServerMessage.c:1839", "Error control instruction\n");
    }
    mutable_type_data__free_unpacked(request, NULL);
}

static void ShowLogPacking(int percent)
{
    char text[100] = {0};
    snprintf(text, sizeof(text), "4%d", percent);
    ShowResult(UI_SET_USER_EXPORT_LOG, strlen(text) + 1, text);
}

static void ShowLogCopying(int state, int percent)
{
    int code = 1;
    switch (state) {
    case 2:
        code = 0;
        break;
    case 3:
        code = 1;
        break;
    case 4:
        code = 2;
        break;
    case 5:
        code = 5;
        break;
    case 6:
        code = 3;
        break;
    }
    char text[100] = {0};
    snprintf(text, sizeof(text), "1%d\t%d", code, percent);
    ShowResult(UI_SET_USER_EXPORT_LOG, strlen(text) + 1, text);
}

static void ShowLogUploading(int state, int percent, const char *name)
{
    int code = 0;
    switch (state) {
    case 11:
        code = 0;
        break;
    case 12:
        code = 1;
        break;
    case 13:
        code = 2;
        break;
    case 14:
        code = 5;
        break;
    }
    char text[2048] = {0};
    snprintf(text, sizeof(text), "2%d\t%d\t%s", code, percent, name);
    ShowResult(UI_SET_USER_EXPORT_LOG, strlen(text) + 1, text);
}

static void OnPidResult(MsgFrame *frame)
{
    AutoPidResult *request = auto_pid_result__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:1907", "unpack failed\n");
        return;
    }
    if (request->hotend != NULL) {
        logcImpl(1, "Message/ServerMessage.c:1914", "hotend auto pid result; p = %f, i = %f, d = %f",
                 (double)request->hotend->p / 100.0, (double)request->hotend->i / 100.0,
                 (double)request->hotend->d / 100.0);
    }
    if (request->hotbed != NULL) {
        logcImpl(1, "Message/ServerMessage.c:1919", "hotbed auto pid result; p = %f, i = %f, d = %f",
                 (double)request->hotbed->p / 100.0, (double)request->hotbed->i / 100.0,
                 (double)request->hotbed->d / 100.0);
    }
    auto_pid_result__free_unpacked(request, NULL);
}

static void OnAutoLevelPoint(MsgFrame *frame)
{
    ReportAutoLevelRes *request = report_auto_level_res__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:1933", "unpack failed\n");
        return;
    }
    if (request->has_num && request->has_value) {
        logcImpl(1, "Message/ServerMessage.c:1940", "auto level num = %d, value = %d", request->num, request->value);
        char text[100] = {0};
        snprintf(text, sizeof(text), "8%d\t%.2f", request->num, (double)request->value / 10000.0);
        ShowState(UI_GET_AUTO_LEVELING_DATA, strlen(text) + 1, text);
    }
    report_auto_level_res__free_unpacked(request, NULL);
}

static void ShowLinuxUpgradeProgress(UpgradeInfoList *upgrades)
{
    char text[4096] = {0};
    logcImpl(1, "Message/ServerMessage.c:1957", "check linux upgrade\n");
    size_t count = 0;
    UpgradeInfo **list = NULL;
    if (upgrades->ota != NULL) {
        count = upgrades->n_ota;
        list = upgrades->ota;
    } else if (upgrades->local != NULL) {
        count = upgrades->n_local;
        list = upgrades->local;
    }
    for (int i = 0; (size_t)i < count; i++) {
        UpgradeInfo *upgrade = list[i];
        if (upgrade == NULL) {
            continue;
        }
        if (upgrade->devicetype == 0) {
            logcImpl(1, "Message/ServerMessage.c:1980", "get upgrade state %d, progress = %d", upgrade->state,
                     upgrade->progress);
            int32_t step = upgrade->state - 1;
            if (upgrade->progress > 0) {
                snprintf(text, sizeof(text), "0%d\t%d", step, upgrade->progress);
            } else {
                snprintf(text, sizeof(text), "0%d\t", step);
            }
            ShowState(UI_GET_DEVICE_UPGRADE_INFO, strlen(text) + 1, text);
            break;
        }
    }
}

static void ShowMcuUpgradeProgress(UpgradeInfoList *upgrades)
{
    char text[4096] = {0};
    logcImpl(1, "Message/ServerMessage.c:2001", "check mcu upgrade\n");
    size_t count = 0;
    UpgradeInfo **list = NULL;
    if (upgrades->ota != NULL) {
        count = upgrades->n_ota;
        list = upgrades->ota;
    } else if (upgrades->local != NULL) {
        count = upgrades->n_local;
        list = upgrades->local;
    }
    for (int i = 0; (size_t)i < count; i++) {
        UpgradeInfo *upgrade = list[i];
        if (upgrade == NULL) {
            continue;
        }
        if (upgrade->devicetype == 1) {
            logcImpl(1, "Message/ServerMessage.c:2024", "get upgrade state %d, progress = %d", upgrade->state,
                     upgrade->progress);
            int32_t step = upgrade->state - 1;
            if (upgrade->progress > 0) {
                snprintf(text, sizeof(text), "0%d\t%d", step, upgrade->progress);
            } else {
                snprintf(text, sizeof(text), "0%d\t", step);
            }
            ShowState(UI_GET_DEVICE_UPGRADE_INFO, strlen(text) + 1, text);
            break;
        }
    }
}

static void ShowBoxUpgradeProgress(UpgradeInfoList *upgrades)
{
    char text[4096] = {0};
    logcImpl(1, "Message/ServerMessage.c:2045", "check box upgrade\n");
    size_t count = 0;
    UpgradeInfo **list = NULL;
    if (upgrades->ota != NULL) {
        count = upgrades->n_ota;
        list = upgrades->ota;
    } else if (upgrades->local != NULL) {
        count = upgrades->n_local;
        list = upgrades->local;
    }
    for (int i = 0; (size_t)i < count; i++) {
        UpgradeInfo *upgrade = list[i];
        if (upgrade == NULL) {
            continue;
        }
        if (upgrade->devicetype == 4 || upgrade->devicetype == 5 || upgrade->devicetype == 6 ||
            upgrade->devicetype == 7) {
            logcImpl(1, "Message/ServerMessage.c:2071", "get upgrade state %d, progress = %d", upgrade->state,
                     upgrade->progress);
            int32_t step = upgrade->state - 1;
            if (upgrade->progress > 0) {
                snprintf(text, sizeof(text), "0%d\t%d", step, upgrade->progress);
            } else {
                snprintf(text, sizeof(text), "0%d\t", step);
            }
            ShowState(UI_GET_DEVICE_UPGRADE_INFO, strlen(text) + 1, text);
        }
    }
}

static void OnUpgradeProgress(MsgFrame *frame)
{
    UpgradeInfoList *request = upgrade_info_list__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:2092", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:2096", "sync upgrade state");
    ShowLinuxUpgradeProgress(request);
    ShowMcuUpgradeProgress(request);
    ShowBoxUpgradeProgress(request);
    upgrade_info_list__free_unpacked(request, NULL);
}

static void ShowLogState(int unused)
{
    (void)unused;
    logcImpl(1, "Message/ServerMessage.c:2114", "printRunState, logExportState = %d, logProgress = %d\n",
             deviceState.exportLogState, deviceState.exportLogProgress);
    if (deviceState.exportLogState <= 9) {
        switch (deviceState.exportLogState) {
        case 1:
            ShowLogPacking(deviceState.exportLogProgress);
            break;
        default:
            ShowLogCopying(deviceState.exportLogState, deviceState.exportLogProgress);
            break;
        }
    } else {
        switch (deviceState.exportLogState) {
        case 10:
            ShowLogPacking(deviceState.exportLogProgress);
            break;
        default:
            ShowLogUploading(deviceState.exportLogState, deviceState.exportLogProgress, "");
            break;
        }
    }
}

static void OnServerTest(MsgFrame *frame)
{
    ServerTest *request = server_test__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:2143", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:2147", "dialogue = %s\n", request->dialogue);
    server_test__free_unpacked(request, NULL);
    ServerTest serverTest = SERVER_TEST__INIT;
    serverTest.dialogue = "I am display server!";
    unsigned char packed[8192] = {0};
    size_t len = server_test__pack(&serverTest, packed);
    MsgFrame frame2;
    MSG_FRAME_FILL(frame2, MSG_ORIGIN_DISPLAY_SERVER, 301, packed, len);
    size_t length = len + 16;
    SendMessageToServer(&frame2, length);
}

static void OnSystemConfig(MsgFrame *frame)
{
    (void)frame;
    if (deviceStateShm.status != 1) {
        deviceStateShm = SystemCmdShmOpen("/device_state_sem", "/device_state_shm", 0, 0);
    }
    ShareStatePicture shareStatePicture = {0};
    SystemCmdShmRead(&deviceStateShm, &shareStatePicture, sizeof(shareStatePicture));
    memset(&systemConfig, 0, sizeof(systemConfig));
    memcpy(&systemConfig, &shareStatePicture, 824);
    logcImpl(1, "Message/ServerMessage.c:2181",
             "version; sys = %s, hw = %s, model = %d, str = %s, hw1 = %s, deploy = %d", systemConfig.sysVersion,
             systemConfig.hwVersion, systemConfig.model, systemConfig.modelStr, systemConfig.hw1Version,
             systemConfig.deploySetting);
    if (pagesReady) {
        if (systemConfig.language != lastSystemConfig.language) {
            ShowSystemLanguage(0);
        }
        if (systemConfig.soundSize != lastSystemConfig.soundSize) {
            ShowSoundSize(0);
        }
        if (systemConfig.soundSw != lastSystemConfig.soundSw) {
            ShowSoundSwitch(0);
        }
        if (systemConfig.soundEffect != lastSystemConfig.soundEffect) {
            ShowSoundEffect(0);
        }
        if (systemConfig.lightSw != lastSystemConfig.lightSw) {
            ShowLightSwitch(0);
        }
        if (systemConfig.lightValue != lastSystemConfig.lightValue) {
            ShowLightValue(0);
        }
        if (systemConfig.wifiSw != lastSystemConfig.wifiSw) {
            ShowWifiSwitch(0);
        }
        if (systemConfig.themeMode != lastSystemConfig.themeMode) {
            ShowThemeMode(0);
        }
        if (systemConfig.selfTestSw != lastSystemConfig.selfTestSw) {
            ShowSelfTestSwitch(0);
        }
        if (systemConfig.screensaver != lastSystemConfig.screensaver) {
            ShowScreensaver(0);
        }
        if (systemConfig.screenValue != lastSystemConfig.screenValue) {
            ShowScreenValue(0);
        }
        if (systemConfig.fullScreen != lastSystemConfig.fullScreen) {
            ShowFullScreen(0);
        }
        if (systemConfig.autoPowerOff != lastSystemConfig.autoPowerOff) {
            ShowAutoPowerOff(0);
        }
        if (systemConfig.totalTime != lastSystemConfig.totalTime) {
            ShowDeviceInfo(0);
        }
        if (strcmp(systemConfig.timeZone, lastSystemConfig.timeZone) != 0) {
            ShowTimeZone(0);
        }
        if (systemConfig.serverConfig != lastSystemConfig.serverConfig) {
            ShowServerConfig(0);
        }
        if (systemConfig.factoryTestType != lastSystemConfig.factoryTestType) {
            ShowFactoryTestType(0);
        }
        if (systemConfig.upgradeRemind != lastSystemConfig.upgradeRemind) {
            ShowUpgradeRemind(0);
        }
        if (systemConfig.serverLocal != lastSystemConfig.serverLocal) {
            ShowServerLocal(0);
        }
        if (systemConfig.agreePrivacy != lastSystemConfig.agreePrivacy) {
            ShowAgreePrivacy(0);
        }
        if (strcmp(systemConfig.hostName, lastSystemConfig.hostName) != 0) {
            ShowDeviceInfo(0);
        }
        if (systemConfig.dataCollect != lastSystemConfig.dataCollect) {
            ShowDataCollect(0);
        }
        if (strcmp(systemConfig.deviceName, lastSystemConfig.deviceName) != 0) {
            ShowDeviceInfo(0);
        }
        if (systemConfig.hotbedWaitSw != lastSystemConfig.hotbedWaitSw) {
            ShowHotbedWait(0);
        }
        if (systemConfig.smartLightSw != lastSystemConfig.smartLightSw) {
            ShowSmartLightSwitch(0);
        }
        if (systemConfig.darkUpgradeSw != lastSystemConfig.darkUpgradeSw) {
            ShowDarkUpgradeSwitch(0);
        }
        memcpy(&lastSystemConfig, &shareStatePicture, 824);
    }
}

static bool IsNozzleDiameterChanged(UpdataPara last, UpdataPara now)
{
    if (last.nozzleDiameter != now.nozzleDiameter) {
        return 1;
    }
    return 0;
}

static bool IsCutRangeChanged(UpdataPara last, UpdataPara now)
{
    if (last.box.check_cut_pos_x_max != now.box.check_cut_pos_x_max) {
        return 1;
    }
    if (last.box.check_cut_pos_x_min != now.box.check_cut_pos_x_min) {
        return 1;
    }
    return 0;
}

static void OnUpdataPara(MsgFrame *frame)
{
    (void)frame;
    if (deviceStateShm.status != 1) {
        deviceStateShm = SystemCmdShmOpen("/device_state_sem", "/device_state_shm", 0, 0);
    }
    ShareStatePicture shareStatePicture = {0};
    SystemCmdShmRead(&deviceStateShm, &shareStatePicture, sizeof(shareStatePicture));
    memset(&updataPara, 0, sizeof(updataPara));
    memcpy(&updataPara, &shareStatePicture.updataPara, 21512);
    if (pagesReady) {
        if (updataPara.powerLossSwitch != lastUpdataPara.powerLossSwitch) {
            ShowPowerLossSwitch(0);
        }
        if (updataPara.filamentSensorEnabled != lastUpdataPara.filamentSensorEnabled) {
            ShowFilamentSensorState(0);
        }
        if (updataPara.hotendPid.p != lastUpdataPara.hotendPid.p ||
            updataPara.hotendPid.i != lastUpdataPara.hotendPid.i ||
            updataPara.hotendPid.d != lastUpdataPara.hotendPid.d || updataPara.bedPid.p != lastUpdataPara.bedPid.p ||
            updataPara.bedPid.i != lastUpdataPara.bedPid.i || updataPara.bedPid.d != lastUpdataPara.bedPid.d) {
            ShowPidPara(0);
        }
        if (updataPara.homingOrigin.x != lastUpdataPara.homingOrigin.x ||
            updataPara.homingOrigin.y != lastUpdataPara.homingOrigin.y ||
            updataPara.homingOrigin.z != lastUpdataPara.homingOrigin.z ||
            updataPara.homingOrigin.e != lastUpdataPara.homingOrigin.e) {
            ShowHomingOrigin(0);
        }
        if (updataPara.axisOffset.x != lastUpdataPara.axisOffset.x ||
            updataPara.axisOffset.y != lastUpdataPara.axisOffset.y ||
            updataPara.axisOffset.z != lastUpdataPara.axisOffset.z ||
            updataPara.axisOffset.e != lastUpdataPara.axisOffset.e) {
            ShowZAxisOffset(0);
        }
        if (updataPara.stepValue.x != lastUpdataPara.stepValue.x ||
            updataPara.stepValue.y != lastUpdataPara.stepValue.y ||
            updataPara.stepValue.z != lastUpdataPara.stepValue.z ||
            updataPara.stepValue.e != lastUpdataPara.stepValue.e) {
            ShowMotionPara(1);
        }
        if (updataPara.axisMaxAccel.x != lastUpdataPara.axisMaxAccel.x ||
            updataPara.axisMaxAccel.y != lastUpdataPara.axisMaxAccel.y ||
            updataPara.axisMaxAccel.z != lastUpdataPara.axisMaxAccel.z ||
            updataPara.axisMaxAccel.e != lastUpdataPara.axisMaxAccel.e) {
            ShowMotionPara(2);
        }
        if (updataPara.axisMaxSpeed.x != lastUpdataPara.axisMaxSpeed.x ||
            updataPara.axisMaxSpeed.y != lastUpdataPara.axisMaxSpeed.y ||
            updataPara.axisMaxSpeed.z != lastUpdataPara.axisMaxSpeed.z ||
            updataPara.axisMaxSpeed.e != lastUpdataPara.axisMaxSpeed.e) {
            ShowMotionPara(4);
        }
        if (updataPara.axisMaxJerk.x != lastUpdataPara.axisMaxJerk.x ||
            updataPara.axisMaxJerk.y != lastUpdataPara.axisMaxJerk.y ||
            updataPara.axisMaxJerk.z != lastUpdataPara.axisMaxJerk.z ||
            updataPara.axisMaxJerk.e != lastUpdataPara.axisMaxJerk.e) {
            ShowMotionPara(3);
        }
        if (updataPara.levelPointsX != lastUpdataPara.levelPointsX ||
            updataPara.levelPointsY != lastUpdataPara.levelPointsY) {
            ShowLevelPoints(0);
        }
        if (updataPara.fanFeedback != lastUpdataPara.fanFeedback) {
            ShowFanFeedback(0);
        }
        if (updataPara.stepperXMin != lastUpdataPara.stepperXMin ||
            updataPara.stepperYMin != lastUpdataPara.stepperYMin ||
            updataPara.stepperZMin != lastUpdataPara.stepperZMin ||
            updataPara.stepperXMax != lastUpdataPara.stepperXMax ||
            updataPara.stepperYMax != lastUpdataPara.stepperYMax ||
            updataPara.stepperZMax != lastUpdataPara.stepperZMax) {
            ShowAxisRange(0);
        }
        if (strcmp(updataPara.bedMesh, lastUpdataPara.bedMesh) != 0) {
            ShowBedMeshInfo(0);
        }
        if (updataPara.lastZResult != lastUpdataPara.lastZResult) {
            ShowLastZResult(0);
        }
        if (IsNozzleDiameterChanged(lastUpdataPara, updataPara)) {
            ShowNozzleSize(0);
        }
        if (IsCutRangeChanged(lastUpdataPara, updataPara)) {
            LogCutRange(0);
        }
        memcpy(&lastUpdataPara, &shareStatePicture.updataPara, 21512);
    }
}

bool LogTemps(DeviceState state)
{
    char nozzle[256] = {0};
    for (int i = 0; i <= 2; i++) {
        snprintf(&nozzle[strlen(nozzle)], sizeof(nozzle) - strlen(nozzle), "%d=%d, ", i, state.nozzleTemp[i]);
    }
    logcImpl(1, "Message/ServerMessage.c:2377", "[Heartbeat] nuzzle: %s", nozzle);
    char bed[512] = {0};
    for (int i = 0; i <= 4; i++) {
        snprintf(&bed[strlen(bed)], sizeof(bed) - strlen(bed), "%d=%d, ", i, state.bedTemp[i]);
    }
    logcImpl(1, "Message/ServerMessage.c:2383", "[Heartbeat] hotbed: %s\n", bed);
    char chamber[256] = {0};
    for (int i = 0; i <= 1; i++) {
        snprintf(&chamber[strlen(chamber)], sizeof(chamber) - strlen(chamber), "%d=%d, ", i,
                 state.chamberHeaterTemp[i]);
    }
    logcImpl(1, "Message/ServerMessage.c:2389", "[Heartbeat] chamber: %s\n", chamber);
    return 0;
}

bool LogHeaterPower(DeviceState state)
{
    char nozzle[256] = {0};
    for (int i = 0; i <= 2; i++) {
        snprintf(&nozzle[strlen(nozzle)], sizeof(nozzle) - strlen(nozzle), "%d=%d, ", i, state.nozzlePower[i]);
    }
    logcImpl(1, "Message/ServerMessage.c:2405", "[Heartbeat] nuzzle power: %s", nozzle);
    char bed[512] = {0};
    for (int i = 0; i <= 4; i++) {
        snprintf(&bed[strlen(bed)], sizeof(bed) - strlen(bed), "%d=%d, ", i, state.bedPower[i]);
    }
    logcImpl(1, "Message/ServerMessage.c:2411", "[Heartbeat] hotbed power: %s", bed);
    char chamber[512] = {0};
    for (int i = 0; i <= 1; i++) {
        snprintf(&chamber[strlen(chamber)], sizeof(chamber) - strlen(chamber), "%d=%d, ", i, state.chamberPower[i]);
    }
    logcImpl(1, "Message/ServerMessage.c:2417", "[Heartbeat] chamber power: %s", chamber);
    return 0;
}

static bool IsFanSpeedChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i <= 5; i++) {
        if (last.fanPercentage[i] != now.fanPercentage[i]) {
            return 1;
        }
    }
    return 0;
}

static bool IsUdiskChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i <= 1; i++) {
        if (last.udiskMounted[i] != now.udiskMounted[i]) {
            return 1;
        }
    }
    return 0;
}

static bool IsFanStateChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i <= 5; i++) {
        if (last.fanSpeed[i] != now.fanSpeed[i]) {
            return 1;
        }
    }
    return 0;
}

static bool IsCameraChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i <= 1; i++) {
        if (last.cameraIsExist[i] != now.cameraIsExist[i]) {
            return 1;
        }
    }
    return 0;
}

static bool IsFaultChanged(DeviceState last, DeviceState now)
{
    if (last.fault.code != now.fault.code) {
        return 1;
    }
    if (last.fault.error != now.fault.error) {
        return 1;
    }
    if (strcmp(last.fault.msg, now.fault.msg) != 0) {
        return 1;
    }
    if (strcmp(last.fault.value, now.fault.value) != 0) {
        return 1;
    }
    return 0;
}

static bool IsMaterialDetectorChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i <= 1; i++) {
        if (last.materialDetector[i] != now.materialDetector[i]) {
            return 1;
        }
    }
    return 0;
}

static bool IsScanProgressChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i <= 1; i++) {
        if (last.scanFileProgress[i] != now.scanFileProgress[i]) {
            return 1;
        }
    }
    return 0;
}

static bool IsBeltTensionChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i <= 1; i++) {
        if (last.beltCurTension[i] != now.beltCurTension[i]) {
            return 1;
        }
    }
    return 0;
}

static bool Is145cChanged(DeviceState last, DeviceState now)
{
    if (last.presState != now.presState) {
        return 1;
    }
    if (strcmp(last.presData, now.presData) != 0) {
        return 1;
    }
    return 0;
}

static bool IsGcodeButtonChanged(DeviceState last, DeviceState now)
{
    for (int i = 0; i <= 1; i++) {
        if (last.zEndstopPin[i] != now.zEndstopPin[i]) {
            return 1;
        }
    }
    return 0;
}

static void OnDeviceState(MsgFrame *frame)
{
    (void)frame;
    if (deviceStateShm.status != 1) {
        deviceStateShm = SystemCmdShmOpen("/device_state_sem", "/device_state_shm", 0, 0);
    }
    ShareStatePicture shareStatePicture = {0};
    SystemCmdShmRead(&deviceStateShm, &shareStatePicture, sizeof(shareStatePicture));
    memset(&deviceState, 0, sizeof(deviceState));
    memcpy(&deviceState, &shareStatePicture.deviceState, 6264);
    if (pagesReady) {
        EndBootAnimation(deviceState);
        DisInitiativeSyncUpgradeReboot();
        ShowTemps(0);
        if (deviceState.printState != lastDeviceState.printState) {
            ShowDevicePrintState(0);
        }
        if (IsFanSpeedChanged(lastDeviceState, deviceState)) {
            ShowFanSpeeds(0);
        }
        if (deviceState.motorReady != lastDeviceState.motorReady) {
            ShowMotorLock(0);
        }
        if (deviceState.printProgress / 100 != lastDeviceState.printProgress / 100 ||
            deviceState.currentLayer != lastDeviceState.currentLayer ||
            deviceState.layerCount != lastDeviceState.layerCount ||
            deviceState.printTime / 60 != lastDeviceState.printTime / 60) {
            ShowPrintProgress(0);
        }
        if (deviceState.autoLevelProgress != lastDeviceState.autoLevelProgress) {
            ShowAutoLevelResult(0);
        }
        if (deviceState.autoPidProgress != lastDeviceState.autoPidProgress) {
            ShowAutoPidResult(0);
        }
        if (deviceState.unused144 != lastDeviceState.unused144) {
            ShowCrTouchState(0);
        }
        if (IsFaultChanged(lastDeviceState, deviceState)) {
            ShowFault(0);
        }
        if (deviceState.pauseStatus != lastDeviceState.pauseStatus) {
            ShowPauseState(0);
        }
        if (IsMaterialDetectorChanged(lastDeviceState, deviceState)) {
            ShowFilamentSensorState(0);
        }
        if (deviceState.livePosition.x != lastDeviceState.livePosition.x ||
            deviceState.livePosition.y != lastDeviceState.livePosition.y ||
            deviceState.livePosition.z != lastDeviceState.livePosition.z ||
            deviceState.livePosition.e != lastDeviceState.livePosition.e) {
            ShowNozzlePosition(0);
        }
        if (deviceState.position.x != lastDeviceState.position.x ||
            deviceState.position.y != lastDeviceState.position.y ||
            deviceState.position.z != lastDeviceState.position.z ||
            deviceState.position.e != lastDeviceState.position.e) {
            FormatPosition(0);
        }
        if (deviceState.homed.x != lastDeviceState.homed.x || deviceState.homed.y != lastDeviceState.homed.y ||
            deviceState.homed.z != lastDeviceState.homed.z || deviceState.homed.e != lastDeviceState.homed.e) {
            ShowHomed(0);
        }
        if (deviceState.printSpeed != lastDeviceState.printSpeed) {
            ShowSpeed(0);
        }
        if (deviceState.printFlow != lastDeviceState.printFlow) {
            ShowFlow(0);
        }
        if (deviceState.klipperStatus != lastDeviceState.klipperStatus) {
            FormatKlipperStatus(0);
        }
        if (deviceState.klipperPrint != lastDeviceState.klipperPrint) {
            LogKlipperPrint(0);
        }
        if (IsUdiskChanged(lastDeviceState, deviceState)) {
            ShowUdiskState(0);
            StopLogPacking();
            WatchUdisk();
        }
        if (IsFanStateChanged(lastDeviceState, deviceState)) {
            ShowFanStates(0);
        }
        if (IsCameraChanged(lastDeviceState, deviceState)) {
            ShowCameraState(0);
        }
        if (deviceState.qmodeFlag != lastDeviceState.qmodeFlag) {
            ShowQuietMode(0);
        }
        if (deviceState.prepareStage != lastDeviceState.prepareStage) {
            ShowPrepareStage(0);
        }
        if (deviceState.prepareStepCount != lastDeviceState.prepareStepCount) {
            ShowPrepareStepCount(0);
        }
        if (deviceState.prepareStepIndex != lastDeviceState.prepareStepIndex) {
            ShowPrepareStepIndex(0);
        }
        if (deviceState.loadMaterial != lastDeviceState.loadMaterial) {
            ShowLoadMaterialState(0);
        }
        if (deviceState.quitMaterial != lastDeviceState.quitMaterial) {
            ShowQuitMaterialState(0);
        }
        if (deviceState.repoPlrStatus != lastDeviceState.repoPlrStatus) {
            ShowPowerLossState(0);
        }
        if (deviceState.klipperReady != lastDeviceState.klipperReady) {
            ShowKlipperState(0);
        }
        if (deviceState.laserIsExist != lastDeviceState.laserIsExist) {
            ShowLaserState(0);
        }
        if (deviceState.mqttState != lastDeviceState.mqttState) {
            ShowLaserCalibration(0);
        }
        if (deviceState.exportLogProgress != lastDeviceState.exportLogProgress ||
            deviceState.exportLogState != lastDeviceState.exportLogState) {
            ShowLogState(0);
        }
        if (IsScanProgressChanged(lastDeviceState, deviceState)) {
            ShowScanProgress(0);
        }
        if (IsBeltTensionChanged(lastDeviceState, deviceState)) {
            ShowBeltTension(0);
        }
        if (deviceState.cutState != lastDeviceState.cutState) {
            ShowCutPosition(0);
            ShowCutState(0);
        }
        if (deviceState.cutPosX != lastDeviceState.cutPosX) {
            ShowCutPosition(0);
        }
        if (deviceState.materialDetect != lastDeviceState.materialDetect) {
            LogMaterialDetect(0);
        }
        if (Is145cChanged(lastDeviceState, deviceState)) {
            ShowPresData(0);
            ShowPresState(0);
        }
        if (IsGcodeButtonChanged(lastDeviceState, deviceState)) {
            logcImpl(1, "Message/ServerMessage.c:2715", "gcode_button z1 = %d", deviceState.zEndstopPin[0]);
            logcImpl(1, "Message/ServerMessage.c:2716", "gcode_button z2 = %d", deviceState.zEndstopPin[1]);
        }
        if (deviceState.bedSteadyRemainTime != lastDeviceState.bedSteadyRemainTime) {
            logcImpl(1, "Message/ServerMessage.c:2719", "bedSteadyRemainTime = %d", deviceState.bedSteadyRemainTime);
        }
        memcpy(&lastDeviceState, &shareStatePicture.deviceState, 6264);
    }
}

static void OnPrintWork(MsgFrame *frame)
{
    PrintWorkInfo *request = print_work_info__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:2737", "unpack failed\n");
        return;
    }
    printRecord.id = request->id;
    bzero(printRecord.fileName, sizeof(printRecord.fileName));
    memcpy(printRecord.fileName, request->filename.data, request->filename.len);
    printRecord.id = request->id;
    logcImpl(1, "Message/ServerMessage.c:2748", "print work start id = %d, file name = %s", printRecord.id,
             printRecord.fileName);
    printRecord.fileSize = request->size;
    printRecord.createTime = request->ctime;
    printRecord.startTime = request->starttime;
    printRecord.totalTime = request->totaltime;
    printRecord.consumables = request->consumables;
    printRecord.startWay = request->startway;
    logcImpl(
        1, "Message/ServerMessage.c:2775",
        "print work file size = %d, create time = %d, start time = %d,             total time = %d, consumables = %d, start way = %d",
        printRecord.fileSize, printRecord.createTime, printRecord.startTime, printRecord.totalTime,
        printRecord.consumables, printRecord.startWay);
    bzero(printRecord.thumbnail, sizeof(printRecord.thumbnail));
    memcpy(printRecord.thumbnail, request->thumbnail.data, request->thumbnail.len);
    logcImpl(1, "Message/ServerMessage.c:2780", "print work file thumbnail = %s", printRecord.thumbnail);
    bzero(printRecord.photo, sizeof(printRecord.photo));
    memcpy(printRecord.photo, request->photo.data, request->photo.len);
    logcImpl(1, "Message/ServerMessage.c:2785", "print work file photo = %s", printRecord.photo);
    printRecord.startPixel = request->startpixel;
    printRecord.endPixel = request->endpixel;
    printRecord.modelHeight = request->modelheight;
    printRecord.layerHeight = request->layerheight;
    bzero(printRecord.software, sizeof(printRecord.software));
    memcpy(printRecord.software, request->software.data, request->software.len);
    logcImpl(
        1, "Message/ServerMessage.c:2809",
        "print work file photo start pixel = %d, end pixel = %d, model height = %d,             layer height = %d, software = %s",
        printRecord.startPixel, printRecord.endPixel, printRecord.modelHeight, printRecord.layerHeight,
        printRecord.software);
    bzero(printRecord.cloudTaskId, sizeof(printRecord.cloudTaskId));
    if (request->printid.len != 0 && request->printid.data != NULL) {
        size_t length = request->printid.len;
        if (length > 255) {
            length = 255;
        }
        memcpy(printRecord.cloudTaskId, request->printid.data, length);
        printRecord.cloudTaskId[length] = 0;
    }
    bzero(printRecord.gcodeId, sizeof(printRecord.gcodeId));
    if (request->has_gcodeprintid && request->gcodeprintid.len != 0 && request->gcodeprintid.data != NULL) {
        size_t length = request->gcodeprintid.len;
        if (length > 255) {
            length = 255;
        }
        memcpy(printRecord.gcodeId, request->gcodeprintid.data, length);
        printRecord.gcodeId[length] = 0;
    }
    print_work_info__free_unpacked(request, NULL);
    if (pagesReady) {
        ShowPrintRecord(0);
    }
}

static void OnFileCopyProgress(MsgFrame *frame)
{
    SendString *request = send_string__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:2848", "unpack failed\n");
        return;
    }
    char percent[16] = {0};
    memcpy(percent, request->str.data, request->str.len);
    logcImpl(1, "Message/ServerMessage.c:2853", "File copy progress = %s\n", percent);
    char text[100] = {0};
    snprintf(text, sizeof(text), "12\t%s", percent);
    ShowResult(UI_SET_START_PRINT_FILE, strlen(text) + 1, text);
}

static void OnGcodeList(MsgFrame *frame)
{
    LocalGcodeInfo *request = local_gcode_info__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:2869", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:2873", "get gcode file result = %d", request->result);
    char text[100] = {0};
    if (request->result != 0) {
        snprintf(text, sizeof(text), "10\t%d", request->sum);
    } else {
        snprintf(text, sizeof(text), "10\t%d", 0);
    }
    ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
    local_gcode_info__free_unpacked(request, NULL);
}

static void OnGcodeImage(MsgFrame *frame)
{
    LocalGcodeInfo *request = local_gcode_info__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:2891", "unpack failed\n");
        return;
    }
    uint32_t imageResult = request->result;
    char path[256] = {0};
    memcpy(path, request->cachepath.data, request->cachepath.len);
    int rangeStart = request->optstart;
    int end = request->optend;
    local_gcode_info__free_unpacked(request, NULL);
    logcImpl(1, "Message/ServerMessage.c:2904", "get gcode image result = %d", imageResult);
    if (imageResult != 0) {
        logcImpl(1, "Message/ServerMessage.c:2907", "file id range start = %d, end = %d", rangeStart, end);
        int size = (end - rangeStart + 1) * 500;
        char text[size];
        memset(text, 0, size);
        strcat(text, "11\t");
        logcImpl(1, "Message/ServerMessage.c:2914", "filePath = %s", path);
        if (access(path, F_OK) != 0) {
            logcImpl(2, "Message/ServerMessage.c:2916", "gcode info file does not exist\n");
            return;
        }
        FILE *file = fopen(path, "r");
        if (file == NULL) {
            logcImpl(3, "Message/ServerMessage.c:2923", "open %s error", path);
            return;
        }
        int lineSize = 1024;
        char line[lineSize];
        memset(line, 0, lineSize);
        while (fgets(line, lineSize, file) != NULL) {
            logcImpl(1, "Message/ServerMessage.c:2933", "json info = %s", line);
            struct json_object *root = json_tokener_parse(line);
            memset(line, 0, lineSize);
            if (root == NULL || !json_object_is_type(root, json_type_object)) {
                logcImpl(2, "Message/ServerMessage.c:2939", "get file info obj fail\n");
                if (root != NULL) {
                    json_object_put(root);
                }
                continue;
            }
            struct json_object *field = json_object_object_get(root, "fileId");
            if (field == NULL || !json_object_is_type(field, json_type_int)) {
                logcImpl(2, "Message/ServerMessage.c:2947", "get file id obj fail\n");
                json_object_put(root);
                continue;
            }
            int id = json_object_get_int(field);
            if (id >= rangeStart) {
                field = json_object_object_get(root, "fileName");
                if (field != NULL && json_object_is_type(field, json_type_string)) {
                    const char *name = json_object_get_string(field);
                    if (name != NULL) {
                        if (strrchr(name, '/') != NULL) {
                            name = &strrchr(name, '/')[1];
                        }
                        strcat(text, name);
                    } else {
                        logcImpl(2, "Message/ServerMessage.c:2965", "get file name string fail\n");
                    }
                } else {
                    logcImpl(2, "Message/ServerMessage.c:2967", "get file name obj fail\n");
                }
                strcat(text, ":");
                field = json_object_object_get(root, "thumbnail");
                if (field != NULL && json_object_is_type(field, json_type_string)) {
                    const char *picture = json_object_get_string(field);
                    if (picture != NULL) {
                        strcat(text, picture);
                    } else {
                        logcImpl(2, "Message/ServerMessage.c:2976", "get thumbnail string fail\n");
                    }
                } else {
                    logcImpl(2, "Message/ServerMessage.c:2978", "get thumbnail obj fail\n");
                }
                strcat(text, ":");
                field = json_object_object_get(root, "timeCost");
                if (field != NULL && json_object_is_type(field, json_type_int)) {
                    sprintf(&text[strlen(text)], "%d", json_object_get_int(field));
                } else {
                    logcImpl(2, "Message/ServerMessage.c:2987", "get timeCost obj fail\n");
                }
                strcat(text, ":");
                struct json_object *filamentWeight = json_object_object_get(root, "filamentWeight");
                if (filamentWeight != NULL && json_object_is_type(filamentWeight, json_type_string)) {
                    if (*json_object_get_string(filamentWeight) != 0) {
                        char weights[json_object_get_string_len(filamentWeight) + 1];
                        memset(weights, 0, json_object_get_string_len(filamentWeight) + 1);
                        strcpy(weights, json_object_get_string(filamentWeight));
                        float weight = SumFilamentWeights(weights);
                        int grams = (int)weight;
                        if (weight - (float)grams >= 0.5f) {
                            grams++;
                        }
                        sprintf(&text[strlen(text)], "%d", grams);
                    } else {
                        field = json_object_object_get(root, "consumables");
                        if (field != NULL && json_object_is_type(field, json_type_int)) {
                            float length = (float)json_object_get_int(field) / 10.0f;
                            int grams = FilamentGrams(length);
                            sprintf(&text[strlen(text)], "%d", grams);
                        } else {
                            logcImpl(2, "Message/ServerMessage.c:3015", "get consumables obj fail\n");
                        }
                    }
                } else {
                    field = json_object_object_get(root, "consumables");
                    if (field != NULL && json_object_is_type(field, json_type_int)) {
                        float length = (float)json_object_get_int(field) / 10.0f;
                        int grams = FilamentGrams(length);
                        sprintf(&text[strlen(text)], "%d", grams);
                    } else {
                        logcImpl(2, "Message/ServerMessage.c:3027", "get consumables obj fail\n");
                    }
                }
                strcat(text, ":");
                field = json_object_object_get(root, "floorHeight");
                if (field != NULL && json_object_is_type(field, json_type_int)) {
                    sprintf(&text[strlen(text)], "%.2f", (double)json_object_get_int(field) / 100.0);
                } else {
                    logcImpl(2, "Message/ServerMessage.c:3037", "get floorHeight obj fail\n");
                }
                strcat(text, ":");
                field = json_object_object_get(root, "modelX");
                if (field != NULL && json_object_is_type(field, json_type_int)) {
                    sprintf(&text[strlen(text)], "%.2f", (double)json_object_get_int(field) / 100.0);
                } else {
                    logcImpl(2, "Message/ServerMessage.c:3046", "get modelX obj fail\n");
                }
                strcat(text, "x");
                field = json_object_object_get(root, "modelY");
                if (field != NULL && json_object_is_type(field, json_type_int)) {
                    sprintf(&text[strlen(text)], "%.2f", (double)json_object_get_int(field) / 100.0);
                } else {
                    logcImpl(2, "Message/ServerMessage.c:3054", "get modelY obj fail\n");
                }
                strcat(text, "x");
                field = json_object_object_get(root, "modelZ");
                if (field != NULL && json_object_is_type(field, json_type_int)) {
                    sprintf(&text[strlen(text)], "%.2f", (double)json_object_get_int(field) / 100.0);
                } else {
                    logcImpl(2, "Message/ServerMessage.c:3062", "get modelZ obj fail\n");
                }
                strcat(text, ":");
                field = json_object_object_get(root, "type");
                if (field != NULL && json_object_is_type(field, json_type_int)) {
                    if (json_object_get_int(field) == 2) {
                        strcat(text, "0");
                    } else if (json_object_get_int(field) == 3) {
                        strcat(text, "2");
                    } else {
                        strcat(text, "1");
                    }
                }
                field = json_object_object_get(root, "fileSize");
                if (field != NULL && json_object_is_type(field, json_type_int)) {
                    sprintf(&text[strlen(text)], "%d", json_object_get_int(field));
                } else {
                    logcImpl(2, "Message/ServerMessage.c:3083", "get fileSize obj fail\n");
                }
                strcat(text, ":");
                field = json_object_object_get(root, "cTime");
                if (field != NULL && json_object_is_type(field, json_type_int)) {
                    sprintf(&text[strlen(text)], "%d", json_object_get_int(field));
                } else {
                    logcImpl(2, "Message/ServerMessage.c:3092", "get cTime obj fail\n");
                }
                strcat(text, ":");
                field = json_object_object_get(root, "material");
                if (field != NULL && json_object_is_type(field, json_type_string)) {
                    const char *material = json_object_get_string(field);
                    if (material != NULL) {
                        strcat(text, material);
                    } else {
                        logcImpl(2, "Message/ServerMessage.c:3101", "get material string fail\n");
                    }
                } else {
                    logcImpl(2, "Message/ServerMessage.c:3103", "get material obj fail\n");
                }
                strcat(text, ":");
                field = json_object_object_get(root, "nozzleTemp");
                if (field != NULL && json_object_is_type(field, json_type_int)) {
                    sprintf(&text[strlen(text)], "%d", json_object_get_int(field) / 100);
                } else {
                    logcImpl(2, "Message/ServerMessage.c:3112", "get nozzleTemp obj fail\n");
                }
                strcat(text, ":");
                field = json_object_object_get(root, "bedTemp");
                if (field != NULL && json_object_is_type(field, json_type_int)) {
                    sprintf(&text[strlen(text)], "%d", json_object_get_int(field) / 100);
                } else {
                    logcImpl(2, "Message/ServerMessage.c:3121", "get bedTemp obj fail\n");
                }
                strcat(text, ":");
                field = json_object_object_get(root, "fileCheckResult");
                if (field != NULL && json_object_is_type(field, json_type_int)) {
                    sprintf(&text[strlen(text)], "%d", json_object_get_int(field));
                } else {
                    logcImpl(2, "Message/ServerMessage.c:3129", "get file check result obj fail\n");
                }
                strcat(text, ":");
                strcat(text, "\t");
            }
            json_object_put(root);
            if (id == end) {
                text[strlen(text) - 1] = 0;
                logcImpl(1, "Message/ServerMessage.c:3139", "sendImageBuf = \n%s", text);
                break;
            }
        }
        fclose(file);
        ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
    }
}

static void OnGcodePhoto(MsgFrame *frame)
{
    LocalGcodeInfo *request = local_gcode_info__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:3159", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:3163", "get gcode photo result = %d", request->result);
    char text[256] = {0};
    if (request->result != 0) {
        snprintf(text, sizeof(text), "12\t%.2f\t%.2f\t%.2f\t%.2f\t%s",
                 (double)(unsigned int)request->startpixel / 100.0, (double)(unsigned int)request->endpixel / 100.0,
                 (double)(unsigned int)request->modelheight / 100.0, (double)(unsigned int)request->layerheight / 100.0,
                 (char *)request->photopath.data);
        ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
    } else {
        snprintf(text, sizeof(text), "12");
        ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
    }
    local_gcode_info__free_unpacked(request, NULL);
}

static void OnNozzlePosition(MsgFrame *frame)
{
    AxisPositionInfo *request = axis_position_info__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:3191", "unpack failed\n");
        return;
    }
    char text[100] = {0};
    snprintf(text, sizeof(text), "%.2f\t%.2f\t%.2f", (double)request->x / 100.0, (double)request->y / 100.0,
             (double)request->z / 100.0);
    ShowState(UI_GET_CUR_NOZZLE_XYZ_LOCAL, strlen(text) + 1, text);
    axis_position_info__free_unpacked(request, NULL);
}

static void OnMaterialPrefer(MsgFrame *frame)
{
    MaterialPreferList *request = material_prefer_list__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:3211", "unpack failed\n");
        return;
    }
    for (int i = 0; (size_t)i < request->n_list; i++) {
        char text[100] = {0};
        snprintf(text, sizeof(text), "%d%d\t%d", request->list[i]->id - 1, request->list[i]->hotendtemp,
                 request->list[i]->bedtemp);
        ShowState(UI_GET_PLA_ABS_WARM_UP_TEMP, strlen(text) + 1, text);
    }
    material_prefer_list__free_unpacked(request, NULL);
}

static void OnAutoPidPrefer(MsgFrame *frame)
{
    TempAutoPidPreferList *request = temp_auto_pid_prefer_list__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:3235", "unpack failed\n");
        return;
    }
    for (int i = 0; (size_t)i < request->n_list; i++) {
        char text[100] = {0};
        snprintf(text, sizeof(text), "%d%d\t%d", request->list[i]->id - 1, request->list[i]->temp,
                 request->list[i]->time);
        ShowState(UI_GET_AUTO_PID_PARA, strlen(text) + 1, text);
    }
    temp_auto_pid_prefer_list__free_unpacked(request, NULL);
}

static void ShowHistoryCount(int unused)
{
    (void)unused;
    int count = 0;
    if (access(FileManagerGetPrintHistoryRecordPath(), F_OK) == 0) {
        struct json_object *root = json_object_from_file(FileManagerGetPrintHistoryRecordPath());
        if (root != NULL) {
            struct json_object *list = json_object_object_get(root, "list");
            count = json_object_array_length(list);
            json_object_put(root);
        } else {
            logcImpl(2, "Message/ServerMessage.c:3266", "read json object fail\n");
        }
    } else {
        logcImpl(1, "Message/ServerMessage.c:3268", "no history record\n");
    }
    logcImpl(1, "Message/ServerMessage.c:3270", "history record sum = %d", count);
    char text[100] = {0};
    snprintf(text, sizeof(text), "20\t%d", count);
    ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
}

static void ShowHistory(unsigned int first, unsigned int last)
{
    logcImpl(1, "Message/ServerMessage.c:3283", "get history record from file");
    int size = (last - first + 1) * 1024;
    char text[size];
    bzero(text, sizeof(text));
    strcat(text, "21\t");
    if (access(FileManagerGetPrintHistoryRecordPath(), F_OK) == 0) {
        struct json_object *root = json_object_from_file(FileManagerGetPrintHistoryRecordPath());
        if (root != NULL) {
            struct json_object *list = json_object_object_get(root, "list");
            int count = json_object_array_length(list);
            logcImpl(1, "Message/ServerMessage.c:3297", "recordSize = %d", count);
            int end = last < (size_t)count ? last : (size_t)count;
            for (int i = first - 1; i < end; i++) {
                struct json_object *item = json_object_array_get_idx(list, i);
                const char *filename = json_object_get_string(json_object_object_get(item, "filename"));
                char *found = strrchr(filename, '/');
                if (found != NULL) {
                    strcat(text, &found[1]);
                } else {
                    strcat(text, filename);
                }
                strcat(text, ":");
                const char *thumbnail = json_object_get_string(json_object_object_get(item, "thumbnail"));
                strcat(text, thumbnail);
                strcat(text, ":");
                int starttime = json_object_get_int(json_object_object_get(item, "starttime"));
                char start[32] = {0};
                snprintf(start, sizeof(start), "%d", starttime);
                strcat(text, start);
                strcat(text, ":");
                int usagetime = json_object_get_int(json_object_object_get(item, "usagetime"));
                char usage[32] = {0};
                snprintf(usage, sizeof(usage), "%d", usagetime);
                strcat(text, usage);
                strcat(text, ":");
                int printfinish = json_object_get_int(json_object_object_get(item, "printfinish"));
                if (printfinish != 0) {
                    strcat(text, "1");
                } else {
                    strcat(text, "0");
                }
                strcat(text, ":");
                if (access(filename, F_OK) == 0) {
                    strcat(text, "1");
                } else {
                    strcat(text, "0");
                }
                strcat(text, ":");
                int startway = json_object_get_int(json_object_object_get(item, "startway"));
                char way[8] = {0};
                snprintf(way, sizeof(way), "%d", startway);
                strcat(text, way);
                strcat(text, ":");
                strcat(text, "\t");
            }
            json_object_put(root);
            text[strlen(text) - 1] = 0;
            logcImpl(1, "Message/ServerMessage.c:3346", "sendBuff = \n%s\n", text);
        } else {
            logcImpl(2, "Message/ServerMessage.c:3348", "read json object fail\n");
        }
    } else {
        logcImpl(1, "Message/ServerMessage.c:3350", "no history record\n");
    }
    ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
}

static void ShowDelayImageCount(int unused)
{
    (void)unused;
    int count = 0;
    if (access(FileManagerGetDelayImageInfoPath(), F_OK) == 0) {
        struct json_object *root = json_object_from_file(FileManagerGetDelayImageInfoPath());
        if (root != NULL) {
            struct json_object *list = json_object_object_get(root, "list");
            count = json_object_array_length(list);
            json_object_put(root);
        } else {
            logcImpl(2, "Message/ServerMessage.c:3371", "read json object fail\n");
        }
    } else {
        logcImpl(1, "Message/ServerMessage.c:3373", "no delay image\n");
    }
    logcImpl(1, "Message/ServerMessage.c:3375", "delay image sum = %d", count);
    char text[100] = {0};
    snprintf(text, sizeof(text), "30\t%d", count);
    ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
}

static void ShowDelayImages(unsigned int first, unsigned int last)
{
    logcImpl(1, "Message/ServerMessage.c:3388", "get delay image from file");
    int size = (last - first + 1) * 1024;
    char text[size];
    bzero(text, sizeof(text));
    strcat(text, "31\t");
    if (access(FileManagerGetDelayImageInfoPath(), F_OK) == 0) {
        struct json_object *root = json_object_from_file(FileManagerGetDelayImageInfoPath());
        if (root != NULL) {
            struct json_object *list = json_object_object_get(root, "list");
            int count = json_object_array_length(list);
            logcImpl(1, "Message/ServerMessage.c:3402", "imageSize = %d", count);
            int end = last < (size_t)count ? last : (size_t)count;
            for (int i = first - 1; i < end; i++) {
                struct json_object *item = json_object_array_get_idx(list, i);
                const char *videoname = json_object_get_string(json_object_object_get(item, "videoname"));
                strcat(text, videoname);
                strcat(text, ":");
                int starttime = json_object_get_int(json_object_object_get(item, "starttime"));
                char start[32] = {0};
                snprintf(start, sizeof(start), "%d", starttime);
                strcat(text, start);
                strcat(text, ":");
                int printtime = json_object_get_int(json_object_object_get(item, "printtime"));
                char print[32] = {0};
                snprintf(print, sizeof(print), "%d", printtime);
                strcat(text, print);
                strcat(text, ":");
                int duration = json_object_get_int(json_object_object_get(item, "duration"));
                char length[32] = {0};
                snprintf(length, sizeof(length), "%d", duration);
                strcat(text, length);
                strcat(text, ":");
                int location = json_object_get_int(json_object_object_get(item, "location"));
                char place[32] = {0};
                snprintf(place, sizeof(place), "%d", location);
                strcat(text, place);
                strcat(text, ":");
                int interval = json_object_get_int(json_object_object_get(item, "interval"));
                char pause[32] = {0};
                snprintf(pause, sizeof(pause), "%d", interval);
                strcat(text, pause);
                strcat(text, ":");
                int render = json_object_get_int(json_object_object_get(item, "render"));
                char state[32] = {0};
                snprintf(state, sizeof(state), "%d", render);
                strcat(text, state);
                strcat(text, ":");
                const char *cover = json_object_get_string(json_object_object_get(item, "cover"));
                strcat(text, cover);
                strcat(text, ":");
                strcat(text, "\t");
            }
            json_object_put(root);
            text[strlen(text) - 1] = 0;
            logcImpl(1, "Message/ServerMessage.c:3461", "sendBuff = \n%s\n", text);
        } else {
            logcImpl(2, "Message/ServerMessage.c:3463", "read json object fail\n");
        }
    } else {
        logcImpl(1, "Message/ServerMessage.c:3465", "no delay image\n");
    }
    ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
}

static void OnWifiInfo(MsgFrame *frame)
{
    NetworksInfo *request = networks_info__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:3480", "User Control Get Wifi Info Ans unpack failed\n");
        return;
    }
    char text[512] = {0};
    if ((request->status == 3 || request->status == 1) && request->has_ssid && request->has_ip) {
        snprintf(text, sizeof(text), "1%d\t%s\t%s\t%d\t", 1, (char *)request->ssid.data, (char *)request->ip.data,
                 request->signal);
    } else {
        snprintf(text, sizeof(text), "1%d\t%s\t%s\t%d\t", 2, "", "", 0);
    }
    SystemCmdNetInfo net = {0};
    if (SystemCmdGetNetInfo(&net)) {
        char *found = strchr(net.dns, '\n');
        if (found != NULL) {
            *found = 0;
        }
        snprintf(&text[strlen(text)], sizeof(text) - strlen(text), "%d\t%s\t%s\t%s\t%s", 1, net.ip, net.gateway,
                 net.mask, net.dns);
    } else {
        logcImpl(2, "Message/ServerMessage.c:3513", "get ethernet info fail\n");
        snprintf(&text[strlen(text)], sizeof(text) - strlen(text), "%d\t%s", 2, "");
    }
    if (pagesReady) {
        ShowState(UI_GET_CURRENT_WIFI_INFO, strlen(text) + 1, text);
    }
    networks_info__free_unpacked(request, NULL);
}

static void OnWifiScan(MsgFrame *frame)
{
    logcImpl(1, "Message/ServerMessage.c:3530", "User Control Scan Wifi Ans");
    NetworksInfo *request = networks_info__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:3533", "unpack failed\n");
        return;
    }
    if (request->n_list == 0) {
        logcImpl(2, "Message/ServerMessage.c:3537", "Hotspot not scanned\n");
    } else {
        logcImpl(1, "Message/ServerMessage.c:3543", "user scan wifi list size = %d", request->n_list);
        logcImpl(1, "Message/ServerMessage.c:3544",
                 "num / usage / frequency / signal / bssid / encrypt / ssid / flags");
        for (int i = 0; (size_t)i < request->n_list; i++) {
            logcImpl(1, "Message/ServerMessage.c:3554", "[%2d]\t%d\t%s\t%s\t%s\t%d\t%s\t%s", i + 1,
                     request->list[i]->wifiusage, (char *)request->list[i]->frequer.data,
                     (char *)request->list[i]->signal.data, (char *)request->list[i]->bssid.data,
                     request->list[i]->encrypt, (char *)request->list[i]->ssid.data,
                     (char *)request->list[i]->flags.data);
        }
        logcImpl(1, "Message/ServerMessage.c:3556", "=====================================================\n");
        int length = 0;
        char text[2048] = {0};
        text[length++] = '2';
        for (int i = 0; (size_t)i < request->n_list; i++) {
            length += snprintf(&text[length], sizeof(text) - length, "%s\013%d\013%s\013%s\013%d\t",
                               (char *)request->list[i]->ssid.data, request->list[i]->wifiusage,
                               (char *)request->list[i]->signal.data, (char *)request->list[i]->flags.data,
                               request->list[i]->encrypt);
        }
        text[length] = 0;
        if (pagesReady) {
            ShowState(UI_GET_CURRENT_WIFI_INFO, strlen(text) + 1, text);
        }
    }
    networks_info__free_unpacked(request, NULL);
}

static void KeepUpgradeInfo(UpgradeInfoList *upgrades)
{
    size_t count = 0;
    UpgradeInfo **list = NULL;
    UpgradeEntry *entries = NULL;
    if (upgrades->ota != NULL) {
        count = upgrades->n_ota;
        list = upgrades->ota;
        entries = onlineUpgrades;
    } else {
        count = upgrades->n_local;
        list = upgrades->local;
        entries = usbUpgrades;
    }
    for (int i = 0; (size_t)i < count; i++) {
        UpgradeInfo *upgrade = list[i];
        if (upgrade == NULL) {
            continue;
        }
        logcImpl(1, "Message/ServerMessage.c:3605", "devicetype = %d", upgrade->devicetype);
        UpgradeEntry *entry = &entries[upgrade->devicetype];
        bzero(entry, sizeof(*entry));
        if (upgrade->has_version) {
            memcpy(entry->version, upgrade->version.data, upgrade->version.len);
            logcImpl(1, "Message/ServerMessage.c:3612", "version = %s", entry->version);
        }
        if (upgrade->has_url) {
            memcpy(entry->url, upgrade->url.data, upgrade->url.len);
            logcImpl(1, "Message/ServerMessage.c:3616", "url = %s", entry->url);
        }
        if (upgrade->has_imagepath) {
            memcpy(entry->imagePath, upgrade->imagepath.data, upgrade->imagepath.len);
            logcImpl(1, "Message/ServerMessage.c:3620", "image = %s", entry->imagePath);
        }
        if (upgrade->has_name) {
            memcpy(&entry->version[32], upgrade->name.data, upgrade->name.len);
            logcImpl(1, "Message/ServerMessage.c:3624", "name = %s", &entry->version[32]);
        }
        if (upgrade->has_size) {
            entry->size = upgrade->size;
            logcImpl(1, "Message/ServerMessage.c:3628", "size = %d", entry->size);
        }
        if (upgrade->has_force) {
            entry->there = upgrade->force != 0;
            logcImpl(1, "Message/ServerMessage.c:3632", "force = %d", entry->there);
        }
        if (upgrade->has_manual) {
            memcpy(entry->text, upgrade->manual.data, upgrade->manual.len);
            logcImpl(1, "Message/ServerMessage.c:3636", "upgrade info = %s\n", entry->text);
        }
    }
}

static void ShowLinuxUpgrade(UpgradeInfoList *upgrades)
{
    char text[4096] = {0};
    logcImpl(1, "Message/ServerMessage.c:3649", "check linux upgrade\n");
    size_t count = 0;
    UpgradeInfo **list = NULL;
    UpgradeEntry *entries = NULL;
    if (upgrades->ota != NULL) {
        count = upgrades->n_ota;
        list = upgrades->ota;
        entries = onlineUpgrades;
        strcat(text, "1");
    } else {
        count = upgrades->n_local;
        list = upgrades->local;
        entries = usbUpgrades;
        strcat(text, "2");
    }
    for (int i = 0; (size_t)i < count; i++) {
        UpgradeInfo *upgrade = list[i];
        if (upgrade == NULL) {
            continue;
        }
        if (upgrade->devicetype == 0) {
            if (upgrade->has_version) {
                snprintf(&text[strlen(text)], sizeof(text) - strlen(text), "%s\t%s\t%d\t%d\t", systemConfig.sysVersion,
                         entries[upgrade->devicetype].version, entries[upgrade->devicetype].size,
                         entries[upgrade->devicetype].there);
                snprintf(&text[strlen(text)], sizeof(text) - strlen(text), "%s", entries[upgrade->devicetype].text);
            }
            ShowState(UI_GET_DEVICE_UPGRADE_INFO, strlen(text) + 1, text);
            break;
        }
    }
}

static void ShowMcuUpgrade(UpgradeInfoList *upgrades)
{
    char text[4096] = {0};
    logcImpl(1, "Message/ServerMessage.c:3703", "check mcu upgrade\n");
    size_t count = 0;
    UpgradeInfo **list = NULL;
    UpgradeEntry *entries = NULL;
    if (upgrades->ota != NULL) {
        count = upgrades->n_ota;
        list = upgrades->ota;
        entries = onlineUpgrades;
        strcat(text, "3");
    } else {
        count = upgrades->n_local;
        list = upgrades->local;
        entries = usbUpgrades;
        strcat(text, "4");
    }
    for (int i = 0; (size_t)i < count; i++) {
        UpgradeInfo *upgrade = list[i];
        if (upgrade == NULL) {
            continue;
        }
        if (upgrade->devicetype == 1) {
            if (upgrade->has_version) {
                snprintf(&text[strlen(text)], sizeof(text) - strlen(text), "%s\t%s\t%d\t%d\t", systemConfig.fwVersion,
                         entries[upgrade->devicetype].version, entries[upgrade->devicetype].size,
                         entries[upgrade->devicetype].there);
                snprintf(&text[strlen(text)], sizeof(text) - strlen(text), "%s", entries[upgrade->devicetype].text);
            }
            ShowState(UI_GET_DEVICE_UPGRADE_INFO, strlen(text) + 1, text);
            break;
        }
    }
}

static void ShowBoxUpgrade(UpgradeInfoList *upgrades)
{
    char text[4096] = {0};
    logcImpl(1, "Message/ServerMessage.c:3757", "check box upgrade\n");
    size_t count = 0;
    UpgradeInfo **list = NULL;
    UpgradeEntry *entries __attribute__((unused)) = NULL;
    if (upgrades->ota != NULL) {
        count = upgrades->n_ota;
        list = upgrades->ota;
        entries = onlineUpgrades;
        strcat(text, "5");
    } else {
        count = upgrades->n_local;
        list = upgrades->local;
        entries = usbUpgrades;
        strcat(text, "6");
    }
    char isCheckCfsUpgrade = 0;
    int upgradeSelect = 0;
    for (int i = 0; (size_t)i < count; i++) {
        UpgradeInfo *upgrade = list[i];
        if (upgrade == NULL) {
            continue;
        }
        switch (upgrade->devicetype) {
        case 4:
            isCheckCfsUpgrade = 1;
            if (upgrade->has_version) {
                upgradeSelect |= 1;
            }
            break;
        case 5:
            isCheckCfsUpgrade = 1;
            if (upgrade->has_version) {
                upgradeSelect |= 2;
            }
            break;
        case 6:
            isCheckCfsUpgrade = 1;
            if (upgrade->has_version) {
                upgradeSelect |= 4;
            }
            break;
        case 7:
            isCheckCfsUpgrade = 1;
            if (upgrade->has_version) {
                upgradeSelect |= 8;
            }
            break;
        }
    }
    logcImpl(1, "Message/ServerMessage.c:3811", "box upgrade select = %d, isCheckCfsUpgrade = %d", upgradeSelect,
             isCheckCfsUpgrade);
    if (isCheckCfsUpgrade != 0) {
        snprintf(&text[strlen(text)], sizeof(text) - strlen(text), "%x", upgradeSelect);
        ShowState(UI_GET_DEVICE_UPGRADE_INFO, strlen(text) + 1, text);
    }
}

static void OnUpgradeInfo(MsgFrame *frame)
{
    logcImpl(1, "Message/ServerMessage.c:3827", "User Get Upgrade Info Ans\n");
    UpgradeInfoList *request = upgrade_info_list__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:3830", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:3834", "get ota upgrade info");
    KeepUpgradeInfo(request);
    ShowLinuxUpgrade(request);
    ShowMcuUpgrade(request);
    ShowBoxUpgrade(request);
    upgrade_info_list__free_unpacked(request, NULL);
}

static void OnUserCxyInfo(MsgFrame *frame)
{
    logcImpl(1, "Message/ServerMessage.c:3854", "User Get User Cxy Info Ans");
    GeneralRes *request = general_res__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:3857", "unpack failed\n");
        return;
    }
    char text[2048] = {0};
    strcat(text, "6");
    logcImpl(1, "Message/ServerMessage.c:3864", "get userinfo result = %d", request->result);
    if (request->result != 0) {
        logcImpl(1, "Message/ServerMessage.c:3868", "get userinfo from file");
        if (access(FileManagerGetUserInfoPath(), F_OK) == 0) {
            unsigned char *content = SystemCmdReadEncryptedFile(FileManagerGetUserInfoPath());
            struct json_object *root = NULL;
            if (content != NULL && (root = json_tokener_parse((char *)content)) != NULL) {
                struct json_object *cxyUserInfo = json_object_object_get(root, "cxy_user_info");
                if (cxyUserInfo != NULL) {
                    struct json_object *field = json_object_object_get(cxyUserInfo, "nickName");
                    const char *name = json_object_get_string(field);
                    strcat(text, name);
                    strcat(text, "\t");
                    field = json_object_object_get(cxyUserInfo, "userId");
                    const char *id = json_object_get_string(field);
                    strcat(text, id);
                    strcat(text, "\t");
                    field = json_object_object_get(cxyUserInfo, "avatar_png");
                    const char *avatar = json_object_get_string(field);
                    logcImpl(1, "Message/ServerMessage.c:3895", "avatar path = %s", avatar);
                    char png[256] = {0};
                    strcat(png, avatar);
                    char *found = strstr(png, ".jpg");
                    if (found != NULL) {
                        memcpy(found, ".png\0", 5);
                        logcImpl(1, "Message/ServerMessage.c:3902", "avatarPng = %s outPath = %s", avatar, png);
                        SystemCmdJpgToPng(avatar, png, 1);
                    } else if (strstr(png, ".png") == NULL) {
                        strcat(png, ".png");
                        logcImpl(1, "Message/ServerMessage.c:3907", "avatarPng = %s outPath = %s", avatar, png);
                        SystemCmdJpgToPng(avatar, png, 1);
                    }
                    strcat(text, png);
                    logcImpl(1, "Message/ServerMessage.c:3912", "sendBuff = \n%s\n", text);
                } else {
                    logcImpl(2, "Message/ServerMessage.c:3914", "no userinfo object\n");
                }
                json_object_put(root);
            } else {
                logcImpl(2, "Message/ServerMessage.c:3917", "read json object fail\n");
            }
            if (content != NULL) {
                free(content);
            }
        } else {
            logcImpl(2, "Message/ServerMessage.c:3922", "cxy user info no exist\n");
        }
    }
    if (pagesReady) {
        ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
    }
    general_res__free_unpacked(request, NULL);
}

static void OnDelayImagePrefer(MsgFrame *frame)
{
    DelayImagePrefer *request = delay_image_prefer__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:3940", "unpack failed\n");
        return;
    }
    if (request->has_sw) {
        logcImpl(1, "Message/ServerMessage.c:3946", "delay image prefer sw = %d", request->sw);
        char text[32] = {0};
        snprintf(text, sizeof(text), "1%d", request->sw);
        ShowState(UI_GET_CAMERA_PARAMETERS, strlen(text) + 1, text);
    }
    if (request->has_location) {
        logcImpl(1, "Message/ServerMessage.c:3952", "delay image prefer location = %d", request->location);
        char text[32] = {0};
        snprintf(text, sizeof(text), "2%d", request->location);
        ShowState(UI_GET_CAMERA_PARAMETERS, strlen(text) + 1, text);
    }
    if (request->has_interval) {
        logcImpl(1, "Message/ServerMessage.c:3958", "delay image prefer interval = %d", request->interval);
        char text[32] = {0};
        snprintf(text, sizeof(text), "3%d", request->interval);
        ShowState(UI_GET_CAMERA_PARAMETERS, strlen(text) + 1, text);
    }
    if (request->has_frame) {
        logcImpl(1, "Message/ServerMessage.c:3964", "delay image prefer frame = %d", request->frame);
        char text[32] = {0};
        snprintf(text, sizeof(text), "4%d", request->frame);
        ShowState(UI_GET_CAMERA_PARAMETERS, strlen(text) + 1, text);
    }
    delay_image_prefer__free_unpacked(request, NULL);
}

static void OnPowerLossPrefer(MsgFrame *frame)
{
    PowerLossPrefer *request = power_loss_prefer__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:3982", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:3987", "power loss prefer; sw = %d", request->sw);
    char text[32] = {0};
    snprintf(text, sizeof(text), "1%d", request->sw);
    ShowState(UI_GET_POWER_LOSS_PARA, strlen(text) + 1, text);
    power_loss_prefer__free_unpacked(request, NULL);
}

static void OnAiControlPrefer(MsgFrame *frame)
{
    AiControlPrefer *request = ai_control_prefer__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:4004", "unpack failed\n");
        return;
    }
    logcImpl(
        1, "Message/ServerMessage.c:4010",
        "ai control prefer; sw = %d, waste_switch = %d, detection = %d, pauseprint = %d, firstfloor = %d, flowdetect = %d, flow_em_detect = %d, aimode = %d, pastatime = %d",
        request->sw, request->waste_switch, request->detection, request->pauseprint, request->firstfloor,
        request->flowdetect, request->flow_em_detect, request->aimode, request->pastatime);
    char text[64] = {0};
    snprintf(text, sizeof(text), "1%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d", request->sw, request->detection,
             request->pauseprint, request->firstfloor, request->flowdetect, request->aimode, request->pastatime,
             request->flow_em_detect, request->waste_switch);
    ShowState(UI_GET_AI_CONTROL_PARA, strlen(text) + 1, text);
    ai_control_prefer__free_unpacked(request, NULL);
}

static void OnControlPrintAns(MsgFrame *frame)
{
    DisControlPrint *request = dis_control_print__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:4030", "unpack failed\n");
        return;
    }
    if (request->connectwifi != NULL || request->connectsavewifi != NULL) {
        char text[2048] = {0};
        switch (request->result) {
        case 0:
        case 6:
            strcat(text, "0");
            break;
        case 1:
            strcat(text, "1");
            break;
        case 2:
            strcat(text, "2");
            break;
        case 3:
            strcat(text, "3");
            break;
        case 4:
            strcat(text, "4");
            break;
        case 5:
            strcat(text, "5");
            break;
        }
        ShowResult(UI_SET_WIFI_OPERATE, strlen(text) + 1, text);
    } else if (request->has_resonancetest) {
        char text[2048] = {0};
        snprintf(text, sizeof(text), "3%d", request->result);
        ShowResult(UI_SET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
    } else if (request->has_belttension) {
        char text[2048] = {0};
        snprintf(text, sizeof(text), "f%d", request->result);
        ShowResult(UI_SET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
    } else if (request->has_cuttercalibrate) {
        char text[2048] = {0};
        snprintf(text, sizeof(text), "h%d", request->result);
        ShowResult(UI_SET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
    } else if (request->has_retrymaterialbox) {
        char text[2048] = {0};
        snprintf(text, sizeof(text), "3%d", request->result);
        ShowResult(UI_SET_RESTART_KLIPPER, strlen(text) + 1, text);
    } else if (request->has_autolevel) {
        char text[2048] = {0};
        snprintf(text, sizeof(text), "2%d", request->result);
        ShowResult(UI_SET_LEVELING_CONTROL, strlen(text) + 1, text);
    } else if (request->has_returnhome) {
        char axis = 0;
        if ((setText[0] > '@' && setText[0] <= 'D') || setText[0] == 'H') {
            axis = setText[0];
        } else {
            axis = 'H';
        }
        char text[2048] = {0};
        snprintf(text, sizeof(text), "%c%d", axis, request->result);
        ShowResult(UI_SET_CONTROL_AXIS_MOVE, strlen(text) + 1, text);
    } else if (request->has_axismove) {
        char text[2048] = {0};
        if (setItem == 8) {
            snprintf(text, sizeof(text), "%d", request->result);
            ShowResult(UI_SET_IN_AND_OUT_MATERIAL, strlen(text) + 1, text);
        } else {
            char axis = 0;
            if ((setText[0] > 'W' && setText[0] <= 'Z') || setText[0] == 'E') {
                axis = setText[0];
            } else {
                axis = 'Z';
            }
            snprintf(text, sizeof(text), "%c%d", axis, request->result);
            ShowResult(UI_SET_CONTROL_AXIS_MOVE, strlen(text) + 1, text);
        }
    } else if (request->has_consolectl) {
        char text[request->consolectl.len + 10];
        bzero(text, sizeof(text));
        memcpy(text, request->consolectl.data, request->consolectl.len);
        ShowResult(UI_SET_KLIPPER_CONSOLE_CMD, strlen(text) + 1, text);
    } else if (request->has_uploadlocalvideo) {
        logcImpl(1, "Message/ServerMessage.c:4119", "upload local video result = %d", request->result);
        char text[2048] = {0};
        if (request->has_result && request->result != 0) {
            snprintf(text, sizeof(text), "31");
        } else {
            snprintf(text, sizeof(text), "32");
        }
        ShowResult(UI_SET_USER_EXPORT_LOG, strlen(text) + 1, text);
    } else if (request->has_lasercalibration) {
        logcImpl(1, "Message/ServerMessage.c:4127", "laser calibration result = %d\n", request->result);
        char text[2048] = {0};
        if (request->has_result && request->result != 0) {
            snprintf(text, sizeof(text), "a1");
        } else {
            snprintf(text, sizeof(text), "a2");
        }
        ShowResult(UI_SET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
    } else if (request->refreshmaterial != NULL) {
        char text[8] = {0};
        snprintf(text, sizeof(text), "e");
        logcImpl(1, "Message/ServerMessage.c:4137", " refreshmaterial  sendBuff = %s\n", text);
        ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
    } else if (request->has_doublezcalibrate) {
        char text[2048] = {0};
        snprintf(text, sizeof(text), "v%d", request->result);
        ShowResult(UI_SET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
    } else if (request->has_result && request->result != 0) {
        ShowResult(setItem, setLength, setText);
    }
    dis_control_print__free_unpacked(request, NULL);
}

static void OnReport365(MsgFrame *frame)
{
    MutableTypeData *request = mutable_type_data__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:4162", "unpack failed\n");
        return;
    }
    char text[4] = "61";
    ShowResult(UI_SET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
    mutable_type_data__free_unpacked(request, NULL);
}

static void OnUploadLogAns(MsgFrame *frame)
{
    MutableTypeData *request = mutable_type_data__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:4181", "unpack failed\n");
        return;
    }
    char text[100] = {0};
    int state = 13;
    if (request->has_int_v) {
        int32_t logResult = request->int_v;
        logcImpl(1, "Message/ServerMessage.c:4190", "upload local log result = %d", logResult);
        if (logResult == 1) {
            state = 12;
        } else if (logResult == 2) {
            state = 14;
        }
    }
    if (request->has_bytes_v) {
        memcpy(text, request->bytes_v.data, request->bytes_v.len);
    }
    ShowLogUploading(state, 0, text);
    logUploading = 0;
    mutable_type_data__free_unpacked(request, NULL);
}

static void OnGsensorExist(MsgFrame *frame)
{
    MultiGsensor *request = multi_gsensor__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:4212", "unpack failed\n");
        return;
    }
    char text[100] = {0};
    if (request->has_multi_gsensor_all) {
        snprintf(text, sizeof(text), "31\t%d", request->multi_gsensor_all);
    } else if (request->has_multi_gsensor_x) {
        snprintf(text, sizeof(text), "32\t%d", request->multi_gsensor_x);
    }
    if (request->has_multi_gsensor_y) {
        snprintf(text, sizeof(text), "33\t%d", request->multi_gsensor_y);
    }
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
    multi_gsensor__free_unpacked(request, NULL);
}

static void OnBoxSensors(MsgFrame *frame)
{
    MutableTypeData *request = mutable_type_data__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:4241", "unpack failed\n");
        return;
    }
    if (getItem == 27 && getText[0] == 'p') {
        char sensors[1024] = {0};
        strcat(sensors, getText);
        if (request->has_bytes_v) {
            char text[1024] = {0};
            memcpy(text, request->bytes_v.data, request->bytes_v.len);
            logcImpl(1, "Message/ServerMessage.c:4255", "box sensors state = %s\n", text);
            struct json_object *root = json_tokener_parse(text);
            if (root != NULL) {
                json_object_object_foreach(root, key, val)
                {
                    if (key[1] == getText[1]) {
                        struct json_object *connections = SystemCmdJsonGet(val, "connections", json_type_int);
                        if (connections != NULL) {
                            sensors[strlen(sensors)] = '\t';
                            sensors[strlen(sensors)] = json_object_get_int(connections) + '0';
                        }
                        break;
                    }
                }
                json_object_put(root);
            }
        } else {
            logcImpl(2, "Message/ServerMessage.c:4278", "Error control instruction\n");
            strcat(sensors, "0");
        }
        ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(sensors) + 1, sensors);
    }
    mutable_type_data__free_unpacked(request, NULL);
}

static bool GetFolderFilePath(char *path, int id)
{
    if (folderFiles != NULL && json_object_array_length(folderFiles) >= (size_t)id) {
        struct json_object *item = json_object_array_get_idx(folderFiles, id - 1);
        if (item != NULL) {
            struct json_object *itemPath = SystemCmdJsonGet(item, "path", json_type_string);
            if (itemPath != NULL) {
                strcat(path, json_object_get_string(itemPath));
            }
        }
    } else {
        logcImpl(2, "Message/ServerMessage.c:4303", "No subdirectory with this id exists\n");
        goto out;
    }
out:
    return 0;
}

/* grams, 1 at least: "3.20,11.4" is one number for each filament */
static float SumFilamentWeights(const char *weights)
{
    float sum = 0;
    if (weights == NULL || *weights == 0) {
        return sum;
    }
    const char *start = NULL;
    start = weights;
    char *comma = strchr(start, ',');
    char *end;
    while (comma != NULL) {
        if (comma - start > 0) {
            char text[20] = {0};
            strncpy(text, start, (unsigned int)(comma - start) >= 19 ? 19 : comma - start);
            sum += strtof(text, &end);
        }
        start = comma + 1;
        comma = strchr(start, ',');
    }
    if (*start != 0) {
        sum += strtof(start, &end);
    }
    if (sum < 0.5f) {
        sum = 1;
    }
    return sum;
}

int FilamentGrams(float length)
{
    char text[20] __attribute__((unused)) = {0};
    float radius = 0.08749999850988388f;
    float height = length;
    float weight = (float)(height * (radius * 3.1415 * radius) * 1.24);
    int grams = 0;
    if (weight < 0.5f) {
        grams = 1;
    } else {
        grams = (int)weight;
        if (weight - (float)grams >= 0.5f) {
            grams++;
        }
    }
    return grams;
}

static bool ShowFolderFiles(int first, int last)
{
    logcImpl(1, "Message/ServerMessage.c:4376", "file id range start = %d, end = %d", first, last);
    int size = (last - first + 1) * 500;
    char text[size];
    bzero(text, size);
    strcat(text, "11\t");
    if (folderFiles != NULL && json_object_array_length(folderFiles) >= (size_t)first) {
        int count = json_object_array_length(folderFiles);
        int end = last < count ? last : count;
        logcImpl(1, "Message/ServerMessage.c:4387", "realy id range start = %d, end = %d", first, end);
        for (int i = first - 1; i < end; i++) {
            struct json_object *item = json_object_array_get_idx(folderFiles, i);
            struct json_object *field = json_object_object_get(item, "name");
            if (field != NULL && json_object_is_type(field, json_type_string)) {
                const char *name = json_object_get_string(field);
                if (name != NULL) {
                    strcat(text, name);
                } else {
                    logcImpl(2, "Message/ServerMessage.c:4401", "get file name string fail\n");
                }
            } else {
                logcImpl(2, "Message/ServerMessage.c:4403", "get file name obj fail\n");
            }
            strcat(text, ":");
            field = json_object_object_get(item, "thumbnail");
            if (field != NULL && json_object_is_type(field, json_type_string)) {
                const char *picture = json_object_get_string(field);
                if (picture != NULL) {
                    strcat(text, picture);
                } else {
                    logcImpl(2, "Message/ServerMessage.c:4412", "get thumbnail string fail\n");
                }
            } else {
                logcImpl(2, "Message/ServerMessage.c:4414", "get thumbnail obj fail\n");
            }
            strcat(text, ":");
            field = json_object_object_get(item, "timeCost");
            if (field != NULL && json_object_is_type(field, json_type_int)) {
                sprintf(&text[strlen(text)], "%d", json_object_get_int(field));
            } else {
                logcImpl(2, "Message/ServerMessage.c:4423", "get timeCost obj fail\n");
            }
            strcat(text, ":");
            struct json_object *filamentWeight = json_object_object_get(item, "filamentWeight");
            if (filamentWeight != NULL && json_object_is_type(filamentWeight, json_type_string)) {
                if (*json_object_get_string(filamentWeight) != 0) {
                    char weights[json_object_get_string_len(filamentWeight) + 1];
                    memset(weights, 0, json_object_get_string_len(filamentWeight) + 1);
                    strcpy(weights, json_object_get_string(filamentWeight));
                    float weight = SumFilamentWeights(weights);
                    int grams = (int)weight;
                    if (weight - (float)grams >= 0.5f) {
                        grams++;
                    }
                    sprintf(&text[strlen(text)], "%d", grams);
                } else {
                    field = json_object_object_get(item, "consumables");
                    if (field != NULL && json_object_is_type(field, json_type_int)) {
                        float length = (float)json_object_get_int(field) / 10.0f;
                        int grams = FilamentGrams(length);
                        sprintf(&text[strlen(text)], "%d", grams);
                    } else {
                        logcImpl(2, "Message/ServerMessage.c:4457", "get consumables obj fail\n");
                    }
                }
            } else {
                field = json_object_object_get(item, "consumables");
                if (field != NULL && json_object_is_type(field, json_type_int)) {
                    float length = (float)json_object_get_int(field) / 10.0f;
                    int grams = FilamentGrams(length);
                    sprintf(&text[strlen(text)], "%d", grams);
                } else {
                    logcImpl(2, "Message/ServerMessage.c:4470", "get consumables obj fail\n");
                }
            }
            strcat(text, ":");
            field = json_object_object_get(item, "floorHeight");
            if (field != NULL && json_object_is_type(field, json_type_int)) {
                sprintf(&text[strlen(text)], "%.2f", (double)json_object_get_int(field) / 100.0);
            } else {
                logcImpl(2, "Message/ServerMessage.c:4480", "get floorHeight obj fail\n");
            }
            strcat(text, ":");
            field = json_object_object_get(item, "modelX");
            if (field != NULL && json_object_is_type(field, json_type_int)) {
                sprintf(&text[strlen(text)], "%.2f", (double)json_object_get_int(field) / 100.0);
            } else {
                logcImpl(2, "Message/ServerMessage.c:4489", "get modelX obj fail\n");
            }
            strcat(text, "x");
            field = json_object_object_get(item, "modelY");
            if (field != NULL && json_object_is_type(field, json_type_int)) {
                sprintf(&text[strlen(text)], "%.2f", (double)json_object_get_int(field) / 100.0);
            } else {
                logcImpl(2, "Message/ServerMessage.c:4497", "get modelY obj fail\n");
            }
            strcat(text, "x");
            field = json_object_object_get(item, "modelZ");
            if (field != NULL && json_object_is_type(field, json_type_int)) {
                sprintf(&text[strlen(text)], "%.2f", (double)json_object_get_int(field) / 100.0);
            } else {
                logcImpl(2, "Message/ServerMessage.c:4505", "get modelZ obj fail\n");
            }
            strcat(text, ":");
            field = json_object_object_get(item, "custom_types");
            if (field != NULL && json_object_is_type(field, json_type_int)) {
                if (json_object_get_int(field) == 2) {
                    strcat(text, "0");
                } else if (json_object_get_int(field) == 3) {
                    strcat(text, "2");
                } else {
                    strcat(text, "1");
                }
            } else {
                logcImpl(2, "Message/ServerMessage.c:4526", "get type obj fail\n");
            }
            strcat(text, ":");
            field = json_object_object_get(item, "file_size");
            if (field != NULL && json_object_is_type(field, json_type_int)) {
                sprintf(&text[strlen(text)], "%d", json_object_get_int(field));
            } else {
                logcImpl(2, "Message/ServerMessage.c:4535", "get fileSize obj fail\n");
            }
            strcat(text, ":");
            field = json_object_object_get(item, "create_time");
            if (field != NULL && json_object_is_type(field, json_type_int)) {
                sprintf(&text[strlen(text)], "%d", json_object_get_int(field));
            } else {
                logcImpl(2, "Message/ServerMessage.c:4544", "get cTime obj fail\n");
            }
            strcat(text, ":");
            field = json_object_object_get(item, "material");
            if (field != NULL && json_object_is_type(field, json_type_string)) {
                const char *material = json_object_get_string(field);
                if (material != NULL) {
                    strcat(text, material);
                } else {
                    logcImpl(2, "Message/ServerMessage.c:4553", "get material string fail\n");
                }
            } else {
                logcImpl(2, "Message/ServerMessage.c:4555", "get material obj fail\n");
            }
            strcat(text, ":");
            field = json_object_object_get(item, "nozzleTemp");
            if (field != NULL && json_object_is_type(field, json_type_int)) {
                sprintf(&text[strlen(text)], "%d", json_object_get_int(field) / 100);
            } else {
                logcImpl(2, "Message/ServerMessage.c:4564", "get nozzleTemp obj fail\n");
            }
            strcat(text, ":");
            field = json_object_object_get(item, "bedTemp");
            if (field != NULL && json_object_is_type(field, json_type_int)) {
                sprintf(&text[strlen(text)], "%d", json_object_get_int(field) / 100);
            } else {
                logcImpl(2, "Message/ServerMessage.c:4573", "get bedTemp obj fail\n");
            }
            strcat(text, ":");
            field = json_object_object_get(item, "fileCheckResult");
            if (field != NULL && json_object_is_type(field, json_type_int)) {
                sprintf(&text[strlen(text)], "%d", json_object_get_int(field));
            } else {
                logcImpl(2, "Message/ServerMessage.c:4581", "get file check result obj fail\n");
            }
            strcat(text, ":");
            strcat(text, "\t");
        }
        text[strlen(text) - 1] = 0;
    }
    ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
    return 0;
}

static bool ShowFolderFilePhoto(const char *path)
{
    char text[4096] = {0};
    strcat(text, "12\t");
    if (folderFiles != NULL) {
        for (int i = 0; (size_t)i < json_object_array_length(folderFiles); i++) {
            struct json_object *item = json_object_array_get_idx(folderFiles, i);
            struct json_object *filePath = SystemCmdJsonGet(item, "path", json_type_string);
            if (filePath != NULL && strcmp(json_object_get_string(filePath), path) == 0) {
                struct json_object *startPixel = SystemCmdJsonGet(item, "startPixel", json_type_int);
                struct json_object *endPixel = SystemCmdJsonGet(item, "endPixel", json_type_int);
                struct json_object *modelHeight = SystemCmdJsonGet(item, "modelHeight", json_type_int);
                struct json_object *layerHeight = SystemCmdJsonGet(item, "layerHeight", json_type_int);
                struct json_object *preview = SystemCmdJsonGet(item, "preview", json_type_string);
                if (startPixel != NULL && endPixel != NULL && modelHeight != NULL && layerHeight != NULL &&
                    preview != NULL) {
                    snprintf(text, sizeof(text), "12\t%.2f\t%.2f\t%.2f\t%.2f\t%s",
                             (double)json_object_get_int(startPixel) / 100.0,
                             (double)json_object_get_int(endPixel) / 100.0,
                             (double)json_object_get_int(modelHeight) / 100.0,
                             (double)json_object_get_int(layerHeight) / 100.0, json_object_get_string(preview));
                }
                break;
            }
        }
    }
    ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
    return 0;
}

static void OnManagerTest(MsgFrame *frame)
{
    ManagerTest *request = manager_test__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:4644", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:4648", "dialogue = %s\n", request->dialogue);
    manager_test__free_unpacked(request, NULL);
}

static void OnLaserTestImage(MsgFrame *frame)
{
    char text[128] = {0};
    char laser[128] = {0};
    logcImpl(1, "Message/ServerMessage.c:4657", "UploadLaserTestImagePath = %s\n", (char *)frame->data);
    if (frame->data[0] == '1') {
        snprintf(text, sizeof(text), "%s", (char *)frame->data + 2);
        LaserTestSetHeightPicture(text);
    } else if (frame->data[0] == '2') {
        snprintf(text, sizeof(text), "%s", (char *)frame->data + 2);
        LaserTestSetPicture(text);
    } else if (frame->data[0] == '3') {
        snprintf(text, sizeof(text), "%s", (char *)frame->data + 2);
        LaserTestShowHeight(text);
    } else if (frame->data[0] == '5') {
        snprintf(text, sizeof(text), "%s", (char *)frame->data + 4);
        int number = atoi((char *)frame->data + 2);
        MachineCameraFlowDetectShowResult(number, text);
    } else if (frame->data[0] == '7') {
        char status[128] = {0};
        snprintf(status, sizeof(status), "%s", (char *)frame->data + 2);
        logcImpl(1, "Message/ServerMessage.c:4674", "laser pressure test status = %s \n", status);
        LaserPressureTestShowResult(status);
    } else if (frame->data[0] == '8') {
        snprintf(text, sizeof(text), "%s", (char *)frame->data + 2);
        LaserTestShowOffset(text);
    } else if (frame->data[0] == '9') {
        snprintf(laser, sizeof(laser), "%s", (char *)frame->data + 2);
        MachineMcuVersionShowLaser(laser);
    }
}

static void OnAiDetectTestImage(MsgFrame *frame)
{
    char text[128] = {0};
    char unused[128] __attribute__((unused)) = {0};
    logcImpl(1, "Message/ServerMessage.c:4690", "UploadAiDetectTestImagePath = %s\n", (char *)frame->data);
    if (frame->data[0] == '1') {
        snprintf(text, sizeof(text), "%s", (char *)frame->data + 4);
        int number = atoi((char *)frame->data + 2);
        MachineCameraFlowDetectShowResult(number, text);
    }
}

static void UserGetMaterialBoxConfigAns(MsgFrame *frame)
{
    logcImpl(1, "Message/ServerMessage.c:4707", "%s", __func__);
    MaterialBoxConfig *request = material_box_config__unpack(NULL, frame->len, frame->data);
    logcImpl(0, "Message/ServerMessage.c:4711",
             "-------detect = %d, check on start = %d, capacity update = %d, auto refill = %d",
             request->filament_detect, request->filament_check_on_start, request->filament_capacity_update,
             request->filament_auto_refill);
    if (request->has_filament_detect) {
        cfsSwitches.filamentDetect = request->filament_detect;
        ShowCfsSwitch('0');
    }
    if (request->has_filament_check_on_start) {
        cfsSwitches.checkOnStart = request->filament_check_on_start;
        ShowCfsSwitch('1');
    }
    if (request->has_filament_capacity_update) {
        cfsSwitches.capacityUpdate = request->filament_capacity_update;
        ShowCfsSwitch('2');
    }
    if (request->has_filament_auto_refill) {
        cfsSwitches.autoRefill = request->filament_auto_refill;
        ShowCfsSwitch('3');
    }
    material_box_config__free_unpacked(request, NULL);
}

static void ReadFolder(MsgFrame *frame)
{
    GetGcodeFIleList *request = get_gcode_file_list__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:4751", "unpack failed\n");
        return;
    }
    logcImpl(1, "Message/ServerMessage.c:4755", "traverse sort = %d, path = %s", request->sort,
             (char *)request->path.data);
    char path[4096] = {0};
    memcpy(path, request->path.data, request->path.len);
    if (folderFiles != NULL) {
        json_object_put(folderFiles);
    }
    folderFiles = GetSortedFolder(path, request->sort);
    get_gcode_file_list__free_unpacked(request, NULL);
    int count = 0;
    if (folderFiles != NULL) {
        count = json_object_array_length(folderFiles);
        logcImpl(1, "Message/ServerMessage.c:4768", "get gcode file sum = %d", count);
    } else {
        logcImpl(2, "Message/ServerMessage.c:4770", "get current files fail\n");
    }
    char text[100] = {0};
    snprintf(text, sizeof(text), "10\t%d", count);
    ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(text) + 1, text);
}

static void OnFolderFilesReq(MsgFrame *frame)
{
    LocalGcodeInfo *request = local_gcode_info__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:4787", "unpack failed\n");
        return;
    }
    ShowFolderFiles(request->optstart, request->optend);
    local_gcode_info__free_unpacked(request, NULL);
}

static void OnFolderFilePhotoReq(MsgFrame *frame)
{
    SendString *request = send_string__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:4804", "unpack failed\n");
        return;
    }
    char text[4096] = {0};
    memcpy(text, request->str.data, request->str.len);
    logcImpl(1, "Message/ServerMessage.c:4810", "choose print file = %s", text);
    ShowFolderFilePhoto(text);
    send_string__free_unpacked(request, NULL);
}

static void OnGcodeDownload(MsgFrame *frame)
{
    DownloadGcode *request = download_gcode__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:4820", "unpack failed\n");
        return;
    }
    if (pagesReady) {
        char text[40] = {0};
        int state = 1;
        int progress = 0;
        if (request->has_state) {
            state = request->state;
        }
        if (request->has_progress) {
            progress = request->progress;
        }
        snprintf(text, sizeof(text), "y%d\t%d", state, progress);
        ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
        logcImpl(1, "Message/ServerMessage.c:4840", "sync gcode download %s", text);
    }
    download_gcode__free_unpacked(request, NULL);
}

static void OnMesError(MsgFrame *frame)
{
    SendString *request = send_string__unpack(NULL, frame->len, frame->data);
    if (request == NULL) {
        logcImpl(2, "Message/ServerMessage.c:4855", "unpack failed\n");
        return;
    }
    char text[2048] = {0};
    if (request->str.data != NULL && request->str.len != 0) {
        size_t length = request->str.len;
        if (request->str.data[length - 1] == 0) {
            length--;
        }
        if (length > 2046) {
            length = 2046;
        }
        text[0] = 'D';
        memcpy(text + 1, request->str.data, length);
        text[length + 1] = 0;
    }
    logcImpl(1, "Message/ServerMessage.c:4871", "mes error = %s", &text[1]);
    if (pagesReady && text[1] != 0) {
        ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
    }
    send_string__free_unpacked(request, NULL);
}

static void ReceiveMessage(void)
{
    MsgFrame frame;
    ssize_t size = msgrcv(fromServer, &frame, 8208, 0, 0);
    if (size > 0) {
        logcImpl(1, "Message/ServerMessage.c:4892", "package cmd %d", frame.cmd);
        ServerMessageLock();
        switch ((unsigned int)frame.cmd) {
        case 203:
            OnPidResult(&frame);
            break;
        case 201:
            OnAutoLevelPoint(&frame);
            break;
        case 202:
            OnUpgradeProgress(&frame);
            break;
        case 205:
            OnFileCopyProgress(&frame);
            break;
        case 300:
            OnServerTest(&frame);
            break;
        case 303:
            OnSystemConfig(&frame);
            break;
        case 305:
            OnUpdataPara(&frame);
            break;
        case 307:
            OnDeviceState(&frame);
            break;
        case 333:
            OnPowerLossFile(&frame);
            break;
        case 349:
            OnUpgradeReboot(&frame);
            break;
        case 351:
            OnPrintObjects(&frame);
            break;
        case 353:
            OnMaterialBox(&frame);
            break;
        case 355:
            OnMaintain(&frame);
            break;
        case 309:
            OnGcodeList(&frame);
            break;
        case 311:
            OnGcodeImage(&frame);
            break;
        case 313:
            OnGcodePhoto(&frame);
            break;
        case 315:
            OnNozzlePosition(&frame);
            break;
        case 317:
            OnMaterialPrefer(&frame);
            break;
        case 319:
            OnAutoPidPrefer(&frame);
            break;
        case 327:
            OnWifiInfo(&frame);
            break;
        case 329:
            OnWifiScan(&frame);
            break;
        case 331:
            OnUpgradeInfo(&frame);
            break;
        case 343:
            OnUserCxyInfo(&frame);
            break;
        case 321:
            OnDelayImagePrefer(&frame);
            break;
        case 323:
            OnPowerLossPrefer(&frame);
            break;
        case 325:
            OnAiControlPrefer(&frame);
            break;
        case 335:
            OnPrintWork(&frame);
            break;
        case 339:
            OnUploadLogAns(&frame);
            break;
        case 345:
            OnGsensorExist(&frame);
            break;
        case 347:
            OnBoxSensors(&frame);
            break;
        case 337:
            OnControlPrintAns(&frame);
            break;
        case 5000:
            OnManagerTest(&frame);
            break;
        case 357:
            OnLaserTestImage(&frame);
            break;
        case 359:
            OnAiDetectTestImage(&frame);
            break;
        case 364:
            OnMaterialInfo(&frame);
            break;
        case 363:
            UserGetMaterialBoxConfigAns(&frame);
            break;
        case 308:
            ReadFolder(&frame);
            break;
        case 310:
            OnFolderFilesReq(&frame);
            break;
        case 312:
            OnFolderFilePhotoReq(&frame);
            break;
        case 365:
            OnReport365(&frame);
            break;
        case 367:
            OnGcodeDownload(&frame);
            break;
        case 368:
            OnMesError(&frame);
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:4948", "msg cmd file !!! origin %d, cmd %d\n", frame.origin,
                     frame.cmd);
            break;
        }
        ServerMessageUnlock();
    }
}

static void EmptyMessageQueue(void)
{
    MsgFrame frame;
    ssize_t size;
    while (1) {
        size = msgrcv(fromServer, &frame, 8208, 0, IPC_NOWAIT);
        if (size == -1) {
            logcImpl(1, "Message/ServerMessage.c:4969", "The message queue has been emptied");
            break;
        }
    }
    return;
}

static void DisInitiativeSyncSystemConfig(void)
{
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 302);
    size_t length = 16;
    SendMessageToServer(&frame, length);
}

static void DisInitiativeSyncUpdataPara(void)
{
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 304);
    size_t length = 16;
    SendMessageToServer(&frame, length);
}

static void DisInitiativeSyncDeviceState(void)
{
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 306);
    size_t length = 16;
    SendMessageToServer(&frame, length);
}

static void DisInitiativeSyncPrintWork(void)
{
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 334);
    size_t length = 16;
    SendMessageToServer(&frame, length);
}

static void DisInitiativeSyncPrintObjects(void)
{
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 350);
    size_t length = 16;
    SendMessageToServer(&frame, length);
}

static void DisInitiativeSyncMaterialBox(void)
{
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 352);
    size_t length = 16;
    SendMessageToServer(&frame, length);
}

static void DisInitiativeSyncMaterialBoxConfig(void)
{
    logcImpl(1, "Message/ServerMessage.c:5048", "------------%s", __func__);
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 362);
    size_t length = 16;
    SendMessageToServer(&frame, length);
}

static void DisInitiativeSyncMaintain(void)
{
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 354);
    size_t length = 16;
    SendMessageToServer(&frame, length);
}

static void *MessageThread(void *arg)
{
    (void)arg;
    toServer = msgget(QUEUE_TO_SERVER, QUEUE_FLAGS);
    if (toServer == -1) {
        logcImpl(3, "Message/ServerMessage.c:5077", "create manager msg queue fail\n");
    }
    fromServer = msgget(QUEUE_FROM_SERVER, QUEUE_FLAGS);
    if (fromServer == -1) {
        logcImpl(3, "Message/ServerMessage.c:5082", "create manager msg queue fail\n");
    }
    EmptyMessageQueue();
    DisInitiativeSyncSystemConfig();
    DisInitiativeSyncUpdataPara();
    DisInitiativeSyncDeviceState();
    DisInitiativeSyncPrintWork();
    DisInitiativeSyncPrintObjects();
    DisInitiativeSyncMaterialBox();
    DisInitiativeSyncMaterialBoxConfig();
    DisInitiativeSyncMaintain();
    while (1) {
        ReceiveMessage();
        usleep(10000);
    }
    return NULL;
}

static void SetScreenOn(int on)
{
    char *path = NULL;
    if (on != 0) {
        path = FileManagerGetScreenOnCmd();
    } else {
        path = FileManagerGetScreenOffCmd();
    }
    char output[32] = {0};
    logcImpl(1, "Message/ServerMessage.c:5118", "screen display control = %s", path);
    if (!SystemCmdGetOutput(path, output, sizeof(output))) {
        logcImpl(2, "Message/ServerMessage.c:5121", "set screen value fail !!\n");
    }
}

static void CountFullScreen(void)
{
    if (systemConfig.fullScreen == 0 || deviceState.printState != 1) {
        fullScreenTicks = 0;
        return;
    }
    if (fullScreenTicks <= 3009) {
        fullScreenTicks++;
        if (fullScreenTicks == 3000) {
            logcImpl(1, "Message/ServerMessage.c:5141", "startup full screen ...!");
            ServerMessageLock();
            StartFullScreen(0);
            ServerMessageUnlock();
        }
    }
}

static void CountScreensaver(void)
{
    if (systemConfig.screensaver == 0 || systemConfig.selfTestSw != 0) {
        screenSaverTicks = 0;
        return;
    }
    int limit = systemConfig.screensaver * 6000;
    if (limit + 9 >= screenSaverTicks) {
        screenSaverTicks++;
        if (limit == screenSaverTicks) {
            logcImpl(1, "Message/ServerMessage.c:5166", "startup screen saver ...!");
            ServerMessageLock();
            StartScreensaver(0);
            ServerMessageUnlock();
            SetScreenOn(0);
        }
    }
}

static void *ScreensaverThread(void *arg)
{
    (void)arg;
    while (1) {
        CountFullScreen();
        CountScreensaver();
        usleep(10000);
    }
    return NULL;
}

static void *WatchUdiskThread(void *arg)
{
    (void)arg;
    while (deviceState.scanFileProgress[1] != 100) {
        usleep(10000);
    }
    if (access(FileManagerGetUdiskGcodeFileInfoPath(), F_OK) == 0) {
        if (inotifytools_watch_recursively(FileManagerGetUdiskGcodeFileInfoPath(), IN_CLOSE_WRITE) == 0) {
            logcImpl(2, "Message/ServerMessage.c:5219", "inotifytools_watch_recursively failed\n");
        }
        logcImpl(1, "Message/ServerMessage.c:5223", "test sync udisk file info");
    }
    pthread_detach(pthread_self());
    return NULL;
}

static void WatchUdisk(void)
{
    if (deviceState.udiskMounted[0] != 0) {
        pthread_t thread;
        if (pthread_create(&thread, NULL, WatchUdiskThread, NULL) != 0) {
            logcImpl(3, "Message/ServerMessage.c:5241", "create pthread error!\n");
        }
    } else if (inotifytools_remove_watch_by_filename(FileManagerGetUdiskGcodeFileInfoPath()) == 0) {
        logcImpl(2, "Message/ServerMessage.c:5247", "inotifytools_remove_watch_by_filename failed\n");
    }
}

static void *WatchFilesThread(void *arg)
{
    (void)arg;
    logcImpl(1, "Message/ServerMessage.c:5259", "start get gcode file info");
    if (inotifytools_initialize() == 0) {
        logcImpl(2, "Message/ServerMessage.c:5262", "%s\n", strerror(inotifytools_error()));
    }
    while (deviceState.scanFileProgress[0] != 100) {
        usleep(10000);
    }
    if (inotifytools_watch_recursively(FileManagerGetLocalGcodeFileInfoPath(), IN_CLOSE_WRITE) == 0) {
        logcImpl(2, "Message/ServerMessage.c:5270", "inotifytools_watch_recursively failed\n");
    }
    logcImpl(1, "Message/ServerMessage.c:5274", "test sync local file info");
    logcImpl(1, "Message/ServerMessage.c:5277", "start listening path");
    while (1) {
        struct inotify_event *event = inotifytools_next_event(-1);
        if (event == NULL) {
            sleep(2);
            logcImpl(3, "Message/ServerMessage.c:5284", "File monitoring fails\n");
            continue;
        }
        char path[256] = {0};
        snprintf(path, sizeof(path), "%s%s", inotifytools_filename_from_wd(event->wd), event->name);
        logcImpl(1, "Message/ServerMessage.c:5291", "change path = %s", path);
        switch (event->mask) {
        case IN_CLOSE_WRITE:
            if (strstr(path, FileManagerGetLocalGcodePath()) != NULL) {
                logcImpl(1, "Message/ServerMessage.c:5301", "test sync local file info");
                unsigned char folder = 0;
                ShowFileListChange(1, folder, 1);
            } else if (strstr(path, FileManagerGetUdiskGcodePath()) != NULL) {
                logcImpl(1, "Message/ServerMessage.c:5307", "test sync udisk file info");
            }
            break;
        default:
            logcImpl(1, "Message/ServerMessage.c:5311", "event->mask = %d\n", event->mask);
            break;
        }
    }
    return NULL;
}

int ServerMessageInit(void *arg)
{
    logcImpl(1, "Message/ServerMessage.c:5327", "display server init");
    pthread_mutex_init(&lock, NULL);
    pthread_t messageThread;
    int error = pthread_create(&messageThread, NULL, MessageThread, arg);
    if (error != 0) {
        logcImpl(3, "Message/ServerMessage.c:5335", "create pthread error!\n");
        return 0;
    }
    pthread_t screensaverThread;
    error = pthread_create(&screensaverThread, NULL, ScreensaverThread, arg);
    if (error != 0) {
        logcImpl(3, "Message/ServerMessage.c:5344", "create pthread error!\n");
        return 0;
    }
    pthread_t filesThread;
    error = pthread_create(&filesThread, NULL, WatchFilesThread, arg);
    if (error != 0) {
        logcImpl(3, "Message/ServerMessage.c:5352", "create pthread error!\n");
    }
    return 0;
}

static int SendMessageToSelf(const void *message, size_t length)
{
    if (fromServer == -1) {
        logcImpl(2, "Message/ServerMessage.c:5368", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(fromServer, message, length, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "Message/ServerMessage.c:5375", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

int SendMessageToServer(const void *message, size_t length)
{
    if (toServer == -1) {
        logcImpl(2, "Message/ServerMessage.c:5391", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(toServer, message, length, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "Message/ServerMessage.c:5398", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

int ServerMessageRelease(void)
{
    SystemCmdShmRelease(&printObjectShm);
    SystemCmdShmRelease(&materialBoxShm);
    SystemCmdShmRelease(&deviceStateShm);
    SystemCmdShmRelease(&maintainShm);
    return 0;
}

static int GetGcodeFiles(char *text)
{
    char *cmd = strtok(text, "\t");
    if (cmd == NULL) {
        logcImpl(2, "Message/ServerMessage.c:5428", "no find operate cmd\n");
        return -1;
    }
    switch (*cmd) {
    case '0': {
        char *folder = strtok(NULL, "\t");
        if (folder == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5439", "no find traverse path\n");
            break;
        }
        char *sort = strtok(NULL, "\t");
        if (sort == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5444", "no find sort by\n");
            break;
        }
        if (*folder == 'C') {
            if (folderPath[0] == 0) {
                logcImpl(2, "Message/ServerMessage.c:5452", "First get the root directory file once\n");
                break;
            }
            char *found = strrchr(folderPath, '/');
            if (found != NULL) {
                memset(found, 0, strlen(found));
            }
            if (strstr(folderPath, deviceState.gcodePath) == NULL &&
                strstr(folderPath, deviceState.udiskPath) == NULL) {
                logcImpl(2, "Message/ServerMessage.c:5462", "The path does not meet the requirements, path = %s\n",
                         folderPath);
                break;
            }
        } else if (*folder != 'D') {
            memset(folderPath, 0, sizeof(folderPath));
            if (*folder == 'A') {
                strcat(folderPath, deviceState.gcodePath);
            } else if (*folder == 'B') {
                strcat(folderPath, deviceState.udiskPath);
            } else if (isdigit(*folder)) {
                GetFolderFilePath(folderPath, atoi(folder));
                logcImpl(1, "Message/ServerMessage.c:5480", "choose dir path = %s", folderPath);
            } else {
                strcat(folderPath, deviceState.gcodePath);
            }
        }
        int traverseSort = 1;
        switch (*sort) {
        case '0':
            traverseSort = 1;
            break;
        case '1':
            traverseSort = 7;
            break;
        case '2':
            traverseSort = 4;
            break;
        case '3':
            traverseSort = 2;
            break;
        case '4':
            traverseSort = 8;
            break;
        case '5':
            traverseSort = 3;
            break;
        }
        logcImpl(1, "Message/ServerMessage.c:5497", "traverse sort = %d, path = %s", traverseSort, folderPath);
        GetGcodeFIleList getGcodeFIleList = GET_GCODE_FILE_LIST__INIT;
        getGcodeFIleList.has_path = 1;
        getGcodeFIleList.path.data = (uint8_t *)folderPath;
        getGcodeFIleList.path.len = strlen(folderPath) + 1;
        getGcodeFIleList.has_sort = 1;
        getGcodeFIleList.sort = traverseSort;
        unsigned char packed[8192] = {0};
        size_t len = get_gcode_file_list__pack(&getGcodeFIleList, packed);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY_SERVER, 308, packed, len);
        size_t length = len + 16;
        SendMessageToSelf(&frame, length);
        break;
    }
    case '1': {
        char *first = strtok(NULL, "\t");
        if (first == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5518", "no find start id\n");
            break;
        }
        char *last = strtok(NULL, "\t");
        if (last == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5523", "no find end id\n");
            break;
        }
        unsigned int fileListStartId = atoi(first);
        unsigned int fileListEndId = atoi(last);
        logcImpl(1, "Message/ServerMessage.c:5530", "fileListStartId = %d, fileListEndId = %d", fileListStartId,
                 fileListEndId);
        if (fileListStartId > fileListEndId) {
            logcImpl(1, "Message/ServerMessage.c:5535", "select id Scope error; start = %d, end = %d\n",
                     fileListStartId, fileListEndId);
            break;
        }
        LocalGcodeInfo localGcodeInfo = LOCAL_GCODE_INFO__INIT;
        localGcodeInfo.has_optstart = 1;
        localGcodeInfo.optstart = fileListStartId;
        localGcodeInfo.has_optend = 1;
        localGcodeInfo.optend = fileListEndId;
        unsigned char packed[8192] = {0};
        size_t len = local_gcode_info__pack(&localGcodeInfo, packed);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY_SERVER, 310, packed, len);
        size_t length = len + 16;
        SendMessageToSelf(&frame, length);
        break;
    }
    case '2': {
        char *para = strtok(NULL, "\t");
        if (para == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5557", "no find get para\n");
            break;
        }
        unsigned int id = atoi(para);
        logcImpl(1, "Message/ServerMessage.c:5563", "user select gcode file id = %d", id);
        char path[4096] = {0};
        GetFolderFilePath(path, id);
        logcImpl(1, "Message/ServerMessage.c:5569", "choose print file = %s", path);
        SendString sendString = SEND_STRING__INIT;
        sendString.str.data = (uint8_t *)path;
        sendString.str.len = strlen(path) + 1;
        unsigned char packed[8192] = {0};
        size_t len = send_string__pack(&sendString, packed);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY_SERVER, 312, packed, len);
        size_t length = len + 16;
        SendMessageToSelf(&frame, length);
        break;
    }
    case '5':
        ShowPrintRecord(0);
        break;
    case '6':
        ShowPrepareStage(0);
        break;
    case '7': {
        logcImpl(1, "Message/ServerMessage.c:5597", "start get multicolor data");
        char *para = strtok(NULL, "\t");
        if (para == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5601", "no find get para\n");
            break;
        }
        unsigned int id = atoi(para);
        logcImpl(1, "Message/ServerMessage.c:5606", "user select gcode file id = %d", id);
        if (folderFiles != NULL && id <= json_object_array_length(folderFiles)) {
            struct json_object *item = json_object_array_get_idx(folderFiles, id - 1);
            if (item != NULL) {
                struct json_object *customTypes = SystemCmdJsonGet(item, "custom_types", json_type_int);
                if (customTypes != NULL && json_object_get_int(customTypes) == 1) {
                    ParseFileColors(item);
                } else {
                    logcImpl(2, "Message/ServerMessage.c:5618", "Not an ordinary file, file id = %d\n", id);
                }
            }
        }
        break;
    }
    default:
        logcImpl(2, "Message/ServerMessage.c:5624", "Error control instruction\n");
        break;
    }
    return -1;
}

static bool FindSubFile(struct json_object *folder, const char *path, struct json_object **file)
{
    struct json_object *type = json_object_object_get(folder, "type");
    struct json_object *file3 = NULL;
    if (json_object_get_int(type) == 4) {
        file3 = json_object_object_get(folder, "file");
        if (file3 != NULL) {
            for (int i = 0; (size_t)i < json_object_array_length(file3); i++) {
                struct json_object *item = json_object_array_get_idx(file3, i);
                struct json_object *filePath = json_object_object_get(item, "path");
                if (filePath != NULL && strcmp(json_object_get_string(filePath), path) == 0) {
                    *file = item;
                    return 1;
                }
                FindSubFile(item, path, file);
            }
        }
    }
    return 0;
}

static int GetHistory(char *text)
{
    char *cmd = strtok(text, "\t");
    if (cmd == NULL) {
        logcImpl(2, "Message/ServerMessage.c:5663", "no find operate cmd\n");
        return -1;
    }
    switch (*cmd) {
    case '0':
        ShowHistoryCount(0);
        break;
    case '1': {
        char *first = strtok(NULL, "\t");
        if (first == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5679", "no find start id\n");
            break;
        }
        char *last = strtok(NULL, "\t");
        if (last == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5684", "no find end id\n");
            break;
        }
        unsigned int historyStartId = atoi(first);
        unsigned int historyEndId = atoi(last);
        logcImpl(1, "Message/ServerMessage.c:5691", "historyStartId = %d, historyEndId = %d", historyStartId,
                 historyEndId);
        if (historyStartId > historyEndId) {
            logcImpl(1, "Message/ServerMessage.c:5696", "select id Scope error; start = %d, end = %d\n", historyStartId,
                     historyEndId);
            break;
        }
        ShowHistory(historyStartId, historyEndId);
        break;
    }
    case '2': {
        char *para = strtok(NULL, "\t");
        if (para == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5707", "no find set para\n");
            break;
        }
        unsigned int id = atoi(para);
        logcImpl(1, "Message/ServerMessage.c:5712", "dis set start print, file id = %d", id);
        logcImpl(1, "Message/ServerMessage.c:5714", "get history record from file");
        if (access(FileManagerGetPrintHistoryRecordPath(), F_OK) != 0) {
            logcImpl(2, "Message/ServerMessage.c:5717", "no history record\n");
            break;
        }
        struct json_object *root = json_object_from_file(FileManagerGetPrintHistoryRecordPath());
        if (root == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5723", "read json object fail\n");
            break;
        }
        struct json_object *list = json_object_object_get(root, "list");
        if (list == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5729", "read list object fail\n");
            json_object_put(root);
            break;
        }
        struct json_object *item = json_object_array_get_idx(list, id - 1);
        if (item == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5736", "read history object fail\n");
            json_object_put(root);
            break;
        }
        struct json_object *filename = json_object_object_get(item, "filename");
        if (filename == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5744", "read name object fail\n");
            json_object_put(root);
            break;
        }
        struct json_object *filemd5 = SystemCmdJsonGet(item, "filemd5", json_type_string);
        if (filemd5 == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5751", "read md5 object fail\n");
            json_object_put(root);
            break;
        }
        char path[4096] = {0};
        strcat(path, json_object_get_string(filename));
        char md5[256] = {0};
        strcat(md5, json_object_get_string(filemd5));
        json_object_put(root);
        logcImpl(1, "Message/ServerMessage.c:5764", "get historyfile from local file,%s", path);
        if (access(path, F_OK) != 0) {
            logcImpl(2, "Message/ServerMessage.c:5766", "gcode file no exist\n");
            break;
        }
        if (access(FileManagerGetLocalGcodeFileInfoPath(), F_OK) != 0) {
            logcImpl(2, "Message/ServerMessage.c:5772", "no local record\n");
            break;
        }
        struct json_object *files = json_object_from_file(FileManagerGetLocalGcodeFileInfoPath());
        if (files == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5778", "read json object fail\n");
            break;
        }
        char answer[1024] = {0};
        strcat(answer, "22\t");
        for (int i = 0; (size_t)i < json_object_array_length(files); i++) {
            struct json_object *file;
            file = json_object_array_get_idx(files, i);
            FindSubFile(file, path, &file);
            struct json_object *field = json_object_object_get(file, "path");
            if (strcmp(json_object_get_string(field), path) == 0) {
                field = json_object_object_get(file, "name");
                const char *name = json_object_get_string(field);
                strcat(answer, name);
                strcat(answer, "\t");
                field = json_object_object_get(file, "bedTemp");
                const char *bedTemp = json_object_get_string(field);
                strcat(answer, bedTemp);
                strcat(answer, "\t");
                field = json_object_object_get(file, "nozzleTemp");
                const char *nozzleTemp = json_object_get_string(field);
                strcat(answer, nozzleTemp);
                strcat(answer, "\t");
                field = json_object_object_get(file, "timeCost");
                const char *timeCost = json_object_get_string(field);
                strcat(answer, timeCost);
                strcat(answer, "\t");
                struct json_object *filamentWeight = json_object_object_get(file, "filamentWeight");
                if (filamentWeight != NULL && json_object_is_type(filamentWeight, json_type_string)) {
                    if (*json_object_get_string(filamentWeight) != 0) {
                        char text[json_object_get_string_len(filamentWeight) + 1];
                        memset(text, 0, json_object_get_string_len(filamentWeight) + 1);
                        strcpy(text, json_object_get_string(filamentWeight));
                        float weight = SumFilamentWeights(text);
                        int grams = (int)weight;
                        if (weight - (float)grams >= 0.5f) {
                            grams++;
                        }
                        sprintf(&answer[strlen(answer)], "%d", grams);
                    } else {
                        struct json_object *consumables = json_object_object_get(file, "consumables");
                        if (consumables != NULL && json_object_is_type(consumables, json_type_int)) {
                            float length = (float)json_object_get_int(consumables) / 10.0f;
                            int grams = FilamentGrams(length);
                            sprintf(&answer[strlen(answer)], "%d", grams);
                        } else {
                            logcImpl(2, "Message/ServerMessage.c:5842", "get consumables obj fail\n");
                        }
                    }
                } else {
                    struct json_object *consumables = json_object_object_get(file, "consumables");
                    if (consumables != NULL && json_object_is_type(consumables, json_type_int)) {
                        float length = (float)json_object_get_int(consumables) / 10.0f;
                        int grams = FilamentGrams(length);
                        sprintf(&answer[strlen(answer)], "%d", grams);
                    } else {
                        logcImpl(2, "Message/ServerMessage.c:5855", "get consumables obj fail\n");
                    }
                }
                strcat(answer, "\t");
                field = json_object_object_get(file, "preview");
                const char *preview = json_object_get_string(field);
                strcat(answer, preview);
                strcat(answer, "\t");
                strcat(answer, para);
                strcat(answer, "\t");
                field = json_object_object_get(file, "material");
                const char *material = json_object_get_string(field);
                strcat(answer, material);
                strcat(answer, "\t");
                field = json_object_object_get(file, "fileCheckResult");
                int problem = json_object_get_int(field);
                sprintf(&answer[strlen(answer)], "%d", problem);
                strcat(answer, "\t");
                char fileMd5[256] = {0};
                SystemCmdGetFileMd5(path, fileMd5);
                if (strcmp(md5, fileMd5) == 0) {
                    strcat(answer, "0");
                } else {
                    strcat(answer, "1");
                }
                if (file != NULL) {
                    struct json_object *customTypes = SystemCmdJsonGet(file, "custom_types", json_type_int);
                    if (customTypes != NULL && json_object_get_int(customTypes) == 1) {
                        ParseFileColors(file);
                    } else {
                        logcImpl(2, "Message/ServerMessage.c:5897", "Not an ordinary file, file name = %s\n", name);
                    }
                }
                break;
            }
        }
        json_object_put(files);
        ShowState(UI_GET_DEV_GCODE_FILE_PATH, strlen(answer) + 1, answer);
        break;
    }
    default:
        logcImpl(2, "Message/ServerMessage.c:5908", "Error control instruction\n");
        break;
    }
    return -1;
}

static int GetDelayImages(char *text)
{
    char *cmd = strtok(text, "\t");
    if (cmd == NULL) {
        logcImpl(2, "Message/ServerMessage.c:5924", "no find operate cmd\n");
        return -1;
    }
    switch (*cmd) {
    case '0':
        ShowDelayImageCount(0);
        break;
    case '1': {
        char *first = strtok(NULL, "\t");
        if (first == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5940", "no find start id\n");
            break;
        }
        char *last = strtok(NULL, "\t");
        if (last == NULL) {
            logcImpl(2, "Message/ServerMessage.c:5945", "no find end id\n");
            break;
        }
        unsigned int imageStartId = atoi(first);
        unsigned int imageEndId = atoi(last);
        logcImpl(1, "Message/ServerMessage.c:5952", "imageStartId = %d, imageEndId = %d", imageStartId, imageEndId);
        if (imageStartId > imageEndId) {
            logcImpl(1, "Message/ServerMessage.c:5957", "select id Scope error; start = %d, end = %d\n", imageStartId,
                     imageEndId);
            break;
        }
        ShowDelayImages(imageStartId, imageEndId);
        break;
    }
    default:
        logcImpl(2, "Message/ServerMessage.c:5963", "Error control instruction\n");
        break;
    }
    return -1;
}

int GetPrinter(GetItem item, unsigned int length, const char *data)
{
    getItem = item;
    getLength = length;
    memset(getText, 0, sizeof(getText));
    memcpy(getText, data, length >= sizeof(getText) - 1 ? sizeof(getText) - 1 : length);
    char text[1024] = {0};
    if (data != NULL) {
        memcpy(text, data, length);
        logcImpl(1, "Message/ServerMessage.c:5990", "GetPrinter flag = %d, len = %d, get cmd data = %s", item, length,
                 text);
    } else {
        logcImpl(1, "Message/ServerMessage.c:5994", "GetPrinter flag = %d, len = %d", item, length);
    }
    switch (item) {
    case UI_GET_DEV_GCODE_FILE_PATH:
        logcImpl(1, "Message/ServerMessage.c:6001", "UI_GET_DEV_GCODE_FILE_PATH");
        switch (text[0]) {
        case '1':
            GetGcodeFiles(&text[1]);
            break;
        case '2':
            GetHistory(&text[1]);
            break;
        case '3':
            GetDelayImages(&text[1]);
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:6007", "Error control instruction\n");
            break;
        }
        break;
    case UI_GET_DEV_AXIS_RECOUP_DATA:
        logcImpl(1, "Message/ServerMessage.c:6013", "UI_GET_DEV_AXIS_RECOUP_DATA");
        ShowZAxisOffset(0);
        break;
    case UI_GET_CUR_HOTEND_BED_TEMP:
        logcImpl(1, "Message/ServerMessage.c:6019", "UI_GET_CUR_HOTEND_BED_TEMP");
        ShowTemps(0);
        break;
    case UI_GET_CUR_NOZZLE_XYZ_LOCAL:
        logcImpl(1, "Message/ServerMessage.c:6025", "UI_GET_CUR_NOZZLE_XYZ_LOCAL");
        ShowNozzlePosition(0);
        break;
    case UI_GET_PLA_ABS_WARM_UP_TEMP: {
        logcImpl(1, "Message/ServerMessage.c:6033", "UI_GET_PLA_ABS_WARM_UP_TEMP");
        MaterialPrefer *heat;
        heat = malloc(44);
        material_prefer__init(heat);
        switch (text[0]) {
        case '0':
            heat->id = 1;
            break;
        case '1':
            heat->id = 2;
            break;
        case '2':
            heat->id = 3;
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:6042", "Error control instruction\n");
            break;
        }
        MaterialPreferList materialPreferList = MATERIAL_PREFER_LIST__INIT;
        materialPreferList.n_list = 1;
        materialPreferList.list = &heat;
        unsigned char packed[8192] = {0};
        size_t len = material_prefer_list__pack(&materialPreferList, packed);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY_SERVER, 316, packed, len);
        size_t size = len + 16;
        SendMessageToServer(&frame, size);
        free(heat);
        break;
    }
    case UI_GET_DEVICE_CONFIG_STATE:
        logcImpl(1, "Message/ServerMessage.c:6058", "UI_GET_DEVICE_CONFIG_STATE");
        switch (text[0]) {
        case '0':
            ShowFanSpeeds(0);
            break;
        case '1':
            ShowLightSwitch(0);
            break;
        case '2':
            ShowWifiSwitch(0);
            break;
        case '4':
            ShowAutoPowerOff(0);
            break;
        case '7':
            ShowFilamentSensorState(0);
            break;
        case '8':
            ShowPowerLossSwitch(0);
            break;
        case '9':
            ShowSelfTestSwitch(0);
            break;
        case 'a':
            ShowSoundSwitch(0);
            break;
        case 'b':
            ShowScreensaver(0);
            break;
        case 'c':
            ShowThemeMode(0);
            break;
        case 'd':
            ShowMotorLock(0);
            break;
        case 'e':
            ShowScreenValue(0);
            break;
        case 'h':
            ShowSoundSize(0);
            break;
        case 'i':
            ShowSoundEffect(0);
            break;
        case 'j':
            ShowFullScreen(0);
            break;
        case 'l':
            ShowQuietMode(0);
            break;
        case 'm':
            ShowTimeZone(0);
            break;
        case 'n':
            ShowServerConfig(0);
            break;
        case 'o':
            ShowUpgradeRemind(0);
            break;
        case 'p':
            ShowServerLocal(0);
            break;
        case 'q':
            ShowAgreePrivacy(0);
            break;
        case 's':
            ShowDataCollect(0);
            break;
        case 't':
            ShowSmartLightSwitch(0);
            break;
        case 'u':
            ShowDarkUpgradeSwitch(0);
            break;
        case 'C':
            ShowFactoryTestType(0);
            break;
        }
        break;
    case UI_GET_CURRENT_WIFI_INFO:
        logcImpl(1, "Message/ServerMessage.c:6091", "UI_GET_CURRENT_WIFI_INFO");
        switch (text[0]) {
        case '1': {
            MsgFrame frame;
            MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 326);
            size_t size = 16;
            SendMessageToServer(&frame, size);
            break;
        }
        case '2': {
            MsgFrame frame;
            MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 328);
            size_t size = 16;
            SendMessageToServer(&frame, size);
            break;
        }
        default:
            logcImpl(2, "Message/ServerMessage.c:6104", "Error control instruction\n");
            break;
        }
        break;
    case UI_GET_AUTO_LEVELING_DATA:
        logcImpl(1, "Message/ServerMessage.c:6110", "UI_GET_AUTO_LEVELING_DATA");
        switch (text[0]) {
        case '4':
            ShowLevelPoints(0);
            break;
        case '5':
            ShowCrTouchState(0);
            break;
        case '7':
            ShowBedMesh(0);
            break;
        case '9':
            ShowBedMeshInfo(0);
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:6118", "Error control instruction\n");
            break;
        case '6':
            break;
        }
        break;
    case UI_GET_DEV_SPORTS_PARAMETER:
        logcImpl(1, "Message/ServerMessage.c:6124", "UI_GET_DEV_SPORTS_PARAMETER");
        switch (text[0]) {
        case '1':
            ShowMotionPara(1);
            break;
        case '2':
            ShowMotionPara(2);
            break;
        case '3':
            ShowMotionPara(3);
            break;
        case '4':
            ShowMotionPara(4);
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:6131", "Error control instruction\n");
            break;
        }
        break;
    case UI_GET_ORGIN_OFFSET_DATA:
        logcImpl(1, "Message/ServerMessage.c:6137", "UI_GET_ORGIN_OFFSET_DATA");
        ShowHomingOrigin(0);
        break;
    case UI_GET_AUTO_PID_PARA: {
        logcImpl(1, "Message/ServerMessage.c:6143", "UI_GET_AUTO_PID_PARA");
        TempAutoPidPrefer *pid;
        pid = malloc(44);
        temp_auto_pid_prefer__init(pid);
        switch (text[0]) {
        case '0':
            pid->id = 1;
            break;
        case '1':
            pid->id = 2;
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:6151", "Error control instruction\n");
            break;
        }
        TempAutoPidPreferList tempAutoPidPreferList = TEMP_AUTO_PID_PREFER_LIST__INIT;
        tempAutoPidPreferList.n_list = 1;
        tempAutoPidPreferList.list = &pid;
        unsigned char packed[8192] = {0};
        size_t len = temp_auto_pid_prefer_list__pack(&tempAutoPidPreferList, packed);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY_SERVER, 318, packed, len);
        size_t size = len + 16;
        SendMessageToServer(&frame, size);
        free(pid);
        break;
    }
    case UI_GET_TEMP_PID_PARA:
        logcImpl(1, "Message/ServerMessage.c:6167", "UI_GET_TEMP_PID_PARA");
        ShowPidPara(0);
        break;
    case UI_GET_CURRENT_PRINT_STATE:
        logcImpl(1, "Message/ServerMessage.c:6173", "UI_GET_CURRENT_PRINT_STATE");
        switch (text[0]) {
        case '0':
            ShowDevicePrintState(0);
            break;
        case '1':
            ShowPrintProgress(0);
            break;
        }
        break;
    case UI_GET_PRINT_DOUBLE_SPEED:
        logcImpl(1, "Message/ServerMessage.c:6183", "UI_GET_PRINT_DOUBLE_SPEED");
        ShowSpeed(0);
        break;
    case UI_GET_CURRENT_LANGUAGE:
        logcImpl(1, "Message/ServerMessage.c:6189", "UI_GET_CURRENT_LANGUAGE");
        ShowSystemLanguage(0);
        break;
    case UI_GET_HOT_BED_SIZE:
        logcImpl(1, "Message/ServerMessage.c:6195", "UI_GET_HOT_BED_SIZE");
        ShowBedSize(0);
        break;
    case UI_GET_REPEAT_PRINT_TIMES:
        logcImpl(1, "Message/ServerMessage.c:6201", "UI_GET_REPEAT_PRINT_TIMES");
        break;
    case UI_GET_DEVICE_ALL_INFO:
        logcImpl(1, "Message/ServerMessage.c:6206", "UI_GET_DEVICE_ALL_INFO");
        ShowDeviceInfo(0);
        break;
    case UI_GET_CXY_BINDING_QRCODE:
        logcImpl(1, "Message/ServerMessage.c:6212", "UI_GET_CXY_BINDING_QRCODE");
        switch (text[0]) {
        case '1':
            ShowBindQrcode(0);
            break;
        case '2':
            ShowUserServiceQrcode(0);
            break;
        }
        break;
    case UI_GET_PRINT_FLOW_PARA:
        logcImpl(1, "Message/ServerMessage.c:6222", "UI_GET_PRINT_FLOW_PARA");
        ShowFlow(0);
        break;
    case UI_GET_HOME_AXES_STATE:
        logcImpl(1, "Message/ServerMessage.c:6228", "UI_GET_HOME_AXES_STATE");
        ShowHomed(0);
        break;
    case UI_GET_DEVICE_UPGRADE_INFO: {
        logcImpl(1, "Message/ServerMessage.c:6234", "UI_GET_DEVICE_UPGRADE_INFO");
        UpgradeInfoList upgradeInfoList;
        UpgradeInfo upgrades[8];
        UpgradeInfo *list[8];
        for (int i = 0; i <= 7; i++) {
            list[i] = &upgrades[i];
        }
        int count = 0;
        switch (text[0]) {
        case '1':
        case '2': {
            UpgradeInfo *upgrade = list[count++];
            upgrade_info__init(upgrade);
            upgrade->devicetype = 0;
            break;
        }
        case '3':
        case '4': {
            UpgradeInfo *upgrade = list[count++];
            upgrade_info__init(upgrade);
            upgrade->devicetype = 1;
            break;
        }
        case '5':
        case '6': {
            long selectId = strtol(&text[1], NULL, 16);
            logcImpl(1, "Message/ServerMessage.c:6260", "selectId = %d", selectId);
            if ((selectId & 1) != 0) {
                UpgradeInfo *upgrade = list[count++];
                upgrade_info__init(upgrade);
                upgrade->devicetype = 4;
            }
            if ((selectId & 2) != 0) {
                UpgradeInfo *upgrade = list[count++];
                upgrade_info__init(upgrade);
                upgrade->devicetype = 5;
            }
            if ((selectId & 4) != 0) {
                UpgradeInfo *upgrade = list[count++];
                upgrade_info__init(upgrade);
                upgrade->devicetype = 6;
            }
            if ((selectId & 8) != 0) {
                UpgradeInfo *upgrade = list[count++];
                upgrade_info__init(upgrade);
                upgrade->devicetype = 7;
            }
            break;
        }
        default:
            logcImpl(2, "Message/ServerMessage.c:6285", "Error control instruction\n");
            break;
        }
        upgradeInfoList = (UpgradeInfoList)UPGRADE_INFO_LIST__INIT;
        if ((text[0] & 1) != 0) {
            upgradeInfoList.n_ota = count;
            upgradeInfoList.ota = list;
        } else {
            upgradeInfoList.n_local = count;
            upgradeInfoList.local = list;
        }
        unsigned char packed[8192] = {0};
        size_t len = upgrade_info_list__pack(&upgradeInfoList, packed);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY_SERVER, 330, packed, len);
        size_t size = len + 16;
        SendMessageToServer(&frame, size);
        break;
    }
    case UI_GET_DEVICE_STATE_PUSH:
        logcImpl(1, "Message/ServerMessage.c:6307", "UI_GET_DEVICE_STATE_PUSH");
        switch (text[0]) {
        case '3': {
            MultiGsensor multiGsensor = MULTI_GSENSOR__INIT;
            switch (text[1]) {
            case '1':
                multiGsensor.has_multi_gsensor_all = 1;
                break;
            case '2':
                multiGsensor.has_multi_gsensor_x = 1;
                break;
            case '3':
                multiGsensor.has_multi_gsensor_y = 1;
                break;
            default:
                multiGsensor.has_multi_gsensor_all = 1;
                break;
            }
            unsigned char packed[8192] = {0};
            size_t len = multi_gsensor__pack(&multiGsensor, packed);
            MsgFrame frame;
            MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY_SERVER, 344, packed, len);
            size_t size = len + 16;
            SendMessageToServer(&frame, size);
            break;
        }
        case '4':
            ShowUdiskState(0);
            break;
        case '5':
            ShowCameraState(0);
            break;
        case '6': {
            MsgFrame frame;
            MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 342);
            size_t size = 16;
            SendMessageToServer(&frame, size);
            break;
        }
        case '7':
            ShowKlipperState(0);
            break;
        case '8':
            ShowFanStates(0);
            break;
        case '9':
            ShowFanFeedback(0);
            break;
        case 'a':
            ShowLaserState(0);
            break;
        case 'b':
            ShowLaserCalibration(0);
            break;
        case 'c':
            OnPrintObjects(NULL);
            break;
        case 'd':
            ShowScanProgress(0);
            break;
        case 'e':
            OnMaterialBox(NULL);
            break;
        case 'f':
            ShowBeltTension(0);
            break;
        case 'i':
            ShowLastZResult(0);
            break;
        case 'j':
            ShowCutPosition(0);
            break;
        case 'k':
            ShowCutState(0);
            break;
        case 'n':
            OnMaintain(NULL);
            break;
        case 'o':
            ShowNozzleSize(0);
            break;
        case 'p': {
            MutableTypeData mutableTypeData = MUTABLE_TYPE_DATA__INIT;
            unsigned char packed[8192] = {0};
            size_t len = mutable_type_data__pack(&mutableTypeData, packed);
            MsgFrame frame;
            MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY_SERVER, 346, packed, len);
            size_t size = len + 16;
            SendMessageToServer(&frame, size);
            break;
        }
        case 'r':
            DisSend366();
            break;
        case 'u':
            ShowHotbedWait(0);
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:6371", "Error control instruction\n");
            break;
        }
        break;
    case UI_GET_CAMERA_PARAMETERS: {
        logcImpl(1, "Message/ServerMessage.c:6377", "UI_GET_CAMERA_PARAMETERS");
        MsgFrame frame;
        MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 320);
        size_t size = 16;
        SendMessageToServer(&frame, size);
        break;
    }
    case UI_GET_POWER_LOSS_PARA:
        logcImpl(1, "Message/ServerMessage.c:6384", "UI_GET_POWER_LOSS_PARA");
        switch (text[0]) {
        case '1': {
            MsgFrame frame;
            MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 322);
            size_t size = 16;
            SendMessageToServer(&frame, size);
            break;
        }
        default:
            logcImpl(2, "Message/ServerMessage.c:6393", "Error control instruction\n");
            break;
        }
        break;
    case UI_GET_AI_CONTROL_PARA:
        logcImpl(1, "Message/ServerMessage.c:6399", "UI_GET_AI_CONTROL_PARA");
        switch (text[0]) {
        case '1': {
            MsgFrame frame;
            MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_DISPLAY_SERVER, 324);
            size_t size = 16;
            SendMessageToServer(&frame, size);
            break;
        }
        default:
            logcImpl(2, "Message/ServerMessage.c:6408", "Error control instruction\n");
            break;
        }
        break;
    case UI_GET_XYZ_AXIS_RANGE:
        logcImpl(1, "Message/ServerMessage.c:6414", "UI_GET_XYZ_AXIS_RANGE");
        switch (text[0]) {
        case '1':
            ShowAxisRange(0);
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:6418", "Error control instruction\n");
            break;
        }
        break;
    case UI_GET_MATERIAL_BOX_CONFIG:
        logcImpl(1, "Message/ServerMessage.c:6424", "UI_GET_MATERIAL_BOX_CONFIG");
        ShowCfsSwitch(text[0]);
        break;
    default:
        logcImpl(2, "Message/ServerMessage.c:6431", "ui get data cmd fail!; cmd = [%d]\n", item);
        break;
    }
    return 0;
}

static bool SetMaterialPrefer(int id, MaterialPrefer *prefer, char *text)
{
    prefer->id = id;
    switch (*text) {
    case '1':
        prefer->has_hotendtemp = 1;
        prefer->hotendtemp = (int)atof(&text[1]);
        break;
    case '2':
        prefer->has_bedtemp = 1;
        prefer->bedtemp = (int)atof(&text[1]);
        break;
    }
    return 0;
}

static void DisExportLogState(int state, int progress)
{
    ExportLogState exportLogState = EXPORT_LOG_STATE__INIT;
    exportLogState.state = state;
    exportLogState.progress = progress;
    unsigned char packed[8192] = {0};
    size_t len = export_log_state__pack(&exportLogState, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY_SERVER, 206, packed, len);
    size_t length = len + 16;
    SendMessageToServer(&frame, length);
}

static void OnLogCopied(int percent, int total)
{
    (void)total;
    logcImpl(1, "Message/ServerMessage.c:6488", "export log progress = %d", percent);
    DisExportLogState(2, percent);
}

static void StopLogPacking(void)
{
    if (!logExporting) {
        return;
    }
    if (deviceState.exportLogState == 1) {
        system("killall -9 7z");
    }
}

void CancelLogExport(void)
{
    if (!logExporting) {
        return;
    }
    logExportCancelled = 1;
    if (deviceState.exportLogState == 1) {
        system("killall -9 7z");
    }
    if (deviceState.exportLogState == 2) {
        CopyFileCancel();
    }
    DisExportLogState(5, 0);
}

static void OnLogPacked(int percent)
{
    DisExportLogState(1, percent);
}

static void *ExportLogThread(void *arg)
{
    (void)arg;
    DisExportLogState(1, 0);
    char *folder = NULL;
    if (exportLogFolder[0] != 0) {
        folder = exportLogFolder;
    } else {
        folder = deviceState.udiskPath;
    }
    struct timeval now;
    gettimeofday(&now, NULL);
    struct tm *tm = localtime(&now.tv_sec);
    char target[256] = {0};
    snprintf(target, sizeof(target), "%s/%d-%02d-%02d_%02d-%02d-%02d_creality_log.7z", folder, tm->tm_year + 1900,
             tm->tm_mon + 1, tm->tm_mday, tm->tm_hour, tm->tm_min, tm->tm_sec);
    logcImpl(1, "Message/ServerMessage.c:6556", "7z savePath = %s", target);
    SystemCmdWriteDeviceInfo(FileManagerGetTmpReadmeSystemInfoPath());
    SystemCmdRemoveLogArchives();
    char cmd[512] = {0};
    snprintf(cmd, sizeof(cmd), FileManagerGetZipLogsPasswordCmd(), LOG_ARCHIVE_PASSWORD,
             FileManagerGetExportLog7zPath(), FileManagerGetLogPath(), FileManagerGetPrinterDataLogsPath(),
             FileManagerGetVarLogMessagesPath(), FileManagerGetConfigPath(), FileManagerGetTmpReadmeSystemInfoPath(),
             FileManagerGetHistoryPath(), FileManagerGetFaultCodePath(), "/tmp/mcu_update.log",
             FileManagerGetPrinterCfgPath(), FileManagerGetSwupdateLogPath());
    logcImpl(1, "Message/ServerMessage.c:6569", "export log cmd = %s\n", cmd);
    int res = CompressFile(cmd, OnLogPacked);
    if (res != 0) {
        logcImpl(2, "Message/ServerMessage.c:6574", "system fail! res = %d", res);
        DisExportLogState(4, 0);
    } else if (!logExportCancelled) {
        logcImpl(1, "Message/ServerMessage.c:6578", "export log result = %d\n", res);
        if (access(deviceState.udiskPath, F_OK) != 0) {
            logcImpl(2, "Message/ServerMessage.c:6581", "U disk no exist \n");
            ShowLogCopying(6, 0);
            DisExportLogState(4, 0);
        } else {
            DisExportLogState(2, 0);
            int result = CopyFileWithProgress(FileManagerGetExportLog7zPath(), target, OnLogCopied, 0);
            system("sync");
            if (result == 0) {
                DisExportLogState(3, 0);
            } else if (!logExportCancelled) {
                DisExportLogState(4, 0);
            }
        }
        if (access(FileManagerGetExportLog7zPath(), F_OK) == 0) {
            remove(FileManagerGetExportLog7zPath());
        }
    }
    logExporting = 0;
    pthread_detach(pthread_self());
    return NULL;
}

static void ExportLog(const char *folder)
{
    if (access(deviceState.udiskPath, F_OK) != 0) {
        logcImpl(2, "Message/ServerMessage.c:6613", "U disk no exist \n");
        ShowLogCopying(6, 0);
        return;
    }
    if (logExporting) {
        logcImpl(2, "Message/ServerMessage.c:6620", "log output runing!!\n");
        return;
    }
    logExporting = 1;
    logExportCancelled = 0;
    bzero(exportLogFolder, sizeof(exportLogFolder));
    strcat(exportLogFolder, folder);
    pthread_t thread;
    if (pthread_create(&thread, NULL, ExportLogThread, NULL) != 0) {
        logcImpl(3, "Message/ServerMessage.c:6633", "create pthread error!\n");
        ShowLogCopying(4, 0);
        return;
    }
}

int GetFilePathById(char *path, int id)
{
    int lines = 0;
    struct json_object *info = FindFileInfo(FileManagerGetTmpGcodeFileInfoPath(), id, &lines);
    if (info == NULL) {
        logcImpl(2, "Message/ServerMessage.c:6651", "get json object fail\n");
        return -1;
    }
    struct json_object *fileName = json_object_object_get(info, "fileName");
    if (fileName == NULL) {
        logcImpl(2, "Message/ServerMessage.c:6658", "read name object fail\n");
        json_object_put(info);
        return -1;
    }
    if (strlen(json_object_get_string(fileName)) > 4096) {
        logcImpl(2, "Message/ServerMessage.c:6665", "file name too long\n");
        json_object_put(info);
        return -1;
    }
    strcat(path, json_object_get_string(fileName));
    json_object_put(info);
    return 0;
}

static void OnGcodeCopied(int percent, int total)
{
    (void)total;
    int progress = (int)((double)(copyIndex * (100 / copyCount)) + (double)percent / (double)copyCount);
    char text[100] = {0};
    snprintf(text, sizeof(text), "12\t%d", progress);
    ServerMessageLock();
    ShowResult(UI_SET_START_PRINT_FILE, strlen(text) + 1, text);
    ServerMessageUnlock();
}

static void *CopyGcodeThread(void *arg)
{
    (void)arg;
    if (copyTarget == NULL) {
        logcImpl(2, "Message/ServerMessage.c:6702", "gcode copy target path fail\n");
        return NULL;
    }
    char isDone = 1;
    int result = -1;
    for (int i = 0; i < copyCount; i++) {
        copyIndex = i;
        char path[4096] = {0};
        snprintf(path, sizeof(path), "%s/copy.temp", copyTarget);
        logcImpl(1, "Message/ServerMessage.c:6714", "tempPath = %s", path);
        result = CopyFileWithProgress(copyPaths[i], path, OnGcodeCopied, 0);
        if (result != 0) {
            logcImpl(2, "Message/ServerMessage.c:6719", "copy file fail!\n");
            if (remove(path) != 0) {
                logcImpl(2, "Message/ServerMessage.c:6720", "remove gcode fail\n");
            }
            isDone = 0;
            break;
        }
        char text[4096] = {0};
        strcat(text, copyTarget);
        strcat(text, strrchr(copyPaths[i], '/'));
        logcImpl(1, "Message/ServerMessage.c:6730", "targetFilePath = %s", text);
        if (rename(path, text) != 0) {
            logcImpl(2, "Message/ServerMessage.c:6731", "rename gcode fail\n");
        }
    }
    system("sync");
    copyIndex = 0;
    copyCount = 0;
    bzero(copyPaths, sizeof(copyPaths));
    if (isDone != 0) {
        result = 101;
    }
    char text[100] = {0};
    snprintf(text, sizeof(text), "12\t%d", result);
    ServerMessageLock();
    ShowResult(UI_SET_START_PRINT_FILE, strlen(text) + 1, text);
    ServerMessageUnlock();
    copyTarget = NULL;
    return NULL;
}

static void *DeleteGcodeThread(void *arg)
{
    (void)arg;
    for (int i = 0; i < copyCount; i++) {
        logcImpl(1, "Message/ServerMessage.c:6761", "dalete path = %s", copyPaths[i]);
        if (remove(copyPaths[i]) != 0) {
            logcImpl(2, "Message/ServerMessage.c:6762", "remove gcode fail\n");
        }
        copyIndex++;
        char text[100] = {0};
        snprintf(text, sizeof(text), "13\t%d", (int)((double)copyIndex / (double)copyCount));
        ServerMessageLock();
        ShowResult(UI_SET_START_PRINT_FILE, strlen(text) + 1, text);
        ServerMessageUnlock();
    }
    copyIndex = 0;
    copyCount = 0;
    bzero(copyPaths, sizeof(copyPaths));
    char text[100] = {0};
    snprintf(text, sizeof(text), "13\t%d", 100);
    ServerMessageLock();
    ShowResult(UI_SET_START_PRINT_FILE, strlen(text) + 1, text);
    ServerMessageUnlock();
    return NULL;
}

static int SetGcodeFiles(char *text, char *path, int *calibration)
{
    char *cmd = strtok(text, "\t");
    if (cmd == NULL) {
        logcImpl(2, "Message/ServerMessage.c:6796", "no find operate cmd\n");
        return -1;
    }
    switch (*cmd) {
    case '1': {
        char *file = strtok(NULL, "\t");
        if (file == NULL) {
            logcImpl(2, "Message/ServerMessage.c:6807", "no find set para\n");
            break;
        }
        char *para = strtok(NULL, "\t");
        if (para == NULL) {
            logcImpl(2, "Message/ServerMessage.c:6812", "no find set para\n");
            break;
        }
        *calibration = atoi(para);
        unsigned int id = atoi(file);
        logcImpl(1, "Message/ServerMessage.c:6819", "dis set start print, file id = %d", id);
        GetFolderFilePath(path, id);
        logcImpl(1, "Message/ServerMessage.c:6822", "choose print file = %s", path);
        return 0;
    }
    case '2': {
        copyIndex = 0;
        copyCount = 0;
        bzero(copyPaths, sizeof(copyPaths));
        if (access(deviceState.udiskPath, F_OK) != 0) {
            logcImpl(2, "Message/ServerMessage.c:6833", "U disk no exist \n");
            char answer[100] = {0};
            snprintf(answer, sizeof(answer), "12\t%d", -1);
            ShowResult(UI_SET_START_PRINT_FILE, strlen(answer) + 1, answer);
            break;
        }
        char *part = strtok(NULL, "\t");
        if (part != NULL) {
            if (atoi(part) == 1) {
                copyTarget = deviceState.udiskPath;
            } else if (atoi(part) == 2) {
                copyTarget = deviceState.gcodePath;
            } else {
                logcImpl(2, "Message/ServerMessage.c:6846", "Error control instruction\n");
            }
        }
        part = strtok(NULL, "\t");
        while (part != NULL) {
            unsigned int id = atoi(part);
            logcImpl(1, "Message/ServerMessage.c:6855", "copy file id = %d", id);
            GetFolderFilePath(copyPaths[copyCount++], id);
            part = strtok(NULL, "\t");
        }
        pthread_t thread;
        if (pthread_create(&thread, NULL, CopyGcodeThread, NULL) != 0) {
            logcImpl(3, "Message/ServerMessage.c:6864", "create pthread error!\n");
            break;
        }
        pthread_detach(thread);
        break;
    }
    case '3': {
        copyIndex = 0;
        copyCount = 0;
        bzero(copyPaths, sizeof(copyPaths));
        char *part = strtok(NULL, "\t");
        char selected[4096] = {0};
        while (part != NULL) {
            unsigned int id = atoi(part);
            logcImpl(1, "Message/ServerMessage.c:6883", "detect file id = %d", id);
            bzero(selected, sizeof(selected));
            GetFolderFilePath(selected, id);
            if (strlen(selected) != 0) {
                if (IsPrintIdle()) {
                    memcpy(copyPaths[copyCount++], selected, 4095);
                } else if (strcmp(selected, printRecord.fileName) != 0) {
                    memcpy(copyPaths[copyCount++], selected, 4095);
                }
            }
            part = strtok(NULL, "\t");
        }
        pthread_t thread;
        if (pthread_create(&thread, NULL, DeleteGcodeThread, NULL) != 0) {
            logcImpl(3, "Message/ServerMessage.c:6905", "create pthread error!\n");
            break;
        }
        pthread_detach(thread);
        break;
    }
    default:
        logcImpl(2, "Message/ServerMessage.c:6912", "Error control instruction\n");
        break;
    }
    return -1;
}

static int SetHistory(char *text, char *path, int *calibration)
{
    char *cmd = strtok(text, "\t");
    if (cmd == NULL) {
        logcImpl(2, "Message/ServerMessage.c:6930", "no find operate cmd\n");
        return -1;
    }
    switch (*cmd) {
    case '1': {
        char *file = strtok(NULL, "\t");
        if (file == NULL) {
            logcImpl(2, "Message/ServerMessage.c:6941", "no find set para\n");
            break;
        }
        char *para = strtok(NULL, "\t");
        if (para == NULL) {
            logcImpl(2, "Message/ServerMessage.c:6946", "no find set para\n");
            break;
        }
        *calibration = atoi(para);
        unsigned int fileId = atoi(file);
        logcImpl(1, "Message/ServerMessage.c:6953", "dis set start print, file id = %d", fileId);
        logcImpl(1, "Message/ServerMessage.c:6955", "get history record from file");
        if (access(FileManagerGetPrintHistoryRecordPath(), F_OK) != 0) {
            logcImpl(2, "Message/ServerMessage.c:6958", "no history record\n");
            break;
        }
        struct json_object *root = json_object_from_file(FileManagerGetPrintHistoryRecordPath());
        if (root == NULL) {
            logcImpl(2, "Message/ServerMessage.c:6964", "read json object fail\n");
            break;
        }
        struct json_object *list = json_object_object_get(root, "list");
        if (list == NULL) {
            logcImpl(2, "Message/ServerMessage.c:6970", "read list object fail\n");
            json_object_put(root);
            break;
        }
        struct json_object *item = json_object_array_get_idx(list, fileId - 1);
        if (item == NULL) {
            logcImpl(2, "Message/ServerMessage.c:6977", "read history object fail\n");
            json_object_put(root);
            break;
        }
        struct json_object *filename = json_object_object_get(item, "filename");
        if (filename == NULL) {
            logcImpl(2, "Message/ServerMessage.c:6984", "read name object fail\n");
            json_object_put(root);
            break;
        }
        strcat(path, json_object_get_string(filename));
        json_object_put(root);
        logcImpl(1, "Message/ServerMessage.c:6991", "choose print file = %s", path);
        return 0;
    }
    default:
        logcImpl(2, "Message/ServerMessage.c:6994", "Error control instruction\n");
        break;
    }
    return -1;
}

static bool GetDelayImagePath(char *path, int id)
{
    struct json_object *root = json_object_from_file(FileManagerGetDelayImageInfoPath());
    if (root != NULL) {
        struct json_object *list = json_object_object_get(root, "list");
        struct json_object *item = json_object_array_get_idx(list, id - 1);
        const char *video = json_object_get_string(json_object_object_get(item, "video"));
        strcat(path, video);
        json_object_put(root);
    } else {
        logcImpl(2, "Message/ServerMessage.c:7019", "read json object fail\n");
    }
    return 0;
}

static void OnDelayImageCopied(int percent, int total)
{
    (void)total;
    int progress = (int)((double)(copyIndex * (100 / copyCount)) + (double)percent / (double)copyCount);
    char text[100] = {0};
    snprintf(text, sizeof(text), "32\t%d", progress);
    ServerMessageLock();
    ShowResult(UI_SET_START_PRINT_FILE, strlen(text) + 1, text);
    ServerMessageUnlock();
}

static void *CopyDelayImageThread(void *arg)
{
    (void)arg;
    if (copyTarget == NULL) {
        logcImpl(2, "Message/ServerMessage.c:7049", "gcode copy target path fail\n");
        return NULL;
    }
    char isDone = 1;
    int result = -1;
    for (int i = 0; i < copyCount; i++) {
        copyIndex = i;
        char path[4096] = {0};
        snprintf(path, sizeof(path), "%s/copy.temp", copyTarget);
        logcImpl(1, "Message/ServerMessage.c:7061", "tempPath = %s", path);
        result = CopyFileWithProgress(copyPaths[i], path, OnDelayImageCopied, 0);
        if (result != 0) {
            logcImpl(2, "Message/ServerMessage.c:7066", "copy file fail!\n");
            if (remove(path) != 0) {
                logcImpl(2, "Message/ServerMessage.c:7067", "remove gcode fail\n");
            }
            isDone = 0;
            break;
        }
        char text[4096] = {0};
        strcat(text, copyTarget);
        strcat(text, strrchr(copyPaths[i], '/'));
        logcImpl(1, "Message/ServerMessage.c:7077", "targetFilePath = %s", text);
        if (rename(path, text) != 0) {
            logcImpl(2, "Message/ServerMessage.c:7078", "rename gcode fail\n");
        }
    }
    system("sync");
    copyIndex = 0;
    copyCount = 0;
    bzero(copyPaths, sizeof(copyPaths));
    if (isDone != 0) {
        result = 101;
    }
    char text[100] = {0};
    snprintf(text, sizeof(text), "32\t%d", result);
    ServerMessageLock();
    ShowResult(UI_SET_START_PRINT_FILE, strlen(text) + 1, text);
    ServerMessageUnlock();
    copyTarget = NULL;
    return NULL;
}

static int SetDelayImages(char *text)
{
    char *cmd = strtok(text, "\t");
    if (cmd == NULL) {
        logcImpl(2, "Message/ServerMessage.c:7109", "no find operate cmd\n");
        return -1;
    }
    switch (*cmd) {
    case '2': {
        copyIndex = 0;
        copyCount = 0;
        bzero(copyPaths, sizeof(copyPaths));
        if (access(deviceState.udiskPath, F_OK) != 0) {
            logcImpl(2, "Message/ServerMessage.c:7123", "U disk no exist \n");
            char answer[100] = {0};
            snprintf(answer, sizeof(answer), "32\t%d", -1);
            ShowResult(UI_SET_START_PRINT_FILE, strlen(answer) + 1, answer);
            break;
        }
        char *part = strtok(NULL, "\t");
        if (part != NULL) {
            if (atoi(part) == 1) {
                copyTarget = deviceState.udiskPath;
            } else if (atoi(part) == 2) {
                copyTarget = deviceState.gcodePath;
            } else {
                logcImpl(2, "Message/ServerMessage.c:7136", "Error control instruction\n");
            }
        }
        part = strtok(NULL, "\t");
        while (part != NULL) {
            unsigned int id = atoi(part);
            logcImpl(1, "Message/ServerMessage.c:7145", "copy file id = %d", id);
            GetDelayImagePath(copyPaths[copyCount++], id);
            part = strtok(NULL, "\t");
        }
        pthread_t thread;
        if (pthread_create(&thread, NULL, CopyDelayImageThread, NULL) != 0) {
            logcImpl(3, "Message/ServerMessage.c:7153", "create pthread error!\n");
        } else {
            pthread_detach(thread);
        }
        break;
    }
    default:
        logcImpl(2, "Message/ServerMessage.c:7160", "Error control instruction\n");
        break;
    }
    return -1;
}

bool FreeTexts(TextList *list)
{
    if (list->texts != NULL) {
        for (int i = 0; (size_t)i < list->count; i++) {
            if (list->texts[i] != NULL) {
                free(list->texts[i]);
                list->texts[i] = NULL;
            }
        }
        free(list->texts);
        list->texts = NULL;
    }
    return 0;
}

/* what a tag says: the colour, the material and the length that is left, of 340 m */
void ParseRfid(char *rfid, CfsSlot *slot, char *id)
{
    int unused __attribute__((unused)) = 0;
    char part[8] = {0};
    unsigned int value = 0;
    if (rfid == NULL || slot == NULL) {
        logcImpl(3, "Message/ServerMessage.c:7214", "  praseRFID buff= %p,uiMater = %p\n", rfid, slot);
        return;
    }
    if (strlen(rfid) != 40) {
        logcImpl(3, "Message/ServerMessage.c:7219", "  praseRFID failed len = %d\n", strlen(rfid));
        return;
    }
    strncpy(id, rfid + 11, 6);
    strncpy(slot->filamentId, id, 11);
    strncpy(part, rfid + 17, 7);
    value = HexToInt(part);
    logcImpl(1, "Message/ServerMessage.c:7229", "prase tmp %s,color  = 0x%x", part, value);
    slot->color = value & 0x1FFFFFF;
    strncpy(part, rfid + 24, 4);
    value = TextToUshort(part);
    slot->percent = TextToUshort(part) * 100 / 340;
    logcImpl(1, "Message/ServerMessage.c:7236", "prase buff %s=> id :%s,color id = %x,precent = %d-%d", rfid, id,
             slot->color, slot->percent, TextToUshort(part));
}

static int ReadCfsSlot(struct json_object *json, CfsSlot *slot)
{
    char tag = 0;
    int percent = 100;
    const char *text = NULL;
    if (slot == NULL || json == NULL) {
        logcImpl(3, "Message/ServerMessage.c:7254", "mInfo= %p,mJson= %p", slot, json);
        return -1;
    }
    InitCfsSlot(slot);
    char editState = 2;
    struct json_object *editStatus = json_object_object_get(json, "editStatus");
    if (editStatus != NULL) {
        editState = json_object_get_int(editStatus);
    }
    unsigned int rgb = NO_COLOR;
    struct json_object *color = json_object_object_get(json, "color");
    if (color != NULL) {
        text = json_object_get_string(color);
        if (text != NULL && strlen(text) > 1) {
            rgb = HexToInt(&text[1]) & 0x1ffffff;
        }
    }
    struct json_object *remainLen = json_object_object_get(json, "remainLen");
    if (remainLen != NULL) {
        percent = atoi(json_object_get_string(remainLen));
        if (percent > 100 || percent < 0) {
            percent = 100;
        }
    }
    struct json_object *rfid = json_object_object_get(json, "rfid");
    if (rfid != NULL) {
        tag = json_object_get_int(rfid);
    }
    struct json_object *state = json_object_object_get(json, "state");
    if (state != NULL) {
        slot->loaded = json_object_get_int(state);
    }
    struct json_object *filamentId = json_object_object_get(json, "filamentId");
    if (filamentId != NULL) {
        text = json_object_get_string(filamentId);
        if (text != NULL && *text != 0) {
            strncpy(slot->filamentId, json_object_get_string(filamentId), 11);
        }
    }
    struct json_object *minTemp = json_object_object_get(json, "minTemp");
    if (minTemp != NULL) {
        slot->minTemp = json_object_get_int(minTemp);
    }
    struct json_object *maxTemp = json_object_object_get(json, "maxTemp");
    if (maxTemp != NULL) {
        slot->maxTemp = json_object_get_int(maxTemp);
    }
    struct json_object *maxChamberTemp = json_object_object_get(json, "maxChamberTemp");
    if (maxChamberTemp != NULL) {
        slot->maxChamberTemp = json_object_get_int(maxChamberTemp);
    } else {
        slot->maxChamberTemp = 40;
    }
    struct json_object *pressure = json_object_object_get(json, "pressure");
    if (pressure != NULL) {
        slot->pressure = (float)atof(json_object_get_string(pressure));
    }
    struct json_object *name = json_object_object_get(json, "name");
    if (name != NULL) {
        strncpy(slot->name, json_object_get_string(name), 103);
    }
    struct json_object *materialType = json_object_object_get(json, "materialType");
    if (materialType != NULL) {
        strncpy(slot->type, json_object_get_string(materialType), 31);
    }
    struct json_object *brand = json_object_object_get(json, "brand");
    if (brand != NULL) {
        strncpy(slot->brand, json_object_get_string(brand), 103);
    }
    struct json_object *scrap = json_object_object_get(json, "scrap");
    if (scrap != NULL) {
        slot->scrap = json_object_get_int(scrap);
    }
    if (tag == 0) {
        slot->editState = 2;
        slot->state = 0;
        slot->color = NO_COLOR;
        slot->percent = 0;
        slot->official = 0;
    } else if (tag == 1) {
        if (editState != 1) {
            editState = 2;
        }
        slot->editState = editState;
        slot->state = 1;
        slot->color = editState == 1 ? rgb : NO_COLOR;
        slot->percent = editState == 1 ? (unsigned char)percent : 100;
        slot->official = 0;
    } else {
        slot->editState = 0;
        slot->state = 2;
        slot->color = rgb;
        slot->percent = percent;
        slot->official = 1;
    }
    if (strlen(slot->brand) == 0 && tag == 1) {
        slot->editState = 2;
        slot->state = 1;
        slot->color = NO_COLOR;
    }
    return 0;
}

static int ReadCfsBox(int index, struct json_object *json)
{
    (void)index;
    char *names[4] = {"T1", "T2", "T3", "T4"};
    int i = 0;
    int ret = -1;
    if (json == NULL) {
        logcImpl(3, "Message/ServerMessage.c:7390", "error => boxJson is %p", json);
        return ret;
    }
    struct json_object *boxID = json_object_object_get(json, "boxID");
    if (boxID == NULL) {
        return ret;
    }
    for (i = 0; i <= 3; i++) {
        if (strcmp(names[i], json_object_get_string(boxID)) == 0) {
            break;
        }
    }
    if (i > 3) {
        logcImpl(3, "Message/ServerMessage.c:7402", "error => box id %d ", i + 1);
        return ret;
    }
    int number = i + 1;
    CfsBox *box = GetCfsBox(number - 1);
    if (box == NULL) {
        logcImpl(3, "Message/ServerMessage.c:7409", "error => box id %d is %p ", number, box);
        return ret;
    }
    struct json_object *list = json_object_object_get(json, "list");
    if (list == NULL) {
        return ret;
    }
    struct json_object *state = json_object_object_get(json, "state");
    if (state != NULL) {
        if (strcmp("connect", json_object_get_string(state)) == 0) {
            box->connected = 1;
            box->present = box->connected;
        } else {
            box->connected = 0;
            box->present = box->connected;
        }
    }
    struct json_object *dryAndHumidity = json_object_object_get(json, "dry_and_humidity");
    if (dryAndHumidity != NULL) {
        box->humidity = atoi(json_object_get_string(dryAndHumidity));
    }
    struct json_object *version = json_object_object_get(json, "version");
    if (version != NULL) {
        strncpy(box->version, json_object_get_string(version), 31);
    } else {
        strcpy(box->version, "");
    }
    struct json_object *sn = json_object_object_get(json, "sn");
    if (sn != NULL) {
        strncpy(box->serial, json_object_get_string(sn), 31);
    } else {
        strcpy(box->serial, "");
    }
    struct json_object *slotRfidScrap = json_object_object_get(json, "slot_rfid_scrap");
    if (slotRfidScrap != NULL) {
        box->rfidScrap = atoi(json_object_get_string(slotRfidScrap));
    } else {
        box->rfidScrap = 0;
    }
    struct json_object *type = json_object_object_get(json, "type");
    box->isPro = 0;
    if (type != NULL && strcmp(json_object_get_string(type), "CFS-Pro") == 0) {
        box->isPro = 1;
    }
    struct json_object *ac = json_object_object_get(json, "ac");
    box->ac = 0;
    if (ac != NULL) {
        box->ac = json_object_get_int(ac);
    }
    struct json_object *materialBinStatus = json_object_object_get(json, "material_bin_status");
    if (materialBinStatus != NULL) {
        int count = json_object_array_length(materialBinStatus);
        for (int j = 0; j < count; j++) {
            struct json_object *item = json_object_array_get_idx(materialBinStatus, j);
            if (item == NULL) {
                continue;
            }
            struct json_object *num = json_object_object_get(item, "num");
            if (num == NULL) {
                continue;
            }
            int bin = json_object_get_int(num);
            if (bin != 1 && bin != 2) {
                continue;
            }
            struct json_object *temperature = json_object_object_get(item, "temperature");
            struct json_object *binHumidity = json_object_object_get(item, "dry_and_humidity");
            struct json_object *totalTime = json_object_object_get(item, "total_time");
            struct json_object *leftTime = json_object_object_get(item, "left_time");
            struct json_object *mode = json_object_object_get(item, "mode");
            struct json_object *autoDryEnable = json_object_object_get(item, "auto_dry_enable");
            struct json_object *targetTemp __attribute__((unused)) = json_object_object_get(item, "target_temp");
            struct json_object *autoHumidityEnable
                __attribute__((unused)) = json_object_object_get(item, "auto_humidity_enable");
            struct json_object *progress = json_object_object_get(item, "progress");
            struct json_object *humidityFanOn = json_object_object_get(item, "humidity_fan_on");
            struct json_object *reason = json_object_object_get(item, "reason");
            if (bin == 1) {
                if (temperature != NULL) {
                    box->temperatureA = json_object_get_int(temperature);
                }
                if (binHumidity != NULL) {
                    box->humidityA = json_object_get_int(binHumidity);
                }
                if (autoDryEnable != NULL) {
                    box->autoDryA = json_object_get_int(autoDryEnable);
                }
                if (mode != NULL) {
                    box->modeA = json_object_get_int(mode);
                }
                if (progress != NULL) {
                    box->progressA = json_object_get_int(progress);
                }
                if (totalTime != NULL) {
                    box->totalTimeA = json_object_get_int(totalTime);
                }
                if (leftTime != NULL) {
                    box->leftTimeA = json_object_get_int(leftTime);
                }
                if (humidityFanOn != NULL) {
                    box->fanA = json_object_get_int(humidityFanOn);
                }
                if (reason != NULL) {
                    box->reasonA = json_object_get_int(reason);
                }
            } else {
                if (temperature != NULL) {
                    box->temperatureB = json_object_get_int(temperature);
                }
                if (binHumidity != NULL) {
                    box->humidityB = json_object_get_int(binHumidity);
                }
                if (autoDryEnable != NULL) {
                    box->autoDryB = json_object_get_int(autoDryEnable);
                }
                if (mode != NULL) {
                    box->modeB = json_object_get_int(mode);
                }
                if (progress != NULL) {
                    box->progressB = json_object_get_int(progress);
                }
                if (totalTime != NULL) {
                    box->totalTimeB = json_object_get_int(totalTime);
                }
                if (leftTime != NULL) {
                    box->leftTimeB = json_object_get_int(leftTime);
                }
                if (humidityFanOn != NULL) {
                    box->fanB = json_object_get_int(humidityFanOn);
                }
                if (reason != NULL) {
                    box->reasonB = json_object_get_int(reason);
                }
            }
        }
    }
    for (i = 0; i <= 3; i++) {
        box->slots[i].loaded = 0;
        struct json_object *item = json_object_array_get_idx(list, i);
        if (item == NULL) {
            continue;
        }
        struct json_object *materialId = json_object_object_get(item, "materialId");
        if (materialId == NULL) {
            continue;
        }
        char text[4] = {0};
        const char *id = json_object_get_string(materialId);
        if (id == NULL) {
            continue;
        }
        strncpy(text, id, 3);
        int slot = text[0] - 'A';
        if (slot >= 0 && slot <= 3) {
            ret = ReadCfsSlot(item, &box->slots[slot]);
        }
    }
    struct json_object *filament = json_object_object_get(json, "filament");
    char text[8] = {0};
    if (filament != NULL) {
        strncpy(text, json_object_get_string(filament), 7);
        if (strcmp(text, "None") != 0) {
            unsigned char slot = text[0] - 'A';
            if (slot <= 3) {
                box->slots[slot].loaded = 1;
            }
        }
    }
    if (ret >= 0) {
        return number;
    }
    return -1;
}

static int ReadSameMaterial(struct json_object *json)
{
    int ret = 0;
    if (json == NULL) {
        return ret;
    }
    struct json_object *sameMaterial = json_object_object_get(json, "same_material");
    if (sameMaterial != NULL) {
        int count = json_object_array_length(sameMaterial);
        int shared = 0;
        for (int i = 0; i < count; i++) {
            struct json_object *item = json_object_array_get_idx(sameMaterial, i);
            if (item == NULL) {
                continue;
            }
            struct json_object *slots = json_object_array_get_idx(item, 2);
            if (slots == NULL) {
                continue;
            }
            struct json_object *name = json_object_array_get_idx(item, 3);
            if (name == NULL) {
                continue;
            }
            struct json_object *color = json_object_array_get_idx(item, 1);
            if (color == NULL) {
                continue;
            }
            if (json_object_array_length(slots) > 1) {
                shared++;
            }
        }
        if (shared == 0) {
            SetAutoRefillItems(NULL, 0);
        } else {
            RefillItem *items;
            items = malloc(shared * 40);
            if (items != NULL) {
                signed char filled = 0;
                for (int i = 0; i < count; i++) {
                    struct json_object *item = json_object_array_get_idx(sameMaterial, i);
                    if (item == NULL) {
                        continue;
                    }
                    struct json_object *slots = json_object_array_get_idx(item, 2);
                    if (slots == NULL) {
                        continue;
                    }
                    struct json_object *name = json_object_array_get_idx(item, 3);
                    if (name == NULL) {
                        continue;
                    }
                    struct json_object *color = json_object_array_get_idx(item, 1);
                    if (color == NULL) {
                        continue;
                    }
                    int slotCount = json_object_array_length(slots);
                    if (slotCount <= 1) {
                        continue;
                    }
                    ClearRefillItem(&items[filled]);
                    strncpy(items[filled].type, json_object_get_string(name), 31);
                    char colorText[20] = {0};
                    strncpy(colorText, json_object_get_string(color), 17);
                    char *digits = colorText;
                    if (colorText[0] == '#') {
                        digits = &colorText[1];
                    }
                    items[filled].color = strtol(digits, NULL, 16);
                    items[filled].positions = malloc(slotCount + 1);
                    if (items[filled].positions != NULL) {
                        memset(items[filled].positions, 255, slotCount + 1);
                        int position = 0;
                        for (int j = 0; j < slotCount; j++) {
                            struct json_object *slot = json_object_array_get_idx(slots, j);
                            if (slot == NULL) {
                                continue;
                            }
                            char slotName[8] = {0};
                            strncpy(slotName, json_object_get_string(slot), 7);
                            items[filled].positions[position + 1] = CfsPosition(slotName[1] - '0', slotName[2] - 'A');
                            position++;
                        }
                        items[filled].positions[0] = position;
                    }
                    filled++;
                }
                SetAutoRefillItems(items, filled);
                logcImpl(1, "Message/ServerMessage.c:7668", "set_auto_refill_items %p, item count %d", items, filled);
            }
        }
    }
    return 1;
}

static int ReadPrintSlots(struct json_object *json)
{
    int unused __attribute__((unused)) = 0;
    int ret = -1;
    if (json == NULL) {
        logcImpl(3, "Message/ServerMessage.c:7689", "error => boxJson is %p", json);
        return ret;
    }
    int count = json_object_object_length(json);
    logcImpl(1, "Message/ServerMessage.c:7694", "matchListJson Type %d, list item count %d", json_object_get_type(json),
             count);
    int n = 0;
    json_object_object_foreach(json, key, val)
    {
        (void)key;
        struct json_object *slotName = val;
        if (slotName != NULL) {
            const char *text = json_object_get_string(slotName);
            logcImpl(1, "Message/ServerMessage.c:7703", "parse filament slots %d, strvalue %s, len %d", n++, text,
                     strlen(text));
            if (text != NULL && strlen(text) == 3) {
                signed char box = text[1] - '0';
                signed char slot = text[2] - 'A';
                if (box > 0 && box <= 4 && slot >= 0 && slot <= 3) {
                    ret = 1;
                    for (int i = 0; i <= 3; i++) {
                        CfsBox *cfsBox = GetCfsBox(i);
                        if (cfsBox == NULL) {
                            continue;
                        }
                        if (cfsBox->number == box && cfsBox->present != 0) {
                            cfsBox->slots[slot].inPrint = 1;
                        }
                    }
                }
                continue;
            } else if (ret < 0) {
                ret = 0;
            }
        }
    }
    return 0;
}

void RefreshMaterialBox(void)
{
    if (materialBoxShm.status != 1) {
        materialBoxShm = SystemCmdShmOpen("/materail_box_sem", "/materail_box_shm", 0, 0);
    }
    char text[1048576];
    bzero(text, sizeof(text));
    SystemCmdShmRead(&materialBoxShm, text, 1048575);
    ReadAllMaterialInfo(text);
    ColorBoxRefresh();
    ColorBoxStopTagRead();
}

void ReadMaterialBox(void)
{
    if (materialBoxShm.status != 1) {
        materialBoxShm = SystemCmdShmOpen("/materail_box_sem", "/materail_box_shm", 0, 0);
    }
    char text[1048576];
    bzero(text, sizeof(text));
    SystemCmdShmRead(&materialBoxShm, text, 1048575);
    ReadAllMaterialInfo(text);
}

static void ReadAllMaterialInfo(const char *text)
{
    int unused1 __attribute__((unused)) = 0;
    int unused2 __attribute__((unused)) = 0;
    int unused3 __attribute__((unused)) = 0;
    int unused4 __attribute__((unused)) = 0;
    int number = -1;
    char id[4] __attribute__((unused)) = {0};
    if (text == NULL) {
        logcImpl(3, "Message/ServerMessage.c:7769", "  buff = %p\n", text);
    } else {
        logcImpl(1, "Message/ServerMessage.c:7772", "GetAllMaterialInfo: %s \n", text);
        struct json_object *root = json_tokener_parse(text);
        if (root == NULL) {
            return;
        }
        ForgetCfsBoxes();
        struct json_object *material = json_object_object_get(root, "Material");
        if (material != NULL) {
            struct json_object *filament = json_object_object_get(material, "filament");
            struct json_object *info = json_object_object_get(material, "info");
            struct json_object *enable = json_object_object_get(material, "enable");
            if (info != NULL) {
                char missing = 0;
                for (int i = 0; i <= 3; i++) {
                    missing = 1 << i | missing;
                }
                for (int i = 0; i <= 3; i++) {
                    struct json_object *item = json_object_array_get_idx(info, i);
                    if (item != NULL) {
                        number = ReadCfsBox(i, item);
                        if (number > 0 && number <= 4) {
                            char mask = (1 << (number - 1)) == 0;
                            missing = missing & mask;
                        }
                    }
                }
                if (missing != 0) {
                    for (int i = 0; i <= 3; i++) {
                        if ((missing >> i & 1) != 0) {
                            ClearCfsBox(i + 1);
                        }
                    }
                }
            }
            if (enable != NULL) {
                bool isEnabled = json_object_get_int(enable) != 0;
                SetCfsEnabled(isEnabled);
                if (isEnabled) {
                    struct json_object *tnnMap = json_object_object_get(material, "tnn_map");
                    if (tnnMap != NULL && !IsPrintIdle()) {
                        ClearCfsSlotsInPrint();
                        ReadPrintSlots(tnnMap);
                    }
                } else if (!IsPrintIdle()) {
                    SetRackInPrint();
                }
            }
            if (filament != NULL) {
                SetFilamentLoaded(json_object_get_int(filament));
            }
            ReadSameMaterial(material);
            SetCfsBoxMaterUsingInPrint();
        }
        CfsSlot *rack __attribute__((unused)) = GetRackSlot();
        struct json_object *rackMaterial = json_object_object_get(root, "rackMaterial");
        if (rackMaterial != NULL) {
            ParseCfsSlot(rackMaterial, GetRackSlot(), 0);
        }
        json_object_put(root);
        if (askAutoRefill != 0 && CountCfsBoxes() != 0) {
            CmdGetCfsAutoRefill();
            askAutoRefill = 0;
        }
    }
}

int SetPrinter(SetItem item, unsigned int length, const char *data)
{
    setItem = item;
    setLength = length;
    memset(setText, 0, sizeof(setText));
    memcpy(setText, data, length >= sizeof(setText) - 1 ? sizeof(setText) - 1 : length);
    char text[length + 1];
    memset(text, 0, sizeof(text));
    if (data != NULL) {
        memcpy(text, data, length);
        logcImpl(1, "Message/ServerMessage.c:7908", "SetPrinter flag = %d, len = %d, set cmd data = %s\n", item, length,
                 text);
    } else {
        logcImpl(1, "Message/ServerMessage.c:7912", "SetPrinter flag = %d, len = %d", item, length);
    }
    char path[4096] = {0};
    char para[1024] = {0};
    DisControlPrint disControlPrint = DIS_CONTROL_PRINT__INIT;
    MutableTypeData mutableTypeData = MUTABLE_TYPE_DATA__INIT;
    Extruder extruder = EXTRUDER__INIT;
    HeaterBed heaterBed = HEATER_BED__INIT;
    Chamber chamber = CHAMBER__INIT;
    MultiFan multiFan = MULTI_FAN__INIT;
    MaterialPrefer materialPrefer = MATERIAL_PREFER__INIT;
    TempAutoPidPrefer tempAutoPidPrefer = TEMP_AUTO_PID_PREFER__INIT;
    NetworksInfo networksInfo = NETWORKS_INFO__INIT;
    LoadQuitMaterial loadQuitMaterial = LOAD_QUIT_MATERIAL__INIT;
    UpgradeInfo upgrades[8] = {0};
    UpgradeInfoList upgradeInfoList = UPGRADE_INFO_LIST__INIT;
    SystemSetting systemSetting = SYSTEM_SETTING__INIT;
    DelayImagePrefer delayImagePrefer = DELAY_IMAGE_PREFER__INIT;
    PowerLossPrefer powerLossPrefer = POWER_LOSS_PREFER__INIT;
    AiControlPrefer aiControlPrefer = AI_CONTROL_PREFER__INIT;
    MutableTypeData mutableTypeData2 = MUTABLE_TYPE_DATA__INIT;
    MutableTypeData mutableTypeData3 = MUTABLE_TYPE_DATA__INIT;
    MutableTypeData mutableTypeData4 = MUTABLE_TYPE_DATA__INIT;
    RefreshRfidMaterial refreshRfidMaterial = REFRESH_RFID_MATERIAL__INIT;
    MaterialBoxConfig materialBoxConfig = MATERIAL_BOX_CONFIG__INIT;
    SetMaintainItem setMaintainItem = SET_MAINTAIN_ITEM__INIT;
    ModifyHwConfig modifyHwConfig = MODIFY_HW_CONFIG__INIT;
    DryBox dryBox = DRY_BOX__INIT;
    switch (item) {
    case UI_SET_START_PRINT_FILE:
        logcImpl(1, "Message/ServerMessage.c:7946", "UI_SET_START_PRINT_FILE");
        switch (*text) {
        case '1': {
            int calibration = 0;
            if (SetGcodeFiles(&text[1], path, &calibration) == 0) {
                logcImpl(1, "Message/ServerMessage.c:7953", "calibration = %d, path = %s", calibration, path);
                mutableTypeData.has_bytes_v = 1;
                mutableTypeData.bytes_v.data = (uint8_t *)path;
                mutableTypeData.bytes_v.len = strlen(path) + 1;
                mutableTypeData.has_int_v = 1;
                mutableTypeData.int_v = calibration;
                disControlPrint.print = &mutableTypeData;
            }
            break;
        }
        case '2': {
            int calibration = 0;
            if (SetHistory(&text[1], path, &calibration) == 0) {
                logcImpl(1, "Message/ServerMessage.c:7967", "calibration = %d, path = %s", calibration, path);
                mutableTypeData.has_bytes_v = 1;
                mutableTypeData.bytes_v.data = (uint8_t *)path;
                mutableTypeData.bytes_v.len = strlen(path) + 1;
                mutableTypeData.has_int_v = 1;
                mutableTypeData.int_v = calibration;
                disControlPrint.print = &mutableTypeData;
            }
            break;
        }
        case '3':
            SetDelayImages(&text[1]);
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:7983", "Error control instruction\n");
            break;
        }
        break;
    case UI_SET_DEV_AXIS_RECOUP_DATA:
        logcImpl(1, "Message/ServerMessage.c:7989", "UI_SET_DEV_AXIS_RECOUP_DATA");
        snprintf(para, sizeof(para), "%s", text);
        disControlPrint.has_axisrecoup = 1;
        disControlPrint.axisrecoup.data = (uint8_t *)para;
        disControlPrint.axisrecoup.len = strlen(para) + 1;
        break;
    case UI_SET_HEATING_TARGET_TEMP:
        logcImpl(1, "Message/ServerMessage.c:7998", "UI_SET_HEATING_TARGET_TEMP");
        switch (*text) {
        case '1':
            if (systemConfig.model == 1002) {
                heaterBed.has_heater_bed_0 = 1;
                heaterBed.heater_bed_0 = atoi(&text[1]);
            } else {
                heaterBed.has_heater_bed = 1;
                heaterBed.heater_bed = atoi(&text[1]);
            }
            disControlPrint.bedtemp = &heaterBed;
            break;
        case '2':
            extruder.has_extruder = 1;
            extruder.extruder = atoi(&text[1]);
            disControlPrint.nozzletemp = &extruder;
            break;
        case '3':
            chamber.has_chamber = 1;
            chamber.chamber = atoi(&text[1]);
            disControlPrint.chambertargettemp = &chamber;
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:8028", "Error control instruction\n");
            break;
        }
        break;
    case UI_SET_CONTROL_AXIS_MOVE: {
        logcImpl(1, "Message/ServerMessage.c:8034", "UI_SET_CONTROL_AXIS_MOVE");
        switch (*text) {
        case 'A':
        case 'B':
        case 'C':
        case 'D':
        case 'H':
            switch (*text) {
            case 'A':
                snprintf(para, sizeof(para), "X Y");
                break;
            case 'B':
                snprintf(para, sizeof(para), "Z");
                break;
            case 'C':
                snprintf(para, sizeof(para), "X");
                break;
            case 'D':
                snprintf(para, sizeof(para), "Y");
                break;
            case 'H':
                break;
            }
            disControlPrint.has_returnhome = 1;
            disControlPrint.returnhome.data = (uint8_t *)para;
            disControlPrint.returnhome.len = strlen(para) + 1;
            break;
        case 'E':
        case 'X':
        case 'Y':
        case 'Z':
            snprintf(para, sizeof(para), "%s", text);
            disControlPrint.has_axismove = 1;
            disControlPrint.axismove.data = (uint8_t *)para;
            disControlPrint.axismove.len = strlen(para) + 1;
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:8067", "Error control instruction\n");
            break;
        }
        char answer[2048] = {0};
        snprintf(answer, sizeof(answer), "%c%d", *text, 2);
        ShowResult(item, strlen(answer) + 1, answer);
        break;
    }
    case UI_SET_WARM_UP_TEMP_PARA:
        logcImpl(1, "Message/ServerMessage.c:8078", "UI_SET_WARM_UP_TEMP_PARA");
        switch (*text) {
        case '1':
            SetMaterialPrefer(1, &materialPrefer, &text[1]);
            break;
        case '2':
            SetMaterialPrefer(2, &materialPrefer, &text[1]);
            break;
        case '3':
            SetMaterialPrefer(3, &materialPrefer, &text[1]);
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:8084", "Error control instruction\n");
            break;
        }
        disControlPrint.materialpre = &materialPrefer;
        break;
    case UI_SET_DEVICE_CONFIG_STATE:
        logcImpl(1, "Message/ServerMessage.c:8091", "UI_SET_DEVICE_CONFIG_STATE");
        switch (*text) {
        case '0': {
            char *part = strtok(&text[1], "\t");
            if (part == NULL) {
                logcImpl(2, "Message/ServerMessage.c:8099", "no find operate cmd\n");
                break;
            }
            char *speed = strtok(NULL, "\t");
            if (speed == NULL) {
                logcImpl(2, "Message/ServerMessage.c:8104", "no find traverse path\n");
                break;
            }
            switch (*part) {
            case '0':
                multiFan.has_multi_fan_model = 1;
                multiFan.multi_fan_model = atoi(speed);
                break;
            case '1':
                multiFan.has_multi_fan_case = 1;
                multiFan.multi_fan_case = atoi(speed);
                break;
            case '2':
                multiFan.has_multi_fan_auxiliary = 1;
                multiFan.multi_fan_auxiliary = atoi(speed);
                break;
            default:
                logcImpl(2, "Message/ServerMessage.c:8125", "Error control instruction\n");
                break;
            }
            disControlPrint.fancontrol = &multiFan;
            break;
        }
        case '1':
            systemSetting.has_lightsw = 1;
            systemSetting.lightsw = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case '3':
            disControlPrint.has_stopallheating = 1;
            break;
        case '4':
            systemSetting.has_autooff = 1;
            systemSetting.autooff = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case '6':
            disControlPrint.has_systemreset = 1;
            disControlPrint.systemreset = 0;
            if (text[1] == '1') {
                disControlPrint.systemreset |= 1;
            }
            if (text[2] == '1') {
                disControlPrint.systemreset |= 2;
            }
            if (text[3] == '1') {
                disControlPrint.systemreset |= 4;
            }
            if (text[4] == '1') {
                disControlPrint.systemreset |= 8;
            }
            break;
        case '7':
            switch (text[1]) {
            case '0':
            case '1':
                snprintf(para, sizeof(para), "S%s", &text[1]);
                disControlPrint.has_materialdelect = 1;
                disControlPrint.materialdelect.data = (uint8_t *)para;
                disControlPrint.materialdelect.len = strlen(para);
                break;
            case '3':
            case '4':
                disControlPrint.has_insertfilament = 1;
                break;
            }
            break;
        case '8':
            snprintf(para, sizeof(para), "S%s", &text[1]);
            disControlPrint.has_powerlosssw = 1;
            disControlPrint.powerlosssw.data = (uint8_t *)para;
            disControlPrint.powerlosssw.len = strlen(para);
            break;
        case '9':
            systemSetting.has_selftest = 1;
            systemSetting.selftest = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'a':
            systemSetting.has_soundsw = 1;
            systemSetting.soundsw = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'b':
            systemSetting.has_screensaver = 1;
            systemSetting.screensaver = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'c':
            systemSetting.has_thememode = 1;
            systemSetting.thememode = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'd':
            disControlPrint.has_motorlock = 1;
            disControlPrint.motorlock = atoi(&text[1]);
            break;
        case 'e':
            systemSetting.has_screenvalue = 1;
            systemSetting.screenvalue = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'f':
            disControlPrint.has_savepara = 1;
            disControlPrint.savepara = 1;
            break;
        case 'g':
            systemSetting.has_uidirection = 1;
            systemSetting.uidirection = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'h':
            systemSetting.has_soundsize = 1;
            systemSetting.soundsize = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'i':
            systemSetting.has_soundeffect = 1;
            systemSetting.soundeffect = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'j':
            systemSetting.has_fullscreen = 1;
            systemSetting.fullscreen = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'k':
            systemSetting.has_lightvalue = 1;
            systemSetting.lightvalue = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'l':
            disControlPrint.has_quietmode = 1;
            disControlPrint.quietmode = atoi(&text[1]);
            break;
        case 'm':
            systemSetting.has_timezone = 1;
            snprintf(para, sizeof(para), "%s", &text[1]);
            systemSetting.timezone.data = (uint8_t *)para;
            systemSetting.timezone.len = strlen(para) + 1;
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'n':
            systemSetting.has_serverconfig = 1;
            systemSetting.serverconfig = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'o':
            systemSetting.has_upgraderemind = 1;
            systemSetting.upgraderemind = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'p':
            systemSetting.has_serverlocal = 1;
            systemSetting.serverlocal = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'q':
            systemSetting.has_agreeprivacy = 1;
            systemSetting.agreeprivacy = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'r':
            snprintf(para, sizeof(para), "%s", &text[1]);
            systemSetting.has_hostname = 1;
            systemSetting.hostname.data = (uint8_t *)para;
            systemSetting.hostname.len = strlen(para) + 1;
            disControlPrint.syssetting = &systemSetting;
            break;
        case 's':
            systemSetting.has_datacollect = 1;
            systemSetting.datacollect = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 't':
            systemSetting.has_smartlightsw = 1;
            systemSetting.smartlightsw = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'u':
            systemSetting.has_darkupgradesw = 1;
            systemSetting.darkupgradesw = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'v':
            systemSetting.has_serveropt = 1;
            switch (text[1]) {
            case '2':
                systemSetting.serveropt = atoi(&text[2]);
                break;
            }
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'C':
            systemSetting.has_factorytesttype = 1;
            systemSetting.factorytesttype = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:8366", "Error control instruction\n");
            break;
        }
        break;
    case UI_SET_WIFI_OPERATE: {
        logcImpl(1, "Message/ServerMessage.c:8372", "UI_SET_WIFI_OPERATE");
        char *part = strtok(text, "\t");
        switch (*part) {
        case '0':
            part = strtok(NULL, "\t");
            if (part != NULL) {
                logcImpl(1, "Message/ServerMessage.c:8381", "ssid = %s", part);
                networksInfo.has_ssid = 1;
                networksInfo.ssid.data = (uint8_t *)part;
                networksInfo.ssid.len = strlen(part) + 1;
            } else {
                logcImpl(2, "Message/ServerMessage.c:8386", "no find wifi ssid\n");
            }
            part = strtok(NULL, "\t");
            if (part != NULL) {
                logcImpl(1, "Message/ServerMessage.c:8390", "pass = %s", part);
                networksInfo.has_pass = 1;
                networksInfo.pass.data = (uint8_t *)part;
                networksInfo.pass.len = strlen(part) + 1;
            } else {
                logcImpl(2, "Message/ServerMessage.c:8396", "no find wifi pass\n");
                networksInfo.has_pass = 1;
                networksInfo.pass.data = (uint8_t *)"";
                networksInfo.pass.len = 0;
            }
            disControlPrint.connectwifi = &networksInfo;
            break;
        case '1':
            part = strtok(NULL, "\t");
            if (part != NULL) {
                logcImpl(1, "Message/ServerMessage.c:8410", "ssid = %s", part);
                networksInfo.has_ssid = 1;
                networksInfo.ssid.data = (uint8_t *)part;
                networksInfo.ssid.len = strlen(part) + 1;
            } else {
                logcImpl(2, "Message/ServerMessage.c:8415", "no find wifi ssid\n");
            }
            disControlPrint.connectsavewifi = &networksInfo;
            break;
        case '2':
            disControlPrint.disconnectwifi = &networksInfo;
            break;
        case '3':
            part = strtok(NULL, "\t");
            if (part != NULL) {
                logcImpl(1, "Message/ServerMessage.c:8429", "ssid = %s", part);
                networksInfo.has_ssid = 1;
                networksInfo.ssid.data = (uint8_t *)part;
                networksInfo.ssid.len = strlen(part) + 1;
            } else {
                logcImpl(2, "Message/ServerMessage.c:8434", "no find wifi ssid\n");
            }
            disControlPrint.removewifi = &networksInfo;
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:8439", "Error control instruction\n");
            break;
        }
        break;
    }
    case UI_SET_IN_AND_OUT_MATERIAL:
        logcImpl(1, "Message/ServerMessage.c:8445", "UI_SET_IN_AND_OUT_MATERIAL");
        switch (*text) {
        case '1':
            loadQuitMaterial.has_targettemp = 1;
            loadQuitMaterial.targettemp = atoi(&text[1]);
            disControlPrint.loadmaterial = &loadQuitMaterial;
            break;
        case '2':
            loadQuitMaterial.has_targettemp = 1;
            loadQuitMaterial.targettemp = atoi(&text[1]);
            disControlPrint.quitmaterial = &loadQuitMaterial;
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:8462", "Error control instruction\n");
            break;
        }
        break;
    case UI_SET_LEVELING_CONTROL:
        logcImpl(1, "Message/ServerMessage.c:8468", "UI_SET_LEVELING_CONTROL");
        switch (*text) {
        case '1':
            switch (text[1]) {
            case '5':
                snprintf(para, sizeof(para), "X%d Y%d", systemConfig.bedLength / 2, systemConfig.bedWidth / 2);
                break;
            case '1':
                snprintf(para, sizeof(para), "X%d Y%d", 20, 20);
                break;
            case '2':
                snprintf(para, sizeof(para), "X%d Y%d", systemConfig.bedLength - 20, 20);
                break;
            case '3':
                snprintf(para, sizeof(para), "X%d Y%d", systemConfig.bedLength - 20, systemConfig.bedWidth - 20);
                break;
            case '4':
                snprintf(para, sizeof(para), "X%d Y%d", 20, systemConfig.bedWidth - 20);
                break;
            }
            disControlPrint.has_manuallevel = 1;
            disControlPrint.manuallevel.data = (uint8_t *)para;
            disControlPrint.manuallevel.len = strlen(para) + 1;
            break;
        case '2':
            disControlPrint.has_autolevel = 1;
            disControlPrint.autolevel = updataPara.levelPointsX;
            break;
        case '4':
            switch (text[1]) {
            case '0':
                snprintf(para, sizeof(para), "3");
                break;
            case '1':
                snprintf(para, sizeof(para), "4");
                break;
            case '2':
                snprintf(para, sizeof(para), "5");
                break;
            default:
                snprintf(para, sizeof(para), "3");
                break;
            }
            disControlPrint.has_autolevelpoints = 1;
            disControlPrint.autolevelpoints.data = (uint8_t *)para;
            disControlPrint.autolevelpoints.len = strlen(para);
            break;
        case '5':
            switch (text[1]) {
            case '0':
                snprintf(para, sizeof(para), "P%d S10", 0);
                break;
            case '1':
                snprintf(para, sizeof(para), "P%d S90", 0);
                break;
            case '2':
                snprintf(para, sizeof(para), "P%d S120", 0);
                break;
            case '3':
                snprintf(para, sizeof(para), "P%d S160", 0);
                break;
            }
            disControlPrint.has_setcrtouch = 1;
            disControlPrint.setcrtouch.data = (uint8_t *)para;
            disControlPrint.setcrtouch.len = strlen(para);
            break;
        case '9':
            mutableTypeData3.has_bytes_v = 1;
            mutableTypeData3.bytes_v.data = (uint8_t *)&text[1];
            mutableTypeData3.bytes_v.len = strlen(&text[1]);
            disControlPrint.bedmeshinfo = &mutableTypeData3;
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:8525", "Error control instruction\n");
            break;
        }
        break;
    case UI_SET_DEV_SPORTS_PARAMETER:
        logcImpl(1, "Message/ServerMessage.c:8531", "UI_SET_DEV_SPORTS_PARAMETER");
        switch (*text) {
        case '1':
            switch (text[1]) {
            case '1':
                snprintf(para, sizeof(para), "X%s", &text[2]);
                break;
            case '2':
                snprintf(para, sizeof(para), "Y%s", &text[2]);
                break;
            case '3':
                snprintf(para, sizeof(para), "Z%s", &text[2]);
                break;
            case '4':
                snprintf(para, sizeof(para), "E%s", &text[2]);
                break;
            }
            disControlPrint.has_stepvalue = 1;
            disControlPrint.stepvalue.data = (uint8_t *)para;
            disControlPrint.stepvalue.len = strlen(para);
            break;
        case '2':
            switch (text[1]) {
            case '1':
                snprintf(para, sizeof(para), "X%s", &text[2]);
                break;
            case '2':
                snprintf(para, sizeof(para), "Y%s", &text[2]);
                break;
            case '3':
                snprintf(para, sizeof(para), "Z%s", &text[2]);
                break;
            case '4':
                snprintf(para, sizeof(para), "E%s", &text[2]);
                break;
            }
            disControlPrint.has_acceleration = 1;
            disControlPrint.acceleration.data = (uint8_t *)para;
            disControlPrint.acceleration.len = strlen(para);
            break;
        case '3':
            switch (text[1]) {
            case '1':
                snprintf(para, sizeof(para), "X%s", &text[2]);
                break;
            case '2':
                snprintf(para, sizeof(para), "Y%s", &text[2]);
                break;
            case '3':
                snprintf(para, sizeof(para), "Z%s", &text[2]);
                break;
            case '4':
                snprintf(para, sizeof(para), "E%s", &text[2]);
                break;
            }
            disControlPrint.has_maxjerk = 1;
            disControlPrint.maxjerk.data = (uint8_t *)para;
            disControlPrint.maxjerk.len = strlen(para);
            break;
        case '4':
            switch (text[1]) {
            case '1':
                snprintf(para, sizeof(para), "X%s", &text[2]);
                break;
            case '2':
                snprintf(para, sizeof(para), "Y%s", &text[2]);
                break;
            case '3':
                snprintf(para, sizeof(para), "Z%s", &text[2]);
                break;
            case '4':
                snprintf(para, sizeof(para), "E%s", &text[2]);
                break;
            }
            disControlPrint.has_maxspeed = 1;
            disControlPrint.maxspeed.data = (uint8_t *)para;
            disControlPrint.maxspeed.len = strlen(para);
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:8586", "Error control instruction\n");
            break;
        }
        break;
    case UI_SET_ORGIN_OFFSET_DATA:
        logcImpl(1, "Message/ServerMessage.c:8592", "UI_SET_ORGIN_OFFSET_DATA");
        switch (*text) {
        case '1':
            snprintf(para, sizeof(para), "X%s", &text[1]);
            break;
        case '2':
            snprintf(para, sizeof(para), "Y%s", &text[1]);
            break;
        case '3':
            snprintf(para, sizeof(para), "Z%s", &text[1]);
            break;
        }
        disControlPrint.has_axisoffset = 1;
        disControlPrint.axisoffset.data = (uint8_t *)para;
        disControlPrint.axisoffset.len = strlen(para);
        break;
    case UI_SET_START_WARM_UP_TEMP:
        logcImpl(1, "Message/ServerMessage.c:8605", "UI_SET_START_WARM_UP_TEMP");
        disControlPrint.has_startwarmup = 1;
        switch (*text) {
        case '1':
            disControlPrint.startwarmup = 1;
            break;
        case '2':
            disControlPrint.startwarmup = 2;
            break;
        case '3':
            disControlPrint.startwarmup = 3;
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:8612", "Error control instruction\n");
            break;
        }
        break;
    case UI_SET_AUTO_PID_PARA:
        logcImpl(1, "Message/ServerMessage.c:8618", "UI_SET_AUTO_PID_PARA");
        switch (*text) {
        case '1':
        case '2':
        case '3':
        case '4':
            switch (*text) {
            case '1':
                tempAutoPidPrefer.id = 1;
                tempAutoPidPrefer.has_temp = 1;
                tempAutoPidPrefer.temp = (int)atof(&text[1]);
                break;
            case '2':
                tempAutoPidPrefer.id = 1;
                tempAutoPidPrefer.has_time = 1;
                tempAutoPidPrefer.time = (int)atof(&text[1]);
                break;
            case '3':
                tempAutoPidPrefer.id = 2;
                tempAutoPidPrefer.has_temp = 1;
                tempAutoPidPrefer.temp = (int)atof(&text[1]);
                break;
            case '4':
                tempAutoPidPrefer.id = 2;
                tempAutoPidPrefer.has_time = 1;
                tempAutoPidPrefer.time = (int)atof(&text[1]);
                break;
            }
            disControlPrint.temppidpre = &tempAutoPidPrefer;
            break;
        case '5':
        case '7':
            disControlPrint.has_startautopid = 1;
            switch (*text) {
            case '5':
                disControlPrint.startautopid = 1;
                break;
            case '7':
                disControlPrint.startautopid = 2;
                break;
            }
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:8666", "Error control instruction\n");
            break;
        }
        break;
    case UI_SET_TEMP_PID_PARA:
        logcImpl(1, "Message/ServerMessage.c:8672", "UI_SET_TEMP_PID_PARA");
        switch (*text) {
        case '1':
        case '2':
        case '3':
            switch (*text) {
            case '1':
                snprintf(para, sizeof(para), "P%s", &text[1]);
                break;
            case '2':
                snprintf(para, sizeof(para), "I%s", &text[1]);
                break;
            case '3':
                snprintf(para, sizeof(para), "D%s", &text[1]);
                break;
            }
            disControlPrint.has_hotendpid = 1;
            disControlPrint.hotendpid.data = (uint8_t *)para;
            disControlPrint.hotendpid.len = strlen(para);
            break;
        case '4':
        case '5':
        case '6':
            switch (*text) {
            case '4':
                snprintf(para, sizeof(para), "P%s", &text[1]);
                break;
            case '5':
                snprintf(para, sizeof(para), "I%s", &text[1]);
                break;
            case '6':
                snprintf(para, sizeof(para), "D%s", &text[1]);
                break;
            }
            disControlPrint.has_bedpid = 1;
            disControlPrint.bedpid.data = (uint8_t *)para;
            disControlPrint.bedpid.len = strlen(para);
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:8703", "Error control instruction\n");
            break;
        }
        break;
    case UI_SET_PRINT_CONTROL:
        logcImpl(1, "Message/ServerMessage.c:8709", "UI_SET_PRINT_CONTROL");
        disControlPrint.has_printctr = 1;
        switch (*text) {
        case '1':
            disControlPrint.printctr = 1;
            break;
        case '2':
            disControlPrint.printctr = 2;
            break;
        case '3':
            disControlPrint.printctr = 3;
            break;
        case '4':
            disControlPrint.printctr = 4;
            break;
        case '5':
            disControlPrint.printctr = 5;
            break;
        case '6':
            disControlPrint.printctr = 6;
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:8719", "Error control instruction\n");
            break;
        }
        break;
    case UI_SET_PRINT_DOUBLE_SPEED:
        logcImpl(1, "Message/ServerMessage.c:8725", "UI_SET_PRINT_DOUBLE_SPEED");
        snprintf(para, sizeof(para), "S%s", text);
        disControlPrint.has_speedmultiple = 1;
        disControlPrint.speedmultiple.data = (uint8_t *)para;
        disControlPrint.speedmultiple.len = strlen(para) + 1;
        break;
    case UI_SET_SYSTEM_LANGUAGE:
        logcImpl(1, "Message/ServerMessage.c:8734", "UI_SET_SYSTEM_LANGUAGE");
        systemSetting.has_language = 1;
        systemSetting.language = atoi(text);
        disControlPrint.syssetting = &systemSetting;
        break;
    case UI_SET_PRINT_FLOW_PARA:
        logcImpl(1, "Message/ServerMessage.c:8742", "UI_SET_PRINT_FLOW_PARA");
        snprintf(para, sizeof(para), "S%s", text);
        disControlPrint.has_flowmultiple = 1;
        disControlPrint.flowmultiple.data = (uint8_t *)para;
        disControlPrint.flowmultiple.len = strlen(para) + 1;
        break;
    case UI_SET_ERRORCODE_HANDLE:
        switch (*text) {
        case '1':
            logcImpl(1, "Message/ServerMessage.c:8755", "UI_SET_RESTART_ERRORCODE");
            disControlPrint.has_clearfaultcode = 1;
            memset(&deviceState.fault, 0, sizeof(deviceState.fault));
            break;
        case '2':
            logcImpl(1, "Message/ServerMessage.c:8762", "UI_SET_ERRORCODE_HANDLE");
            disControlPrint.has_clearfaultcode = 1;
            disControlPrint.has_popup_fault_code = 1;
            disControlPrint.popup_fault_code = atoi(&text[1]);
            memset(&deviceState.fault, 0, sizeof(deviceState.fault));
            break;
        default:
            break;
        }
        break;
    case UI_SET_RESTART_KLIPPER:
        logcImpl(1, "Message/ServerMessage.c:8777", "UI_SET_RESTART_KLIPPER");
        switch (*text) {
        case '1':
            disControlPrint.has_restartklipper = 1;
            break;
        case '2':
            disControlPrint.has_firmwarerestart = 1;
            break;
        case '3':
            disControlPrint.has_retrymaterialbox = 1;
            break;
        case '4':
            disControlPrint.has_retrymotor = 1;
            break;
        case '5':
            disControlPrint.has_clearmaterialbox = 1;
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:8785", "Error control instruction\n");
            break;
        }
        break;
    case UI_SET_START_DEVICE_UPGRADE: {
        logcImpl(1, "Message/ServerMessage.c:8791", "UI_SET_START_DEVICE_UPGRADE");
        UpgradeInfo *list[8];
        for (int i = 0; i <= 7; i++) {
            list[i] = &upgrades[i];
        }
        int count = 0;
        switch (*text) {
        case '1':
        case '2': {
            UpgradeInfo *upgrade = list[count++];
            upgrade_info__init(upgrade);
            upgrade->devicetype = 0;
            if ((*text & 1) != 0) {
                upgrade->has_url = 1;
                upgrade->url.data = (uint8_t *)onlineUpgrades[upgrade->devicetype].url;
                upgrade->url.len = strlen(onlineUpgrades[upgrade->devicetype].url);
                break;
            }
            upgrade->has_imagepath = 1;
            upgrade->imagepath.data = (uint8_t *)usbUpgrades[upgrade->devicetype].imagePath;
            upgrade->imagepath.len = strlen(usbUpgrades[upgrade->devicetype].imagePath);
            break;
        }
        case '3':
        case '4': {
            UpgradeInfo *upgrade = list[count++];
            upgrade_info__init(upgrade);
            upgrade->devicetype = 1;
            if ((*text & 1) != 0) {
                upgrade->has_url = 1;
                upgrade->url.data = (uint8_t *)onlineUpgrades[upgrade->devicetype].url;
                upgrade->url.len = strlen(onlineUpgrades[upgrade->devicetype].url);
                break;
            }
            upgrade->has_imagepath = 1;
            upgrade->imagepath.data = (uint8_t *)usbUpgrades[upgrade->devicetype].imagePath;
            upgrade->imagepath.len = strlen(usbUpgrades[upgrade->devicetype].imagePath);
            break;
        }
        case '5':
        case '6': {
            long selectId = strtol(&text[1], NULL, 16);
            logcImpl(1, "Message/ServerMessage.c:8835", "selectId = %d", selectId);
            if ((selectId & 1) != 0) {
                UpgradeInfo *upgrade = list[count++];
                upgrade_info__init(upgrade);
                upgrade->devicetype = 4;
                if ((*text & 1) != 0) {
                    upgrade->has_url = 1;
                    upgrade->url.data = (uint8_t *)onlineUpgrades[upgrade->devicetype].url;
                    upgrade->url.len = strlen(onlineUpgrades[upgrade->devicetype].url);
                } else {
                    upgrade->has_imagepath = 1;
                    upgrade->imagepath.data = (uint8_t *)usbUpgrades[upgrade->devicetype].imagePath;
                    upgrade->imagepath.len = strlen(usbUpgrades[upgrade->devicetype].imagePath);
                }
            }
            if ((selectId & 2) != 0) {
                UpgradeInfo *upgrade = list[count++];
                upgrade_info__init(upgrade);
                upgrade->devicetype = 5;
                if ((*text & 1) != 0) {
                    upgrade->has_url = 1;
                    upgrade->url.data = (uint8_t *)onlineUpgrades[upgrade->devicetype].url;
                    upgrade->url.len = strlen(onlineUpgrades[upgrade->devicetype].url);
                } else {
                    upgrade->has_imagepath = 1;
                    upgrade->imagepath.data = (uint8_t *)usbUpgrades[upgrade->devicetype].imagePath;
                    upgrade->imagepath.len = strlen(usbUpgrades[upgrade->devicetype].imagePath);
                }
            }
            if ((selectId & 4) != 0) {
                UpgradeInfo *upgrade = list[count++];
                upgrade_info__init(upgrade);
                upgrade->devicetype = 6;
                if ((*text & 1) != 0) {
                    upgrade->has_url = 1;
                    upgrade->url.data = (uint8_t *)onlineUpgrades[upgrade->devicetype].url;
                    upgrade->url.len = strlen(onlineUpgrades[upgrade->devicetype].url);
                } else {
                    upgrade->has_imagepath = 1;
                    upgrade->imagepath.data = (uint8_t *)usbUpgrades[upgrade->devicetype].imagePath;
                    upgrade->imagepath.len = strlen(usbUpgrades[upgrade->devicetype].imagePath);
                }
            }
            if ((selectId & 8) != 0) {
                UpgradeInfo *upgrade = list[count++];
                upgrade_info__init(upgrade);
                upgrade->devicetype = 7;
                if ((*text & 1) != 0) {
                    upgrade->has_url = 1;
                    upgrade->url.data = (uint8_t *)onlineUpgrades[upgrade->devicetype].url;
                    upgrade->url.len = strlen(onlineUpgrades[upgrade->devicetype].url);
                } else {
                    upgrade->has_imagepath = 1;
                    upgrade->imagepath.data = (uint8_t *)usbUpgrades[upgrade->devicetype].imagePath;
                    upgrade->imagepath.len = strlen(usbUpgrades[upgrade->devicetype].imagePath);
                }
            }
            break;
        }
        default:
            logcImpl(2, "Message/ServerMessage.c:8899", "Error control instruction\n");
            break;
        }
        if ((*text & 1) != 0) {
            upgradeInfoList.n_ota = count;
            upgradeInfoList.ota = list;
        } else {
            upgradeInfoList.n_local = count;
            upgradeInfoList.local = list;
        }
        disControlPrint.startupgrade = &upgradeInfoList;
        break;
    }
    case UI_SET_DEVICE_STATE_PUSH:
        logcImpl(1, "Message/ServerMessage.c:8916", "UI_SET_DEVICE_STATE_PUSH");
        switch (*text) {
        case '1':
            logcImpl(1, "Message/ServerMessage.c:8921", "exit screen saver ...!");
            fullScreenTicks = 0;
            break;
        case '2':
            logcImpl(1, "Message/ServerMessage.c:8927", "exit screen saver ...!");
            screenSaverTicks = 0;
            SetScreenOn(1);
            break;
        case '3':
            logcImpl(1, "Message/ServerMessage.c:8944", "start resonance testing");
            disControlPrint.has_resonancetest = 1;
            disControlPrint.resonancetest.data = (uint8_t *)&text[1];
            disControlPrint.resonancetest.len = strlen((char *)disControlPrint.resonancetest.data) + 1;
            break;
        case '6':
            logcImpl(1, "Message/ServerMessage.c:8952", "update user cxy info");
            disControlPrint.has_updateusercxyinfo = 1;
            break;
        case 'a': {
            logcImpl(1, "Message/ServerMessage.c:8958", "set laser calibration");
            disControlPrint.has_lasercalibration = 1;
            char answer[2048] = {0};
            snprintf(answer, sizeof(answer), "%c%d", *text, 0);
            ShowResult(item, strlen(answer) + 1, answer);
            break;
        }
        case 'c':
            snprintf(para, sizeof(para), "%s", &text[1]);
            mutableTypeData2.has_bytes_v = 1;
            mutableTypeData2.bytes_v.data = (uint8_t *)para;
            mutableTypeData2.bytes_v.len = strlen(para);
            disControlPrint.excludeobject = &mutableTypeData2;
            break;
        case 'e':
            snprintf(para, sizeof(para), "%s", &text[1]);
            mutableTypeData4.has_bytes_v = 1;
            mutableTypeData4.bytes_v.data = (uint8_t *)para;
            mutableTypeData4.bytes_v.len = strlen(para);
            disControlPrint.modifymaterial = &mutableTypeData4;
            logcImpl(1, "Message/ServerMessage.c:8982", "modifymaterial.bytes_v.data : %s\n",
                     (char *)mutableTypeData4.bytes_v.data);
            logcImpl(1, "Message/ServerMessage.c:8983", "modifymaterial.bytes_v.len : %d\n",
                     mutableTypeData4.bytes_v.len);
            break;
        case 'f':
            logcImpl(1, "Message/ServerMessage.c:8988", "start belt tension");
            disControlPrint.has_belttension = 1;
            disControlPrint.belttension.data = (uint8_t *)&text[1];
            disControlPrint.belttension.len = strlen((char *)disControlPrint.belttension.data) + 1;
            break;
        case 'g':
            disControlPrint.has_enablecfs = 1;
            disControlPrint.enablecfs = atoi(&text[1]);
            logcImpl(1, "Message/ServerMessage.c:8998", "set cfs print : %d", disControlPrint.enablecfs);
            break;
        case 'h':
            disControlPrint.has_cuttercalibrate = 1;
            disControlPrint.cuttercalibrate.data = (uint8_t *)&text[1];
            disControlPrint.cuttercalibrate.len = strlen((char *)disControlPrint.cuttercalibrate.data) + 1;
            break;
        case 'n': {
            char *part = strtok(&text[1], "\t");
            if (part != NULL) {
                logcImpl(1, "Message/ServerMessage.c:9012", "title 1 = %s", part);
                setMaintainItem.title_1.data = (uint8_t *)part;
                setMaintainItem.title_1.len = strlen(part) + 1;
            }
            part = strtok(NULL, "\t");
            if (part != NULL) {
                logcImpl(1, "Message/ServerMessage.c:9018", "title 2 = %s", part);
                setMaintainItem.title_2.data = (uint8_t *)part;
                setMaintainItem.title_2.len = strlen(part) + 1;
            }
            part = strtok(NULL, "\t");
            if (part != NULL) {
                logcImpl(1, "Message/ServerMessage.c:9024", "value = %s", part);
                setMaintainItem.value = atoi(part);
            } else {
                setMaintainItem.value = 0;
            }
            disControlPrint.devmaintain = &setMaintainItem;
            break;
        }
        case 'o':
            modifyHwConfig.has_nozzlediameter = 1;
            modifyHwConfig.nozzlediameter = atof(&text[1]);
            disControlPrint.hwconfig = &modifyHwConfig;
            break;
        case 'u':
            systemSetting.has_hotbedwaitsw = 1;
            systemSetting.hotbedwaitsw = atoi(&text[1]);
            disControlPrint.syssetting = &systemSetting;
            break;
        case 'v':
            logcImpl(1, "Message/ServerMessage.c:9048", "start double z testing");
            disControlPrint.has_doublezcalibrate = 1;
            disControlPrint.doublezcalibrate.data = (uint8_t *)&text[1];
            disControlPrint.doublezcalibrate.len = strlen((char *)disControlPrint.doublezcalibrate.data) + 1;
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:9054", "Error control instruction\n");
            break;
        }
        break;
    case UI_SET_USER_EXPORT_LOG:
        logcImpl(1, "Message/ServerMessage.c:9060", "UI_SET_USER_EXPORT_LOG");
        switch (*text) {
        case '1':
            ExportLog(&text[1]);
            break;
        case '2':
            logcImpl(1, "Message/ServerMessage.c:9070", "upload local log");
            disControlPrint.has_uploadlocallog = 1;
            disControlPrint.uploadlocallog.data = (uint8_t *)"";
            disControlPrint.uploadlocallog.len = 0;
            logUploading = 1;
            break;
        case '3': {
            logcImpl(1, "Message/ServerMessage.c:9079", "upload local video = %s", &text[1]);
            int id = atoi(&text[1]);
            char found = 0;
            if (access(FileManagerGetDelayImageInfoPath(), F_OK) == 0) {
                struct json_object *root = json_object_from_file(FileManagerGetDelayImageInfoPath());
                if (root != NULL) {
                    struct json_object *list = json_object_object_get(root, "list");
                    int count = json_object_array_length(list);
                    logcImpl(1, "Message/ServerMessage.c:9092", "imageSize = %d", count);
                    if (id <= count) {
                        struct json_object *image = json_object_array_get_idx(list, id - 1);
                        const char *video = json_object_get_string(json_object_object_get(image, "video"));
                        snprintf(para, sizeof(para), "%s", video);
                        found = 1;
                    }
                    json_object_put(root);
                } else {
                    logcImpl(2, "Message/ServerMessage.c:9103", "read json object fail\n");
                }
            } else {
                logcImpl(1, "Message/ServerMessage.c:9105", "no delay image\n");
            }
            char answer[2048] = {0};
            if (found != 0) {
                snprintf(answer, sizeof(answer), "30");
            } else {
                snprintf(answer, sizeof(answer), "32");
            }
            ShowResult(UI_SET_USER_EXPORT_LOG, strlen(answer) + 1, answer);
            if (found != 0) {
                disControlPrint.has_uploadlocalvideo = 1;
                disControlPrint.uploadlocalvideo.data = (uint8_t *)para;
                disControlPrint.uploadlocalvideo.len = strlen(para) + 1;
            }
            break;
        }
        default:
            logcImpl(2, "Message/ServerMessage.c:9121", "Error control instruction\n");
            break;
        }
        break;
    case UI_SET_CAMERA_PARAMETERS:
        logcImpl(1, "Message/ServerMessage.c:9127", "UI_SET_CAMERA_PARAMETERS");
        switch (*text) {
        case '1':
            delayImagePrefer.has_sw = 1;
            delayImagePrefer.sw = atoi(&text[1]);
            break;
        case '2':
            delayImagePrefer.has_location = 1;
            delayImagePrefer.location = atoi(&text[1]);
            break;
        case '3':
            delayImagePrefer.has_interval = 1;
            delayImagePrefer.interval = atoi(&text[1]);
            break;
        case '4':
            delayImagePrefer.has_frame = 1;
            delayImagePrefer.frame = atoi(&text[1]);
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:9154", "Error control instruction\n");
            break;
        }
        disControlPrint.delayimagepre = &delayImagePrefer;
        break;
    case UI_SET_POWER_LOSS_PARA:
        logcImpl(1, "Message/ServerMessage.c:9161", "UI_SET_POWER_LOSS_PARA");
        switch (*text) {
        case '1':
            powerLossPrefer.has_sw = 1;
            powerLossPrefer.sw = atoi(&text[1]);
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:9170", "Error control instruction\n");
            break;
        }
        disControlPrint.powerlosspre = &powerLossPrefer;
        break;
    case UI_SET_AI_CONTROL_PARA:
        logcImpl(1, "Message/ServerMessage.c:9177", "UI_SET_AI_CONTROL_PARA");
        switch (*text) {
        case '1':
            aiControlPrefer.has_sw = 1;
            aiControlPrefer.sw = atoi(&text[1]);
            break;
        case '2':
            aiControlPrefer.has_detection = 1;
            aiControlPrefer.detection = atoi(&text[1]);
            break;
        case '3':
            aiControlPrefer.has_pauseprint = 1;
            aiControlPrefer.pauseprint = atoi(&text[1]);
            break;
        case '4':
            aiControlPrefer.has_firstfloor = 1;
            aiControlPrefer.firstfloor = atoi(&text[1]);
            break;
        case '5':
            aiControlPrefer.has_flowdetect = 1;
            aiControlPrefer.flowdetect = atoi(&text[1]);
            break;
        case '6':
            aiControlPrefer.has_aimode = 1;
            aiControlPrefer.aimode = atoi(&text[1]);
            break;
        case '7':
            aiControlPrefer.has_flow_em_detect = 1;
            aiControlPrefer.flow_em_detect = atoi(&text[1]);
            break;
        case '8':
            aiControlPrefer.has_waste_switch = 1;
            aiControlPrefer.waste_switch = atoi(&text[1]);
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:9228", "Error control instruction\n");
            break;
        }
        disControlPrint.aipre = &aiControlPrefer;
        break;
    case UI_SET_KLIPPER_CONSOLE_CMD:
        logcImpl(1, "Message/ServerMessage.c:9235", "UI_SET_KLIPPER_CONSOLE_CMD");
        snprintf(para, sizeof(para), "%s", text);
        disControlPrint.has_consolectl = 1;
        disControlPrint.consolectl.data = (uint8_t *)para;
        disControlPrint.consolectl.len = strlen(para) + 1;
        break;
    case UI_SET_MULTI_COLOR_COX_MATCH_CMD:
        logcImpl(1, "Message/ServerMessage.c:9245", "UI_SET_MULTI_COLOR_COX_MATCH_CMD");
        snprintf(para, sizeof(para), "%s", text);
        disControlPrint.has_multicolorautomatch = 1;
        disControlPrint.multicolorautomatch.data = (uint8_t *)para;
        disControlPrint.multicolorautomatch.len = strlen(para) + 1;
        break;
    case UI_SET_IN_AND_OUT_MULTI_COLOR_MATERIAL: {
        logcImpl(1, "Message/ServerMessage.c:9256", "UI_SET_IN_AND_OUT_MULTI_COLOR_MATERIAL => %s", text);
        char *part = strtok(text, "\t");
        switch (*text) {
        case '1':
            loadQuitMaterial.has_targettemp = 1;
            loadQuitMaterial.targettemp = atoi(&part[1]);
            part = strtok(NULL, "\t");
            if (part != NULL) {
                loadQuitMaterial.has_length = 1;
                loadQuitMaterial.length = atoi(part);
            }
            part = strtok(NULL, "\t");
            if (part != NULL) {
                loadQuitMaterial.has_speed = 1;
                loadQuitMaterial.speed = atoi(part);
            }
            part = strtok(NULL, "\t");
            if (part != NULL) {
                loadQuitMaterial.has_loadmode = 1;
                loadQuitMaterial.loadmode = atoi(part);
            }
            part = strtok(NULL, "\t");
            if (part != NULL) {
                snprintf(para, sizeof(para), "%s", part);
                logcImpl(1, "Message/ServerMessage.c:9292", "paraBuff = %s", para);
                loadQuitMaterial.has_materiaid = 1;
                loadQuitMaterial.materiaid.data = (uint8_t *)para;
                loadQuitMaterial.materiaid.len = strlen(para) + 1;
            }
            disControlPrint.loadmulticolormaterial = &loadQuitMaterial;
            break;
        case '2':
            loadQuitMaterial.has_targettemp = 1;
            loadQuitMaterial.targettemp = atoi(&part[1]);
            logcImpl(1, "Message/ServerMessage.c:9308", "material.targettemp = %d,%s", loadQuitMaterial.targettemp,
                     &part[1]);
            part = strtok(NULL, "\t");
            if (part != NULL) {
                loadQuitMaterial.has_length = 1;
                loadQuitMaterial.length = atoi(part);
            }
            logcImpl(1, "Message/ServerMessage.c:9315", "material.length = %d,%s", loadQuitMaterial.length, part);
            part = strtok(NULL, "\t");
            if (part != NULL) {
                loadQuitMaterial.has_speed = 1;
                loadQuitMaterial.speed = atoi(part);
            }
            part = strtok(NULL, "\t");
            if (part != NULL && *part != 0) {
                snprintf(para, sizeof(para), "%s", part);
                logcImpl(1, "Message/ServerMessage.c:9327", "quit paraBuff = %s", para);
                loadQuitMaterial.has_materiaid = 1;
                loadQuitMaterial.materiaid.data = (uint8_t *)para;
                loadQuitMaterial.materiaid.len = strlen(para) + 1;
            }
            disControlPrint.quitmulticolormaterial = &loadQuitMaterial;
            break;
        case '3':
            dryBox.boxid = atoi(&part[1]);
            logcImpl(1, "Message/ServerMessage.c:9340", "-----box id : %d", dryBox.boxid);
            part = strtok(NULL, "\t");
            if (part != NULL) {
                dryBox.has_storeid = 1;
                dryBox.storeid = atoi(part);
                part = strtok(NULL, "\t");
                if (part != NULL) {
                    dryBox.has_temp = 1;
                    dryBox.temp = atoi(part);
                }
                part = strtok(NULL, "\t");
                if (part != NULL) {
                    dryBox.has_time = 1;
                    dryBox.time = atoi(part);
                }
                dryBox.mode = 1;
            }
            disControlPrint.dryboxproc = &dryBox;
            break;
        case '4':
            dryBox.boxid = atoi(&part[1]);
            logcImpl(1, "Message/ServerMessage.c:9371", "-----box id : %d", dryBox.boxid);
            part = strtok(NULL, "\t");
            if (part != NULL) {
                dryBox.has_autosw = 1;
                dryBox.autosw = atoi(part) != 0;
                if (atoi(part) == 0) {
                    dryBox.has_storeid = 1;
                    dryBox.storeid = 3;
                } else {
                    dryBox.has_storeid = 1;
                    dryBox.storeid = atoi(part);
                }
                dryBox.mode = 5;
            }
            disControlPrint.dryboxproc = &dryBox;
            break;
        case '5':
            dryBox.boxid = atoi(&part[1]);
            logcImpl(1, "Message/ServerMessage.c:9397", "-----box id : %d", dryBox.boxid);
            part = strtok(NULL, "\t");
            if (part != NULL) {
                dryBox.has_storeid = 1;
                dryBox.storeid = atoi(part);
                dryBox.mode = 0;
            }
            disControlPrint.dryboxproc = &dryBox;
            break;
        case '6':
            dryBox.boxid = atoi(&part[1]);
            logcImpl(1, "Message/ServerMessage.c:9414", "-----box id : %d", dryBox.boxid);
            part = strtok(NULL, "\t");
            if (part != NULL) {
                dryBox.has_storeid = 1;
                dryBox.storeid = atoi(part);
                part = strtok(NULL, "\t");
                if (part != NULL) {
                    dryBox.has_temp = 1;
                    dryBox.temp = atoi(part);
                }
                part = strtok(NULL, "\t");
                if (part != NULL) {
                    dryBox.has_time = 1;
                    dryBox.time = atoi(part);
                }
                dryBox.mode = 3;
            }
            disControlPrint.dryboxproc = &dryBox;
            break;
        default:
            logcImpl(2, "Message/ServerMessage.c:9442", "Error control instruction\n");
            break;
        }
        break;
    }
    case UI_SET_START_PRINT_FILE | UI_SET_IN_AND_OUT_MATERIAL | UI_SET_KLIPPER_CONSOLE_CMD:
        logcImpl(1, "Message/ServerMessage.c:9448", "tempBuff = %s", text);
        refreshRfidMaterial.has_boxid = 1;
        refreshRfidMaterial.boxid = atoi(text);
        if (text[1] == 'E') {
            refreshRfidMaterial.has_allrefresh = 1;
        } else {
            refreshRfidMaterial.has_materialid = 1;
            snprintf(para, sizeof(para), "%s", &text[1]);
            logcImpl(1, "Message/ServerMessage.c:9457", "paraBuff = %s", para);
            refreshRfidMaterial.has_materialid = 1;
            refreshRfidMaterial.materialid.data = (uint8_t *)para;
            refreshRfidMaterial.materialid.len = strlen(para) + 1;
        }
        logcImpl(1, "Message/ServerMessage.c:9463", "material.boxid : %d, material.materiaid : %s\n",
                 refreshRfidMaterial.boxid, (char *)refreshRfidMaterial.materialid.data);
        disControlPrint.refreshmaterial = &refreshRfidMaterial;
        break;
    case UI_SET_MATERIAL_BOX_CONFIG:
        logcImpl(1, "Message/ServerMessage.c:9471", "UI_SET_MATERIAL_BOX_CONFIG, data = %c%c", *text, text[1]);
        switch (*text) {
        case '0':
            materialBoxConfig.has_filament_detect = 1;
            materialBoxConfig.filament_detect = atoi(&text[1]);
            break;
        case '1':
            materialBoxConfig.has_filament_check_on_start = 1;
            materialBoxConfig.filament_check_on_start = atoi(&text[1]);
            break;
        case '2':
            materialBoxConfig.has_filament_capacity_update = 1;
            materialBoxConfig.filament_capacity_update = atoi(&text[1]);
            break;
        case '3':
            materialBoxConfig.has_filament_auto_refill = 1;
            materialBoxConfig.filament_auto_refill = atoi(&text[1]);
            break;
        default:
            break;
        }
        disControlPrint.materialboxconfig = &materialBoxConfig;
        break;
    default:
        logcImpl(2, "Message/ServerMessage.c:9496", "ui set state cmd fail!; cmd = [%d]\n", item);
        break;
    }
    unsigned char packed[8192] = {0};
    size_t len = dis_control_print__pack(&disControlPrint, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY_SERVER, 336, packed, len);
    size_t size = len + 16;
    SendMessageToServer(&frame, size);
    return 0;
}

int SetPrinterRefresh(unsigned char flag)
{
    logcImpl(1, "Message/ServerMessage.c:9517", "SetPrinter Refresh flag = %d", flag);
    return 0;
}

int SetPrinterBuzzer(unsigned char tone)
{
    logcImpl(1, "Message/ServerMessage.c:9529", "SetPrinter buzzer flag = %d", tone);
    char text[64] = {0};
    snprintf(text, sizeof(text), "%d", tone);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY_SERVER, 200, text, sizeof(text));
    size_t length = 80;
    SendMessageToServer(&frame, length);
    if (tone == 1) {
        fullScreenTicks = 0;
        screenSaverTicks = 0;
    }
    return 0;
}

int SendFaultText(int code, const char *text)
{
    char line[512] = {0};
    snprintf(line, sizeof(line), "%d\t%s", code, text != NULL ? text : "");
    MsgFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.mtype = 1;
    frame.origin = 56;
    frame.cmd = 369;
    frame.len = strlen(line) + 1;
    memcpy(frame.data, line, strlen(line) + 1 < 8192 ? strlen(line) + 1 : 8192);
    size_t length = strlen(line) + 17;
    SendMessageToServer(&frame, length);
    return 0;
}

void DisStartLaserTest(int step)
{
    logcImpl(1, "Message/ServerMessage.c:9568", "DisStartLaserTest =%d\n", step);
    char text[64] = {0};
    snprintf(text, sizeof(text), "%d", step);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY_SERVER, 356, text, sizeof(text));
    size_t length = 80;
    SendMessageToServer(&frame, length);
}

void DisStartAiDetectTest(int step)
{
    logcImpl(1, "Message/ServerMessage.c:9582", "DisStartAiDetectTest =%d\n", step);
    char text[64] = {0};
    snprintf(text, sizeof(text), "%d", step);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY_SERVER, 358, text, sizeof(text));
    size_t length = 80;
    SendMessageToServer(&frame, length);
}

void FactoryTestControl(int what)
{
    logcImpl(1, "Message/ServerMessage.c:9597", "factory test control = %d", what);
    switch (what) {
    case 0: {
        remove(FileManagerGetPrinterCfgPath());
        char cmd[1024] = {0};
        snprintf(cmd, sizeof(cmd), "cp %s %s", FileManagerGetFactoryPrinterCfgPath(), FileManagerGetPrinterCfgPath());
        system(cmd);
        DisControlPrint disControlPrint = DIS_CONTROL_PRINT__INIT;
        disControlPrint.has_restartklipper = 1;
        unsigned char packed[8192] = {0};
        size_t len = dis_control_print__pack(&disControlPrint, packed);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY_SERVER, 336, packed, len);
        size_t length = len + 16;
        SendMessageToServer(&frame, length);
        char cmd2[256] = {0};
        snprintf(cmd2, sizeof(cmd2), "touch %s && sync", FileManagerGetTmpFactoryTestPath());
        system(cmd2);
        ActiveRestartDisplayServer();
        break;
    }
    case 1:
        remove(FileManagerGetPrinterCfgPath());
        remove(FileManagerGetTmpFactoryTestPath());
        system("/usr/bin/clear_sn_mac.sh pcba_test");
        system("/etc/init.d/klipper stop");
        system("/usr/bin/mcu_reset.sh");
        system("sync && reboot -f");
        break;
    case 2: {
        char cmd[256] = {0};
        snprintf(cmd, sizeof(cmd), "touch %s && sync", FileManagerGetTmpMachineTestPath());
        system(cmd);
        ActiveRestartDisplayServer();
        break;
    }
    case 3:
        remove(FileManagerGetTmpMachineTestPath());
        remove(FileManagerGetTmpMachineBeltTestPath());
        system("sync");
        ActiveRestartMasterServer();
        ActiveRestartDisplayServer();
        break;
    }
}

static bool SaveAiImages(void)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    struct tm *tm = localtime(&now.tv_sec);
    char path[256] = {0};
    snprintf(path, sizeof(path), "%s/%04d-%02d-%02d_%02d-%02d-%02d", FileManagerGetAiImagePath(), tm->tm_year + 1900,
             tm->tm_mon + 1, tm->tm_mday, tm->tm_hour, tm->tm_min, tm->tm_sec);
    if (access(path, F_OK) != 0) {
        char cmd[300] = {0};
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", path);
        char output[1024] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Message/ServerMessage.c:9679", "system fail! res = %s\n", output);
        }
    }
    char cmd[1024] = {0};
    snprintf(cmd, sizeof(cmd), "cp %s/*.jpg %s && sync", FileManagerGetAiImagePath(), path);
    logcImpl(1, "Message/ServerMessage.c:9685", "save ai image = %s\n", cmd);
    char output[1024] = {0};
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Message/ServerMessage.c:9688", "system fail! res = %s\n", output);
    }
    return 0;
}

static bool SavePointClouds(void)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    struct tm *tm = localtime(&now.tv_sec);
    char path[256] = {0};
    snprintf(path, sizeof(path), "%s%04d-%02d-%02d_%02d-%02d-%02d", FileManagerGetCrealityTmpPointCloudPath(),
             tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday, tm->tm_hour, tm->tm_min, tm->tm_sec);
    if (access(path, F_OK) != 0) {
        char cmd[300] = {0};
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", path);
        char output[1024] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Message/ServerMessage.c:9716", "system fail! res = %s\n", output);
        }
    }
    char cmd[1024] = {0};
    snprintf(cmd, sizeof(cmd), "cp %s*.temp %s && sync", FileManagerGetCrealityTmpPointCloudPath(), path);
    logcImpl(1, "Message/ServerMessage.c:9722", "save ai image = %s\n", cmd);
    char output[1024] = {0};
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Message/ServerMessage.c:9725", "system fail! res = %s\n", output);
    }
    return 0;
}

void SaveDataCollection(int on)
{
    logcImpl(1, "Message/ServerMessage.c:9737", "save data collection = %d", on);
    switch (on) {
    case 0:
        SaveAiImages();
        break;
    case 1:
        SavePointClouds();
        break;
    }
}

static struct json_object *GetSortedFolder(char *path, int sort)
{
    char *root = NULL;
    char *infoPath = NULL;
    if (strstr(path, deviceState.gcodePath) != NULL) {
        root = deviceState.gcodePath;
        infoPath = FileManagerGetLocalGcodeFileInfoPath();
    } else {
        root = deviceState.udiskPath;
        infoPath = FileManagerGetUdiskGcodeFileInfoPath();
    }
    return DiskInfoGetSortedFolder(path, sort, root, infoPath);
}

static void ShowHotbedWait(int unused)
{
    (void)unused;
    char text[20] = {0};
    snprintf(text, sizeof(text), "u%d", systemConfig.hotbedWaitSw);
    ShowState(UI_GET_DEVICE_STATE_PUSH, strlen(text) + 1, text);
}

static void ShowSmartLightSwitch(int unused)
{
    (void)unused;
    char text[20] = {0};
    snprintf(text, sizeof(text), "t%d", systemConfig.smartLightSw);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}

static void ShowDarkUpgradeSwitch(int unused)
{
    (void)unused;
    char text[20] = {0};
    snprintf(text, sizeof(text), "u%d", systemConfig.darkUpgradeSw);
    ShowState(UI_GET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
}
