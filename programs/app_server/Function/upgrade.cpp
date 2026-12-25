/* Function/upgrade.cpp of stock 1.1.8.0's app-server, 0x253d8-0x28538: asks the cloud for new firmware once a day or when the
 * screen asks, loads it and hands it to master-server, which writes it. GPLv3. */
#include "upgrade.h"

#include <string.h>
#include <time.h>
#include <unistd.h>

#include <functional>
#include <iostream>
#include <string>
#include <thread>

/* The order of the includes is stock's: the constants and the inline functions of the headers lie in it. */
#include "ServerMessage.h"
#include "multiColor.h"
#include "Function/darkUpgrade.h"
#include "FileManager.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "crealityCloud.h"
#include "logc.h"
#include "systemconfig.h"

#define DAY 86400 /* s */
#define MOST_INFOS 8

static unsigned long long GetUptime()
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec;
}

/* the numbers of UpgradeInfo's state */
enum UpgradeState {
    UPGRADE_NONE,
    UPGRADE_LOADED,
    UPGRADE_LOADING,
    UPGRADE_LOAD_FAILED,
    UPGRADE_DONE = 7,
    UPGRADE_RUNNING,
    UPGRADE_FAILED,
    UPGRADE_LOAD_STOPPED,
    UPGRADE_WAITING
};

static darkUpgrade upgradeTask;
static int lastCheck;

static void timedCheckUpgrade()
{
    lastCheck = GetUptime();
    std::thread worker([] {
        while (true) {
            if (GetUptime() - lastCheck > DAY) {
                lastCheck = GetUptime();
                UpgradeInfo infos[MOST_INFOS];
                UpgradeInfo *list[MOST_INFOS];
                for (int i = 0; i < MOST_INFOS; i++) {
                    list[i] = &infos[i];
                }
                int count = 0;
                UpgradeInfo *info = list[count++];
                upgrade_info__init(info);
                info->devicetype = 0;
                UpgradeInfoList question = UPGRADE_INFO_LIST__INIT;
                question.n_ota = count;
                question.ota = list;
                unsigned char packed[MSG_FRAME_DATA] = {0};
                size_t len = upgrade_info_list__pack(&question, packed);
                MsgFrame frame;
                memcpy(frame.data, packed, len < MSG_FRAME_DATA ? len : MSG_FRAME_DATA);
                frame.len = len;
                logcImpl(1, "Function/upgrade.cpp:40", "now timed check upgrade %d", lastCheck);
                HandleUpgradeCheck(&frame, false);
            }
            logcImpl(1, "Function/upgrade.cpp:43", "now timed check upgrade run");
            sleep(3600);
        }
    });
    worker.detach();
}

void Upgrade_Init()
{
    crealitycloud_registorattr(ATTR_STATE, "upgradeStatus", 0, 0);
    crealitycloud_registorcmd(
        CMD_GET, "isOtaForce",
        [](int, json_object *, void *) {
            int ret = 1;
            if (!upgradeTask.isForce() || upgradeTask.getFailNum() > 2) {
                ret = 0;
            }
            logcImpl(1, "Function/upgrade.cpp:56", "isOtaForce cmd ret %d", ret);
            return ret;
        },
        NULL);
    timedCheckUpgrade();
}

