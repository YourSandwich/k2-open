/* The gcode files of the internal storage and of a USB stick: one list per place, with times, colours and preview pictures,
 * rebuilt when a place appears and kept current by a watch on its folders; 3MF files are unpacked beside themselves.
 * GPLv3. */
#define _GNU_SOURCE
#include "GcodeManager.h"

#include <dirent.h>
#include <libgen.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <unistd.h>

#include <json-c/json.h>

#include "AiMode.h"
#include "AppPrint.h"
#include "FileManager.h"
#include "GcodEmetadata.h"
#include "ShareState.h"
#include "SystemCmd.h"
#include "logc.h"
#include "multiColor.h"

/* libinotifytools */
int inotifytools_initialize(void);
int inotifytools_error(void);
void inotifytools_cleanup(void);
int inotifytools_watch_recursively(const char *path, int events);
int inotifytools_remove_watch_by_filename(const char *path);
char *inotifytools_filename_from_wd(int wd);
struct inotify_event *inotifytools_next_event(int timeout);

typedef struct DiskScan {
    unsigned int found; /* files the colour match went through */
    unsigned int disk;  /* 0 the internal storage, 1 the USB stick */
    char path[256];
} DiskScan;
static char *sortDir;
static pthread_mutex_t listLock;
static pthread_mutex_t unpackLock;
static bool unpacking;
static char udiskPath[256];
static bool stopped;
static bool nozzleChanged;

#define WATCHED (IN_CLOSE_WRITE | IN_MOVED_FROM | IN_MOVED_TO | IN_CREATE | IN_DELETE)
#define LIST_FORMAT (JSON_C_TO_STRING_PRETTY | JSON_C_TO_STRING_NOZERO | JSON_C_TO_STRING_NOSLASHESCAPE)

static struct json_object *ListFolder(char *path, int order);
static void RecheckNozzle(void);

bool GcodeManagerIsUnpacking(void)
{
    return unpacking;
}

bool GcodeManagerIsUnpackedDir(char *path)
{
    char dir[4096] = {0};
    strcat(dir, path);
    struct stat info;
    lstat(dir, &info);
    if (S_ISREG(info.st_mode)) {
        char *name = strrchr(dir, '/');
        if (name != NULL) {
            *name = 0;
        }
    }
    char mark[4116] = {0};
    snprintf(mark, sizeof(mark), "%s/%s", dir, ".3mf_dir");
    if (access(mark, F_OK) == 0) {
        return true;
    }
    return false;
}

char *GcodeManagerTo3mfFile(char *path)
{
    char dir[4096];
    __builtin_memset(dir, 0, sizeof(dir));
    strcat(dir, path);
    dirname(path);
    strcat(path, "/");
    strcat(path, strrchr(dir, '/') + 2);
    return path;
}

char *GcodeManagerTo3mfDir(char *path)
{
    char file[4096];
    __builtin_memset(file, 0, sizeof(file));
    strcat(file, path);
    dirname(path);
    strcat(path, "/.");
    strcat(path, basename(file));
    return path;
}

static int FindFile(char *path, struct json_object *list, struct json_object **found)
{
    for (int i = 0; (size_t)i < json_object_array_length(list); i++) {
        struct json_object *item = json_object_array_get_idx(list, i);
        struct json_object *itemPath = SystemCmdJsonGet(item, "path", json_type_string);
        if (itemPath != NULL && strcmp(json_object_get_string(itemPath), path) == 0) {
            *found = json_tokener_parse(json_object_to_json_string(item));
            return 1;
        }
        struct json_object *type = SystemCmdJsonGet(item, "type", json_type_int);
        if (type != NULL && json_object_get_int(type) == 4) {
            struct json_object *files = SystemCmdJsonGet(item, "file", json_type_array);
            if (files == NULL || FindFile(path, files, found) == 0) {
                continue;
            }
            return 1;
        }
    }
    return 0;
}

static struct json_object *GetListedFile(char *path)
{
    struct json_object *file = NULL;
    char *listPath = NULL;
    if (strstr(path, FileManagerGetMntSDCARDPath()) != NULL) {
        listPath = FileManagerGetLocalGcodeFileInfoPath();
    } else {
        listPath = FileManagerGetUdiskGcodeFileInfoPath();
    }
    struct json_object *list = json_object_from_file(listPath);
    if (list != NULL) {
        FindFile(path, list, &file);
        json_object_put(list);
    }
    return file;
}

static struct json_object *GetUnchangedFile(char *path)
{
    struct stat info;
    lstat(path, &info);
    struct json_object *file = GetListedFile(path);
    if (file != NULL) {
        struct json_object *size = SystemCmdJsonGet(file, "file_size", json_type_int);
        struct json_object *time = SystemCmdJsonGet(file, "create_time", json_type_int);
        if (size != NULL && time != NULL && json_object_get_int(size) == info.st_size &&
            json_object_get_int(time) == info.st_ctim.tv_sec) {
            return file;
        }
    }
    if (file != NULL) {
        json_object_put(file);
    }
    return NULL;
}

static bool NeedsUnpacking(char *path)
{
    char dir[4096] = {0};
    strcat(dir, path);
    GcodeManagerTo3mfDir(dir);
    bool needed = false;
    struct json_object *file = GetUnchangedFile(path);
    if (file == NULL || access(dir, F_OK) != 0) {
        needed = true;
    }
    if (file != NULL) {
        json_object_put(file);
    }
    return needed;
}

static int IsGcodeOrPicture(const struct dirent *entry)
{
    if (entry->d_type != DT_REG ||
        (!SystemCmdEndsWith(entry->d_name, ".gcode") && !SystemCmdEndsWith(entry->d_name, ".png"))) {
        return 0;
    }
    return 1;
}

static int IsRenamedGcode(const struct dirent *entry)
{
    if (entry->d_type != DT_REG || !SystemCmdEndsWith(entry->d_name, ".gcode_temp")) {
        return 0;
    }
    return 1;
}

