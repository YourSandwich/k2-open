/* Files of one folder by the beginning of their names. GPLv3. */
#include "file_utils.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "logc.h"

int delete_files_with_prefix(const char *folder, const char *prefix, const char *keep)
{
    DIR *dir = opendir(folder);
    if (dir == NULL) {
        perror("Error opening directory");
        return 0;
    }
    int deleted = 0;
    size_t length = strlen(prefix);
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        if (keep != NULL && strcmp(entry->d_name, keep) == 0) {
            continue;
        }
        if (strncmp(entry->d_name, prefix, length) != 0) {
            continue;
        }
        char path[1024];
        snprintf(path, sizeof(path), "%s/%s", folder, entry->d_name);
        struct stat info;
        if (stat(path, &info) == 0 && S_ISREG(info.st_mode)) {
            if (unlink(path) == 0) {
                logcImpl(1, "utils/file_utils.cpp:55", "%s Deleted file: %s\n", __func__, path);
                deleted++;
            } else {
                logcImpl(3, "utils/file_utils.cpp:58", "%s Failed to delete file: %s\n", __func__, path);
            }
        }
    }
    closedir(dir);
    return deleted;
}
