// src/cloudManager/cloudUpgrade.cpp of stock libcrealitycloud.so 1.1.8.0, 0x2016c-0x21154.
#include "internal/util.hpp"  // first, for the order of the functions
#include "internal/cloudUpgrade.hpp"

#include <sys/stat.h>
#include <unistd.h>

#include <iostream>

#include "internal/JsonInter.hpp"
#include "internal/cloudParam.hpp"
#include "internal/commondProc.hpp"
#include "internal/httpServer.hpp"
#include "logc.h"

std::shared_ptr<cloudUpgrade> cloudUpgrade::m_instance(new cloudUpgrade);

cloudUpgrade::cloudUpgrade()
{
    download = NULL;
}

cloudUpgrade::~cloudUpgrade()
{
    UserCancelUpgrade();
}

bool cloudUpgrade::CompareVersionInfo(json_object *result, std::string &version, NewImageInfo *info)
{
    std::string newVersion = JsonInter::getstring(result, "versionNumber");
    bool isNewer = util::IsNewerVersion((char *)newVersion.c_str(), (char *)version.c_str());
    info->version = newVersion;
    info->name = JsonInter::getstring(result, "name");
    info->size = JsonInter::getint(result, "firmwareSize", 0);
    info->url = JsonInter::getstring(result, "downloadUrl");
    info->force = JsonInter::getbool(result, "isForce");
    json_object *description = JsonInter::getarray(result, "updateDescription");
    if (description) {
        for (size_t i = 0; i < json_object_array_length(description); i++) {
            json_object *line = json_object_array_get_idx(description, i);
            info->manual += line && json_object_is_type(line, json_type_string) ? std::string(json_object_get_string(line)) : std::string("");
        }
    }
    if ((isNewer & info->force) && info->url.find("img") != std::string::npos)
        commondProc::getInstance()->isForceUpgrade = true;
    logcImpl(1, "src/cloudManager/cloudUpgrade.cpp:45", "upgrade flag:%d,version:%s ,isForce:%d ,url:%s,manual:%s\n", isNewer,
             info->version.c_str(), info->force, info->url.c_str(), info->manual.c_str());
    return isNewer;
}

bool cloudUpgrade::CheckForUpgrade(NewImageInfo *info, UpgradeTarget_t target)
{
    bool isNewer = false;
    std::string answer;
    std::string model = cloudParam::getInstance()->model;
    std::string version = cloudParam::getInstance()->systemVersion;
    std::string hardware = cloudParam::getInstance()->hardwareVersion;
    std::string dn = cloudParam::getInstance()->sn;
    int type = 2;
    if (target == UPGRADE_TARGET_CFS) {
        version = info->version;
        hardware = "";
        model = info->name;
        type = 27;
    }
    httpServer http;
    answer = http.httpGetUpdateInfo(model, version, hardware, type, dn);
    logcImpl(1, "src/cloudManager/cloudUpgrade.cpp:76", "upgradeInfo:%s\n", answer.c_str());
    JsonInter root(json_tokener_parse(answer.c_str()));
    int code = JsonInter::getint(root.object, "code", -1);
    json_object *result = JsonInter::getobject(root.object, "result");
    if (code != 0 || !result) {
        logcImpl(2, "src/cloudManager/cloudUpgrade.cpp:86", "code or result fail\n");
        return isNewer;
    }
    isNewer = CompareVersionInfo(result, version, info);
    return isNewer;
}

int cloudUpgrade::FirmwareDownloadStateCb(int state, std::string path)
{
    if (callback)
        callback((CloudDownloadState_t)state, 0, target, path);
    if (state == CLOUD_DOWNLOAD_DONE || state == CLOUD_DOWNLOAD_FAILED || state == CLOUD_DOWNLOAD_STOPPED) {
        delete download;
        download = NULL;
    }
    return 0;
}

int cloudUpgrade::FirmwareDownloadProgressCb(int percent)
{
    if (callback)
        callback(CLOUD_DOWNLOAD_RUNNING, percent, target, "");
    return 0;
}

int cloudUpgrade::UserStartUpgrade(std::string &folder, NewImageInfo &info, UpgradeTarget_t target,
                                   std::function<int(CloudDownloadState_t, int, UpgradeTarget_t, const std::string &)> callback)
{
    cloudDownload *&running = download;  // the reference lets gcc read it before it saves the registers, as in stock
    if (running)
        return -1;
    if (access(folder.c_str(), F_OK) != 0)
        mkdir(folder.c_str(), 0700);
    this->target = target;
    this->callback = callback;
    download = new cloudDownload;
    if (this->callback)
        this->callback(CLOUD_DOWNLOAD_RUNNING, 0, this->target, "");
    cloudDownloadOptions_t options;
    options.url = info.url;
    options.path = folder;
    options.onState = [this](int state, std::string path) { return FirmwareDownloadStateCb(state, path); };
    options.onProgress = [this](int percent) { return FirmwareDownloadProgressCb(percent); };
    download->Start(options);
    return 0;
}

int cloudUpgrade::UserCancelUpgrade()
{
    if (!download)
        return -1;
    download->Stop();
    return 0;
}