static int Unpack3mf(char *path)
{
    if (path == NULL) {
        return -1;
    }
    pthread_mutex_lock(&unpackLock);
    unpacking = true;
    char unpackDir[255] = {0};
    snprintf(unpackDir, sizeof(unpackDir), "%s%s", FileManagerGetCrealityTmpPath(), "temp_3mf");
    char cmd[8192] = {0};
    snprintf(cmd, sizeof(cmd), "rm -rf  '%s'", unpackDir);
    system(cmd);
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", unpackDir);
    system(cmd);
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "/usr/bin/7z x '%s' -o%s *.gcode *.png -r", path, unpackDir);
    system(cmd);
    char renameDir[255] = {0};
    snprintf(renameDir, sizeof(renameDir), "%s%s", FileManagerGetCrealityTmpPath(), basename(path));
    GcodeManagerTo3mfDir(renameDir);
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "rm -rf  '%s'", renameDir);
    system(cmd);
    snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", renameDir);
    system(cmd);
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(
        cmd, sizeof(cmd),
        "/usr/bin/find '%s' -type f \\( -name \"*.gcode\" -o -name \"*.png\" \\) -exec sh -c 'cp \"$0\" \"$1\"' {} '%s' \\;",
        unpackDir, renameDir);
    system(cmd);
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "rm -rf  '%s'", unpackDir);
    system(cmd);
    char file[4096] = {0};
    strcat(file, path);
    char *name = strrchr(file, '/') + 1;
    char *suffix = strrchr(name, '.');
    if (suffix != NULL) {
        *suffix = 0;
    }
    struct dirent **entries = NULL;
    int count = scandir(renameDir, &entries, IsGcodeOrPicture, alphasort);
    for (int i = 0; i < count; i++) {
        struct dirent *entry = entries[i];
        char from[4096] = {0};
        sprintf(from, "%s/%s", renameDir, entry->d_name);
        char to[4096] = {0};
        if (SystemCmdEndsWith(entry->d_name, ".gcode")) {
            snprintf(to, sizeof(to), "%s/%s_%s_temp", renameDir, name, entry->d_name);
        } else {
            snprintf(to, sizeof(to), "%s/%s_%s", renameDir, name, entry->d_name);
        }
        rename(from, to);
        free(entry);
    }
    free(entries);
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "touch '%s/%s'", renameDir, ".3mf_dir");
    system(cmd);
    char dir[4096] = {0};
    strcat(dir, path);
    GcodeManagerTo3mfDir(dir);
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "rm -rf  '%s'", dir);
    system(cmd);
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "cp -r '%s' '%s' && sync", renameDir, dir);
    system(cmd);
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "rm -rf  '%s'", renameDir);
    system(cmd);
    struct dirent **renamed = NULL;
    int renamedCount = scandir(dir, &renamed, IsRenamedGcode, alphasort);
    for (int i = 0; i < renamedCount; i++) {
        struct dirent *renamedEntry = renamed[i];
        char from[8192] = {0};
        sprintf(from, "%s/%s", dir, renamedEntry->d_name);
        char to[4096] = {0};
        strcat(to, from);
        char *end = strrchr(to, '.');
        if (end != NULL) {
            end[6] = 0;
        }
        rename(from, to);
        free(renamedEntry);
    }
    free(renamed);
    unpacking = false;
    pthread_mutex_unlock(&unpackLock);
    return 0;
}

static int IsFolder(const struct dirent *entry)
{
    if (entry->d_type != DT_DIR || strcmp(".", entry->d_name) == 0 || strcmp("..", entry->d_name) == 0) {
        return 0;
    }
    return 1;
}

static int RemoveOrphanDirs(char *path)
{
    struct dirent **entries = NULL;
    int count = scandir(path, &entries, IsFolder, alphasort);
    for (int i = 0; i < count; i++) {
        char dir[4096] = {0};
        struct dirent *entry = entries[i];
        sprintf(dir, "%s/%s", path, entry->d_name);
        if (GcodeManagerIsUnpackedDir(dir)) {
            char file[4096] = {0};
            strcat(file, dir);
            GcodeManagerTo3mfFile(file);
            if (access(file, F_OK) != 0) {
                char cmd[4096] = "rm -rf ";
                strcat(cmd, dir);
                system(cmd);
            }
        }
        free(entry);
    }
    free(entries);
    return 0;
}

static int IsGcode(const struct dirent *entry)
{
    if (entry->d_type != DT_REG || entry->d_name[0] == '.' || !SystemCmdEndsWith(entry->d_name, ".gcode")) {
        return 0;
    }
    return 1;
}

static int IsListed(const struct dirent *entry)
{
    if ((entry->d_type != DT_DIR && entry->d_type != DT_REG) || strcmp(".", entry->d_name) == 0 ||
        strcmp("..", entry->d_name) == 0 || entry->d_name[0] == '.' ||
        (entry->d_type == DT_DIR && strstr(entry->d_name, "System Volume Information") != NULL) ||
        (entry->d_type == DT_REG && !SystemCmdEndsWith(entry->d_name, ".gcode") &&
         !SystemCmdEndsWith(entry->d_name, ".3mf"))) {
        return 0;
    }
    return 1;
}

static int CompareTime(const struct dirent **a, const struct dirent **b)
{
    struct stat infoA;
    struct stat infoB;
    char pathA[4096];
    snprintf(pathA, sizeof(pathA), "%s/%s", sortDir, (*a)->d_name);
    char pathB[4096];
    snprintf(pathB, sizeof(pathB), "%s/%s", sortDir, (*b)->d_name);
    if (lstat(pathA, &infoA) != 0) {
        return 0;
    }
    if (lstat(pathB, &infoB) != 0) {
        return 0;
    }
    return infoA.st_ctim.tv_sec - infoB.st_ctim.tv_sec;
}

static int CompareSize(const struct dirent **a, const struct dirent **b)
{
    struct stat infoA;
    struct stat infoB;
    char pathA[4096];
    snprintf(pathA, sizeof(pathA), "%s/%s", sortDir, (*a)->d_name);
    char pathB[4096];
    snprintf(pathB, sizeof(pathB), "%s/%s", sortDir, (*b)->d_name);
    if (lstat(pathA, &infoA) != 0) {
        return 0;
    }
    if (lstat(pathB, &infoB) != 0) {
        return 0;
    }
    return infoA.st_size - infoB.st_size;
}

static int CompareType(const struct dirent **a, const struct dirent **b)
{
    struct stat infoA;
    struct stat infoB;
    char pathA[4096];
    snprintf(pathA, sizeof(pathA), "%s/%s", sortDir, (*a)->d_name);
    char pathB[4096];
    snprintf(pathB, sizeof(pathB), "%s/%s", sortDir, (*b)->d_name);
    if (lstat(pathA, &infoA) != 0) {
        return 0;
    }
    if (lstat(pathB, &infoB) != 0) {
        return 0;
    }
    return infoA.st_mode - infoB.st_mode;
}

static int ComparePlate(const struct dirent **a, const struct dirent **b)
{
    char *text = NULL;
    char plateA[255] = {0};
    char plateB[255] = {0};
    text = strrchr((*a)->d_name, '_') + 1;
    if (text != NULL) {
        strcat(plateA, text);
    }
    text = strrchr((*b)->d_name, '_') + 1;
    if (text != NULL) {
        strcat(plateB, text);
    }
    text = strchr(plateA, '.');
    if (text != NULL) {
        *text = 0;
    }
    text = strchr(plateB, '.');
    if (text != NULL) {
        *text = 0;
    }
    return atoi(plateB) - atoi(plateA);
}

