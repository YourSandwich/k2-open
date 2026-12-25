// Creality's commands for the cameras with an Ingenic T31, over the UVC extension unit of the video node.
// Matches stock cam_util 1.1.8.0, 0x19230-0x19fbf. The file's name in stock is not known.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "t31_camera.h"

#include <fcntl.h>
#include <linux/usb/video.h>
#include <linux/uvcvideo.h>
#include <linux/videodev2.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

static T31Device devices[] = {
    {.unit = 3,
     .versionSelector = 12,
     .modelCount = 1,
     .models = {"JHTG-66K1"},
     .versionSize = 60,
     .modelOffset = 15,
     .modelLength = 9},
    {.unit = 6,
     .versionSelector = 15,
     .lightSelector = 16,
     .lightSize = 60,
     .modelCount = 1,
     .models = {"CCX2F4194"},
     .versionSize = 60,
     .modelOffset = 15,
     .modelLength = 9},
    {.unit = 6,
     .versionSelector = 15,
     .lightSelector = 16,
     .lightSize = 60,
     .modelCount = 1,
     .models = {"CCX1F4297"},
     .versionSize = 60,
     .modelOffset = 15,
     .modelLength = 9,
     .otaSelector = 13,
     .otaSize = 60},
    {.unit = 6,
     .versionSelector = 15,
     .lightSelector = 16,
     .lightSize = 60,
     .modelCount = 1,
     .models = {"CCX2F3298"},
     .versionSize = 60,
     .modelOffset = 15,
     .modelLength = 9,
     .otaSelector = 13,
     .otaSize = 60},
    {.unit = 6,
     .versionSelector = 15,
     .lightSelector = 16,
     .lightSize = 60,
     .modelCount = 1,
     .models = {"CCX1F4307"},
     .versionSize = 60,
     .modelOffset = 15,
     .modelLength = 9,
     .cutSelector = 2,
     .cutSize = 8,
     .bitrateSelector = 1,
     .bitrateSize = 4,
     .otaSelector = 13,
     .otaSize = 60},
    {.unit = 6,
     .versionSelector = 15,
     .lightSize = 60,
     .modelCount = 1,
     .models = {"CCX1F4013"},
     .versionSize = 60,
     .modelOffset = 15,
     .modelLength = 9,
     .cutSelector = 2,
     .cutSize = 8,
     .bitrateSelector = 1,
     .bitrateSize = 4,
     .otaSelector = 13,
     .otaSize = 60},
    {.unit = 6,
     .versionSelector = 15,
     .lightSize = 60,
     .modelCount = 1,
     .models = {"CCX2F4013"},
     .versionSize = 60,
     .modelOffset = 15,
     .modelLength = 9,
     .cutSelector = 2,
     .cutSize = 8,
     .bitrateSelector = 1,
     .bitrateSize = 4,
     .otaSelector = 13,
     .otaSize = 60},
    {.unit = 6,
     .versionSelector = 15,
     .lightSize = 60,
     .modelCount = 1,
     .models = {"CCX2F3299"},
     .versionSize = 60,
     .modelOffset = 15,
     .modelLength = 9},
    {.unit = 6,
     .versionSelector = 15,
     .lightControl = V4L2_CID_BACKLIGHT_COMPENSATION,
     .modelCount = 1,
     .models = {"CCX1F5104"},
     .versionSize = 60,
     .modelOffset = 15,
     .modelLength = 9},
    {.unit = 6,
     .versionSelector = 15,
     .lightSelector = 16,
     .lightSize = 60,
     .lightHasLevels = 1,
     .modelCount = 1,
     .models = {"CCX2F5736"},
     .versionSize = 60,
     .modelOffset = 15,
     .modelLength = 9},
    {.unit = 3,
     .versionSelector = 15,
     .lightSelector = 16,
     .lightSize = 2,
     .lightHasLevels = 1,
     .modelCount = 1,
     .models = {"CCXVF5666-V1"},
     .versionSize = 25,
     .modelLength = 12},
    {.unit = 3,
     .versionSelector = 15,
     .lightSelector = 16,
     .lightSize = 2,
     .lightHasLevels = 1,
     .modelCount = 1,
     .models = {"CCXVF6006-V1"},
     .versionSize = 25,
     .modelLength = 12},
    {.unit = 3, .versionSelector = 23, .modelCount = 1, .models = {"STsmart"}, .versionSize = 11, .modelLength = 7},
    {.unit = 3,
     .versionSelector = 23,
     .modelCount = 2,
     .models = {"STD-9613V2", "STD-9613V3"},
     .versionSize = 32,
     .modelLength = 10},
    {.unit = 3,
     .versionSelector = 23,
     .modelCount = 1,
     .models = {"STD-7063V1"},
     .versionSize = 32,
     .modelLength = 10,
     .cutSelector = 25,
     .cutSize = 11},
    {.unit = 5,
     .versionSelector = 23,
     .modelCount = 2,
     .models = {"STD-8062V0", "STD-9703V0"},
     .versionSize = 60,
     .modelLength = 10},
    {.unit = 3,
     .versionSelector = 23,
     .lightSelector = 24,
     .lightSize = 11,
     .modelCount = 5,
     .models = {"STD-7021V1", "STD-8171V1", "STD-8171V2", "STD-8171V3", "STD-7075V0"},
     .versionSize = 32,
     .modelLength = 10},
    {.unit = 3,
     .versionSelector = 23,
     .lightSelector = 24,
     .lightSize = 11,
     .modelCount = 2,
     .models = {"STD-8126V1", "STD-8126V2"},
     .versionSize = 32,
     .modelLength = 10,
     .cutSelector = 25,
     .cutSize = 11},
    {.unit = 3,
     .versionSelector = 23,
     .modelCount = 3,
     .models = {"STD-6004V0", "STD-6013V0"},
     .versionSize = 32,
     .modelLength = 10},
    {.unit = 3,
     .versionSelector = 23,
     .lightSelector = 24,
     .lightSize = 32,
     .modelCount = 1,
     .models = {"STD-7052V0"},
     .versionSize = 23,
     .modelLength = 10},
    {.unit = 3,
     .versionSelector = 23,
     .lightSelector = 24,
     .lightSize = 1,
     .lightHasLevels = 1,
     .modelCount = 1,
     .models = {"STD-2176V0"},
     .versionSize = 32,
     .modelLength = 10},
    {.unit = 4,
     .versionSelector = 15,
     .lightSelector = 16,
     .lightSize = 60,
     .modelCount = 1,
     .models = {"C400100"},
     .versionSize = 20,
     .modelLength = 7},
    {.unit = 3,
     .versionSelector = 15,
     .lightSelector = 16,
     .lightSize = 1,
     .lightHasLevels = 1,
     .modelCount = 1,
     .models = {"A179-VGA-ZC"},
     .versionSize = 21,
     .modelLength = 11},
};

