/* The upgrade manager of master-server 1.1.8.0 (Upgrade/UpgradeManager.c), 1:1 reference: a thread on queue A
 * (0x010540ec) that finds images on the U disk, gates starts and forwards them to upgrade-server on queue B
 * (0x01054113), spreads the results, and finishes a system update on the first start after it. */
#define _GNU_SOURCE
#include "UpgradeManager.h"

#include <dirent.h>
#include <errno.h>
#include <json-c/json.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/msg.h>
#include <sys/stat.h>
#include <unistd.h>

#include "CopyFile.h"
#include "DataTrackingActivation.h"
#include "DataTrackingFirmware.h"
#include "FileManager.h"
#include "MasterServer.pb-c.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "logc.h"

#define UPGRADE_QUEUE_IN 0x010540ec
#define UPGRADE_QUEUE_OUT 0x01054113
#define UPGRADE_QUEUE_FLAGS 0x3b6
#define UPGRADE_MSG_TEXT 0x2010
#define UPGRADE_STATE_DONE 7
#define UPGRADE_STATE_FAILED 9

/* What a U disk search reads; stock passes it by value (0x2c0 bytes copied per call). */
typedef struct UpgradeDevice {
    char path[0x100];
    char software[0x40];
    char hardware[0x40];
    char stVersion[0x40]; /* SystemConfig stVersion for the system image */
    char uuid[0x100];    /* a box's uuid bytes as "%02x " */
} UpgradeDevice;

/* What a search found; the UpgradeInfo it fills points into it until the list is packed. */
typedef struct UpgradeImage {
    char version[0x40];
    char name[0x100];
    unsigned int size;
    char path[0x100];
} UpgradeImage;

_Static_assert(sizeof(UpgradeDevice) == 0x2c0, "stock size (0x1193b0)");
_Static_assert(sizeof(UpgradeImage) == 0x244, "stock size (0x119870)");

static int upgradeQueueIn = -1;
static int upgradeQueueOut = -1;
static bool upgradeAskMcuVersion = true;
static ManagerHandle upgradeHandle;
static bool upgradeBusy;

static void UpgradeManagerServerTest(MsgFrame *msg)
{
    ServerTest *test = server_test__unpack(NULL, msg->len, msg->data);

    if (test == NULL) {
        logcImpl(2, "Upgrade/UpgradeManager.c:49", "unpack failed\n");
        return;
    }
    logcImpl(1, "Upgrade/UpgradeManager.c:53", "dialogue = %s\n", test->dialogue);
    server_test__free_unpacked(test, NULL);
}

static void UpgradeManagerManagerTest(MsgFrame *msg)
{
    ManagerTest *test = manager_test__unpack(NULL, msg->len, msg->data);

    if (test == NULL) {
        logcImpl(2, "Upgrade/UpgradeManager.c:67", "unpack failed\n");
        return;
    }
    logcImpl(1, "Upgrade/UpgradeManager.c:71", "dialogue = %s\n", test->dialogue);
    manager_test__free_unpacked(test, NULL);
}

static void UpgradeManagerAnswerServer(MsgFrame *msg)
{
    MsgFrame frame;
    size_t size;

    (void)msg;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_UPGRADE, 0x645);
    size = 0x10;
    UpgradeManagerSendToServer(&frame, size);
}

static void UpgradeManagerAskMcuVersion(MsgFrame *msg)
{
    DeviceState state = ShareStateGetDeviceState();

    (void)msg;
    if (state.klipperReady && upgradeAskMcuVersion) {
        logcImpl(1, "Upgrade/UpgradeManager.c:97", "get current mcu version");
        upgradeAskMcuVersion = false;
        MsgFrame frame;
        MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_UPGRADE, 0x1976);
        size_t size = 0x10;
        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    }
}

static int UpgradeImgFilter(const struct dirent *entry)
{
    if (strstr(entry->d_name, ".img") != NULL && entry->d_name[0] != '.')
        return 1;
    return 0;
}

static int UpgradeBinFilter(const struct dirent *entry)
{
    if (strstr(entry->d_name, ".bin") != NULL && entry->d_name[0] != '.')
        return 1;
    return 0;
}

static int UpgradeSystemVersionAllowed(UpgradeDevice dev, const char *next)
{
    const char *base = dev.software;
    uint64_t current, nextNumber, baseNumber;

    switch (SaveFileGetSystemConfig().model) {
    case 0x3eb:
        if (strcmp(dev.stVersion, "1") == 0)
            base = "1.3.3.20";
        else
            base = "1.3.1.19";
        break;
    case 0x3ef:
        base = "1.3.2.22";
        break;
    case 0x3ec:
        if (strcmp(dev.stVersion, "1") == 0)
            base = "1.3.3.5";
        else
            base = "1.3.1.19";
        break;
    case 0x3f0:
        base = "1.3.2.20";
        break;
    case 0x3f1:
        base = "1.3.2.21";
        break;
    case 0x3f2:
        base = "1.3.3.80";
        break;
    case 0x3f3:
        base = "1.3.3.30";
        break;
    case 0x3f4:
        base = "1.3.3.40";
        break;
    case 0x3f5:
        base = "1.1.5.0";
        break;
    case 0x3f6:
        if (strcmp(SaveFileGetSystemConfig().modelStr, "GS-04") == 0)
            base = "1.1.6.0";
        else
            base = "1.1.4.0";
        break;
    case 0x3f7:
        if (strcmp(SaveFileGetSystemConfig().modelStr, "Z2") == 0)
            base = "1.1.6.0";
        else
            base = "1.1.4.0";
        break;
    case 0x3f8:
        base = "1.1.2.10";
        break;
    case 0x3f9:
        base = "1.1.4.0";
        break;
    case 0x3fa:
        base = "2.1.2.0";
        break;
    }
    logcImpl(1, "Upgrade/UpgradeManager.c:174", "baseVersionStr = %s", base);
    current = SystemCmdVersionToNumber(dev.software);
    nextNumber = SystemCmdVersionToNumber(next);
    baseNumber = SystemCmdVersionToNumber(base);
    if (current < nextNumber)
        return 1;
    if (current > nextNumber && nextNumber >= baseNumber)
        return 1;
    return 0;
}

