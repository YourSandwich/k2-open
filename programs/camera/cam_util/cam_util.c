// cam_util: reads and sets what a USB camera offers, and writes its firmware.
// Matches Creality's cam_util 1.1.8.0, 0x11b70-0x12183 and 0x12274-0x12b13. The file's name in stock is not known.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "SonixCamera.h"
#include "hid_ota.h"
#include "t31_camera.h"

#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define RESTART_COUNT_FILE "/tmp/cam_restart_count.txt"

typedef struct {
    int bitrate;
    int getBitrate;
    int setCut;
    int getCut;
    int commandOta;
    char *port;
    char *file;
    int getVersion;
    int update;
    int verbose;
    int getLight;
} Options;

static Options options;
T31GraphicCut cutParam;

static struct option longOptions[] = {
    {"video-node", required_argument, NULL, 'i'}, {"file", required_argument, NULL, 'f'},
    {"get-version", no_argument, NULL, 'g'},      {"update", no_argument, NULL, 'u'},
    {"reset", no_argument, NULL, 'r'},            {"verbose", no_argument, NULL, 'v'},
    {"help", no_argument, NULL, 'h'},             {"get-irlight", no_argument, NULL, 'o'},
    {"set-irlight", required_argument, NULL, 's'}, {"set_cut_param", required_argument, NULL, 's'},
    {NULL, 0, NULL, 0},
};

static int light = -1;
static int reset; // --reset sets it, nothing reads it

void show_progress(void *context, float progress)
{
    (void)context;
    printf("fProcess %5f\n", progress);
}

void cam_model_restart(void)
{
    printf("%s: start\r\n", __func__);
    char command[256];
    memset(command, 0, sizeof(command));
    strcpy(command, "cat /sys/devices/platform/soc@3000000/soc@3000000:usbc0@0/usb_host");
    system(command);
}

int read_restart_count(void)
{
    FILE *file = fopen(RESTART_COUNT_FILE, "r");
    int count = 0;
    fscanf(file, "%d", &count);
    printf("read restart count: %d\r\n", count);
    fclose(file);
    return count;
}

void write_restart_count(int count)
{
    FILE *file = fopen(RESTART_COUNT_FILE, "w");
    if (file == NULL) {
        perror("can't open file");
    }
    fprintf(file, "%d", count);
    fclose(file);
}

int burn_firmware(char *path)
{
    int ret = 0;
    printf("\nburning fw\n");
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        printf("open file fail\n");
        return -1;
    }
    struct stat info;
    stat(path, &info);
    unsigned char *firmware = malloc(info.st_size + 1);
    printf("fileInfo.st_size = %x\n", (unsigned int)info.st_size);
    fread(firmware, 1, info.st_size, file);
    fclose(file);
    SERIAL_FLASH_TYPE type;
    SonixCam_GetSerialFlashType(&type, TRUE);
    printf("start burner fw\n");
    if (SonixCam_BurnerFW(firmware, info.st_size, show_progress, NULL, SFT_ST, FALSE)) {
        printf("burner fw success!\n");
    } else {
        printf("burner fw fail!\n");
        ret = -1;
    }
    free(firmware);
    return ret;
}

void show_all(void)
{
    char text[100];
    SERIAL_FLASH_TYPE type;
    DSP_ROM_TYPE rom;
    unsigned char id;
    memset(text, 0, sizeof(text));
    SonixCam_GetFwVersion((unsigned char *)text, sizeof(text), TRUE);
    printf("FwVersion: %s\n", text);
    memset(text, 0, sizeof(text));
    SonixCam_GetManufacturer((unsigned char *)text, sizeof(text));
    printf("Manufacturer: %s\n", text);
    memset(text, 0, sizeof(text));
    SonixCam_GetProduct((unsigned char *)text, sizeof(text));
    printf("Product: %s\n", text);
    memset(text, 0, sizeof(text));
    SonixCam_GetVidPid((unsigned char *)text, sizeof(text));
    printf("VidPid: %02x%02x%02x%02x\n", text[0], text[1], text[2], text[3]);
    memset(text, 0, sizeof(text));
    SonixCam_GetSerialNumber((unsigned char *)text, sizeof(text));
    printf("SerialNumber: %s\n", text);
    memset(text, 0, sizeof(text));
    SonixCam_GetString3((unsigned char *)text, sizeof(text));
    printf("String3: %s\n", text);
    memset(text, 0, sizeof(text));
    SonixCam_GetInterface((unsigned char *)text, sizeof(text));
    printf("Interface: %s\n", text);
    SonixCam_GetSerialFlashType(&type, TRUE);
    printf("sft=%d\n", type);
    rom = 0;
    id = 0;
    SonixCam_GetAsicRomType(&rom, &id);
    printf("drt=%d, id=%x\n", rom, id);
    memset(text, 0, sizeof(text));
    printf("i2c2 read r = %d\n", SonixCam_SensorRegisterCustomRead(0x6c, 0x53, 1, (unsigned char *)text, 1, FALSE));
    text[0] = 1;
    printf("i2c2 write r = %d\n", SonixCam_SensorRegisterCustomWrite(0x6c, 0x53, 1, (unsigned char *)text, 1, FALSE));
}

