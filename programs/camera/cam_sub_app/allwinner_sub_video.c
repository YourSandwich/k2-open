/* cam_sub_app's own file: reads the MJPEG pictures of a USB camera and stores one when capture or ai_capture asks for it.
   cam_sub_app 1.1.8.0, 0x112e8-0x14e28. GPLv3. */
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdbool.h>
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

#include "ai_image.h"
#include "cam_support.h"
#include "log.h"
#include "shm.h"

#define LOG_FILE "allwinner_sub_video.c"
#define BUFFER_COUNT 3

enum { MAIN_CAMERA, SUB_CAMERA };
enum { MARKER_SOI = 0xd8, MARKER_EOI = 0xd9 };
/* What the shared byte says: capture writes TAKE_PICTURE and waits for another value. */
enum { PICTURE_DONE = 0, TAKE_PICTURE = 1, PICTURE_FAILED = 0xfd };

typedef struct {
    void *start;
    size_t length;
} buffer_t;

/* The tables of a JPEG picture's header. AC 0 and AC 1 have 162 values, the two DC tables share 12. */
typedef struct {
    int huff_offset[64]; /* of each code length: place of its first value less its first code; 16 lengths each for AC 0, DC 0, AC 1, DC 1 */
    int huff_value[336]; /* AC 0, both DC (table 1 in the upper four bits), AC 1 */
    int unknown640[64];
    int quant[4][64];
    int huff_code[384];  /* length << 8 | code of each value: 176 of AC 0, 176 of AC 1, 16 of DC 0, 16 of DC 1 */
    int huff_first[64];  /* of each code length: its first code */
    int unknown1240[4];
    int width;
    int height;
    int unknown1258;
} jpgd_t;

/* Stock reads a number of two bytes in one expression, which C leaves open; gcc 8.3 takes the first byte first. */
#pragma GCC diagnostic ignored "-Wsequence-point"
#define NEXT_WORD(p) (*p++ << 8 | *p++)

unsigned int type = SUB_CAMERA;
int model = 0;
static char check_model;
jpgd_t jpgd;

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

static long long get_time_us(void)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    return now.tv_sec * 1000000 + now.tv_usec;
}

