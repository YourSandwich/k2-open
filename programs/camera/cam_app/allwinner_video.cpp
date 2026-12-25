/* cam_app's own file: reads the H.264 pictures of a USB camera, hands each to the cloud's video program, and stores some when capture
   or ai_capture asks for them. cam_app 1.1.8.0, 0x123b8-0x15950. GPLv3. */
#include "log.h"

#include <iostream>

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

#include <json-c/json.h>
#include <linux/videodev2.h>

#include "../libdelivery/include/deliveryStation.h"
#include "h264_sps.h"
#include "timelapse.h"
#include "ai_image.h"
#include "cam_support.h"
#include "shm.h"

#define LOG_FILE "allwinner_video.cpp"
#define BUFFER_COUNT 3
#define DELIVERY_STATION 100
#define TOPIC_PICTURE 10000

typedef enum { MAIN_CAMERA, SUB_CAMERA } camera_type_t;
enum { NAL_SPS = 7, NAL_PPS = 8 };
enum { PICTURE_WITH_HEADERS, PICTURE_DIFFERENCE, PICTURE_UNKNOWN };
/* What the shared bytes say: another program writes what it wants and waits for another value. */
enum { REQUEST_DONE, REQUEST_PICTURE, REQUEST_PICTURES };

typedef struct {
    void *start;
    size_t length;
} buffer_t;

camera_type_t type = MAIN_CAMERA;
int model = 0;
static bool check_model = false;

static void usage(void)
{
    printf("Usage: cam_app [OPTIONS]\n\n"
           "Options:\n"
           " -i                             input video node\n"
           " -t                             main or sub camera\n"
           " -w                             pic width\n"
           " -h                             pic height\n"
           " -f                             pic framerate\n"
           " -H                             help\n\n");
}

long long get_time_us(void)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    return now.tv_sec * 1000000 + now.tv_usec;
}

/* Which of the known cameras this is, from the file that cam_util writes: 0, or -1 when it is none of them. */
static int get_camera_model(void)
{
    int ret = 0;
    struct json_object *version;
    struct json_object *camera = NULL;
    struct json_object *manufactory;
    const char *name;
    version = json_object_from_file("/tmp/.cam_version");
    if (version == NULL) {
        LOG(ERROR, 72, "open file %s failed!", "/tmp/.cam_version");
        ret = -1;
        goto end;
    }
    LOG(INFO, 77, "fw_info json file: %s", json_object_to_json_string(version));
    if (type == MAIN_CAMERA) {
        camera = json_object_object_get(version, "main_cam");
    } else {
        camera = json_object_object_get(version, "sub_cam");
    }
    if (camera == NULL) {
        LOG(ERROR, 85, "get object %s failed!", type == MAIN_CAMERA ? "main_cam" : "sub_cam");
        ret = -1;
        goto end;
    }
    manufactory = json_object_object_get(camera, "manufactory");
    if (manufactory == NULL) {
        LOG(ERROR, 91, "get object manufactory failed!");
        ret = -1;
        goto end;
    }
    name = json_object_get_string(manufactory);
    if (name == NULL) {
        LOG(ERROR, 97, "get object manufactory value failed!");
        ret = -1;
        goto end;
    }
    ret = -1;
    for (int i = 0; (unsigned int)i < sizeof(cam_support_list) / sizeof(cam_support_list[0]); i++) {
        if (strcmp(name, cam_support_list[i].name) == 0) {
            model = cam_support_list[i].model;
            ret = 0;
            break;
        }
    }
    if (ret == -1) {
        LOG(ERROR, 112, "Camera %s not supported!", name);
    }
end:
    if (version != NULL) {
        json_object_put(version);
    }
    return ret;
}

static void signal_handler(int sig)
{
    LOG(INFO, 127, "Get signal: %s", strsignal(sig));
    if (type == MAIN_CAMERA) {
        system("ubus call camera set_state '{\"type\": 0,  \"online\": 0}'");
    } else {
        system("ubus call camera set_state '{\"type\": 1,  \"online\": 0}'");
    }
    CrLogClose();
    exit(1);
}

