// The commands of the camera with an Ingenic T31, sent to the UVC extension unit of its video node.
// The T31_... names are those of stock's messages, the rest were chosen here.
#ifndef T31_CAMERA_H
#define T31_CAMERA_H

#include <stddef.h>

// One family of cameras. A selector of 0 means that the family does not know the command.
typedef struct {
    unsigned char unit;
    unsigned char versionSelector;
    unsigned char lightSelector;
    size_t lightSize;
    unsigned long long lightControl; // the V4L2 control of the light where the unit has no command for it
    unsigned char lightHasLevels;    // 0 to 100, otherwise 0 to 2
    unsigned char modelCount;
    char *models[10]; // T31_FindDevice moves the model it found to the front
    unsigned char versionSize;
    unsigned char modelOffset; // of the model's name in the version
    unsigned char modelLength;
    unsigned char cutSelector;
    unsigned char cutSize;
    unsigned char bitrateSelector;
    unsigned char bitrateSize;
    unsigned char otaSelector;
    unsigned char otaSize;
} T31Device;

typedef struct {
    unsigned short left;
    unsigned short top;
    unsigned short width;
    unsigned short height;
} T31GraphicCut;

int T31_FindDevice(char *path, int *found, T31Device **device, char *version, int size);
int T31_GetLight(char *path, T31Device *device);
int T31_SetLight(char *path, T31Device *device, int value);
int T31_GetVideoStreamBitrate(char *path, T31Device *device);
int T31_SetVideoStreamBitrate(char *path, T31Device *device, int bitrate);
int T31_GetGraphicCutParam(char *path, T31Device *device, T31GraphicCut *cut);
int T31_SetGraphicCutParam(char *path, T31Device *device, T31GraphicCut cut);
int T31_SetStartHidOta(char *path, T31Device *device, unsigned short value);

#endif
