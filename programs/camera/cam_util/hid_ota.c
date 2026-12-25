// Creality's update of the camera with an Ingenic T31 over HID, and the switch to dfu-util for the other cameras.
// Matches cam_util 1.1.8.0, 0x12df8-0x13e4f. The file's name in stock is not known.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "hid_ota.h"

#include <fcntl.h>
#include <libusb.h>
#include <linux/usb/video.h>
#include <linux/uvcvideo.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define PACK_SIZE 3060 // bytes of the firmware in one report
#define LINE "-------------------------------------------- \n"

// The first report: how large the firmware is.
typedef struct __attribute__((packed)) {
    unsigned char command;
    unsigned char length[2];
    unsigned char packSize[2];
    int size;
    unsigned short packs;
    unsigned char unknown11;
    unsigned char unknown12;
    unsigned char checksum;
    unsigned char unknown14;
} StartFrame;

// The first report as it goes out: the start frame without its command byte.
typedef struct __attribute__((packed)) {
    unsigned char id;
    unsigned char head[3];
    unsigned char command;
    unsigned char frame[14];
} StartReport;

// A part of the firmware.
typedef struct __attribute__((packed)) {
    unsigned char length[2];
    int index;
    unsigned char data[PACK_SIZE];
    unsigned char checksum;
} DataFrame;

static libusb_device_handle *handle;
static pthread_mutex_t startMutex;
static int startSent;
static pthread_cond_t startCond;
static int packs;
static StartReport startReport;
static pthread_mutex_t dataMutex;
static pthread_cond_t dataCond;
static int dataWanted;
static unsigned char dataReport[3072];
static int done;

static int firmware = -1;
unsigned char head[3] = {0x80, 0x00, 0xee};
unsigned char startCommand = 1;
unsigned char dataCommand = 3;

// Nothing uses these three; only their place in the program shows that they are there.
int unused3f0cc = -1;
int unused3f0d0 = -1;
unsigned char unused40f58[12288] = {0};

pthread_t answerThread;
pthread_t startThread;
pthread_t sendThread;
StartFrame frame1;
DataFrame frame3;

unsigned char get_checksum(unsigned char *data, unsigned int size)
{
    unsigned char sum = 0;
    for (unsigned int i = 0; i < size - 1; i++) {
        sum += data[i];
    }
    return sum;
}

int open_hid(void)
{
    int result = libusb_init(NULL);
    if (result < 0) {
        fprintf(stderr, "Failed to initialize libusb: %s\n", libusb_error_name(result));
        return 1;
    }
    handle = libusb_open_device_with_vid_pid(NULL, 0xa108, 0xff08);
    if (handle == NULL) {
        fprintf(stderr, "Failed to open HID device\n");
        libusb_exit(NULL);
        return 1;
    }
    if (libusb_kernel_driver_active(handle, 0)) {
        result = libusb_detach_kernel_driver(handle, 0);
        if (result) {
            fprintf(stderr, "无法解除内核驱动: %s\n", libusb_error_name(result));
        }
    }
    result = libusb_claim_interface(handle, 0);
    if (result < 0) {
        fprintf(stderr, "Failed to claim interface: %s\n", libusb_error_name(result));
        libusb_close(handle);
        libusb_exit(NULL);
        return 1;
    }
    return 0;
}

int close_hid(void)
{
    libusb_release_interface(handle, 0);
    libusb_close(handle);
    libusb_exit(NULL);
    return 0;
}

int write_report(unsigned char *data, int size)
{
    int sent = 0;
    if (handle == NULL) {
        fprintf(stderr, "handle pointer is NULL!");
        return -1;
    }
    int result = libusb_interrupt_transfer(handle, 1, data, size, &sent, 1000);
    if (result < 0) {
        fprintf(stderr, "Failed to write HID report: %s\n", libusb_error_name(result));
    }
    return sent;
}