static bool UpgradeFindSystemImage(UpgradeDevice dev, UpgradeImage *image)
{
    struct dirent **list;
    struct dirent *entry;
    char *hardware, *tag, *dot, *found, *foundDot;
    int count, i, ret;

    logcImpl(1, "Upgrade/UpgradeManager.c:195", "U disk path = %s", dev.path);
    logcImpl(1, "Upgrade/UpgradeManager.c:196", "upgrade: software = %s, hardware = %s", dev.software, dev.hardware);
    if (strlen(dev.software) < 2 || strlen(dev.hardware) < 2) {
        logcImpl(2, "Upgrade/UpgradeManager.c:202", "No find device version\n");
        return 0;
    }
    list = NULL;
    count = scandir(dev.path, &list, UpgradeImgFilter, alphasort);
    char name[0x100] = {0};
    char version[0x20] = {0};
    for (i = 0; i < count; i++) {
        entry = list[i];
        hardware = strstr(entry->d_name, dev.hardware);
        if (hardware != NULL) {
            char next[0x100];
            char current[0x100];

            tag = strstr(hardware, "ota_img_V");
            if (tag == NULL)
                continue;
            memset(next, 0, sizeof(next));
            strcat(next, tag + 9);
            dot = strrchr(next, '.');
            if (dot != NULL)
                *dot = '\0';
            memset(current, 0, sizeof(current));
            found = strstr(name, dev.hardware);
            if (found != NULL) {
                strcat(current, strstr(found, "ota_img_V") + 9);
                foundDot = strrchr(current, '.');
                if (foundDot != NULL)
                    *foundDot = '\0';
            }
            logcImpl(1, "Upgrade/UpgradeManager.c:236", "curVersion = %s, nextVersion = %s", current, next);
            if (SystemCmdVersionNewer(current, next) == 1) {
                bzero(name, sizeof(name));
                strcat(name, entry->d_name);
                bzero(version, sizeof(version));
                strcat(version, next);
            }
        }
        free(entry);
    }
    free(list);
    if (strlen(name) > 0) {
        logcImpl(1, "Upgrade/UpgradeManager.c:252", "find the upgrade file with the largest version number");
        logcImpl(1, "Upgrade/UpgradeManager.c:253", "version = %s, file name = %s", version, name);
        if (UpgradeSystemVersionAllowed(dev, version) == 1) {
            char path[0x200];
            struct stat st;

            memset(path, 0, sizeof(path));
            sprintf(path, "%s/%s", dev.path, name);
            ret = lstat(path, &st);
            if (ret == -1)
                logcImpl(2, "Upgrade/UpgradeManager.c:264", "%s get info error !", path);
            logcImpl(1, "Upgrade/UpgradeManager.c:266", "name = %s, fileSize = %d\n", path, st.st_size);
            memcpy(image->version, version, strlen(version));
            memcpy(image->name, name, strlen(name));
            memcpy(image->path, path, strlen(path));
            image->size = st.st_size;
            return 1;
        }
        logcImpl(2, "Upgrade/UpgradeManager.c:275", "less than the current version\n");
        return 0;
    }
    logcImpl(2, "Upgrade/UpgradeManager.c:280", "No find image file from u disk\n");
    return 0;
}

static bool UpgradeFindBoardImage(UpgradeDevice dev, UpgradeImage *image)
{
    struct dirent **list;
    struct dirent *entry;
    char *hardware, *tag, *dot, *found, *foundDot;
    int count, i, ret;

    logcImpl(1, "Upgrade/UpgradeManager.c:293", "U disk path = %s", dev.path);
    logcImpl(1, "Upgrade/UpgradeManager.c:294", "upgrade: software = %s, hardware = %s", dev.software, dev.hardware);
    if (strlen(dev.software) < 2 || strlen(dev.hardware) < 2) {
        logcImpl(2, "Upgrade/UpgradeManager.c:300", "No find device version\n");
        return 0;
    }
    list = NULL;
    count = scandir(dev.path, &list, UpgradeBinFilter, alphasort);
    char name[0x100] = {0};
    char version[0x20] = {0};
    for (i = 0; i < count; i++) {
        entry = list[i];
        hardware = strstr(entry->d_name, dev.hardware);
        if (hardware != NULL) {
            char next[0x100];
            char current[0x100];

            tag = strstr(hardware, "ota_img_V");
            if (tag == NULL)
                continue;
            memset(next, 0, sizeof(next));
            strcat(next, tag + 9);
            dot = strrchr(next, '.');
            if (dot != NULL)
                *dot = '\0';
            memset(current, 0, sizeof(current));
            found = strstr(name, dev.hardware);
            if (found != NULL) {
                strcat(current, strstr(found, "ota_img_V") + 9);
                foundDot = strrchr(current, '.');
                if (foundDot != NULL)
                    *foundDot = '\0';
            }
            logcImpl(1, "Upgrade/UpgradeManager.c:334", "curVersion = %s, nextVersion = %s", current, next);
            if (SystemCmdVersionNewer(current, next) == 1) {
                bzero(name, sizeof(name));
                strcat(name, entry->d_name);
                bzero(version, sizeof(version));
                strcat(version, next);
            }
        }
        free(entry);
    }
    free(list);
    if (strlen(name) > 0) {
        logcImpl(1, "Upgrade/UpgradeManager.c:350", "find the upgrade file with the largest version number");
        logcImpl(1, "Upgrade/UpgradeManager.c:351", "version = %s, file name = %s", version, name);
        if (UpgradeSystemVersionAllowed(dev, version) == 1) {
            char path[0x200];
            struct stat st;

            memset(path, 0, sizeof(path));
            sprintf(path, "%s/%s", dev.path, name);
            ret = lstat(path, &st);
            if (ret == -1)
                logcImpl(2, "Upgrade/UpgradeManager.c:362", "%s get info error !", path);
            logcImpl(1, "Upgrade/UpgradeManager.c:364", "name = %s, fileSize = %d\n", path, st.st_size);
            memcpy(image->version, version, strlen(version));
            memcpy(image->name, name, strlen(name));
            memcpy(image->path, path, strlen(path));
            image->size = st.st_size;
            return 1;
        }
        logcImpl(2, "Upgrade/UpgradeManager.c:373", "less than the current version\n");
        return 0;
    }
    logcImpl(2, "Upgrade/UpgradeManager.c:378", "No find image file from u disk\n");
    return 0;
}

