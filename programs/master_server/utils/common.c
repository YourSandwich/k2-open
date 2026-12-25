/* Pictures of the cameras through the programs ai_capture and ffmpeg, and the model numbers of the CFS. GPLv3. */
#include "common.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "FileManager.h"
#include "SystemCmd.h"
#include "file_utils.h"
#include "logc.h"

static char captureOutput[512];
static char picturePath[128];
static char pictureName[128];

static char *AICaptureThenEncodeInJPEG(int camera, const char *name, const char *path)
{
    char cmd[512] = {0};
    char bitmap[256] = {0};

    snprintf(bitmap, sizeof(bitmap), "%s/%s%s", FileManagerGetAiImageCapturePath(), name, ".bmp");
    snprintf(cmd, sizeof(cmd), "ai_capture %d %s%s", camera, name, ".bmp");
    if (!SystemCmdGetOutput(cmd, captureOutput, sizeof(captureOutput))) {
        logcImpl(2, "utils/common.c:37", "%s ai_capture failed! res = %s\n", __func__, captureOutput);
        return NULL;
    }
    logcImpl(1, "utils/common.c:40", "%s capture cmd =%s, res = %s\n", __func__, cmd, captureOutput);
    snprintf(cmd, sizeof(cmd), "ffmpeg -y -i '%s' '%s'", bitmap, path);
    logcImpl(1, "utils/common.c:43", "ffmpeg cmd = %s\n", cmd);
    if (!SystemCmdGetOutput(cmd, captureOutput, sizeof(captureOutput))) {
        logcImpl(2, "utils/common.c:45", "%s ffmpeg encoding failed! res = %s\n", __func__, captureOutput);
        remove(bitmap);
        return captureOutput;
    }
    remove(bitmap);
    return NULL;
}

const char *CfsTypeToModel(const char *type)
{
    const char *model;
    if (strcmp(type, "CFS") == 0)
        model = "MF003";
    else if (strcmp(type, "CFS-lite") == 0)
        model = "MF040";
    else if (strcmp(type, "CFS-mini") == 0)
        model = "MF046";
    else if (strcmp(type, "CFS-Pro") == 0)
        model = "MF042";
    else
        model = "";
    return model;
}

char *CaptureCamera(int camera, const char *name, const char *path)
{
    if (camera < 0 || name == NULL || path == NULL)
        return " INVALID PARAMETER";
    return AICaptureThenEncodeInJPEG(camera, name, path);
}

/* 0x1ad6f4 */
unsigned long long CommonNowMs(void)
{
    struct timespec now;

    clock_gettime(CLOCK_REALTIME, &now);
    return now.tv_sec * 1000LL + now.tv_nsec / 1000000ULL;
}

char *CommonCameraCapture(int camera, const char *name, const char *prefix, const char *folder)
{
    const char *error;

    if (camera < 0 || name == NULL)
        return NULL;
    if (prefix == NULL || folder == NULL)
        return NULL;
    snprintf(pictureName, sizeof(pictureName), "%s_%llu.jpg", prefix, CommonNowMs());
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation" /* stock leaves room for 128, not for a folder and a full name */
    snprintf(picturePath, sizeof(picturePath), "%s/%s", folder, pictureName);
#pragma GCC diagnostic pop
    error = CaptureCamera(camera, name, picturePath);
    if (error != NULL) {
        logcImpl(2, "utils/common.c:75", "capture or encoding failed! res = %s\n", error);
        return NULL;
    }
    delete_files_with_prefix(folder, prefix, pictureName);
    return picturePath;
}
