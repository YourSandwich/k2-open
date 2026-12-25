/* Every file the program keeps: its settings, the user's choices, what was printed, faults, camera and CFS data.
 * master-server 1.1.8.0's Base/SaveFile/SaveFile.c (0x2bf68-0x3df58), 1:1 reference in stock's function order. GPLv3. */
#include "SaveFile.h"

#include <errno.h>
#include <fcntl.h>
#include <libgen.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#include <json-c/json.h>

#include "CopyFile.h"
#include "DataTrackingActivation.h"
#include "DataTrackingSelfTest.h"
#include "FaultCodeFilterManager.h"
#include "FileManager.h"
#include "Main.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "ShareState.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "UpgradeManager.h"
#include "logc.h"

typedef struct KeyboxItem {
    const char *key;
    int *value;
    unsigned int masked;
    int *found;
} KeyboxItem;

static SystemConfig systemConfig;
static pthread_rwlock_t systemConfigLock;
static pthread_rwlock_t delayImageLock;
static struct json_object *preferJson;
static bool initDone;
static pthread_rwlock_t materialBoxConfigLock;
static pthread_rwlock_t materialBoxInfoLock;
static bool systemConfigLoaded;

void SmartLedSwitch(); /* 0xe124c, smartLed.c: its bool goes over as an int, stock saw no declaration here */
static int NotifyDelayImagePrefer(void);
static int NotifyPowerLossPrefer(void);
static int NotifyAiControlPrefer(void);
static int SaveMaterialBoxConfigToFile(void);

void SaveFileLogJsonKeys(const char *name, struct json_object *obj)
{
    size_t pos;
    struct lh_entry *entry;
    struct lh_table *table;
    const char *key;
    size_t len;
    size_t rest;
    char keys[256];

    if (name == NULL || obj == NULL || !json_object_is_type(obj, json_type_object)) {
        return;
    }
    table = json_object_get_object(obj);
    if (table == NULL || table->head == NULL) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:53", "%s keys: <empty>", name);
        return;
    }
    memset(keys, 0, sizeof(keys));
    pos = 0;
    for (entry = table->head; entry != NULL; entry = entry->next) {
        key = (const char *)entry->k;
        if (key == NULL) {
            continue;
        }
        len = strlen(key);
        if (pos != 0) {
            if (pos + 2 >= sizeof(keys)) {
                break;
            }
            keys[pos++] = ',';
            keys[pos++] = ' ';
        }
        if (pos + len >= sizeof(keys)) {
            rest = sizeof(keys) - 1 - pos;
            if (rest != 0) {
                memcpy(keys + pos, key, rest);
                pos += rest;
            }
            break;
        }
        memcpy(keys + pos, key, len);
        pos += len;
    }
    keys[pos] = '\0';
    logcImpl(1, "Base/SaveFile/SaveFile.c:79", "%s keys: %s", name, keys);
}

void SaveFileLogFileContent(const char *name, const char *path)
{
    FILE *fp;
    long size;
    char *content;
    size_t n;

    if (name == NULL || path == NULL) {
        return;
    }
    fp = fopen(path, "rb");
    if (fp == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:87", "%s read fail: path=%s, errno=%d(%s)", name, path, errno,
                 strerror(errno));
        return;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:91", "%s seek end fail: path=%s, errno=%d(%s)", name, path, errno,
                 strerror(errno));
        fclose(fp);
        return;
    }
    size = ftell(fp);
    if (size < 0) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:97", "%s tell fail: path=%s, errno=%d(%s)", name, path, errno,
                 strerror(errno));
        fclose(fp);
        return;
    }
    if (fseek(fp, 0, SEEK_SET) != 0) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:102", "%s seek set fail: path=%s, errno=%d(%s)", name, path, errno,
                 strerror(errno));
        fclose(fp);
        return;
    }
    content = malloc(size + 1);
    if (content == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:108", "%s no memory to read file, size=%ld", name, size);
        fclose(fp);
        return;
    }
    n = fread(content, 1, size, fp);
    content[n] = '\0';
    fclose(fp);
    logcImpl(1, "Base/SaveFile/SaveFile.c:115", "%s content: %s", name, content);
    free(content);
}

int SaveFileAtomicWrite(const char *path, const char *data, size_t len)
{
    size_t off;
    int fd;
    ssize_t n;
    char *dir;
    char tmpPath[4096];
    char dirPath[4096];

    if (path == NULL || data == NULL) {
        return -1;
    }
    memset(tmpPath, 0, sizeof(tmpPath));
    if (snprintf(tmpPath, sizeof(tmpPath), "%s.tmp", path) >= 4096) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:124", "atomic save path too long: %s", path);
        return -1;
    }
    fd = open(tmpPath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:129", "atomic save open fail: path=%s, errno=%d(%s)", tmpPath, errno,
                 strerror(errno));
        return -1;
    }
    off = 0;
    while (off < len) {
        n = write(fd, data + off, len - off);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            logcImpl(2, "Base/SaveFile/SaveFile.c:137", "atomic save write fail: path=%s, errno=%d(%s)", tmpPath, errno,
                     strerror(errno));
            close(fd);
            unlink(tmpPath);
            return -1;
        }
        off += n;
    }
    if (fsync(fd) != 0) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:145", "atomic save fsync fail: path=%s, errno=%d(%s)", tmpPath, errno,
                 strerror(errno));
        close(fd);
        unlink(tmpPath);
        return -1;
    }
    if (close(fd) != 0) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:151", "atomic save close fail: path=%s, errno=%d(%s)", tmpPath, errno,
                 strerror(errno));
        unlink(tmpPath);
        return -1;
    }
    if (rename(tmpPath, path) != 0) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:156", "atomic save rename fail: tmp=%s, dst=%s, errno=%d(%s)", tmpPath,
                 path, errno, strerror(errno));
        unlink(tmpPath);
        return -1;
    }
    memset(dirPath, 0, sizeof(dirPath));
    if (snprintf(dirPath, sizeof(dirPath), "%s", path) < 4096) {
        dir = dirname(dirPath);
        if (dir != NULL) {
            int dirFd = -1;
            dirFd = open(dir, O_RDONLY | O_DIRECTORY);
            if (dirFd >= 0) {
                fsync(dirFd);
                close(dirFd);
            }
        }
    }
    return 0;
}

int SaveFileAtomicWriteJson(const char *path, struct json_object *obj, int flags)
{
    const char *text;
    size_t len;

    if (path == NULL || obj == NULL) {
        return -1;
    }
    text = json_object_to_json_string_ext(obj, flags);
    if (text == NULL) {
        return -1;
    }
    len = strlen(text);
    return SaveFileAtomicWrite(path, text, len);
}

bool SaveFileIsInitDone(void)
{
    return initDone;
}

void SaveFileSetInitDone(void)
{
    initDone = true;
}

int SaveFileGetDeviceModelId(const char *model)
{
    if (strcmp(model, "CREALITY") == 0) {
        return 1001;
    }
    if (strcmp(model, "CR-10 H1") == 0) {
        return 1002;
    }
    if (strcmp(model, "CR-K1") == 0) {
        return 1003;
    }
    if (strcmp(model, "CR-K1 Max") == 0) {
        return 1004;
    }
    if (strcmp(model, "Nebula Pad") == 0) {
        return 1005;
    }
    if (strcmp(model, "CR-10 SE") == 0) {
        return 1006;
    }
    if (strcmp(model, "K1C") == 0) {
        return 1007;
    }
    if (strcmp(model, "K1 Max SE") == 0) {
        return 1008;
    }
    if (strcmp(model, "GS-01") == 0) {
        return 1009;
    }
    if (strcmp(model, "GS-02") == 0) {
        return 1010;
    }
    if (strcmp(model, "K1 SE") == 0) {
        return 1011;
    }
    if (strcmp(model, "xCeller") == 0) {
        return 1012;
    }
    if (strcmp(model, "F008") == 0) {
        return 1013;
    }
    if (strcmp(model, "F012") == 0 || strcmp(model, "GS-04") == 0) {
        return 1014;
    }
    if (strcmp(model, "F021") == 0 || strcmp(model, "Z2") == 0) {
        return 1015;
    }
    if (strcmp(model, "GS-03") == 0) {
        return 1016;
    }
    if (strcmp(model, "F025") == 0) {
        return 1017;
    }
    if (strcmp(model, "F028") == 0) {
        return 1018;
    }
    if (strcmp(model, "F011") == 0) {
        return 1019;
    }
    if (strcmp(model, "F031") == 0) {
        return 1020;
    }
    if (strcmp(model, "F032") == 0) {
        return 1021;
    }
    if (strcmp(model, "F038") == 0) {
        return 1013;
    }
    logcImpl(3, "Base/SaveFile/SaveFile.c:237", "get device model fail !!\n");
    logcImpl(3, "Base/SaveFile/SaveFile.c:238", "EXIT:!!!\n\n");
    exit(1);
}

static int DefaultBedLength(int model)
{
    (void)model;
    return 220;
}

static int DefaultBedWidth(int model)
{
    (void)model;
    return 220;
}

static int DefaultBedHeight(int model)
{
    (void)model;
    return 270;
}

static int DefaultUiDirection(int model)
{
    switch (model) {
    case 1005:
        return 1;
    case 1006:
        return 1;
    case 1019:
        return 1;
    default:
        return 3;
    }
}

static int DefaultZDirection(int model)
{
    (void)model;
    return 1;
}

static int DefaultSwapWay(int model)
{
    (void)model;
    return 1;
}

static int DefaultDeploySetting(int model)
{
    (void)model;
    return 0;
}

static int DefaultCustomer(void)
{
    char customerId[64] = {0};

    if (SystemCmdGetOutput(FileManagerGetGetCustomerIdCmd(), customerId, sizeof(customerId))) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:314", "get customer id = %s", customerId);
    } else {
        logcImpl(2, "Base/SaveFile/SaveFile.c:316", "get customer id fail !!\n");
    }
    if (strcmp(customerId, "Brazil") == 0) {
        return 101;
    }
    return 0;
}

static int ReadServerOpt(void)
{
    int serverOpt = 0;
    int deploySetting = -1;
    int serverLocal = -1;
    int serverConfig = -1;

    if (SaveFileReadServerConfigFromKeybox(&serverOpt, &deploySetting, &serverLocal, &serverConfig, 0) > 0) {
        if (serverOpt == 2) {
            logcImpl(1, "Base/SaveFile/SaveFile.c:342", "ok server_opt\n");
            return serverLocal;
        }
        logcImpl(3, "Base/SaveFile/SaveFile.c:346",
                 "ok ReadServerConfigFromKeybox, invalid server_opt:%d server_local:%d\n", serverOpt, serverLocal);
    }
    return -1;
}

static int DefaultLanguage(int model)
{
    if (model == 1017) {
        return 0;
    }
    if (ReadServerOpt() == 1) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:369", "Language_Chinese\n");
        return 0;
    }
    return 1;
}

static int DefaultSoundSize(int model)
{
    (void)model;
    return 10;
}

static int DefaultSoundSw(int model)
{
    (void)model;
    return 1;
}

static int DefaultSoundEffect(int model)
{
    (void)model;
    return 1;
}

static int DefaultLightSw(int model)
{
    (void)model;
    return 1;
}

static int DefaultSmartLightSw(int model)
{
    (void)model;
    return 1;
}

static int DefaultHotbedWaitSw(int model)
{
    (void)model;
    return 1;
}

static int DefaultDarkUpgradeSw(int model)
{
    (void)model;
    return 0;
}

static int DefaultLightValue(int model)
{
    (void)model;
    return 100;
}

static int DefaultWifiSw(int model)
{
    (void)model;
    return 1;
}

static int DefaultThemeMode(int model)
{
    (void)model;
    return 1;
}

static int DefaultSelfTestSw(int model)
{
    (void)model;
    return 1;
}

static int DefaultScreensaver(int model)
{
    (void)model;
    return 3;
}

static int DefaultScreenValue(int model)
{
    (void)model;
    return 60;
}

static int DefaultFullScreen(int model)
{
    (void)model;
    return 0;
}

static int DefaultAutoPowerOff(int model)
{
    (void)model;
    return 0;
}

static int DefaultUpgradeRemind(int model)
{
    (void)model;
    return 1;
}

static int DefaultServerLocal(SystemConfig config)
{
    if (config.model == 1017) {
        return 1;
    } else if (config.deploySetting == 1 || config.deploySetting == 3) {
        return 1;
    }
    return 2;
}

static int DefaultAgreePrivacy(int model)
{
    (void)model;
    return 0;
}

static int DefaultDataCollect(int model)
{
    (void)model;
    return 0;
}

int StockFn2d3d4(int model)
{
    (void)model;
    return 0;
}

int StockFn2d3f8(int model)
{
    (void)model;
    return 0;
}

int StockFn2d41c(int model)
{
    (void)model;
    return 0;
}

int StockFn2d440(int model)
{
    (void)model;
    return 0;
}

static int DefaultDelayImageSwitch(int model)
{
    (void)model;
    return 1;
}

static int DefaultDelayImageLocation(int model)
{
    (void)model;
    return 0;
}

static int DefaultDelayImageFrame(int model)
{
    (void)model;
    return 15;
}

static int DefaultDelayImageInterval(int model)
{
    (void)model;
    return 5;
}

static int DefaultDelayImageMinTime(int model)
{
    (void)model;
    return 3;
}

static int DefaultPowerLossSwitch(int model)
{
    (void)model;
    return 1;
}

static int DefaultAiSwitch(int model)
{
    (void)model;
    return 0;
}

static int DefaultAiWasteSwitch(unsigned int model)
{
    switch (model) {
    case 1013:
    case 1018:
        return 0;
    case 1016:
        return 0;
    case 1015:
        return 0;
    case 1014:
        return 0;
    case 1017:
        return 0;
    default:
        return 0;
    }
}

static int DefaultAiDetection(int model)
{
    (void)model;
    return 1;
}

static int DefaultAiPausePrint(int model)
{
    (void)model;
    return 1;
}

static int DefaultAiFirstFloor(int model)
{
    (void)model;
    return 0;
}

static int DefaultAiPastaTime(unsigned int model, unsigned int aiMode)
{
    switch (model) {
    case 1013:
    case 1014:
    case 1015:
    case 1016:
    case 1017:
    case 1018:
    case 1020:
        switch (aiMode) {
        case 1:
            return 25;
        case 2:
            return 25;
        default:
            return 25;
        }
    default:
        switch (aiMode) {
        case 1:
            return 30;
        case 2:
            return 30;
        default:
            return 30;
        }
    }
}

static double DefaultAiPastaTruth(unsigned int model, unsigned int aiMode)
{
    switch (model) {
    case 1013:
    case 1016:
    case 1018:
        switch (aiMode) {
        case 1:
            return 77.5;
        case 2:
            return 67.5;
        default:
            return 77.5;
        }
    case 1014:
    case 1015:
    case 1017:
        switch (aiMode) {
        case 1:
            return 70.0;
        case 2:
            return 65.0;
        default:
            return 70.0;
        }
    default:
        switch (aiMode) {
        case 1:
            return 62.5;
        case 2:
            return 57.5;
        default:
            return 62.5;
        }
    }
}

static double DefaultAiWasteTruth(unsigned int model, unsigned int aiMode)
{
    switch (model) {
    case 1014:
    case 1015:
    case 1017:
        switch (aiMode) {
        case 1:
            return 80.0;
        case 2:
            return 65.0;
        default:
            return 80.0;
        }
    default:
        switch (aiMode) {
        case 1:
            return 80.0;
        case 2:
            return 65.0;
        default:
            return 80.0;
        }
    }
}

static int DefaultAiDataCollect(int model)
{
    (void)model;
    return 0;
}

static double DefaultAiSundriesTruth(unsigned int model)
{
    switch (model) {
    case 1013:
    case 1016:
    case 1018:
        return 62.5;
    case 1014:
    case 1015:
    case 1017:
        return 62.5;
    default:
        return 62.5;
    }
}

static double DefaultAiPlateMissingTruth(unsigned int model)
{
    switch (model) {
    case 1013:
    case 1016:
    case 1018:
    case 1020:
        return 40.0;
    case 1015:
        return 40.0;
    case 1014:
    case 1017:
        return 40.0;
    default:
        return 60.0;
    }
}

static int DefaultAiFlowDetect(int model)
{
    (void)model;
    return 0;
}

static int DefaultAiFlowDetectMode(int model)
{
    (void)model;
    return 0;
}

static int DefaultAiFlowEmDetect(int model)
{
    (void)model;
    return 0;
}

static int DefaultAiOptimalHeight(unsigned int model)
{
    switch (model) {
    case 1013:
    case 1014:
    case 1015:
    case 1016:
    case 1017:
    case 1018:
    case 1020:
        return 20;
    default:
        return 50;
    }
}

static int DefaultAiPlateMissingOptimalHeight(unsigned int model)
{
    switch (model) {
    case 1013:
    case 1014:
    case 1015:
    case 1016:
    case 1017:
    case 1018:
        return 35;
    default:
        return 35;
    }
}

static int DefaultAiMode(int model)
{
    (void)model;
    return 1;
}

static int DefaultEnableSelfTest(int model)
{
    (void)model;
    return 0;
}

static int DefaultServerConfig(int model)
{
    (void)model;
    return 1;
}

static int Utf8CharLen(const unsigned char *text, unsigned int left)
{
    unsigned int len;
    unsigned int i;
    unsigned char lead;
    unsigned int codePoint3;
    unsigned int codePoint4;

    if (text == NULL || left == 0) {
        return 0;
    }
    lead = text[0];
    len = 0;
    if ((signed char)lead >= 0) {
        len = 1;
    } else if ((lead & 0xe0) == 0xc0) {
        len = 2;
    } else if ((lead & 0xf0) == 0xe0) {
        len = 3;
    } else if ((lead & 0xf8) == 0xf0) {
        len = 4;
    } else {
        return 0;
    }
    if (left < len) {
        return 0;
    }
    for (i = 1; i < len; i++) {
        if ((text[i] & 0xc0) != 0x80) {
            return 0;
        }
    }
    switch (len) {
    case 1:
        break;
    case 2:
        if (lead < 0xc2) {
            return 0;
        }
        break;
    case 3:
        codePoint3 = (lead & 0xf) << 12 | (text[1] & 0x3f) << 6 | (text[2] & 0x3f);
        if (codePoint3 >= 0xd800 && codePoint3 <= 0xdfff) {
            return 0;
        }
        if (lead == 0xe0 && (text[1] & 0xe0) == 0x80) {
            return 0;
        }
        break;
    case 4:
        codePoint4 = (lead & 0x7) << 18 | (text[1] & 0x3f) << 12 | (text[2] & 0x3f) << 6 | (text[3] & 0x3f);
        if (codePoint4 > 0x10ffff) {
            return 0;
        }
        if (lead == 0xf5 || lead > 0xf4) {
            return 0;
        }
        if (lead == 0xf0 && (text[1] & 0xf0) == 0x80) {
            return 0;
        }
        break;
    default:
        return 0;
    }
    return len;
}

int SaveFileSaveUserData(void)
{
    struct json_object *root;
    const char *text;
    int ret;
    const char *err;

    pthread_rwlock_rdlock(&systemConfigLock);
    root = json_object_new_object();
    json_object_object_add(root, "total_time", json_object_new_int(systemConfig.totalTime));
    json_object_object_add(root, "creality_num", json_object_new_int(systemConfig.crealityNum));
    json_object_object_add(root, "total_material", json_object_new_int(systemConfig.totalMaterial));
    pthread_rwlock_unlock(&systemConfigLock);
    logcImpl(1, "Base/SaveFile/SaveFile.c:954", "total_time = %d\n", systemConfig.totalTime);
    text = json_object_to_json_string(root);
    ret = SystemCmdWriteEncryptedFile(FileManagerGetUserDataNotDeletedPath(), text, strlen(text));
    json_object_put(root);
    if (ret != -1) {
        return 1;
    }
    err = json_util_get_last_err();
    logcImpl(3, "Base/SaveFile/SaveFile.c:965", "----save userdata json failed, error string : %s",
             err != NULL ? err : "no error");
    return 0;
}

int SaveFileLoadUserData(void)
{
    struct json_object *root;
    struct json_object *value;
    unsigned char *text;

    pthread_rwlock_wrlock(&systemConfigLock);
    value = NULL;
    root = NULL;
    text = SystemCmdReadEncryptedFile(FileManagerGetUserDataNotDeletedPath());
    if (text != NULL) {
        root = json_tokener_parse((const char *)text);
        free(text);
    }
    if (root == NULL) {
        root = json_object_from_file(FileManagerGetUserDataNotDeletedPath());
    }
    if (root == NULL) {
        root = json_object_new_object();
    }
    value = json_object_object_get(root, "total_time");
    if (value == NULL) {
        systemConfig.totalTime = 0;
    } else {
        systemConfig.totalTime = json_object_get_int(value);
    }
    value = json_object_object_get(root, "total_material");
    if (value == NULL) {
        systemConfig.totalMaterial = 0;
    } else {
        systemConfig.totalMaterial = json_object_get_int(value);
    }
    value = json_object_object_get(root, "creality_num");
    if (value == NULL) {
        systemConfig.crealityNum = 0;
    } else {
        systemConfig.crealityNum = json_object_get_int(value);
    }
    pthread_rwlock_unlock(&systemConfigLock);
    json_object_put(root);
    SaveFileSaveUserData();
    return 1;
}

int SaveFileCheckServerConfig(int *serverConfig, int *serverLocal)
{
    if (serverConfig != NULL && *serverConfig != 1) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:1022", "found Invalid Server Config: %d set to:%d",
                 systemConfig.serverConfig, DefaultServerConfig(systemConfig.model));
        return 0;
    }
    if (serverLocal != NULL && (*serverLocal <= 0 || *serverLocal > 2)) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:1032", "found Invalid server_local : %d set to:%d",
                 systemConfig.serverLocal, DefaultServerLocal(systemConfig));
        return 0;
    }
    return 1;
}