/* A folder's or a 3MF file's sums; only a 3MF file has any. */
static PrintInfoJob SumFolder(int type, char *path, struct json_object *files)
{
    (void)path;
    PrintInfoJob sum = {0};
    if (type != 3) {
        return sum;
    }
    bool hasThumbnail = false;
    for (int i = 0; (size_t)i < json_object_array_length(files); i++) {
        struct json_object *item = json_object_array_get_idx(files, i);
        struct json_object *name = SystemCmdJsonGet(item, "name", json_type_string);
        struct json_object *time = SystemCmdJsonGet(item, "timeCost", json_type_int);
        struct json_object *filament = SystemCmdJsonGet(item, "consumables", json_type_int);
        if (name == NULL || time == NULL || filament == NULL) {
            continue;
        }
        sum.printTime += json_object_get_int(time);
        sum.filamentLength += json_object_get_int(filament);
        if (!hasThumbnail) {
            struct json_object *thumbnail = SystemCmdJsonGet(item, "thumbnail", json_type_string);
            if (thumbnail != NULL) {
                strcat(sum.thumbnailPath, json_object_get_string(thumbnail));
                hasThumbnail = true;
            }
        }
    }
    return sum;
}

static void AddMetadata(struct json_object *file)
{
    struct json_object *path = SystemCmdJsonGet(file, "path", json_type_string);
    if (path == NULL) {
        return;
    }
    char *text = (char *)json_object_get_string(path);
    logcImpl(1, "Control/GcodeManager.c:617", "gcode file path = %s", text);
    char *root = NULL;
    char *thumbnails = NULL;
    char *previews = NULL;
    if (strstr(text, FileManagerGetMntSDCARDPath()) != NULL) {
        root = FileManagerGetMntSDCARDPath();
        thumbnails = FileManagerGetLocalGcodeHumbnailPath();
        previews = FileManagerGetLocalGcodeOriginalPath();
    } else {
        root = FileManagerGetMntExUDISKPath();
        thumbnails = FileManagerGetUdiskGcodeHumbnailPath();
        previews = FileManagerGetUdiskGcodeOriginalPath();
    }
    char *name = text + strlen(root);
    char shortName[4096] = {0};
    strcat(shortName, name);
    if (GcodeManagerIsUnpackedDir(text)) {
        char *hidden = NULL;
        char *next = shortName;
        while ((next = strstr(next, "/.")) != NULL) {
            hidden = next;
            next += 2;
        }
        if (hidden != NULL) {
            memmove(hidden + 1, hidden + 2, strlen(hidden + 2) + 1);
        }
        name = shortName;
    }
    PrintInfoJob job = {0};
    strcat(job.thumbnailPath, thumbnails);
    strcat(job.thumbnailPath, name);
    char *end = strrchr(job.thumbnailPath, '.');
    if (end != NULL) {
        *end = 0;
    }
    strcat(job.thumbnailPath, ".png");
    strcat(job.previewPath, previews);
    strcat(job.previewPath, name);
    end = strrchr(job.previewPath, '.');
    if (end != NULL) {
        *end = 0;
    }
    strcat(job.previewPath, ".png");
    char *thumbnailName = strrchr(job.thumbnailPath, '/');
    char *previewName = strrchr(job.previewPath, '/');
    if (thumbnailName == NULL || strlen(thumbnailName + 1) > 255 || strlen(job.thumbnailPath) > 4096 ||
        previewName == NULL || strlen(previewName + 1) > 255 || strlen(job.previewPath) > 4096) {
        logcImpl(2, "Control/GcodeManager.c:669", "illegal image path\n");
        return;
    }
    GcodEmetadataReadFile(text, &job);
    GcodEmetadataSaveImage(text, &job, 0);
    json_object_object_add(file, "timeCost", json_object_new_int(job.printTime));
    json_object_object_add(file, "consumables", json_object_new_int((int)job.filamentLength));
    json_object_object_add(file, "floorHeight", json_object_new_int((int)(job.layerHeightMm * 100.0 + 0.5)));
    json_object_object_add(file, "modelX", json_object_new_int((int)(job.modelSizeX * 100.0 + 0.5)));
    json_object_object_add(file, "modelY", json_object_new_int((int)(job.modelSizeY * 100.0 + 0.5)));
    json_object_object_add(file, "modelZ", json_object_new_int((int)(job.modelHeightMm * 100.0 + 0.5)));
    json_object_object_add(file, "material", json_object_new_string(job.material));
    json_object_object_add(file, "nozzleTemp", json_object_new_int((int)(job.extruderTemp * 100.0 + 0.5)));
    json_object_object_add(file, "bedTemp", json_object_new_int((int)(job.bedTemp * 100.0 + 0.5)));
    json_object_object_add(file, "software", json_object_new_string(job.software));
    json_object_object_add(file, "thumbnail", json_object_new_string(job.thumbnailPath));
    json_object_object_add(file, "startPixel", json_object_new_int(job.previewStartPixel));
    json_object_object_add(file, "endPixel", json_object_new_int(job.previewEndPixel));
    json_object_object_add(file, "modelHeight", json_object_new_int(job.modelHeight));
    json_object_object_add(file, "layerHeight", json_object_new_int((int)job.layerHeightMm));
    json_object_object_add(file, "preview", json_object_new_string(job.previewPath));
    json_object_object_add(file, "materialColors", json_object_new_string(job.multiColorMap));
    json_object_object_add(file, "materialIds", json_object_new_string(job.materialIds));
    json_object_object_add(file, "filamentWeight", json_object_new_string(job.filamentWeights));
    char used[512] = {0};
    for (int i = 0; i < 16; i++) {
        if (job.filamentLengths[i] < -0.1) {
            break;
        }
        char length[50] = {0};
        snprintf(length, sizeof(length), "%.2f", job.filamentLengths[i]);
        if (strlen(used) < 460) {
            strcat(used, length);
            strcat(used, ",");
        }
    }
    if (strlen(used) != 0) {
        used[strlen(used) - 1] = 0;
        json_object_object_add(file, "materialUsed", json_object_new_string(used));
    }
    json_object_object_add(file, "nozzle_diameter_from_file", json_object_new_double(job.nozzleDiameter));
    json_object_object_add(file, "bed_temp_from_file", json_object_new_double(job.bedMaxTemp));
    json_object_object_add(file, "extruder_temp_from_file", json_object_new_double(job.extruderMaxTemp));
    json_object_object_add(file, "printable_height_from_file", json_object_new_double(job.printableHeight));
    json_object_object_add(file, "printer_model", json_object_new_string(job.printerModel));
    json_object_object_add(file, "printer_software_from_file", json_object_new_string(job.softwareFromFile));
    json_object_object_add(file, "fileCheckResult", json_object_new_int(job.fileCheckResult));
    json_object_object_add(file, "validation_completed", json_object_new_boolean(true));
    return;
}