void HandleUpgradeCheck(MsgFrame *msg, bool all)
{
    bool found = false;
    UpgradeInfoList *question = upgrade_info_list__unpack(NULL, msg->len, msg->data);
    if (question == NULL) {
        logcImpl(2, "Function/upgrade.cpp:67", "unpack failed");
        return;
    }
    NewImageInfo images[question->n_ota];
    UpgradeInfo infos[question->n_ota];
    UpgradeInfo *list[question->n_ota];
    for (size_t i = 0; i < question->n_ota; i++) {
        list[i] = &infos[i];
    }
    for (size_t i = 0; i < question->n_ota; i++) {
        UpgradeInfo *asked = question->ota[i];
        if (asked == NULL) {
            continue;
        }
        logcImpl(1, "Function/upgrade.cpp:83", "devicetype = %d", asked->devicetype);
        NewImageInfo *image = &images[i];
        UpgradeInfo *info = list[i];
        upgrade_info__init(info);
        info->devicetype = asked->devicetype;
        UpgradeTarget_t target = (UpgradeTarget_t)asked->devicetype;
        if (asked->devicetype == 4 || asked->devicetype == 5 || asked->devicetype == 6 || asked->devicetype == 7) {
            target = UPGRADE_TARGET_CFS;
            image->name = "cfs";
            image->version = GetBoxVersion(asked->devicetype);
            logcImpl(1, "Function/upgrade.cpp:101", "box %d version = %s", asked->devicetype, image->version.c_str());
        }
        if (crealitycloud_check_upgrade(image, target)) {
            info->has_version = 1;
            info->version.data = (uint8_t *)image->version.c_str();
            info->version.len = image->version.length();
            info->has_name = 1;
            info->name.data = (uint8_t *)image->name.c_str();
            info->name.len = image->name.length();
            info->has_size = 1;
            info->size = image->size;
            info->has_url = 1;
            info->url.data = (uint8_t *)image->url.c_str();
            info->url.len = image->url.length();
            info->has_force = 1;
            info->force = image->force;
            info->has_manual = 1;
            info->manual.data = (uint8_t *)image->manual.c_str();
            info->manual.len = image->manual.length();
            logcImpl(1, "Function/upgrade.cpp:122", "check upgrade type:%d, force:%d ,url :%s", asked->devicetype, asked->force,
                     image->url.c_str());
            DarkUpgradeItem item(image->url, image->force, image->version, (UpgradeTarget_t)asked->devicetype);
            upgradeTask.add(item);
            found = true;
        }
    }
    if (all || found) {
        UpgradeInfoList answer = UPGRADE_INFO_LIST__INIT;
        answer.n_ota = question->n_ota;
        answer.ota = list;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1115, upgrade_info_list, &answer);
        SendToManager(&frame, size);
    }
    upgrade_info_list__free_unpacked(question, NULL);
}

static int UpdateUpgradeState(UpgradeState state, int progress, UpgradeTarget_t type)
{
    logcImpl(1, "Function/upgrade.cpp:145", "app upgrade state :%d,progress = %d", state, progress);
    if (state == UPGRADE_LOADING || state == UPGRADE_LOADED || state == UPGRADE_LOAD_FAILED) {
        crealitycloud_updateattr(ATTR_TELEMETRY, "dProgress", &progress);
    }
    int value;
    switch (state) {
    case UPGRADE_LOADING:
        value = 1;
        break;
    case UPGRADE_RUNNING:
        value = 2;
        break;
    case UPGRADE_LOAD_FAILED:
        value = 3;
        break;
    case UPGRADE_LOADED:
        value = 2;
        break;
    case UPGRADE_WAITING:
        value = 2;
        break;
    case UPGRADE_FAILED:
        value = 3;
        if (type == 0) {
            upgradeTask.setDark(false);
            upgradeTask.addFail();
        }
        StartDarkUpgrade();
        break;
    case UPGRADE_DONE:
        value = 4;
        upgradeTask.remove(type);
        if (type != 0) {
            StartDarkUpgrade();
        }
        break;
    default:
        value = 0;
        break;
    }
    crealitycloud_updateattr(ATTR_STATE, "upgradeStatus", &value);
    return 0;
}

static void StartInstall(UpgradeTarget_t type, std::string file)
{
    UpgradeInfo infos[MOST_INFOS] = {};
    UpgradeInfo *list[MOST_INFOS];
    for (int i = 0; i < MOST_INFOS; i++) {
        list[i] = &infos[i];
    }
    int count = 0;
    UpgradeInfo *info = list[count++];
    upgrade_info__init(info);
    info->devicetype = type;
    info->has_imagepath = 1;
    info->imagepath.data = (uint8_t *)file.c_str();
    info->imagepath.len = file.length();
    info->has_url = 1;
    info->url.data = (uint8_t *)file.c_str();
    info->url.len = file.length();
    if (type == 0) {
        info->has_force = 1;
        info->force = upgradeTask.isForce();
    }
    if (type == 0 && upgradeTask.isDark()) {
        info->has_dark = 1;
        info->dark = 1;
    }
    logcImpl(1, "Function/upgrade.cpp:216", "upgrade start install filename = %s", file.c_str());
    UpgradeInfoList order = UPGRADE_INFO_LIST__INIT;
    order.n_local = count;
    order.local = list;
    MSG_FRAME_PACK(MSG_ORIGIN_UPGRADE, 1005, upgrade_info_list, &order);
    SendToManager(&frame, size);
}