static int get_unit(int fd, unsigned char unit, unsigned char selector, unsigned short size, unsigned char *data)
{
    int ret = 0;
    struct uvc_xu_control_query query = {
        .unit = unit,
        .selector = selector,
        .query = UVC_GET_CUR,
        .size = size,
        .data = data,
    };
    ret = ioctl(fd, UVCIOC_CTRL_QUERY, &query);
    return ret;
}

static int set_control(int fd, unsigned long long id, unsigned char value)
{
    struct v4l2_ext_control control = {0};
    control.id = id;
    control.value = value;
    struct v4l2_ext_controls controls = {0};
    controls.ctrl_class = V4L2_CTRL_CLASS_USER;
    controls.count = 1;
    controls.controls = &control;
    return ioctl(fd, VIDIOC_S_EXT_CTRLS, &controls);
}

static int get_control(int fd, unsigned long long id, void *value)
{
    struct v4l2_control control = {0};
    control.id = id;
    if (ioctl(fd, VIDIOC_G_CTRL, &control) < 0) {
        return -1;
    }
    int *result = value;
    *result = control.value;
    return 0;
}

static int set_unit(int fd, unsigned char unit, unsigned char selector, unsigned short size, unsigned char *data)
{
    int ret = 0;
    struct uvc_xu_control_query query = {
        .unit = unit,
        .selector = selector,
        .query = UVC_SET_CUR,
        .size = size,
        .data = data,
    };
    ret = ioctl(fd, UVCIOC_CTRL_QUERY, &query);
    return ret;
}

