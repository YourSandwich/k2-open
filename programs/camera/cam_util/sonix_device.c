// SONiX's camera library below SonixCamera.c: the video node, the chip's registers, its I2C port and its serial flash.
// Matches stock cam_util 1.1.8.0, 0x22040-0x2975b. The file's name in stock is not known, all names in it were chosen here.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "sonix_device.h"

#include <fcntl.h>
#include <linux/usb/video.h>
#include <linux/uvcvideo.h>
#include <linux/videodev2.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

// One version of a chip. What the members without a name are for does not show in this program.
typedef struct {
    unsigned short nameAddress;
    char name[5];
    unsigned char version;
    unsigned char variant;
    unsigned char number;
    unsigned short flashTypeRegister;
    unsigned short unknown12;
    unsigned short unknown14;
    int params;
    int laterVersions; // the entry also stands for higher versions
    int unknown24;
    int hasFlashOpcodes; // the opcodes of the flash can be set in registers 0x5f3 to 0x5fb
    int unknown32;
    int hasBootSource;
    int unknown40;
} ChipInfo;

// What the unit gets before a transfer in blocks of 64 bytes.
typedef struct __attribute__((packed)) {
    int start;
    unsigned char direction; // 0x80 reads
    unsigned char block;
    int end;
    unsigned char unknown10;
    unsigned char unknown11;
} LargeCommand;

unsigned short nameAddresses[6] = {0x9ff8, 0xd2b2, 0xdff8, 0xbff8, 0xc7f8, 0xaff8};

ChipInfo chips[40] = {
    {0x9ff8, "220R0", 1, 0x00, 0x00, 0x03c5, 0x0000, 0x0000, 0xa000, 1, 0, 0, 0, 0, 0},
    {0x9ff8, "225R0", 3, 0x00, 0x00, 0x031d, 0x0000, 0x01e8, 0xa000, 1, 0, 0, 0, 0, 0},
    {0x9ff8, "250R0", 1, 0x00, 0x00, 0x0530, 0x0000, 0x01e8, 0xa000, 0, 0, 0, 0, 0, 0},
    {0x9ff8, "250R0", 2, 0x00, 0x00, 0x05f0, 0x0000, 0x01e8, 0xa000, 1, 0, 0, 0, 0, 0},
    {0xd2b2, "230R0", 1, 0x00, 0x00, 0x0530, 0x0000, 0x01e8, 0xe000, 0, 0, 0, 0, 0, 0},
    {0xdff8, "230R0", 2, 0x00, 0x00, 0x05e0, 0x0000, 0x01e8, 0xe000, 0, 1, 0, 0, 0, 0},
    {0xdff8, "230R0", 3, 0x00, 0x03, 0x05f0, 0x0000, 0x01e8, 0xe000, 1, 1, 0, 0, 0, 0},
    {0xdff8, "231R0", 1, 0x00, 0x01, 0x05f0, 0x0000, 0x01e8, 0xe000, 0, 1, 0, 0, 0, 0},
    {0xdff8, "216R0", 1, 0x00, 0x01, 0x05f0, 0x0000, 0x0148, 0xe000, 1, 1, 1, 1, 0, 0},
    {0xbff8, "215R0", 1, 0x00, 0x00, 0x05f0, 0x0000, 0x01e8, 0xc000, 1, 0, 0, 0, 0, 0},
    {0xbff8, "236R0", 1, 0x00, 0x00, 0x0690, 0x0000, 0x01e8, 0xc000, 0, 0, 0, 0, 0, 0},
    {0xbff8, "236R0", 2, 0x00, 0x02, 0x05f0, 0x0000, 0x01e8, 0xc000, 1, 1, 0, 0, 0, 0},
    {0xbff8, "256R0", 1, 0x00, 0x01, 0x05f0, 0x0000, 0x01e8, 0xc000, 1, 1, 1, 0, 0, 0},
    {0xbff8, "231R0", 2, 0x10, 0x01, 0x05f0, 0x6000, 0x61e8, 0xc000, 1, 1, 1, 0, 0, 0},
    {0xbff8, "266R0", 1, 0x00, 0x01, 0x05f0, 0x0000, 0x01e8, 0xc000, 1, 1, 1, 0, 0, 0},
    {0xbff8, "276R0", 1, 0x40, 0x06, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 1, 0, 0},
    {0xbff8, "275R0", 1, 0x30, 0x05, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 1, 0, 0},
    {0xbff8, "290R0", 1, 0x60, 0x07, 0x05f0, 0x0000, 0x0148, 0xc000, 0, 1, 1, 1, 0, 0},
    {0xbff8, "290R0", 2, 0x61, 0x20, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 1, 1, 0},
    {0xbff8, "286R0", 1, 0x41, 0x19, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 1, 1, 1},
    {0xbff8, "288R0", 1, 0x42, 0x21, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 1, 1, 1},
    {0xbff8, "288R0", 1, 0x42, 0x21, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 1, 1, 1},
    {0xbff8, "270R0", 1, 0x43, 0x22, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 1, 1, 1},
    {0xbff8, "271R0", 1, 0x43, 0x22, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 1, 1, 1},
    {0xbff8, "280R0", 1, 0x45, 0x23, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 1, 1, 1},
    {0xbff8, "281R0", 1, 0x45, 0x23, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 1, 1, 1},
    {0xc7f8, "232R0", 1, 0x20, 0x05, 0x05f0, 0x0000, 0x0148, 0xe000, 0, 1, 1, 1, 0, 0},
    {0xc7f8, "232R0", 2, 0x50, 0x07, 0x05f0, 0x0000, 0x0148, 0xe000, 1, 1, 1, 1, 1, 1},
    {0xaff8, "272R0", 1, 0x46, 0x25, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 1, 1, 1},
    {0xaff8, "273R0", 1, 0x46, 0x25, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 1, 1, 1},
    {0xaff8, "275R0", 1, 0x46, 0x25, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 1, 1, 1},
    {0xaff8, "283R0", 1, 0x46, 0x24, 0x05f0, 0x0000, 0x0148, 0xc000, 0, 1, 1, 0, 1, 0},
    {0x9ff8, "292R0", 1, 0x61, 0x08, 0x05f0, 0x0000, 0x0148, 0xc000, 0, 1, 1, 0, 1, 0},
    {0xaff8, "287R0", 1, 0x46, 0x31, 0x05f0, 0x0000, 0x0148, 0xc000, 0, 1, 1, 0, 1, 0},
    {0xaff8, "267R0", 1, 0x46, 0x32, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 1, 1, 1},
    {0xaff8, "276R0", 1, 0x46, 0x35, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 1, 0, 0},
    {0xaff8, "285R0", 1, 0x46, 0x36, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 0, 1, 0},
    {0xaff8, "286R0", 1, 0x46, 0x36, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 0, 1, 0},
    {0xaff8, "289R0", 1, 0x46, 0x40, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 0, 1, 0},
    {0xaff8, "290R0", 1, 0x46, 0x40, 0x05f0, 0x0000, 0x0148, 0xc000, 1, 1, 1, 0, 1, 0},
};

// The registers in use: select_registers fills these from the chip's family.
unsigned short chipIdRegister = 0x101f;
unsigned short systemRegister = 0x1073;
unsigned short register1005 = 0x1005;
unsigned short portValueRegister = 0x1006;
unsigned short portEnableRegister = 0x1007;
unsigned short flashStateRegister = 0x1084;
unsigned short flashModeRegister = 0x1080;
unsigned short flashSelectRegister = 0x1091;
unsigned short flashOutRegister = 0x1082;
unsigned short flashInRegister = 0x1083;
unsigned short flashGoRegister = 0x1081;
unsigned short register1088 = 0x1088;
unsigned short register1089 = 0x1089;
unsigned short i2cControlRegister = 0x10d0;
unsigned short i2cSpeedRegister = 0x10d9;
unsigned short i2cGoRegister = 0x10d7;
unsigned short i2cModeRegister = 0x10d8;
unsigned short i2cSlaveRegister = 0x10d1;
unsigned short i2cDataRegister = 0x10d2;
unsigned short register1002 = 0x1002;
int unused4013c = 0x300;

unsigned short families[2][20] = {
    {0x101f, 0x1073, 0x1005, 0x1006, 0x1007, 0x1084, 0x1080, 0x1091, 0x1082, 0x1083,
     0x1081, 0x1088, 0x1089, 0x10d0, 0x10d9, 0x10d7, 0x10d8, 0x10d1, 0x10d2, 0x1002},
    {0x80f0, 0x8c00, 0x8200, 0x8201, 0x8202, 0x8e04, 0x8e00, 0x8e11, 0x8e02, 0x8e03,
     0x8e01, 0x8e08, 0x8e09, 0x8600, 0x8609, 0x8607, 0x8608, 0x8601, 0x8602, 0x8045},
};

unsigned char xuUnit = 3;