static int OnDownloadState(CloudDownloadState_t state, int progress, UpgradeTarget_t target, const std::string &file)
{
    UpgradeState value;
    switch (state) {
    case CLOUD_DOWNLOAD_RUNNING:
        value = UPGRADE_LOADING;
        break;
    case CLOUD_DOWNLOAD_STOPPED:
        value = UPGRADE_LOAD_STOPPED;
        break;
    case CLOUD_DOWNLOAD_FAILED:
        value = UPGRADE_LOAD_FAILED;
        if (target == UPGRADE_TARGET_SYSTEM) {
            upgradeTask.setDark(false);
            upgradeTask.addFail();
        }
        StartDarkUpgrade();
        break;
    case CLOUD_DOWNLOAD_DONE:
        value = UPGRADE_LOADED;
        StartInstall(target, file);
        break;
    default:
        value = UPGRADE_NONE;
        break;
    }
    UpdateUpgradeState(value, progress, target);
    UpgradeInfo infos[MOST_INFOS] = {};
    UpgradeInfo *list[MOST_INFOS];
    for (int i = 0; i < MOST_INFOS; i++) {
        list[i] = &infos[i];
    }
    int count = 0;
    UpgradeInfo *info = list[count++];
    upgrade_info__init(info);
    info->devicetype = target;
    info->has_state = 1;
    info->state = value;
    info->has_progress = 1;
    info->progress = progress;
    if (target == UPGRADE_TARGET_SYSTEM) {
        info->has_force = 1;
        info->force = upgradeTask.isForce();
    }
    UpgradeInfoList report = UPGRADE_INFO_LIST__INIT;
    report.n_ota = count;
    report.ota = list;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1001, upgrade_info_list, &report);
    SendToManager(&frame, size);
    return 0;
}

void HandleUpgradeStart(MsgFrame *msg)
{
    UpgradeInfoList *order = upgrade_info_list__unpack(NULL, msg->len, msg->data);
    if (order == NULL) {
        logcImpl(2, "Function/upgrade.cpp:293", "unpack failed");
        return;
    }
    std::string folder = FileManagerGetUpgradePath();
    NewImageInfo image;
    image.force = false;
    image.size = 0;
    logcImpl(1, "Function/upgrade.cpp:301", "start dowmload firmware %d,path : %s", order->ota ? 1 : 0, folder.c_str());
    for (size_t i = 0; i < order->n_ota; i++) {
        UpgradeInfo *info = order->ota[i];
        if (info == NULL) {
            continue;
        }
        logcImpl(1, "Function/upgrade.cpp:308", "devicetype = %d", info->devicetype);
        if (info->has_url) {
            image.url = std::string((char *)info->url.data, info->url.len);
            logcImpl(1, "Function/upgrade.cpp:312", "start dowmload firmware url : %s", image.url.c_str());
            crealitycloud_start_upgrade(folder, image, (UpgradeTarget_t)info->devicetype, OnDownloadState);
        } else {
            logcImpl(2, "Function/upgrade.cpp:315", "no dowmload firmware url");
        }
        break;
    }
    GeneralRes res = GENERAL_RES__INIT;
    res.result = 1;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1117, general_res, &res);
    SendToManager(&frame, size);
    upgrade_info_list__free_unpacked(order, NULL);
}

/* Nothing calls it. The order of the library's functions in stock's program shows that its source hands a text on like this here. */
static inline void AddVersion(std::vector<std::string> &versions, const std::string &version)
{
    versions.emplace_back(version);
}

void HandleUpgradeStop(MsgFrame *)
{
    logcImpl(1, "Function/upgrade.cpp:332", "stop dowmload firmware");
    crealitycloud_stop_upgrade();
    GeneralRes res = GENERAL_RES__INIT;
    res.result = 1;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1119, general_res, &res);
    SendToManager(&frame, size);
}

void HandleUpgradeState(MsgFrame *msg)
{
    UpgradeInfoList *report = upgrade_info_list__unpack(NULL, msg->len, msg->data);
    if (report == NULL) {
        logcImpl(2, "Function/upgrade.cpp:347", "unpack failed");
        return;
    }
    size_t count = 0;
    UpgradeInfo **list = NULL;
    if (report->ota) {
        count = report->n_ota;
        list = report->ota;
    } else if (report->local) {
        count = report->n_local;
        list = report->local;
    }
    if (list && count) {
        for (size_t i = 0; i < count; i++) {
            UpgradeInfo *info = list[i];
            if (info) {
                logcImpl(1, "Function/upgrade.cpp:370", "devicetype = %d", info->devicetype);
                logcImpl(1, "Function/upgrade.cpp:372", "get upgrade state %d, progress = %d", info->state, info->progress);
                UpdateUpgradeState((UpgradeState)info->state, info->progress,
                                   (UpgradeTarget_t)info->devicetype);
            } else {
                continue;
            }
        }
    }
    upgrade_info_list__free_unpacked(report, NULL);
}

