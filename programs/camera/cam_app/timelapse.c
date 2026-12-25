/* The time-lapse film: one H.264 file that grows by a picture at a time. cam_app 1.1.8.0, 0x171b8-0x176f0. GPLv3. */
#include "timelapse.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define TIMELAPSE_FOLDER "/mnt/UDISK/timelapse"
#define TIMELAPSE_LIMIT (300 * 1024 * 1024)

/* Stock asks whether an array is there instead of whether it is empty: the two defaults are never taken. */
#pragma GCC diagnostic ignored "-Waddress"

static int save_pid(const char *path)
{
    char text[256];
    memset(text, 0, sizeof(text) - 1);
    int pid = getpid();
    sprintf(text, "%d", pid);
    printf("timelapse pidNo = %s\n", text);
    int fd = open(path, O_RDWR | O_CREAT, 0666);
    if (fd < 0) {
        printf("open %s failed!\n", path);
        return -1;
    }
    write(fd, text, strlen(text) + 1);
    fsync(fd);
    close(fd);
    return 0;
}

int init_timelapse_file(timelapse_t *timelapse)
{
    DIR *dir = NULL;
    dir = opendir(TIMELAPSE_FOLDER);
    if (dir == NULL) {
        mkdir(TIMELAPSE_FOLDER, 0755);
    }
    closedir(dir);
    if (timelapse->path == NULL) {
        sprintf(timelapse->path, "%s/%s", TIMELAPSE_FOLDER, "main_output.h264");
    }
    int fd = open(timelapse->path, O_RDWR | O_CREAT | O_APPEND, 0666);
    if (fd < 0) {
        printf("open %s failed!\n", timelapse->path);
    }
    timelapse->fd = fd;
    if (timelapse->pid_file == NULL) {
        strcpy(timelapse->pid_file, "/var/run/main_timelapse.pid");
    }
    int ret = save_pid(timelapse->pid_file);
    if (ret < 0) {
        printf("save timelapse pid %s failed!\n", timelapse->pid_file);
    }
    return fd >= 0 && ret == 0;
}

int uninit_timelapse_file(timelapse_t *timelapse)
{
    if (timelapse->fd >= 0) {
        close(timelapse->fd);
    }
    return 0;
}

/* Opens the file again when somebody removed it. */
int write_timelapse_file(timelapse_t *timelapse, const void *data, size_t size)
{
    int ret = 0;
    int fd = timelapse->fd;
    if (access(timelapse->path, F_OK) != 0) {
        if (fd >= 0) {
            close(fd);
        }
        fd = open(timelapse->path, O_RDWR | O_CREAT, 0666);
        if (fd < 0) {
            printf("open %s failed!\n", timelapse->path);
            ret = fd;
            timelapse->fd = -1;
            goto end;
        }
        timelapse->fd = fd;
    } else if (fd == -1) {
        fd = open(timelapse->path, O_RDWR | O_APPEND, 0666);
        if (fd < 0) {
            printf("open %s failed!\n", timelapse->path);
            ret = fd;
            timelapse->fd = -1;
            goto end;
        }
        timelapse->fd = fd;
    }
    if (data == NULL) {
        printf("buf is NULL, will not write!\n");
        ret = -1;
        goto end;
    }
    struct stat st;
    if (fstat(fd, &st) < 0) {
        printf("get file stat fail, will not write!\n");
        ret = -1;
        goto end;
    }
    if (st.st_size > TIMELAPSE_LIMIT) {
        printf("over timelase file size limit %d Bytes, will not write!\n", TIMELAPSE_LIMIT);
        ret = -1;
        goto end;
    }
    ret = write(fd, data, size);
    if (ret < 0) {
        printf("write %s failed with error(%s)!\n", timelapse->path, strerror(errno));
    }
    fsync(fd);
end:
    return ret;
}
