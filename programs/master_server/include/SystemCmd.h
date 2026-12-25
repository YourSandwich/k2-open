/* master-server 1.1.8.0's SystemCmd/SystemCmd.c as other files call it, by stock entry. Names are ours where stock
 * shows none (stock is stripped). GPLv3. */
#ifndef SYSTEMCMD_H
#define SYSTEMCMD_H

#include <semaphore.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

struct json_object;
struct ProtobufCMessage;

typedef struct {
    int status;
    sem_t *sem;
    char held;
    int fd;
    void *map;
    int size;
} SystemCmdShm;

typedef struct {
    int start;
    int end; /* the first byte behind it */
} SystemCmdMatch;

typedef struct {
    char ip[64];
    char gateway[64];
    char mask[64];
    char dns[64];
} SystemCmdNetInfo;

unsigned char *SystemCmdDecodeDecrypt(const char *text, int len);
unsigned char *SystemCmdReadEncryptedFile(const char *path);
bool SystemCmdGetOutputTimeout(const char *cmd, char *out, int size, int timeout); /* 0x1a7f5c */
bool SystemCmdGetOutput(const char *cmd, char *out, int size);
int SystemCmdRegexMatch(const char *text, const char *pattern, SystemCmdMatch *matches, unsigned int max);
bool SystemCmdGetNetInfo(SystemCmdNetInfo *info);
struct timespec SystemCmdGetClock(void);          /* 0x1a78bc: CLOCK_MONOTONIC_RAW */
int SystemCmdGetLastFileNumber(const char *dir);   /* 0x1a7dc0: the highest number in a file name of dir, -1 without one */
bool SystemCmdEndsWith(const char *text, const char *end);   /* 0x1a7c90 */
bool SystemCmdGetFileMd5(const char *path, char *md5);         /* 0x1a7fb4: appended to md5 */
char *SystemCmdEncryptEncode(const char *text, int len);      /* 0x1a78e8: to be freed; NULL for no text */
int SystemCmdWriteEncryptedFile(const char *path, const char *text, int len); /* 0x1a7a10: 0, or -1 for no text */
/* 0x1a7c14: a match's text, "" when it took no part, cut to size */
void SystemCmdCopyMatch(const char *text, const SystemCmdMatch *matches, int index, char *out, size_t size);
void SystemCmdLogMatches(const char *text, const SystemCmdMatch *matches, int count); /* 0x1a7cf4 */
void SystemCmdReverseText(char *text);                                                /* 0x1a7f28 */
void SystemCmdFormatTime(time_t seconds, char *text, size_t size);                    /* 0x1a844c */
/* 0x1a8338: a bool, int, double or text (cut to size) by its json type; 0, -1 for a missing argument, -2 for no such value */
int SystemCmdJsonRead(struct json_object *obj, const char *key, int type, void *out, size_t size);
int SystemCmdWriteDeviceInfo(const char *path);                   /* 0x1a8820: -1 without a path */
void SystemCmdRemoveLogArchives(void);                            /* 0x1a8b3c */
bool SystemCmdFileContains(const char *path, const char *text);   /* 0x1a8e18 */
void SystemCmdKeepNewestJpg(const char *dir, int count);          /* 0x1a8e90: removes the other .jpg files of dir */
int SystemCmdCountText(const char *text, const char *part);       /* 0x1a91bc */
struct json_object *SystemCmdJsonGet(struct json_object *obj, const char *key, int type);
SystemCmdShm SystemCmdShmOpen(const char *semName, const char *shmName, size_t size, char create);
int SystemCmdShmClose(SystemCmdShm *shm);
int SystemCmdShmWrite(SystemCmdShm *shm, const void *src, int n);
int SystemCmdShmRead(SystemCmdShm *shm, void *dst, int n);
int SystemCmdShmRelease(SystemCmdShm *shm);
int SystemCmdJpgToPng(const char *jpgPath, const char *pngPath, int scale);
uint64_t SystemCmdVersionToNumber(const char *version);
int SystemCmdVersionNewer(const char *current, const char *next);
void ActiveRestartAppServer(void);
void ActiveRestartDisplayServer(void);
void ActiveRestartMasterServer(void); /* 0x1a9144 */
size_t CountProtobufMessageFields(const struct ProtobufCMessage *message);

#ifdef __cplusplus
}
#endif

#endif