static void UpgradeGetBoxUuid(unsigned int type, UpgradeDevice *dev)
{
    int i, j;
    struct json_object *root, *material, *boxes, *box, *id, *uuid;
    char *out;
    struct json_object *byte;
    char boxId[16] = {0};

    switch (type) {
    case 4:
        strcat(boxId, "T1");
        break;
    case 5:
        strcat(boxId, "T2");
        break;
    case 6:
        strcat(boxId, "T3");
        break;
    case 7:
        strcat(boxId, "T4");
        break;
    default:
        logcImpl(2, "Upgrade/UpgradeManager.c:398", "Upgrade type no box\n");
        return;
    }
    SystemCmdShm shm = SystemCmdShmOpen("/materail_box_sem", "/materail_box_shm", 0, 0);
    /* Stock's shape, word for word: this early return, the do-while's breaks and the split id test. */
    if (shm.status != 1)
        return;
    char text[0x100000];

    memset(text, 0, sizeof(text));
    SystemCmdShmRead(&shm, text, 0xfffff);
    SystemCmdShmClose(&shm);
    root = json_tokener_parse(text);
    do {
        if (root == NULL)
            break;
        material = SystemCmdJsonGet(root, "Material", json_type_object);
        if (material == NULL)
            break;
        boxes = SystemCmdJsonGet(material, "info", json_type_array);
        if (boxes == NULL)
            break;
        for (i = 0; (size_t)i < json_object_array_length(boxes); i++) {
            box = json_object_array_get_idx(boxes, i);
            id = SystemCmdJsonGet(box, "boxID", json_type_string);
            if (id == NULL)
                continue;
            if (strcmp(boxId, json_object_get_string(id)) == 0) {
                uuid = SystemCmdJsonGet(box, "uuid", json_type_array);
                if (uuid == NULL)
                    continue;
                out = dev->uuid;
                for (j = 0; (size_t)j < json_object_array_length(uuid); j++) {
                    byte = json_object_array_get_idx(uuid, j);
                    sprintf(out + strlen(out), "%02x ", json_object_get_int(byte));
                }
                /* Stock's trim, kept: an empty list writes the byte before uuid, stVersion's last one. */
                out[strlen(out) - 1] = '\0';
                break;
            }
        }
    } while (0);
    if (root != NULL)
        json_object_put(root);
}

static void UpgradeGetBoxVersion(UpgradeDevice *dev)
{
    int i;
    const char *path = "/tmp/.485_mcu_version";
    struct json_object *root, *boxes, *box, *uuid, *version;
    const char *text, *part;

    if (access(path, F_OK) != 0)
        return;
    root = json_object_from_file(path);
    do {
        if (root == NULL)
            break;
        boxes = SystemCmdJsonGet(root, "CFSs", json_type_array);
        if (boxes == NULL)
            break;
        for (i = 0; (size_t)i < json_object_array_length(boxes); i++) {
            box = json_object_array_get_idx(boxes, i);
            uuid = SystemCmdJsonGet(box, "uuid", json_type_string);
            if (uuid == NULL)
                continue;
            if (strcmp(dev->uuid, json_object_get_string(uuid)) == 0) {
                version = SystemCmdJsonGet(box, "version", json_type_string);
                if (version == NULL)
                    continue;
                text = json_object_get_string(version);
                part = strchr(text, '-');
                if (part != NULL)
                    memcpy(dev->hardware, text, part - text);
                part = &text[strlen(text) - 3];
                sprintf(dev->software, "%c.%c.%c", part[0], part[1], part[2]);
                logcImpl(1, "Upgrade/UpgradeManager.c:488", "get cfs hardware = %s, software = %s", dev->hardware,
                         dev->software);
                break;
            }
        }
    } while (0);
    if (root != NULL)
        json_object_put(root);
}

static bool UpgradeParseBinVersion(const char *name, char *out, size_t size)
{
    const char *pattern = "[0-9]{3}_[0-9]{3}.bin";
    SystemCmdMatch matches[5] = {0};
    int count, length;

    count = SystemCmdRegexMatch(name, pattern, matches, 5);
    if (count <= 0)
        return false;
    length = matches[0].end - matches[0].start;
    char text[length + 1];
    bzero(text, sizeof(text));
    memcpy(text, name + matches[0].start, length);
    snprintf(out, size, "%c.%c.%c", text[4], text[5], text[6]);
    return true;
}

static int UpgradeBoxVersionAllowed(UpgradeDevice dev, const char *next)
{
    const char *base = dev.software;
    uint64_t current, nextNumber, baseNumber;

    if (strcmp(dev.hardware, "cfs0_050_G32") == 0)
        base = "1.0.8";
    logcImpl(1, "Upgrade/UpgradeManager.c:529", "baseVersionStr = %s", base);
    current = SystemCmdVersionToNumber(dev.software);
    nextNumber = SystemCmdVersionToNumber(next);
    baseNumber = SystemCmdVersionToNumber(base);
    if (current < nextNumber)
        return 1;
    if (current > nextNumber && nextNumber >= baseNumber)
        return 1;
    return 0;
}