void show_usage(char *path)
{
    char *name = strrchr(path, '/');
    if (name != NULL) {
        name++;
    } else {
        name = path;
    }
    printf("%s -- uvc fw update util\n"
           "\n"
           "Usage: %s [options]\n"
           "\n"
           "Options:\n"
           "    -i --port          Input uvc video node, like /dev/video4\n"
           "    -f --file          UVC binary firmware\n"
           "    -g --get-version   Get uvc fw version strings\n"
           "    -u --update        Update fw workflow\n"
           "    -r --reset         Reset uvc device\n"
           "    -q --quiet         Do not print debug info\n"
           "    -v --verbose       Print debug info\n"
           "    -o --get-irlight   Get ir light type\n"
           "    -s --set-irlight   Set ir light type\n"
           "    set_bitrate        Set video stream bitrate\n"
           "    get_bitrate        Get video stream bitrate\n"
           "    set_cut_param      Set graphics cut param, which is center(x, y), target size ,such as x y weight height\n"
           "    get_cut_param      Get graphics cut param, which is center(x, y), target size ,such as x y weight height\n"
           "    cmd_ota            Set cmd OTA"
           "    -h --help          Show this help\n",
           name, name);
}

void parse_commands(int argc, char **argv, int found, T31Device *device)
{
    (void)found;
    (void)device;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "set_bitrate") == 0) {
            int value = atoi(argv[i + 1]);
            if (value > 0) {
                options.bitrate = value;
            } else {
                fprintf(stderr, "Error: Invalid bitrate value.\n");
            }
            return;
        } else if (strcmp(argv[i], "get_bitrate") == 0) {
            options.getBitrate = 1;
        } else if (strcmp(argv[i], "set_cut_param") == 0) {
            int left = atoi(argv[i + 1]);
            int top = atoi(argv[i + 2]);
            int width = atoi(argv[i + 3]);
            int height = atoi(argv[i + 4]);
            if (left >= 0 && top >= 0 && width > 0 && height > 0) {
                cutParam.left = left;
                cutParam.top = top;
                cutParam.width = width;
                cutParam.height = height;
                options.setCut = 1;
                return;
            }
            fprintf(stderr, "Error: Invalid cut param value.\n");
            return;
        } else if (strcmp(argv[i], "get_cut_param") == 0) {
            options.getCut = 1;
        } else if (strcmp(argv[i], "cmd_ota") == 0) {
            printf("set param 1");
            options.commandOta = 1;
        }
    }
}

void parse_options(int argc, char **argv)
{
    int help = 0;
    int index = 0;
    while (1) {
        int c = getopt_long(argc, argv, "ogquvhi:f:s:", longOptions, &index);
        if (c < 0) {
            break;
        }
        switch (c) {
        case 'h':
            help = 1;
            break;
        case 'i':
            options.port = strdup(optarg);
            break;
        case 'f':
            options.file = strdup(optarg);
            break;
        case 'g':
            options.getVersion = 1;
            break;
        case 'u':
            options.update = 1;
            break;
        case 'r':
            reset = 1;
            break;
        case 'q':
            options.verbose--;
            break;
        case 'v':
            options.verbose++;
            break;
        case 'o':
            options.getLight = 1;
            break;
        case 's':
            light = atoi(optarg);
            break;
        default:
            printf("Unknown parameter.\n");
            exit(1);
        }
    }
    if (help) {
        show_usage(argv[0]);
        exit(0);
    }
}

void check_std_model(char *model, int *found, int *isStd)
{
    if (strstr(model, "STD") != NULL) {
        *isStd = 1;
        *found = 0;
    }
}

int check_usb_device_type(void)
{
    int type = find_usb_device("a108:ff08");
    printf("%s: %d, device_type = %d \r\n", __func__, 334, type);
    if (type == 1) {
        hid_ota_start(options.port, NULL, options.file, 0);
        return 0;
    }
    type = find_usb_device("0955:701a");
    printf("%s: %d, device_type = %d \r\n", __func__, 341, type);
    if (type == 2) {
        dfu_ota_start(options.port, NULL, options.file);
        return 0;
    }
    printf("Error, can't find USB decvice\r\n");
    return -1;
}

