/* Space on the user's storage, memory in use and the lists of gcode files: master-server 1.1.8.0's
 * ConfigFile/DiskInfo.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef DISKINFO_H
#define DISKINFO_H

#ifdef __cplusplus
extern "C" {
#endif

struct json_object;

typedef struct DiskUsage {
    unsigned int totalSize; /* MB */
    unsigned int freeSize;
    unsigned int usedSize;
    double usedPct; /* the used part, 0 to 1 */
} DiskUsage;

void DiskInfoInit(void);                                      /* 0x1a5b74 */
unsigned long long DiskInfoGetSize(const char *path);         /* 0x1a5b84: bytes, 0 when statfs fails */
unsigned long long DiskInfoGetUdiskSize(void);                /* 0x1a5bdc: MB, rounded up to the size a disk is sold with */
unsigned long long DiskInfoGetUsedSize(const char *path);     /* 0x1a5cdc: bytes */
unsigned long long DiskInfoGetFreeSize(const char *path);     /* 0x1a5d40: bytes */
unsigned long long DiskInfoGetFolderSize(const char *path);   /* 0x1a5d9c: bytes, folders in it included */
DiskUsage DiskInfoGetUserData(int model);                     /* 0x1a5ec0: the partition of the user's files */
DiskUsage DiskInfoGetMemory(void);                            /* 0x1a5f0c: MemTotal and MemAvailable */
/* 0x1a6040, and 0x1a61c0 under a lock: adds the gcode files in path and its folders to the array files */
struct json_object *DiskInfoListFolder(const char *path, struct json_object *files);
struct json_object *DiskInfoListFiles(const char *path, struct json_object *files);

/* 0x1a61f8: one folder of the saved file list, sorted: 1 name, 3 created, 5 type, 7 size, each one more for downwards.
 * path is the folder, root the whole list's, listPath the file with the list. NULL when something is wrong. */
struct json_object *DiskInfoGetSortedFolder(char *path, int sort, const char *root, const char *listPath);

#ifdef __cplusplus
}
#endif

#endif