// Read, write enable, program, write status, erase all, erase a sector, write disable.
unsigned char flashOpcodes[5][7] = {
    {0x03, 0x04, 0x03, 0x05, 0x03, 0x03, 0x04}, {0x03, 0x06, 0x02, 0x01, 0x60, 0x20, 0x04},
    {0x03, 0x06, 0x02, 0x01, 0x60, 0x20, 0x04}, {0x03, 0x06, 0x02, 0x01, 0xc7, 0xd7, 0x04},
    {0x03, 0x06, 0xaf, 0x01, 0x60, 0x20, 0x04},
};

// The three bytes of a flash's id (0xff: any) and its type; 15 to 18 have no name in SERIAL_FLASH_TYPE.
unsigned char flashTypes[25][6] = {
    {0x00, 0x00, 0x00, 0, 0, 0},  {0xc2, 0x20, 0x10, 1, 1, 1},  {0xc2, 0x22, 0x10, 1, 1, 1},
    {0xc2, 0x20, 0x13, 1, 1, 1},  {0x1f, 0x65, 0x01, 4, 2, 1},  {0x9d, 0x20, 0xff, 8, 3, 1},
    {0x9d, 0x7b, 0xff, 8, 3, 1},  {0x9d, 0x10, 0xff, 8, 3, 1},  {0xbf, 0x48, 0xff, 3, 4, 1},
    {0x20, 0x20, 0x11, 2, 1, 1},  {0x8c, 0x30, 0x10, 12, 1, 1}, {0xc8, 0x40, 0x10, 13, 1, 1},
    {0xc8, 0x40, 0x13, 13, 1, 1}, {0xef, 0x30, 0x10, 7, 1, 1},  {0xef, 0x30, 0x11, 7, 1, 1},
    {0x5e, 0x60, 0x13, 14, 1, 1}, {0x5e, 0x60, 0x12, 14, 1, 1}, {0xc2, 0x20, 0x11, 1, 1, 1},
    {0xb3, 0x60, 0x11, 15, 1, 1}, {0xb3, 0x60, 0x12, 15, 1, 1}, {0xb3, 0x60, 0x13, 15, 1, 1},
    {0x68, 0x40, 0x13, 16, 1, 1}, {0xa1, 0x28, 0x13, 17, 1, 1}, {0x5e, 0x60, 0x13, 18, 1, 1},
    {0x5e, 0x60, 0x12, 18, 1, 1},
};

unsigned int chip = 0;
int video = 0;
int longI2c = 0;
int largeBlocks = 0;
unsigned char chipId = 0;
unsigned char flashOpcodeSet = 0;
unsigned char flashMaker = 0;
unsigned char flashModel = 0;
unsigned char flashSize = 0;

static BOOL select_registers(int family);
static int find_xu_unit(void);
static BOOL read_boot_source(unsigned char *source);
static int count_flash_types(void);

BOOL open_camera(char *path)
{
    video = open(path, O_RDWR | O_NONBLOCK);
    if (video < 0) {
        return FALSE;
    }
    struct v4l2_capability capability = {0};
    if (ioctl(video, VIDIOC_QUERYCAP, &capability) < 0) {
        printf("Error opening device %s : unable to query device.\n", path);
        close(video);
        return FALSE;
    }
    printf("Device %s opened: %s.\n", path, capability.card);
    unsigned short unit = 0;
    unit = find_xu_unit();
    if (unit == 0) {
        return FALSE;
    }
    xuUnit = unit;
    unsigned char id;
    int family;
    DSP_ROM_TYPE rom = get_chip(&id, &family);
    if (rom == 0) {
        return FALSE;
    }
    if (!select_registers(family)) {
        return FALSE;
    }
    chipId = id;
    return TRUE;
}

BOOL close_camera(void)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    if (close(video) == -1) {
        perror("Fail to close fd");
        return FALSE;
    }
    longI2c = 0;
    largeBlocks = 0;
    chipId = 0;
    return TRUE;
}

int xu_get(unsigned char unit, unsigned char selector, unsigned short size, unsigned char *data)
{
    int result = 0;
    struct uvc_xu_control_query query;
    query.unit = unit;
    query.selector = selector;
    query.query = UVC_GET_CUR;
    query.size = size;
    query.data = data;
    result = ioctl(video, UVCIOC_CTRL_QUERY, &query);
    return result;
}

int xu_set(unsigned char unit, unsigned char selector, unsigned short size, unsigned char *data)
{
    int result = 0;
    struct uvc_xu_control_query query;
    query.unit = unit;
    query.selector = selector;
    query.query = UVC_SET_CUR;
    query.size = size;
    query.data = data;
    result = ioctl(video, UVCIOC_CTRL_QUERY, &query);
    return result;
}

BOOL restart_camera(void)
{
    char name[10] = {0};
    if (get_chip_name(name) != TRUE) {
        return FALSE;
    }
    if (chip == 0 || chip == 1) {
        return FALSE;
    }
    unsigned char value = 0;
    if (read_register(systemRegister, &value)) {
        value &= 0xfe;
        write_register(systemRegister, value);
    }
    return TRUE;
}

BOOL read_register(unsigned short addr, unsigned char *value)
{
    int result = 0;
    unsigned char unit = xuUnit;
    unsigned char selector = 1;
    unsigned short size = 4;
    unsigned char buffer[4];
    unsigned char *packet = buffer;
    *packet = addr;
    packet[1] = (unsigned short)(addr >> 8);
    packet[2] = 0;
    packet[3] = 0xff;
    result = xu_set(unit, selector, size, packet);
    if (result < 0) {
        printf("ioctl(UVCIOC_CTRL_SET) FAILED (%i) \n", result);
        return FALSE;
    }
    packet[3] = 0;
    result = xu_get(unit, selector, size, packet);
    if (result < 0) {
        printf("ioctl(UVCIOC_CTRL_GET) FAILED (%i)\n", result);
        return FALSE;
    }
    *value = packet[2];
    if (result < 0) {
        return FALSE;
    }
    return TRUE;
}

BOOL write_register(unsigned short addr, unsigned char value)
{
    int result = 0;
    unsigned char unit = xuUnit;
    unsigned char selector = 1;
    unsigned short size = 4;
    unsigned char buffer[4];
    unsigned char *packet = buffer;
    *packet = addr;
    packet[1] = (unsigned short)(addr >> 8);
    packet[2] = value;
    packet[3] = 0;
    result = xu_set(unit, selector, size, packet);
    if (result < 0) {
        printf("ioctl(UVCIOC_CTRL_SET) FAILED (%i) \n", result);
        return FALSE;
    }
    if (result < 0) {
        return FALSE;
    }
    return TRUE;
}

static BOOL select_registers(int family)
{
    if (family < 0 || family > 1) {
        return FALSE;
    }
    int unused __attribute__((unused)) = 0;
    unsigned char id;
    int found = -1;
    get_chip(&id, &found);
    if (id == 136 || id == 134 || id == 137 || id == 144) {
        longI2c = 1;
    }
    char name[10] = {0};
    if (get_chip_name(name)) {
        if (chip == 15 || chip == 20 || chip == 38 || chip == 39 || chip == 37) {
            largeBlocks = 1;
        }
    }
    chipIdRegister = families[family][0];
    systemRegister = families[family][1];
    register1005 = families[family][2];
    portValueRegister = families[family][3];
    portEnableRegister = families[family][4];
    flashStateRegister = families[family][5];
    flashModeRegister = families[family][6];
    flashSelectRegister = families[family][7];
    flashOutRegister = families[family][8];
    flashInRegister = families[family][9];
    flashGoRegister = families[family][10];
    register1088 = families[family][11];
    register1089 = families[family][12];
    i2cControlRegister = families[family][13];
    i2cSpeedRegister = families[family][14];
    i2cGoRegister = families[family][15];
    i2cModeRegister = families[family][16];
    i2cSlaveRegister = families[family][17];
    i2cDataRegister = families[family][18];
    register1002 = families[family][19];
    return TRUE;
}

static BOOL read_register_retrying(int addr, unsigned char *value)
{
    unsigned char read = 0;
    int ok = 1;
    for (int i = 0; i <= 2; i++) {
        ok = read_register(addr, &read);
        if (ok == 1) {
            break;
        }
    }
    if (ok != 1) {
        return FALSE;
    }
    *value = read;
    return TRUE;
}

DSP_ROM_TYPE get_chip(unsigned char *id, int *family)
{
    int rom = 0;
    unsigned char value = 0;
    int found = -1;
    for (unsigned char i = 0; i <= 1; i++) {
        if (!read_register_retrying(families[i][0], &value)) {
            return rom;
        }
        switch (value) {
        case 21:
        case 22:
        case 34:
        case 35:
        case 37:
        case 50:
        case 51:
        case 86:
        case 112:
        case 113:
        case 117:
        case 135:
        case 136:
            found = 0;
            rom = 2;
            break;
        case 118:
        case 131:
        case 146:
            found = 0;
            rom = 3;
            break;
        case 133:
            found = 1;
            rom = 4;
            break;
        case 134:
            found = 1;
            rom = 3;
            break;
        case 137:
        case 144:
            found = 1;
            rom = 3;
            break;
        case 103:
            found = 0;
            rom = 1;
            break;
        default:
            rom = 0;
            break;
        }
        if (rom != 0) {
            *id = value;
            *family = found;
            return rom;
        }
    }
    return rom;
}