static bool UpgradeFindBoxImage(UpgradeDevice dev, UpgradeImage *image)
{
    struct dirent **list;
    struct dirent *entry;
    char *hardware;
    int count, i, ret;

    logcImpl(1, "Upgrade/UpgradeManager.c:550", "U disk path = %s", dev.path);
    logcImpl(1, "Upgrade/UpgradeManager.c:551", "upgrade: software = %s, hardware = %s", dev.software, dev.hardware);
    if (strlen(dev.software) < 2 || strlen(dev.hardware) < 2) {
        logcImpl(2, "Upgrade/UpgradeManager.c:557", "No find device version");
        return 0;
    }
    list = NULL;
    count = scandir(dev.path, &list, UpgradeBinFilter, alphasort);
    char name[0x100] = {0};
    char version[0x20] = {0};
    for (i = 0; i < count; i++) {
        entry = list[i];
        hardware = strstr(entry->d_name, dev.hardware);
        if (hardware != NULL) {
            char next[0x100];
            char current[0x100];

            memset(next, 0, sizeof(next));
            if (!UpgradeParseBinVersion(hardware, next, sizeof(next)))
                continue;
            memset(current, 0, sizeof(current));
            UpgradeParseBinVersion(name, current, sizeof(current));
            logcImpl(1, "Upgrade/UpgradeManager.c:580", "curVersion = %s, nextVersion = %s", current, next);
            if (SystemCmdVersionNewer(current, next) == 1) {
                bzero(name, sizeof(name));
                strcat(name, entry->d_name);
                bzero(version, sizeof(version));
                strcat(version, next);
            }
        }
        free(entry);
    }
    free(list);
    if (strlen(name) > 0) {
        logcImpl(1, "Upgrade/UpgradeManager.c:596", "find the upgrade file with the largest version number");
        logcImpl(1, "Upgrade/UpgradeManager.c:597", "version = %s, file name = %s", version, name);
        if (UpgradeBoxVersionAllowed(dev, version) == 1) {
            char path[0x200];
            struct stat st;

            memset(path, 0, sizeof(path));
            sprintf(path, "%s/%s", dev.path, name);
            ret = lstat(path, &st);
            if (ret == -1)
                logcImpl(2, "Upgrade/UpgradeManager.c:608", "%s get info error !", path);
            logcImpl(1, "Upgrade/UpgradeManager.c:610", "name = %s, fileSize = %d\n", path, st.st_size);
            memcpy(image->version, version, strlen(version));
            memcpy(image->name, name, strlen(name));
            memcpy(image->path, path, strlen(path));
            image->size = st.st_size;
            return 1;
        }
        logcImpl(2, "Upgrade/UpgradeManager.c:619", "less than the current version\n");
        return 0;
    }
    logcImpl(2, "Upgrade/UpgradeManager.c:624", "No find image file from u disk\n");
    return 0;
}

static void UpgradeFillLocalInfo(unsigned int type, UpgradeImage *image, UpgradeInfo *info)
{
    if (access(FileManagerGetMntExUDISKPath(), F_OK) != 0) {
        logcImpl(2, "Upgrade/UpgradeManager.c:640", "U disk not detected\n");
        return;
    }
    UpgradeDevice dev = {0};
    strcat(dev.path, FileManagerGetMntExUDISKPath());
    bool found = false;
    switch (type) {
    case 0:
        strcat(dev.stVersion, SaveFileGetSystemConfig().stVersion);
        strcat(dev.software, SaveFileGetSystemConfig().sysVersion);
        strcat(dev.hardware, SaveFileGetSystemConfig().hwVersion);
        found = UpgradeFindSystemImage(dev, image);
        break;
    case 1:
        strcat(dev.software, SaveFileGetSystemConfig().fwVersion);
        strcat(dev.hardware, SaveFileGetSystemConfig().hw1Version);
        found = UpgradeFindBoardImage(dev, image);
        break;
    case 4:
    case 5:
    case 6:
    case 7:
        UpgradeGetBoxUuid(type, &dev);
        UpgradeGetBoxVersion(&dev);
        found = UpgradeFindBoxImage(dev, image);
        break;
    default:
        logcImpl(2, "Upgrade/UpgradeManager.c:673", "Upgrade type abnormal\n");
        break;
    }
    if (found) {
        info->has_version = 1;
        info->version.data = (uint8_t *)image->version;
        info->version.len = strlen(image->version);
        info->has_name = 1;
        info->name.data = (uint8_t *)image->name;
        info->name.len = strlen(image->name);
        info->has_size = 1;
        info->size = image->size;
        info->has_imagepath = 1;
        info->imagepath.data = (uint8_t *)image->path;
        info->imagepath.len = strlen(image->path);
    } else {
        logcImpl(2, "Upgrade/UpgradeManager.c:689", "no get local firmware\n");
    }
}

static void UpgradeManagerLocalInfo(MsgFrame *msg)
{
    UpgradeInfoList *request = upgrade_info_list__unpack(NULL, msg->len, msg->data);

    if (request == NULL) {
        logcImpl(2, "Upgrade/UpgradeManager.c:701", "unpack failed\n");
        return;
    }
    DataTrackingActivationUpdateStart("tf_card");
    logcImpl(1, "Upgrade/UpgradeManager.c:708", "get local upgrade info, size = %d\n", request->n_local);
    UpgradeImage images[request->n_local];
    bzero(images, sizeof(images));
    UpgradeInfo infos[request->n_local];
    UpgradeInfo *list[request->n_local];
    for (int i = 0; (size_t)i < request->n_local; i++)
        list[i] = &infos[i];
    bool found = false;
    for (int i = 0; (size_t)i < request->n_local; i++) {
        UpgradeInfo *ask = request->local[i];
        if (ask == NULL)
            continue;
        logcImpl(1, "Upgrade/UpgradeManager.c:722", "devicetype = %d", ask->devicetype);
        UpgradeImage *image = &images[i];
        UpgradeInfo *info = list[i];
        upgrade_info__init(info);
        info->devicetype = ask->devicetype;
        UpgradeFillLocalInfo(ask->devicetype, image, info);
        if (info->has_version)
            found = true;
    }
    DataTrackingActivationUpdateResult(found);
    UpgradeInfoList answer = UPGRADE_INFO_LIST__INIT;
    answer.n_local = request->n_local;
    answer.local = list;
    uint8_t packed[MSG_FRAME_DATA] = {0};
    size_t len = upgrade_info_list__pack(&answer, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_UPGRADE, 0x196d, packed, len);
    size_t size = len + 0x10;
    MSG_REPLY(msg->origin, frame, size, "Upgrade/UpgradeManager.c:745");
    upgrade_info_list__free_unpacked(request, NULL);
}