static int xioctl(int fd, unsigned long request, void *arg)
{
    int ret;
    do {
        ret = ioctl(fd, request, arg);
    } while (ret == -1 && errno == EINTR);
    if (ret == -1) {
        LOG(ERROR, 148, "%s(%lu): error %d, %s", __func__, _IOC_NR(request), errno, strerror(errno));
    }
    return ret;
}

/* 1 when a picture is there, 0 after the time is over, -1 on an error. */
static int wait_buffer(int fd, int milliseconds)
{
    struct timeval time;
    time.tv_sec = milliseconds / 1000;
    time.tv_usec = (milliseconds % 1000) * 1000;
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(fd, &fds);
    int ret = select(fd + 1, &fds, NULL, NULL, milliseconds != -1 ? &time : NULL);
    if (ret == -1) {
        return -1;
    } else if (ret == 0) {
        return 0;
    }
    return 1;
}

/* Takes a filled buffer out of the driver's queue: -1 when none came, -2 when the camera is gone. */
static int read_frame(int fd, struct v4l2_buffer *buf, int milliseconds)
{
    int ret = wait_buffer(fd, milliseconds);
    if (ret < 0) {
        LOG(ERROR, 176, "failed to [%s]: %s", "wait buffer", strerror(errno));
        return -1;
    } else if (ret == 0) {
        LOG(ERROR, 180, "failed to [%s]: %s", "wait buffer", "timeout");
        return -1;
    }
    ret = xioctl(fd, VIDIOC_DQBUF, buf);
    if (ret < 0) {
        ret = -2;
    }
    return ret;
}

static int set_frame_rate(int fd, int *fps)
{
    int ret = 0;
    struct v4l2_streamparm parm;
    memset(&parm, 0, sizeof(parm));
    parm.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    parm.parm.capture.timeperframe.denominator = *fps;
    parm.parm.capture.timeperframe.numerator = 1;
    ret = ioctl(fd, VIDIOC_S_PARM, &parm);
    if (ret < 0) {
        LOG(ERROR, 204, "Set Capture Frame rate fail");
        return -1;
    }
    memset(&parm, 0, sizeof(parm));
    parm.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ret = ioctl(fd, VIDIOC_G_PARM, &parm);
    if (ret < 0) {
        LOG(ERROR, 213, "Get Capture Frame rate fail");
        return -1;
    }
    *fps = parm.parm.capture.timeperframe.denominator;
    return 0;
}

static int v4l2_mmap(int fd, buffer_t **result, int count)
{
    unsigned int i;
    struct v4l2_buffer buf;
    struct v4l2_requestbuffers req;
    memset(&req, 0, sizeof(req));
    req.count = count;
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;
    xioctl(fd, VIDIOC_REQBUFS, &req);
    buffer_t *buffers = (buffer_t *)calloc(req.count, sizeof(*buffers));
    if (buffers == NULL) {
        LOG(ERROR, 237, "calloc buffers fail!");
        return -1;
    }
    for (unsigned int i = 0; i < req.count; i++) {
        memset(&buf, 0, sizeof(buf));
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;
        xioctl(fd, VIDIOC_QUERYBUF, &buf);
        buffers[i].length = buf.length;
        LOG(DEBUG, 251, "index: %d, len: %d", i, buf.length);
        buffers[i].start = mmap(NULL, buf.length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, buf.m.offset);
        if (buffers[i].start == MAP_FAILED) {
            LOG(ERROR, 258, "v4l2_mmap: buffer %d", i);
            return -1;
        }
    }
    for (i = 0; i < req.count; i++) {
        memset(&buf, 0, sizeof(buf));
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;
        xioctl(fd, VIDIOC_QBUF, &buf);
    }
    *result = buffers;
    return 0;
}

static void v4l2_munmap(buffer_t *buffers, int count)
{
    int number = count;
    for (int i = 0; i < number; i++) {
        munmap(buffers[i].start, buffers[i].length);
    }
}