BOOL sensor_read(unsigned char slave, unsigned short addr, unsigned char addrLen, unsigned short *value,
                 unsigned char len, int fast)
{
    if (len == 0) {
        return FALSE;
    }
    if (addrLen > 2) {
        addrLen = 2;
    }
    if (len > 2) {
        len = 2;
    }
    puts("test 1");
    unsigned short nothing = 0;
    if (!sensor_write(slave, addr, addrLen, nothing, 0, fast)) {
        return FALSE;
    }
    puts("test 2");
    unsigned char speed;
    if (fast != 0) {
        read_register(i2cSpeedRegister, &speed);
        write_register(i2cSpeedRegister, speed | 3);
    } else if (!write_register(i2cSpeedRegister, 1)) {
        return FALSE;
    }
    if (!write_register(i2cModeRegister, 1)) {
        return FALSE;
    }
    unsigned char control = 0;
    if (!read_register(i2cControlRegister, &control)) {
        return FALSE;
    }
    if ((control & 1) != 0) {
        if (!write_register(i2cControlRegister, len << 4 | 0x83)) {
            return FALSE;
        }
    } else if (!write_register(i2cControlRegister, len << 4 | 0x82)) {
        return FALSE;
    }
    if (!write_register(i2cSlaveRegister, slave)) {
        return FALSE;
    }
    int data = i2cDataRegister;
    while (data <= i2cDataRegister + 4) {
        if (!write_register(data++, 0)) {
            return FALSE;
        }
    }
    if (!write_register(i2cGoRegister, 16)) {
        return FALSE;
    }
    unsigned char read = 0;
    for (int i = 0; i <= 9 && (read & 4) == 0; i++) {
        if (!read_register(i2cControlRegister, &read)) {
            return FALSE;
        }
        usleep(1000);
    }
    if ((read & 12) != 4) {
        return FALSE;
    }
    if (!read_register(i2cDataRegister, &read)) {
        return FALSE;
    }
    if (!read_register(i2cDataRegister + 1, &read)) {
        return FALSE;
    }
    if (!read_register(i2cDataRegister + 2, &read)) {
        return FALSE;
    }
    if (!read_register(i2cDataRegister + 3, &read)) {
        return FALSE;
    }
    if (len == 2) {
        *value = read * 256;
    }
    if (!read_register(i2cDataRegister + 4, &read)) {
        return FALSE;
    }
    if (len == 2) {
        *value = *value | read;
    } else if (len == 1) {
        *value = read;
    }
    return TRUE;
}

BOOL sensor_write(unsigned char slave, unsigned short addr, unsigned char addrLen, unsigned short value,
                  unsigned char len, int fast)
{
    if (addrLen > 2) {
        addrLen = 2;
    }
    if (len > 2) {
        len = 2;
    }
    unsigned char speed;
    if (fast != 0) {
        read_register(i2cSpeedRegister, &speed);
        write_register(i2cSpeedRegister, speed | 3);
    } else if (!write_register(i2cSpeedRegister, 1)) {
        return FALSE;
    }
    if (!write_register(i2cModeRegister, 1)) {
        return FALSE;
    }
    unsigned char control = 0;
    if (!read_register(i2cControlRegister, &control)) {
        return FALSE;
    }
    if ((control & 1) != 0) {
        if (!write_register(i2cControlRegister, (addrLen + len) << 4 | 0x81)) {
            return FALSE;
        }
    } else if (write_register(i2cControlRegister, (addrLen + len) << 4 | 0x80) == 0) {
        return FALSE;
    }
    if (!write_register(i2cSlaveRegister, slave)) {
        return FALSE;
    }
    unsigned short data = i2cDataRegister;
    if (addrLen > 1) {
        if (!write_register(data++, (unsigned short)(addr >> 8))) {
            return FALSE;
        }
        if (!write_register(data++, addr)) {
            return FALSE;
        }
    } else {
        if (!write_register(data++, addr)) {
            return FALSE;
        }
    }
    if (len > 1) {
        if (!write_register(data++, (unsigned short)(value >> 8))) {
            return FALSE;
        }
        if (!write_register(data++, value)) {
            return FALSE;
        }
    } else {
        if (!write_register(data++, value)) {
            return FALSE;
        }
    }
    while (i2cDataRegister + 4 >= data) {
        if (!write_register(data++, 0)) {
            return FALSE;
        }
    }
    if (!write_register(i2cGoRegister, 16)) {
        return FALSE;
    }
    unsigned char status = 0;
    for (int i = 0; i <= 9 && (status & 4) == 0; i++) {
        if (!read_register(i2cControlRegister, &status)) {
            return FALSE;
        }
        usleep(1000);
    }
    printf("flat 4, value=%x, ret=%x\n", status, status & 12);
    if ((status & 12) == 4) {
        return TRUE;
    }
    return FALSE;
}

static BOOL read_register_word(unsigned short addr, int *value)
{
    unsigned char bytes[4] = {0};
    read_register(addr, bytes);
    read_register(addr + 1, &bytes[1]);
    read_register(addr + 2, &bytes[2]);
    read_register(addr + 3, &bytes[3]);
    *value = bytes[0] << (24 + bytes[1]) << (16 + bytes[2]) << (8 + bytes[0]);
    return TRUE;
}

static BOOL write_register_word(unsigned short addr, int value)
{
    write_register(addr, value >> 24);
    write_register(addr + 1, value >> 16);
    write_register(addr + 2, value >> 8);
    write_register(addr + 3, value);
    return TRUE;
}

int has_second_i2c(void)
{
    return longI2c;
}

int has_large_blocks(void)
{
    return largeBlocks;
}

BOOL prepare_large_blocks(void)
{
    char name[8] = {0};
    if (!get_chip_name(name)) {
        return FALSE;
    }
    switch (chip) {
    case 15:
    case 16:
    case 33: {
        unsigned char value = 0;
        if (!read_register(0x100d, &value)) {
            return FALSE;
        }
        value &= 0xfb;
        if (!write_register(0x100d, value)) {
            return FALSE;
        }
        if (!write_register(0x1090, 1)) {
            return FALSE;
        }
        break;
    }
    case 20:
    case 37:
        if (!write_register(0x8045, 4)) {
            return FALSE;
        }
        if (!write_register(0x8e10, 4)) {
            return FALSE;
        }
        break;
    case 38:
    case 39:
        if (!write_register(0x8045, 10)) {
            return FALSE;
        }
        if (!write_register(0x8e10, 1)) {
            return FALSE;
        }
        break;
    default:
        break;
    }
    return TRUE;
}

static void stop_large_blocks(void)
{
    int start = 0;
    int end = 0;
    read_register_word(0x337, (int *)start);
    read_register_word(0x33b, (int *)end);
    if (start != end) {
        write_register_word(0x337, 0);
        write_register_word(0x33b, 0);
        write_register(0x335, 0);
    }
}

BOOL start_large_read(int addr, int size, int block)
{
    stop_large_blocks();
    LargeCommand command = {0};
    command.start = addr;
    command.block = block;
    command.end = addr + size;
    command.unknown10 = 11;
    command.unknown11 = 1;
    command.direction = 0x80;
    return write_large_block(0, (unsigned char *)&command, sizeof(command));
}

BOOL start_large_write(int addr, int size, int block)
{
    stop_large_blocks();
    LargeCommand command = {0};
    command.start = addr;
    command.block = block;
    command.end = addr + size;
    command.unknown10 = 11;
    command.unknown11 = 1;
    command.direction = 0;
    return write_large_block(0, (unsigned char *)&command, sizeof(command));
}

BOOL read_large_block(int addr, unsigned char *data, unsigned char size)
{
    (void)addr;
    if (data == NULL || size == 0 || size > 64) {
        return FALSE;
    }
    unsigned char buffer[64] = {0};
    unsigned char unit = xuUnit;
    unsigned char selector = 1;
    unsigned short length = 64;
    int result = 0;
    result = xu_get(unit, selector, length, buffer);
    if (result < 0) {
        printf("read xu6 error %d\n", result);
        return FALSE;
    }
    memcpy(data, buffer, size);
    return TRUE;
}

BOOL write_large_block(int addr, unsigned char *data, unsigned char size)
{
    (void)addr;
    if (data == NULL || size == 0 || size > 64) {
        return FALSE;
    }
    unsigned char buffer[64] = {0};
    memcpy(buffer, data, size);
    unsigned char unit = xuUnit;
    unsigned char selector = 1;
    unsigned short length = 64;
    int result = 0;
    result = xu_set(unit, selector, length, buffer);
    if (result < 0) {
        printf("write xu6 error %d\n", result);
        return FALSE;
    }
    return TRUE;
}

