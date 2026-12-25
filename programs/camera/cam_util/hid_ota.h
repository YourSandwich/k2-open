// The camera's update without its video driver: over HID with the T31, over DFU with the others.
#ifndef HID_OTA_H
#define HID_OTA_H

#include "t31_camera.h"

int hid_ota_start(char *port, T31Device *device, char *file, int hasVideo);
void dfu_ota_start(char *port, T31Device *device, char *file);
int save_version(int wanted);
int remove_saved_version(int wanted);
int find_usb_device(const char *id); // "vid:pid" in hex: 1 HID, 2 DFU, 0 none, below 0 an error

int dfu_util_download(char *file); // Creality's addition to dfu-util, dfu_util.patch

#endif
