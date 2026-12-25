/* Copies a file or a folder and tells how far it is, once a second: the user's gcode from the USB stick and to it.
 * master-server 1.1.8.0's ConfigFile/CopyFile.c (0x1a63b0-0x1a6cb8), 1:1 reference, built -Os as stock. GPLv3. */
#include "CopyFile.h"

#include <dirent.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/sendfile.h>
#include <sys/stat.h>
#include <unistd.h>

#include "DiskInfo.h"
#include "FileManager.h"
#include "logc.h"

#define KEEP_FREE_MB 512

int pthread_setname_np(pthread_t thread, const char *name);

typedef struct CopyTask {
    const char *from;
    const char *to;
    int size;
    int stop;
    void (*progress)(int percent, int arg);
    int arg;
} CopyTask;

static CopyTask copyTask;

static int RemoveFolder(const char *path)
{
    DIR *dir = opendir(path);
    if (dir == NULL) {
        logcImpl(2, "ConfigFile/CopyFile.c:170", "opendir\n");
        return -1;
    }
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        char child[4096];
        snprintf(child, sizeof(child), "%s/%s", path, entry->d_name);
        struct stat info;
        if (stat(child, &info) == -1) {
            logcImpl(2, "ConfigFile/CopyFile.c:183", "stat\n");
            closedir(dir);
            return -1;
        }
        if (S_ISDIR(info.st_mode)) {
            if (RemoveFolder(child) == -1) {
                closedir(dir);
                return -1;
            }
        } else if (unlink(child) == -1) {
            logcImpl(2, "ConfigFile/CopyFile.c:195", "unlink\n");
            closedir(dir);
            return -1;
        }
    }
    closedir(dir);
    if (rmdir(path) == -1) {
        logcImpl(2, "ConfigFile/CopyFile.c:205", "rmdir\n");
        return -1;
    }
    return 0;
}

static int CopyOneFile(CopyTask *task)
{
    int from = open(task->from, O_RDONLY);
    if (from == -1) {
        logcImpl(2, "ConfigFile/CopyFile.c:116", "open\n");
        return -1;
    }
    struct stat info;
    if (fstat(from, &info) == -1) {
        logcImpl(2, "ConfigFile/CopyFile.c:121", "fstat\n");
        close(from);
        return -1;
    }
    int to = open(task->to, O_WRONLY | O_CREAT | O_TRUNC, info.st_mode);
    if (to == -1) {
        logcImpl(2, "ConfigFile/CopyFile.c:128", "open\n");
        close(from);
        return -1;
    }
    off_t offset = 0;
    while (offset < info.st_size) {
        if (sendfile(to, from, &offset, info.st_size - offset) == -1) {
            logcImpl(2, "ConfigFile/CopyFile.c:139", "sendfile\n");
            close(from);
            close(to);
            return -1;
        }
        if (task->stop != 0) {
            close(from);
            close(to);
            return 1;
        }
    }
    close(from);
    close(to);
    return 0;
}

static int CopyFolder(CopyTask *task)
{
    struct stat info;
    if (stat(task->to, &info) == 0) {
        if (S_ISDIR(info.st_mode)) {
            if (RemoveFolder(task->to) == -1) {
                return -1;
            }
        } else {
            fprintf(stderr, "目标路径不是一个文件夹\n");
            return -1;
        }
    }
    if (mkdir(task->to, 0755) == -1) {
        logcImpl(2, "ConfigFile/CopyFile.c:233", "mkdir\n");
        return -1;
    }
    DIR *dir = opendir(task->from);
    if (dir == NULL) {
        logcImpl(2, "ConfigFile/CopyFile.c:244", "opendir\n");
        return -1;
    }
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        char from[4096];
        char to[4096];
        snprintf(from, sizeof(from), "%s/%s", task->from, entry->d_name);
        snprintf(to, sizeof(to), "%s/%s", task->to, entry->d_name);
        CopyTask child = *task;
        child.from = from;
        child.to = to;
        struct stat childInfo;
        if (stat(from, &childInfo) == -1) {
            logcImpl(2, "ConfigFile/CopyFile.c:261", "stat\n");
            closedir(dir);
            return -1;
        }
        int ret;
        if (S_ISDIR(childInfo.st_mode)) {
            ret = CopyFolder(&child);
        } else {
            ret = CopyOneFile(&child);
        }
        if (ret == -1) {
            closedir(dir);
            return -1;
        }
        if (task->stop != 0) {
            closedir(dir);
            return 1;
        }
    }
    closedir(dir);
    return 0;
}

