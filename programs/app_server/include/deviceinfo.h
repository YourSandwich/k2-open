/* Information/deviceinfo.cpp of stock 1.1.8.0's app-server: temperatures, fans, position and network as the cloud sees them. GPLv3. */
#ifndef DEVICEINFO_H
#define DEVICEINFO_H

#include "MsgFrame.h"
#include "ShareStatePicture.h"

int GetFilamentWeight(int length); /* mm to 0.1 g */
void RegisterDeviceInfo();
void UpdateDeviceState(DeviceState state);
void UpdateUpdataPara(UpdataPara para);
char *GetUdiskPath();
char *GetSdPath();
int GetAutoLeveling();
int GetError();
int GetDeviceState();
void SetChatteringOpt(int state);
void SetAutoLeveling(int state);
void HandleNetworks(MsgFrame *msg);

#endif