BOOL read_flash_large(int addr, unsigned char *data, int size)
{
    int block = 64;
    int done = 0;
    int at = addr;
    prepare_large_blocks();
    start_large_read(at, size, 64);
    int blocks = size / block;
    int rest = size - size / block * block;
    unsigned char buffer[64];
    for (int i = 0; i < blocks; i++) {
        memset(buffer, 0xff, block);
        if (!read_large_block(at, buffer, block)) {
            return FALSE;
        }
        memcpy(data + done, buffer, 64);
        done += block;
        at += block;
    }
    if (rest > 0) {
        memset(buffer, 0xff, block);
        if (!read_large_block(at, buffer, rest)) {
            return FALSE;
        }
        memcpy(data + done, buffer, rest);
    }
    return TRUE;
}

BOOL write_flash_large(int addr, unsigned char *data, int size)
{
    int block = 64;
    int at = addr;
    prepare_large_blocks();
    start_large_write(addr, size, 64);
    int blocks = size / block;
    int rest = size - size / block * block;
    unsigned char buffer[64];
    for (int i = 0; i < blocks; i++) {
        memcpy(buffer, data + i * block, block);
        if (!write_large_block(at, buffer, block)) {
            return FALSE;
        }
        at += block;
    }
    if (rest > 0) {
        memset(buffer, 0xff, block);
        memcpy(buffer, data + blocks * block, rest);
        if (!write_large_block(at, buffer, rest)) {
            return FALSE;
        }
    }
    return TRUE;
}

static BOOL set_i2c_bit(int addr, unsigned char bit)
{
    unsigned char value;
    if (!read_register(addr, &value)) {
        return FALSE;
    }
    unsigned char changed = 1 << bit | value;
    return write_register(addr, changed);
}

static BOOL clear_i2c_bit(int addr, unsigned char bit)
{
    unsigned char value;
    if (!read_register(addr, &value)) {
        return FALSE;
    }
    unsigned char changed = value & ~(signed char)(1 << bit);
    return write_register(addr, changed);
}

static BOOL i2c_write_short(unsigned char slave, unsigned short addr, unsigned char addrLen, unsigned char *data,
                            unsigned char len, int fast)
{
    unsigned short control = 0x8620;
    unsigned short start = 0x8621;
    unsigned short slaveRegister = 0x8622;
    unsigned short data5 = 0x8628;
    unsigned char value;
    if (fast != 0) {
        read_register(i2cSpeedRegister, &value);
        write_register(i2cSpeedRegister, value | 3);
    }
    if (!clear_register_bit(control, 7)) {
        return FALSE;
    }
    if (!write_register(slaveRegister, slave)) {
        return FALSE;
    }
    unsigned char mode = 0;
    if (!read_register(control, &mode)) {
        return FALSE;
    }
    if ((mode & 1) != 0) {
        if (!write_register(control, (addrLen + len) << 4 | 5)) {
            return FALSE;
        }
    } else if (!write_register(control, (addrLen + len) << 4 | 4)) {
        return FALSE;
    }
    unsigned short to = data5;
    if (addrLen > 1) {
        if (!write_register(to++, (unsigned short)(addr >> 8))) {
            return FALSE;
        }
    }
    if (!write_register(to++, addr)) {
        return FALSE;
    }
    for (int i = 0; i < len; i++) {
        if (!write_register(to++, data[i])) {
            return FALSE;
        }
    }
    while (data5 + 4 >= to) {
        if (!write_register(to++, 0)) {
            return FALSE;
        }
    }
    if (!write_register(start, 1)) {
        return FALSE;
    }
    unsigned char status = 0;
    int tries = 0;
    for (tries = 0; tries <= 9 && (status & 2) == 0; tries++) {
        if (!read_register(start, &status)) {
            return FALSE;
        }
        usleep(1000);
    }
    if (tries > 9) {
        return FALSE;
    }
    if (!read_register(control, &value)) {
        return FALSE;
    }
    if ((value & 8) != 0) {
        return FALSE;
    }
    return TRUE;
}

static BOOL i2c_write_long(unsigned char slave, unsigned short addr, unsigned char addrLen, unsigned char *data,
                           unsigned char len, int fast)
{
    (void)fast;
    unsigned short control = 0x8620;
    unsigned short start = 0x862a;
    unsigned short slaveRegister = 0x8621;
    unsigned short first = 0x8622;
    unsigned char most = 8;
    if (chipId != 134) {
        control = 0x8640;
        start = 0x864a;
        slaveRegister = 0x8641;
        first = 0x8642;
    }
    set_i2c_bit(control, 0);
    clear_i2c_bit(control, 4);
    if (!write_register(slaveRegister, slave)) {
        return FALSE;
    }
    unsigned char bytes[257] = {0};
    memcpy(bytes, &addr, addrLen);
    memcpy(&bytes[addrLen], data, len);
    unsigned char left = addrLen + len;
    unsigned char i;
    unsigned char count;
    unsigned char sent = 0;
    unsigned char at = 0;
    unsigned char stop = 0;
    unsigned short to = first;
    while (left != 0) {
        if (left > most) {
            count = most;
            sent += most;
            left -= most;
        } else {
            count = left;
            left = 0;
            stop = 16;
        }
        to = first;
        for (i = 0; i < count; i++) {
            if (!write_register(to++, bytes[at++])) {
                return FALSE;
            }
        }
        while (to < first + most) {
            if (!write_register(to++, 0)) {
                return FALSE;
            }
        }
        if (!write_register(start, (count - 1) << 5 | stop | 1)) {
            return FALSE;
        }
        unsigned char status = 0;
        for (i = 0; i <= 9 && (status & 64) == 0; i++) {
            if (!read_register(control, &status)) {
                return FALSE;
            }
            usleep(1000);
        }
        if (i > 9) {
            return FALSE;
        }
        unsigned char error;
        if (!read_register(control, &error)) {
            return FALSE;
        }
        if ((signed char)error < 0) {
            return FALSE;
        }
    }
    return TRUE;
}

static BOOL i2c_read_short(unsigned char slave, unsigned short addr, unsigned char addrLen, unsigned char *data,
                           unsigned char len, int fast)
{
    unsigned short control = 0x8620;
    unsigned short start = 0x8621;
    unsigned short slaveRegister = 0x8622;
    unsigned short data5 = 0x8628;
    if (len == 0) {
        return FALSE;
    }
    if (addrLen > 2) {
        addrLen = 2;
    }
    if (len > 2) {
        len = 2;
    }
    unsigned short nothing = 0;
    if (!i2c_write(slave, addr, addrLen, (unsigned char *)(unsigned int)nothing, 0, fast)) {
        return FALSE;
    }
    unsigned char value;
    if (fast != 0) {
        read_register(i2cSpeedRegister, &value);
        write_register(i2cSpeedRegister, value | 3);
    }
    if (!clear_register_bit(control, 7)) {
        return FALSE;
    }
    if (!write_register(slaveRegister, slave)) {
        return FALSE;
    }
    unsigned char mode = 0;
    if (!read_register(control, &mode)) {
        return FALSE;
    }
    if ((mode & 1) != 0) {
        if (!write_register(control, len << 4 | 7)) {
            return FALSE;
        }
    } else if (!write_register(control, len << 4 | 6)) {
        return FALSE;
    }
    for (unsigned short j = data5; data5 + 4 >= j; j++) {
        if (!write_register(j, 0)) {
            return FALSE;
        }
    }
    if (!write_register(start, 1)) {
        return FALSE;
    }
    unsigned char status = 0;
    int i = 0;
    for (i = 0; i <= 9 && (status & 2) == 0; i++) {
        if (!read_register(start, &status)) {
            return FALSE;
        }
        usleep(1000);
    }
    if (i > 9) {
        return FALSE;
    }
    if (!read_register(control, &value)) {
        return FALSE;
    }
    if ((value & 8) != 0) {
        return FALSE;
    }
    for (i = 0; i < len; i++) {
        if (!read_register(i + data5, &status)) {
            return FALSE;
        }
        data[i] = status;
    }
    return TRUE;
}

static BOOL i2c_read_long(unsigned char slave, unsigned short addr, unsigned char addrLen, unsigned char *data,
                          unsigned char len, int fast)
{
    unsigned short control = 0x8620;
    unsigned short start = 0x862a;
    unsigned short slaveRegister = 0x8621;
    unsigned short first = 0x8622;
    unsigned char most = 8;
    if (chipId != 134) {
        control = 0x8640;
        start = 0x864a;
        slaveRegister = 0x8641;
        first = 0x8642;
    }
    if (len == 0) {
        return FALSE;
    }
    unsigned short nothing __attribute__((unused)) = 0;
    if (!i2c_write_long(slave, addr, addrLen, data, 0, fast)) {
        return FALSE;
    }
    set_i2c_bit(control, 0);
    set_i2c_bit(control, 4);
    if (!write_register(slaveRegister, slave)) {
        return FALSE;
    }
    unsigned char left = len;
    unsigned char count;
    unsigned char received = 0;
    unsigned char at = 0;
    unsigned char stop = 0;
    while (left != 0) {
        if (left > most) {
            count = most;
            received += most;
            left -= most;
        } else {
            count = left;
            left = 0;
            stop = 16;
        }
        for (unsigned short to = first; to < first + most; to++) {
            if (!write_register(to, 0)) {
                return FALSE;
            }
        }
        if (!write_register(start, (count - 1) << 5 | stop | 1)) {
            return FALSE;
        }
        unsigned char status = 0;
        int i = 0;
        for (i = 0; i <= 9 && (status & 64) == 0; i++) {
            if (!read_register(control, &status)) {
                return FALSE;
            }
            usleep(1000);
        }
        if (i > 9) {
            return FALSE;
        }
        unsigned char error;
        if (!read_register(control, &error)) {
            return FALSE;
        }
        if ((signed char)error < 0) {
            return FALSE;
        }
        for (i = 0; i < count; i++) {
            if (!read_register(i + first, &status)) {
                return FALSE;
            }
            data[at++] = status;
        }
    }
    return TRUE;
}