int SaveFileSaveSystemVersion(void)
{
    struct json_object *root;
    int ret;
    const char *err;

    pthread_rwlock_rdlock(&systemConfigLock);
    root = json_object_new_object();
    json_object_object_add(root, "sys_version", json_object_new_string(systemConfig.sysVersion));
    json_object_object_add(root, "fw_version", json_object_new_string(systemConfig.fwVersion));
    json_object_object_add(root, "app_version", json_object_new_int(systemConfig.appVersion));
    json_object_object_add(root, "hw_version", json_object_new_string(systemConfig.hwVersion));
    json_object_object_add(root, "hw1_version", json_object_new_string(systemConfig.hw1Version));
    json_object_object_add(root, "st_version", json_object_new_string(systemConfig.stVersion));
    json_object_object_add(root, "website", json_object_new_string(systemConfig.website));
    logcImpl(1, "Base/SaveFile/SaveFile.c:1060",
             "sys_version = %s, fw_version = %s, app_version = %d, hw_version = %s, hw1_version = %s, st_version = %s, "
             "website = %s",
             systemConfig.sysVersion, systemConfig.fwVersion, systemConfig.appVersion, systemConfig.hwVersion,
             systemConfig.hw1Version, systemConfig.stVersion, systemConfig.website);
    pthread_rwlock_unlock(&systemConfigLock);
    ret = SaveFileAtomicWriteJson(FileManagerGetSystemVersionPath(), root, JSON_C_TO_STRING_PRETTY);
    json_object_put(root);
    if (ret == 0) {
        return 1;
    }
    err = json_util_get_last_err();
    logcImpl(3, "Base/SaveFile/SaveFile.c:1071", "----save system version json failed, error string : %s",
             err != NULL ? err : "no error");
    return 0;
}

int SaveFileLoadSystemVersion(void)
{
    struct json_object *root;
    struct json_object *value;

    root = json_object_from_file(FileManagerGetSystemVersionPath());
    if (root == NULL) {
        root = json_object_new_object();
    }
    pthread_rwlock_wrlock(&systemConfigLock);
    value = json_object_object_get(root, "sys_version");
    if (value == NULL) {
        char result[32] = {0};

        if (SystemCmdGetOutput(FileManagerGetOtaGetCurrentVersionScript(), result, sizeof(result))) {
            logcImpl(1, "Base/SaveFile/SaveFile.c:1094", "get system version = %s", result);
            memcpy(systemConfig.sysVersion, result, strlen(result));
        } else {
            logcImpl(2, "Base/SaveFile/SaveFile.c:1097", "get system version fail !!\n");
        }
    } else {
        memcpy(systemConfig.sysVersion, json_object_get_string(value), json_object_get_string_len(value));
    }
    value = json_object_object_get(root, "fw_version");
    if (value == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:1103", "get fw version fail !!\n");
    } else {
        memcpy(systemConfig.fwVersion, json_object_get_string(value), json_object_get_string_len(value));
    }
    value = json_object_object_get(root, "app_version");
    if (value == NULL) {
        systemConfig.appVersion = 1;
    } else {
        systemConfig.appVersion = json_object_get_int(value);
    }
    value = json_object_object_get(root, "hw_version");
    if (value == NULL) {
        char result[32] = {0};

        if (SystemCmdGetOutput(FileManagerGetOtaGetBoardNameScript(), result, sizeof(result))) {
            logcImpl(1, "Base/SaveFile/SaveFile.c:1116", "get hw version = %s", result);
            memcpy(systemConfig.hwVersion, result, strlen(result));
        } else {
            logcImpl(2, "Base/SaveFile/SaveFile.c:1119", "get hw version fail !!\n");
        }
    } else {
        memcpy(systemConfig.hwVersion, json_object_get_string(value), json_object_get_string_len(value));
    }
    value = json_object_object_get(root, "hw1_version");
    if (value == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:1125", "get hw1 version fail !!\n");
    } else {
        memcpy(systemConfig.hw1Version, json_object_get_string(value), json_object_get_string_len(value));
    }
    value = json_object_object_get(root, "st_version");
    if (value == NULL) {
        char result[32] = {0};

        if (SystemCmdGetOutput(FileManagerGetGetStructureVersionCmd(), result, sizeof(result))) {
            logcImpl(1, "Base/SaveFile/SaveFile.c:1133", "get structure version = %s", result);
            memcpy(systemConfig.stVersion, result, strlen(result));
        } else {
            logcImpl(2, "Base/SaveFile/SaveFile.c:1136", "get structure version fail !!\n");
        }
    } else {
        memcpy(systemConfig.stVersion, json_object_get_string(value), json_object_get_string_len(value));
    }
    value = json_object_object_get(root, "website");
    if (value == NULL) {
        memcpy(systemConfig.website, "www.creality.com", 16);
    } else {
        memcpy(systemConfig.website, json_object_get_string(value), json_object_get_string_len(value));
    }
    pthread_rwlock_unlock(&systemConfigLock);
    json_object_put(root);
    SaveFileSaveSystemVersion();
    return 0;
}

int SaveFileSaveSystemConfig(void)
{
    struct json_object *device;
    struct json_object *user;
    struct json_object *root;
    int ret;
    const char *err;

    while (!systemConfigLoaded) {
        usleep(10000);
    }
    pthread_rwlock_rdlock(&systemConfigLock);
    device = json_object_new_object();
    json_object_object_add(device, "device_sn", json_object_new_string(systemConfig.dn));
    json_object_object_add(device, "device_mac", json_object_new_string(systemConfig.deviceMac));
    json_object_object_add(device, "model", json_object_new_int(systemConfig.model));
    json_object_object_add(device, "model_str", json_object_new_string(systemConfig.modelStr));
    json_object_object_add(device, "bed_length", json_object_new_int(systemConfig.bedLength));
    json_object_object_add(device, "bed_width", json_object_new_int(systemConfig.bedWidth));
    json_object_object_add(device, "bed_hight", json_object_new_int(systemConfig.bedHeight));
    json_object_object_add(device, "ui_direction", json_object_new_int(systemConfig.uiDirection));
    json_object_object_add(device, "z_direction", json_object_new_int(systemConfig.zDirection));
    logcImpl(1, "Base/SaveFile/SaveFile.c:1176",
             "device_sn = %s, device_mac = %s, model = %d, model_str = %s, bed_length = %d, bed_width = %d, "
             "bed_hight = %d",
             systemConfig.dn, systemConfig.deviceMac, systemConfig.model, systemConfig.modelStr, systemConfig.bedLength,
             systemConfig.bedWidth, systemConfig.bedHeight);
    logcImpl(1, "Base/SaveFile/SaveFile.c:1178", "ui_direction = %d, z_direction = %d", systemConfig.uiDirection,
             systemConfig.zDirection);
    user = json_object_new_object();
    json_object_object_add(user, "swap_way", json_object_new_int(systemConfig.swapWay));
    json_object_object_add(user, "deploy_setting", json_object_new_int(systemConfig.deploySetting));
    json_object_object_add(user, "customer", json_object_new_int(systemConfig.customer));
    json_object_object_add(user, "language", json_object_new_int(systemConfig.language));
    json_object_object_add(user, "sound_size", json_object_new_int(systemConfig.soundSize));
    json_object_object_add(user, "sound_sw", json_object_new_int(systemConfig.soundSw));
    json_object_object_add(user, "sounde_ffect", json_object_new_int(systemConfig.soundEffect));
    json_object_object_add(user, "light_sw", json_object_new_int(systemConfig.lightSw));
    json_object_object_add(user, "smart_light_sw", json_object_new_int(systemConfig.smartLightSw));
    json_object_object_add(user, "hotbed_wait_sw", json_object_new_int(systemConfig.hotbedWaitSw));
    json_object_object_add(user, "dark_upgrade_sw", json_object_new_int(systemConfig.darkUpgradeSw));
    json_object_object_add(user, "light_value", json_object_new_int(systemConfig.lightValue));
    json_object_object_add(user, "factory_test_type", json_object_new_int(systemConfig.factoryTestType));
    json_object_object_add(user, "wifi_sw", json_object_new_int(systemConfig.wifiSw));
    json_object_object_add(user, "theme_mode", json_object_new_int(systemConfig.themeMode));
    json_object_object_add(user, "self_test_sw", json_object_new_int(systemConfig.selfTestSw));
    json_object_object_add(user, "first_boot_tracked", json_object_new_int(systemConfig.firstBootTracked));
    json_object_object_add(user, "screensaver", json_object_new_int(systemConfig.screensaver));
    json_object_object_add(user, "screen_value", json_object_new_int(systemConfig.screenValue));
    json_object_object_add(user, "full_screen", json_object_new_int(systemConfig.fullScreen));
    json_object_object_add(user, "auto_power_off", json_object_new_int(systemConfig.autoPowerOff));
    json_object_object_add(user, "enableselftest", json_object_new_int(systemConfig.enableSelfTest));
    json_object_object_add(user, "time_zone", json_object_new_string(systemConfig.timeZone));
    json_object_object_add(user, "server_config", json_object_new_int(systemConfig.serverConfig));
    json_object_object_add(user, "upgrade_remind", json_object_new_int(systemConfig.upgradeRemind));
    json_object_object_add(user, "server_local", json_object_new_int(systemConfig.serverLocal));
    json_object_object_add(user, "agree_privacy", json_object_new_int(systemConfig.agreePrivacy));
    json_object_object_add(user, "host_name", json_object_new_string(systemConfig.hostName));
    json_object_object_add(user, "data_collect", json_object_new_int(systemConfig.dataCollect));
    json_object_object_add(user, "device_name", json_object_new_string(systemConfig.deviceName));
    logcImpl(1, "Base/SaveFile/SaveFile.c:1214",
             "swap_way = %d, deploy_setting = %d, customer = %d, language = %d, sound_size = %d, sound_sw = %d, "
             "sounde_ffect = %d",
             systemConfig.swapWay, systemConfig.deploySetting, systemConfig.customer, systemConfig.language,
             systemConfig.soundSize, systemConfig.soundSw, systemConfig.soundEffect);
    logcImpl(1, "Base/SaveFile/SaveFile.c:1217",
             "light_sw = %d, light_value = %d, wifi_sw = %d, theme_mode = %d, self_test_sw = %d, screensaver = %d",
             systemConfig.lightSw, systemConfig.lightValue, systemConfig.wifiSw, systemConfig.themeMode,
             systemConfig.selfTestSw, systemConfig.screensaver);
    logcImpl(1, "Base/SaveFile/SaveFile.c:1220",
             "screen_value = %d, full_screen = %d, auto_power_off = %d, time_zone = %s, server_config = %d, "
             "upgrade_remind = %d",
             systemConfig.screenValue, systemConfig.fullScreen, systemConfig.autoPowerOff, systemConfig.timeZone,
             systemConfig.serverConfig, systemConfig.upgradeRemind);
    logcImpl(1, "Base/SaveFile/SaveFile.c:1222", "server_local = %d, agree_privacy = %d\n", systemConfig.serverLocal,
             systemConfig.agreePrivacy);
    root = json_object_new_object();
    json_object_object_add(root, "device_info", device);
    json_object_object_add(root, "user_info", user);
    pthread_rwlock_unlock(&systemConfigLock);
    ret = SaveFileAtomicWriteJson(FileManagerGetSystemConfigPath(), root, JSON_C_TO_STRING_PRETTY);
    json_object_put(root);
    if (ret == 0) {
        return 1;
    }
    err = json_util_get_last_err();
    logcImpl(3, "Base/SaveFile/SaveFile.c:1236", "----save system config json failed, error string : %s",
             err != NULL ? err : "no error");
    return 0;
}

static void GenerateDeploySetting(SystemConfig *config)
{
    if (config->serverConfig == 1) {
        if (config->serverLocal == 1) {
            config->deploySetting = 1;
        } else {
            config->deploySetting = 2;
        }
    } else if (config->serverConfig == 2) {
        if (config->serverLocal == 1) {
            config->deploySetting = 3;
        } else {
            config->deploySetting = 4;
        }
    } else if (config->serverConfig == 4) {
        config->deploySetting = 6;
    } else {
        config->deploySetting = 5;
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:1267", "generates deploy setting = %d\n", config->deploySetting);
}

static void RestartWebrtc(SystemConfig config)
{
    int deploy = 0;
    char cmd[256];
    char result[1024];

    switch (config.deploySetting) {
    case 5:
        deploy = 0;
        break;
    case 1:
        deploy = 1;
        break;
    case 2:
        deploy = 2;
        break;
    case 3:
        deploy = 3;
        break;
    case 4:
        deploy = 4;
        break;
    case 6:
        deploy = 5;
        break;
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:1288", "webrtc deploy = %d", deploy);
    memset(cmd, 0, sizeof(cmd) - 2);
    snprintf(cmd, sizeof(cmd) - 2, FileManagerGetWebrtcRestartCmd(), deploy);
    logcImpl(1, "Base/SaveFile/SaveFile.c:1293", "restart cmd = %s\n", cmd);
    memset(result, 0, sizeof(result));
    if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:1298", "system fail! res = %s\n", result);
    }
}

static void SetReport(SystemConfig config)
{
    char action[10] = {0};
    char cmd[256];
    char result[1024];

    if (config.agreePrivacy != 0) {
        strcat(action, "start");
    } else {
        strcat(action, "stop");
    }
    memset(cmd, 0, sizeof(cmd) - 2);
    snprintf(cmd, sizeof(cmd) - 2, FileManagerGetReportCmd(), action);
    memset(result, 0, sizeof(result));
    if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:1321", "system fail! res = %s\n", result);
    }
}

static void SetDefaultMaterialDatabasePath(const char *model)
{
    char *defaultPath;
    char path[4096];

    memset(path, 0, sizeof(path));
    snprintf(path, sizeof(path), "%s/%s_%s", FileManagerGetDefaultDefDataMaterialPath(), model,
             "material_database.json");
    defaultPath = FileManagerGetDefaultDefDataMaterialPath();
    memset(defaultPath, 0, strlen(defaultPath));
    if (access(path, F_OK) == 0) {
        strcat(defaultPath, path);
    } else {
        logcImpl(2, "Base/SaveFile/SaveFile.c:1341", "No matching consumables datasheet found\n");
        dirname(path);
        sprintf(defaultPath, "%s/%s", path, "material_database.json");
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:1345", "default material database path = %s",
             FileManagerGetDefaultDefDataMaterialPath());
}

/* Reads an int key of a config object into systemConfig, or the fallback when the key is absent. */
#define LOAD_INT(object, key, field, fallback)                                                                         \
    do {                                                                                                               \
        value = json_object_object_get(object, key);                                                                   \
        if (value == NULL) {                                                                                           \
            systemConfig.field = fallback;                                                                             \
        } else {                                                                                                       \
            systemConfig.field = json_object_get_int(value);                                                           \
        }                                                                                                              \
    } while (0)

int SaveFileLoadSystemConfig(void)
{
    struct json_object *root;
    struct json_object *device;
    struct json_object *user;
    const char *path;
    const char *err;
    struct json_object *value;
    int selfTestDefault;
    char *newline;
    int oldDeploy;
    bool deployChanged;

    pthread_rwlock_wrlock(&systemConfigLock);
    path = FileManagerGetSystemConfigPath();
    if (access(path, F_OK) != 0) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:1360", "system config file missing: %s, errno=%d(%s)", path, errno,
                 strerror(errno));
    }
    root = json_object_from_file(path);
    if (root == NULL) {
        err = json_util_get_last_err();
        logcImpl(2, "Base/SaveFile/SaveFile.c:1366",
                 "read system config file fail: %s, errno=%d(%s), json_err=%s, use default config", path, errno,
                 strerror(errno), err != NULL ? err : "none");
        if (err != NULL && *err != '\0') {
            SaveFileLogFileContent("system config raw json", path);
        }
        root = json_object_new_object();
    }
    if (root != NULL) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:1371", "system config json: %s", json_object_to_json_string_ext(root, 0));
    }
    device = json_object_object_get(root, "device_info");
    if (device != NULL && !json_object_is_type(device, json_type_object)) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:1377", "device_info type invalid, type=%d", json_object_get_type(device));
    }
    if (device != NULL) {
        SaveFileLogJsonKeys("device_info", device);
    }
    if (device == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:1381", "device_info missing, use default device info");
        device = json_object_new_object();
    }
    value = NULL;
    /* Stock clears this buffer inline before each command (fp-116, twice here): at -O0 only the builtin inlines. */
    char result[64] = {0};
    __builtin_memset(result, 0, sizeof(result));
    if (SystemCmdGetOutput(FileManagerGetGetSnCmd(), result, sizeof(result))) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:1391", "get certified sn = %s", result);
        memcpy(systemConfig.dn, result, strlen(result));
    } else {
        logcImpl(2, "Base/SaveFile/SaveFile.c:1394", "get certified sn fail !!\n");
    }
    __builtin_memset(result, 0, sizeof(result));
    if (SystemCmdGetOutput(FileManagerGetGetMacCmd(), result, sizeof(result))) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:1404", "get certified mac = %s", result);
        memcpy(systemConfig.deviceMac, result, strlen(result));
    } else {
        logcImpl(2, "Base/SaveFile/SaveFile.c:1407", "get certified mac fail !!\n");
    }
    value = json_object_object_get(device, "model_str");
    if (value == NULL) {
        __builtin_memset(result, 0, sizeof(result));
        if (SystemCmdGetOutput(FileManagerGetGetModelCmd(), result, sizeof(result))) {
            logcImpl(1, "Base/SaveFile/SaveFile.c:1419", "get device model str = %s", result);
            memcpy(systemConfig.modelStr, result, strlen(result));
        } else {
            logcImpl(3, "Base/SaveFile/SaveFile.c:1422", "get device model fail !!\n");
        }
    } else {
        memcpy(systemConfig.modelStr, json_object_get_string(value), json_object_get_string_len(value));
    }
    SetDefaultMaterialDatabasePath(systemConfig.modelStr);
    value = json_object_object_get(device, "model");
    systemConfig.model = SaveFileGetDeviceModelId(systemConfig.modelStr);
    LOAD_INT(device, "bed_length", bedLength, DefaultBedLength(systemConfig.model));
    LOAD_INT(device, "bed_width", bedWidth, DefaultBedWidth(systemConfig.model));
    LOAD_INT(device, "bed_hight", bedHeight, DefaultBedHeight(systemConfig.model));
    LOAD_INT(device, "ui_direction", uiDirection, DefaultUiDirection(systemConfig.model));
    LOAD_INT(device, "z_direction", zDirection, DefaultZDirection(systemConfig.model));
    user = json_object_object_get(root, "user_info");
    if (user != NULL && !json_object_is_type(user, json_type_object)) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:1463", "user_info type invalid, type=%d", json_object_get_type(user));
    }
    if (user != NULL) {
        SaveFileLogJsonKeys("user_info", user);
    }
    if (user == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:1467", "user_info missing, use default user info");
        user = json_object_new_object();
    }
    LOAD_INT(user, "swap_way", swapWay, DefaultSwapWay(systemConfig.model));
    LOAD_INT(user, "deploy_setting", deploySetting, DefaultDeploySetting(systemConfig.model));
    LOAD_INT(user, "customer", customer, DefaultCustomer());
    LOAD_INT(user, "language", language, DefaultLanguage(systemConfig.model));
    LOAD_INT(user, "sound_size", soundSize, DefaultSoundSize(systemConfig.model));
    char cmd[256];
    memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s %d", FileManagerGetAudioSettingScript(), systemConfig.soundSize);
    __builtin_memset(result, 0, sizeof(result));
    if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:1502", "set sound size fail !!\n");
    }
    LOAD_INT(user, "sound_sw", soundSw, DefaultSoundSw(systemConfig.model));
    LOAD_INT(user, "sounde_ffect", soundEffect, DefaultSoundEffect(systemConfig.model));
    LOAD_INT(user, "light_sw", lightSw, DefaultLightSw(systemConfig.model));
    LOAD_INT(user, "smart_light_sw", smartLightSw, DefaultSmartLightSw(systemConfig.model));
    LOAD_INT(user, "dark_upgrade_sw", darkUpgradeSw, DefaultDarkUpgradeSw(systemConfig.model));
    LOAD_INT(user, "hotbed_wait_sw", hotbedWaitSw, DefaultHotbedWaitSw(systemConfig.model));
    LOAD_INT(user, "light_value", lightValue, DefaultLightValue(systemConfig.model));
    LOAD_INT(user, "factory_test_type", factoryTestType, 0);
    LOAD_INT(user, "wifi_sw", wifiSw, DefaultWifiSw(systemConfig.model));
    LOAD_INT(user, "theme_mode", themeMode, DefaultThemeMode(systemConfig.model));
    value = json_object_object_get(user, "self_test_sw");
    if (value == NULL) {
        selfTestDefault = DefaultSelfTestSw(systemConfig.model);
        SaveFileLogJsonKeys("user_info", user);
        logcImpl(2, "Base/SaveFile/SaveFile.c:1556", "self_test_sw missing, use default=%d, model=%d, model_str=%s",
                 selfTestDefault, systemConfig.model, systemConfig.modelStr);
        systemConfig.selfTestSw = selfTestDefault;
    } else {
        if (!json_object_is_type(value, json_type_int)) {
            logcImpl(2, "Base/SaveFile/SaveFile.c:1560", "self_test_sw type invalid, type=%d",
                     json_object_get_type(value));
        }
        systemConfig.selfTestSw = json_object_get_int(value);
        logcImpl(1, "Base/SaveFile/SaveFile.c:1563", "self_test_sw from file = %d, model=%d, model_str=%s",
                 systemConfig.selfTestSw, systemConfig.model, systemConfig.modelStr);
    }
    if (systemConfig.selfTestSw != 0) {
        ShareStateForceDeviceStatus(2);
        DataTrackingSelfTestBootBegin();
    }
    LOAD_INT(user, "first_boot_tracked", firstBootTracked, 0);
    LOAD_INT(user, "screensaver", screensaver, DefaultScreensaver(systemConfig.model));
    LOAD_INT(user, "screen_value", screenValue, DefaultScreenValue(systemConfig.model));
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s %d", FileManagerGetBrightnessScript(), systemConfig.screenValue);
    __builtin_memset(result, 0, sizeof(result));
    if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:1592", "set screen value fail !!\n");
    }
    LOAD_INT(user, "full_screen", fullScreen, DefaultFullScreen(systemConfig.model));
    LOAD_INT(user, "auto_power_off", autoPowerOff, DefaultAutoPowerOff(systemConfig.model));
    value = json_object_object_get(user, "total_time");
    if (value != NULL) {
        systemConfig.totalTime = json_object_get_int(value);
    }
    value = json_object_object_get(user, "total_material");
    if (value != NULL) {
        systemConfig.totalMaterial = json_object_get_int(value);
    }
    LOAD_INT(user, "enableselftest", enableSelfTest, DefaultEnableSelfTest(systemConfig.model));
    __builtin_memset(result, 0, sizeof(result));
    if (SystemCmdGetOutput(FileManagerGetTimezoneScript(), result, sizeof(result))) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:1621", "get time zone str = %s", result);
        memcpy(systemConfig.timeZone, result, strlen(result));
    } else {
        logcImpl(3, "Base/SaveFile/SaveFile.c:1624", "get time zone fail !!\n");
    }
    LOAD_INT(user, "server_config", serverConfig, DefaultServerConfig(systemConfig.model));
    LOAD_INT(user, "upgrade_remind", upgradeRemind, DefaultUpgradeRemind(systemConfig.model));
    LOAD_INT(user, "server_local", serverLocal, DefaultServerLocal(systemConfig));
    LOAD_INT(user, "agree_privacy", agreePrivacy, DefaultAgreePrivacy(systemConfig.model));
    char hostName[64] = {0};
    FileManagerReadFile("/etc/hostname", hostName, sizeof(hostName));
    newline = strchr(hostName, '\n');
    if (newline != NULL) {
        *newline = '\0';
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:1655", "get host name str = %s", hostName);
    memcpy(systemConfig.hostName, hostName, strlen(hostName));
    LOAD_INT(user, "data_collect", dataCollect, DefaultDataCollect(systemConfig.model));
    value = json_object_object_get(user, "device_name");
    if (value == NULL) {
        strcat(systemConfig.deviceName, systemConfig.hostName);
    } else {
        memcpy(systemConfig.deviceName, json_object_get_string(value), json_object_get_string_len(value));
    }
    oldDeploy = systemConfig.deploySetting;
    GenerateDeploySetting(&systemConfig);
    deployChanged = oldDeploy != systemConfig.deploySetting;
    SystemConfig config = systemConfig;
    pthread_rwlock_unlock(&systemConfigLock);
    if (deployChanged) {
        RestartWebrtc(config);
    }
    SetReport(config);
    json_object_put(root);
    systemConfigLoaded = true;
    SaveFileSaveSystemConfig();
    DataTrackingActivationFirstStart();
    return 1;
}