static bool UpgradeManagerCanStart(void)
{
    if (upgradeBusy) {
        logcImpl(2, "Upgrade/UpgradeManager.c:756", "device during upgrade\n");
        return 0;
    }
    if (ShareStateGetDeviceState().devMode != 0) {
        logcImpl(2, "Upgrade/UpgradeManager.c:760", "device printing\n");
        return 0;
    }
    return 1;
}

static void UpgradeManagerStart(const void *data, size_t len)
{
    if (!UpgradeManagerCanStart()) {
        logcImpl(2, "Upgrade/UpgradeManager.c:776", "The device does not meet the upgrade requirements\n");
        return;
    }
    upgradeBusy = true;
    ShareStateSetDeviceStatus(5);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_UPGRADE, 0x642, data, len);
    size_t size = len + 0x10;
    UpgradeManagerSendToServer(&frame, size);
}

static void UpgradeManagerMcuVersions(MsgFrame *msg)
{
    CurMcuVersionList *request = cur_mcu_version_list__unpack(NULL, msg->len, msg->data);

    if (request == NULL) {
        logcImpl(2, "Upgrade/UpgradeManager.c:795", "unpack failed\n");
        return;
    }
    int count = 0;
    UpgradeImage images[request->n_version];
    bzero(images, sizeof(images));
    UpgradeInfo infos[request->n_version];
    UpgradeInfo *list[request->n_version];
    for (int i = 0; (size_t)i < request->n_version; i++)
        list[i] = &infos[i];
    for (int i = 0; (size_t)i < request->n_version; i++) {
        CurMcuVersion *version = request->version[i];
        if (version == NULL)
            continue;
        logcImpl(1, "Upgrade/UpgradeManager.c:812", "devicetype = %d", version->devicetype);
        if (version->has_software)
            logcImpl(1, "Upgrade/UpgradeManager.c:813", "software version = %s", version->software.data);
        if (version->has_hardware)
            logcImpl(1, "Upgrade/UpgradeManager.c:814", "hardware version = %s", version->hardware.data);
        UpgradeDevice dev = {0};
        strcat(dev.path, FileManagerGetMntExUDISKPath());
        memcpy(dev.software, version->software.data, version->software.len);
        memcpy(dev.hardware, version->hardware.data, version->hardware.len);
        UpgradeImage *image = &images[count];
        UpgradeInfo *info = list[count++];
        upgrade_info__init(info);
        info->devicetype = version->devicetype;
        if (UpgradeFindBoardImage(dev, image)) {
            info->has_imagepath = 1;
            info->imagepath.data = (uint8_t *)image->path;
            info->imagepath.len = strlen(image->path);
        } else {
            logcImpl(2, "Upgrade/UpgradeManager.c:833", "no get new version bin\n");
        }
    }
    UpgradeInfoList answer = UPGRADE_INFO_LIST__INIT;
    answer.n_local = count;
    answer.local = list;
    if (answer.n_local > 0) {
        uint8_t packed[MSG_FRAME_DATA] = {0};
        size_t len = upgrade_info_list__pack(&answer, packed);
        UpgradeManagerStart(packed, len);
    } else {
        logcImpl(1, "Upgrade/UpgradeManager.c:846", "No lower computer needs to be upgraded");
    }
    cur_mcu_version_list__free_unpacked(request, NULL);
}

static void UpgradeManagerStartDevices(MsgFrame *msg)
{
    logcImpl(1, "Upgrade/UpgradeManager.c:858", "Start Device upgrade Res\n");
    UpgradeInfoList *request = upgrade_info_list__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Upgrade/UpgradeManager.c:861", "unpack failed\n");
        return;
    }
    size_t count = 0;
    UpgradeInfo **items = NULL;
    const char *method = "ota";
    if (request->ota != NULL) {
        count = request->n_ota;
        items = request->ota;
        method = "ota";
    } else if (request->local != NULL) {
        count = request->n_local;
        items = request->local;
        method = "sd";
    }
    UpgradeDevice devs[count];
    bzero(devs, sizeof(devs));
    char version[0x40] = {0};
    bool manual = true;
    bool systemSeen = false;
    if (items != NULL && count > 0) {
        for (int i = 0; (size_t)i < count; i++) {
            UpgradeInfo *info = items[i];
            if (info == NULL)
                continue;
            logcImpl(1, "Upgrade/UpgradeManager.c:892", "devicetype = %d", info->devicetype);
            UpgradeGetBoxUuid(info->devicetype, &devs[i]);
            logcImpl(1, "Upgrade/UpgradeManager.c:895", "get cfs uuid = %s", devs[i].uuid);
            info->has_uuid = 1;
            info->uuid.data = (uint8_t *)devs[i].uuid;
            info->uuid.len = strlen(devs[i].uuid);
            if (info->has_dark && info->dark)
                manual = false;
            if (info->has_version && info->version.data != NULL && info->version.len > 0) {
                if (info->devicetype == 0 || !systemSeen) {
                    size_t length = info->version.len < sizeof(version) - 1 ? info->version.len : sizeof(version) - 1;
                    memcpy(version, info->version.data, length);
                    version[length] = '\0';
                    if (info->devicetype == 0)
                        systemSeen = true;
                }
            } else if (version[0] == '\0' && info->has_name && info->name.data != NULL && info->name.len > 0) {
                size_t length = info->name.len < sizeof(version) - 1 ? info->name.len : sizeof(version) - 1;
                memcpy(version, info->name.data, length);
                version[length] = '\0';
            }
        }
    }
    DataTrackingFirmwareStart(method, manual, SaveFileGetSystemConfig().sysVersion, version[0] != '\0' ? version : NULL);
    uint8_t packed[MSG_FRAME_DATA] = {0};
    size_t len = upgrade_info_list__pack(request, packed);
    UpgradeManagerStart(packed, len);
}

