/* Space on the user's storage, memory in use and the lists of gcode files the screen shows, sorted.
 * master-server 1.1.8.0's ConfigFile/DiskInfo.c (0x1a56d8-0x1a63b0), 1:1 reference, built -Os as stock. GPLv3. */
#include "DiskInfo.h"

#include <dirent.h>
#include <libgen.h>
#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statfs.h>

#include <json-c/json.h>

#include "FileManager.h"
#include "SystemCmd.h"
#include "logc.h"

#define COMPARE_INT(name, key, first, second)                                                                          \
    static int name(const void *a, const void *b)                                                                      \
    {                                                                                                                  \
        struct json_object *itemA = *(struct json_object *const *)a;                                                   \
        struct json_object *itemB = *(struct json_object *const *)b;                                                   \
        struct json_object *objA = json_object_object_get(itemA, key);                                                 \
        struct json_object *objB = json_object_object_get(itemB, key);                                                 \
        return json_object_get_int(first) - json_object_get_int(second);                                               \
    }

/* The first letter only. */
#define COMPARE_NAME(name, first, second)                                                                              \
    static int name(const void *a, const void *b)                                                                      \
    {                                                                                                                  \
        struct json_object *itemA = *(struct json_object *const *)a;                                                   \
        struct json_object *itemB = *(struct json_object *const *)b;                                                   \
        struct json_object *objA = json_object_object_get(itemA, "name");                                              \
        struct json_object *objB = json_object_object_get(itemB, "name");                                              \
        return *json_object_get_string(first) - *json_object_get_string(second);                                       \
    }

static const char *listedPath;
static pthread_mutex_t listLock;

static int CompareChangeTime(const struct dirent **a, const struct dirent **b)
{
    char pathA[4096];
    char pathB[4096];
    struct stat statA;
    struct stat statB;
    snprintf(pathA, sizeof(pathA), "%s/%s", listedPath, (*a)->d_name);
    snprintf(pathB, sizeof(pathB), "%s/%s", listedPath, (*b)->d_name);
    if (lstat(pathA, &statA) != 0 || lstat(pathB, &statB) != 0) {
        return 0;
    }
    return statA.st_ctime - statB.st_ctime;
}

/* Folders and gcode files; a hidden one only when its name ends in .3mf. */
static int IsListed(const struct dirent *entry)
{
    if ((entry->d_type != DT_DIR && entry->d_type != DT_REG) || strcmp(".", entry->d_name) == 0 || strcmp("..", entry->d_name) == 0 ||
        (entry->d_name[0] == '.' && !SystemCmdEndsWith(entry->d_name, ".3mf"))) {
        return 0;
    }
    if (entry->d_type == DT_DIR) {
        return strstr(entry->d_name, "System Volume Information") == NULL;
    }
    if (entry->d_type == DT_REG) {
        return SystemCmdEndsWith(entry->d_name, ".gcode");
    }
    return 1;
}

COMPARE_INT(CompareSizeUp, "file_size", objA, objB)
COMPARE_INT(CompareTypeDown, "custom_types", objB, objA)
COMPARE_INT(CompareTypeUp, "custom_types", objA, objB)
COMPARE_INT(CompareTimeDown, "create_time", objB, objA)
COMPARE_INT(CompareTimeUp, "create_time", objA, objB)
COMPARE_INT(CompareSizeDown, "file_size", objB, objA)
COMPARE_NAME(CompareNameDown, objB, objA)
COMPARE_NAME(CompareNameUp, objA, objB)

static int FindFolder(const char *path, struct json_object *files, struct json_object **found)
{
    for (size_t i = 0; i < json_object_array_length(files); i++) {
        struct json_object *item = json_object_array_get_idx(files, i);
        if (json_object_get_int(json_object_object_get(item, "type")) == 4) {
            struct json_object *inside = json_object_object_get(item, "file");
            if (strcmp(json_object_get_string(json_object_object_get(item, "path")), path) == 0) {
                *found = json_tokener_parse(json_object_to_json_string(inside));
                return 1;
            }
            if (FindFolder(path, inside, found) == 0) {
                continue;
            }
            return 1;
        }
    }
    return 0;
}

void DiskInfoInit(void)
{
    pthread_mutex_init(&listLock, NULL);
}

unsigned long long DiskInfoGetSize(const char *path)
{
    struct statfs info = {0};
    if (statfs(path, &info) != 0) {
        return 0;
    }
    return (unsigned long long)info.f_blocks * info.f_bsize;
}

unsigned long long DiskInfoGetUdiskSize(void)
{
    unsigned long long total = 0;
    int size = DiskInfoGetSize(FileManagerGetMntUDISKPath()) >> 20;
    int sold = (float)(size + 1024) / 0.8848f;
    for (int i = 0; i <= 10; i++) {
        if (sold > pow(2, i) * 972.0 && sold < pow(2, i) * 1075.0) {
            total = pow(2, i) * 1024.0;
            break;
        }
    }
    logcImpl(0, "ConfigFile/DiskInfo.c:85", "get udisk size: %d, cal_disk_size: %d, total disk size: %lld", total);
    return total;
}

unsigned long long DiskInfoGetUsedSize(const char *path)
{
    struct statfs info = {0};
    if (statfs(path, &info) != 0) {
        return 0;
    }
    return (unsigned long long)(info.f_blocks - info.f_bfree) * info.f_bsize;
}

unsigned long long DiskInfoGetFreeSize(const char *path)
{
    struct statfs info = {0};
    if (statfs(path, &info) != 0) {
        return 0;
    }
    return (unsigned long long)info.f_bavail * info.f_bsize;
}