int i2c_read(unsigned char slave, unsigned short addr, unsigned char addrLen, unsigned char *data, unsigned char len,
             int fast)
{
    int ok = 0;
    switch (chipId) {
    case 133:
        ok = i2c_read_short(slave, addr, addrLen, data, len, fast);
        break;
    case 134:
    case 137:
    case 144:
        ok = i2c_read_long(slave, addr, addrLen, data, len, fast);
        break;
    default:
        break;
    }
    return ok;
}

int i2c_write(unsigned char slave, unsigned short addr, unsigned char addrLen, unsigned char *data, unsigned char len,
              int fast)
{
    int ok = 0;
    switch (chipId) {
    case 133:
        ok = i2c_write_short(slave, addr, addrLen, data, len, fast);
        break;
    case 134:
    case 137:
    case 144:
        ok = i2c_write_long(slave, addr, addrLen, data, len, fast);
        break;
    default:
        break;
    }
    return ok;
}

BOOL read_flash_block(int addr, unsigned char *data, unsigned char size)
{
    unsigned char buffer[11] = {0};
    unsigned char unit = xuUnit;
    unsigned char selector = 3;
    unsigned short length = 11;
    unsigned char *packet = buffer;
    *packet = addr * 256 >> 8;
    packet[1] = addr >> 8;
    unsigned char bank;
    if (addr < 65536) {
        bank = 0x88;
    } else if (addr < 131072) {
        bank = 0x98;
    } else if (addr < 196608) {
        bank = 0xa8;
    } else {
        bank = 0xb8;
    }
    packet[2] = (bank & 0xf0) | size;
    if (xu_set(unit, selector, length, packet) < 0) {
        return FALSE;
    }
    if (xu_get(unit, selector, length, packet) < 0) {
        return FALSE;
    }
    memcpy(data, &packet[3], size);
    return TRUE;
}

BOOL write_flash_block(int addr, unsigned char *data, unsigned char size)
{
    unsigned char buffer[11] = {0};
    unsigned char unit = xuUnit;
    unsigned char selector = 3;
    unsigned short length = 11;
    unsigned char *packet = buffer;
    if (size > 8) {
        size = 8;
    }
    *packet = addr * 256 >> 8;
    packet[1] = addr >> 8;
    if (addr < 65536) {
        packet[2] = 8;
    } else if (addr < 131072) {
        packet[2] = 24;
    } else if (addr < 196608) {
        packet[2] = 40;
    } else {
        packet[2] = 56;
    }
    packet[2] = packet[2] & 0xf0;
    packet[2] = packet[2] | size;
    memcpy(&packet[3], data, size);
    if (xu_set(unit, selector, length, packet) < 0) {
        return FALSE;
    }
    return TRUE;
}

BOOL read_flash(int addr, unsigned char *data, int size)
{
    int from = addr;
    int blocks = size / 8;
    int rest = size % 8;
    int done = 0;
    unsigned char buffer[8];
    for (int i = 0; i < blocks; i++) {
        memset(buffer, 255, 8);
        if (!read_flash_block(from, buffer, sizeof(buffer))) {
            return FALSE;
        }
        memcpy(data + done, buffer, sizeof(buffer));
        done += 8;
        from += 8;
    }
    if (rest > 0) {
        memset(buffer, 255, 8);
        if (!read_flash_block(from, buffer, rest)) {
            return FALSE;
        }
        memcpy(data + done, buffer, rest);
    }
    return TRUE;
}

BOOL write_flash(int addr, unsigned char *data, int size)
{
    int to = addr;
    int blocks = size / 8;
    int rest = size % 8;
    unsigned char buffer[8];
    for (int i = 0; i < blocks; i++) {
        memcpy(buffer, data + i * 8, sizeof(buffer));
        if (!write_flash_block(to, buffer, sizeof(buffer))) {
            return FALSE;
        }
        to += 8;
    }
    if (rest > 0) {
        memset(buffer, 255, 8);
        memcpy(buffer, data + blocks * 8, rest);
        if (!write_flash_block(to, buffer, rest)) {
            return FALSE;
        }
    }
    return TRUE;
}

static int find_xu_unit(void)
{
    xuUnit = 3;
    unsigned char id;
    int family;
    DSP_ROM_TYPE rom = get_chip(&id, &family);
    if (rom != 0) {
        return 3;
    }
    xuUnit = 4;
    rom = get_chip(&id, &family);
    if (rom != 0) {
        return 4;
    }
    puts("Get uvc extend unit id fail");
    return 0;
}

static BOOL read_rom(int addr, unsigned char *data)
{
    int result __attribute__((unused)) = 0;
    unsigned char buffer[11] = {0};
    unsigned char unit = xuUnit;
    unsigned char selector = 4;
    unsigned short length = 11;
    unsigned char *packet = buffer;
    *packet = addr * 256 >> 8;
    packet[1] = addr >> 8;
    packet[2] = 8;
    if (xu_set(unit, selector, length, packet) < 0) {
        return FALSE;
    }
    if (xu_get(unit, selector, length, packet) < 0) {
        return FALSE;
    }
    memcpy(data, &packet[3], 8);
    return TRUE;
}

static BOOL find_chip_name(char *name)
{
    int i = 0;
    int j = 0;
    for (i = 0; i <= 5; i++) {
        unsigned char found[8];
        read_rom(nameAddresses[i], found);
        for (j = 0; j <= 39; j++) {
            if (chips[j].nameAddress == nameAddresses[i]) {
                if (chips[j].laterVersions != 0) {
                    if (memcmp(found, chips[j].name, 4) == 0 && found[5] >= chips[j].version) {
                        memcpy(name, found, sizeof(found));
                        chip = j;
                        return TRUE;
                    }
                } else if (memcmp(found, chips[j].name, 4) == 0 && found[5] == chips[j].version) {
                    memcpy(name, found, sizeof(found));
                    chip = j;
                    return TRUE;
                }
            }
        }
    }
    name = NULL;
    return FALSE;
}

BOOL get_chip_name(char *name)
{
    if (find_chip_name(name) == 1) {
        if (chip == 15) {
            unsigned char first = 0;
            unsigned char check = 0;
            read_register(0x1185, &first);
            first |= 0x70;
            write_register(0x1185, first);
            read_register(0x1185, &check);
            if (((check ^ first) & 0x70) == 0) {
                name[4] = '1';
            }
        }
        if (chip == 20) {
            unsigned char value = 0;
            unsigned char other = 0;
            read_register(0x101f, &value);
            if (value == 0x89) {
                name[2] = '9';
                chip = 21;
            } else {
                value = 0;
                read_register(0x1007, &value);
                value &= 0xdf;
                read_register(0x1006, &other);
                other |= 0x20;
                write_register(0x1007, value);
                write_register(0x1006, other);
                value = 0;
                read_register(0x1005, &value);
                if ((value & 0x20) != 0) {
                    name[4] = '1';
                } else {
                    other &= 0xdf;
                    write_register(0x1006, other);
                }
            }
        }
        if (chip == 23) {
            unsigned char value = 0;
            unsigned char other = 0;
            unsigned char id = 0;
            read_register(0x100a, &value);
            other = value & 0x10;
            value &= 0xef;
            write_register(0x100a, value);
            read_register(0x101f, &id);
            value |= other;
            write_register(0x100a, value);
            if (id == 0x70) {
                name[2] = '0';
                chip = 22;
            }
            value = 0;
            read_register(0x1007, &value);
            value &= 0xf7;
            other = 0;
            read_register(0x1006, &other);
            other |= 8;
            write_register(0x1007, value);
            write_register(0x1006, other);
            value = 0;
            read_register(0x1005, &value);
            if ((value & 8) != 0) {
                name[4] = '1';
                other &= 0xf7;
                write_register(0x1006, other);
            } else {
                value = 0;
                read_register(0x1007, &value);
                value &= 0xef;
                other = 0;
                read_register(0x1006, &other);
                other |= 0x10;
                write_register(0x1007, value);
                write_register(0x1006, other);
                value = 0;
                read_register(0x1005, &value);
                if ((value & 0x10) != 0) {
                    name[4] = '0';
                } else if (chip == 22) {
                    name[4] = '2';
                    other &= 0xef;
                    write_register(0x1006, other);
                }
            }
        }
        if (chip == 25) {
            unsigned char value = 0;
            unsigned char other = 0;
            unsigned char id = 0;
            read_register(0x100a, &value);
            other = value & 0x10;
            value &= 0xef;
            write_register(0x100a, value);
            read_register(0x101f, &id);
            value |= other;
            write_register(0x100a, value);
            if (id == 0x80) {
                name[2] = '0';
                chip = 24;
            }
            value = 0;
            read_register(0x1007, &value);
            value &= 0xf7;
            other = 0;
            read_register(0x1006, &other);
            other |= 8;
            write_register(0x1007, value);
            write_register(0x1006, other);
            value = 0;
            read_register(0x1005, &value);
            if ((value & 8) != 0) {
                name[4] = '1';
                other &= 0xf7;
                write_register(0x1006, other);
            } else {
                name[4] = '0';
            }
        }
        return TRUE;
    }
    name = NULL;
    return FALSE;
}