#undef LOAD_INT

void SaveFileNotifySystemConfig(void)
{
    size_t size;
    MsgFrame frame;

    ShareStateShmWrite();
    memset(&frame, 0, sizeof(frame));
    frame.mtype = 1;
    frame.origin = MSG_ORIGIN_STATE;
    frame.cmd = 5001;
    frame.len = 0;
    size = offsetof(MsgFrame, data);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    MSG_SEND(MSG_ORIGIN_AUDIO, frame, size);
    MSG_SEND(MSG_ORIGIN_APP, frame, size);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
    MSG_SEND(MSG_ORIGIN_UPGRADE, frame, size);
}

SystemConfig SaveFileGetSystemConfig(void)
{
    SystemConfig config;

    pthread_rwlock_rdlock(&systemConfigLock);
    config = systemConfig;
    pthread_rwlock_unlock(&systemConfigLock);
    return config;
}

int SaveFileSetFirstBootTracked(void)
{
    pthread_rwlock_wrlock(&systemConfigLock);
    systemConfig.firstBootTracked = 1;
    pthread_rwlock_unlock(&systemConfigLock);
    return SaveFileSaveSystemConfig();
}

bool SaveFileIsValidHostName(const char *name)
{
    const char *pattern = "^(([a-zA-Z0-9]|[a-zA-Z0-9][a-zA-Z0-9\\-]*[a-zA-Z0-9])\\.)*"
                          "([A-Za-z0-9]|[A-Za-z0-9][A-Za-z0-9\\-]*[A-Za-z0-9])$";
    int matched;
    SystemCmdMatch matches[5] = {0};

    matched = SystemCmdRegexMatch(name, pattern, matches, 5);
    if (matched != 1) {
        return false;
    }
    return true;
}

int SaveFileUpdateSystemConfig(SystemConfigProto *config)
{
    int oldLanguage;
    bool selfTestZero;
    int newLanguage;
    bool languageChanged;
    bool privacyAgreed;
    bool privacyChanged;
    bool deployChanged;
    bool selfTestOn;
    bool selfTestOff;
    int oldSelfTest;
    int systemRes;
    int versionRes;
    int userRes;
    SystemConfig old = systemConfig;

    languageChanged = false;
    oldLanguage = 0;
    newLanguage = 0;
    privacyAgreed = false;
    privacyChanged = false;
    deployChanged = false;
    selfTestOn = false;
    selfTestOff = false;
    selfTestZero = false;
    pthread_rwlock_wrlock(&systemConfigLock);
    if (config->has_model_str) {
        __builtin_memset(systemConfig.modelStr, 0, sizeof(systemConfig.modelStr));
        memcpy(systemConfig.modelStr, config->model_str.data, config->model_str.len);
        logcImpl(1, "Base/SaveFile/SaveFile.c:1764", "updata device model = %s", systemConfig.modelStr);
        systemConfig.model = SaveFileGetDeviceModelId(systemConfig.modelStr);
    }
    if (config->has_bed_length) {
        systemConfig.bedLength = config->bed_length;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1771", "updata bed length = %d", systemConfig.bedLength);
    }
    if (config->has_bed_width) {
        systemConfig.bedWidth = config->bed_width;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1775", "updata bed width = %d", systemConfig.bedWidth);
    }
    if (config->has_bed_hight) {
        systemConfig.bedHeight = config->bed_hight;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1779", "updata bed hight = %d", systemConfig.bedHeight);
    }
    if (config->has_deploy_setting) {
        systemConfig.deploySetting = config->deploy_setting;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1784", "updata deploy setting = %d", systemConfig.deploySetting);
    }
    if (config->has_language) {
        oldLanguage = systemConfig.language;
        systemConfig.language = config->language;
        newLanguage = systemConfig.language;
        languageChanged = true;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1792", "display set language type = %d", systemConfig.language);
    }
    if (config->has_sound_size) {
        char result[32] = {0};
        char cmd[256] = {0};

        snprintf(cmd, sizeof(cmd), "%s %d", FileManagerGetAudioSettingScript(), config->sound_size);
        if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
            logcImpl(2, "Base/SaveFile/SaveFile.c:1802", "set sound size fail !!\n");
        }
        __builtin_memset(result, 0, sizeof(result));
        if (!SystemCmdGetOutput(FileManagerGetAudioSettingScript(), result, sizeof(result))) {
            logcImpl(2, "Base/SaveFile/SaveFile.c:1806", "get sound size fail !!\n");
        }
        logcImpl(1, "Base/SaveFile/SaveFile.c:1808", "get sound size = %s", result);
        systemConfig.soundSize = atoi(result);
        logcImpl(1, "Base/SaveFile/SaveFile.c:1813", "display set sound size = %d", systemConfig.soundSize);
    }
    if (config->has_sound_sw) {
        systemConfig.soundSw = config->sound_sw;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1818", "display set sound sw = %d", systemConfig.soundSw);
    }
    if (config->has_sounde_ffect) {
        systemConfig.soundEffect = config->sounde_ffect;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1823", "display set sounde ffect = %d", systemConfig.soundEffect);
    }
    if (config->has_light_sw) {
        systemConfig.lightSw = config->light_sw;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1828", "display set light sw = %d", systemConfig.lightSw);
        MutableTypeData data = MUTABLE_TYPE_DATA__INIT;
        data.has_int_v = 1;
        if (systemConfig.lightSw == 0) {
            data.int_v = 0;
        } else {
            data.int_v = systemConfig.lightValue;
        }
        unsigned char packed[MSG_FRAME_DATA] = {0};
        unsigned int len = mutable_type_data__pack(&data, packed);
        MsgFrame frame;
        memset(&frame, 0, sizeof(frame));
        frame.mtype = 1;
        frame.origin = MSG_ORIGIN_STATE;
        frame.cmd = 6022;
        frame.len = len;
        memcpy(frame.data, packed, len > MSG_FRAME_DATA - 1 ? MSG_FRAME_DATA : len);
        size_t size = len + 0x10;
        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    }
    if (config->has_smart_light_sw) {
        systemConfig.smartLightSw = config->smart_light_sw;
        SmartLedSwitch(systemConfig.smartLightSw != 0);
        logcImpl(1, "Base/SaveFile/SaveFile.c:1845", "display set smart light sw = %d", systemConfig.smartLightSw);
    }
    if (config->has_dark_upgrade_sw) {
        systemConfig.darkUpgradeSw = config->dark_upgrade_sw;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1850", "display set dark upgrade sw = %d", systemConfig.darkUpgradeSw);
    }
    if (config->has_hotbed_wait_sw) {
        systemConfig.hotbedWaitSw = config->hotbed_wait_sw;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1855", "display set hotbed wait sw = %d", systemConfig.hotbedWaitSw);
    }
    if (config->has_light_value) {
        systemConfig.lightValue = config->light_value;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1860", "display set light value = %d", systemConfig.lightValue);
        if (systemConfig.lightSw != 0) {
            MutableTypeData data = MUTABLE_TYPE_DATA__INIT;
            data.has_int_v = 1;
            data.int_v = systemConfig.lightValue;
            unsigned char packed[MSG_FRAME_DATA] = {0};
            unsigned int len = mutable_type_data__pack(&data, packed);
            MsgFrame frame;
            memset(&frame, 0, sizeof(frame));
            frame.mtype = 1;
            frame.origin = MSG_ORIGIN_STATE;
            frame.cmd = 6022;
            frame.len = len;
            memcpy(frame.data, packed, len > MSG_FRAME_DATA - 1 ? MSG_FRAME_DATA : len);
            size_t size = len + 0x10;
            MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
        }
    }
    if (config->has_theme_mode) {
        systemConfig.themeMode = config->theme_mode;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1877", "display set theme mode = %d", systemConfig.themeMode);
    }
    if (config->has_self_test_sw) {
        oldSelfTest = systemConfig.selfTestSw;
        systemConfig.selfTestSw = config->self_test_sw;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1883", "display set self test = %d", systemConfig.selfTestSw);
        if (oldSelfTest == 0 && systemConfig.selfTestSw != 0) {
            selfTestOn = true;
        } else if (oldSelfTest != 0 && systemConfig.selfTestSw == 0) {
            selfTestOff = true;
        }
        if (systemConfig.selfTestSw == 0) {
            selfTestZero = true;
        }
    }
    if (config->has_screensaver) {
        systemConfig.screensaver = config->screensaver;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1894", "display set screensaver = %d", systemConfig.screensaver);
    }
    if (config->has_screen_value) {
        char result[32] = {0};
        char cmd[256] = {0};

        snprintf(cmd, sizeof(cmd), "%s %d", FileManagerGetBrightnessScript(), config->screen_value);
        if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
            logcImpl(2, "Base/SaveFile/SaveFile.c:1904", "set screen value fail !!\n");
        }
        __builtin_memset(result, 0, sizeof(result));
        if (!SystemCmdGetOutput(FileManagerGetBrightnessScript(), result, sizeof(result))) {
            logcImpl(2, "Base/SaveFile/SaveFile.c:1908", "get screen value fail !!\n");
        }
        logcImpl(1, "Base/SaveFile/SaveFile.c:1910", "get screen value = %s", result);
        systemConfig.screenValue = atoi(result);
        logcImpl(1, "Base/SaveFile/SaveFile.c:1915", "display set screen value = %d", systemConfig.screenValue);
    }
    if (config->has_ui_direction) {
        MsgFrame frame;

        systemConfig.uiDirection = config->ui_direction;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1920", "display set ui direction = %d", systemConfig.uiDirection);
        memset(&frame, 0, sizeof(frame));
        frame.mtype = 1;
        frame.origin = MSG_ORIGIN_STATE;
        frame.cmd = 5003;
        frame.len = 0;
        size_t size = 0x10;
        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    }
    if (config->has_full_screen) {
        systemConfig.fullScreen = config->full_screen;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1928", "display set full screen = %d", systemConfig.fullScreen);
    }
    if (config->has_auto_power_off) {
        systemConfig.autoPowerOff = config->auto_power_off;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1933", "display set auto power off = %d", systemConfig.autoPowerOff);
    }
    if (config->has_total_time) {
        systemConfig.totalTime += config->total_time;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1938", "updata print total = %d", systemConfig.totalTime);
    }
    if (config->has_total_material) {
        systemConfig.totalMaterial += config->total_material;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1943", "updata total material = %d", systemConfig.totalMaterial);
    }
    if (config->has_enableselftest) {
        systemConfig.enableSelfTest = config->enableselftest;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1948", "set enableselftest = %d", systemConfig.enableSelfTest);
    }
    if (config->has_time_zone) {
        char zone[32] = {0};

        memcpy(zone, config->time_zone.data, config->time_zone.len);
        char result[32] = {0};
        char cmd[256] = {0};

        snprintf(cmd, sizeof(cmd), "%s %s", FileManagerGetTimezoneScript(), zone);
        if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
            logcImpl(2, "Base/SaveFile/SaveFile.c:1961", "set time zone fail !!\n");
        }
        __builtin_memset(result, 0, sizeof(result));
        if (!SystemCmdGetOutput(FileManagerGetTimezoneScript(), result, sizeof(result))) {
            logcImpl(2, "Base/SaveFile/SaveFile.c:1965", "get time zone fail !!\n");
        }
        logcImpl(1, "Base/SaveFile/SaveFile.c:1967", "get screen value = %s", result);
        __builtin_memset(systemConfig.timeZone, 0, sizeof(systemConfig.timeZone));
        strcat(systemConfig.timeZone, result);
        logcImpl(1, "Base/SaveFile/SaveFile.c:1974", "set time zone = %s", systemConfig.timeZone);
    }
    if (config->has_server_config) {
        systemConfig.serverConfig = config->server_config;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1979", "updata server config = %d\n", systemConfig.serverConfig);
    }
    if (config->has_upgrade_remind) {
        systemConfig.upgradeRemind = config->upgrade_remind;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1984", "set upgrade remind = %d", systemConfig.upgradeRemind);
    }
    if (config->has_server_local) {
        systemConfig.serverLocal = config->server_local;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1989", "set server local = %d", systemConfig.serverLocal);
    }
    if (config->has_server_opt) {
        systemConfig.serverOpt = config->server_opt;
    }
    if (config->has_factory_test_type) {
        systemConfig.factoryTestType = config->factory_test_type;
        logcImpl(1, "Base/SaveFile/SaveFile.c:1999", "set factory_test_type = %d", systemConfig.factoryTestType);
    }
    if (config->has_agree_privacy) {
        systemConfig.agreePrivacy = config->agree_privacy;
        logcImpl(1, "Base/SaveFile/SaveFile.c:2005", "set agree privacy = %d", systemConfig.agreePrivacy);
        if (systemConfig.agreePrivacy != 0) {
            privacyAgreed = true;
        }
    }
    if (config->has_creality_num) {
        systemConfig.crealityNum = config->creality_num;
    }
    if (config->has_host_name) {
        char hostName[64] = {0};

        memcpy(hostName, config->host_name.data, config->host_name.len > 62 ? 63 : config->host_name.len);
        logcImpl(1, "Base/SaveFile/SaveFile.c:2018", "set host name = %s", hostName);
        if (SaveFileIsValidHostName(hostName)) {
            strcat(hostName, "\n");
            FileManagerWriteFile("/etc/hostname", hostName, strlen(hostName));
            __builtin_memset(hostName, 0, sizeof(hostName));
            FileManagerReadFile("/etc/hostname", hostName, sizeof(hostName));
            char *newline = strchr(hostName, '\n');
            if (newline != NULL) {
                *newline = '\0';
            }
            system("/etc/init.d/hostname start");
            system("/etc/init.d/mdns restart");
            __builtin_memset(systemConfig.hostName, 0, sizeof(systemConfig.hostName));
            memcpy(systemConfig.hostName, hostName, strlen(hostName));
        } else {
            logcImpl(2, "Base/SaveFile/SaveFile.c:2037", "The hostname does not comply with the rules\n");
        }
    }
    if (config->has_data_collect) {
        systemConfig.dataCollect = config->data_collect;
        logcImpl(1, "Base/SaveFile/SaveFile.c:2042", "set data collect = %d", systemConfig.dataCollect);
    }
    if (config->has_device_name) {
        int pos = 0;

        __builtin_memset(systemConfig.deviceName, 0, sizeof(systemConfig.deviceName));
        int limit = 63;
        int charLen;
        if (config->device_name.len <= (size_t)limit) {
            memcpy(systemConfig.deviceName, config->device_name.data, config->device_name.len);
        } else {
            for (; pos < limit; pos += charLen) {
                charLen = Utf8CharLen(config->device_name.data + pos, config->device_name.len - pos);
                if (charLen == 0) {
                    logcImpl(1, "Base/SaveFile/SaveFile.c:2060", "invalid utf8 char:%s\n", config->device_name.data);
                    break;
                }
                if (limit < pos + charLen) {
                    break;
                }
                memcpy(systemConfig.deviceName + pos, config->device_name.data + pos, charLen);
            }
        }
        logcImpl(1, "Base/SaveFile/SaveFile.c:2072", "updata device len %d name = %s", pos, systemConfig.deviceName);
    }
    if (systemConfig.serverConfig != old.serverConfig || systemConfig.serverLocal != old.serverLocal) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:2079", "Modify the device deployment environment\n");
        GenerateDeploySetting(&systemConfig);
        deployChanged = true;
    } else if (systemConfig.agreePrivacy != old.agreePrivacy) {
        privacyChanged = true;
    }
    SystemConfig current = systemConfig;
    pthread_rwlock_unlock(&systemConfigLock);
    if (deployChanged) {
        RestartWebrtc(current);
        ActiveRestartAppServer();
        ShareStateSetMqttState(6);
    } else if (privacyChanged) {
        MsgFrame frame;

        SetReport(current);
        memset(&frame, 0, sizeof(frame));
        frame.mtype = 1;
        frame.origin = MSG_ORIGIN_STATE;
        frame.cmd = 8106;
        frame.len = 0;
        size_t size = 0x10;
        MSG_SEND(MSG_ORIGIN_WIFI, frame, size);
    }
    if (languageChanged) {
        DataTrackingActivationLanguage(newLanguage, oldLanguage);
    }
    if (privacyAgreed) {
        DataTrackingActivationPrivacyAgreed();
    }
    if (selfTestOn) {
        DataTrackingSelfTestBootBegin();
    }
    if (selfTestOff) {
        DataTrackingSelfTestBootEnd(0);
    }
    if (selfTestZero) {
        ShareStateForceDeviceStatus(0);
    }
    SaveFileNotifySystemConfig();
    systemRes = SaveFileSaveSystemConfig();
    versionRes = SaveFileSaveSystemVersion();
    userRes = SaveFileSaveUserData();
    logcImpl(1, "Base/SaveFile/SaveFile.c:2116",
             "-----update config result: systemconfig res(%d), systemVer res(%d), userdata res(%d)", systemRes,
             versionRes, userRes);
    if (systemRes != 0 && versionRes != 0 && userRes != 0) {
        return 1;
    }
    return 0;
}