static int GetFolderSize(const char *path);

static int GetPathSize(const char *path)
{
    struct stat info;
    if (stat(path, &info) == -1) {
        logcImpl(2, "ConfigFile/CopyFile.c:47", "stat\n");
        return 0;
    }
    if (S_ISDIR(info.st_mode)) {
        return GetFolderSize(path);
    }
    return info.st_size;
}

static int GetFolderSize(const char *path)
{
    int size = 0;
    DIR *dir = opendir(path);
    if (dir == NULL) {
        logcImpl(2, "ConfigFile/CopyFile.c:53", "opendir\n");
        return 0;
    }
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        char child[4096];
        snprintf(child, sizeof(child), "%s/%s", path, entry->d_name);
        size += GetPathSize(child);
    }
    closedir(dir);
    return size;
}

static void *ProgressThread(void *arg)
{
    CopyTask *task = arg;
    int last = -1;
    pthread_setname_np(pthread_self(), "ProgressThread");
    while (task->stop == 0) {
        int percent = (double)GetPathSize(copyTask.to) / task->size * 100;
        if (last != percent && task->progress != NULL) {
            task->progress(percent, task->arg);
        }
        last = percent;
        sleep(1);
    }
    if (task->progress != NULL && task->size == GetPathSize(copyTask.to)) {
        task->progress(100, task->arg);
    }
    return NULL;
}

static int CheckFreeSpace(const char *to, const char *storage, unsigned int size)
{
    if (strstr(to, storage) != NULL) {
        unsigned int available = DiskInfoGetFreeSize(storage) >> 20;
        unsigned int needed = size >> 20;
        logcImpl(0, "ConfigFile/CopyFile.c:293", "free_size: %d MB, file_total_size: %d MB\n", available, needed);
        if (available - needed < KEEP_FREE_MB) {
            logcImpl(2, "ConfigFile/CopyFile.c:295",
                     "free size is less than %dMB after copy file %s, cancle it!!!", KEEP_FREE_MB, to);
            return -1;
        }
    }
    return 0;
}

int CopyFileWithProgress(const char *from, const char *to, void (*progress)(int percent, int arg), int arg)
{
    copyTask.from = from;
    copyTask.to = to;
    copyTask.size = GetPathSize(from);
    copyTask.stop = 0;
    copyTask.progress = progress;
    copyTask.arg = arg;
    if (CheckFreeSpace(to, FileManagerGetMntUDISKPath(), copyTask.size) < 0) {
        logcImpl(2, "ConfigFile/CopyFile.c:322", "local avaible space less than %d MB, cancle copy", KEEP_FREE_MB);
        return -2;
    }
    if (CheckFreeSpace(to, FileManagerGetMntExUDISKPath(), copyTask.size) < 0) {
        logcImpl(2, "ConfigFile/CopyFile.c:327", "local avaible space less than %d MB, cancle copy", KEEP_FREE_MB);
        return -2;
    }
    pthread_t thread;
    if (pthread_create(&thread, NULL, ProgressThread, &copyTask) != 0) {
        logcImpl(2, "ConfigFile/CopyFile.c:333", "pthread_create\n");
        return -1;
    }
    int ret;
    struct stat info;
    if (stat(copyTask.from, &info) == -1) {
        logcImpl(2, "ConfigFile/CopyFile.c:340", "stat\n");
        ret = -1;
    } else if (S_ISDIR(info.st_mode)) {
        ret = CopyFolder(&copyTask);
    } else {
        ret = CopyOneFile(&copyTask);
    }
    copyTask.stop = 1;
    pthread_join(thread, NULL);
    return ret;
}

void CopyFileCancel(void)
{
    copyTask.stop = 1;
}