BOOL set_register_bit(int addr, unsigned char bit)
{
    unsigned char value;
    if (!read_register(addr, &value)) {
        return FALSE;
    }
    unsigned char changed;
    switch (bit) {
    case 0:
        changed = value | 1;
        break;
    case 1:
        changed = value | 2;
        break;
    case 2:
        changed = value | 4;
        break;
    case 3:
        changed = value | 8;
        break;
    case 4:
        changed = value | 16;
        break;
    case 5:
        changed = value | 32;
        break;
    case 6:
        changed = value | 64;
        break;
    case 7:
        changed = value | 0x80;
        break;
    default:
        break;
    }
    return write_register(addr, changed);
}

BOOL clear_register_bit(int addr, unsigned char bit)
{
    unsigned char value;
    if (!read_register(addr, &value)) {
        return FALSE;
    }
    unsigned char changed;
    switch (bit) {
    case 0:
        changed = value & 0xfe;
        break;
    case 1:
        changed = value & 0xfd;
        break;
    case 2:
        changed = value & 0xfb;
        break;
    case 3:
        changed = value & 0xf7;
        break;
    case 4:
        changed = value & 0xef;
        break;
    case 5:
        changed = value & 0xdf;
        break;
    case 6:
        changed = value & 0xbf;
        break;
    case 7:
        changed = value & 127;
        break;
    default:
        break;
    }
    return write_register(addr, changed);
}

BOOL xu_read(unsigned char *data, unsigned int size, unsigned char unit, unsigned char selector)
{
    int result = 0;
    unsigned char theUnit = unit;
    unsigned char theSelector = selector;
    unsigned short length = size;
    unsigned char *packet = data;
    result = xu_get(theUnit, theSelector, length, packet);
    if (result < 0) {
        return FALSE;
    }
    if (result < 0) {
        return FALSE;
    }
    return TRUE;
}

BOOL xu_write(unsigned char *data, unsigned int size, unsigned char unit, unsigned char selector)
{
    int result = 0;
    unsigned char theUnit = unit;
    unsigned char theSelector = selector;
    unsigned short length = size;
    unsigned char *packet = data;
    result = xu_set(theUnit, theSelector, length, packet);
    if (result < 0) {
        return FALSE;
    }
    return TRUE;
}

static void read_flash_id(unsigned char command, unsigned char dummies, unsigned char size)
{
    int value = 1;
    write_register(0x1080, value);
    value = 0;
    write_register(0x1091, value);
    value = command;
    write_register(0x1082, value);
    value = 1;
    write_register(0x1081, value);
    wait_flash_command();
    while (dummies != 0) {
        value = 0;
        write_register(0x1082, value);
        value = 1;
        write_register(0x1081, value);
        wait_flash_command();
        dummies--;
    }
    value = 0;
    write_register(0x1083, value);
    value = 2;
    write_register(0x1081, value);
    wait_flash_command();
    read_register(0x1083, &flashMaker);
    if (flashMaker == 127) {
        value = 0;
        write_register(0x1083, value);
        value = 2;
        write_register(0x1081, value);
        wait_flash_command();
        read_register(0x1083, &flashMaker);
    }
    value = 0;
    write_register(0x1083, value);
    value = 2;
    write_register(0x1081, value);
    wait_flash_command();
    read_register(0x1083, &flashModel);
    if (size == 2) {
        value = 0;
        write_register(0x1083, value);
        value = 2;
        write_register(0x1081, value);
        wait_flash_command();
        read_register(0x1083, &flashSize);
    } else {
        flashSize = 0xff;
    }
    value = 0;
    write_register(0x1080, value);
}

static int look_up_flash(void)
{
    unsigned char type = 0;
    unsigned char count = count_flash_types();
    unsigned char i;
    for (i = 1; i < count; i++) {
        if (flashTypes[i][0] == flashMaker && (flashTypes[i][1] == flashModel || flashTypes[i][1] == 0xff) &&
            (flashTypes[i][2] == flashSize || flashTypes[i][2] == 0xff)) {
            break;
        }
    }
    if (i == count) {
        i = 0;
    }
    type = flashTypes[i][3];
    return type;
}

static SERIAL_FLASH_TYPE identify_flash(void)
{
    read_flash_id(0x9f, 0, 2);
    int type = look_up_flash();
    if (type != 0) {
        goto end;
    }
    read_flash_id(0x15, 0, 1);
    type = look_up_flash();
    if (type != 0) {
        goto end;
    }
    read_flash_id(0x90, 3, 1);
    type = look_up_flash();
    if (type != 0) {
        goto end;
    }
    read_flash_id(0xab, 3, 1);
    type = look_up_flash();
    if (type != 0) {
        goto end;
    }
end:
    return type;
}

BOOL get_flash_type(SERIAL_FLASH_TYPE *type, int check)
{
    *type = identify_flash();
    unsigned char value = 0;
    if (check != 0 && *type == 0) {
        char name[8] = {0};
        if (!get_chip_name(name)) {
            return FALSE;
        }
        unsigned char id = 0;
        int family = -1;
        if (!get_chip(&id, &family)) {
            return FALSE;
        }
        if (!read_register(chips[chip].flashTypeRegister, &value)) {
            return FALSE;
        }
        if (value != 0 && value <= 18) {
            *type = value;
        } else {
            return FALSE;
        }
    }
    return TRUE;
}

BOOL unprotect_flash(SERIAL_FLASH_TYPE type)
{
    if (type == 0) {
        return FALSE;
    }
    char name[8] = {0};
    if (get_chip_name(name) != TRUE) {
        return FALSE;
    }
    unsigned char id;
    int family;
    DSP_ROM_TYPE rom = get_chip(&id, &family);
    if (rom == 0) {
        return FALSE;
    }
    unsigned char ports[2] = {0};
    if (rom == 2) {
        read_register(portEnableRegister, &ports[1]);
        ports[1] = ports[1] | 31;
        write_register(portEnableRegister, ports[1]);
        read_register(portEnableRegister, &ports[1]);
        read_register(portValueRegister, ports);
        ports[0] = ports[0] | 31;
        write_register(portValueRegister, ports[0]);
        read_register(portValueRegister, ports);
    } else {
        read_register(portEnableRegister, &ports[1]);
        ports[1] = 0xff;
        write_register(portEnableRegister, ports[1]);
        read_register(portEnableRegister, &ports[1]);
        read_register(portValueRegister, ports);
        ports[0] = 0xff;
        write_register(portValueRegister, ports[0]);
        read_register(portValueRegister, ports);
    }
    unsigned char setting = 0;
    switch (id) {
    case 22:
        read_flash(22580, &setting, 1);
        break;
    case 51:
        read_flash(15, &setting, 1);
        break;
    case 50:
    case 103:
    case 113:
    case 117:
    case 118:
    case 133:
    case 134:
    case 137:
    case 144:
        setting = 0xff;
        break;
    }
    unsigned char unusedD __attribute__((unused)) = 0;
    unsigned char source = 0;
    unsigned char unusedE __attribute__((unused)) = 0;
    int shifted = 0;
    short unused10 __attribute__((unused)) = -1;
    unsigned char old27 = 0;
    unsigned char old28 = 0;
    if (chips[chip].hasBootSource != 0) {
        read_boot_source(&source);
    }
    unusedE = setting >> 4 & 7;
    if (chip != 31 && chip != 32 && chip != 30 && chip != 33 && (setting & 12) == 8) {
        shifted = 1;
    }
    if (shifted != 0) {
        if ((setting & 3) == 2) {
            setting = 1;
        } else if ((setting & 3) == 3) {
            setting = 2;
        }
    } else {
        setting &= 3;
    }
    if (chips[chip].hasFlashOpcodes != 0) {
        if (!read_register(0x5f3, &old27)) {
            return FALSE;
        }
        if (shifted != 0) {
            if (!write_register(0x5f3, flashOpcodes[flashOpcodeSet][1])) {
                return FALSE;
            }
        } else if (!write_register(0x5f3, 6)) {
            return FALSE;
        }
        if (!write_register(0x5f8, 18)) {
            return FALSE;
        }
        if (!write_register(0x5f9, 18)) {
            return FALSE;
        }
        if (!write_register(0x5fa, 237)) {
            return FALSE;
        }
        if (!write_register(0x5fb, 237)) {
            return FALSE;
        }
        if (!read_register(0x5f5, &old28)) {
            return FALSE;
        }
        if (shifted != 0) {
            if (!write_register(0x5f5, flashOpcodes[flashOpcodeSet][2])) {
                return FALSE;
            }
        } else if (type == 3) {
            if (!write_register(0x5f5, 175)) {
                return FALSE;
            }
        } else if (!write_register(0x5f5, 2)) {
            return FALSE;
        }
    }
    if (chips[chip].hasBootSource != 0 && source == 2) {
        return TRUE;
    }
    if (!write_register(flashModeRegister, 1)) {
        return FALSE;
    }
    if (!write_register(flashSelectRegister, 0)) {
        return FALSE;
    }
    if (!write_register(flashOutRegister, 6)) {
        return FALSE;
    }
    if (!write_register(flashGoRegister, 1)) {
        return FALSE;
    }
    if (!wait_flash_command()) {
        return FALSE;
    }
    if (!write_register(flashSelectRegister, 1)) {
        return FALSE;
    }
    if (!wait_flash_idle()) {
        return FALSE;
    }
    if (type == 3) {
        if (!write_register(flashSelectRegister, 0)) {
            return FALSE;
        }
        if (!write_register(flashOutRegister, 80)) {
            return FALSE;
        }
        if (!write_register(flashGoRegister, 1)) {
            return FALSE;
        }
        if (!wait_flash_command()) {
            return FALSE;
        }
        if (!write_register(flashSelectRegister, 1)) {
            return FALSE;
        }
    }
    if (!write_register(flashSelectRegister, 0)) {
        return FALSE;
    }
    if (!write_register(flashOutRegister, 1)) {
        return FALSE;
    }
    if (!write_register(flashGoRegister, 1)) {
        return FALSE;
    }
    if (!wait_flash_command()) {
        return FALSE;
    }
    if (!write_register(flashOutRegister, 0)) {
        return FALSE;
    }
    if (!write_register(flashGoRegister, 1)) {
        return FALSE;
    }
    if (!wait_flash_command()) {
        return FALSE;
    }
    if (!write_register(flashSelectRegister, 1)) {
        return FALSE;
    }
    if (!wait_flash_idle()) {
        return FALSE;
    }
    if (!write_register(flashModeRegister, 0)) {
        return FALSE;
    }
    return TRUE;
}

