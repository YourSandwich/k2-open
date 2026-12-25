/* Asks a running camera program for a picture and prepares it for the detection of print failures: a bitmap of the main camera, a checked
   JPEG of the sub camera. ai_capture 1.1.8.0, 0x11a34-0x12d0c; libai_capture.so, 0x2350-0x3628. GPLv3. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include <jpeglib.h>

#include "ai_image.h"
#include "decode_h264.h"
#include "shm.h"

#define IMAGE_FOLDER "/mnt/UDISK/ai_image"
#define DEBUG_FOLDER "/mnt/UDISK/ai_image/main_debug"
#define GROUP_FOLDER "/mnt/UDISK/ai_image/flowdetect_img"
#define DEBUG_NAME "main_capture"
#define GROUP_NAME "FlowIrImage"

/* What the shared byte says: this program writes what it wants and waits for another value. */
enum { REQUEST_DONE, REQUEST_PICTURE, REQUEST_PICTURES };

/* dirent.h declares it for _GNU_SOURCE alone, and with that sscanf would be another function than stock's. */
int versionsort(const struct dirent **a, const struct dirent **b);

struct my_error_mgr {
    struct jpeg_error_mgr pub;
    jmp_buf setjmp_buffer;
};

void my_error_exit(j_common_ptr cinfo)
{
    struct my_error_mgr *error = (struct my_error_mgr *)cinfo->err;
    (*cinfo->err->output_message)(cinfo);
    longjmp(error->setjmp_buffer, 1);
}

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

static int is_debug_image(const struct dirent *entry)
{
    if (entry->d_name[0] == '.') {
        return 0;
    }
    if (strncmp(DEBUG_NAME, entry->d_name, strlen(DEBUG_NAME)) == 0) {
        return 1;
    }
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

static int next_debug_number(const char *folder)
{
    struct dirent **names;
    char text[256];
    memset(text, 0, sizeof(text) - 1);
    char name[256];
    memset(name, 0, sizeof(name) - 1);
    int i = 0;
    int number = 0;
    int count = scandir(folder, &names, is_debug_image, versionsort);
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
        if (sscanf(text, "%[a-zA-Z]%d", name, &number) != 0) {
            number++;
        }
    }
    return number;
}

static int next_group_number(const char *folder)
{
    struct dirent **names;
    char text[256];
    memset(text, 0, sizeof(text) - 1);
    char name[256];
    memset(name, 0, sizeof(name) - 1);
    int i = 0;
    int number = 0;
    int count = scandir(folder, &names, is_group_image, versionsort);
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
        if (sscanf(text, "%[a-zA-Z]%d", name, &number) != 0) {
            number++;
        }
    }
    return number;
}

static int keep_debug_image(void)
{
    DIR *dir = NULL;
    char from[4096];
    memset(from, 0, sizeof(from));
    char to[4096];
    memset(to, 0, sizeof(to));
    char command[8192];
    memset(command, 0, sizeof(command));
    unsigned int number = 0;
    dir = opendir(IMAGE_FOLDER);
    if (dir == NULL) {
        mkdir(IMAGE_FOLDER, 0755);
    }
    closedir(dir);
    dir = opendir(DEBUG_FOLDER);
    if (dir == NULL) {
        mkdir(DEBUG_FOLDER, 0755);
    }
    closedir(dir);
    number = next_debug_number(DEBUG_FOLDER);
    sprintf(from, "%s/%s", IMAGE_FOLDER, ai_get_main_filename());
    sprintf(to, "%s/%s%d.bmp", DEBUG_FOLDER, DEBUG_NAME, number);
    sprintf(command, "cp %s %s", from, to);
    system(command);
    return 0;
}

/* Reads the newest picture of the sub camera to its end and removes it when it is damaged. */
static int check_group_image(void)
{
    int ret = 0;
    DIR *dir = NULL;
    char path[4096];
    memset(path, 0, sizeof(path));
    int number = 0;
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
    number = next_group_number(GROUP_FOLDER);
    number--;
    if (number >= 0) {
        sprintf(path, "/mnt/UDISK/ai_image/flowdetect_img/%s%d.jpg", GROUP_NAME, number);

        struct my_error_mgr jerr;
        struct jpeg_decompress_struct cinfo;
        FILE *infile;
        JSAMPARRAY buffer;
        int row_stride;
        infile = fopen(path, "rb");
        if (infile == NULL) {
            printf("can't open %s\n", path);
            return -1;
        }
        cinfo.err = jpeg_std_error(&jerr.pub);
        jerr.pub.error_exit = my_error_exit;
        if (setjmp(jerr.setjmp_buffer)) {
            jpeg_destroy_decompress(&cinfo);
            fclose(infile);
            return -1;
        }
        jpeg_create_decompress(&cinfo);
        jpeg_stdio_src(&cinfo, infile);
        (void)jpeg_read_header(&cinfo, TRUE);
        (void)jpeg_start_decompress(&cinfo);
        row_stride = cinfo.output_width * cinfo.output_components;
        buffer = (*cinfo.mem->alloc_sarray)((j_common_ptr)&cinfo, JPOOL_IMAGE, row_stride, 1);
        while (cinfo.output_scanline < cinfo.output_height) {
            (void)jpeg_read_scanlines(&cinfo, buffer, 1);
        }
        if (cinfo.err->num_warnings != 0) {
            ret = -1;
        }
        (void)jpeg_finish_decompress(&cinfo);
        jpeg_destroy_decompress(&cinfo);
        fclose(infile);
        if (ret != 0) {
            printf("remove it!\n");
            remove(path);
        }
    } else {
        ret = -1;
    }
    return ret;
}