static void UpgradeManagerSystemDone(int ota, int dark)
{
    if (access(FileManagerGetUpgradePath(), F_OK) != 0) {
        char command[0xfe] = {0};
        snprintf(command, sizeof(command), "mkdir -p %s", FileManagerGetUpgradePath());
        char output[0x400] = {0};
        if (!SystemCmdGetOutput(command, output, sizeof(output)))
            logcImpl(2, "Upgrade/UpgradeManager.c:941", "system fail! res = %s\n", output);
    }
    struct json_object *info = json_object_new_object();
    json_object_object_add(info, "dark", json_object_new_int(dark));
    json_object_object_add(info, "ota", json_object_new_int(ota));
    json_object_object_add(info, "upgrade", json_object_new_int(1));
    json_object_object_add(info, "sysVersion", json_object_new_string(SaveFileGetSystemConfig().sysVersion));
    DataTrackingFirmwareAddFields(info);
    if (json_object_to_file_ext(FileManagerGetUpgradeInfoPath(), info, JSON_C_TO_STRING_PRETTY) == -1)
        logcImpl(2, "Upgrade/UpgradeManager.c:952", "save upgrade info file fail !!\n");
    json_object_put(info);
    system("/etc/init.d/klipper stop");
    if (remove(FileManagerGetSystemVersionPath()) != 0)
        logcImpl(2, "Upgrade/UpgradeManager.c:961", "remove faile = %s, file = %s\n", strerror(errno),
                 FileManagerGetSystemVersionPath());
    if (remove(FileManagerGetCxswParamsPath()) != 0)
        logcImpl(2, "Upgrade/UpgradeManager.c:963", "remove faile = %s, file = %s\n", strerror(errno),
                 FileManagerGetCxswParamsPath());
    if (remove(FileManagerGetLogConfigPath()) != 0)
        logcImpl(2, "Upgrade/UpgradeManager.c:965", "remove faile = %s, file = %s\n", strerror(errno),
                 FileManagerGetLogConfigPath());
    if (remove(FileManagerGetDeviceStructureConfigPath()) != 0)
        logcImpl(2, "Upgrade/UpgradeManager.c:967", "remove faile = %s, file = %s\n", strerror(errno),
                 FileManagerGetDeviceStructureConfigPath());
    if (remove(FileManagerGetPrintParaConfigPath()) != 0)
        logcImpl(2, "Upgrade/UpgradeManager.c:969", "remove faile = %s, file = %s\n", strerror(errno),
                 FileManagerGetPrintParaConfigPath());
    {
        char command[0x400] = {0};
        snprintf(command, sizeof(command), "mv %s /tmp/%s.temp", FileManagerGetPrinterCfgPath(), "printer.cfg");
        system(command);
        char clear[0x400] = {0};
        snprintf(clear, sizeof(clear), "rm -rf %s/*", FileManagerGetPrinterDataConfigPath());
        system(clear);
        bzero(command, sizeof(command));
        snprintf(command, sizeof(command), "mv /tmp/%s.temp %s", "printer.cfg", FileManagerGetPrinterCfgPath());
        system(command);
    }
}

static void UpgradeManagerResult(MsgFrame *msg)
{
    UpgradeInfoList *result = upgrade_info_list__unpack(NULL, msg->len, msg->data);

    if (result == NULL) {
        logcImpl(2, "Upgrade/UpgradeManager.c:1012", "unpack failed\n");
        return;
    }
    logcImpl(1, "Upgrade/UpgradeManager.c:1016", "user start upgrade ans");
    bool allDone = true;
    bool boardUpdated = false;
    bool systemUpdated = false;
    for (int i = 0; (size_t)i < result->n_local; i++) {
        UpgradeInfo *info = result->local[i];
        if (info == NULL || !info->has_state)
            continue;
        logcImpl(1, "Upgrade/UpgradeManager.c:1027", "devicetype = %d", info->devicetype);
        logcImpl(1, "Upgrade/UpgradeManager.c:1028", "result = %d", info->state);
        switch (info->devicetype) {
        case 0:
            if (info->state == UPGRADE_STATE_DONE) {
                int ota = 0;
                int dark = 0;
                if (info->has_dark)
                    dark = info->dark;
                if (info->has_url)
                    ota = 1;
                UpgradeManagerSystemDone(ota, dark);
                systemUpdated = true;
            }
            break;
        case 1:
        case 4:
        case 5:
        case 6:
        case 7:
            boardUpdated = true;
            break;
        }
        if (info->state != UPGRADE_STATE_DONE && info->state != UPGRADE_STATE_FAILED)
            allDone = false;
    }
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_UPGRADE, 0x1392, msg->data, msg->len);
    size_t size = msg->len + 0x10;
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    MSG_SEND(MSG_ORIGIN_APP, frame, size);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
    if (allDone) {
        bool failed = false;
        for (int i = 0; (size_t)i < result->n_local; i++) {
            UpgradeInfo *info = result->local[i];
            if (info != NULL && info->has_state && info->state == UPGRADE_STATE_FAILED)
                failed = true;
        }
        DataTrackingFirmwareResult(!failed, systemUpdated);
        upgradeBusy = false;
        ShareStateSetDeviceStatus(0);
        if (boardUpdated) {
            logcImpl(1, "Upgrade/UpgradeManager.c:1078", "restart klipper\n\n");
            system("/etc/init.d/klipper restart");
        }
        if (systemUpdated) {
            logcImpl(1, "Upgrade/UpgradeManager.c:1084", "upgrade system\n\n");
            MsgFrame bare;
            MSG_FRAME_FILL_EMPTY(bare, MSG_ORIGIN_UPGRADE, 0x138b);
            size_t bareSize = 0x10;
            MSG_SEND(MSG_ORIGIN_CONTROLLER, bare, bareSize);
        }
    }
    upgrade_info_list__free_unpacked(result, NULL);
}

