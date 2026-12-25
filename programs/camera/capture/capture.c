/* capture 1.1.8.0, 0x1092c-0x10fb4: asks a running camera program for one picture of a time-lapse, or for one second of
   pictures, and waits until it is stored. GPLv3. */
#include "shm.h"

#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define ONE_PICTURE 1
#define ONE_SECOND 2 /* the camera program writes another number when it is done */

int checkThePid(int pid)
{
    int ret;
    FILE *fp = NULL;
    int count = 0;
    char text[256];
    memset(text, 0, sizeof(text) - 1);
    ret = -1;

    sprintf(text, "ps | grep %d | grep -v grep | wc -l", pid);
    fp = popen(text, "r");
    if (fp == NULL) {
        ret = -1;
        goto end;
    }
    if (fgets(text, sizeof(text) - 1, fp) == NULL) {
        goto end;
    }
    count = atoi(text);
    if (count <= 0) {
        ret = -1;
        goto end;
    }
    ret = 0;
end:
    if (fp != NULL) {
        fclose(fp);
    }
    return ret;
}

void usage(const char *name)
{
    printf("\nUsage: %s <cam_type> [one_second]\n", name);
    printf("\ncam_type: 0 means main camera,\n");
    printf("          1 means sub camera.\n");
    printf("\none_second: 0 means only one frame\n");
    printf("          1 means will capture continue one second frames.\n");
}

int main(int argc, char *argv[])
{
    char text[256];
    char pid_file[256];
    char shm_name[256];
    memset(text, 0, sizeof(text) - 1);
    memset(pid_file, 0, sizeof(pid_file) - 1);
    memset(shm_name, 0, sizeof(shm_name) - 1);
    int ret = 0;
    int count = 0;
    unsigned int cam_type = 0;
    bool one_second = false;

    if (argc == 2) {
        cam_type = atoi(argv[1]);
        if (cam_type > 1) {
            cam_type = 0;
        }
    } else if (argc == 3) {
        cam_type = atoi(argv[1]);
        if (cam_type > 1) {
            cam_type = 0;
        }
        int value = atoi(argv[2]);
        if (value == 1) {
            one_second = true;
        }
    } else {
        printf("input params error!\n");
        usage(argv[0]);
        return -1;
    }

    if (cam_type == 0) {
        strcpy(pid_file, "/var/run/main_timelapse.pid");
        strcpy(shm_name, "main_timelapse");
    } else {
        strcpy(pid_file, "/var/run/sub_timelapse.pid");
        strcpy(shm_name, "sub_timelapse");
    }

    int fd = open(pid_file, O_RDONLY);
    if (fd < 0) {
        printf("%d", -EIO);
        return -1;
    }
    read(fd, text, sizeof(text) - 1);
    int pid = atoi(text);
    close(fd);

    checkThePid(pid);
    ipc_shm_t *shm = ipc_shm_alloc(shm_name, 1);
    if (shm == NULL) {
        printf("%d", -EIO);
        return -1;
    }
    if (checkThePid(pid) != 0) {
        printf("%d", -EIO);
        return -1;
    }

    memset(text, 0, sizeof(text) - 1);
    if (one_second) {
        text[0] = ONE_SECOND;
    } else {
        text[0] = ONE_PICTURE;
    }
    int written = ipc_write_data(shm, text, 1);
    if (written < 0) {
        printf("%d", -EINTR);
        return -1;
    }

    if (one_second) {
        do {
            count++;
            if (count > 300) {
                ret = -EIO;
                break;
            }
            usleep(10000);
            if (ipc_read_data(shm, text, 1) < 0) {
                printf("%d", -EINTR);
                return -1;
            }
            ret = text[0];
        } while (ret == ONE_SECOND);
    } else {
        do {
            count++;
            if (count > 300) {
                ret = -EIO;
                break;
            }
            usleep(10000);
            if (ipc_read_data(shm, text, 1) < 0) {
                printf("%d", -EINTR);
                return -1;
            }
            ret = text[0];
        } while (ret == ONE_PICTURE);
    }

    text[0] = 0;
    written = ipc_write_data(shm, text, 1);
    if (written < 0) {
        printf("%d", -EINTR);
        return -1;
    }
    usleep(1000);
    printf("%d", ret);
    ipc_shm_release_part(shm);
    return ret;
}