static struct json_object *DescribePath(char *path, int order)
{
    struct json_object *file = NULL;
    struct stat info;
    lstat(path, &info);
    if ((S_ISDIR(info.st_mode) && !GcodeManagerIsUnpackedDir(path)) ||
        (S_ISREG(info.st_mode) && SystemCmdEndsWith(path, ".3mf"))) {
        char dir[4096] = {0};
        strcat(dir, path);
        int type = 2;
        if (S_ISREG(info.st_mode)) {
            if (NeedsUnpacking(path)) {
                Unpack3mf(path);
            }
            GcodeManagerTo3mfDir(dir);
            type = 3;
        }
        struct json_object *files = ListFolder(dir, order);
        PrintInfoJob sum = SumFolder(type, path, files);
        file = json_object_new_object();
        json_object_object_add(file, "custom_types", json_object_new_int(type));
        json_object_object_add(file, "type", json_object_new_int(4));
        json_object_object_add(file, "name", json_object_new_string(strrchr(path, '/') + 1));
        json_object_object_add(file, "path", json_object_new_string(path));
        json_object_object_add(file, "file_size", json_object_new_int(info.st_size));
        json_object_object_add(file, "create_time", json_object_new_int(info.st_ctim.tv_sec));
        json_object_object_add(file, "timeCost", json_object_new_int(sum.printTime));
        json_object_object_add(file, "consumables", json_object_new_int((int)sum.filamentLength));
        json_object_object_add(file, "thumbnail", json_object_new_string(sum.thumbnailPath));
        json_object_object_add(file, "printer_model", json_object_new_string(sum.printerModel));
        json_object_object_add(file, "nozzle_diameter_from_file", json_object_new_double(sum.nozzleDiameter));
        json_object_object_add(file, "printable_height_from_file", json_object_new_double(sum.printableHeight));
        json_object_object_add(file, "max_print_temp_from_file", json_object_new_int(sum.maxPrintTemp));
        json_object_object_add(file, "fileCheckResult", json_object_new_int(sum.fileCheckResult));
        json_object_object_add(file, "file", files);
    } else if (S_ISREG(info.st_mode) || SystemCmdEndsWith(path, ".gcode")) {
        file = GetUnchangedFile(path);
        if (file == NULL) {
            file = json_object_new_object();
            json_object_object_add(file, "custom_types", json_object_new_int(1));
            json_object_object_add(file, "type", json_object_new_int(8));
            json_object_object_add(file, "name", json_object_new_string(strrchr(path, '/') + 1));
            json_object_object_add(file, "path", json_object_new_string(path));
            json_object_object_add(file, "file_size", json_object_new_int(info.st_size));
            json_object_object_add(file, "create_time", json_object_new_int(info.st_ctim.tv_sec));
            AddMetadata(file);
        }
    } else {
        logcImpl(2, "Control/GcodeManager.c:790", "invalid path = %s\n", path);
    }
    return file;
}

/* One entry of the list per file and folder of path; stops early when the USB stick is gone. */
static struct json_object *ListFolder(char *path, int order)
{
    sortDir = path;
    logcImpl(1, "Control/GcodeManager.c:804", "gcode file path = %s", path);
    struct json_object *list = json_object_new_array();
    RemoveOrphanDirs(path);
    int (*compare)(const struct dirent **, const struct dirent **) = alphasort;
    switch (order) {
    case 1:
    case 2:
        compare = alphasort;
        break;
    case 3:
    case 4:
        compare = CompareTime;
        break;
    case 5:
    case 6:
        compare = CompareType;
        break;
    case 7:
    case 8:
        compare = CompareSize;
        break;
    }
    int (*filter)(const struct dirent *) = IsListed;
    if (GcodeManagerIsUnpackedDir(path)) {
        filter = IsGcode;
        compare = ComparePlate;
    }
    struct dirent **entries = NULL;
    int count = scandir(path, &entries, filter, compare);
    int i = 0;
    while (i < count) {
        while (AppPrintGetDevState() == DEV_STATE_STARTING) {
            usleep(10000);
        }
        int index = i;
        if (order == 2 || order == 4 || order == 6 || order == 8) {
            index = count - 1 - i;
        }
        struct dirent *entry = entries[index];
        char entryPath[4096] = {0};
        sprintf(entryPath, "%s/%s", path, entry->d_name);
        if (strstr(entryPath, FileManagerGetMntSDCARDPath()) == NULL &&
            access(FileManagerGetMntExUDISKPath(), F_OK) != 0) {
            break;
        }
        struct json_object *file = DescribePath(entryPath, order);
        if (file != NULL) {
            json_object_array_add(list, file);
        }
        free(entry);
        i++;
    }
    free(entries);
    return list;
}

static struct json_object *GetList(char *path, int order)
{
    pthread_mutex_lock(&listLock);
    struct json_object *list = ListFolder(path, order);
    pthread_mutex_unlock(&listLock);
    return list;
}

/* Tells the screen how much of a disk the colour match went through. */
static void DiskScanProgressThread(void *arg)
{
    pthread_setname_np(pthread_self(), "DiskScan");
    DiskScan *scan = arg;
    unsigned int *found = &scan->found;
    unsigned int disk = scan->disk;
    unsigned int files = 0;
    unsigned int idle = 0;
    char cmd[300] = {0};
    char output[8] = {0};
    snprintf(cmd, sizeof(cmd), "find %s -type f \\( -iname \"*.gcode\" \\) | wc -l", scan->path);
    logcImpl(0, "Control/GcodeManager.c:891", "%s: cmd: %s, %s\n", __func__, cmd, scan->path);
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/GcodeManager.c:895", "system fail! res = %s\n", output);
    }
    files = atoi(output);
    logcImpl(0, "Control/GcodeManager.c:900", "%s: find path: %s, %d gcodes", __func__, scan->path, files);
    if (files != 0) {
        int progress = 0;
        int lastProgress = 0;
        ShareStateSetScanFileProgress(1, disk);
        while (progress != 100) {
            usleep(10000);
            progress = *found * 100 / files;
            if (progress != lastProgress) {
                idle = 0;
                if (progress > 1) {
                    ShareStateSetScanFileProgress(progress, disk);
                }
            } else {
                idle++;
                if (idle > 3000) {
                    progress = 100;
                    ShareStateSetScanFileProgress(progress, disk);
                    logcImpl(2, "Control/GcodeManager.c:918", "%s: DISK_TYPE: %d, send 100%% progress by time out",
                             __func__, disk);
                }
                continue;
            }
            logcImpl(0, "Control/GcodeManager.c:924", "%s: DISK_TYPE: %d, progress: %d, oldprogress = %d\n", __func__,
                     disk, progress, lastProgress);
            lastProgress = progress;
        }
    } else {
        logcImpl(0, "Control/GcodeManager.c:929", "%s: can't find gcodes, singal to display \n", __func__);
        ShareStateSetScanFileProgress(100, disk);
    }
    if (scan != NULL) {
        free(scan);
    }
    logcImpl(0, "Control/GcodeManager.c:935", "%s: pthread end\n", __func__);
    pthread_detach(pthread_self());
}

