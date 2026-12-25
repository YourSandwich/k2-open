// src/cloudInfo/cloudParam.cpp of stock libcrealitycloud.so 1.1.8.0, 0x1b130-0x1b550. The file's name is a guess.
#include "internal/cloudParam.hpp"

#include <iostream>

#include "stock_data.h"

std::shared_ptr<cloudParam> cloudParam::m_instance(new cloudParam);

cloudParam::cloudParam()
{
    language = CLOUD_LANG_0;
    brand = "creality";
    platform = "10";
    vendor = "creality";
    productName = "creality_model";
    deviceType = 9;
    iotType = 2;
    productSecret = PRODUCT_SECRET;
}

void cloudParam::set_logpath(std::string &path)
{
    logPath = path;
}

void cloudParam::set_filepath(std::string &path)
{
    filePath = path;
}

void cloudParam::set_deviceinfo(std::string &sn, std::string &mac, std::string &model, std::string &productionSn)
{
    this->sn = sn;
    this->mac = mac;
    this->model = model;
    this->productionSn = productionSn;
}

void cloudParam::set_versioninfo(std::string &system, std::string &hardware, std::string &os)
{
    systemVersion = system;
    hardwareVersion = hardware;
    osVersion = os;
}

void cloudParam::set_language(CloudLang_t language)
{
    this->language = language;
}

void cloudParam::set_platforminfo(std::string &platform, unsigned short &deviceType, unsigned short &iotType)
{
    this->platform = platform;
    this->deviceType = deviceType;
    this->iotType = iotType;
}