unsigned long long DiskInfoGetFolderSize(const char *path)
{
    struct stat info;
    unsigned long long size = 0;
    DIR *dir = opendir(path);
    if (dir == NULL) {
        logcImpl(1, "ConfigFile/DiskInfo.c:146", "Cannot open dir: %s\n", path);
        return 0;
    }
    lstat(path, &info);
    size += info.st_size;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        char child[1024];
        sprintf(child, "%s/%s", path, entry->d_name);
        lstat(child, &info);
        if (S_ISDIR(info.st_mode)) {
            if (strcmp(".", entry->d_name) != 0 && strcmp("..", entry->d_name) != 0) {
                size += DiskInfoGetFolderSize(child);
            }
        } else {
            size += info.st_size;
        }
    }
    closedir(dir);
    return size;
}

DiskUsage DiskInfoGetUserData(__attribute__((unused)) int model)
{
    DiskUsage usage;
    usage.totalSize = DiskInfoGetUdiskSize();
    usage.freeSize = DiskInfoGetFreeSize(FileManagerGetMntUDISKPath()) >> 20;
    usage.usedSize = usage.totalSize - usage.freeSize;
    usage.usedPct = (double)usage.usedSize / usage.totalSize;
    return usage;
}

DiskUsage DiskInfoGetMemory(void)
{
    DiskUsage usage;
    unsigned long total = 0;
    unsigned long available = 0;
    FILE *file = fopen("/proc/meminfo", "r");
    if (file == NULL) {
        /* Stock sets nothing here; its compiler makes the values 0. */
        return usage;
    }
    char line[1024];
    while (fgets(line, sizeof(line), file) != NULL) {
        if (strncmp(line, "MemTotal:", 9) == 0) {
            sscanf(line, "MemTotal: %lu kB", &total);
        } else if (strncmp(line, "MemAvailable:", 13) == 0) {
            sscanf(line, "MemAvailable: %lu kB", &available);
        }
    }
    usage.totalSize = total / 1024;
    usage.freeSize = available / 1024;
    usage.usedSize = usage.totalSize - usage.freeSize;
    usage.usedPct = (double)usage.usedSize / usage.totalSize;
    fclose(file);
    return usage;
}

struct json_object *DiskInfoListFolder(const char *path, struct json_object *files)
{
    listedPath = path;
    struct dirent **entries = NULL;
    int count = scandir(path, &entries, IsListed, CompareChangeTime);
    for (int i = 0; i < count; i++) {
        struct stat info;
        char child[1024];
        memset(child, 0, sizeof(child));
        struct dirent *entry = entries[count - 1 - i];
        sprintf(child, "%s/%s", listedPath, entry->d_name);
        lstat(child, &info);
        if (S_ISDIR(info.st_mode)) {
            DiskInfoListFolder(child, files);
            listedPath = path;
        } else {
            struct json_object *item = json_object_new_object();
            json_object_object_add(item, "name", json_object_new_string(entry->d_name));
            json_object_object_add(item, "path", json_object_new_string(child));
            json_object_object_add(item, "file_size", json_object_new_int(info.st_size));
            json_object_object_add(item, "file_create_time", json_object_new_int(info.st_ctime));
            json_object_array_add(files, item);
        }
        free(entry);
    }
    free(entries);
    return files;
}

struct json_object *DiskInfoListFiles(const char *path, struct json_object *files)
{
    pthread_mutex_lock(&listLock);
    DiskInfoListFolder(path, files);
    pthread_mutex_unlock(&listLock);
    return files;
}

struct json_object *DiskInfoGetSortedFolder(char *path, int sort, const char *root, const char *listPath)
{
    if (path == NULL || root == NULL || listPath == NULL) {
        logcImpl(2, "ConfigFile/DiskInfo.c:562", "Parameter abnormality\n");
        return NULL;
    }
    struct stat info;
    lstat(path, &info);
    if (!S_ISDIR(info.st_mode) && !SystemCmdEndsWith(basename(path), ".3mf")) {
        logcImpl(2, "ConfigFile/DiskInfo.c:570", "Path is not a folder\n");
        return NULL;
    }
    struct json_object *found = NULL;
    struct json_object *files = json_object_from_file(listPath);
    if (files == NULL) {
        return NULL;
    }
    if (strcmp(path, root) == 0) {
        found = json_tokener_parse(json_object_to_json_string(files));
    } else {
        FindFolder(path, files, &found);
    }
    json_object_put(files);
    struct json_object *list = found;
    size_t count = json_object_array_length(list);
    struct json_object **items = malloc(count * sizeof(struct json_object *));
    for (int i = 0; i < (int)count; i++) {
        items[i] = json_object_array_get_idx(list, i);
    }
    int (*compare)(const void *, const void *) = CompareSizeDown;
    switch (sort) {
    case 1:
        compare = CompareNameUp;
        break;
    case 2:
        compare = CompareNameDown;
        break;
    case 3:
        compare = CompareTimeUp;
        break;
    case 4:
        compare = CompareTimeDown;
        break;
    case 5:
        compare = CompareTypeUp;
        break;
    case 6:
        compare = CompareTypeDown;
        break;
    case 7:
        compare = CompareSizeUp;
        break;
    }
    qsort(items, count, sizeof(struct json_object *), compare);
    struct json_object *sorted = json_object_new_array();
    for (int i = 0; i < (int)count; i++) {
        json_object_array_add(sorted, items[i]);
        json_object_get(list);
    }
    free(items);
    json_object_put(list);
    return sorted;
}