int main(int argc, char **argv)
{
    int ret = 0;
    int found = 0;
    int isStd = 0;
    T31Device *device = NULL;
    char version[60];
    parse_options(argc, argv);
    if (options.port == NULL) {
        ret = -1;
        goto end;
    }
    if (options.update) {
        if (options.file != NULL && access(options.file, F_OK) == 0) {
            if (access(options.port, F_OK) != 0) {
                check_usb_device_type();
                goto end;
            }
        } else {
            printf("fw path is not valid!\n");
            ret = -1;
            goto end;
        }
    }
    ret = T31_FindDevice(options.port, &found, &device, version, sizeof(version));
    if (ret == 0 && !SonixCam_Init(options.port)) {
        fprintf(stderr, "Could not find/open sonix device\n");
        exit(1);
    }
    check_std_model(device->models[0], &found, &isStd);
    parse_commands(argc, argv, found, device);
    if (options.getVersion) {
        if (found == 1) {
            printf("FwVersion: %s\n", version);
            return ret;
        } else if (isStd == 1) {
            printf("FwVersion: %s\n", version);
        } else {
            char text[100];
            memset(text, 0, sizeof(text));
            SonixCam_GetFwVersion((unsigned char *)text, sizeof(text), TRUE);
            printf("FwVersion: %s\n", text);
            if (options.verbose) {
                show_all();
            }
        }
    }
    if (options.getLight == 1) {
        if (device != NULL && (device->lightSelector != 0 || device->lightControl != 0)) {
            fprintf(stdout, "irlight:%d\n", T31_GetLight(options.port, device));
        } else {
            fprintf(stdout, "not support light cmd\n");
        }
    }
    int most = device->lightHasLevels == 0 ? 2 : 100;
    if (light >= 0 && light <= most) {
        if (device->lightSelector != 0 || device->lightControl != 0) {
            if (T31_SetLight(options.port, device, light)) {
                fprintf(stdout, "set irlight ok\n");
            } else {
                fprintf(stderr, "set irlight fail\n");
            }
        } else {
            fprintf(stdout, "not support light cmd\n");
        }
    } else if (light != -1) {
        fprintf(stderr, "set irlight value err\n");
    }
    if (device != NULL && options.bitrate > 0) {
        if (T31_SetVideoStreamBitrate(options.port, device, options.bitrate)) {
            fprintf(stdout, "set stream bitrate ok\n");
        } else {
            fprintf(stderr, "set stream bitrate fail\n");
        }
    }
    if (device != NULL && options.getBitrate > 0) {
        fprintf(stdout, "stream bitrate:%d\n", T31_GetVideoStreamBitrate(options.port, device));
    }
    if (device != NULL && options.setCut == 1) {
        ret = T31_SetGraphicCutParam(options.port, device, cutParam);
        if (ret >= 0) {
            fprintf(stdout, "set graphic_cut_param ok\n");
        } else {
            fprintf(stderr, "set graphic_cut_param error: %d\n", ret);
        }
    }
    if (device != NULL && options.getCut == 1) {
        T31GraphicCut cut;
        ret = T31_GetGraphicCutParam(options.port, device, &cut);
        if (ret >= 0) {
            fprintf(stdout, "get_graphic_cut_param: %d %d %d %d\n", cut.left, cut.top, cut.width, cut.height);
        } else {
            fprintf(stderr, "get graphic_cut_param error: %d\n", ret);
        }
    }
    if (options.update) {
        if (options.file != NULL && access(options.file, F_OK) == 0) {
            if (found || isStd) {
                printf("cmd_ota_flag: %d\r\n", options.commandOta);
                save_version(options.commandOta);
                if (device->otaSelector != 0 && device->otaSize != 0) {
                    ret = hid_ota_start(options.port, device, options.file, 1);
                } else if (strstr(device->models[0], "STD-8126V1") != NULL || strstr(device->models[0], "STD-8171V1") != NULL ||
                           strstr(device->models[0], "STD-8171V2") != NULL || strstr(device->models[0], "STD-7052V0") != NULL ||
                           strstr(device->models[0], "STD-8126V2") != NULL || strstr(device->models[0], "STD-6013V0") != NULL ||
                           strstr(device->models[0], "STD-7063V1") != NULL) {
                    dfu_ota_start(options.port, device, options.file);
                }
                if (ret != 1) {
                    int count = read_restart_count();
                    printf("hid ota failed, ret = %d, cam_ota_failed_count = %d\r\n", ret, count);
                    if (count < 5) {
                        cam_model_restart();
                        write_restart_count(count + 1);
                    }
                } else {
                    printf("clear restart count\r\n");
                    write_restart_count(0);
                }
                remove_saved_version(options.commandOta);
            } else {
                ret = burn_firmware(options.file);
                SonixCam_RestartDevice();
            }
        } else {
            printf("fw path is not valid!\n");
            ret = -1;
        }
    }
    SonixCam_UnInit();
end:
    if (options.port != NULL) {
        free(options.port);
    }
    if (options.file != NULL) {
        free(options.file);
    }
    return ret;
}