static void ScanDisk(char *path)
{
    char *gcodeDir = NULL;
    char *listPath = NULL;
    int disk = -1;
    DiskScan scan = {0};
    if (strstr(path, FileManagerGetMntSDCARDPath()) != NULL) {
        ShareStateSetScanFileProgress(1, 0);
        gcodeDir = FileManagerGetLocalGcodePath();
        listPath = FileManagerGetLocalGcodeFileInfoPath();
        disk = 0;
    } else {
        ShareStateSetScanFileProgress(1, 1);
        gcodeDir = FileManagerGetUdiskGcodePath();
        listPath = FileManagerGetUdiskGcodeFileInfoPath();
        disk = 1;
    }
    memcpy(scan.path, path, strlen(path));
    scan.disk = disk;
    logcImpl(1, "Control/GcodeManager.c:972", "path = %s", path);
    logcImpl(1, "Control/GcodeManager.c:973", "source = %s", gcodeDir);
    logcImpl(1, "Control/GcodeManager.c:974", "list = %s", listPath);
    if (access(gcodeDir, F_OK) != 0) {
        char cmd[254] = {0};
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", gcodeDir);
        char output[1024] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/GcodeManager.c:984", "system fail! res = %s\n", output);
        }
    }
    struct json_object *list = GetList(path, 4);
    if (list != NULL) {
        json_object_to_file_ext(listPath, list, LIST_FORMAT);
        json_object_put(list);
    } else {
        logcImpl(2, "Control/GcodeManager.c:993", "get gcode file list fail\n");
    }
    DiskScan *arg = malloc(sizeof(DiskScan));
    bool started = false;
    if (arg != NULL) {
        memcpy(arg, &scan, sizeof(scan));
        pthread_t thread;
        int error = pthread_create(&thread, NULL, (void *)DiskScanProgressThread, arg);
        if (error == 0) {
            started = true;
        }
    }
    if (!started) {
        ShareStateSetScanFileProgress(100, disk);
    }
    multicolor_match_file(listPath, (int *)(arg != NULL ? &arg->found : &scan.found));
}

static int FindFolder(struct json_object *list, char *path, struct json_object **found)
{
    for (int i = 0; (size_t)i < json_object_array_length(list); i++) {
        struct json_object *item = json_object_array_get_idx(list, i);
        struct json_object *type = SystemCmdJsonGet(item, "type", json_type_int);
        if (type == NULL) {
            continue;
        }
        if (json_object_get_int(type) != 4) {
            continue;
        }
        struct json_object *itemPath = SystemCmdJsonGet(item, "path", json_type_string);
        if (itemPath == NULL) {
            continue;
        }
        struct json_object *files = SystemCmdJsonGet(item, "file", json_type_array);
        if (files == NULL) {
            continue;
        }
        if (strcmp(json_object_get_string(itemPath), path) == 0) {
            *found = files;
            return 1;
        }
        if (FindFolder(files, path, found) == 0) {
            continue;
        }
        return 1;
    }
    return 0;
}

/* The part of list for the folder that holds path. */
static struct json_object *GetFolderList(struct json_object *list, char *path)
{
    struct json_object *files = NULL;
    char *root = NULL;
    if (strstr(path, FileManagerGetMntSDCARDPath()) != NULL) {
        root = FileManagerGetMntSDCARDPath();
    } else {
        root = FileManagerGetMntExUDISKPath();
    }
    if (strchr(path + strlen(root) + 1, '/') == NULL) {
        files = list;
    } else {
        char dir[4096] = {0};
        strcat(dir, path);
        *strrchr(dir, '/') = 0;
        FindFolder(list, dir, &files);
    }
    return files;
}

static void InsertFirst(struct json_object *list, char *path)
{
    struct json_object *file = DescribePath(path, 4);
    if (file == NULL) {
        logcImpl(2, "Control/GcodeManager.c:1100", "get single path object fail\n");
        return;
    }
    struct json_object *old = json_tokener_parse(json_object_to_json_string(list));
    json_object_array_del_idx(list, 0, json_object_array_length(list));
    json_object_array_add(list, file);
    int count = json_object_array_length(old);
    for (int i = 0; i < count; i++) {
        struct json_object *item = json_object_array_get_idx(old, i);
        json_object_array_add(list, item);
        json_object_get(item);
    }
    json_object_put(old);
}

static void AddFile(char *path)
{
    char *listPath = NULL;
    if (strstr(path, FileManagerGetMntSDCARDPath()) != NULL) {
        listPath = FileManagerGetLocalGcodeFileInfoPath();
    } else {
        listPath = FileManagerGetUdiskGcodeFileInfoPath();
    }
    struct json_object *list = json_object_from_file(listPath);
    struct json_object *files = GetFolderList(list, path);
    if (files != NULL) {
        InsertFirst(files, path);
    }
    json_object_to_file_ext(listPath, list, LIST_FORMAT);
    json_object_put(list);
    multicolor_match_file(listPath, NULL);
}

static int AddFolder(char *path)
{
    logcImpl(1, "Control/GcodeManager.c:1154", "Create dir path = %s\n", path);
    AddFile(path);
    if (inotifytools_watch_recursively(path, WATCHED) == 0) {
        logcImpl(2, "Control/GcodeManager.c:1159", "inotifytools_watch_recursively failed\n");
    }
    return 0;
}

/* 1 for item itself, or for a file in it, which *found then is. */
static int FindPath(struct json_object *item, char *path, struct json_object **found)
{
    if (strcmp(json_object_get_string(json_object_object_get(item, "path")), path) == 0) {
        return 1;
    }
    struct json_object *type = json_object_object_get(item, "type");
    struct json_object *files = json_object_object_get(item, "file");
    if (json_object_get_int(type) == 4) {
        for (int i = 0; (size_t)i < json_object_array_length(files); i++) {
            struct json_object *file = json_object_array_get_idx(files, i);
            struct json_object *filePath = json_object_object_get(file, "path");
            if (filePath != NULL && strcmp(json_object_get_string(filePath), path) == 0) {
                *found = file;
                return 1;
            }
            FindPath(file, path, found);
        }
    }
    return 0;
}