BOOL erase_flash_sector(int addr, SERIAL_FLASH_TYPE type)
{
    unsigned char command = 32;
    switch (type) {
    case 2:
        command = 0xd8;
        break;
    case 1:
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 9:
    case 10:
    case 11:
    case 13:
    case 14:
    case 15:
    case 16:
    case 17:
    case 18:
        command = 32;
        break;
    case 8:
        command = 0xd7;
        break;
    case 0:
        return FALSE;
    default:
        break;
    }
    unsigned char value = 1;
    write_register(flashModeRegister, value);
    value = 0;
    write_register(flashSelectRegister, value);
    value = 6;
    write_register(flashOutRegister, value);
    value = 1;
    write_register(flashGoRegister, value);
    wait_flash_command();
    value = 1;
    write_register(flashSelectRegister, value);
    value = 0;
    write_register(flashSelectRegister, value);
    value = command;
    write_register(flashOutRegister, value);
    value = 1;
    write_register(flashGoRegister, value);
    wait_flash_command();
    value = addr >> 16;
    write_register(flashOutRegister, value);
    value = 1;
    write_register(flashGoRegister, value);
    wait_flash_command();
    value = addr >> 8;
    write_register(flashOutRegister, value);
    value = 1;
    write_register(flashGoRegister, value);
    wait_flash_command();
    value = addr;
    write_register(flashOutRegister, value);
    value = 1;
    write_register(flashGoRegister, value);
    wait_flash_command();
    value = 1;
    write_register(flashSelectRegister, value);
    wait_flash_command();
    value = 0;
    write_register(flashModeRegister, value);
    return TRUE;
}

BOOL erase_flash_block(int addr, SERIAL_FLASH_TYPE type)
{
    unsigned char command = 82;
    switch (type) {
    case 2:
    case 13:
    case 14:
    case 15:
    case 16:
        command = 0xd8;
        break;
    case 1:
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 17:
    case 18:
        command = 82;
        break;
    case 0:
        return FALSE;
    default:
        break;
    }
    unsigned char value = 1;
    write_register(flashModeRegister, value);
    value = 0;
    write_register(flashSelectRegister, value);
    value = 6;
    write_register(flashOutRegister, value);
    value = 1;
    write_register(flashGoRegister, value);
    wait_flash_command();
    value = 1;
    write_register(flashSelectRegister, value);
    value = 0;
    write_register(flashSelectRegister, value);
    value = command;
    write_register(flashOutRegister, value);
    value = 1;
    write_register(flashGoRegister, value);
    wait_flash_command();
    value = addr >> 16;
    write_register(flashOutRegister, value);
    value = 1;
    write_register(flashGoRegister, value);
    wait_flash_command();
    value = addr >> 8;
    write_register(flashOutRegister, value);
    value = 1;
    write_register(flashGoRegister, value);
    wait_flash_command();
    value = addr;
    write_register(flashOutRegister, value);
    value = 1;
    write_register(flashGoRegister, value);
    wait_flash_command();
    value = 1;
    write_register(flashSelectRegister, value);
    wait_flash_command();
    value = 0;
    write_register(flashModeRegister, value);
    return TRUE;
}

BOOL erase_flash(SERIAL_FLASH_TYPE type)
{
    int ok __attribute__((unused)) = 1;
    switch (type) {
    case 2:
    case 7:
    case 8:
    case 10:
        write_register(flashModeRegister, 1);
        write_register(flashSelectRegister, 0);
        write_register(flashOutRegister, 6);
        write_register(flashGoRegister, 1);
        wait_flash_command();
        write_register(flashSelectRegister, 1);
        write_register(flashSelectRegister, 0);
        write_register(flashOutRegister, 199);
        write_register(flashGoRegister, 1);
        wait_flash_command();
        write_register(flashSelectRegister, 1);
        wait_flash_idle();
        ok = write_register(flashModeRegister, 0);
        break;
    case 3:
        write_register(flashModeRegister, 1);
        write_register(flashSelectRegister, 0);
        write_register(flashOutRegister, 80);
        write_register(flashGoRegister, 1);
        wait_flash_command();
        write_register(flashSelectRegister, 1);
        write_register(flashSelectRegister, 0);
        write_register(flashOutRegister, 1);
        write_register(flashGoRegister, 1);
        wait_flash_command();
        write_register(flashOutRegister, 0);
        write_register(flashGoRegister, 1);
        wait_flash_command();
        write_register(flashSelectRegister, 1);
        write_register(flashSelectRegister, 0);
        write_register(flashOutRegister, 6);
        write_register(flashGoRegister, 1);
        wait_flash_command();
        write_register(flashSelectRegister, 1);
        write_register(flashSelectRegister, 0);
        write_register(flashOutRegister, 96);
        write_register(flashGoRegister, 1);
        wait_flash_command();
        write_register(flashSelectRegister, 1);
        wait_flash_idle();
        ok = write_register(flashModeRegister, 0);
        break;
    default:
        write_register(flashModeRegister, 1);
        write_register(flashSelectRegister, 0);
        write_register(flashOutRegister, 6);
        write_register(flashGoRegister, 1);
        wait_flash_command();
        write_register(flashSelectRegister, 1);
        write_register(flashSelectRegister, 0);
        write_register(flashOutRegister, 96);
        write_register(flashGoRegister, 1);
        wait_flash_command();
        write_register(flashSelectRegister, 1);
        wait_flash_idle();
        ok = write_register(flashModeRegister, 0);
        break;
    }
    return TRUE;
}

static BOOL read_boot_source(unsigned char *source)
{
    int result = 0;
    unsigned char buffer[11] = {0};
    unsigned char unit = xuUnit;
    unsigned char selector = 5;
    unsigned short length = 11;
    unsigned char *packet = buffer;
    result = xu_get(unit, selector, length, packet);
    if (result < 0) {
        printf("ioctl(UVCIOC_CTRL_GET) FAILED (%i)\n", result);
        return FALSE;
    }
    *source = packet[2];
    return TRUE;
}

static int read_register_bit(int addr, unsigned char bit)
{
    unsigned char value;
    read_register(addr, &value);
    unsigned char set;
    switch (bit) {
    case 0:
        set = value & 1;
        break;
    case 1:
        set = value & 2;
        break;
    case 2:
        set = value & 4;
        break;
    case 3:
        set = value & 8;
        break;
    case 4:
        set = value & 16;
        break;
    case 5:
        set = value & 32;
        break;
    case 6:
        set = value & 64;
        break;
    case 7:
        set = value & 0x80;
        break;
    default:
        break;
    }
    return set;
}