int ai_snapshot(unsigned int cam_type)
{
    char text[256];
    memset(text, 0, sizeof(text) - 1);
    char pid_file[256];
    memset(pid_file, 0, sizeof(pid_file) - 1);
    char shm_name[256];
    memset(shm_name, 0, sizeof(shm_name) - 1);
    int ret = 0;
    int count = 0;
    int lock = -1;
    bool is_main = false;
    bool is_sub = false;
    char path[4096] = {0};
    ipc_shm_t *shm = NULL;
    const char *lock_file = cam_type == 0 ? "/var/run/main_ai_snapshot.lock" : "/var/run/sub_ai_snapshot.lock";
    lock = open(lock_file, O_RDWR | O_CREAT, 0644);
    if (lock < 0) {
        printf("open lock file failed: %s\n", strerror(errno));
        return -1;
    }
    if (flock(lock, LOCK_EX) < 0) {
        printf("flock failed: %s\n", strerror(errno));
        close(lock);
        return -1;
    }
    if (cam_type == 0) {
        strcpy(pid_file, "/var/run/main_ai_image.pid");
        strcpy(shm_name, "main_ai_image");
        is_main = true;
    } else {
        strcpy(pid_file, "/var/run/sub_ai_image.pid");
        strcpy(shm_name, "sub_ai_image");
        is_sub = true;
    }

    int fd = open(pid_file, O_RDONLY);
    if (fd < 0) {
        printf("open pid_file failed!\n");
        ret = -1;
        goto end;
    }
    read(fd, text, sizeof(text) - 1);
    int pid = atoi(text);
    close(fd);
    if (checkThePid(pid) == 0) {
        printf("the pid is alive...!\n");
    }
    shm = ipc_shm_alloc(shm_name, 1);
    if (shm == NULL) {
        printf("ipc_shm_alloc failed!\n");
        ret = -1;
        goto end;
    }
    if (checkThePid(pid) != 0) {
        printf("checkThePid failed!\n");
        ret = -1;
        goto end;
    }
    text[0] = REQUEST_DONE;
    if (is_main) {
        text[0] = REQUEST_PICTURES;
    } else {
        text[0] = REQUEST_PICTURE;
    }
    int written = ipc_write_data(shm, text, 1);
    if (written < 0) {
        printf("ipc_write_data failed!\n");
        ret = -1;
        goto end;
    }
    if (is_main) {
        do {
            count++;
            if (count > 300) {
                ret = -3;
                break;
            }
            usleep(10000);
            if (ipc_read_data(shm, text, 1) < 0) {
                printf("%d", -2);
                ret = -1;
                goto end;
            }
            ret = text[0];
        } while (ret == REQUEST_PICTURES);
    } else {
        do {
            count++;
            if (count > 300) {
                ret = -3;
                break;
            }
            usleep(10000);
            if (ipc_read_data(shm, text, 1) < 0) {
                printf("ipc_read_data failed!\n");
                ret = -1;
                goto end;
            }
            ret = text[0];
        } while (ret == REQUEST_PICTURE);
    }
    text[0] = REQUEST_DONE;
    written = ipc_write_data(shm, text, 1);
    if (written < 0) {
        printf("ipc_write_data failed!\n");
        ret = -1;
        goto end;
    }

    if (is_main) {
        ret = decode_h264_to_nv21();
        sprintf(path, "%s/%s", IMAGE_FOLDER, "main_capture.h264");
        remove(path);
        memset(path, 0, strlen(path));
        ret = convert_nv21_to_bmp();
        sprintf(path, "%s/%s", IMAGE_FOLDER, "main_capture.nv21");
        remove(path);
        if (ret == 0 && access("/mnt/UDISK/main_debug_save", F_OK) == 0) {
            keep_debug_image();
        }
    }
    if (is_sub && ret == 0) {
        if (check_group_image() != 0) {
            ret = -3;
        }
    }
    printf("flag = %d\n", ret);
end:
    if (shm != NULL) {
        ipc_shm_release_part(shm);
    }
    flock(lock, LOCK_UN);
    close(lock);
    return ret;
}

static void usage(const char *name)
{
    printf("\nUsage: %s <cam_type> [filename]\n", name);
    printf("\ncam_type: 0 means main camera,\n");
    printf("          1 means sub camera.\n");
    printf("filename: optional bmp filename (default: %s), for main camera only.\n", "main_capture.bmp");
}

int main(int argc, char *argv[])
{
    unsigned int cam_type = 0;
    const char *filename = "main_capture.bmp";
    if (argc > 1 && argc <= 3) {
        cam_type = atoi(argv[1]);
        if (cam_type > 1) {
            cam_type = 0;
        }
        if (argc == 3) {
            filename = argv[2];
        }
        ai_set_main_filename(filename);
        int ret = ai_snapshot(cam_type);
        return ret;
    } else {
        printf("input params error!\n");
        usage(argv[0]);
        return -1;
    }
}