void *send_start(void *arg)
{
    (void)arg;
    unsigned char data[PACK_SIZE];
    memset(data, 0, sizeof(data));
    pthread_mutex_lock(&startMutex);
    int count = 0;
    if (startSent == 0) {
        int size = 1;
        while (size != 0) {
            size = read(firmware, data, sizeof(data));
            if (size != 0) {
                count++;
            }
        }
        packs = count;
        frame1.command = 1;
        frame1.unknown14 = 1;
        frame1.length[0] = 19;
        frame1.length[1] = 0;
        frame1.packSize[0] = PACK_SIZE & 0xff;
        frame1.packSize[1] = PACK_SIZE >> 8;
        frame1.size = count * PACK_SIZE;
        frame1.packs = count;
        frame1.unknown11 = 1;
        frame1.unknown12 = 0;
        startReport.id = 1;
        memcpy(startReport.head, head, sizeof(head));
        startReport.command = startCommand;
        memcpy(startReport.frame, (unsigned char *)&frame1 + 1, sizeof(startReport.frame));
        frame1.checksum = get_checksum((unsigned char *)&startReport, sizeof(startReport));
        startReport.frame[13] = frame1.checksum;
        if (write_report((unsigned char *)&startReport, sizeof(startReport)) != sizeof(startReport)) {
            printf("Write error!!\r\n");
            pthread_exit(NULL);
        }
        startSent = 1;
        pthread_mutex_unlock(&startMutex);
        pthread_cond_signal(&startCond);
        usleep(100);
        printf("Send Frame1 Success !!!\r\n\r\n");
        pthread_exit(NULL);
    } else {
        pthread_mutex_unlock(&startMutex);
        pthread_cond_signal(&startCond);
        usleep(100);
        printf("Send Frame1 Success !!!\r\n\r\n");
        pthread_exit(NULL);
    }
}

void *send_data(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&dataMutex);
    while (dataWanted == 0) {
        pthread_cond_wait(&dataCond, &dataMutex);
    }
    int i;
    unsigned int total;
    int last = 0;
    printf("Prepare Frame3 data.....\r\n");
    lseek(firmware, frame3.index * PACK_SIZE, SEEK_SET);
    total = packs;
    for (i = 0; (unsigned int)i < total; i++) {
        memset(frame3.data, 0xff, sizeof(frame3.data));
        memset(dataReport, 0xff, sizeof(dataReport));
        int size = read(firmware, frame3.data, sizeof(frame3.data));
        if (size <= 0) {
            printf("\r\n num: %d\r\n", size);
        }
        frame3.length[0] = 0xff;
        frame3.length[1] = 0x0b;
        dataReport[0] = 1;
        memcpy(&dataReport[1], head, sizeof(head));
        dataReport[4] = dataCommand;
        memcpy(&dataReport[5], &frame3, size + 6);
        frame3.checksum = get_checksum(&dataReport[1], sizeof(dataReport) - 1);
        dataReport[3071] = frame3.checksum;
        if (write_report(dataReport, sizeof(dataReport)) != sizeof(dataReport)) {
            printf("Send frame3 error!!\r\n\r\n");
            pthread_exit(NULL);
        }
        frame3.index++;
        int percent = (unsigned int)(frame3.index * 100) / packs;
        if (percent != last) {
            printf("total_pack: %d, Send frame3 index: %d, send_process: %d%%\r\n", packs, frame3.index, percent);
            last = percent;
        }
        if (percent == 100) {
            break;
        }
        usleep(5000);
    }
    dataWanted = 0;
    printf("Send Frame3 %d Success !!!\r\n\r\n", frame3.index);
    pthread_mutex_unlock(&dataMutex);
    done = 1;
    usleep(10);
    return NULL;
}

int read_report(unsigned char *data, int size)
{
    int received = 0;
    if (handle == NULL) {
        fprintf(stderr, "handle pointer is NULL!");
        return -1;
    }
    int result = libusb_interrupt_transfer(handle, 0x81, data, size, &received, 1000);
    if (result < 0) {
        return result;
    }
    printf("Received HID report: ");
    return received;
}