static void UpgradeManagerRecv(void)
{
    MsgFrame msg;
    ssize_t size;

    /* As stock: the text size also counts mtype, so a full message runs 4 bytes past msg, over size before it is set. */
    size = msgrcv(upgradeQueueIn, &msg, UPGRADE_MSG_TEXT, 0, 0);
    if (size > 0) {
        if (msg.cmd != 0x1391 && msg.cmd != 0x138a && msg.cmd != 0x17c7 && msg.cmd != 0x213a && msg.cmd != 0x139f)
            logcImpl(1, "Upgrade/UpgradeManager.c:1111", "package len = %ld, origin %d, cmd %d, message len %ld", size,
                     msg.origin, msg.cmd, msg.len);
        switch ((unsigned int)msg.cmd) {
        case 0x641:
            UpgradeManagerServerTest(&msg);
            break;
        case 5000:
            UpgradeManagerManagerTest(&msg);
            break;
        case 0x644:
            UpgradeManagerAnswerServer(&msg);
            break;
        case 0x1389:
            UpgradeManagerAnswerServer(&msg);
            break;
        case 0x1391:
            UpgradeManagerAskMcuVersion(&msg);
            break;
        case 0x196c:
            UpgradeManagerLocalInfo(&msg);
            break;
        case 0x1977:
            UpgradeManagerMcuVersions(&msg);
            break;
        case 0x196e:
            UpgradeManagerStartDevices(&msg);
            break;
        case 0x643:
            UpgradeManagerResult(&msg);
            break;
        default:
            logcImpl(2, "Upgrade/UpgradeManager.c:1131", "msg cmd file !!! origin %d, cmd %d\n", msg.origin, msg.cmd);
            break;
        }
    }
}

static void UpgradeManagerClearQueue(void)
{
    MsgFrame msg;
    ssize_t size;

    while (1) {
        size = msgrcv(upgradeQueueIn, &msg, UPGRADE_MSG_TEXT, 0, IPC_NOWAIT);
        if (size == -1) {
            logcImpl(1, "Upgrade/UpgradeManager.c:1151", "The message queue has been emptied");
            break;
        }
    }
}

static int UpgradeReadMaterialVersion(const char *path)
{
    if (access(path, F_OK) != 0)
        return -1;
    struct json_object *root = json_object_from_file(path);
    if (root == NULL)
        return -2;
    do {
        struct json_object *result = SystemCmdJsonGet(root, "result", json_type_object);
        if (result == NULL)
            break;
        struct json_object *version = SystemCmdJsonGet(result, "version", json_type_string);
        if (version == NULL)
            break;
        const char *text = json_object_get_string(version);
        if (text == NULL)
            break;
        logcImpl(1, "Upgrade/UpgradeManager.c:1184", "versionStr = %s", text);
        return atoi(text);
    } while (0);
    json_object_put(root);
    return -3;
}

static void UpgradeManagerRestartCheck(void)
{
    if (access(FileManagerGetUpgradeInfoPath(), F_OK) == 0) {
        struct json_object *info = json_object_from_file(FileManagerGetUpgradeInfoPath());
        if (info != NULL && json_object_is_type(info, json_type_object)) {
            UpgradeRebootSync sync = UPGRADE_REBOOT_SYNC__INIT;
            struct json_object *upgrade = json_object_object_get(info, "upgrade");
            if (upgrade != NULL && json_object_is_type(upgrade, json_type_int)) {
                logcImpl(1, "Upgrade/UpgradeManager.c:1208", "upgrade restart = %d", json_object_get_int(upgrade));
                sync.state = json_object_get_int(upgrade);
            } else {
                logcImpl(1, "Upgrade/UpgradeManager.c:1211", "no upgrade restart\n");
            }
            struct json_object *ota = json_object_object_get(info, "ota");
            if (ota != NULL && json_object_is_type(ota, json_type_int)) {
                logcImpl(1, "Upgrade/UpgradeManager.c:1216", "upgrade ota = %d", json_object_get_int(ota));
                sync.has_type = 1;
                sync.type = json_object_get_int(ota);
            }
            struct json_object *dark = json_object_object_get(info, "dark");
            if (dark != NULL && json_object_is_type(dark, json_type_int)) {
                logcImpl(1, "Upgrade/UpgradeManager.c:1224", "upgrade dark = %d", json_object_get_int(dark));
                sync.has_dark = 1;
                sync.dark = json_object_get_int(dark);
            }
            struct json_object *version = json_object_object_get(info, "sysVersion");
            if (version != NULL && json_object_is_type(version, json_type_string)) {
                logcImpl(1, "Upgrade/UpgradeManager.c:1232", "upgrade version = %s\n\n",
                         json_object_get_string(version));
                sync.oldversion.data = (uint8_t *)json_object_get_string(version);
                sync.oldversion.len = json_object_get_string_len(version);
            } else {
                logcImpl(1, "Upgrade/UpgradeManager.c:1236", "no upgrade restart\n");
            }
            usleep(100000);
            uint8_t packed[MSG_FRAME_DATA] = {0};
            size_t len = upgrade_reboot_sync__pack(&sync, packed);
            MsgFrame frame;
            MSG_FRAME_FILL(frame, MSG_ORIGIN_UPGRADE, 0x139e, packed, len);
            size_t size = len + 0x10;
            MSG_SEND(MSG_ORIGIN_APP, frame, size);
            MSG_SEND(MSG_ORIGIN_WEB, frame, size);
            MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
            while (!SaveFileIsInitDone())
                usleep(10000);
            if (sync.state)
                DataTrackingFirmwareAfterReboot(info);
            logcImpl(1, "Upgrade/UpgradeManager.c:1253", "upgrade and restart, modify system configuration");
            char *sysMaterial = FileManagerGetDefaultDefDataMaterialPath();
            char *userMaterial = FileManagerGetMaterialDatabasePath();
            int sysMaterialVersion = UpgradeReadMaterialVersion(sysMaterial);
            int userMaterialVersion = UpgradeReadMaterialVersion(userMaterial);
            if (sysMaterialVersion > 0 && userMaterialVersion > 0 && sysMaterialVersion > userMaterialVersion) {
                remove(userMaterial);
                remove(FileManagerGetMaterialOptionPath());
                remove(FileManagerGetMaterialDryInfoPath());
                remove(FileManagerGetBoxUsrMaterialPath());
                CopyFileWithProgress(sysMaterial, userMaterial, NULL, 0);
            }
            logcImpl(1, "Upgrade/UpgradeManager.c:1273", "upgrade and restart, modify user configuration");
            uint64_t oldVersion = SystemCmdVersionToNumber((char *)sync.oldversion.data);
            uint64_t currentVersion = SystemCmdVersionToNumber(SaveFileGetSystemConfig().sysVersion);
            logcImpl(1, "Upgrade/UpgradeManager.c:1276", "oldVerInt = %ld", oldVersion);
            logcImpl(1, "Upgrade/UpgradeManager.c:1277", "curVerInt = %ld\n", currentVersion);
            uint64_t limitVersion = SystemCmdVersionToNumber("1.3.2.22");
            logcImpl(1, "Upgrade/UpgradeManager.c:1284", "AI limitVerInt = %ld", limitVersion);
            if (oldVersion < limitVersion && currentVersion >= limitVersion) {
                logcImpl(1, "Upgrade/UpgradeManager.c:1287", "add image sharing and turn off AI function");
                AiControlPrefer ai = AI_CONTROL_PREFER__INIT;
                ai.has_sw = 1;
                ai.sw = 0;
                SaveFileSetAiControlPrefer(&ai);
            }
            if (SaveFileGetSystemConfig().model == 0x3f7) {
                logcImpl(1, "Upgrade/UpgradeManager.c:1295", "K2(F021) upgrade migrate: turn off flow detect");
                AiControlPrefer ai = AI_CONTROL_PREFER__INIT;
                ai.has_flowdetect = 1;
                ai.flowdetect = 0;
                ai.has_flow_em_detect = 1;
                ai.flow_em_detect = 0;
                SaveFileSetAiControlPrefer(&ai);
            }
            if (SaveFileGetSystemConfig().model == 0x3f7 || SaveFileGetSystemConfig().model == 0x3f6 ||
                SaveFileGetSystemConfig().model == 0x3f5) {
                logcImpl(1, "Upgrade/UpgradeManager.c:1307", "K2/K2 Pro upgrade migrate: turn on ai pause print");
                AiControlPrefer ai = AI_CONTROL_PREFER__INIT;
                ai.has_pauseprint = 1;
                ai.pauseprint = 1;
                SaveFileSetAiControlPrefer(&ai);
            }
            if (SaveFileGetSystemConfig().screensaver == 0) {
                SystemConfigProto config = {.base.descriptor = &system_config_proto__descriptor};
                config.has_screensaver = 1;
                config.screensaver = 0x78;
                SaveFileUpdateSystemConfig(&config);
            }
            logcImpl(1, "Upgrade/UpgradeManager.c:1328", "remove local_gcode udisk_gcode ....");
            char command[0x100] = {0};
            snprintf(command, sizeof(command), "rm -rf %s/* %s/* %s/* && sync", FileManagerGetLocalGcodePath(),
                     FileManagerGetUdiskGcodePath(), FileManagerGetDotUdiskGcodePath());
            logcImpl(1, "Upgrade/UpgradeManager.c:1334", "remove cmd = %s", command);
            char output[0x400] = {0};
            if (!SystemCmdGetOutput(command, output, sizeof(output)))
                logcImpl(2, "Upgrade/UpgradeManager.c:1339", "remove faile = %s\n", strerror(errno));
            json_object_put(info);
        } else {
            logcImpl(1, "Upgrade/UpgradeManager.c:1347", "no upgrade restart\n");
            if (info != NULL)
                json_object_put(info);
        }
        if (remove(FileManagerGetUpgradeInfoPath()) != 0)
            logcImpl(2, "Upgrade/UpgradeManager.c:1353", "remove faile = %s, file = %s\n", strerror(errno),
                     FileManagerGetUpgradeInfoPath());
    } else {
        logcImpl(1, "Upgrade/UpgradeManager.c:1355", "no upgrade restart\n");
    }
}