static int IsListedPath(char *path)
{
    char *listPath = NULL;
    int isListed = 0;
    if (strstr(path, FileManagerGetMntSDCARDPath()) != NULL) {
        listPath = FileManagerGetLocalGcodeFileInfoPath();
    } else {
        listPath = FileManagerGetUdiskGcodeFileInfoPath();
    }
    struct json_object *list = json_object_from_file(listPath);
    if (list == NULL) {
        logcImpl(2, "Control/GcodeManager.c:1213", "read json object fail\n");
        return 0;
    }
    for (int i = 0; (size_t)i < json_object_array_length(list); i++) {
        struct json_object *item = json_object_array_get_idx(list, i);
        isListed = FindPath(item, path, &item);
        if (isListed != 0) {
            return isListed;
        }
    }
    return isListed;
}

static void RemoveFromList(struct json_object *list, char *path)
{
    for (int i = 0; (size_t)i < json_object_array_length(list); i++) {
        struct json_object *item = json_object_array_get_idx(list, i);
        struct json_object *itemPath = SystemCmdJsonGet(item, "path", json_type_string);
        if (itemPath == NULL) {
            continue;
        }
        if (strcmp(json_object_get_string(itemPath), path) == 0) {
            struct json_object *type = SystemCmdJsonGet(item, "type", json_type_int);
            if (type == NULL) {
                break;
            }
            if (json_object_get_int(type) == 4) {
                char *name = NULL;
                char *thumbnails = NULL;
                char *previews = NULL;
                if (strstr(path, FileManagerGetMntSDCARDPath()) != NULL) {
                    name = path + strlen(FileManagerGetMntSDCARDPath());
                    thumbnails = FileManagerGetLocalGcodeHumbnailPath();
                    previews = FileManagerGetLocalGcodeOriginalPath();
                } else {
                    name = path + strlen(FileManagerGetMntExUDISKPath());
                    thumbnails = FileManagerGetUdiskGcodeHumbnailPath();
                    previews = FileManagerGetUdiskGcodeOriginalPath();
                }
                char thumbnailCmd[4096] = {0};
                snprintf(thumbnailCmd, sizeof(thumbnailCmd), "rm -rf '%s%s'", thumbnails, name);
                logcImpl(1, "Control/GcodeManager.c:1267", "delectThumbnail = %s", thumbnailCmd);
                system(thumbnailCmd);
                char previewCmd[4096] = {0};
                snprintf(previewCmd, sizeof(previewCmd), "rm -rf '%s%s'", previews, name);
                logcImpl(1, "Control/GcodeManager.c:1272", "delectPreview = %s", previewCmd);
                system(previewCmd);
            } else {
                struct json_object *thumbnail = SystemCmdJsonGet(item, "thumbnail", json_type_string);
                if (thumbnail != NULL) {
                    remove(json_object_get_string(thumbnail));
                }
                struct json_object *preview = SystemCmdJsonGet(item, "preview", json_type_string);
                if (preview != NULL) {
                    remove(json_object_get_string(preview));
                }
            }
            json_object_array_del_idx(list, i, 1);
            break;
        }
    }
    return;
}

static void RemoveFile(char *path)
{
    char *listPath = NULL;
    if (strstr(path, FileManagerGetMntSDCARDPath()) != NULL) {
        listPath = FileManagerGetLocalGcodeFileInfoPath();
    } else {
        listPath = FileManagerGetUdiskGcodeFileInfoPath();
    }
    struct json_object *list = json_object_from_file(listPath);
    struct json_object *files = GetFolderList(list, path);
    if (files != NULL) {
        RemoveFromList(files, path);
    }
    json_object_to_file_ext(listPath, list, LIST_FORMAT);
    json_object_put(list);
}

static int RemoveFolder(char *path)
{
    if (inotifytools_remove_watch_by_filename(path) == 0) {
        logcImpl(2, "Control/GcodeManager.c:1322", "inotifytools_remove_watch_by_filename failed\n");
    }
    logcImpl(1, "Control/GcodeManager.c:1325", "Delete dir path = %s\n", path);
    RemoveFile(path);
    return 0;
}

static void ReplaceFile(char *path)
{
    char *listPath = NULL;
    if (strstr(path, FileManagerGetMntSDCARDPath()) != NULL) {
        listPath = FileManagerGetLocalGcodeFileInfoPath();
    } else {
        listPath = FileManagerGetUdiskGcodeFileInfoPath();
    }
    struct json_object *list = json_object_from_file(listPath);
    struct json_object *files = GetFolderList(list, path);
    if (files != NULL) {
        RemoveFromList(files, path);
        InsertFirst(files, path);
    }
    json_object_to_file_ext(listPath, list, LIST_FORMAT);
    json_object_put(list);
    multicolor_match_file(listPath, NULL);
}

static int Add3mf(char *path)
{
    AddFile(path);
    return 0;
}

static int Remove3mf(char *path)
{
    char dir[4096];
    __builtin_memset(dir, 0, sizeof(dir));
    strcat(dir, path);
    GcodeManagerTo3mfDir(dir);
    char cmd[4096] = "rm -rf ";
    strcat(cmd, dir);
    system(cmd);
    RemoveFile(path);
    return 0;
}

static int Replace3mf(char *path)
{
    char dir[4096];
    __builtin_memset(dir, 0, sizeof(dir));
    strcat(dir, path);
    GcodeManagerTo3mfDir(dir);
    char cmd[4096] = "rm -rf ";
    strcat(cmd, dir);
    system(cmd);
    ReplaceFile(path);
    return 0;
}

static void DropMissing(struct json_object *list)
{
    for (int i = json_object_array_length(list) - 1; i >= 0; i--) {
        struct json_object *item = json_object_array_get_idx(list, i);
        struct json_object *path = SystemCmdJsonGet(item, "path", json_type_string);
        struct json_object *type = SystemCmdJsonGet(item, "custom_types", json_type_int);
        if (path == NULL || type == NULL) {
            json_object_array_del_idx(list, i, 1);
        } else {
            char *text = (char *)json_object_get_string(path);
            if (access(text, F_OK) != 0) {
                if (json_object_get_int(type) == 3) {
                    char dir[4096] = {0};
                    strcat(dir, text);
                    GcodeManagerTo3mfDir(dir);
                    char cmd[4096] = "rm -rf ";
                    strcat(cmd, dir);
                    system(cmd);
                }
                RemoveFromList(list, text);
            } else if (json_object_get_int(type) == 2) {
                struct json_object *files = SystemCmdJsonGet(item, "file", json_type_string);
                if (files != NULL) {
                    DropMissing(files);
                }
            }
        }
    }
}