/* Checks a picture and reads its header into jpgd. The length loses the zero that some cameras put behind the picture. */
static int parse_jpeg_header(unsigned char *data, int size, int *length)
{
    jpgd_t *info = &jpgd;
    unsigned char *p = data;
    int bslen = size;
    unsigned char *end = data + size;
    int code_base, position, index, value_index;
    int i, j, left, value, code;
    int counts[16];
    int h_samp[4] __attribute__((unused)) = {0};
    int v_samp[4] __attribute__((unused)) = {0};
    int dc_table[4] = {0};
    int ac_table[4] = {0};
    int scan_found = 0;
    unsigned char *out = data;
    int out_length = 0;
    int quant_left;
    int components, unused, restart_interval __attribute__((unused));
    int marker, kind, is_dc, table, words;
    restart_interval = unused = components = 0;

    if (data[0] != 0xff || data[1] != MARKER_SOI) {
        LOG(ERROR, 102, "invalid Start Of Image");
        return -1;
    }
    if (model == 1 || model == 2 || model == 0) {
        goto parse;
    } else if (data[size - 2] == 0xff && data[size - 1] == MARKER_EOI) {
        ;
    } else if (data[size - 3] == 0xff && data[size - 2] == MARKER_EOI && data[size - 1] == 0) {
        *length = size - 1;
    } else {
        LOG(ERROR, 117, "invalid End Of Image");
        return -1;
    }

parse:
    while (true) {
        if (scan_found != 0 || p >= end) {
            break;
        }
        marker = *p++;
        if (marker != 0xff) {
            continue;
        }
        while ((marker = *p++) == 0xff) {
            ;
        }
        if (marker == 0) {
            continue;
        }
        switch (marker) {
        case 0xc0:
        case 0xc1:
        case 0xc2:
        case 0xc3:
        case 0xc5:
        case 0xc6:
        case 0xc7:
        case 0xc9:
        case 0xca:
        case 0xcb:
        case 0xcd:
        case 0xce:
        case 0xcf:
            p += 3;
            info->height = NEXT_WORD(p);
            info->width = NEXT_WORD(p);
            components = *p++;
            for (i = 0; i < components; i++) {
                p++;
                h_samp[i] = *p++;
                v_samp[i] = *p++;
            }
            break;
        case 0xc4:
            left = NEXT_WORD(p);
            left -= 2;
            while (left != 0) {
                value = *p++;
                left--;
                kind = (value >> 4) != 0 ? 2 : 0;
                kind |= (value & 15) != 0;
                switch (kind) {
                case 1:
                    code_base = 368;
                    break;
                case 2:
                    code_base = 0;
                    break;
                case 3:
                    code_base = 176;
                    break;
                default:
                    code_base = 352;
                    break;
                }
                if ((value >> 4) != 0) {
                    index = 0;
                } else {
                    index = 1;
                }
                is_dc = index;
                table = value & 15;
                index |= table << 1;
                switch (index) {
                case 1:
                case 3:
                    value_index = 162;
                    break;
                case 2:
                    value_index = 174;
                    break;
                default:
                    value_index = 0;
                    break;
                }
                index <<= 4;
                for (i = index; i < index + 16; i++) {
                    info->huff_offset[i] = 255;
                }
                for (i = 0; i < 16; i++) {
                    counts[i] = *p++;
                }
                left -= 16;
                code = 0;
                i = 0;
                while (i < 16) {
                    info->huff_first[index] = code;
                    info->huff_offset[index] = value_index - code;
                    if (counts[i] != 0) {
                        j = 0;
                        while (j < counts[i]) {
                            value = *p++;
                            left--;
                            if (is_dc) {
                                info->huff_code[code_base + value] = i << 8 | (code & 255);
                                value &= 15;
                                if (table != 0) {
                                    value <<= 4;
                                }
                                info->huff_value[value_index] |= value;
                            } else {
                                if (value == 0) {
                                    position = 160;
                                } else if (value == 0xf0) {
                                    position = 161;
                                } else {
                                    position = (value >> 4) * 10 + (value & 15) - 1;
                                }
                                info->huff_code[code_base + position] = i << 8 | (code & 255);
                                info->huff_value[value_index] = value;
                            }
                            code++;
                            j++;
                            value_index++;
                        }
                    }
                    code <<= 1;
                    i++;
                    index++;
                }
            }
            break;
        case MARKER_EOI:
            *out++ = 0xff;
            out_length++;
            *out++ = MARKER_EOI;
            out_length++;
            break;
        case 0xda:
            p += 2;
            left = *p++;
            for (i = 0; i < left; i++) {
                p++;
                ac_table[i] = *p++;
                dc_table[i] = ac_table[i];
                dc_table[i] = (dc_table[i] >> 4) & 3;
                ac_table[i] = ac_table[i] & 3;
            }
            p++;
            p++;
            p++;
            scan_found = 1;
            break;
        case 0xdb:
            value = NEXT_WORD(p);
            quant_left = value - 2;
            while (quant_left > 0) {
                value = *p++;
                words = value >> 4;
                left = value & 15;
                for (i = 0; i < 64; i++) {
                    if (words != 0) {
                        info->quant[left][i] = NEXT_WORD(p);
                    } else {
                        info->quant[left][i] = *p++;
                    }
                }
                quant_left -= 65;
                if (words != 0) {
                    quant_left -= 64;
                }
            }
            break;
        case 0xdd:
            p += 2;
            restart_interval = NEXT_WORD(p);
            break;
        case 0xe0 ... 0xfe:
            value = NEXT_WORD(p);
            value -= 2;
            p += value;
            break;
        default:
            break;
        }
    }
    if (bslen == p - data) {
        LOG(ERROR, 405, "bslen = %d", bslen);
        return -1;
    }
    return 0;
}