int T31_FindDevice(char *path, int *found, T31Device **device, char *version, int size)
{
    int ret = 1;
    int fd = open(path, O_RDWR | O_NONBLOCK);
    if (fd < 0) {
        return 0;
    }
    for (unsigned int i = 0; i < sizeof(devices) / sizeof(devices[0]); i++) {
        memset(version, 0, size);
        int result = get_unit(fd, devices[i].unit, devices[i].versionSelector, devices[i].versionSize,
                              (unsigned char *)version);
        if (result < 0) {
            ret = 0;
            continue;
        }
        for (unsigned char j = 0; j < devices[i].modelCount; j++) {
            if (strncmp(version + devices[i].modelOffset, devices[i].models[j], devices[i].modelLength) == 0) {
                ret = 1;
                *found = 1;
                *device = &devices[i];
                (*device)->models[0] = devices[i].models[j];
                close(fd);
                return ret;
            }
        }
    }
    close(fd);
    return ret;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wreturn-type" // without a unit, selector or size it returns what printf left in r0
static unsigned char *T31_GetGeneralCmdData(char *path, unsigned char unit, unsigned char selector, unsigned char size)
{
    int value = -1;
    if (unit == 0 || selector == 0 || size == 0) {
        printf("%s: %d, invaild input param\r\n", __func__, 416);
    } else {
        unsigned char *data = calloc(size, 1);
        if (data == NULL) {
            return NULL;
        }
        int fd = open(path, O_RDWR | O_NONBLOCK);
        if (fd < 0) {
            free(data);
            return NULL;
        }
        int result = get_unit(fd, unit, selector, size, data);
        if (result >= 0) {
            for (int i = 0; i < size; i++) {
            }
            memcpy(&value, data, sizeof(value));
        }
        close(fd);
        return data;
    }
}
#pragma GCC diagnostic pop

static int T31_SetGeneralCmdData(char *path, unsigned char unit, unsigned char selector, unsigned char size,
                                 void *value)
{
    int ret = 1;
    size_t length = size;
    if (unit == 0 || selector == 0 || size == 0) {
        printf("%s: %d, invaild input param\r\n", __func__, 454);
        return 0;
    }
    unsigned char *data = calloc(size, 1);
    if (data == NULL) {
        return 0;
    }
    int fd = open(path, O_RDWR | O_NONBLOCK);
    if (fd < 0) {
        free(data);
        return 0;
    }
    memcpy(data, value, length);
    for (int i = 0; (size_t)i < length; i++) {
    }
    for (int i = 0; i < size; i++) {
    }
    int result = set_unit(fd, unit, selector, size, data);
    if (result < 0) {
        ret = 0;
    }
    free(data);
    close(fd);
    return ret;
}

int T31_GetLight(char *path, T31Device *device)
{
    int ret = -1;
    if (device == NULL) {
        return ret;
    }
    unsigned char *data = calloc(device->lightSize, 1);
    if (data == NULL) {
        return 0;
    }
    int fd = open(path, O_RDWR | O_NONBLOCK);
    if (fd < 0) {
        free(data);
        return ret;
    }
    int result;
    if (device->lightControl != 0) {
        result = get_control(fd, device->lightControl, data);
    } else {
        result = get_unit(fd, device->unit, device->lightSelector, device->lightSize, data);
    }
    if (result >= 0) {
        ret = *data;
    }
    free(data);
    close(fd);
    return ret;
}

int T31_SetLight(char *path, T31Device *device, int value)
{
    int ret = 1;
    if (device == NULL) {
        return 0;
    }
    unsigned char *data = calloc(device->lightSize, 1);
    if (data == NULL) {
        return 0;
    }
    int fd = open(path, O_RDWR | O_NONBLOCK);
    if (fd < 0) {
        free(data);
        return 0;
    }
    *data = value;
    int result;
    if (device->lightControl != 0) {
        result = set_control(fd, device->lightControl, *data);
    } else {
        result = set_unit(fd, device->unit, device->lightSelector, device->lightSize, data);
    }
    if (result < 0) {
        ret = 0;
    }
    free(data);
    close(fd);
    return ret;
}

int T31_GetVideoStreamBitrate(char *path, T31Device *device)
{
    if (device->bitrateSelector == 0 || device->bitrateSize == 0) {
        printf("%s: model %s is not support bitrate param\r\n", __func__, (char *)device->models);
        return -1;
    }
    unsigned char *data = T31_GetGeneralCmdData(path, device->unit, device->bitrateSelector, device->bitrateSize);
    if (data == NULL) {
        fprintf(stderr, "%s: recv pointe is NULL\n", __func__);
        return -1;
    }
    int ret = *(int *)data;
    free(data);
    return ret;
}

int T31_SetVideoStreamBitrate(char *path, T31Device *device, int bitrate)
{
    if (device->bitrateSelector == 0 || device->bitrateSize == 0) {
        printf("%s: model %s is not support bitrate param\r\n", __func__, (char *)device->models);
        return 0;
    }
    return T31_SetGeneralCmdData(path, device->unit, device->bitrateSelector, device->bitrateSize, &bitrate);
}

int T31_GetGraphicCutParam(char *path, T31Device *device, T31GraphicCut *cut)
{
    if (device->cutSelector == 0 || device->cutSize == 0) {
        printf("%s: model %s is not support graphic cut param\r\n", __func__, (char *)device->models);
        return -1;
    }
    unsigned char *data = T31_GetGeneralCmdData(path, device->unit, device->cutSelector, device->cutSize);
    if (data == NULL) {
        fprintf(stderr, "%s: recv pointe is NULL\n", __func__);
        return -1;
    }
    memcpy(cut, data, sizeof(*cut));
    free(data);
    return 0;
}

int T31_SetGraphicCutParam(char *path, T31Device *device, T31GraphicCut cut)
{
    if (device->cutSelector == 0 || device->cutSize == 0) {
        printf("%s: model %s is not support graphic cut param\r\n", __func__, (char *)device->models);
        return -1;
    }
    return T31_SetGeneralCmdData(path, device->unit, device->cutSelector, device->cutSize, &cut);
}

int T31_SetStartHidOta(char *path, T31Device *device, unsigned short value)
{
    if (device->otaSelector == 0 || device->otaSize == 0) {
        printf("%s: model %s is not support hid ota\r\n", __func__, (char *)device->models);
        return 0;
    }
    return T31_SetGeneralCmdData(path, device->unit, device->otaSelector, device->otaSize, &value);
}