static int SaveUserPrintRefer(void)
{
    struct json_object *material = json_object_object_get(preferJson, "material");
    if (material != NULL) {
        for (int i = 0; json_object_array_length(material) > (size_t)i; i++) {
            struct json_object *value;
            struct json_object *item = json_object_array_get_idx(material, i);
            json_object_object_get_ex(item, "id", &value);
            int id = json_object_get_int(value);
            json_object_object_get_ex(item, "name", &value);
            const char *name = json_object_get_string(value);
            json_object_object_get_ex(item, "hotend", &value);
            int hotend = json_object_get_int(value);
            json_object_object_get_ex(item, "bed", &value);
            int bed = json_object_get_int(value);
            logcImpl(1, "Base/SaveFile/SaveFile.c:2148", "Print Materials; id = %d, name = %s, hotend = %d, bed = %d",
                     id, name, hotend, bed);
        }
    }
    struct json_object *autoPid = json_object_object_get(preferJson, "auto_pid");
    if (autoPid != NULL) {
        for (int i = 0; json_object_array_length(autoPid) > (size_t)i; i++) {
            struct json_object *value;
            struct json_object *item = json_object_array_get_idx(autoPid, i);
            json_object_object_get_ex(item, "id", &value);
            int id = json_object_get_int(value);
            json_object_object_get_ex(item, "name", &value);
            const char *name = json_object_get_string(value);
            json_object_object_get_ex(item, "temp", &value);
            int temp = json_object_get_int(value);
            json_object_object_get_ex(item, "time", &value);
            int time = json_object_get_int(value);
            logcImpl(1, "Base/SaveFile/SaveFile.c:2167", "auto pid; id = %d, name = %s, temp = %d, time = %d", id, name,
                     temp, time);
        }
    }
    struct json_object *delayImage = json_object_object_get(preferJson, "delay_image");
    if (delayImage != NULL) {
        int sw = 0;
        int location = 0;
        int frame = 0;
        int interval = 0;
        int minTime = 0;
        struct json_object *swObj = json_object_object_get(delayImage, "switch");
        if (swObj != NULL && json_object_is_type(swObj, json_type_int)) {
            sw = json_object_get_int(swObj);
        }
        struct json_object *locationObj = json_object_object_get(delayImage, "location");
        if (locationObj != NULL && json_object_is_type(locationObj, json_type_int)) {
            location = json_object_get_int(locationObj);
        }
        struct json_object *frameObj = json_object_object_get(delayImage, "frame");
        if (frameObj != NULL && json_object_is_type(frameObj, json_type_int)) {
            frame = json_object_get_int(frameObj);
        }
        struct json_object *intervalObj = json_object_object_get(delayImage, "interval");
        if (intervalObj != NULL && json_object_is_type(intervalObj, json_type_int)) {
            interval = json_object_get_int(intervalObj);
        }
        struct json_object *minTimeObj = json_object_object_get(delayImage, "minTime");
        if (minTimeObj != NULL && json_object_is_type(minTimeObj, json_type_int)) {
            minTime = json_object_get_int(minTimeObj);
        }
        logcImpl(1, "Base/SaveFile/SaveFile.c:2196",
                 "delay image; sw = %d, location = %d, frame = %d, interval = %d, minTime = %d", sw, location, frame,
                 interval, minTime);
    }
    struct json_object *powerLoss = json_object_object_get(preferJson, "power_loss");
    if (powerLoss != NULL) {
        bool powerLossSwitch = 0;
        struct json_object *powerLossSwitchObj = json_object_object_get(powerLoss, "switch");
        if (powerLossSwitchObj != NULL && json_object_is_type(powerLossSwitchObj, json_type_boolean)) {
            powerLossSwitch = json_object_get_boolean(powerLossSwitchObj) != 0;
        }
        logcImpl(1, "Base/SaveFile/SaveFile.c:2207", "power loss; sw = %d", powerLossSwitch);
    }
    struct json_object *aiControl = json_object_object_get(preferJson, "ai_control");
    if (aiControl != NULL) {
        int aiSwitch = 0;
        int wasteSwitch = 0;
        int detection = 0;
        int pausePrint = 0;
        int firstFloor = 0;
        int pastaTime = 0;
        int dataCollect = 0;
        int flowDetect = 0;
        int flowDetectMode = 0;
        int flowEmDetect = 0;
        int optimalHeight = 0;
        int plateMissingOptimalHeight = 0;
        int aiMode = 0;
        double pastaTruth = 0.0;
        double sundriesTruth = 0.0;
        double plateMissingTruth = 0.0;
        double wasteTruth = 0.0;
        struct json_object *aiSwitchObj = json_object_object_get(aiControl, "switch");
        if (aiSwitchObj != NULL && json_object_is_type(aiSwitchObj, json_type_int)) {
            aiSwitch = json_object_get_int(aiSwitchObj);
        }
        struct json_object *wasteSwitchObj = json_object_object_get(aiControl, "wasteSwitch");
        if (wasteSwitchObj != NULL && json_object_is_type(wasteSwitchObj, json_type_int)) {
            wasteSwitch = json_object_get_int(wasteSwitchObj);
        }
        struct json_object *detectionObj = json_object_object_get(aiControl, "detection");
        if (detectionObj != NULL && json_object_is_type(detectionObj, json_type_int)) {
            detection = json_object_get_int(detectionObj);
        }
        struct json_object *pausePrintObj = json_object_object_get(aiControl, "pausePrint");
        if (pausePrintObj != NULL && json_object_is_type(pausePrintObj, json_type_int)) {
            pausePrint = json_object_get_int(pausePrintObj);
        }
        struct json_object *firstFloorObj = json_object_object_get(aiControl, "firstFloor");
        if (firstFloorObj != NULL && json_object_is_type(firstFloorObj, json_type_int)) {
            firstFloor = json_object_get_int(firstFloorObj);
        }
        struct json_object *pastaTimeObj = json_object_object_get(aiControl, "pastaTime");
        if (pastaTimeObj != NULL && json_object_is_type(pastaTimeObj, json_type_int)) {
            pastaTime = json_object_get_int(pastaTimeObj);
        }
        struct json_object *pastaTruthObj = json_object_object_get(aiControl, "pastaTruth");
        if (pastaTruthObj != NULL && json_object_is_type(pastaTruthObj, json_type_double)) {
            pastaTruth = json_object_get_double(pastaTruthObj);
        }
        struct json_object *wasteTruthObj = json_object_object_get(aiControl, "wasteTruth");
        if (wasteTruthObj != NULL && json_object_is_type(wasteTruthObj, json_type_double)) {
            wasteTruth = json_object_get_double(wasteTruthObj);
        }
        struct json_object *dataCollectObj = json_object_object_get(aiControl, "dataCollect");
        if (dataCollectObj != NULL && json_object_is_type(dataCollectObj, json_type_int)) {
            dataCollect = json_object_get_int(dataCollectObj);
        }
        struct json_object *sundriesTruthObj = json_object_object_get(aiControl, "sundriesTruth");
        if (sundriesTruthObj != NULL && json_object_is_type(sundriesTruthObj, json_type_double)) {
            sundriesTruth = json_object_get_double(sundriesTruthObj);
        }
        struct json_object *plateMissingTruthObj = json_object_object_get(aiControl, "plateMissingTruth");
        if (plateMissingTruthObj != NULL && json_object_is_type(plateMissingTruthObj, json_type_double)) {
            plateMissingTruth = json_object_get_double(plateMissingTruthObj);
        }
        struct json_object *flowDetectObj = json_object_object_get(aiControl, "flowDetect");
        if (flowDetectObj != NULL && json_object_is_type(flowDetectObj, json_type_int)) {
            flowDetect = json_object_get_int(flowDetectObj);
        }
        struct json_object *flowDetectModeObj = json_object_object_get(aiControl, "flowDetectMode");
        if (flowDetectModeObj != NULL && json_object_is_type(flowDetectModeObj, json_type_int)) {
            flowDetectMode = json_object_get_int(flowDetectModeObj);
        }
        struct json_object *flowEmDetectObj = json_object_object_get(aiControl, "flowEmDetect");
        if (flowEmDetectObj != NULL && json_object_is_type(flowEmDetectObj, json_type_int)) {
            flowEmDetect = json_object_get_int(flowEmDetectObj);
        }
        struct json_object *optimalHeightObj = json_object_object_get(aiControl, "optimalHeight");
        if (optimalHeightObj != NULL && json_object_is_type(optimalHeightObj, json_type_int)) {
            optimalHeight = json_object_get_int(optimalHeightObj);
        }
        struct json_object *plateMissingOptimalHeightObj = json_object_object_get(aiControl,
                                                                                  "plateMissingOptimalHeight");
        if (plateMissingOptimalHeightObj != NULL && json_object_is_type(plateMissingOptimalHeightObj, json_type_int)) {
            plateMissingOptimalHeight = json_object_get_int(plateMissingOptimalHeightObj);
        }
        struct json_object *aiModeObj = json_object_object_get(aiControl, "aiMode");
        if (aiModeObj != NULL && json_object_is_type(aiModeObj, json_type_int)) {
            aiMode = json_object_get_int(aiModeObj);
        }
        logcImpl(
            1, "Base/SaveFile/SaveFile.c:2285",
            "ai control; sw = %d, wasteSwitch = %d, detection = %d, pausePrint = %d, firstFloor = %d, pastaTime = %d, pastaTruth = %f, wasteTruth = %f, dataCollect = %d, sundriesTruth = %f, plateMissingTruth = %f, flowDetect = %d, flowDetectMode = %d, flowEmDetect = %d",
            aiSwitch, wasteSwitch, detection, pausePrint, firstFloor, pastaTime, pastaTruth, wasteTruth, dataCollect,
            sundriesTruth, plateMissingTruth, flowDetect, flowDetectMode, flowEmDetect);
        logcImpl(1, "Base/SaveFile/SaveFile.c:2287",
                 "ai control; optimalHeight = %d, plateMissingOptimalHeight = %d, aiMode = %d", optimalHeight,
                 plateMissingOptimalHeight, aiMode);
    }
    int ret = json_object_to_file_ext(FileManagerGetUserPrintReferPath(), preferJson, 2);
    return ret + 1;
}

static void AddCopiedKey(struct json_object *object, char *key, struct json_object *value)
{
    if (object == NULL || key == NULL || value == NULL) {
        return;
    }
    char *copy = strdup(key);
    if (copy == NULL) {
        return;
    }
    json_object_object_add(object, copy, value);
}

static void RemoveGarbledKeys(struct json_object *object)
{
    if (object == NULL || !json_object_is_type(object, json_type_object)) {
        return;
    }
    struct lh_table *table = json_object_get_object(object);
    struct lh_entry *entry = table->head;
    while (entry != NULL) {
        struct lh_entry *next = entry->next;
        const char *key = entry->k;
        int garbled = 0;
        for (const char *c = key; *c != 0; c++) {
            unsigned char letter = *c;
            if (letter <= 31 || letter > 126) {
                garbled = 1;
                break;
            }
        }
        if (garbled != 0) {
            json_object_object_del(object, key);
        }
        entry = next;
    }
}

int SaveFileReadUserPrintRefer(void)
{
    preferJson = json_object_from_file(FileManagerGetUserPrintReferPath());
    if (preferJson == NULL) {
        preferJson = json_object_new_object();
    } else {
        RemoveGarbledKeys(preferJson);
    }
    struct json_object *material = json_object_object_get(preferJson, "material");
    if (material == NULL) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:2357", "ReadPrintRrefer Material is NULL, creating default materials...");
        struct json_object *pla = json_object_new_object();
        AddCopiedKey(pla, "id", json_object_new_int(1));
        AddCopiedKey(pla, "name", json_object_new_string("PLA"));
        AddCopiedKey(pla, "hotend", json_object_new_int(200));
        AddCopiedKey(pla, "bed", json_object_new_int(60));
        struct json_object *abs = json_object_new_object();
        AddCopiedKey(abs, "id", json_object_new_int(2));
        AddCopiedKey(abs, "name", json_object_new_string("ABS"));
        AddCopiedKey(abs, "hotend", json_object_new_int(180));
        AddCopiedKey(abs, "bed", json_object_new_int(50));
        material = json_object_new_array();
        json_object_array_add(material, pla);
        json_object_array_add(material, abs);
        AddCopiedKey(preferJson, "material", material);
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:2375", "ReadPrintRrefer=>saveUserRrefer: %s\n",
             json_object_to_json_string_ext(preferJson, 0));
    struct json_object *autoPid = json_object_object_get(preferJson, "auto_pid");
    if (autoPid == NULL) {
        struct json_object *hotend = json_object_new_object();
        json_object_object_add(hotend, "id", json_object_new_int(1));
        json_object_object_add(hotend, "name", json_object_new_string("hotend"));
        json_object_object_add(hotend, "temp", json_object_new_int(200));
        json_object_object_add(hotend, "time", json_object_new_int(4));
        struct json_object *bed = json_object_new_object();
        json_object_object_add(bed, "id", json_object_new_int(2));
        json_object_object_add(bed, "name", json_object_new_string("bed"));
        json_object_object_add(bed, "temp", json_object_new_int(60));
        json_object_object_add(bed, "time", json_object_new_int(5));
        autoPid = json_object_new_array();
        json_object_array_add(autoPid, hotend);
        json_object_array_add(autoPid, bed);
        json_object_object_add(preferJson, "auto_pid", autoPid);
    }
    struct json_object *delayImage = json_object_object_get(preferJson, "delay_image");
    if (delayImage == NULL) {
        delayImage = json_object_new_object();
        json_object_object_add(preferJson, "delay_image", delayImage);
    }
    struct json_object *value = json_object_object_get(delayImage, "switch");
    if (value == NULL) {
        int sw = DefaultDelayImageSwitch(systemConfig.model);
        json_object_object_add(delayImage, "switch", json_object_new_int(sw));
    }
    value = json_object_object_get(delayImage, "location");
    if (value == NULL) {
        int location = DefaultDelayImageLocation(systemConfig.model);
        json_object_object_add(delayImage, "location", json_object_new_int(location));
    }
    value = json_object_object_get(delayImage, "frame");
    if (value == NULL) {
        int frame = DefaultDelayImageFrame(systemConfig.model);
        json_object_object_add(delayImage, "frame", json_object_new_int(frame));
    }
    value = json_object_object_get(delayImage, "interval");
    if (value == NULL) {
        int interval = DefaultDelayImageInterval(systemConfig.model);
        json_object_object_add(delayImage, "interval", json_object_new_int(interval));
    }
    value = json_object_object_get(delayImage, "minTime");
    if (value == NULL) {
        int minTime = DefaultDelayImageMinTime(systemConfig.model);
        json_object_object_add(delayImage, "minTime", json_object_new_int(minTime));
    }
    struct json_object *powerLoss = json_object_object_get(preferJson, "power_loss");
    if (powerLoss == NULL) {
        powerLoss = json_object_new_object();
        json_object_object_add(preferJson, "power_loss", powerLoss);
    }
    value = json_object_object_get(powerLoss, "switch");
    if (value == NULL) {
        char powerLossSwitch = DefaultPowerLossSwitch(systemConfig.model);
        json_object_object_add(powerLoss, "switch", json_object_new_boolean(powerLossSwitch));
    }
    struct json_object *aiControl = json_object_object_get(preferJson, "ai_control");
    if (aiControl == NULL) {
        aiControl = json_object_new_object();
        json_object_object_add(preferJson, "ai_control", aiControl);
    }
    int aiMode = 1;
    value = json_object_object_get(aiControl, "aiMode");
    if (value == NULL) {
        aiMode = DefaultAiMode(systemConfig.model);
        json_object_object_add(aiControl, "aiMode", json_object_new_int(aiMode));
    }
    value = json_object_object_get(aiControl, "switch");
    if (value == NULL) {
        int aiSwitch = DefaultAiSwitch(systemConfig.model);
        json_object_object_add(aiControl, "switch", json_object_new_int(aiSwitch));
    }
    value = json_object_object_get(aiControl, "wasteSwitch");
    if (value == NULL) {
        int wasteSwitch = DefaultAiWasteSwitch(systemConfig.model);
        json_object_object_add(aiControl, "wasteSwitch", json_object_new_int(wasteSwitch));
    }
    value = json_object_object_get(aiControl, "detection");
    if (value == NULL) {
        int detection = DefaultAiDetection(systemConfig.model);
        json_object_object_add(aiControl, "detection", json_object_new_int(detection));
    }
    value = json_object_object_get(aiControl, "pausePrint");
    if (value == NULL) {
        int pausePrint = DefaultAiPausePrint(systemConfig.model);
        json_object_object_add(aiControl, "pausePrint", json_object_new_int(pausePrint));
    }
    value = json_object_object_get(aiControl, "firstFloor");
    if (value == NULL) {
        int firstFloor = DefaultAiFirstFloor(systemConfig.model);
        json_object_object_add(aiControl, "firstFloor", json_object_new_int(firstFloor));
    }
    value = json_object_object_get(aiControl, "pastaTime");
    if (value == NULL) {
        int pastaTime = DefaultAiPastaTime(systemConfig.model, aiMode);
        json_object_object_add(aiControl, "pastaTime", json_object_new_int(pastaTime));
    }
    value = json_object_object_get(aiControl, "pastaTruth");
    if (value == NULL) {
        double pastaTruth = DefaultAiPastaTruth(systemConfig.model, aiMode);
        json_object_object_add(aiControl, "pastaTruth", json_object_new_double(pastaTruth));
    }
    value = json_object_object_get(aiControl, "wasteTruth");
    if (value == NULL) {
        double wasteTruth = DefaultAiWasteTruth(systemConfig.model, aiMode);
        json_object_object_add(aiControl, "wasteTruth", json_object_new_double(wasteTruth));
    }
    value = json_object_object_get(aiControl, "dataCollect");
    if (value == NULL) {
        int dataCollect = DefaultAiDataCollect(systemConfig.model);
        json_object_object_add(aiControl, "dataCollect", json_object_new_int(dataCollect));
    }
    value = json_object_object_get(aiControl, "sundriesTruth");
    if (value == NULL) {
        double sundriesTruth = DefaultAiSundriesTruth(systemConfig.model);
        json_object_object_add(aiControl, "sundriesTruth", json_object_new_double(sundriesTruth));
    }
    value = json_object_object_get(aiControl, "plateMissingTruth");
    if (value == NULL) {
        double plateMissingTruth = DefaultAiPlateMissingTruth(systemConfig.model);
        json_object_object_add(aiControl, "plateMissingTruth", json_object_new_double(plateMissingTruth));
    }
    value = json_object_object_get(aiControl, "flowDetect");
    if (value == NULL) {
        int flowDetect = DefaultAiFlowDetect(systemConfig.model);
        json_object_object_add(aiControl, "flowDetect", json_object_new_int(flowDetect));
    }
    value = json_object_object_get(aiControl, "flowDetectMode");
    if (value == NULL) {
        int flowDetectMode = DefaultAiFlowDetectMode(systemConfig.model);
        json_object_object_add(aiControl, "flowDetectMode", json_object_new_int(flowDetectMode));
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:2539", "---------aiRefer->has_flow_detect_mode=%d",
             json_object_get_int(value));
    value = json_object_object_get(aiControl, "flowEmDetect");
    if (value == NULL) {
        int flowEmDetect = DefaultAiFlowEmDetect(systemConfig.model);
        json_object_object_add(aiControl, "flowEmDetect", json_object_new_int(flowEmDetect));
    }
    value = json_object_object_get(aiControl, "optimalHeight");
    if (value == NULL) {
        int optimalHeight = DefaultAiOptimalHeight(systemConfig.model);
        json_object_object_add(aiControl, "optimalHeight", json_object_new_int(optimalHeight));
    }
    value = json_object_object_get(aiControl, "plateMissingOptimalHeight");
    if (value == NULL) {
        int plateMissingOptimalHeight = DefaultAiPlateMissingOptimalHeight(systemConfig.model);
        json_object_object_add(aiControl, "plateMissingOptimalHeight", json_object_new_int(plateMissingOptimalHeight));
    }
    SaveUserPrintRefer();
    NotifyAiControlPrefer();
    NotifyDelayImagePrefer();
    NotifyPowerLossPrefer();
    return 0;
}

int SaveFileReadServerConfigFromKeybox(int *serverOpt, int *deploySetting, int *serverLocal, int *serverConfig,
                                       unsigned int mask)
{
    int count = 0;
    unsigned int i;
    long value;
    char cmd[128];
    int found = 0;
    char res[32] = {0};
    KeyboxItem items[4] = {
        {"server_opt", serverOpt, mask & 1, &found},
        {"deploy_setting", deploySetting, mask & 2, &found},
        {"server_local", serverLocal, mask & 4, &found},
        {"server_config", serverConfig, mask & 8, &found},
    };
    char *end;

    for (i = 0; i < 4; i++) {
        if (items[i].value == NULL) {
            continue;
        }
        snprintf(cmd, sizeof(cmd), "%s %s  | awk -F '='  '{ print $2}' | tr -d ' '", "/usr/bin/keybox -r ",
                 items[i].key);
        memset(res, 0, sizeof(res));
        if (!SystemCmdGetOutput(cmd, res, sizeof(res))) {
            logcImpl(2, "Base/SaveFile/SaveFile.c:2597", "Keybox get Server Setting:%s  Faild!\n", items[i].key);
        } else {
            end = NULL;
            errno = 0;
            value = strtol(res, &end, 10);
            if (errno != 0 || end == res || *end != '\0') {
                logcImpl(2, "Base/SaveFile/SaveFile.c:2608", "Keybox parse Server Setting:%s Failed! resBuf=%s\n",
                         items[i].key, res);
            } else if (value < 0) {
                logcImpl(2, "Base/SaveFile/SaveFile.c:2614", "Keybox value out of range for %s: %ld\n", items[i].key,
                         value);
            } else {
                logcImpl(1, "Base/SaveFile/SaveFile.c:2618", "Keybox get Server Setting:%s = %ld\n", items[i].key,
                         value);
                if (items[i].masked != 0) {
                    if (*items[i].found == 1) {
                        *items[i].value = value;
                        count++;
                    }
                } else {
                    *items[i].value = value;
                    *items[i].found = 1;
                    count++;
                }
            }
        }
    }
    return count;
}

int SaveFileUpdateServerConfig(void)
{
    int unused __attribute__((unused)) = 0;
    int serverConfig = systemConfig.serverConfig;
    int serverLocal = systemConfig.serverLocal;
    int deploySetting = systemConfig.deploySetting;
    char changed = 0;
    logcImpl(1, "Base/SaveFile/SaveFile.c:2654", "ReadServerConfigFromKeybox ddd\n");
    pthread_rwlock_wrlock(&systemConfigLock);
    if (SaveFileReadServerConfigFromKeybox((int *)&systemConfig.serverOpt, &systemConfig.deploySetting,
                                           &systemConfig.serverLocal, &systemConfig.serverConfig, 14) > 0) {
        if (serverConfig != systemConfig.serverConfig || serverLocal != systemConfig.serverLocal ||
            deploySetting != systemConfig.deploySetting) {
            changed = 1;
        }
        logcImpl(1, "Base/SaveFile/SaveFile.c:2670",
                 "ReadServerConfigFromKeybox server opt:%d deploy_setting:%d server_local:%d server_config:%d\n",
                 systemConfig.serverOpt, systemConfig.deploySetting, systemConfig.serverLocal,
                 systemConfig.serverConfig);
    } else {
        logcImpl(1, "Base/SaveFile/SaveFile.c:2673", "ReadServerConfigFromKeybox no keybox items\n");
    }
    int oldDeploySetting = systemConfig.deploySetting;
    GenerateDeploySetting(&systemConfig);
    if (oldDeploySetting != systemConfig.deploySetting) {
        RestartWebrtc(systemConfig);
    }
    pthread_rwlock_unlock(&systemConfigLock);
    if (changed != 0) {
        SaveFileSaveSystemConfig();
    }
    return 0;
}

static int NotifyMaterialPrefer(void)
{
    MaterialPreferList materialPreferList = MATERIAL_PREFER_LIST__INIT;
    unsigned char packed[8192] = {0};
    size_t len = material_prefer_list__pack(&materialPreferList, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_STATE, 5017, packed, len);
    size_t size = len + 16;
    MSG_SEND(MSG_ORIGIN_APP, frame, size);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
    return 0;
}