void HandleUpgradeReboot(MsgFrame *msg)
{
    UpgradeRebootSync *reboot = upgrade_reboot_sync__unpack(NULL, msg->len, msg->data);
    if (reboot == NULL) {
        logcImpl(2, "Function/upgrade.cpp:384", "unpack failed\n");
        return;
    }
    std::string newVersion = GetSystemVersion();
    std::string oldVersion((char *)reboot->oldversion.data, reboot->oldversion.len);
    int state = reboot->state;
    logcImpl(1, "Function/upgrade.cpp:390", "state = %d, oldVer = %s , newVer = %s\n", state, oldVersion.c_str(),
             newVersion.c_str());
    if (state == 0) {
        return;
    }
    int newer = SystemCmdVersionNewer(newVersion.c_str(), oldVersion.c_str());
    int value = 0;
    if (newer == 0) {
        value = 4;
    } else {
        value = 6;
    }
    crealitycloud_updateattr(ATTR_STATE, "upgradeStatus", &value);
    upgrade_reboot_sync__free_unpacked(reboot, NULL);
}

int AppUpgradeCmd(const std::string &url, bool start, const std::string &version, int force)
{
    int ret = 0;
    logcImpl(1, "Function/upgrade.cpp:410", "app upgrade cmd isstart %d, url = %s, version = %s, force = %d", start, url.c_str(),
             version.c_str(), force);
    if (start) {
        UpgradeTarget_t target = UPGRADE_TARGET_CFS;
        if (url.find("img") != std::string::npos) {
            target = UPGRADE_TARGET_SYSTEM;
        }
        NewImageInfo image;
        image.url = url;
        image.force = force;
        image.size = 0;
        std::string folder = FileManagerGetUpgradePath();
        ret = crealitycloud_start_upgrade(folder, image, target, OnDownloadState);
    } else {
        ret = crealitycloud_stop_upgrade();
    }
    return ret;
}

void StartDarkUpgrade()
{
    if (GetDarkUpgradeSw()) {
        upgradeTask.start();
    }
}

void StopDarkUpgrade()
{
    upgradeTask.stop();
}

/* Whether the cloud may install version: nothing older than what the model was sold with. */
bool CheckVersion(const std::string &version)
{
    std::string base;
    std::string now = GetSystemVersion();
    std::string st = GetStVersion();
    if (now == version) {
        return false;
    }
    switch (GetModel()) {
    case 1003:
        if (strcmp(st.c_str(), "1") == 0) {
            base = "1.3.3.20";
        } else {
            base = "1.3.1.19";
        }
        break;
    case 1007:
        base = "1.3.2.22";
        break;
    case 1004:
        if (strcmp(st.c_str(), "1") == 0) {
            base = "1.3.3.5";
        } else {
            base = "1.3.1.19";
        }
        break;
    case 1008:
        base = "1.3.2.20";
        break;
    case 1009:
        base = "1.3.2.21";
        break;
    case 1010:
        base = "1.3.3.80";
        break;
    case 1011:
        base = "1.3.3.30";
        break;
    case 1012:
        base = "1.3.3.40";
        break;
    case 1013:
        base = "1.1.5.0";
        break;
    case 1014:
        if (strcmp(GetModelName().c_str(), "GS-04") == 0) {
            base = "1.1.6.0";
        } else {
            base = "1.1.4.0";
        }
        break;
    case 1015:
        if (strcmp(GetModelName().c_str(), "Z2") == 0) {
            base = "1.1.6.0";
        } else {
            base = "1.1.4.0";
        }
        break;
    case 1016:
        base = "1.1.2.10";
        break;
    case 1017:
        base = "1.1.4.0";
        break;
    case 1018:
        base = "2.1.2.0";
        break;
    }
    bool ret = false;
    if (base.size() > 0) {
        if (SystemCmdVersionNewer(version.c_str(), base.c_str()) == 0) {
            ret = true;
        }
    }
    logcImpl(1, "Function/upgrade.cpp:487", "checkversion %s, baseversion %s, ret %d", version.c_str(), base.c_str(), ret);
    return ret;
}
