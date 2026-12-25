// Asks the cloud for a new firmware and downloads it.
#pragma once
#include <json-c/json.h>

#include <functional>
#include <memory>
#include <string>

#include "crealityCloud.h"
#include "internal/cloudDownload.hpp"

class cloudUpgrade {
public:
    cloudUpgrade();
    ~cloudUpgrade();
    static std::shared_ptr<cloudUpgrade> getInstance() { return m_instance; }
    bool CheckForUpgrade(NewImageInfo *info, UpgradeTarget_t target);
    int UserStartUpgrade(std::string &folder, NewImageInfo &info, UpgradeTarget_t target,
                         std::function<int(CloudDownloadState_t, int, UpgradeTarget_t, const std::string &)> callback);
    int UserCancelUpgrade();

    cloudDownload *download;
    UpgradeTarget_t target;
    std::string unused;
    std::function<int(CloudDownloadState_t, int, UpgradeTarget_t, const std::string &)> callback;

    static std::shared_ptr<cloudUpgrade> m_instance;

private:
    int FirmwareDownloadStateCb(int state, std::string path);
    int FirmwareDownloadProgressCb(int percent);
    bool CompareVersionInfo(json_object *result, std::string &version, NewImageInfo *info);
};