int SaveFileSetMaterialPrefer(MaterialPrefer *prefer)
{
    bool found = false;
    struct json_object *material = json_object_object_get(preferJson, "material");
    if (material != NULL) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:2720", "set material prefer, material id = %d\n", prefer->id);
        for (int i = 0; json_object_array_length(material) > (size_t)i; i++) {
            struct json_object *value = NULL;
            struct json_object *item = json_object_array_get_idx(material, i);
            json_object_object_get_ex(item, "id", &value);
            if (json_object_get_int(value) == prefer->id) {
                if (prefer->has_hotendtemp) {
                    json_object_object_get_ex(item, "hotend", &value);
                    json_object_set_int(value, prefer->hotendtemp);
                }
                if (prefer->has_bedtemp) {
                    json_object_object_get_ex(item, "bed", &value);
                    json_object_set_int(value, prefer->bedtemp);
                }
                found = true;
                break;
            }
        }
        if (!found) {
            struct json_object *added = json_object_new_object();
            json_object_object_add(added, "id", json_object_new_int(prefer->id));
            json_object_object_add(added, "name", json_object_new_string_len("other", 5));
            if (prefer->has_hotendtemp) {
                json_object_object_add(added, "hotend", json_object_new_int(prefer->hotendtemp));
            } else {
                json_object_object_add(added, "hotend", json_object_new_int(0));
            }
            if (prefer->has_bedtemp) {
                json_object_object_add(added, "bed", json_object_new_int(prefer->bedtemp));
            } else {
                json_object_object_add(added, "bed", json_object_new_int(0));
            }
            json_object_array_add(material, added);
        }
        NotifyMaterialPrefer();
    }
    return SaveUserPrintRefer();
}

static int FillMaterialPrefer(struct json_object *object, MaterialPrefer *prefer)
{
    struct json_object *value = json_object_object_get(object, "id");
    prefer->id = json_object_get_int(value);
    value = json_object_object_get(object, "name");
    prefer->has_name = 1;
    prefer->name.data = (uint8_t *)json_object_get_string(value);
    prefer->name.len = json_object_get_string_len(value);
    value = json_object_object_get(object, "hotend");
    prefer->has_hotendtemp = 1;
    prefer->hotendtemp = json_object_get_int(value);
    value = json_object_object_get(object, "bed");
    prefer->has_bedtemp = 1;
    prefer->bedtemp = json_object_get_int(value);
    return 0;
}

int SaveFileGetMaterialPrefer(MaterialPreferList *request, MaterialPreferList *list)
{
    struct json_object *material = json_object_object_get(preferJson, "material");
    if (material != NULL) {
        int count = json_object_array_length(material);
        if (request->n_list == 0) {
            list->n_list = count;
            list->list = malloc(count * sizeof(void *));
            logcImpl(1, "Base/SaveFile/SaveFile.c:2807", "Material size = %d", count);
            for (int i = 0; i < count; i++) {
                list->list[i] = malloc(sizeof(MaterialPrefer));
                if (list->list[i] == NULL) {
                    logcImpl(3, "Base/SaveFile/SaveFile.c:2814", "no memory to allocate\n");
                    return -1;
                }
                material_prefer__init(list->list[i]);
                struct json_object *item = json_object_array_get_idx(material, i);
                FillMaterialPrefer(item, list->list[i]);
            }
        } else {
            logcImpl(1, "Base/SaveFile/SaveFile.c:2826", "get material size = %d", request->n_list);
            list->n_list = request->n_list;
            list->list = malloc(request->n_list * sizeof(void *));
            for (int i = 0; request->n_list > (size_t)i; i++) {
                logcImpl(1, "Base/SaveFile/SaveFile.c:2834", "get material prefer, material id = %d\n",
                         request->list[i]->id);
                for (int j = 0; j < count; j++) {
                    list->list[i] = malloc(sizeof(MaterialPrefer));
                    if (list->list[i] == NULL) {
                        logcImpl(3, "Base/SaveFile/SaveFile.c:2839", "no memory to allocate\n");
                        return -1;
                    }
                    material_prefer__init(list->list[i]);
                    struct json_object *item = json_object_array_get_idx(material, j);
                    struct json_object *id = json_object_object_get(item, "id");
                    if (json_object_get_int(id) == request->list[i]->id) {
                        FillMaterialPrefer(item, list->list[i]);
                        break;
                    }
                }
            }
        }
    }
    return 0;
}

int SaveFileFreeMaterialPrefer(MaterialPreferList *list)
{
    if (list->list != NULL) {
        for (int i = 0; list->n_list > (size_t)i; i++) {
            if (list->list[i] != NULL) {
                free(list->list[i]);
                list->list[i] = NULL;
            }
        }
        free(list->list);
        list->list = NULL;
    }
    return 0;
}

static int NotifyAutoPidPrefer(void)
{
    TempAutoPidPreferList tempAutoPidPreferList = TEMP_AUTO_PID_PREFER_LIST__INIT;
    unsigned char packed[8192] = {0};
    size_t len = temp_auto_pid_prefer_list__pack(&tempAutoPidPreferList, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_STATE, 5016, packed, len);
    size_t size = len + 16;
    MSG_SEND(MSG_ORIGIN_APP, frame, size);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
    return 0;
}

int SaveFileSetAutoPidPrefer(TempAutoPidPrefer *prefer)
{
    struct json_object *autoPid = json_object_object_get(preferJson, "auto_pid");
    if (autoPid != NULL) {
        for (int i = 0; json_object_array_length(autoPid) > (size_t)i; i++) {
            struct json_object *value = NULL;
            struct json_object *item = json_object_array_get_idx(autoPid, i);
            json_object_object_get_ex(item, "id", &value);
            if (json_object_get_int(value) == prefer->id) {
                if (prefer->has_temp) {
                    json_object_object_get_ex(item, "temp", &value);
                    json_object_set_int(value, prefer->temp);
                }
                if (!prefer->has_time) {
                    break;
                }
                json_object_object_get_ex(item, "time", &value);
                json_object_set_int(value, prefer->time);
                goto changed;
            }
        }
    changed:;
        NotifyAutoPidPrefer();
    }
    return SaveUserPrintRefer();
}

static int FillAutoPidPrefer(struct json_object *object, TempAutoPidPrefer *prefer)
{
    struct json_object *value = json_object_object_get(object, "id");
    prefer->id = json_object_get_int(value);
    value = json_object_object_get(object, "name");
    prefer->has_name = 1;
    prefer->name.data = (uint8_t *)json_object_get_string(value);
    prefer->name.len = json_object_get_string_len(value);
    value = json_object_object_get(object, "temp");
    prefer->has_temp = 1;
    prefer->temp = json_object_get_int(value);
    value = json_object_object_get(object, "time");
    prefer->has_time = 1;
    prefer->time = json_object_get_int(value);
    return 0;
}

int SaveFileGetAutoPidPrefer(TempAutoPidPreferList *request, TempAutoPidPreferList *list)
{
    struct json_object *autoPid = json_object_object_get(preferJson, "auto_pid");
    if (autoPid != NULL) {
        int count = json_object_array_length(autoPid);
        if (request->n_list == 0) {
            list->n_list = count;
            list->list = malloc(count * sizeof(void *));
            logcImpl(1, "Base/SaveFile/SaveFile.c:2979", "Auto Pid size = %d", count);
            for (int i = 0; i < count; i++) {
                list->list[i] = malloc(sizeof(TempAutoPidPrefer));
                if (list->list[i] == NULL) {
                    logcImpl(3, "Base/SaveFile/SaveFile.c:2986", "no memory to allocate\n");
                    return -1;
                }
                temp_auto_pid_prefer__init(list->list[i]);
                struct json_object *item = json_object_array_get_idx(autoPid, i);
                FillAutoPidPrefer(item, list->list[i]);
            }
        } else {
            logcImpl(1, "Base/SaveFile/SaveFile.c:2998", "get auto pid size = %d", request->n_list);
            list->n_list = request->n_list;
            list->list = malloc(request->n_list * sizeof(void *));
            for (int i = 0; request->n_list > (size_t)i; i++) {
                logcImpl(1, "Base/SaveFile/SaveFile.c:3006", "get auto pid prefer, pid id = %d\n",
                         request->list[i]->id);
                for (int j = 0; j < count; j++) {
                    list->list[i] = malloc(sizeof(TempAutoPidPrefer));
                    if (list->list[i] == NULL) {
                        logcImpl(3, "Base/SaveFile/SaveFile.c:3011", "no memory to allocate\n");
                        return -1;
                    }
                    temp_auto_pid_prefer__init(list->list[i]);
                    struct json_object *item = json_object_array_get_idx(autoPid, j);
                    struct json_object *id = json_object_object_get(item, "id");
                    if (json_object_get_int(id) == request->list[i]->id) {
                        FillAutoPidPrefer(item, list->list[i]);
                        break;
                    }
                }
            }
        }
    }
    return 1;
}

int SaveFileFreeAutoPidPrefer(TempAutoPidPreferList *list)
{
    if (list->list != NULL) {
        for (int i = 0; list->n_list > (size_t)i; i++) {
            if (list->list[i] != NULL) {
                free(list->list[i]);
                list->list[i] = NULL;
            }
        }
        free(list->list);
        list->list = NULL;
    }
    return 1;
}

static int NotifyDelayImagePrefer(void)
{
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_STATE, 5015);
    size_t size = 16;
    MSG_SEND(MSG_ORIGIN_APP, frame, size);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    return 0;
}

int SaveFileSetDelayImagePrefer(DelayImagePrefer *prefer)
{
    struct json_object *delayImage = json_object_object_get(preferJson, "delay_image");
    if (delayImage != NULL) {
        if (prefer->has_sw) {
            struct json_object *sw = json_object_object_get(delayImage, "switch");
            if (sw != NULL && json_object_is_type(sw, json_type_int)) {
                json_object_set_int(sw, prefer->sw);
            }
        }
        if (prefer->has_location) {
            struct json_object *location = json_object_object_get(delayImage, "location");
            if (location != NULL && json_object_is_type(location, json_type_int)) {
                json_object_set_int(location, prefer->location);
            }
        }
        if (prefer->has_frame) {
            struct json_object *frame = json_object_object_get(delayImage, "frame");
            if (frame != NULL && json_object_is_type(frame, json_type_int)) {
                json_object_set_int(frame, prefer->frame);
            }
        }
        if (prefer->has_interval) {
            struct json_object *interval = json_object_object_get(delayImage, "interval");
            if (interval != NULL && json_object_is_type(interval, json_type_int)) {
                json_object_set_int(interval, prefer->interval);
            }
        }
        if (prefer->has_mintime) {
            struct json_object *minTime = json_object_object_get(delayImage, "minTime");
            if (minTime != NULL && json_object_is_type(minTime, json_type_int)) {
                json_object_set_int(minTime, prefer->mintime);
            }
        }
        NotifyDelayImagePrefer();
    }
    return SaveUserPrintRefer();
}

int SaveFileGetDelayImagePrefer(DelayImagePrefer *prefer)
{
    struct json_object *delayImage = json_object_object_get(preferJson, "delay_image");
    if (delayImage != NULL) {
        struct json_object *sw = json_object_object_get(delayImage, "switch");
        if (sw != NULL && json_object_is_type(sw, json_type_int)) {
            prefer->has_sw = 1;
            prefer->sw = json_object_get_int(sw);
        }
        struct json_object *location = json_object_object_get(delayImage, "location");
        if (location != NULL && json_object_is_type(location, json_type_int)) {
            prefer->has_location = 1;
            prefer->location = json_object_get_int(location);
        }
        struct json_object *frame = json_object_object_get(delayImage, "frame");
        if (frame != NULL && json_object_is_type(frame, json_type_int)) {
            prefer->has_frame = 1;
            prefer->frame = json_object_get_int(frame);
        }
        struct json_object *interval = json_object_object_get(delayImage, "interval");
        if (interval != NULL && json_object_is_type(interval, json_type_int)) {
            prefer->has_interval = 1;
            prefer->interval = json_object_get_int(interval);
        }
        struct json_object *minTime = json_object_object_get(delayImage, "minTime");
        if (minTime != NULL && json_object_is_type(minTime, json_type_int)) {
            prefer->has_mintime = 1;
            prefer->mintime = json_object_get_int(minTime);
        }
    }
    return 1;
}

static int NotifyPowerLossPrefer(void)
{
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_STATE, 5018);
    size_t size = 16;
    MSG_SEND(MSG_ORIGIN_APP, frame, size);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
    return 0;
}

int SaveFileSetPowerLossPrefer(PowerLossPrefer *prefer)
{
    struct json_object *powerLoss = json_object_object_get(preferJson, "power_loss");
    if (powerLoss != NULL) {
        if (prefer->has_sw) {
            struct json_object *sw = json_object_object_get(powerLoss, "switch");
            if (sw != NULL && json_object_is_type(sw, json_type_boolean)) {
                json_object_set_boolean(sw, prefer->sw);
            }
        }
        NotifyPowerLossPrefer();
    }
    return SaveUserPrintRefer();
}

int SaveFileGetPowerLossPrefer(PowerLossPrefer *prefer)
{
    struct json_object *powerLoss = json_object_object_get(preferJson, "power_loss");
    if (powerLoss != NULL) {
        struct json_object *sw = json_object_object_get(powerLoss, "switch");
        if (sw != NULL && json_object_is_type(sw, json_type_boolean)) {
            prefer->has_sw = 1;
            prefer->sw = json_object_get_boolean(sw);
        }
    }
    return 1;
}

static int NotifyAiControlPrefer(void)
{
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_STATE, 5019);
    size_t size = 16;
    MSG_SEND(MSG_ORIGIN_APP, frame, size);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
    return 0;
}

int SaveFileSetAiControlPrefer(AiControlPrefer *ai)
{
    struct json_object *aiControl = json_object_object_get(preferJson, "ai_control");
    if (aiControl != NULL) {
        if (ai->has_sw) {
            unsigned char packed[8192] = {0};
            size_t len = ai_control_prefer__pack(ai, packed);
            MsgFrame frame;
            MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6132, packed, len);
            size_t size = len + 16;
            MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
            struct json_object *sw = json_object_object_get(aiControl, "switch");
            if (sw != NULL && json_object_is_type(sw, json_type_int)) {
                json_object_set_int(sw, ai->sw);
            }
        }
        if (ai->has_waste_switch) {
            unsigned char packed[8192] = {0};
            size_t len = ai_control_prefer__pack(ai, packed);
            MsgFrame frame;
            MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6132, packed, len);
            size_t size = len + 16;
            MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
            struct json_object *wasteSwitch = json_object_object_get(aiControl, "wasteSwitch");
            if (wasteSwitch != NULL && json_object_is_type(wasteSwitch, json_type_int)) {
                json_object_set_int(wasteSwitch, ai->waste_switch);
            }
        }
        if (ai->has_detection) {
            struct json_object *detection = json_object_object_get(aiControl, "detection");
            if (detection != NULL && json_object_is_type(detection, json_type_int)) {
                json_object_set_int(detection, ai->detection);
            }
        }
        if (ai->has_pauseprint) {
            struct json_object *pausePrint = json_object_object_get(aiControl, "pausePrint");
            if (pausePrint != NULL && json_object_is_type(pausePrint, json_type_int)) {
                json_object_set_int(pausePrint, ai->pauseprint);
            }
        }
        if (ai->has_firstfloor) {
            struct json_object *firstFloor = json_object_object_get(aiControl, "firstFloor");
            if (firstFloor != NULL && json_object_is_type(firstFloor, json_type_int)) {
                json_object_set_int(firstFloor, ai->firstfloor);
            }
        }
        if (ai->has_pastatime) {
            struct json_object *pastaTime = json_object_object_get(aiControl, "pastaTime");
            if (pastaTime != NULL && json_object_is_type(pastaTime, json_type_int)) {
                json_object_set_int(pastaTime, ai->pastatime);
            }
        }
        if (ai->has_pastatruth) {
            struct json_object *pastaTruth = json_object_object_get(aiControl, "pastaTruth");
            if (pastaTruth != NULL && json_object_is_type(pastaTruth, json_type_double)) {
                json_object_set_double(pastaTruth, ai->pastatruth);
            }
        }
        if (ai->has_wastetruth) {
            struct json_object *wasteTruth = json_object_object_get(aiControl, "wasteTruth");
            if (wasteTruth != NULL && json_object_is_type(wasteTruth, json_type_double)) {
                json_object_set_double(wasteTruth, ai->wastetruth);
            }
        }
        if (ai->has_datacollect) {
            struct json_object *dataCollect = json_object_object_get(aiControl, "dataCollect");
            if (dataCollect != NULL && json_object_is_type(dataCollect, json_type_int)) {
                json_object_set_int(dataCollect, ai->datacollect);
            }
        }
        if (ai->has_sundriestruth) {
            struct json_object *sundriesTruth = json_object_object_get(aiControl, "sundriesTruth");
            if (sundriesTruth != NULL && json_object_is_type(sundriesTruth, json_type_double)) {
                json_object_set_double(sundriesTruth, ai->sundriestruth);
            }
        }
        if (ai->has_platemissing_truth) {
            struct json_object *plateMissingTruth = json_object_object_get(aiControl, "plateMissingTruth");
            if (plateMissingTruth != NULL && json_object_is_type(plateMissingTruth, json_type_double)) {
                json_object_set_double(plateMissingTruth, ai->platemissing_truth);
            }
        }
        if (ai->has_flowdetect) {
            struct json_object *flowDetect = json_object_object_get(aiControl, "flowDetect");
            if (flowDetect != NULL && json_object_is_type(flowDetect, json_type_int)) {
                json_object_set_int(flowDetect, ai->flowdetect);
            }
        }
        if (ai->has_flow_detect_mode) {
            logcImpl(1, "Base/SaveFile/SaveFile.c:3328", "set---------aiRefer->has_flow_detect_mode=%d",
                     ai->has_flow_detect_mode);
            struct json_object *flowDetectMode = json_object_object_get(aiControl, "flowDetectMode");
            if (flowDetectMode != NULL && json_object_is_type(flowDetectMode, json_type_int)) {
                json_object_set_int(flowDetectMode, ai->flow_detect_mode);
            }
        }
        if (ai->has_flow_em_detect) {
            struct json_object *flowEmDetect = json_object_object_get(aiControl, "flowEmDetect");
            if (flowEmDetect != NULL && json_object_is_type(flowEmDetect, json_type_int)) {
                json_object_set_int(flowEmDetect, ai->flow_em_detect);
            }
        }
        if (ai->has_optimalheight) {
            struct json_object *optimalHeight = json_object_object_get(aiControl, "optimalHeight");
            if (optimalHeight != NULL && json_object_is_type(optimalHeight, json_type_int)) {
                json_object_set_int(optimalHeight, ai->optimalheight);
            }
        }
        if (ai->has_platemissing_optimal_height) {
            struct json_object *plateMissingOptimalHeight = json_object_object_get(aiControl,
                                                                                   "plateMissingOptimalHeight");
            if (plateMissingOptimalHeight != NULL && json_object_is_type(plateMissingOptimalHeight, json_type_int)) {
                json_object_set_int(plateMissingOptimalHeight, ai->platemissing_optimal_height);
            }
        }
        if (ai->has_aimode) {
            struct json_object *aiMode = json_object_object_get(aiControl, "aiMode");
            if (aiMode != NULL && json_object_is_type(aiMode, json_type_int)) {
                json_object_set_int(aiMode, ai->aimode);
                struct json_object *pastaTime = json_object_object_get(aiControl, "pastaTime");
                if (pastaTime != NULL && json_object_is_type(pastaTime, json_type_int)) {
                    json_object_set_int(pastaTime, DefaultAiPastaTime(systemConfig.model, ai->aimode));
                }
                struct json_object *pastaTruth = json_object_object_get(aiControl, "pastaTruth");
                if (pastaTruth != NULL && json_object_is_type(pastaTruth, json_type_double)) {
                    json_object_set_double(pastaTruth, DefaultAiPastaTruth(systemConfig.model, ai->aimode));
                }
                struct json_object *wasteTruth = json_object_object_get(aiControl, "wasteTruth");
                if (wasteTruth != NULL && json_object_is_type(wasteTruth, json_type_double)) {
                    json_object_set_double(wasteTruth, DefaultAiWasteTruth(systemConfig.model, ai->aimode));
                }
            }
        }
        NotifyAiControlPrefer();
    }
    return SaveUserPrintRefer();
}