/* Moves offset to the next 0 0 0 1: 0, or -1 when there is none. */
static int find_start_code(unsigned char *data, unsigned int length, unsigned int *offset)
{
    int ret = -1;
    for (unsigned int i = *offset; length > i + 3; i++) {
        if (data[i] == 0 && data[i + 1] == 0 && data[i + 2] == 0 && data[i + 3] == 1) {
            *offset = i;
            ret = 0;
            break;
        }
    }
    return ret;
}

/* What kind of picture this is; one that brings its headers along loses their timing. */
static int check_picture(unsigned char *data, int length)
{
    int ret = PICTURE_UNKNOWN;
    unsigned int left = length;
    unsigned int offset = 0;
    bool has_sps = false;
    bool has_pps = false;
    bool has_idr = false;
    bool has_difference = false;
    unsigned char *sps = NULL;
    int sps_length = 0;
    while (left != 0) {
        int found = find_start_code(data, left - offset, &offset);
        if (found == 0 && sps != NULL && sps_length == 0) {
            sps_length = data + offset - sps;
        }
        if (found == 0 && (data[offset + 4] & 7) == NAL_SPS) {
            offset += 4;
            sps = data + offset;
            has_sps = true;
        } else if (found == 0 && (data[offset + 4] & NAL_PPS)) {
            offset += 4;
            has_pps = true;
        } else if (found == 0 && (data[offset + 4] & 5) == 5) {
            has_idr = true;
            break;
        } else if (found == 0 && (data[offset + 4] & 1)) {
            has_difference = true;
            break;
        }
    }
    if (has_sps && has_pps && has_idr) {
        if (sps != NULL && sps_length != 0) {
            h264_clear_sps_timing(sps, sps_length);
        }
        ret = PICTURE_WITH_HEADERS;
    } else if (has_difference) {
        ret = PICTURE_DIFFERENCE;
    }
    return ret;
}

void print_hex(unsigned char *data, unsigned int length)
{
    for (int i = 0; (unsigned int)i < length / 16; i++) {
        for (int j = 0; j < 16; j++) {
            printf("%02x ", data[i * 16 + j]);
        }
        printf("\n");
    }
    printf("\n\n");
}