void *read_answers(void *arg)
{
    (void)arg;
    unsigned char data[4096];
    memset(data, 0, sizeof(data));
    pthread_mutex_lock(&startMutex);
    while (startSent == 0) {
        printf("Wait reading file!!!\r\n");
        pthread_cond_wait(&startCond, &startMutex);
    }
    pthread_mutex_unlock(&startMutex);
    unsigned int count = 0;
    unsigned int timeouts = 0;
    while (1) {
        int result = read_report(data, sizeof(data));
        if (result == LIBUSB_ERROR_NO_DEVICE) {
            printf("HID Device Loss, exiting read thread\r\n");
            break;
        }
        if (result == LIBUSB_ERROR_TIMEOUT) {
            timeouts++;
        }
        if (timeouts * 10 + count > 900) {
            printf("read_msg_count: %d, read_msg_timeout_count: %d\r\n", count, timeouts);
            return NULL;
        }
        int length = data[5] + (data[6] << 4);
        unsigned char *body = data + 1;
        switch (data[4]) {
        case 1:
            printf("Recive_buf Frame1 Success !!!\r\n");
            if (data[length] == get_checksum(body, length)) {
                printf("CRC Frame1 Success !!!\r\n\r\n");
            } else {
                printf("CRC Frame1 Error !!!\r\n\r\n");
            }
            break;
        case 2:
            printf("Recive_buf Frame2 Success !!!\r\n");
            if (data[length] == get_checksum(body, length)) {
                printf("CRC Frame2 Success !!!\r\n\r\n");
            } else {
                printf("CRC Frame2 Error !!!\r\n\r\n");
            }
            memcpy(&frame3.index, &data[7], sizeof(frame3.index));
            pthread_mutex_lock(&dataMutex);
            dataWanted = 1;
            pthread_mutex_unlock(&dataMutex);
            pthread_cond_signal(&dataCond);
            printf("frame3 pack index: %d\n", frame3.index);
            break;
        case 3:
            for (int i = 0; i < length; i++) {
                printf("recive_Frame3_buf[%d]:%02x\r\n", i, body[i]);
            }
            printf("Recive_buf Frame3 Success !!!\r\n");
            break;
        case 4:
            for (int i = 0; i < length; i++) {
                printf("recive_Frame4_buf[%d]:%02x\r\n", i, body[i]);
            }
            printf("Recive_buf Frame4 Success !!!\r\n");
            break;
        case 5:
            printf("Recive_buf Frame5 Success !!!\r\n");
            for (int i = 0; i < length; i++) {
                printf("recive_Frame5_buf[%d]:%02x\r\n", i, body[i]);
            }
            if (data[length] == get_checksum(body, length)) {
                printf("CRC Frame5 Success !!!\r\n");
            } else {
                printf("CRC Frame5 Error !!!\r\n");
            }
            if (data[7] == 1) {
                printf("Updata Success !!!\r\n");
            } else {
                printf("Updata Error !!!\r\n");
            }
            exit(0);
        }
        memset(data, 0, sizeof(data));
        count++;
        usleep(100000);
    }
    printf("CAM OTA SUCCESS\r\n");
    return NULL;
}

int hid_ota_start(char *port, T31Device *device, char *file, int hasVideo)
{
    int wait = 0;
    printf(LINE);
    if (!hasVideo) {
        printf("%s: uvc device does not exist. \n", port);
        printf("%s: open HID device. \n", port);
    } else {
        if (device->otaSelector == 0 || device->otaSize == 0) {
            printf("%s: model %s is not support hid ota\r\n", __func__, (char *)device->models);
            return -1;
        }
        if (file == NULL) {
            printf("%s: input ota file name is NULL\r\n", __func__);
            return -1;
        }
        printf("%s: UVC device find. \n", port);
        T31_SetStartHidOta(port, device, 0x106);
        wait = 1;
    }
    printf(LINE);
    printf(LINE);
    firmware = open(file, O_RDONLY);
    if (firmware == -1) {
        printf("Unable to open the firmware!!! \n");
    } else {
        printf("Open the firmware success. \n");
    }
    printf(LINE);
    if (wait) {
        printf("Please Wait %d s!!! \n", 15);
        sleep(15);
    }
    open_hid();
    pthread_mutex_init(&startMutex, NULL);
    pthread_cond_init(&startCond, NULL);
    pthread_mutex_init(&dataMutex, NULL);
    pthread_cond_init(&dataCond, NULL);
    pthread_create(&startThread, NULL, send_start, NULL);
    pthread_join(startThread, NULL);
    pthread_create(&answerThread, NULL, read_answers, NULL);
    pthread_create(&sendThread, NULL, send_data, NULL);
    pthread_join(sendThread, NULL);
    pthread_join(answerThread, NULL);
    close_hid();
    return done;
}