/* Which of the known cameras this is, from the file that cam_util writes: 0, or -1 when there is none. */
static int get_camera_model(void)
{
    int ret = 0;
    struct json_object *camera = NULL;
    struct json_object *version = json_object_from_file("/tmp/.cam_version");
    if (version == NULL) {
        LOG(ERROR, 419, "open file %s failed!", "/tmp/.cam_version");
        ret = -1;
        goto end;
    }
    LOG(INFO, 424, "fw_info json file: %s", json_object_to_json_string(version));
    if (type == MAIN_CAMERA) {
        camera = json_object_object_get(version, "main_cam");
    } else {
        camera = json_object_object_get(version, "sub_cam");
    }
    if (camera == NULL) {
        LOG(ERROR, 432, "get object %s failed!", type == MAIN_CAMERA ? "main_cam" : "sub_cam");
        ret = -1;
        goto end;
    }
    struct json_object *manufactory = json_object_object_get(camera, "manufactory");
    if (manufactory == NULL) {
        LOG(ERROR, 438, "get object manufactory failed!");
        ret = -1;
        goto end;
    }
    const char *name = json_object_get_string(manufactory);
    if (name == NULL) {
        LOG(ERROR, 444, "get object manufactory value failed!");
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
end:
    if (version != NULL) {
        json_object_put(version);
    }
    return ret;
}

static void signal_handler(int sig)
{
    LOG(INFO, 470, "Get signal: %s", strsignal(sig));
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
        LOG(ERROR, 491, "%s(%lu): error %d, %s", __func__, _IOC_NR(request), errno, strerror(errno));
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
        LOG(ERROR, 519, "failed to [%s]: %s", "wait buffer", strerror(errno));
        return -1;
    } else if (ret == 0) {
        LOG(ERROR, 523, "failed to [%s]: %s", "wait buffer", "timeout");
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
    struct v4l2_streamparm parm = {0};
    parm.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    parm.parm.capture.timeperframe.denominator = *fps;
    parm.parm.capture.timeperframe.numerator = 1;
    ret = ioctl(fd, VIDIOC_S_PARM, &parm);
    if (ret < 0) {
        LOG(ERROR, 547, "Set Capture Frame rate fail");
        return -1;
    }
    memset(&parm, 0, sizeof(parm));
    parm.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ret = ioctl(fd, VIDIOC_G_PARM, &parm);
    if (ret < 0) {
        LOG(ERROR, 556, "Get Capture Frame rate fail");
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
    buffer_t *buffers = calloc(req.count, sizeof(*buffers));
    if (buffers == NULL) {
        LOG(ERROR, 580, "calloc buffers fail!");
        return -1;
    }
    for (unsigned int i = 0; i < req.count; i++) {
        memset(&buf, 0, sizeof(buf));
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;
        xioctl(fd, VIDIOC_QUERYBUF, &buf);
        buffers[i].length = buf.length;
        LOG(DEBUG, 594, "index: %d, len: %d", i, buf.length);
        buffers[i].start = mmap(NULL, buf.length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, buf.m.offset);
        if (buffers[i].start == MAP_FAILED) {
            LOG(ERROR, 601, "v4l2_mmap: buffer %d", i);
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

int main(int argc, char **argv)
{
    int ret = 0;
    ai_image_t *image = NULL;
    struct v4l2_format format;
    struct v4l2_buffer buf;
    buffer_t *buffers;
    char shm_name[256];
    memset(shm_name, 0, sizeof(shm_name) - 1);
    int fd = -1;
    char *device = strdup("/dev/video0");
    bool streaming = false;
    int height = 720;
    int width = 1280;
    int fps = 15;
    int pixel_format = V4L2_PIX_FMT_MJPEG;

    CrLogOpen("/mnt/UDISK/creality/userdata/log/", "cam_sub_app");
    while (true) {
        int option = getopt(argc, argv, "w:h:f:i:t:cH");
        if (option == -1) {
            break;
        }
        switch (option) {
        case 'i':
            free(device);
            struct stat st;
            if (lstat(optarg, &st) == -1) {
                LOG(ERROR, 661, "lstat failed!");
                goto end;
            }
            size_t size __attribute__((unused)) = st.st_size + 1;
            if (st.st_size == 0) {
                size = PATH_MAX;
            }
            char *path = realpath(optarg, NULL);
            if (path == NULL) {
                LOG(ERROR, 671, "input video node is invalid!");
                goto end;
            }
            device = strdup(path);
            LOG(INFO, 676, "input path: %s ", optarg);
            LOG(INFO, 677, "realpath: %s ", path);
            free(path);
            break;
        case 't':
            type = atoi(optarg);
            if (type > 1) {
                type = MAIN_CAMERA;
                LOG(ERROR, 685, "input camera type invalid, use main_camera as default!");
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
            check_model = 1;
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
    if (check_model) {
        if (get_camera_model() < 0) {
            goto end;
        }
    }
    fd = open(device, O_RDWR | O_NONBLOCK, 0);
    if (fd < 0) {
        LOG(ERROR, 720, "Open device %s failed!", device);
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
        LOG(WARNING, 736, "Warning: driver is sending image at %dx%d", format.fmt.pix.width, format.fmt.pix.height);
    }
    set_frame_rate(fd, &fps);
    LOG(INFO, 741, "size: %dx%d, fps:%d", format.fmt.pix.width, format.fmt.pix.height, fps);
    v4l2_mmap(fd, &buffers, BUFFER_COUNT);
    xioctl(fd, VIDIOC_STREAMON, &format.type);
    streaming = true;
    if (type == MAIN_CAMERA) {
        system("ubus call camera set_state '{\"type\": 0,  \"online\": 1}'");
    } else {
        system("ubus call camera set_state '{\"type\": 1,  \"online\": 1}'");
    }

    image = malloc(sizeof(ai_image_t));
    if (image == NULL) {
        LOG(ERROR, 756, "malloc fail!");
        goto end;
    }
    memset(image, 0, sizeof(ai_image_t));
    if (type == MAIN_CAMERA) {
        sprintf(image->path, "%s/%s", "/mnt/UDISK/ai_image", "main_capture.bmp");
        strcpy(image->pid_file, "/var/run/main_ai_image.pid");
        strcpy(shm_name, "main_ai_image");
    } else {
        sprintf(image->path, "%s/%s%s", "/mnt/UDISK/ai_image/flowdetect_img", "FlowIrImage", "%d.jpg");
        strcpy(image->pid_file, "/var/run/sub_ai_image.pid");
        strcpy(shm_name, "sub_ai_image");
    }
    ret = init_ai_image_group(image);
    if (ret == 0) {
        LOG(ERROR, 774, "init_ai_image_file fail!");
        goto end;
    }
    char request[1] = {PICTURE_DONE};
    image->shm = ipc_shm_alloc(shm_name, 1);
    if (image->shm == NULL) {
        LOG(ERROR, 781, "ipc_shm_alloc fail!");
        goto end;
    }

    int failures = 0;
    unsigned char *data = NULL;
    int length = 0;
    int picture_length = 0;
    memset(&buf, 0, sizeof(buf));
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;
    while (true) {
        long long time __attribute__((unused)) = get_time_us();
        ret = read_frame(fd, &buf, 1000);
        if (ret == -1) {
            LOG(ERROR, 799, "readframe fail!");
            failures++;
            if (failures > 120) {
                goto end;
            }
            continue;
        } else if (ret == -2) {
            LOG(ERROR, 806, "No such device!");
            goto end;
        } else if (buf.bytesused > (format.fmt.pix.width * format.fmt.pix.height) / 2) {
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat" /* stock forgot the size: it logs the half in its place */
            LOG(ERROR, 811, "The size of the image(%d) exceeds half(%d)", (format.fmt.pix.width * format.fmt.pix.height) / 2);
#pragma GCC diagnostic pop
            ret = xioctl(fd, VIDIOC_QBUF, &buf);
            if (ret != 0) {
                LOG(ERROR, 814, "v4l2 camera queue buffer error!");
                goto end;
            }
            continue;
        }
        failures = 0;
        time = get_time_us();
        picture_length = buf.bytesused;
        if (parse_jpeg_header(buffers[buf.index].start, buf.bytesused, &picture_length) != 0) {
            LOG(ERROR, 845, "frame is not valid!");
            data = buffers[buf.index].start;
            length = buf.bytesused;
            LOG(INFO, 851, "readframe size %d, %02x %02x %02x %02x %02x ... %02x %02x %02x %02x %02x", length, data[0], data[1], data[2], data[3], data[4],
                data[length - 5], data[length - 4], data[length - 3], data[length - 2], data[length - 1]);
            ret = xioctl(fd, VIDIOC_QBUF, &buf);
            if (ret != 0) {
                LOG(ERROR, 855, "v4l2 camera queue buffer error!");
                goto end;
            }
            continue;
        }
        if (ipc_read_data(image->shm, request, 1) == 0 && request[0] == TAKE_PICTURE) {
            ret = write_ai_image_group(image, buffers[buf.index].start, picture_length);
            if (ret < 0) {
                LOG(ERROR, 867, "write_ai_image_group failed!");
                request[0] = PICTURE_FAILED;
            } else {
                LOG(INFO, 870, "write_ai_image_group successd, ret = %d", ret);
                request[0] = PICTURE_DONE;
            }
            ipc_write_data(image->shm, request, 1);
        }
        xioctl(fd, VIDIOC_QBUF, &buf);
    }

end:
    ret = -1;
exit:
    if (type == MAIN_CAMERA) {
        system("ubus call camera set_state '{\"type\": 0,  \"online\": 0}'");
    } else {
        system("ubus call camera set_state '{\"type\": 1,  \"online\": 0}'");
    }
    LOG(INFO, 895, "service will exit, ret = %d", ret);
    if (image != NULL) {
        ipc_shm_release(image->shm);
        uninit_ai_image_group(image);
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
