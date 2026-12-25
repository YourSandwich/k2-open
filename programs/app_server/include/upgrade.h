/* Function/upgrade.cpp of stock 1.1.8.0's app-server: asks the cloud for new firmware and loads it. GPLv3. */
#ifndef UPGRADE_H
#define UPGRADE_H

#include <string>

#include "MsgFrame.h"

void Upgrade_Init();
void HandleUpgradeCheck(MsgFrame *msg, bool all);
void HandleUpgradeStart(MsgFrame *msg);
void HandleUpgradeStop(MsgFrame *msg);
void HandleUpgradeState(MsgFrame *msg);
void HandleUpgradeReboot(MsgFrame *msg);
int AppUpgradeCmd(const std::string &url, bool start, const std::string &version, int force);
void StartDarkUpgrade();
void StopDarkUpgrade();
bool CheckVersion(const std::string &version);

#endif