int SaveFileGetAiControlPrefer(AiControlPrefer *ai)
{
    struct json_object *aiControl = json_object_object_get(preferJson, "ai_control");
    if (aiControl != NULL) {
        struct json_object *sw = json_object_object_get(aiControl, "switch");
        if (sw != NULL && json_object_is_type(sw, json_type_int)) {
            ai->has_sw = 1;
            ai->sw = json_object_get_int(sw);
        }
        struct json_object *wasteSwitch = json_object_object_get(aiControl, "wasteSwitch");
        if (wasteSwitch != NULL && json_object_is_type(wasteSwitch, json_type_int)) {
            ai->has_waste_switch = 1;
            ai->waste_switch = json_object_get_int(wasteSwitch);
        }
        struct json_object *detection = json_object_object_get(aiControl, "detection");
        if (detection != NULL && json_object_is_type(detection, json_type_int)) {
            ai->has_detection = 1;
            ai->detection = json_object_get_int(detection);
        }
        struct json_object *pausePrint = json_object_object_get(aiControl, "pausePrint");
        if (pausePrint != NULL && json_object_is_type(pausePrint, json_type_int)) {
            ai->has_pauseprint = 1;
            ai->pauseprint = json_object_get_int(pausePrint);
        }
        struct json_object *firstFloor = json_object_object_get(aiControl, "firstFloor");
        if (firstFloor != NULL && json_object_is_type(firstFloor, json_type_int)) {
            ai->has_firstfloor = 1;
            ai->firstfloor = json_object_get_int(firstFloor);
        }
        struct json_object *pastaTime = json_object_object_get(aiControl, "pastaTime");
        if (pastaTime != NULL && json_object_is_type(pastaTime, json_type_int)) {
            ai->has_pastatime = 1;
            ai->pastatime = json_object_get_int(pastaTime);
        }
        struct json_object *pastaTruth = json_object_object_get(aiControl, "pastaTruth");
        if (pastaTruth != NULL && json_object_is_type(pastaTruth, json_type_double)) {
            ai->has_pastatruth = 1;
            ai->pastatruth = (float)json_object_get_double(pastaTruth);
        }
        struct json_object *wasteTruth = json_object_object_get(aiControl, "wasteTruth");
        if (wasteTruth != NULL && json_object_is_type(wasteTruth, json_type_double)) {
            ai->has_wastetruth = 1;
            ai->wastetruth = (float)json_object_get_double(wasteTruth);
        }
        struct json_object *dataCollect = json_object_object_get(aiControl, "dataCollect");
        if (dataCollect != NULL && json_object_is_type(dataCollect, json_type_int)) {
            ai->has_datacollect = 1;
            ai->datacollect = json_object_get_int(dataCollect);
        }
        struct json_object *sundriesTruth = json_object_object_get(aiControl, "sundriesTruth");
        if (sundriesTruth != NULL && json_object_is_type(sundriesTruth, json_type_double)) {
            ai->has_sundriestruth = 1;
            ai->sundriestruth = (float)json_object_get_double(sundriesTruth);
        }
        struct json_object *plateMissingTruth = json_object_object_get(aiControl, "plateMissingTruth");
        if (plateMissingTruth != NULL && json_object_is_type(plateMissingTruth, json_type_double)) {
            ai->has_platemissing_truth = 1;
            ai->platemissing_truth = (float)json_object_get_double(plateMissingTruth);
        }
        struct json_object *flowDetect = json_object_object_get(aiControl, "flowDetect");
        if (flowDetect != NULL && json_object_is_type(flowDetect, json_type_int)) {
            ai->has_flowdetect = 1;
            ai->flowdetect = json_object_get_int(flowDetect);
        }
        struct json_object *flowDetectMode = json_object_object_get(aiControl, "flowDetectMode");
        if (flowDetectMode != NULL && json_object_is_type(flowDetectMode, json_type_int)) {
            ai->has_flow_detect_mode = 1;
            ai->flow_detect_mode = json_object_get_int(flowDetectMode);
        }
        struct json_object *flowEmDetect = json_object_object_get(aiControl, "flowEmDetect");
        if (flowEmDetect != NULL && json_object_is_type(flowEmDetect, json_type_int)) {
            ai->has_flow_em_detect = 1;
            ai->flow_em_detect = json_object_get_int(flowEmDetect);
        }
        struct json_object *optimalHeight = json_object_object_get(aiControl, "optimalHeight");
        if (optimalHeight != NULL && json_object_is_type(optimalHeight, json_type_int)) {
            ai->has_optimalheight = 1;
            ai->optimalheight = json_object_get_int(optimalHeight);
        }
        struct json_object *plateMissingOptimalHeight = json_object_object_get(aiControl, "plateMissingOptimalHeight");
        if (plateMissingOptimalHeight != NULL && json_object_is_type(plateMissingOptimalHeight, json_type_int)) {
            ai->has_platemissing_optimal_height = 1;
            ai->platemissing_optimal_height = json_object_get_int(plateMissingOptimalHeight);
        }
        struct json_object *aiMode = json_object_object_get(aiControl, "aiMode");
        if (aiMode != NULL && json_object_is_type(aiMode, json_type_int)) {
            ai->has_aimode = 1;
            ai->aimode = json_object_get_int(aiMode);
        }
    }
    return 1;
}

static int AddOldHistoryRecords(struct json_object *records)
{
    struct json_object *root = json_object_from_file(FileManagerGetPrintHistoryRecordPath());
    if (root != NULL) {
        struct json_object *list = json_object_object_get(root, "list");
        if (list != NULL) {
            size_t count = json_object_array_length(list);
            logcImpl(1, "Base/SaveFile/SaveFile.c:3532", "last history records number = %d\n", count);
            for (int i = 0; count > (size_t)i; i++) {
                struct json_object *item = json_object_array_get_idx(list, i);
                if (i <= 48) {
                    json_object_array_add(records, item);
                    json_object_get(item);
                } else {
                    logcImpl(1, "Base/SaveFile/SaveFile.c:3545", "History exceeded maximum");
                    struct json_object *thumbnail = json_object_object_get(item, "thumbnail");
                    if (thumbnail != NULL && json_object_is_type(thumbnail, json_type_string) &&
                        json_object_get_string_len(thumbnail) > 0 && remove(json_object_get_string(thumbnail)) != 0) {
                        logcImpl(2, "Base/SaveFile/SaveFile.c:3552", "remove thumbnail fail\n");
                    }
                }
            }
        } else {
            logcImpl(2, "Base/SaveFile/SaveFile.c:3558", "no find list obj\n");
        }
        json_object_put(root);
    } else {
        logcImpl(2, "Base/SaveFile/SaveFile.c:3561", "no get history record original data\n");
    }
    return 0;
}