int main(int argc, char **argv)
{
    int ret = 0;
    timelapse_t *timelapse = NULL;
    struct v4l2_format format;
    struct v4l2_buffer buf;
    buffer_t *buffers;
    void *unused __attribute__((unused)) = NULL;
    char shm_name[256];
    memset(shm_name, 0, sizeof(shm_name) - 1);
    int pictures = 0;
    bool storing = false;
    ai_image_t *image = NULL;
    char image_shm_name[256];
    memset(image_shm_name, 0, sizeof(image_shm_name) - 1);
    int image_pictures = 0;
    bool image_storing = false;
    int fd = -1;
    char *device;
    device = strdup("/dev/video0");
    bool streaming = false;
    int height = 720;
    int width = 1280;
    int fps = 15;
    int failures;
    int pixel_format = V4L2_PIX_FMT_H264;
    char request[1];
    char image_request[1];
#ifdef STATION_FIRST
    std::shared_ptr<deliveryStation> station;
#endif

    CrLogOpen("/mnt/UDISK/creality/userdata/log/", "cam_app");
    while (true) {
        int option = getopt(argc, argv, "w:h:f:i:t:cH");
        if (option == -1) {
            break;
        }
        switch (option) {
        case 'i': {
            free(device);
            struct stat st;
            if (lstat(optarg, &st) == -1) {
                LOG(ERROR, 402, "lstat failed!");
                goto end;
            }
            size_t size __attribute__((unused)) = st.st_size + 1;
            if (st.st_size == 0) {
                size = PATH_MAX;
            }
            char *path = realpath(optarg, NULL);
            if (path == NULL) {
                LOG(ERROR, 412, "input video node is invalid!");
                goto end;
            }
            device = strdup(path);
            LOG(INFO, 417, "input path: %s ", optarg);
            LOG(INFO, 418, "realpath: %s ", path);
            free(path);
            break;
        }
        case 't':
            type = (camera_type_t)atoi(optarg);
            if ((int)type < 0 || (int)type > 1) {
                type = MAIN_CAMERA;
                LOG(ERROR, 427, "input camera type invalid, use main_camera as default!");
            }
            break;
        case 'w':
            width = atoi(optarg);
            break;
        case 'h':
            height = atoi(optarg);
            break;
        case 'f':
            fps = atoi(optarg);
            break;
        case 'c':
            check_model = true;
            break;
        case 'H':
            usage();
            ret = 0;
            goto exit;
        case '?':
            usage();
            goto end;
        }
    }

    signal(SIGTERM, signal_handler);
    signal(SIGPIPE, SIG_IGN);
    if (check_model && get_camera_model() < 0) {
        goto end;
    }
    fd = open(device, O_RDWR | O_NONBLOCK, 0);
    if (fd < 0) {
        LOG(ERROR, 463, "Open device %s failed!", device);
        CrLogClose();
        return -1;
    }

    memset(&format, 0, sizeof(format));
    format.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    format.fmt.pix.width = width;
    format.fmt.pix.height = height;
    format.fmt.pix.pixelformat = pixel_format;
    xioctl(fd, VIDIOC_S_FMT, &format);
    if (format.fmt.pix.width != (unsigned int)width || format.fmt.pix.height != (unsigned int)height) {
        LOG(WARNING, 479, "Warning: driver is sending image at %dx%d", format.fmt.pix.width, format.fmt.pix.height);
    }
    set_frame_rate(fd, &fps);
    LOG(INFO, 484, "size: %dx%d, fps:%d", format.fmt.pix.width, format.fmt.pix.height, fps);
    v4l2_mmap(fd, &buffers, BUFFER_COUNT);
    xioctl(fd, VIDIOC_STREAMON, &format.type);
    streaming = true;
    if (type == MAIN_CAMERA) {
        system("ubus call camera set_state '{\"type\": 0,  \"online\": 1}'");
    } else {
        system("ubus call camera set_state '{\"type\": 1,  \"online\": 1}'");
    }

    timelapse = (timelapse_t *)malloc(sizeof(timelapse_t));
    if (timelapse == NULL) {
        LOG(ERROR, 500, "malloc fail!");
        goto end;
    }
    memset(timelapse, 0, sizeof(timelapse_t));
    if (type == MAIN_CAMERA) {
        sprintf(timelapse->path, "%s/%s", "/mnt/UDISK/timelapse", "main_output.h264");
        strcpy(timelapse->pid_file, "/var/run/main_timelapse.pid");
        strcpy(shm_name, "main_timelapse");
    } else {
        sprintf(timelapse->path, "%s/%s", "/mnt/UDISK/timelapse", "sub_output.h264");
        strcpy(timelapse->pid_file, "/var/run/sub_timelapse.pid");
        strcpy(shm_name, "sub_timelapse");
    }
    ret = init_timelapse_file(timelapse);
    if (ret == 0) {
        LOG(ERROR, 517, "init_timelapse_file fail!");
        goto end;
    }
    request[0] = REQUEST_DONE;
    timelapse->shm = ipc_shm_alloc(shm_name, 1);
    if (timelapse->shm == NULL) {
        LOG(ERROR, 524, "ipc_shm_alloc fail!");
        goto end;
    }

    image = (ai_image_t *)calloc(1, sizeof(ai_image_t));
    if (image == NULL) {
        LOG(ERROR, 530, "malloc fail!");
        goto end;
    }
    if (type == MAIN_CAMERA) {
        sprintf(image->path, "%s/%s", "/mnt/UDISK/ai_image", "main_capture.h264");
        strcpy(image->pid_file, "/var/run/main_ai_image.pid");
        strcpy(image_shm_name, "main_ai_image");
    } else {
        sprintf(image->path, "%s/%s", "/mnt/UDISK/ai_image", "sub_capture.bmp");
        strcpy(image->pid_file, "/var/run/sub_ai_image.pid");
        strcpy(image_shm_name, "sub_ai_image");
    }
    ret = init_ai_image_file(image);
    if (ret == 0) {
        LOG(ERROR, 546, "init_ai_image_file fail!");
        goto end;
    }
    image_request[0] = REQUEST_DONE;
    image->shm = ipc_shm_alloc(image_shm_name, 1);
    if (image->shm == NULL) {
        LOG(ERROR, 553, "ipc_shm_alloc fail!");
        goto end;
    }

    /* Each goto above jumps over this line: exit: then uses and destroys a station that was never made. Newer compilers refuse that:
     * STATION_FIRST has the station above them. */
#ifndef STATION_FIRST
    std::shared_ptr<deliveryStation>
#endif
        station = std::make_shared<deliveryStation>(
        DELIVERY_STATION,
        [](unsigned int topic, const char *data, int length, const std::shared_ptr<replyChannel> &reply) {
            (void)data;
            (void)reply;
            LOG(INFO, 581, "RECV topic:%d,len:%d", topic, length);
        },
        5);
    failures = 0;
    memset(&buf, 0, sizeof(buf));
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;
    while (true) {
        unsigned long long time __attribute__((unused)) = get_time_us();
        ret = read_frame(fd, &buf, 1000);
        if (ret == -1) {
            LOG(ERROR, 594, "readframe fail!");
            failures++;
            if (failures > 30) {
                goto end;
            }
            continue;
        } else if (ret == -2) {
            LOG(ERROR, 601, "No such device!");
            goto end;
        }
        failures = 0;
        time = get_time_us();
        station->publish(TOPIC_PICTURE, (const char *)buffers[buf.index].start, buf.bytesused);

        if (ipc_read_data(timelapse->shm, request, 1) == 0 && request[0] == REQUEST_PICTURE) {
            if (check_picture((unsigned char *)buffers[buf.index].start, buf.bytesused) == PICTURE_WITH_HEADERS) {
                write_timelapse_file(timelapse, buffers[buf.index].start, buf.bytesused);
                request[0] = REQUEST_DONE;
                ipc_write_data(timelapse->shm, request, 1);
            }
        }
        if (ipc_read_data(timelapse->shm, request, 1) == 0 && request[0] == REQUEST_PICTURES) {
            if (check_picture((unsigned char *)buffers[buf.index].start, buf.bytesused) == PICTURE_WITH_HEADERS) {
                storing = true;
            }
            if (storing) {
                if (pictures < fps) {
                    write_timelapse_file(timelapse, buffers[buf.index].start, buf.bytesused);
                    pictures++;
                } else {
                    pictures = 0;
                    storing = false;
                    request[0] = REQUEST_DONE;
                    ipc_write_data(timelapse->shm, request, 1);
                }
            }
        }
        if (ipc_read_data(image->shm, image_request, 1) == 0 && image_request[0] == REQUEST_PICTURES) {
            if (check_picture((unsigned char *)buffers[buf.index].start, buf.bytesused) == PICTURE_WITH_HEADERS) {
                image_storing = true;
            }
            if (image_storing) {
                if (image_pictures < 3) {
                    write_ai_image_file(image, buffers[buf.index].start, buf.bytesused);
                    image_pictures++;
                } else {
                    image_pictures = 0;
                    image_storing = false;
                    image_request[0] = REQUEST_DONE;
                    ipc_write_data(image->shm, image_request, 1);
                }
            }
        }
        xioctl(fd, VIDIOC_QBUF, &buf);
    }

end:
    ret = -1;
exit:
#ifdef STATION_FIRST
    if (station)
#endif
        station->destroy();
    if (type == MAIN_CAMERA) {
        system("ubus call camera set_state '{\"type\": 0,  \"online\": 0}'");
    } else {
        system("ubus call camera set_state '{\"type\": 1,  \"online\": 0}'");
    }
    LOG(INFO, 711, "service will exit, ret = %d", ret);
    if (timelapse != NULL) {
        ipc_shm_release(timelapse->shm);
        uninit_timelapse_file(timelapse);
        free(timelapse);
    }
    if (image != NULL) {
        ipc_shm_release(image->shm);
        uninit_ai_image_file(image);
        free(image);
    }
    if (fd >= 0) {
        if (streaming) {
            xioctl(fd, VIDIOC_STREAMOFF, &buf.type);
        }
        v4l2_munmap(buffers, BUFFER_COUNT);
        close(fd);
    }
    CrLogClose();
    return ret;
}
