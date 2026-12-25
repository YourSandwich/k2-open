/* What other parts ask master-server 1.1.8.0's utils/common.c, by stock entry. Names are ours (stock is stripped). GPLv3. */
#ifndef COMMON_H
#define COMMON_H

#ifdef __cplusplus
extern "C" {
#endif

const char *CfsTypeToModel(const char *type); /* 0x1ad62c: "CFS" is "MF003"; "" for an unknown one */
/* One picture of a camera, as name.bmp and then as the jpg at path: NULL, or the text of what failed. */
char *CaptureCamera(int camera, const char *name, const char *path); /* 0x1ad6cc */
/* 0x1ad730: a picture as <folder>/<prefix>_<ms>.jpg, the older ones with that prefix removed: its path, or NULL */
char *CommonCameraCapture(int camera, const char *name, const char *prefix, const char *folder);

#ifdef __cplusplus
}
#endif

#endif