static void *UpgradeManagerThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "UpgradeManager");
    upgradeQueueIn = msgget(UPGRADE_QUEUE_IN, UPGRADE_QUEUE_FLAGS);
    if (upgradeQueueIn == -1) {
        logcImpl(3, "Upgrade/UpgradeManager.c:1371", "errno = %s\n", strerror(errno));
        logcImpl(3, "Upgrade/UpgradeManager.c:1372", "create manager msg queue fail\n");
    }
    upgradeQueueOut = msgget(UPGRADE_QUEUE_OUT, UPGRADE_QUEUE_FLAGS);
    if (upgradeQueueOut == -1) {
        logcImpl(3, "Upgrade/UpgradeManager.c:1377", "errno = %s\n", strerror(errno));
        logcImpl(3, "Upgrade/UpgradeManager.c:1378", "create manager msg queue fail\n");
    }
    UpgradeManagerClearQueue();
    UpgradeManagerRestartCheck();
    for (;;) {
        UpgradeManagerRecv();
        usleep(10000);
    }
    return NULL;
}

ManagerHandle *UpgradeManagerInit(void *arg)
{
    int ret;

    logcImpl(1, "Upgrade/UpgradeManager.c:1401", "upgrade manager init");
    ret = pthread_create(&upgradeHandle.thread, NULL, UpgradeManagerThread, arg);
    if (ret != 0) {
        logcImpl(3, "Upgrade/UpgradeManager.c:1405", "create pthread error!\n");
        return NULL;
    }
    upgradeHandle.send = UpgradeManagerPost;
    return &upgradeHandle;
}

int UpgradeManagerPost(void *msg, size_t size)
{
    int ret;

    if (upgradeQueueIn == -1) {
        logcImpl(2, "Upgrade/UpgradeManager.c:1423", "message queue or semaphore not created\n");
        return -1;
    }
    ret = msgsnd(upgradeQueueIn, msg, size, IPC_NOWAIT);
    if (ret == -1)
        logcImpl(2, "Upgrade/UpgradeManager.c:1430", "send msg fail, %s\n", strerror(errno));
    return ret;
}

int UpgradeManagerSendToServer(void *msg, size_t size)
{
    int ret;

    if (upgradeQueueOut == -1) {
        logcImpl(2, "Upgrade/UpgradeManager.c:1446", "message queue or semaphore not created\n");
        return -1;
    }
    ret = msgsnd(upgradeQueueOut, msg, size, IPC_NOWAIT);
    if (ret == -1)
        logcImpl(2, "Upgrade/UpgradeManager.c:1453", "send msg fail, %s\n", strerror(errno));
    return ret;
}

int UpgradeManagerExceptionHandleSemPost(void)
{
    return 0;
}