static void CleanList(char *path)
{
    char *listPath = NULL;
    if (strstr(path, FileManagerGetMntSDCARDPath()) != NULL) {
        listPath = FileManagerGetLocalGcodeFileInfoPath();
    } else {
        listPath = FileManagerGetUdiskGcodeFileInfoPath();
    }
    struct json_object *list = json_object_from_file(listPath);
    if (list != NULL) {
        DropMissing(list);
        json_object_put(list);
    }
}

static void *UdiskGcodeThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "UdiskGcode");
    logcImpl(1, "Control/GcodeManager.c:1488", "get udisk gcode file info\n");
    CleanList(FileManagerGetMntExUDISKPath());
    ScanDisk(FileManagerGetMntExUDISKPath());
    if (access(FileManagerGetMntExUDISKPath(), F_OK) != 0) {
        char cmd[4096];
        __builtin_memset(cmd, 0, sizeof(cmd));
        snprintf(cmd, sizeof(cmd), "rm -rf %s", FileManagerGetUdiskGcodePath());
        system(cmd);
        __builtin_memset(cmd, 0, sizeof(cmd));
        snprintf(cmd, sizeof(cmd), "rm -rf %s", FileManagerGetDotUdiskGcodePath());
        system(cmd);
        logcImpl(2, "Control/GcodeManager.c:1504", "U disk not detected\n");
        pthread_detach(pthread_self());
        return NULL;
    }
    if (inotifytools_watch_recursively(FileManagerGetMntExUDISKPath(), WATCHED) == 0) {
        logcImpl(2, "Control/GcodeManager.c:1511", "inotifytools_watch_recursively failed\n");
    }
    pthread_detach(pthread_self());
    return NULL;
}

void GcodeManagerSetUdisk(char *path)
{
    if (*path != 0) {
        if (access(FileManagerGetDotUdiskGcodePath(), F_OK) == 0) {
            rename(FileManagerGetDotUdiskGcodePath(), FileManagerGetUdiskGcodePath());
        }
        pthread_t thread;
        int error = pthread_create(&thread, NULL, UdiskGcodeThread, NULL);
        if (error != 0) {
            logcImpl(3, "Control/GcodeManager.c:1537", "create pthread error!\n");
        }
        __builtin_memset(udiskPath, 0, sizeof(udiskPath));
        strcat(udiskPath, FileManagerGetMntExUDISKPath());
    } else {
        if (inotifytools_remove_watch_by_filename(udiskPath) == 0) {
            logcImpl(2, "Control/GcodeManager.c:1547", "inotifytools_remove_watch_by_filename failed\n");
        }
        if (access(FileManagerGetUdiskGcodePath(), F_OK) == 0) {
            rename(FileManagerGetUdiskGcodePath(), FileManagerGetDotUdiskGcodePath());
        }
    }
}

static void *GetGcodeThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "GetGcode");
    logcImpl(1, "Control/GcodeManager.c:1565", "start get gcode file info");
    if (inotifytools_initialize() == 0) {
        logcImpl(2, "Control/GcodeManager.c:1568", "%s\n", strerror(inotifytools_error()));
    }
    while (true) {
        if (ShareStateGetDeviceState().configReady != 0 && access(FileManagerGetMntSDCARDPath(), F_OK) == 0) {
            break;
        }
        usleep(10000);
    }
    logcImpl(1, "Control/GcodeManager.c:1578", "get local gcode file info");
    CleanList(FileManagerGetMntSDCARDPath());
    ScanDisk(FileManagerGetMntSDCARDPath());
    if (inotifytools_watch_recursively(FileManagerGetMntSDCARDPath(), WATCHED) == 0) {
        logcImpl(2, "Control/GcodeManager.c:1584", "inotifytools_watch_recursively failed\n");
    }
    stopped = false;
    while (!stopped) {
        struct inotify_event *event = inotifytools_next_event(1);
        if (event == NULL && stopped) {
            logcImpl(2, "Control/GcodeManager.c:1593", "detected exit signal, exit loop\n");
            break;
        }
        if (event != NULL) {
            char path[4096] = {0};
            snprintf(path, sizeof(path), "%s%s", inotifytools_filename_from_wd(event->wd), event->name);
            if (event->name[0] == '.' && strcmp(event->name, ".gcode") != 0) {
                continue;
            }
            if (GcodeManagerIsUnpackedDir(path)) {
                continue;
            }
            if (event->mask & IN_ISDIR) {
                switch (event->mask) {
                case IN_ISDIR | IN_MOVED_TO:
                case IN_ISDIR | IN_CREATE:
                    AddFolder(path);
                    break;
                case IN_ISDIR | IN_MOVED_FROM:
                case IN_ISDIR | IN_DELETE:
                    RemoveFolder(path);
                    break;
                default:
                    logcImpl(1, "Control/GcodeManager.c:1613", "event->mask = %d\n", event->mask);
                    break;
                }
                continue;
            }
            if (!SystemCmdEndsWith(path, ".gcode") && !SystemCmdEndsWith(path, ".3mf")) {
                continue;
            }
            switch (event->mask) {
            case IN_DELETE:
                logcImpl(1, "Control/GcodeManager.c:1626", "Delete path = %s", path);
                break;
            case IN_MOVED_TO:
                logcImpl(1, "Control/GcodeManager.c:1627", "Move to path = %s", path);
                if (IsListedPath(path) != 0) {
                    event->mask = IN_CLOSE_WRITE;
                    logcImpl(1, "Control/GcodeManager.c:1631", "file exist, change event->mast to IN_CLOSE_WRITE");
                }
                break;
            case IN_MOVED_FROM:
                logcImpl(1, "Control/GcodeManager.c:1634", "Move from path = %s", path);
                break;
            case IN_CLOSE_WRITE:
                logcImpl(1, "Control/GcodeManager.c:1635", "Close write path = %s", path);
                break;
            }
            if (SystemCmdEndsWith(path, ".3mf")) {
                switch (event->mask) {
                case IN_MOVED_FROM:
                case IN_DELETE:
                    Remove3mf(path);
                    break;
                case IN_MOVED_TO:
                    Add3mf(path);
                    break;
                case IN_CLOSE_WRITE:
                    Replace3mf(path);
                    break;
                default:
                    logcImpl(1, "Control/GcodeManager.c:1645", "event->mask = %d\n", event->mask);
                    break;
                }
                continue;
            }
            if (SystemCmdEndsWith(path, ".gcode")) {
                switch (event->mask) {
                case IN_MOVED_FROM:
                case IN_DELETE:
                    RemoveFile(path);
                    break;
                case IN_MOVED_TO:
                    AddFile(path);
                    break;
                case IN_CLOSE_WRITE:
                    ReplaceFile(path);
                    break;
                default:
                    logcImpl(1, "Control/GcodeManager.c:1657", "event->mask = %d\n", event->mask);
                    break;
                }
                continue;
            }
        }
        multicolor_match_file(NULL, NULL);
        RecheckNozzle();
    }
    inotifytools_cleanup();
    return NULL;
}

