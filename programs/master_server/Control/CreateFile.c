/* An empty file with the folders above it; nothing in master-server calls it. GPLv3. */
#include "CreateFile.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int CreateFolders(char *path)
{
    char *next = NULL;
    char folder[512];
    snprintf(folder, sizeof(folder), "%s", path);
    size_t length = strlen(folder);
    if (folder[length - 1] == '/') {
        folder[length - 1] = 0;
    }
    for (next = folder + 1; *next != 0; next++) {
        if (*next == '/') {
            *next = 0;
            if (access(folder, F_OK) != 0 && mkdir(folder, 0755) != 0 && errno != EEXIST) {
                perror("mkdir");
                return -1;
            }
            *next = '/';
        }
    }
    if (access(folder, F_OK) != 0 && mkdir(folder, 0755) != 0 && errno != EEXIST) {
        perror("mkdir");
        return -1;
    }
    return 0;
}

int CreateFile(char *path)
{
    char folder[512];
    snprintf(folder, sizeof(folder), "%s", path);
    char *slash = strrchr(folder, '/');
    if (slash != NULL) {
        *slash = 0;
        if (CreateFolders(folder) != 0) {
            return -1;
        }
    }
    if (access(path, F_OK) != 0) {
        FILE *file = fopen(path, "w");
        if (file == NULL) {
            perror("fopen");
            return -1;
        }
        fclose(file);
        printf("file has been create: %s\n", path);
    } else {
        printf("file has been exists: %s\n", path);
    }
    return 0;
}
