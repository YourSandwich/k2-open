// What the printer tells about itself: its folder, serial number, model and versions.
#pragma once
#include <memory>
#include <string>

#include "crealityCloud.h"

class cloudParam {
public:
    cloudParam();
    static std::shared_ptr<cloudParam> getInstance() { return m_instance; }
    void set_logpath(std::string &path);
    void set_filepath(std::string &path);
    void set_deviceinfo(std::string &sn, std::string &mac, std::string &model, std::string &productionSn);
    void set_versioninfo(std::string &system, std::string &hardware, std::string &os);
    void set_language(CloudLang_t language);
    void set_platforminfo(std::string &platform, unsigned short &deviceType, unsigned short &iotType);

    std::string logPath;
    std::string filePath;
    std::string sn;
    std::string mac;
    std::string model;
    CloudLang_t language;
    std::string brand;
    std::string platform;
    std::string vendor;
    std::string productName;
    unsigned short deviceType;
    unsigned short iotType;
    std::string productSecret;
    std::string systemVersion;
    std::string hardwareVersion;
    std::string osVersion;
    std::string productionSn;

    static std::shared_ptr<cloudParam> m_instance;
};
