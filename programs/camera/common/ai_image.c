/* The pictures the camera programs store for the detection of print failures and for the flow test.
   cam_sub_app 1.1.8.0, 0x14e28-0x15880. GPLv3. */
#include "ai_image.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define IMAGE_FOLDER "/mnt/UDISK/ai_image"
#define GROUP_FOLDER "/mnt/UDISK/ai_image/flowdetect_img"
#define GROUP_NAME "FlowIrImage"

/* dirent.h declares it for _GNU_SOURCE alone, and with that sscanf would be another function than stock's. */
int versionsort(const struct dirent **a, const struct dirent **b);

static char image_name[255];

const char *ai_get_main_filename(void)
{
    if (image_name[0] != 0) {
        return image_name;
    }
    return "main_capture.bmp";
}

void ai_set_main_filename(const char *path)
{
    if (path == NULL || path[0] == 0) {
        image_name[0] = 0;
        return;
    }
    const char *name = strrchr(path, '/');
    if (name != NULL) {
        name++;
    } else {
        name = path;
    }
    strncpy(image_name, name, sizeof(image_name) - 1);
    image_name[sizeof(image_name) - 1] = 0;
}

int save_ai_image_pid(const char *path)
{
    char text[256];
    memset(text, 0, sizeof(text) - 1);
    int pid = getpid();
    sprintf(text, "%d", pid);
    printf("ai_image pidNo = %s\n", text);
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

int init_ai_image_file(ai_image_t *image)
{
    DIR *dir = NULL;
    dir = opendir(IMAGE_FOLDER);
    if (dir == NULL) {
        mkdir(IMAGE_FOLDER, 0755);
    }
    closedir(dir);
    if (image->path[0] == 0) {
        sprintf(image->path, "%s/%s", IMAGE_FOLDER, "main_capture.bmp");
    }
    int fd = open(image->path, O_RDWR | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) {
        printf("open %s failed!\n", image->path);
    }
    close(fd);
    if (image->pid_file[0] == 0) {
        strcpy(image->pid_file, "/var/run/main_ai_image.pid");
    }
    int ret = save_ai_image_pid(image->pid_file);
    if (ret < 0) {
        printf("save ai pid %s failed!\n", image->pid_file);
    }
    return fd >= 0 && ret == 0;
}

int uninit_ai_image_file(ai_image_t *image)
{
    if (image->fd >= 0) {
        close(image->fd);
    }
    return 0;
}

int write_ai_image_file(ai_image_t *image, const void *data, size_t size)
{
    int ret = 0;
    int fd = 0;
    fd = open(image->path, O_RDWR | O_CREAT | O_APPEND, 0666);
    if (fd < 0) {
        printf("open %s failed!\n", image->path);
        ret = fd;
        goto end;
    }
    if (data == NULL) {
        printf("buf is NULL, will not write!\n");
        ret = -1;
        goto end;
    }
    ret = write(fd, data, size);
    if (ret < 0) {
        printf("write %s failed with error(%s)!\n", image->path, strerror(errno));
    }
    fsync(fd);
    close(fd);
end:
    return ret;
}

int init_ai_image_group(ai_image_t *image)
{
    DIR *dir = NULL;
    dir = opendir(IMAGE_FOLDER);
    if (dir == NULL) {
        mkdir(IMAGE_FOLDER, 0755);
    }
    closedir(dir);
    dir = opendir(GROUP_FOLDER);
    if (dir == NULL) {
        mkdir(GROUP_FOLDER, 0755);
    }
    closedir(dir);
    if (image->path[0] == 0) {
        snprintf(image->path, sizeof(image->path), "%s/%s%s", GROUP_FOLDER, GROUP_NAME, "%d.jpg");
    }
    if (image->pid_file[0] == 0) {
        strcpy(image->pid_file, "/var/run/sub_ai_image.pid");
    }
    int ret = save_ai_image_pid(image->pid_file);
    if (ret < 0) {
        printf("save ai pid %s failed!\n", image->pid_file);
    }
    return ret == 0;
}

int uninit_ai_image_group(ai_image_t *image)
{
    (void)image;
    return 0;
}

static int is_group_image(const struct dirent *entry)
{
    if (entry->d_name[0] == '.') {
        return 0;
    }
    if (strncmp(GROUP_NAME, entry->d_name, strlen(GROUP_NAME)) == 0) {
        return 1;
    }
    return 0;
}

static int next_group_number(void)
{
    struct dirent **names;
    char text[256];
    memset(text, 0, sizeof(text) - 1);
    int i = 0;
    int number = 0;
    int count = scandir(GROUP_FOLDER, &names, is_group_image, versionsort);
    if (count <= 0) {
        printf("scandir num = %d\n", count);
    } else {
        for (i = 0; i < count; i++) {
            if (i == count - 1) {
                sprintf(text, "%s", names[i]->d_name);
            }
            free(names[i]);
        }
        free(names);
        if (sscanf(text, GROUP_NAME "%d.jpg", &number) != 0) {
            number++;
        }
    }
    return number;
}

int write_ai_image_group(ai_image_t *image, const void *data, size_t size)
{
    int ret = 0;
    int fd = 0;
    char path[4096];
    memset(path, 0, sizeof(path));
    unsigned int number = next_group_number();
    sprintf(path, image->path, number);
    fd = open(path, O_RDWR | O_CREAT, 0666);
    if (fd < 0) {
        printf("open %s failed!\n", path);
        ret = fd;
        goto end;
    }
    if (data == NULL) {
        printf("buf is NULL, will not write!\n");
        ret = -1;
        goto end;
    }
    ret = write(fd, data, size);
    if (ret < 0) {
        printf("write %s failed with error(%s)!\n", image->path, strerror(errno));
    }
    fsync(fd);
    close(fd);
end:
    return ret;
}