static int UpdateHistoryRecord(HistoryRecord record)
{
    int ret = -1;
    logcImpl(1, "Base/SaveFile/SaveFile.c:3574", "updata history record :");
    struct json_object *root = json_object_from_file(FileManagerGetPrintHistoryRecordPath());
    if (root == NULL) {
        goto noFile;
    }
    struct json_object *list = SystemCmdJsonGet(root, "list", json_type_array);
    if (list == NULL) {
        goto save;
    }
    struct json_object *item = json_object_array_get_idx(list, 0);
    if (item == NULL) {
        goto save;
    }
    struct json_object *id = SystemCmdJsonGet(item, "id", json_type_int);
    if (id == NULL) {
        goto save;
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:3592", "id = %d, updata id = %d", record.id, json_object_get_int(id));
    if (record.id != json_object_get_int(id)) {
        goto save;
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:3596", "usagetime = %d", record.usagetime);
    struct json_object *usageTime = SystemCmdJsonGet(item, "usagetime", json_type_int);
    if (usageTime != NULL) {
        json_object_set_int(usageTime, record.usagetime);
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:3600", "usagematerial = %d", record.usagematerial);
    struct json_object *usageMaterial = SystemCmdJsonGet(item, "usagematerial", json_type_double);
    if (usageMaterial != NULL) {
        json_object_set_double(usageMaterial, record.usagematerial);
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:3604", "printfinish = %d", record.printfinish);
    struct json_object *printFinish = SystemCmdJsonGet(item, "printfinish", json_type_int);
    if (printFinish == NULL) {
        goto save;
    }
    json_object_set_int(printFinish, record.printfinish);
save:
    logcImpl(1, "Base/SaveFile/SaveFile.c:3610", "updata print history to file");
    ret = json_object_to_file_ext(FileManagerGetPrintHistoryRecordPath(), root, 18);
    json_object_put(root);
    return ret;
noFile:
    logcImpl(2, "Base/SaveFile/SaveFile.c:3616", "get json fail from file\n");
    return ret;
}

static char IsHistoryRecordSaved(int id)
{
    char ret = 0;
    struct json_object *root = json_object_from_file(FileManagerGetPrintHistoryRecordPath());
    if (root == NULL) {
        goto end;
    }
    struct json_object *list = SystemCmdJsonGet(root, "list", json_type_array);
    if (list == NULL) {
        goto end;
    }
    struct json_object *item = json_object_array_get_idx(list, 0);
    if (item == NULL) {
        goto end;
    }
    struct json_object *oldId = SystemCmdJsonGet(item, "id", json_type_int);
    if (oldId == NULL) {
        goto end;
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:3645", "old id = %d, new id = %d", json_object_get_int(oldId), id);
    if (id != json_object_get_int(oldId)) {
        goto end;
    }
    ret = 1;
end:
    if (root != NULL) {
        json_object_put(root);
    }
    return ret;
}

int SaveFileAddHistory(HistoryRecord record, char update)
{
    if (update != 0) {
        return UpdateHistoryRecord(record);
    }
    if (IsHistoryRecordSaved(record.id) != 0) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:3668", "history record exists\n");
        return 0;
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:3672", "save history record :");
    struct json_object *saved = json_object_new_object();
    char dateTime[32];
    SystemCmdFormatTime(record.starttime, dateTime, 30);
    json_object_object_add(saved, "dateTime", json_object_new_string(dateTime));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3681", "id = %d", record.id);
    json_object_object_add(saved, "id", json_object_new_int(record.id));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3684", "filename = %s", record.filename.data);
    json_object_object_add(saved, "filename",
                           json_object_new_string_len((char *)record.filename.data, record.filename.len));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3687", "size = %d", record.size);
    json_object_object_add(saved, "size", json_object_new_int(record.size));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3690", "ctime = %d", record.ctime);
    json_object_object_add(saved, "ctime", json_object_new_int(record.ctime));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3693", "starttime = %d", record.starttime);
    json_object_object_add(saved, "starttime", json_object_new_int(record.starttime));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3696", "startway = %d", record.startway);
    json_object_object_add(saved, "startway", json_object_new_int(record.startway));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3699", "usagetime = %d", record.usagetime);
    json_object_object_add(saved, "usagetime", json_object_new_int(record.usagetime));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3702", "usagematerial = %f", record.usagematerial);
    json_object_object_add(saved, "usagematerial", json_object_new_double(record.usagematerial));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3705", "printfinish = %d", record.printfinish);
    json_object_object_add(saved, "printfinish", json_object_new_int(record.printfinish));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3708", "thumbnail = %s", record.thumbnail.data);
    json_object_object_add(saved, "thumbnail",
                           json_object_new_string_len((char *)record.thumbnail.data, record.thumbnail.len));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3711", "filemd5 = %s", record.filemd5.data);
    json_object_object_add(saved, "filemd5",
                           json_object_new_string_len((char *)record.filemd5.data, record.filemd5.len));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3715", "ismulticolor = %d", record.ismulticolor);
    json_object_object_add(saved, "ismulticolor", json_object_new_boolean(record.ismulticolor));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3718", "iswaitbedsteady = %d", record.iswaitbedsteady);
    json_object_object_add(saved, "iswaitbedsteady", json_object_new_boolean(record.iswaitbedsteady));
    struct json_object *records = json_object_new_array();
    json_object_array_add(records, saved);
    AddOldHistoryRecords(records);
    logcImpl(1, "Base/SaveFile/SaveFile.c:3730", "history records number = %d\n", json_object_array_length(records));
    struct json_object *root = json_object_new_object();
    json_object_object_add(root, "list", records);
    logcImpl(1, "Base/SaveFile/SaveFile.c:3737", "save print history to file");
    int ret = json_object_to_file_ext(FileManagerGetPrintHistoryRecordPath(), root, 18);
    json_object_put(root);
    return ret;
}

int SaveFileGetHistoryRecords(HistoryRecordList *records)
{
    struct json_object *root = json_object_from_file(FileManagerGetPrintHistoryRecordPath());
    if (root == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:3753", "read json object fail, no history record\n");
        records->n_list = 0;
        return -1;
    }
    struct json_object *list = json_object_object_get(root, "list");
    int count = json_object_array_length(list);
    records->list = malloc(count * sizeof(void *));
    if (records->list == NULL) {
        logcImpl(3, "Base/SaveFile/SaveFile.c:3764", "no memory to allocate\n");
        records->n_list = 0;
        return -1;
    }
    int i = 0;
    for (i = 0; i < count; i++) {
        records->list[i] = malloc(sizeof(HistoryRecord));
        if (records->list[i] == NULL) {
            logcImpl(3, "Base/SaveFile/SaveFile.c:3775", "no memory to allocate\n");
            records->n_list = i;
            return -1;
        }
        history_record__init(records->list[i]);
        struct json_object *item = json_object_array_get_idx(list, i);
        records->list[i]->id = json_object_get_int(json_object_object_get(item, "id"));
        records->list[i]->filename.len = json_object_get_string_len(json_object_object_get(item, "filename"));
        records->list[i]->filename.data = malloc(records->list[i]->filename.len);
        memcpy(records->list[i]->filename.data, json_object_get_string(json_object_object_get(item, "filename")),
               records->list[i]->filename.len);
        records->list[i]->size = json_object_get_int(json_object_object_get(item, "size"));
        records->list[i]->ctime = json_object_get_int(json_object_object_get(item, "ctime"));
        records->list[i]->starttime = json_object_get_int(json_object_object_get(item, "starttime"));
        records->list[i]->startway = json_object_get_int(json_object_object_get(item, "startway"));
        records->list[i]->usagetime = json_object_get_int(json_object_object_get(item, "usagetime"));
        records->list[i]->usagematerial = json_object_get_double(json_object_object_get(item, "usagematerial"));
        records->list[i]->printfinish = json_object_get_int(json_object_object_get(item, "printfinish"));
        records->list[i]->thumbnail.len = json_object_get_string_len(json_object_object_get(item, "thumbnail"));
        records->list[i]->thumbnail.data = malloc(records->list[i]->thumbnail.len);
        memcpy(records->list[i]->thumbnail.data, json_object_get_string(json_object_object_get(item, "thumbnail")),
               records->list[i]->thumbnail.len);
        records->list[i]->filemd5.len = json_object_get_string_len(json_object_object_get(item, "filemd5"));
        records->list[i]->filemd5.data = malloc(records->list[i]->filemd5.len);
        memcpy(records->list[i]->filemd5.data, json_object_get_string(json_object_object_get(item, "filemd5")),
               records->list[i]->filemd5.len);
        struct json_object *iswaitbedsteady = json_object_object_get(item, "iswaitbedsteady");
        if (iswaitbedsteady != NULL) {
            records->list[i]->iswaitbedsteady = json_object_get_boolean(iswaitbedsteady);
        }
    }
    records->n_list = i;
    json_object_put(root);
    return 0;
}

int SaveFileFreeHistoryRecords(HistoryRecordList *records)
{
    if (records->list != NULL) {
        for (int i = 0; records->n_list > (size_t)i; i++) {
            if (records->list[i] != NULL) {
                if (records->list[i]->filename.data != NULL) {
                    free(records->list[i]->filename.data);
                    records->list[i]->filename.data = NULL;
                }
                if (records->list[i]->thumbnail.data != NULL) {
                    free(records->list[i]->thumbnail.data);
                    records->list[i]->thumbnail.data = NULL;
                }
                if (records->list[i]->filemd5.data != NULL) {
                    free(records->list[i]->filemd5.data);
                    records->list[i]->filemd5.data = NULL;
                }
                free(records->list[i]);
                records->list[i] = NULL;
            }
        }
        free(records->list);
        records->list = NULL;
    }
    return 0;
}

static int AddOldDelayImages(struct json_object *images)
{
    struct json_object *root = json_object_from_file(FileManagerGetDelayImageInfoPath());
    if (root != NULL) {
        struct json_object *list = json_object_object_get(root, "list");
        if (list != NULL) {
            size_t count = json_object_array_length(list);
            logcImpl(1, "Base/SaveFile/SaveFile.c:3867", "last delay image number = %d\n", count);
            for (int i = 0; count > (size_t)i; i++) {
                struct json_object *item = json_object_array_get_idx(list, i);
                if (i <= 48) {
                    json_object_array_add(images, item);
                    json_object_get(item);
                } else {
                    logcImpl(1, "Base/SaveFile/SaveFile.c:3880", "Image exceeded maximum");
                    struct json_object *video = json_object_object_get(item, "video");
                    if (video != NULL && json_object_is_type(video, json_type_string) &&
                        json_object_get_string_len(video) > 0 && remove(json_object_get_string(video)) != 0) {
                        logcImpl(2, "Base/SaveFile/SaveFile.c:3887", "remove delay image fail\n");
                    }
                    struct json_object *cover = json_object_object_get(item, "cover");
                    if (cover != NULL && json_object_is_type(cover, json_type_string) &&
                        json_object_get_string_len(cover) > 0 && remove(json_object_get_string(cover)) != 0) {
                        logcImpl(2, "Base/SaveFile/SaveFile.c:3896", "remove delay image cover fail\n");
                    }
                }
            }
        } else {
            logcImpl(2, "Base/SaveFile/SaveFile.c:3902", "no find list obj\n");
        }
        json_object_put(root);
    } else {
        logcImpl(2, "Base/SaveFile/SaveFile.c:3905", "no get delay image original data\n");
    }
    return 0;
}

static const char *GetFileName(const char *path)
{
    if (path != NULL) {
        char *slash = strrchr(path, '/');
        if (slash != NULL) {
            return slash + 1;
        }
    }
    return "";
}

int SaveFileAddDelayImage(DelayImageInfo info)
{
    logcImpl(1, "Base/SaveFile/SaveFile.c:3926", "save delay image info :");
    pthread_rwlock_wrlock(&delayImageLock);
    struct json_object *saved = json_object_new_object();
    char dateTime[32];
    SystemCmdFormatTime(info.starttime, dateTime, 30);
    json_object_object_add(saved, "dateTime", json_object_new_string(dateTime));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3936", "name = %s", info.name.data);
    json_object_object_add(saved, "name", json_object_new_string_len((char *)info.name.data, info.name.len));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3939", "id = %d", info.id);
    json_object_object_add(saved, "id", json_object_new_int(info.id));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3942", "video = %s", info.video.data);
    json_object_object_add(saved, "video", json_object_new_string_len((char *)info.video.data, info.video.len));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3945", "size = %d", info.size);
    json_object_object_add(saved, "size", json_object_new_int(info.size));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3948", "duration = %d", info.duration);
    json_object_object_add(saved, "duration", json_object_new_int(info.duration));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3951", "cover = %s", info.cover.data);
    json_object_object_add(saved, "cover", json_object_new_string_len((char *)info.cover.data, info.cover.len));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3954", "starttime = %d", info.starttime);
    json_object_object_add(saved, "starttime", json_object_new_int(info.starttime));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3957", "printtime = %d", info.printtime);
    json_object_object_add(saved, "printtime", json_object_new_int(info.printtime));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3960", "location = %d", info.location);
    json_object_object_add(saved, "location", json_object_new_int(info.location));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3963", "interval = %d", info.interval);
    json_object_object_add(saved, "interval", json_object_new_int(info.interval));
    logcImpl(1, "Base/SaveFile/SaveFile.c:3966", "render = %d", info.render);
    json_object_object_add(saved, "render", json_object_new_int(info.render));
    char printId[32] = {0};
    sprintf(printId, "%d", info.id);
    json_object_object_add(saved, "printId", json_object_new_string(printId));
    json_object_object_add(saved, "videoid", json_object_new_string(printId));
    json_object_object_add(saved, "upload", json_object_new_int(0));
    const char *gcodePath = json_object_get_string(json_object_object_get(saved, "name"));
    json_object_object_add(saved, "gcodename", json_object_new_string(GetFileName(gcodePath)));
    const char *videoPath = json_object_get_string(json_object_object_get(saved, "video"));
    json_object_object_add(saved, "videoname", json_object_new_string(GetFileName(videoPath)));
    struct json_object *images = json_object_new_array();
    json_object_array_add(images, saved);
    AddOldDelayImages(images);
    logcImpl(1, "Base/SaveFile/SaveFile.c:3987", "delay image number = %d\n", json_object_array_length(images));
    struct json_object *root = json_object_new_object();
    json_object_object_add(root, "list", images);
    int ret = json_object_to_file_ext(FileManagerGetDelayImageInfoPath(), root, 18);
    json_object_put(root);
    pthread_rwlock_unlock(&delayImageLock);
    return ret;
}

int SaveFileGetDelayImageInfo(DelayImageInfoList *images)
{
    struct json_object *root = json_object_from_file(FileManagerGetDelayImageInfoPath());
    if (root == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4010", "read json object fail, no delay image\n");
        images->n_list = 0;
        return -1;
    }
    struct json_object *list = json_object_object_get(root, "list");
    int count = json_object_array_length(list);
    images->list = malloc(count * sizeof(void *));
    if (images->list == NULL) {
        logcImpl(3, "Base/SaveFile/SaveFile.c:4021", "no memory to allocate\n");
        images->n_list = 0;
        return -1;
    }
    int i = 0;
    for (i = 0; i < count; i++) {
        images->list[i] = malloc(sizeof(DelayImageInfo));
        if (images->list[i] == NULL) {
            logcImpl(3, "Base/SaveFile/SaveFile.c:4032", "no memory to allocate\n");
            images->n_list = i;
            return -1;
        }
        delay_image_info__init(images->list[i]);
        struct json_object *item = json_object_array_get_idx(list, i);
        images->list[i]->name.len = json_object_get_string_len(json_object_object_get(item, "name"));
        images->list[i]->name.data = malloc(images->list[i]->name.len);
        memcpy(images->list[i]->name.data, json_object_get_string(json_object_object_get(item, "name")),
               images->list[i]->name.len);
        images->list[i]->id = json_object_get_int(json_object_object_get(item, "id"));
        images->list[i]->video.len = json_object_get_string_len(json_object_object_get(item, "video"));
        images->list[i]->video.data = malloc(images->list[i]->video.len);
        memcpy(images->list[i]->video.data, json_object_get_string(json_object_object_get(item, "video")),
               images->list[i]->video.len);
        images->list[i]->size = json_object_get_int(json_object_object_get(item, "size"));
        images->list[i]->duration = json_object_get_int(json_object_object_get(item, "duration"));
        images->list[i]->cover.len = json_object_get_string_len(json_object_object_get(item, "cover"));
        images->list[i]->cover.data = malloc(images->list[i]->cover.len);
        memcpy(images->list[i]->cover.data, json_object_get_string(json_object_object_get(item, "cover")),
               images->list[i]->cover.len);
        images->list[i]->starttime = json_object_get_int(json_object_object_get(item, "starttime"));
        images->list[i]->printtime = json_object_get_int(json_object_object_get(item, "printtime"));
        images->list[i]->location = json_object_get_int(json_object_object_get(item, "location"));
        images->list[i]->interval = json_object_get_int(json_object_object_get(item, "interval"));
        images->list[i]->render = json_object_get_int(json_object_object_get(item, "render"));
    }
    images->n_list = i;
    json_object_put(root);
    return 0;
}

static int SetDelayImagePrintId(struct json_object *image, const char *file, const char *printId)
{
    struct json_object *video = json_object_object_get(image, "video");
    if (video != NULL && json_object_is_type(video, json_type_string)) {
        const char *path = json_object_get_string(video);
        if (strcmp(file, path) == 0) {
            logcImpl(1, "Base/SaveFile/SaveFile.c:4072", "addprintid filename = %s", path);
            json_object_object_del(image, "printId");
            json_object_object_add(image, "printId", json_object_new_string(printId));
            return 0;
        }
    }
    return -1;
}

static int SetDelayImageName(struct json_object *image, const char *file, const char *printId, const char *name)
{
    (void)printId;
    struct json_object *videoname = json_object_object_get(image, "videoname");
    struct json_object *video = json_object_object_get(image, "video");
    if (videoname != NULL && json_object_is_type(videoname, json_type_string) && video != NULL &&
        json_object_is_type(video, json_type_string)) {
        const char *path = json_object_get_string(video);
        logcImpl(1, "Base/SaveFile/SaveFile.c:4093", "changename vp = %s", path);
        if (strcmp(file, path) == 0) {
            logcImpl(1, "Base/SaveFile/SaveFile.c:4096", "changename findfileinfo = %s", file);
            json_object_object_del(image, "videoname");
            json_object_object_add(image, "videoname", json_object_new_string(name));
            return 0;
        }
    }
    return -1;
}

static int SetDelayImageUpload(struct json_object *image, const char *file, const char *param)
{
    struct json_object *videoname = json_object_object_get(image, "videoname");
    struct json_object *video = json_object_object_get(image, "video");
    if (videoname != NULL && json_object_is_type(videoname, json_type_string) && video != NULL &&
        json_object_is_type(video, json_type_string)) {
        const char *path = json_object_get_string(video);
        if (strcmp(file, path) == 0) {
            int upload = 1;
            if (strlen(param) == 1) {
                upload = atoi(param);
            } else {
                if (json_object_object_get(image, "videoid") != NULL) {
                    json_object_object_del(image, "videoid");
                }
                json_object_object_add(image, "videoid", json_object_new_string(param));
            }
            json_object_object_del(image, "upload");
            json_object_object_add(image, "upload", json_object_new_int(upload));
            logcImpl(1, "Base/SaveFile/SaveFile.c:4127", "uploadstatus %d findfileinfo = %s", upload, file);
            return 0;
        }
    }
    return -1;
}

static int RemoveDelayImage(struct json_object *image, const char *file, const char *printId)
{
    (void)printId;
    struct json_object *videoname = json_object_object_get(image, "videoname");
    struct json_object *video = json_object_object_get(image, "video");
    if (videoname != NULL && json_object_is_type(videoname, json_type_string) && video != NULL &&
        json_object_is_type(video, json_type_string)) {
        const char *path = json_object_get_string(video);
        if (strcmp(file, path) == 0) {
            logcImpl(1, "Base/SaveFile/SaveFile.c:4144", "removefile findfileinfo = %s", file);
            remove(path);
            videoname = json_object_object_get(image, "cover");
            if (videoname != NULL && json_object_is_type(videoname, json_type_string)) {
                remove(json_object_get_string(videoname));
            }
            return 0;
        }
    }
    return -1;
}

int SaveFileModifyDelayImageInfo(int cmd, const char *file, const char *printId, const char *param)
{
    logcImpl(1, "Base/SaveFile/SaveFile.c:4157", "ModifyDelayImageInfo cmd = %d", cmd);
    if (access(FileManagerGetDelayImageInfoPath(), F_OK) != 0) {
        return -1;
    }
    pthread_rwlock_wrlock(&delayImageLock);
    struct json_object *root = json_object_from_file(FileManagerGetDelayImageInfoPath());
    if (root == NULL) {
        pthread_rwlock_unlock(&delayImageLock);
        return -2;
    }
    struct json_object *list = json_object_object_get(root, "list");
    if (list == NULL) {
        json_object_put(root);
        pthread_rwlock_unlock(&delayImageLock);
        return -3;
    }
    int count = json_object_array_length(list);
    logcImpl(1, "Base/SaveFile/SaveFile.c:4177", "imageSize = %d", count);
    logcImpl(1, "Base/SaveFile/SaveFile.c:4178", "file = %s", file);
    logcImpl(1, "Base/SaveFile/SaveFile.c:4179", "printid = %s", printId);
    logcImpl(1, "Base/SaveFile/SaveFile.c:4180", "param = %s", param);
    for (int i = 0; i < count; i++) {
        struct json_object *item = json_object_array_get_idx(list, i);
        int ret = -1;
        switch (cmd) {
        case 1:
            ret = SetDelayImagePrintId(item, file, printId);
            break;
        case 2:
            ret = SetDelayImageName(item, file, printId, param);
            break;
        case 3:
            ret = RemoveDelayImage(item, file, printId);
            if (ret == 0) {
                json_object_array_del_idx(list, i, 1);
            }
            break;
        case 4:
            ret = SetDelayImageUpload(item, file, param);
            break;
        default:
            break;
        }
        if (ret == 0) {
            json_object_to_file_ext(FileManagerGetDelayImageInfoPath(), root, 18);
            json_object_put(root);
            pthread_rwlock_unlock(&delayImageLock);
            return 0;
        }
    }
    json_object_put(root);
    pthread_rwlock_unlock(&delayImageLock);
    return -4;
}

/* Stock has it and calls it nowhere. */
int AddOldFaultCodes(struct json_object *faults)
{
    struct json_object *root = json_object_from_file(FileManagerGetFaultCodeInfoPath());
    if (root != NULL) {
        struct json_object *list = json_object_object_get(root, "list");
        if (list != NULL) {
            size_t count = json_object_array_length(list);
            logcImpl(1, "Base/SaveFile/SaveFile.c:4239", "last fault code number = %d\n", count);
            int kept = count >= 499 ? 499 : count;
            for (int i = 0; i < kept; i++) {
                struct json_object *item = json_object_array_get_idx(list, i);
                json_object_array_add(faults, item);
                json_object_get(item);
            }
        } else {
            logcImpl(2, "Base/SaveFile/SaveFile.c:4249", "no find list obj\n");
        }
        json_object_put(root);
    } else {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4252", "no get fault code original data\n");
    }
    return 0;
}

static struct json_object *FaultCodeToJson(DeviceStateFault fault, int time)
{
    struct json_object *ret = json_object_new_object();
    char dateTime[32];
    SystemCmdFormatTime(time, dateTime, 30);
    json_object_object_add(ret, "dateTime", json_object_new_string(dateTime));
    json_object_object_add(ret, "time", json_object_new_int(time));
    json_object_object_add(ret, "code", json_object_new_int(fault.code));
    json_object_object_add(ret, "error", json_object_new_int(fault.error));
    json_object_object_add(ret, "msg", json_object_new_string(fault.msg));
    json_object_object_add(ret, "value", json_object_new_string(fault.value));
    json_object_object_add(ret, "isProcessed", json_object_new_boolean(fault.isProcessed));
    return ret;
}

int SaveFileAddFault(DeviceStateFault fault)
{
    if (fault.code == 0 && !FaultCodeFilterManagerGetLastFault(&fault)) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4294", "no last non-zero fault code\n");
        return 0;
    }
    if (access(FileManagerGetFaultCodePath(), F_OK) != 0) {
        char cmd[300] = {0};
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", FileManagerGetFaultCodePath());
        char output[1024] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Base/SaveFile/SaveFile.c:4307", "system fail! res = %s\n", output);
        }
    }
    struct timeval now;
    gettimeofday(&now, NULL);
    logcImpl(1, "Base/SaveFile/SaveFile.c:4313", "save fault code record faultCode(code=%d, isProcessed=%d)",
             fault.code, fault.isProcessed);
    struct json_object *root = json_object_from_file(FileManagerGetFaultCodeInfoPath());
    struct json_object *faults = json_object_new_array();
    bool updated = false;
    if (root != NULL) {
        struct json_object *list = json_object_object_get(root, "list");
        if (list != NULL && json_object_array_length(list) != 0) {
            struct json_object *item = json_object_array_get_idx(list, 0);
            if (item != NULL) {
                struct json_object *code = NULL;
                if (json_object_object_get_ex(item, "code", &code) != 0) {
                    int lastCode = json_object_get_int(code);
                    if (lastCode == fault.code && fault.isProcessed != 0) {
                        logcImpl(1, "Base/SaveFile/SaveFile.c:4334",
                                 "Same fault code found with isProcessed=true, updating the latest entry");
                        updated = true;
                        struct json_object *isProcessed = NULL;
                        if (json_object_object_get_ex(item, "isProcessed", &isProcessed) != 0) {
                            json_object_set_boolean(isProcessed, fault.isProcessed);
                        }
                        json_object_put(faults);
                        faults = json_object_get(list);
                    }
                }
            }
        }
        if (!updated) {
            struct json_object *faultObj = FaultCodeToJson(fault, now.tv_sec);
            json_object_array_add(faults, faultObj);
            if (list != NULL) {
                int count = json_object_array_length(list);
                count = count >= 499 ? 499 : count;
                for (int i = 0; i < count; i++) {
                    struct json_object *item = json_object_array_get_idx(list, i);
                    json_object_array_add(faults, json_object_get(item));
                }
            }
        }
        json_object_put(root);
    } else {
        struct json_object *faultObj = FaultCodeToJson(fault, now.tv_sec);
        json_object_array_add(faults, faultObj);
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:4394", "fault code record = %d\n", json_object_array_length(faults));
    struct json_object *newRoot = json_object_new_object();
    json_object_object_add(newRoot, "list", faults);
    int ret = json_object_to_file_ext(FileManagerGetFaultCodeInfoPath(), newRoot, 18);
    json_object_put(newRoot);
    return ret;
}

int SaveFileMarkFaultsProcessed(void)
{
    struct json_object *root = json_object_from_file(FileManagerGetFaultCodeInfoPath());
    if (root == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4415", "no fault code file found");
        return -1;
    }
    struct json_object *list = NULL;
    if (json_object_object_get_ex(root, "list", &list) == 0 || !json_object_is_type(list, json_type_array)) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4423", "list array not found in fault code file");
        json_object_put(root);
        return -1;
    }
    size_t count = json_object_array_length(list);
    for (size_t i = 0; i < count; i++) {
        struct json_object *item = json_object_array_get_idx(list, i);
        if (item != NULL && json_object_is_type(item, json_type_object)) {
            struct json_object *isProcessed = NULL;
            if (json_object_object_get_ex(item, "isProcessed", &isProcessed) != 0) {
                json_object_set_boolean(isProcessed, 1);
            } else {
                json_object_object_add(item, "isProcessed", json_object_new_boolean(1));
            }
        }
    }
    int ret = json_object_to_file_ext(FileManagerGetFaultCodeInfoPath(), root, 18);
    json_object_put(root);
    logcImpl(1, "Base/SaveFile/SaveFile.c:4447", "all fault codes marked as processed, count=%zu, res=%d", count, ret);
    return ret;
}

static int CreateStructureConfigFile(void)
{
    struct json_object *root = json_object_from_file(FileManagerGetDeviceStructureConfigPath());
    if (root == NULL) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:4467", "Create Structure Config File");
        logcImpl(1, "Base/SaveFile/SaveFile.c:4468", "model = %d\n", systemConfig.model);
        root = json_object_new_object();
        struct json_object *offsetK1;
        struct json_object *offsetK2;
        struct json_object *offset;
        switch (systemConfig.model) {
        case 1004:
        case 1008:
        case 1009:
        case 1012:
            offsetK1 = json_object_new_object();
            json_object_object_add(offsetK1, "laser_x_offset", json_object_new_double(-36.0));
            json_object_object_add(offsetK1, "laser_y_offset", json_object_new_double(-23.2));
            json_object_object_add(offsetK1, "laser_z_offset", json_object_new_double(3.0));
            json_object_object_add(offsetK1, "cali_x_offset", json_object_new_double(7.0));
            json_object_object_add(offsetK1, "cali_y_offset", json_object_new_double(168.0));
            json_object_object_add(offsetK1, "cali_z_offset", json_object_new_double(1.0));
            json_object_object_add(root, "laser_offset", offsetK1);
            break;
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            offsetK2 = json_object_new_object();
            json_object_object_add(offsetK2, "laser_x_offset", json_object_new_double(0.0));
            json_object_object_add(offsetK2, "laser_y_offset", json_object_new_double(21.0));
            json_object_object_add(offsetK2, "laser_z_offset", json_object_new_double(11.0));
            json_object_object_add(offsetK2, "cali_x_offset", json_object_new_double(7.0));
            json_object_object_add(offsetK2, "cali_y_offset", json_object_new_double(168.0));
            json_object_object_add(offsetK2, "cali_z_offset", json_object_new_double(1.0));
            json_object_object_add(root, "laser_offset", offsetK2);
            break;
        default:
            offset = json_object_new_object();
            json_object_object_add(offset, "laser_x_offset", json_object_new_double(-36.0));
            json_object_object_add(offset, "laser_y_offset", json_object_new_double(-23.2));
            json_object_object_add(offset, "laser_z_offset", json_object_new_double(3.0));
            json_object_object_add(offset, "cali_x_offset", json_object_new_double(7.0));
            json_object_object_add(offset, "cali_y_offset", json_object_new_double(140.0));
            json_object_object_add(offset, "cali_z_offset", json_object_new_double(1.0));
            json_object_object_add(root, "laser_offset", offset);
            break;
        }
        json_object_to_file_ext(FileManagerGetDeviceStructureConfigPath(), root, 18);
    }
    json_object_put(root);
    return 0;
}

static int CreatePrintParaConfigFile(void)
{
    struct json_object *root = json_object_from_file(FileManagerGetPrintParaConfigPath());
    if (root == NULL) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:4539", "Create Print Para Config File");
        root = json_object_new_object();
        struct json_object *pla = json_object_new_object();
        json_object_object_add(pla, "min", json_object_new_double(0.036));
        json_object_object_add(pla, "max", json_object_new_double(0.05));
        json_object_object_add(pla, "optimal", json_object_new_double(0.044));
        struct json_object *abs = json_object_new_object();
        json_object_object_add(abs, "min", json_object_new_double(0.04));
        json_object_object_add(abs, "max", json_object_new_double(0.06));
        json_object_object_add(abs, "optimal", json_object_new_double(0.05));
        struct json_object *petg = json_object_new_object();
        json_object_object_add(petg, "min", json_object_new_double(0.066));
        json_object_object_add(petg, "max", json_object_new_double(0.076));
        json_object_object_add(petg, "optimal", json_object_new_double(0.07));
        struct json_object *tpu = json_object_new_object();
        json_object_object_add(tpu, "min", json_object_new_double(0.08));
        json_object_object_add(tpu, "max", json_object_new_double(0.1));
        json_object_object_add(tpu, "optimal", json_object_new_double(0.09));
        struct json_object *silkPla = json_object_new_object();
        json_object_object_add(silkPla, "min", json_object_new_double(0.05));
        json_object_object_add(silkPla, "max", json_object_new_double(0.06));
        json_object_object_add(silkPla, "optimal", json_object_new_double(0.054));
        struct json_object *other = json_object_new_object();
        json_object_object_add(other, "min", json_object_new_double(0.03));
        json_object_object_add(other, "max", json_object_new_double(0.06));
        json_object_object_add(other, "optimal", json_object_new_double(0.044));
        struct json_object *flowDetect = json_object_new_object();
        json_object_object_add(flowDetect, "PLA", pla);
        json_object_object_add(flowDetect, "ABS", abs);
        json_object_object_add(flowDetect, "PETG", petg);
        json_object_object_add(flowDetect, "TPU", tpu);
        json_object_object_add(flowDetect, "Silk-PLA", silkPla);
        json_object_object_add(flowDetect, "other", other);
        json_object_object_add(root, "flow_detect", flowDetect);
        json_object_to_file_ext(FileManagerGetPrintParaConfigPath(), root, 18);
    }
    json_object_put(root);
    return 0;
}

int SaveFileGetCameraModel(int camera, char *model, int size)
{
    int ret = -1;
    if (model == NULL || size <= 1) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4605", "camera model null");
        return ret;
    }
    struct json_object *root = json_object_from_file(FileManagerGetCamVersionPath());
    if (root != NULL) {
        char *key = "main_cam";
        switch (camera) {
        case 0:
            key = "main_cam";
            break;
        }
        struct json_object *cameraObj = SystemCmdJsonGet(root, key, json_type_object);
        if (cameraObj != NULL) {
            struct json_object *manufactory = SystemCmdJsonGet(cameraObj, "manufactory", json_type_string);
            if (manufactory != NULL) {
                int len = json_object_get_string_len(manufactory);
                memcpy(model, json_object_get_string(manufactory), len < size - 1 ? len : size - 1);
                ret = 0;
            }
        } else {
            logcImpl(2, "Base/SaveFile/SaveFile.c:4628", "main_camObj is NULL !!!\n");
        }
        json_object_put(root);
    } else {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4633", "cameraInfoObj is NULL !!!\n");
    }
    return ret;
}

int SaveFileUpdateCamDetectConfig(char *model)
{
    if (model == NULL || strlen(model) <= 1) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4646", "camera model null");
        return -1;
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:4649", "Updata Camera Detect Config");
    logcImpl(1, "Base/SaveFile/SaveFile.c:4650", "camera model = %s\n", model);
    struct json_object *root = json_object_from_file(FileManagerGetCamDetectConfigPath());
    if (root == NULL) {
        root = json_object_new_object();
    }
    struct json_object *modelObj = SystemCmdJsonGet(root, model, json_type_object);
    if (modelObj == NULL) {
        if (strcmp(model, "CCX2F3299") == 0) {
            modelObj = json_object_new_object();
            json_object_object_add(modelObj, "online_time", json_object_new_int(600));
            json_object_object_add(modelObj, "dropped_time", json_object_new_int(6));
            json_object_object_add(modelObj, "exception_count", json_object_new_int(5));
            json_object_object_add(root, model, modelObj);
        } else {
            logcImpl(2, "Base/SaveFile/SaveFile.c:4666", "No camera type matched\n");
        }
        json_object_to_file_ext(FileManagerGetCamDetectConfigPath(), root, 18);
    }
    json_object_put(root);
    return 0;
}

CamDetectConfig SaveFileGetCamDetectConfig(char *model)
{
    CamDetectConfig config = {0};
    if (model == NULL || strlen(model) <= 1) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4684", "camera model null");
        return config;
    }
    struct json_object *root = json_object_from_file(FileManagerGetCamDetectConfigPath());
    if (root != NULL) {
        struct json_object *modelObj = SystemCmdJsonGet(root, model, json_type_object);
        if (modelObj != NULL) {
            struct json_object *value = NULL;
            value = SystemCmdJsonGet(modelObj, "online_time", json_type_int);
            if (value != NULL) {
                config.onlineTime = json_object_get_int(value);
            }
            value = SystemCmdJsonGet(modelObj, "dropped_time", json_type_int);
            if (value != NULL) {
                config.droppedTime = json_object_get_int(value);
            }
            value = SystemCmdJsonGet(modelObj, "exception_count", json_type_int);
            if (value != NULL) {
                config.exceptionCount = json_object_get_int(value);
            }
        } else {
            logcImpl(2, "Base/SaveFile/SaveFile.c:4702", "get model object fail\n");
        }
        json_object_put(root);
    } else {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4707", "get config object fail\n");
    }
    return config;
}

static int SaveProductionSn(void)
{
    char output[64] = {0};
    if (!SystemCmdGetOutput(FileManagerGetGetMachineSnCmd(), output, sizeof(output))) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4721", "set screen value fail !!\n");
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:4722", "production sn = %s\n", output);
    if (strlen(output) > 5) {
        struct json_object *info = json_object_new_object();
        json_object_object_add(info, "productionSn", json_object_new_string(output));
        json_object_to_file_ext(FileManagerGetMachineProductionInfoPath(), info, 0);
        json_object_put(info);
    } else {
        struct json_object *root = json_object_from_file(FileManagerGetMachineProductionInfoPath());
        if (root != NULL) {
            struct json_object *productionSn = SystemCmdJsonGet(root, "productionSn", json_type_string);
            if (productionSn != NULL) {
                const char *text = json_object_get_string(productionSn);
                logcImpl(1, "Base/SaveFile/SaveFile.c:4738", "production sn = %s\n", text);
                char cmd[256] = {0};
                snprintf(cmd, sizeof(cmd), FileManagerGetClearMachineSnCmd(), text);
                bzero(output, sizeof(output));
                if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                    logcImpl(2, "Base/SaveFile/SaveFile.c:4746", "set screen value fail !!\n");
                }
            }
            json_object_put(root);
        }
    }
    return 0;
}

double SaveFileGetZPos(void)
{
    double ret = 0.0;
    struct json_object *root = json_object_from_file(FileManagerGetZPosPath());
    if (root != NULL) {
        struct json_object *zPos = json_object_object_get(root, "z_pos");
        if (zPos != NULL) {
            ret = json_object_get_double(zPos);
        }
        json_object_put(root);
    }
    return ret;
}

int SaveFileSetZPos(double height)
{
    struct json_object *root = json_object_from_file(FileManagerGetZPosPath());
    if (root != NULL) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:4782", "set z axes height to file, height = %f", height);
        struct json_object *zPos = json_object_object_get(root, "z_pos");
        if (zPos != NULL) {
            json_object_set_double(zPos, height);
        }
        json_object_to_file(FileManagerGetZPosPath(), root);
        json_object_put(root);
    }
    return 0;
}