BOOL wait_flash_command(void)
{
    int unused __attribute__((unused)) = 0;
    for (unsigned char i = 0; i <= 49; i++) {
        if (read_register_bit(flashStateRegister, 0)) {
            return TRUE;
        }
        usleep(1000);
    }
    return FALSE;
}

BOOL wait_flash_idle(void)
{
    for (int i = 0; i <= 9999; i++) {
        if (write_register(flashSelectRegister, 0) != TRUE) {
            return FALSE;
        }
        if (write_register(flashOutRegister, 5) != TRUE) {
            return FALSE;
        }
        if (write_register(flashGoRegister, 1) != TRUE) {
            return FALSE;
        }
        if (wait_flash_command() != TRUE) {
            return FALSE;
        }
        if (write_register(flashInRegister, 0) != TRUE) {
            return FALSE;
        }
        if (write_register(flashGoRegister, 2) != TRUE) {
            return FALSE;
        }
        if (wait_flash_command() != TRUE) {
            return FALSE;
        }
        unsigned char status;
        if (read_register(flashInRegister, &status) != TRUE) {
            return FALSE;
        }
        if ((status & 1) == 0) {
            if (write_register(flashSelectRegister, 1) != TRUE) {
                return FALSE;
            }
            return TRUE;
        }
        usleep(1000);
    }
    return FALSE;
}

BOOL find_params_in_image(unsigned char *image, int *table, int *end, int *texts)
{
    char name[8] = {0};
    if (!get_chip_name(name)) {
        return FALSE;
    }
    if (memcmp(name, "231R0", 4) == 0 && name[5] > 1) {
        return FALSE;
    }
    if ((memcmp(name, "232R0", 4) == 0 && name[5] == 1) ||
        (memcmp(name, "275R0", 4) == 0 && name[5] == 1 && name[6] == '0') ||
        (memcmp(name, "276R0", 4) == 0 && name[5] == 1)) {
        *table = 0xc000;
        *end = *table + 0xf00;
        *texts = *table + 0xf00;
    } else if ((memcmp(name, "232R0", 4) == 0 && name[5] == 2) || (memcmp(name, "288R0", 4) == 0 && name[5] == 1) ||
               (memcmp(name, "270R0", 4) == 0 && name[5] == 1) || (memcmp(name, "271R0", 4) == 0 && name[5] == 1) ||
               (memcmp(name, "280R0", 4) == 0 && name[5] == 1) || (memcmp(name, "281R0", 4) == 0 && name[5] == 1)) {
        unsigned char bytes[32];
        memcpy(bytes, image + 0x160, sizeof(bytes));
        *table = bytes[8] << 8;
        *end = *table + (bytes[9] << 8);
        *texts = bytes[14] << 8;
    } else if ((memcmp(name, "272R0", 4) == 0 && name[5] == 1) || (memcmp(name, "273R0", 4) == 0 && name[5] == 1) ||
               (memcmp(name, "275R0", 4) == 0 && name[5] == 1 && name[6] == 'F') ||
               (memcmp(name, "283R0", 4) == 0 && name[5] == 1 && name[6] == 'F') ||
               (memcmp(name, "285R0", 4) == 0 && name[5] == 1 && name[6] == 'F') ||
               (memcmp(name, "286R0", 4) == 0 && name[5] == 1 && name[6] == 'F') ||
               (memcmp(name, "289R0", 4) == 0 && name[5] == 1 && name[6] == 'F') ||
               (memcmp(name, "290R0", 4) == 0 && name[5] == 1 && name[6] == 'F') ||
               (memcmp(name, "287R0", 4) == 0 && name[5] == 1 && name[6] == 'F') ||
               (memcmp(name, "267R0", 4) == 0 && name[5] == 1 && name[6] == 'F') ||
               (memcmp(name, "292R0", 4) == 0 && name[5] == 1)) {
        unsigned char bytes[43];
        memcpy(bytes, image + 0x160, sizeof(bytes));
        *table = (bytes[15] << 24) + (bytes[16] << 16) + (bytes[17] << 8) + bytes[18];
        int size = (bytes[19] << 24) + (bytes[20] << 16) + (bytes[21] << 8) + bytes[22];
        *end = *table + size;
        *texts = (bytes[39] << 24) + (bytes[40] << 16) + (bytes[41] << 8) + bytes[42];
    } else if (!memcmp(name, "216R0", 4)) {
        *table = 0x5800;
        *end = *table + 0xf00;
        *texts = *table + 0xf00;
    } else {
        *table = 0x8000;
        *end = *table + 0x800;
        *texts = 0;
    }
    return TRUE;
}

BOOL find_params(int *table, int *end, int *texts)
{
    char name[8] = {0};
    if (get_chip_name(name) != TRUE) {
        return FALSE;
    }
    if (memcmp(name, "231R0", 4) == 0 && name[5] > 1) {
        return FALSE;
    }
    if ((memcmp(name, "232R0", 4) == 0 && name[5] == 1) ||
        (memcmp(name, "275R0", 4) == 0 && name[5] == 1 && name[6] == '0') ||
        (memcmp(name, "276R0", 4) == 0 && name[5] == 1)) {
        *table = 0xc000;
        *end = *table + 0xf00;
        *texts = *table + 0xf00;
    } else if ((memcmp(name, "232R0", 4) == 0 && name[5] == 2) || (memcmp(name, "288R0", 4) == 0 && name[5] == 1) ||
               (memcmp(name, "270R0", 4) == 0 && name[5] == 1) || (memcmp(name, "271R0", 4) == 0 && name[5] == 1) ||
               (memcmp(name, "280R0", 4) == 0 && name[5] == 1) || (memcmp(name, "281R0", 4) == 0 && name[5] == 1)) {
        unsigned char bytes[32];
        if (read_flash(0x160, bytes, sizeof(bytes)) != TRUE) {
            return FALSE;
        }
        *table = bytes[8] << 8;
        *end = *table + (bytes[9] << 8);
        *texts = bytes[14] << 8;
    } else if ((memcmp(name, "272R0", 4) == 0 && name[5] == 1) || (memcmp(name, "273R0", 4) == 0 && name[5] == 1) ||
               (memcmp(name, "275R0", 4) == 0 && name[5] == 1 && name[6] == 'F') ||
               (memcmp(name, "283R0", 4) == 0 && name[5] == 1 && name[6] == 'F') ||
               (memcmp(name, "285R0", 4) == 0 && name[5] == 1 && name[6] == 'F') ||
               (memcmp(name, "286R0", 4) == 0 && name[5] == 1 && name[6] == 'F') ||
               (memcmp(name, "289R0", 4) == 0 && name[5] == 1 && name[6] == 'F') ||
               (memcmp(name, "290R0", 4) == 0 && name[5] == 1 && name[6] == 'F') ||
               (memcmp(name, "287R0", 4) == 0 && name[5] == 1 && name[6] == 'F') ||
               (memcmp(name, "267R0", 4) == 0 && name[5] == 1 && name[6] == 'F') ||
               (memcmp(name, "292R0", 4) == 0 && name[5] == 1)) {
        unsigned char bytes[43];
        if (read_flash(0x160, bytes, sizeof(bytes)) != TRUE) {
            return FALSE;
        }
        *table = (bytes[15] << 24) + (bytes[16] << 16) + (bytes[17] << 8) + bytes[18];
        int size = (bytes[19] << 24) + (bytes[20] << 16) + (bytes[21] << 8) + bytes[22];
        *end = *table + size;
        *texts = (bytes[39] << 24) + (bytes[40] << 16) + (bytes[41] << 8) + bytes[42];
    } else if (!memcmp(name, "216R0", 4)) {
        *table = 0x5800;
        *end = *table + 0xf00;
        *texts = *table + 0xf00;
    } else {
        *table = 0x8000;
        *end = *table + 0x800;
        *texts = 0;
    }
    return TRUE;
}

BOOL read_param_text(unsigned char *text, unsigned int size, unsigned int offset, int inTable)
{
    unsigned int at = 0;
    unsigned int table = 0;
    unsigned int end = 0;
    unsigned int texts = 0;
    if (find_params((int *)&table, (int *)&end, (int *)&texts) != TRUE) {
        return FALSE;
    }
    at = offset;
    if (inTable != 0) {
        at += table;
    } else {
        at += texts;
    }
    unsigned char buffer[64] = {0};
    if (read_flash(at, buffer, sizeof(buffer)) != TRUE) {
        return FALSE;
    }
    unsigned int length = 0;
    if (inTable != 0) {
        length = (buffer[0] - 2) / 2;
    } else {
        while (length <= 31 && buffer[length] != 255) {
            length++;
        }
    }
    if (size < length) {
        return FALSE;
    }
    if (inTable != 0) {
        for (unsigned int i = 0; i < length; i++) {
            text[i] = buffer[i * 2 + 2];
        }
    } else {
        memcpy(text, buffer, length);
    }
    return TRUE;
}

static int count_flash_types(void)
{
    return 25;
}