int save_version(int wanted)
{
    if (wanted) {
        char command[128];
        memset(command, 0, sizeof(command));
        char from[] = "/tmp/.cam_version";
        char to[] = "/tmp/.cam_version.ota";
        if (access(from, F_OK) == 0) {
            snprintf(command, sizeof(command), "cp %s %s", from, to);
            printf("%s\r\n", command);
            system(command);
            return 0;
        }
    }
    return -1;
}

int remove_saved_version(int wanted)
{
    if (wanted) {
        char command[128];
        memset(command, 0, sizeof(command));
        char file[] = "/tmp/.cam_version.ota";
        if (access(file, F_OK) == 0) {
            snprintf(command, sizeof(command), "rm %s", file);
            system(command);
            return 0;
        }
    }
    return -1;
}

int open_video(void)
{
    char path[16] = {0};
    for (int i = 0; i < 10; i++) {
        sprintf(path, "/dev/video%d", i);
        int fd = open(path, 0600);
        if (fd > 0) {
            printf("get uvc dev = %s \n", path);
            return fd;
        }
    }
    return 0;
}

int send_dfu_command(void)
{
    int fd = open_video();
    unsigned char data[16] = {0};
    data[0] = 0x83;
    if (fd != 0) {
        struct uvc_xu_control_query query = {
            .unit = 3,
            .selector = 1,
            .query = UVC_SET_CUR,
            .size = 11,
            .data = data,
        };
        int result = ioctl(fd, UVCIOC_CTRL_QUERY, &query);
        printf("send cmd result = %d\n", result);
        close(fd);
        return 0;
    }
    printf("can't get uvc device\n");
    return -1;
}

int find_usb_device(const char *id)
{
    int vendor = 0;
    int product = 0;
    if (sscanf(id, "%x:%x", &vendor, &product) != 2) {
        fprintf(stderr, "格式错误，应为 vid:pid，例如 a108:ff08\n");
        return -1;
    }
    libusb_context *context = NULL;
    libusb_device **devices;
    if (libusb_init(&context) < 0) {
        return -2;
    }
    int count = libusb_get_device_list(context, &devices);
    if (count < 0) {
        libusb_exit(context);
        return -3;
    }
    int type = 0;
    for (int i = 0; i < count; i++) {
        libusb_device *device = devices[i];
        struct libusb_device_descriptor descriptor;
        struct libusb_config_descriptor *config;
        if (libusb_get_device_descriptor(device, &descriptor) != 0) {
            continue;
        }
        if (descriptor.idVendor == vendor && descriptor.idProduct == product) {
            if (libusb_get_active_config_descriptor(device, &config) == 0) {
                for (int j = 0; j < config->bNumInterfaces; j++) {
                    const struct libusb_interface *interface = &config->interface[j];
                    for (int k = 0; k < interface->num_altsetting; k++) {
                        const struct libusb_interface_descriptor *setting = &interface->altsetting[k];
                        if (setting->bInterfaceClass == LIBUSB_CLASS_HID) {
                            type = 1;
                            goto found;
                        }
                        if (setting->bInterfaceClass == LIBUSB_CLASS_APPLICATION && setting->bInterfaceSubClass == 1) {
                            type = 2;
                            goto found;
                        }
                    }
                }
            found:
                libusb_free_config_descriptor(config);
            }
            break;
        }
    }
    libusb_free_device_list(devices, 1);
    libusb_exit(context);
    return type;
}

void dfu_ota_start(char *port, T31Device *device, char *file)
{
    (void)device;
    printf(LINE);
    if (access(port, F_OK) == -1) {
        printf("%s: uvc device does not exist. \n", port);
        printf("%s: open HID device. \n", port);
    } else {
        printf("%s: UVC device find. \n", port);
        send_dfu_command();
        printf("Please Wait %d s!!! \n", 15);
        sleep(15);
    }
    printf(LINE);
    dfu_util_download(file);
    printf(LINE);
}