void GcodeManagerRecheckNozzle(void)
{
    nozzleChanged = true;
}

static void RecheckFile(struct json_object *file, double nozzle)
{
    struct json_object *name = json_object_object_get(file, "name");
    if (name == NULL) {
        return;
    }
    const char *text = json_object_get_string(name);
    struct json_object *validationCompleted = json_object_object_get(file, "validation_completed");
    if (validationCompleted == NULL || json_object_get_boolean(validationCompleted) == 0) {
        logcImpl(1, "Control/GcodeManager.c:1705", "  文件 %s: 初始校验未完成，跳过重新校验（避免竞态）", text);
        return;
    }
    struct json_object *nozzleDiameterFromFile = json_object_object_get(file, "nozzle_diameter_from_file");
    if (nozzleDiameterFromFile == NULL) {
        return;
    }
    double fileNozzle = json_object_get_double(nozzleDiameterFromFile);
    if (fileNozzle <= 0.0) {
        logcImpl(1, "Control/GcodeManager.c:1716", "  文件 %s: 无喷嘴直径信息，跳过校验", text);
        return;
    }
    struct json_object *fileCheckResult = json_object_object_get(file, "fileCheckResult");
    int oldResult = fileCheckResult != NULL ? json_object_get_int(fileCheckResult) : 0;
    int nozzleResult = 0;
    if (fabs(fileNozzle - nozzle) > 0.001) {
        nozzleResult = 3;
        logcImpl(1, "Control/GcodeManager.c:1729", "  文件 %s: FAIL - 喷嘴直径不匹配 (文件: %.3f mm, 设备: %.3f mm)",
                 text, fileNozzle, nozzle);
    } else {
        nozzleResult = 0;
        logcImpl(1, "Control/GcodeManager.c:1732", "  文件 %s: PASS - 喷嘴直径匹配: %.3f mm", text, nozzle);
    }
    int result = oldResult;
    if (nozzleResult == 3) {
        if (oldResult == 0 || oldResult > 2) {
            result = 3;
            if (oldResult != 3) {
                logcImpl(1, "Control/GcodeManager.c:1757", "  [更新] 设置喷嘴直径错误: %d -> 3", oldResult);
            } else {
                logcImpl(1, "Control/GcodeManager.c:1759", "  [保持] 喷嘴直径错误: 3");
            }
        } else {
            result = oldResult;
            logcImpl(2, "Control/GcodeManager.c:1764", "  [优先级保护] 保持更高优先级错误: %d (喷嘴直径错误被忽略)",
                     oldResult);
        }
    } else if (oldResult == 3) {
        result = 0;
        logcImpl(1, "Control/GcodeManager.c:1771", "  [清除] 喷嘴直径现在匹配，清除错误: 3 -> 0");
    } else {
        result = oldResult;
        if (oldResult != 0) {
            logcImpl(1, "Control/GcodeManager.c:1776", "  [保持] 喷嘴直径匹配，保持其他字段错误: %d", oldResult);
        } else {
            logcImpl(1, "Control/GcodeManager.c:1778", "  [保持] 喷嘴直径匹配，文件校验通过: 0");
        }
    }
    json_object_object_add(file, "fileCheckResult", json_object_new_int(result));
}

static void RecheckList(struct json_object *list, double nozzle, unsigned int *count)
{
    if (list == NULL || !json_object_is_type(list, json_type_array)) {
        return;
    }
    int length = json_object_array_length(list);
    for (int i = 0; i < length; i++) {
        struct json_object *item = json_object_array_get_idx(list, i);
        struct json_object *type = json_object_object_get(item, "type");
        if (type != NULL && json_object_get_int(type) == 4) {
            struct json_object *files = json_object_object_get(item, "file");
            RecheckList(files, nozzle, count);
        } else {
            RecheckFile(item, nozzle);
            if (count != NULL) {
                (*count)++;
            }
        }
    }
}

static void RecheckNozzle(void)
{
    if (!nozzleChanged) {
        return;
    }
    double nozzle = (double)ShareStateGetUpdataPara().nozzleDiameter / 1000.0;
    logcImpl(1, "Control/GcodeManager.c:1837", "========== 开始批量重新校验喷嘴直径 ==========");
    logcImpl(1, "Control/GcodeManager.c:1838", "设备真实喷嘴直径: %.3f mm", nozzle);
    unsigned int count = 0;
    pthread_mutex_lock(&listLock);
    char *localList = FileManagerGetLocalGcodeFileInfoPath();
    if (localList != NULL && access(localList, F_OK) == 0) {
        logcImpl(1, "Control/GcodeManager.c:1848", "重新校验本地文件...");
        struct json_object *local = json_object_from_file(localList);
        if (local != NULL) {
            RecheckList(local, nozzle, &count);
            json_object_to_file_ext(localList, local, LIST_FORMAT);
            json_object_put(local);
        }
    }
    char *udiskList = FileManagerGetUdiskGcodeFileInfoPath();
    if (udiskList != NULL && access(udiskList, F_OK) == 0) {
        logcImpl(1, "Control/GcodeManager.c:1861", "重新校验U盘文件...");
        struct json_object *udisk = json_object_from_file(udiskList);
        if (udisk != NULL) {
            RecheckList(udisk, nozzle, &count);
            json_object_to_file_ext(udiskList, udisk, LIST_FORMAT);
            json_object_put(udisk);
        }
    }
    pthread_mutex_unlock(&listLock);
    logcImpl(1, "Control/GcodeManager.c:1874", "========== 喷嘴直径重新校验完成，共处理 %u 个文件 ==========", count);
    nozzleChanged = false;
}

void GcodeManagerInit(void)
{
    pthread_mutex_init(&listLock, NULL);
    pthread_mutex_init(&unpackLock, NULL);
    pthread_t thread;
    pthread_create(&thread, NULL, GetGcodeThread, NULL);
}

int GcodeManagerStop(void)
{
    stopped = true;
    return 0;
}