void SaveFileParseBoxMaterial(BoxMaterial *material, struct json_object *obj)
{
    struct json_object *rfidObj;
    struct json_object *editStatusObj;
    struct json_object *filamentIdObj;
    struct json_object *colorObj;
    struct json_object *brandObj;
    struct json_object *nameObj;
    struct json_object *materialTypeObj;
    struct json_object *minTempObj;
    struct json_object *maxTempObj;
    struct json_object *pressureObj;
    struct json_object *maxVSpeedObj;

    rfidObj = SystemCmdJsonGet(obj, "rfid", json_type_int);
    if (rfidObj == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4801", "get material rfidFlag fail !!");
    } else {
        material->rfidFlag = json_object_get_int(rfidObj);
        logcImpl(1, "Base/SaveFile/SaveFile.c:4804", "get material rfidFlag: %d", material->rfidFlag);
    }
    editStatusObj = SystemCmdJsonGet(obj, "editStatus", json_type_int);
    if (editStatusObj == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4807", "get material editStatusObj fail !!");
    } else {
        material->editStatus = json_object_get_int(editStatusObj);
        logcImpl(1, "Base/SaveFile/SaveFile.c:4810", "get material editStatus: %d", material->editStatus);
    }
    filamentIdObj = SystemCmdJsonGet(obj, "filamentId", json_type_string);
    if (filamentIdObj == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4814", "get material filamentId fail !!");
    } else {
        memset(material->filamentId, 0, sizeof(material->filamentId));
        memcpy(material->filamentId, json_object_get_string(filamentIdObj), json_object_get_string_len(filamentIdObj));
    }
    colorObj = SystemCmdJsonGet(obj, "color", json_type_string);
    if (colorObj == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4821", "get material color fail !!");
    } else {
        memset(material->color, 0, sizeof(material->color));
        memcpy(material->color, json_object_get_string(colorObj), json_object_get_string_len(colorObj));
    }
    brandObj = SystemCmdJsonGet(obj, "brand", json_type_string);
    if (brandObj == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4828", "get material brand fail !!");
    } else {
        memset(material->brand, 0, sizeof(material->brand));
        memcpy(material->brand, json_object_get_string(brandObj), json_object_get_string_len(brandObj));
    }
    nameObj = SystemCmdJsonGet(obj, "name", json_type_string);
    if (nameObj == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4835", "get material name fail !!");
    } else {
        memset(material->name, 0, sizeof(material->name));
        memcpy(material->name, json_object_get_string(nameObj), json_object_get_string_len(nameObj));
    }
    materialTypeObj = SystemCmdJsonGet(obj, "materialType", json_type_string);
    if (materialTypeObj == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4842", "get material type fail !!");
    } else {
        memset(material->materialType, 0, sizeof(material->materialType));
        memcpy(material->materialType, json_object_get_string(materialTypeObj),
               json_object_get_string_len(materialTypeObj));
    }
    minTempObj = SystemCmdJsonGet(obj, "minTemp", json_type_int);
    if (minTempObj == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4849", "get material min temp fail !!");
    } else {
        material->minTemp = json_object_get_int(minTempObj);
    }
    maxTempObj = SystemCmdJsonGet(obj, "maxTemp", json_type_int);
    if (maxTempObj == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4853", "get material max temp fail !!");
    } else {
        material->maxTemp = json_object_get_int(maxTempObj);
    }
    pressureObj = SystemCmdJsonGet(obj, "pressure", json_type_string);
    if (pressureObj == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4857", "get material pressure fail !!");
    } else {
        memset(material->pressure, 0, sizeof(material->pressure));
        memcpy(material->pressure, json_object_get_string(pressureObj), json_object_get_string_len(pressureObj));
    }
    maxVSpeedObj = SystemCmdJsonGet(obj, "maxVSpeed", json_type_string);
    if (maxVSpeedObj == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:4864", "get material maxVSpeedObj fail !!");
    } else {
        memset(material->maxVSpeed, 0, sizeof(material->maxVSpeed));
        memcpy(material->maxVSpeed, json_object_get_string(maxVSpeedObj), json_object_get_string_len(maxVSpeedObj));
    }
}

static void AddBoxMaterialJson(struct json_object *obj, BoxMaterial *material)
{
    json_object_object_add(obj, "editStatus", json_object_new_int(material->editStatus));
    json_object_object_add(obj, "filamentId", json_object_new_string(material->filamentId));
    json_object_object_add(obj, "color", json_object_new_string(material->color));
    json_object_object_add(obj, "brand", json_object_new_string(material->brand));
    json_object_object_add(obj, "name", json_object_new_string(material->name));
    json_object_object_add(obj, "materialType", json_object_new_string(material->materialType));
    json_object_object_add(obj, "minTemp", json_object_new_int(material->minTemp));
    json_object_object_add(obj, "maxTemp", json_object_new_int(material->maxTemp));
    json_object_object_add(obj, "pressure", json_object_new_string(material->pressure));
    json_object_object_add(obj, "maxVSpeed", json_object_new_string(material->maxVSpeed));
}

void SaveFileRackMaterialToJson(struct json_object *obj)
{
    MaterialRack rack = ShareStateGetUpdataPara().rackMaterial;

    json_object_object_add(obj, "attach", json_object_new_boolean(rack.attach));
    json_object_object_add(obj, "selected", json_object_new_boolean(rack.selected));
    json_object_object_add(obj, "rfid", json_object_new_int(rack.info.rfidFlag));
    AddBoxMaterialJson(obj, &rack.info);
}

void SaveFileBoxMaterialToJson(struct json_object *obj, BoxMaterial *material)
{
    if (material == NULL) {
        logcImpl(3, "Base/SaveFile/SaveFile.c:4909", "mInfo= %p", material);
        return;
    } else {
        json_object_object_add(obj, "rfid", json_object_new_int(material->rfidFlag));
        json_object_object_add(obj, "remainLen", json_object_new_string(material->remainLen));
        AddBoxMaterialJson(obj, material);
        /* Stock's shape: this return leaves the nop before the epilogue that stock has. */
        return;
    }
}

int SaveFileSaveMaterialModifyInfo(void)
{
    int i = 0;
    int j = 0;
    struct json_object *material = NULL;
    struct json_object *boxes;
    struct json_object *box;
    struct json_object *list;
    struct json_object *rack;
    struct json_object *root;
    const char *text;

    pthread_rwlock_wrlock(&materialBoxInfoLock);
    boxes = json_object_new_array();
    logcImpl(1, "Base/SaveFile/SaveFile.c:4926", "start save material");
    for (i = 0; i < 4; i++) {
        box = json_object_new_object();
        ShareMaterialBox boxInfo = ShareStateGetUpdataPara().materialBox[i];
        char boxId[6] = {0};

        snprintf(boxId, 5, "T%d", i + 1);
        json_object_object_add(box, "boxID", json_object_new_string(boxId));
        if (strcmp(boxInfo.state, "connect") == 0 || strcmp(boxInfo.state, "disconnect") == 0) {
            json_object_object_add(box, "state", json_object_new_string(boxInfo.state));
        } else {
            json_object_object_add(box, "state", json_object_new_string("None"));
        }
        list = json_object_new_array();
        for (j = 0; j < 4; j++) {
            material = json_object_new_object();
            if (material == NULL) {
                break;
            }
            SaveFileBoxMaterialToJson(material, &boxInfo.material[j]);
            json_object_array_add(list, material);
        }
        json_object_object_add(box, "list", list);
        json_object_array_add(boxes, box);
    }
    rack = json_object_new_object();
    SaveFileRackMaterialToJson(rack);
    root = json_object_new_object();
    json_object_object_add(root, "rackMaterial", rack);
    json_object_object_add(root, "Material", boxes);
    json_object_to_file_ext(FileManagerGetMaterialModifyInfoPath(), root, JSON_C_TO_STRING_PRETTY);
    text = json_object_to_json_string(root);
    (void)text;
    json_object_put(root);
    pthread_rwlock_unlock(&materialBoxInfoLock);
    char cmd[256] = {0};

    snprintf(cmd, sizeof(cmd), "sync");
    system(cmd);
    logcImpl(1, "Base/SaveFile/SaveFile.c:4973", "save material modify info successed");
    return 0;
}

int SaveFileCheckMaterialDatabase(void)
{
    const char *defaultPath;
    const char *path;
    struct json_object *root;
    struct json_object *result;
    struct json_object *count;
    struct json_object *list;
    char cmd[256];

    logcImpl(1, "Base/SaveFile/SaveFile.c:4984", "system config material database");
    defaultPath = FileManagerGetDefaultDefDataMaterialPath();
    path = FileManagerGetMaterialDatabasePath();
    if (access(path, F_OK) == 0) {
        root = json_object_from_file(path);
        if (root == NULL) {
            logcImpl(2, "Base/SaveFile/SaveFile.c:4992", "read json object fail, no info database");
        } else {
            /* Stock's shape: the tests as breaks of a do-while give its nop per test. */
            do {
                result = json_object_object_get(root, "result");
                if (result == NULL)
                    break;
                count = json_object_object_get(result, "count");
                if (count == NULL)
                    break;
                list = json_object_object_get(result, "list");
                if (list == NULL)
                    break;
                if (json_object_array_length(list) != (size_t)json_object_get_int(count))
                    break;
                json_object_put(root);
                return 1;
            } while (0);
        }
        json_object_put(root);
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:5020", "defaultSource : %s", defaultPath);
    if (access(defaultPath, F_OK) != 0) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:5023", "material database not exist");
        return -1;
    }
    logcImpl(1, "Base/SaveFile/SaveFile.c:5027", "source : %s", path);
    if (CopyFileWithProgress(defaultPath, path, NULL, 0) == 0) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:5029", "material database copy file success!\n");
    } else {
        logcImpl(2, "Base/SaveFile/SaveFile.c:5032", "material database copy file fail!\n");
    }
    remove(FileManagerGetBoxUsrMaterialPath());
    memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "rm -rf '%s' && sync", FileManagerGetMaterialOptionPath());
    system(cmd);
    snprintf(cmd, sizeof(cmd), "rm -rf '%s' && sync", FileManagerGetMaterialDryInfoPath());
    system(cmd);
    return 0;
}

void SaveFileLoadMaterialModifyInfo(void)
{
    int i;
    int j;
    struct json_object *root;
    const char *text;
    struct json_object *rack;
    struct json_object *boxes;
    struct json_object *box;
    struct json_object *boxId;
    struct json_object *list;
    struct json_object *item;
    struct json_object *remain;
    BoxMaterial material;

    if (access(FileManagerGetMaterialModifyInfoPath(), F_OK) != 0) {
        BoxMaterial info = {0};

        info.rfidFlag = 1;
        info.editStatus = 2;
        UpdataPara para = ShareStateGetUpdataPara();
        para.rackMaterial.info = info;
        ShareStateSetUpdataPara(para);
        SaveFileSaveMaterialModifyInfo();
    }
    root = json_object_from_file(FileManagerGetMaterialModifyInfoPath());
    if (root == NULL) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:5066", "read material data get fail.");
    } else {
        text = json_object_to_json_string(root);
        logcImpl(1, "Base/SaveFile/SaveFile.c:5070", "read boxinfo configStr : %s", text);
        pthread_rwlock_wrlock(&materialBoxInfoLock);
        rack = SystemCmdJsonGet(root, "rackMaterial", json_type_object);
        if (rack != NULL) {
            BoxMaterial info = {0};

            logcImpl(1, "Base/SaveFile/SaveFile.c:5079", "--------start rack material: ");
            SaveFileParseBoxMaterial(&info, rack);
            UpdataPara para = ShareStateGetUpdataPara();
            para.rackMaterial.info = info;
            ShareStateSetUpdataPara(para);
        }
        boxes = SystemCmdJsonGet(root, "Material", json_type_array);
        if (boxes == NULL) {
            pthread_rwlock_unlock(&materialBoxInfoLock);
            json_object_put(root);
            return;
        }
        memset(&material, 0, sizeof(material));
        for (i = 0; (size_t)i <= json_object_array_length(boxes); i++) {
            char boxName[6] = {0};

            box = json_object_array_get_idx(boxes, i);
            boxId = json_object_object_get(box, "boxID");
            memcpy(boxName, json_object_get_string(boxId), json_object_get_string_len(boxId));
            if (atoi(boxName + 1) != i + 1)
                continue;
            logcImpl(1, "Base/SaveFile/SaveFile.c:5107", "--------start read box [%s] material: ", boxName);
            list = SystemCmdJsonGet(box, "list", json_type_array);
            if (list == NULL)
                continue;
            for (j = 0; (size_t)j < json_object_array_length(list); j++) {
                item = json_object_array_get_idx(list, j);
                remain = SystemCmdJsonGet(item, "remainLen", json_type_string);
                if (remain != NULL) {
                    memset(material.remainLen, 0, sizeof(material.remainLen));
                    memcpy(material.remainLen, json_object_get_string(remain), json_object_get_string_len(remain));
                }
                SaveFileParseBoxMaterial(&material, item);
                UpdataPara para = ShareStateGetUpdataPara();
                para.materialBox[i].material[j] = material;
                ShareStateSetUpdataPara(para);
            }
        }
        pthread_rwlock_unlock(&materialBoxInfoLock);
        json_object_put(root);
    }
}

static void MasterSyncMaterialBoxConfig(void)
{
    MsgFrame frame;
    size_t size;

    logcImpl(1, "Base/SaveFile/SaveFile.c:5136", "%s", __func__);
    memset(&frame, 0, sizeof(frame));
    frame.mtype = 1;
    frame.origin = MSG_ORIGIN_STATE;
    frame.cmd = 8513;
    frame.len = 0;
    size = 0x10;
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    MSG_SEND(MSG_ORIGIN_APP, frame, size);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
}

int SaveFileInit(void)
{
    char result[1024];
    char cmd[300];

    logcImpl(1, "Base/SaveFile/SaveFile.c:5157", "Control Config File Init");
    pthread_rwlock_init(&systemConfigLock, NULL);
    pthread_rwlock_init(&delayImageLock, NULL);
    pthread_rwlock_init(&materialBoxConfigLock, NULL);
    pthread_rwlock_init(&materialBoxInfoLock, NULL);
    if (access(FileManagerGetConfigPath(), F_OK) != 0) {
        memset(cmd, 0, sizeof(cmd));
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", FileManagerGetConfigPath());
        memset(result, 0, sizeof(result));
        if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
            logcImpl(2, "Base/SaveFile/SaveFile.c:5171", "system fail! res = %s\n", result);
        }
    }
    if (access(FileManagerGetBoxConfigPath(), F_OK) != 0) {
        memset(cmd, 0, sizeof(cmd));
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", FileManagerGetBoxConfigPath());
        memset(result, 0, sizeof(result));
        if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
            logcImpl(2, "Base/SaveFile/SaveFile.c:5180", "system fail! res = %s\n", result);
        }
    }
    memset(&systemConfig, 0, sizeof(systemConfig));
    SaveFileLoadUserData();
    SaveFileLoadSystemVersion();
    SaveFileLoadSystemConfig();
    SaveFileReadUserPrintRefer();
    SaveFileUpdateServerConfig();
    SaveFileLoadMaterialModifyInfo();
    SaveFileNotifySystemConfig();
    CreateStructureConfigFile();
    CreatePrintParaConfigFile();
    SaveProductionSn();
    SaveFileLoadMaterialBoxConfig();
    SaveFileCheckMaterialDatabase();
    SaveFileSetInitDone();
    return 0;
}

int SaveFileReset(void)
{
    char result[1024];
    char cmd[256];

    logcImpl(1, "Base/SaveFile/SaveFile.c:5221", "Control Config File Reset");
    if (access(FileManagerGetSystemConfigPath(), F_OK) == 0) {
        memset(cmd, 0, sizeof(cmd) - 2);
        snprintf(cmd, sizeof(cmd) - 2, "rm %s && sync", FileManagerGetSystemConfigPath());
        logcImpl(1, "Base/SaveFile/SaveFile.c:5226", "%s", cmd);
        memset(result, 0, sizeof(result));
        if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
            logcImpl(2, "Base/SaveFile/SaveFile.c:5231", "system fail! res = %s\n", result);
        }
    }
    if (access(FileManagerGetSystemVersionPath(), F_OK) == 0) {
        memset(cmd, 0, sizeof(cmd) - 2);
        snprintf(cmd, sizeof(cmd) - 2, "rm %s && sync", FileManagerGetSystemVersionPath());
        logcImpl(1, "Base/SaveFile/SaveFile.c:5237", "%s", cmd);
        memset(result, 0, sizeof(result));
        if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
            logcImpl(2, "Base/SaveFile/SaveFile.c:5242", "system fail! res = %s\n", result);
        }
    }
    if (access(FileManagerGetUserPrintReferPath(), F_OK) == 0) {
        memset(cmd, 0, sizeof(cmd) - 2);
        snprintf(cmd, sizeof(cmd) - 2, "rm %s && sync", FileManagerGetUserPrintReferPath());
        logcImpl(1, "Base/SaveFile/SaveFile.c:5248", "%s", cmd);
        memset(result, 0, sizeof(result));
        if (!SystemCmdGetOutput(cmd, result, sizeof(result))) {
            logcImpl(2, "Base/SaveFile/SaveFile.c:5253", "system fail! res = %s\n", result);
        }
    }
    return 0;
}

int SaveFileFreePrefer(void)
{
    if (preferJson != NULL) {
        json_object_put(preferJson);
        preferJson = NULL;
    }
    return 0;
}

void SaveFileLoadMaterialBoxConfig(void)
{
    struct json_object *root;
    struct json_object *value;
    UpdataPara para;

    para = ShareStateGetUpdataPara();
    root = json_object_from_file(FileManagerGetMaterialBoxConfigPath());
    if (root == NULL) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:5286", "failed to read material config. create default config file");
        para.materialBoxConfig.filamentAutoRefill = 1;
        para.materialBoxConfig.filamentCheckOnStart = 0;
        para.materialBoxConfig.filamentDetect = 1;
        ShareStateSetUpdataPara(para);
        SaveMaterialBoxConfigToFile();
        MasterSyncMaterialBoxConfig();
        return;
    } else {
        pthread_rwlock_wrlock(&materialBoxConfigLock);
        value = json_object_object_get(root, "filamentDetect");
        if (value != NULL && json_object_is_type(value, json_type_boolean)) {
            para.materialBoxConfig.filamentDetect = json_object_get_boolean(value);
        }
        value = json_object_object_get(root, "filamentCheckOnStart");
        if (value != NULL && json_object_is_type(value, json_type_boolean)) {
            para.materialBoxConfig.filamentCheckOnStart = json_object_get_boolean(value);
        }
        value = json_object_object_get(root, "filamentCapacityUpdate");
        if (value != NULL && json_object_is_type(value, json_type_boolean)) {
            para.materialBoxConfig.filamentCapacityUpdate = json_object_get_boolean(value);
        }
        value = json_object_object_get(root, "filamentAutoRefill");
        if (value != NULL && json_object_is_type(value, json_type_boolean)) {
            para.materialBoxConfig.filamentAutoRefill = json_object_get_boolean(value);
        }
        pthread_rwlock_unlock(&materialBoxConfigLock);
        json_object_put(root);
        ShareStateSetUpdataPara(para);
        MasterSyncMaterialBoxConfig();
        return;
    }
}

static int SaveMaterialBoxConfigToFile(void)
{
    struct json_object *root;
    ShareMaterialBoxConfig config = ShareStateGetUpdataPara().materialBoxConfig;

    logcImpl(1, "Base/SaveFile/SaveFile.c:5337", "%s", __func__);
    pthread_rwlock_rdlock(&materialBoxConfigLock);
    root = json_object_new_object();
    json_object_object_add(root, "filamentDetect", json_object_new_boolean(config.filamentDetect));
    json_object_object_add(root, "filamentCheckOnStart", json_object_new_boolean(config.filamentCheckOnStart));
    json_object_object_add(root, "filamentAutoRefill", json_object_new_boolean(config.filamentAutoRefill));
    json_object_to_file_ext(FileManagerGetMaterialBoxConfigPath(), root,
                            JSON_C_TO_STRING_PRETTY | JSON_C_TO_STRING_NOSLASHESCAPE);
    pthread_rwlock_unlock(&materialBoxConfigLock);
    json_object_put(root);
    return 0;
}

int UpdateMaterialBoxConfig(const MaterialBoxConfigUpdate *config)
{
    int ret;
    UpdataPara para;

    logcImpl(1, "Base/SaveFile/SaveFile.c:5356", "%s, config ptr = %p", __func__, config);
    if (config == NULL) {
        logcImpl(2, "Base/SaveFile/SaveFile.c:5359", "Invalid config ptr");
        return -1;
    }
    para = ShareStateGetUpdataPara();
    pthread_rwlock_wrlock(&materialBoxConfigLock);
    if (config->hasFilamentDetect) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:5367", "update filament_detect -> %d", config->filamentDetect);
        para.materialBoxConfig.filamentDetect = config->filamentDetect;
    }
    if (config->hasFilamentCheckOnStart) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:5372", "update filament_check_on_start -> %d",
                 config->filamentCheckOnStart);
        para.materialBoxConfig.filamentCheckOnStart = config->filamentCheckOnStart;
    }
    if (config->hasFilamentCapacityUpdate) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:5377", "update filament_capacity_update -> %d",
                 config->filamentCapacityUpdate);
        para.materialBoxConfig.filamentCapacityUpdate = config->filamentCapacityUpdate;
    }
    if (config->hasFilamentAutoRefill) {
        logcImpl(1, "Base/SaveFile/SaveFile.c:5382", "update filament_auto_refill -> %d", config->filamentAutoRefill);
        para.materialBoxConfig.filamentAutoRefill = config->filamentAutoRefill;
    }
    pthread_rwlock_unlock(&materialBoxConfigLock);
    ShareStateSetUpdataPara(para);
    MasterSyncMaterialBoxConfig();
    ret = SaveMaterialBoxConfigToFile();
    logcImpl(1, "Base/SaveFile/SaveFile.c:5390", "SaveMaterialBoxConfigToFile ret -> %d", ret);
    return ret;
}
