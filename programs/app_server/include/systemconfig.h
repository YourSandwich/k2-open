/* Information/systemconfig.cpp of stock 1.1.8.0's app-server: the printer's settings as the cloud sees them. GPLv3. */
#ifndef SYSTEMCONFIG_H
#define SYSTEMCONFIG_H

#include <string>

#include "MsgFrame.h"
#include "ShareStatePicture.h"
#include "crealityCloud.h"

void RegisterSystemConfig();
int GetAgreePrivacy();
int GetEnableSelfTest();
int GetTotalTime();
int GetTotalWeight();
int GetLanguage();
CloudLang_t GetCloudLanguage();
std::string GetDeviceMac();
std::string GetHardwareVersion();
std::string GetOsVersion();
std::string GetProductionSn();
int GetModel();
std::string GetModelName();
std::string GetSystemVersion();
std::string GetStVersion();
CLOUD_SERVER_TYPE GetCloudServer();
std::string GetDeviceName();
std::string GetServerCode();
void SetCloudState(int state);
int GetCloudState();
int GetDarkUpgradeSw();
void UpdateSystemConfig(SystemConfig config);
void HandleAiControl(MsgFrame *msg);

#endif
