// The calls of SONiX's camera library that SonixCamera.h declares, on top of sonix_device.c.
// Matches stock cam_util 1.1.8.0, 0x19fc0-0x2203f.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "SonixCamera.h"

#include "sonix_device.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#pragma GCC diagnostic ignored "-Wreturn-type" // three functions end without a result

// Frees the buffer and forgets it, as the macro of this name in the published util.h.
#define SAFE_DELETE_ARRAY(x)                                                                                           \
    do {                                                                                                               \
        if (x) {                                                                                                       \
            free(x);                                                                                                   \
        }                                                                                                              \
        x = NULL;                                                                                                      \
    } while (0)

// Writes the text to the log with the zero behind it, as stock does.
#define LOG_TEXT(text) fwrite(text, 1, sizeof(text), log)

typedef BOOL (*ReadBlock)(int addr, unsigned char *data, unsigned char size);
typedef BOOL (*WriteBlock)(int addr, unsigned char *data, unsigned char size);

int cameraOpen = 0;

int count_bytes(int value)
{
    if (value <= 255) {
        return 1;
    }
    if (value < 65536) {
        return 2;
    }
    if (value < 16777216) {
        return 3;
    }
    return 4;
}

BOOL SonixCam_Init(char *path)
{
    if (cameraOpen != 0) {
        return TRUE;
    }
    if (!open_camera(path)) {
        fprintf(stderr, "Open video device failed\n");
        return FALSE;
    }
    cameraOpen = 1;
    return TRUE;
}

BOOL SonixCam_InitByNumber(int number)
{
    if (cameraOpen != 0) {
        return TRUE;
    }
    char path[300] = {0};
    sprintf(path, "/dev/video%d", number);
    if (!open_camera(path)) {
        fprintf(stderr, "Open video device failed\n");
        return FALSE;
    }
    cameraOpen = 1;
    return TRUE;
}

BOOL SonixCam_UnInit(void)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    if (!close_camera()) {
        return FALSE;
    }
    cameraOpen = 0;
    return TRUE;
}

BOOL SonixCam_RestartDevice(void)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    return restart_camera();
}

BOOL SonixCam_AsicRegisterRead(unsigned short addr, unsigned char *pData, long len)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    unsigned char value = 0;
    unsigned short at = addr;
    int i = 0;
    for (i = 0; i < len; i++) {
        if (read_register(at++, &value) != TRUE) {
            return FALSE;
        }
        pData[i] = value;
    }
    return TRUE;
}

BOOL SonixCam_AsicRegisterWrite(unsigned short addr, unsigned char *pData, long len)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    unsigned char value = 0;
    int at = addr;
    int i = 0;
    for (i = 0; i < len; i++) {
        value = pData[i];
        if (write_register(at++, value) != TRUE) {
            return FALSE;
        }
    }
    return TRUE;
}

BOOL SonixCam_GetSerialFlashType(SERIAL_FLASH_TYPE *sft, int check)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    return get_flash_type(sft, check);
}

BOOL SonixCam_GetFwVersion(unsigned char *pData, long len, BOOL bNormalExport)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    char name[10] = {0};
    int got = get_chip_name(name);
    unsigned char id;
    int family;
    if (get_chip(&id, &family) == (DSP_ROM_TYPE)-1) {
        return FALSE;
    }
    unsigned char text[56] = {0};
    unsigned char first[32];
    unsigned char stamp[32];
    unsigned char second[32];
    switch (id) {
    case 0x15:
        read_flash(0x3e00, second + 2, 10);
        read_flash(0x3e0a, first + 2, 10);
        read_flash(0x3e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        break;
    case 0x16:
        read_flash(0xfd0, second + 2, 10);
        read_flash(0xfda, first + 2, 10);
        read_flash(0xfe4, stamp + 2, 10);
        read_flash(0x153, text, 5);
        break;
    case 0x20:
        read_flash(0x5e00, second + 2, 10);
        read_flash(0x5e0a, first + 2, 10);
        read_flash(0x5e14, stamp + 2, 10);
        read_flash(0xb, text, 4);
        break;
    case 0x25:
        read_flash(0x5e00, second + 2, 10);
        read_flash(0x5e0a, first + 2, 10);
        read_flash(0x5e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        break;
    case 0x30:
        read_flash(0x1e00, second + 2, 10);
        read_flash(0x1e0a, first + 2, 10);
        read_flash(0x1e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        // fall through
    case 0x31:
        if (got != 1) {
            return FALSE;
        }
        if (name[5] == 1) {
            read_flash(0x1e00, second + 2, 10);
            read_flash(0x1e0a, first + 2, 10);
            read_flash(0x1e14, stamp + 2, 10);
            read_flash(0x1f3, text, 5);
            break;
        }
        if (name[5] == 2) {
            read_flash(0x61e0, second + 2, 10);
            read_flash(0x7e0a, first + 2, 10);
            read_flash(0x7e14, stamp + 2, 10);
            read_flash(0x61f3, text, 5);
            break;
        }
        return FALSE;
    case 0x32:
        if (got != 1) {
            return FALSE;
        }
        if (name[5] == 1) {
            read_flash(0xfd0, second + 2, 10);
            read_flash(0xfda, first + 2, 10);
            read_flash(0xfe4, stamp + 2, 10);
            read_flash(0x153, text, 5);
            break;
        }
        if (name[5] == 2) {
            read_flash(0xfd0, second + 2, 10);
            read_flash(0xfe2, first + 2, 10);
            read_flash(0xfec, stamp + 2, 10);
            read_flash(0xfda, text, 5);
            break;
        }
        return FALSE;
    case 0x36:
        read_flash(0x3e00, second + 2, 10);
        read_flash(0x3e0a, first + 2, 10);
        read_flash(0x3e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        break;
    case 0x50:
        read_flash(0x5e00, second + 2, 10);
        read_flash(0x5e0a, first + 2, 10);
        read_flash(0x5e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        break;
    case 0x56:
        read_flash(0x3e00, second + 2, 10);
        read_flash(0x3e0a, first + 2, 10);
        read_flash(0x3e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        break;
    case 0x70:
        read_flash(0x3e05, second + 2, 10);
        read_flash(0x3e0f, first + 2, 10);
        read_flash(0x3e19, stamp + 2, 10);
        read_flash(0x3e00, text, 5);
        break;
    case 0x71:
        read_flash(0x3e05, second + 2, 10);
        read_flash(0x3e0f, first + 2, 10);
        read_flash(0x3e19, stamp + 2, 10);
        read_flash(0x3e00, text, 5);
        break;
    case 0x75:
        if (name[5] == 1) {
            read_flash(0x2000, second + 2, 10);
            read_flash(0x2012, first + 2, 10);
            read_flash(0x201c, stamp + 2, 10);
            read_flash(0x200a, text, 5);
            break;
        }
        return FALSE;
    case 0x76:
        if (name[5] == 1) {
            read_flash(0x3fd0, second + 2, 10);
            read_flash(0x3fda, first + 2, 10);
            read_flash(0x3fe4, stamp + 2, 10);
            read_flash(0x153, text, 5);
            break;
        }
        return FALSE;
    case 0x83:
    case 0x85:
    case 0x86:
        read_flash(0x2000, second + 2, 10);
        read_flash(0x2012, first + 2, 10);
        read_flash(0x201c, stamp + 2, 10);
        read_flash(0x200a, text, 5);
        break;
    case 0x89:
    case 0x90:
        read_flash(0x2000, second + 2, 10);
        read_flash(0x2012, first + 2, 10);
        read_flash(0x201d, stamp + 2, 10);
        read_flash(0x200a, text, 5);
        break;
    case 0x92:
        read_flash(0x2000, second + 2, 10);
        read_flash(0x2012, first + 2, 10);
        read_flash(0x201c, stamp + 2, 10);
        read_flash(0x200a, text, 5);
        break;
    default:
        return FALSE;
    }
    if (id == 32) {
        text[40] = 0;
    } else {
        text[41] = 0;
    }
    if (bNormalExport != 0) {
        memcpy(text + 5, first + 2, 10);
        memcpy(text + 15, second + 2, 10);
        memcpy(text + 25, stamp + 2, 10);
    } else {
        unsigned char letter = text[4];
        text[4] = '-';
        int unused __attribute__((unused)) = 0;
        unsigned char *p = text;
        p += 5;
        int i = 0;
        for (i = 0; i <= 9; i++) {
            if (first[i + 2] != '-') {
                *p++ = first[i + 2];
            }
        }
        if (memcmp(name, "220R", 4)) {
            *p++ = '-';
            *p++ = letter;
        }
        char date[7] = {0};
        char hour[3] = {0};
        char minute[3] = {0};
        memcpy(date, stamp + 2, 6);
        memcpy(hour, stamp + 8, 2);
        memcpy(minute, stamp + 10, 2);
        *p++ = '-';
        *p++ = 'V';
        memcpy(p, date, 6);
        p += 6;
        *p++ = '_';
        memcpy(p, hour, 2);
        p += 2;
        *p++ = '_';
        memcpy(p, minute, 2);
        p += 2;
        *p++ = '-';
        for (i = 0; i <= 9; i++) {
            if (second[i + 2] != '-') {
                *p++ = second[i + 2];
            }
        }
    }
    unsigned char copy[56] = {0};
    memcpy(copy, text, sizeof(text));
    memset(pData, 0, len);
    memcpy(pData, copy, len >= 56 ? 56 : len);
    return TRUE;
}

BOOL SonixCam_GetFwVersionFromFile(unsigned char *pFW, unsigned char *pData, long len, BOOL bNormalExport)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    char name[10] = {0};
    int got = get_chip_name(name);
    unsigned char id;
    int family;
    if (get_chip(&id, &family) == (DSP_ROM_TYPE)-1) {
        return FALSE;
    }
    unsigned char text[56] = {0};
    unsigned char first[32];
    unsigned char stamp[32];
    unsigned char second[32];
    switch (id) {
    case 0x15:
        memcpy(second + 2, pFW + 0x3e00, 10);
        memcpy(first + 2, pFW + 0x3e0a, 10);
        memcpy(stamp + 2, pFW + 0x3e14, 10);
        memcpy(text, pFW + 0x1f3, 5);
        break;
    case 0x16:
        memcpy(second + 2, pFW + 0xfd0, 10);
        memcpy(first + 2, pFW + 0xfda, 10);
        memcpy(stamp + 2, pFW + 0xfe4, 10);
        memcpy(text, pFW + 0x153, 5);
        break;
    case 0x20:
        memcpy(second + 2, pFW + 0x5e00, 10);
        memcpy(first + 2, pFW + 0x5e0a, 10);
        memcpy(stamp + 2, pFW + 0x5e14, 10);
        memcpy(text, pFW + 11, 4);
        break;
    case 0x25:
        memcpy(second + 2, pFW + 0x5e00, 10);
        memcpy(first + 2, pFW + 0x5e0a, 10);
        memcpy(stamp + 2, pFW + 0x5e14, 10);
        memcpy(text, pFW + 0x1f3, 5);
        break;
    case 0x30:
        memcpy(second + 2, pFW + 0x1e00, 10);
        memcpy(first + 2, pFW + 0x1e0a, 10);
        memcpy(stamp + 2, pFW + 0x1e14, 10);
        memcpy(text, pFW + 0x1f3, 5);
        // fall through
    case 0x31:
        if (got == 0) {
            return FALSE;
        }
        if (name[5] == 1) {
            memcpy(second + 2, pFW + 0x1e00, 10);
            memcpy(first + 2, pFW + 0x1e0a, 10);
            memcpy(stamp + 2, pFW + 0x1e14, 10);
            memcpy(text, pFW + 0x1f3, 5);
            break;
        }
        if (name[5] == 2) {
            memcpy(second + 2, pFW + 0x7e00, 10);
            memcpy(first + 2, pFW + 0x7e0a, 10);
            memcpy(stamp + 2, pFW + 0x3c14, 10);
            memcpy(text, pFW + 0x61f3, 5);
            break;
        }
        return FALSE;
    case 0x32:
        if (got == 0) {
            return FALSE;
        }
        if (name[5] == 1) {
            memcpy(second + 2, pFW + 0xfd0, 10);
            memcpy(first + 2, pFW + 0xfda, 10);
            memcpy(stamp + 2, pFW + 0xfe4, 10);
            memcpy(text, pFW + 0x153, 5);
            break;
        }
        if (name[5] == 2) {
            memcpy(second + 2, pFW + 0xfd0, 10);
            memcpy(first + 2, pFW + 0xfe2, 10);
            memcpy(stamp + 2, pFW + 0xfec, 10);
            memcpy(text, pFW + 0xfda, 5);
            break;
        }
        return FALSE;
    case 0x36:
        memcpy(second + 2, pFW + 0x3e00, 10);
        memcpy(first + 2, pFW + 0x3e0a, 10);
        memcpy(stamp + 2, pFW + 0x3e14, 10);
        memcpy(text, pFW + 0x1f3, 5);
        break;
    case 0x50:
        memcpy(second + 2, pFW + 0x5e00, 10);
        memcpy(first + 2, pFW + 0x5e0a, 10);
        memcpy(stamp + 2, pFW + 0x5e14, 10);
        memcpy(text, pFW + 0x1f3, 5);
        break;
    case 0x56:
        memcpy(second + 2, pFW + 0x3e00, 10);
        memcpy(first + 2, pFW + 0x3e0a, 10);
        memcpy(stamp + 2, pFW + 0x3e14, 10);
        memcpy(text, pFW + 0x1f3, 5);
        break;
    case 0x70:
        memcpy(second + 2, pFW + 0x3e05, 10);
        memcpy(first + 2, pFW + 0x3e0f, 10);
        memcpy(stamp + 2, pFW + 0x3e19, 10);
        memcpy(text, pFW + 0x3e00, 5);
        break;
    case 0x71:
        memcpy(second + 2, pFW + 0x3e05, 10);
        memcpy(first + 2, pFW + 0x3e0f, 10);
        memcpy(stamp + 2, pFW + 0x3e19, 10);
        memcpy(text, pFW + 0x3e00, 5);
        break;
    case 0x75:
        if (name[5] == 1) {
            memcpy(second + 2, pFW + 0x2000, 10);
            memcpy(first + 2, pFW + 0x2012, 10);
            memcpy(stamp + 2, pFW + 0x201c, 10);
            memcpy(text, pFW + 0x200a, 5);
            break;
        }
        return FALSE;
    case 0x76:
        if (name[5] == 1) {
            memcpy(second + 2, pFW + 0x3fd0, 10);
            memcpy(first + 2, pFW + 0x3fda, 10);
            memcpy(stamp + 2, pFW + 0x3fe4, 10);
            memcpy(text, pFW + 0x153, 5);
            break;
        }
        return FALSE;
    case 0x83:
    case 0x85:
    case 0x86:
        memcpy(second + 2, pFW + 0x2000, 10);
        memcpy(first + 2, pFW + 0x2012, 10);
        memcpy(stamp + 2, pFW + 0x201c, 10);
        memcpy(text, pFW + 0x200a, 5);
        break;
    case 0x89:
    case 0x90:
        memcpy(second + 2, pFW + 0x2000, 10);
        memcpy(first + 2, pFW + 0x2012, 10);
        memcpy(stamp + 2, pFW + 0x201d, 10);
        memcpy(text, pFW + 0x200a, 5);
        break;
    case 0x92:
        memcpy(second + 2, pFW + 0x2000, 10);
        memcpy(first + 2, pFW + 0x2012, 10);
        memcpy(stamp + 2, pFW + 0x201c, 10);
        memcpy(text, pFW + 0x200a, 5);
        break;
    default:
        return FALSE;
    }
    if (id == 32) {
        text[40] = 0;
    } else {
        text[41] = 0;
    }
    if (bNormalExport != 0) {
        memcpy(text + 5, first + 2, 10);
        memcpy(text + 15, second + 2, 10);
        memcpy(text + 25, stamp + 2, 10);
    } else {
        unsigned char letter = text[4];
        text[4] = '-';
        int unused __attribute__((unused)) = 0;
        unsigned char *p = text;
        p += 5;
        int i = 0;
        for (i = 0; i <= 9; i++) {
            if (first[i + 2] != '-') {
                *p++ = first[i + 2];
            }
        }
        if (memcmp(name, "220R", 4)) {
            *p++ = '-';
            *p++ = letter;
        }
        char date[7] = {0};
        char hour[3] = {0};
        char minute[3] = {0};
        memcpy(date, stamp + 2, 6);
        memcpy(hour, stamp + 8, 2);
        memcpy(minute, stamp + 10, 2);
        *p++ = '-';
        *p++ = 'V';
        memcpy(p, date, 6);
        p += 6;
        *p++ = '_';
        memcpy(p, hour, 2);
        p += 2;
        *p++ = '_';
        memcpy(p, minute, 2);
        p += 2;
        *p++ = '-';
        for (i = 0; i <= 9; i++) {
            if (second[i + 2] != '-') {
                *p++ = second[i + 2];
            }
        }
    }
    unsigned char copy[56] = {0};
    memcpy(copy, text, sizeof(text));
    memset(pData, 0, len);
    memcpy(pData, copy, len >= 56 ? 56 : len);
    return TRUE;
}

BOOL SonixCam_GetFwVersionEx(DSP_ROM_TYPE romType, unsigned char *pData, long len, BOOL bNormalExport)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    char name[10] = {0};
    int got = get_chip_name(name);
    unsigned char id;
    int family;
    if (!get_chip(&id, &family)) {
        return FALSE;
    }
    unsigned char text[56] = {0};
    unsigned char first[32];
    unsigned char stamp[32];
    unsigned char second[32];
    switch (id) {
    case 0x15:
        read_flash(0x3e00, second + 2, 10);
        read_flash(0x3e0a, first + 2, 10);
        read_flash(0x3e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        break;
    case 0x16:
        read_flash(0xfd0, second + 2, 10);
        read_flash(0xfda, first + 2, 10);
        read_flash(0xfe4, stamp + 2, 10);
        read_flash(0x153, text, 5);
        break;
    case 0x20:
        read_flash(0x5e00, second + 2, 10);
        read_flash(0x5e0a, first + 2, 10);
        read_flash(0x5e14, stamp + 2, 10);
        read_flash(0xb, text, 4);
        break;
    case 0x25:
        read_flash(0x5e00, second + 2, 10);
        read_flash(0x5e0a, first + 2, 10);
        read_flash(0x5e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        break;
    case 0x30:
        read_flash(0x1e00, second + 2, 10);
        read_flash(0x1e0a, first + 2, 10);
        read_flash(0x1e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        // fall through
    case 0x31:
        if (got != 1) {
            return FALSE;
        }
        if (name[5] == 1) {
            read_flash(0x1e00, second + 2, 10);
            read_flash(0x1e0a, first + 2, 10);
            read_flash(0x1e14, stamp + 2, 10);
            read_flash(0x1f3, text, 5);
            break;
        }
        if (name[5] == 2) {
            read_flash(0x61e0, second + 2, 10);
            read_flash(0x7e0a, first + 2, 10);
            read_flash(0x7e14, stamp + 2, 10);
            read_flash(0x61f3, text, 5);
            break;
        }
        return FALSE;
    case 0x32:
        if (got != 1) {
            return FALSE;
        }
        if (name[5] == 1) {
            read_flash(0xfd0, second + 2, 10);
            read_flash(0xfda, first + 2, 10);
            read_flash(0xfe4, stamp + 2, 10);
            read_flash(0x153, text, 5);
            break;
        }
        if (name[5] == 2) {
            read_flash(0xfd0, second + 2, 10);
            read_flash(0xfe2, first + 2, 10);
            read_flash(0xfec, stamp + 2, 10);
            read_flash(0xfda, text, 5);
            break;
        }
        return FALSE;
    case 0x36:
        read_flash(0x3e00, second + 2, 10);
        read_flash(0x3e0a, first + 2, 10);
        read_flash(0x3e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        break;
    case 0x50:
        read_flash(0x5e00, second + 2, 10);
        read_flash(0x5e0a, first + 2, 10);
        read_flash(0x5e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        break;
    case 0x56:
        read_flash(0x3e00, second + 2, 10);
        read_flash(0x3e0a, first + 2, 10);
        read_flash(0x3e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        break;
    case 0x70:
        read_flash(0x3e05, second + 2, 10);
        read_flash(0x3e0f, first + 2, 10);
        read_flash(0x3e19, stamp + 2, 10);
        read_flash(0x3e00, text, 5);
        break;
    case 0x71:
        read_flash(0x3e05, second + 2, 10);
        read_flash(0x3e0f, first + 2, 10);
        read_flash(0x3e19, stamp + 2, 10);
        read_flash(0x3e00, text, 5);
        break;
    case 0x75:
        if (name[5] == 1) {
            if (romType == 2) {
                read_flash(0x4e00, second + 2, 10);
                read_flash(0x4e12, first + 2, 10);
                read_flash(0x4e1c, stamp + 2, 10);
                read_flash(0x4e0a, text, 5);
                break;
            }
            if (romType == 3) {
                read_flash(0x2000, second + 2, 10);
                read_flash(0x2012, first + 2, 10);
                read_flash(0x201c, stamp + 2, 10);
                read_flash(0x200a, text, 5);
                break;
            }
            return FALSE;
        } else {
            return FALSE;
        }
    case 0x76:
        if (name[5] == 1) {
            read_flash(0x3fd0, second + 2, 10);
            read_flash(0x3fda, first + 2, 10);
            read_flash(0x3fe4, stamp + 2, 10);
            read_flash(0x153, text, 5);
            break;
        }
        return FALSE;
    case 0x83:
    case 0x85:
    case 0x86:
        read_flash(0x2000, second + 2, 10);
        read_flash(0x2012, first + 2, 10);
        read_flash(0x201c, stamp + 2, 10);
        read_flash(0x200a, text, 5);
        break;
    case 0x89:
    case 0x90:
        read_flash(0x2000, second + 2, 10);
        read_flash(0x2012, first + 2, 10);
        read_flash(0x201d, stamp + 2, 10);
        read_flash(0x200a, text, 5);
        break;
    case 0x92:
        read_flash(0x2000, second + 2, 10);
        read_flash(0x2012, first + 2, 10);
        read_flash(0x201c, stamp + 2, 10);
        read_flash(0x200a, text, 5);
        break;
    default:
        return FALSE;
    }
    if (id == 32) {
        text[40] = 0;
    } else {
        text[41] = 0;
    }
    if (bNormalExport != 0) {
        memcpy(text + 5, first + 2, 10);
        memcpy(text + 15, second + 2, 10);
        memcpy(text + 25, stamp + 2, 10);
    } else {
        unsigned char letter = text[4];
        text[4] = '-';
        int unused __attribute__((unused)) = 0;
        unsigned char *p = text;
        p += 5;
        int i = 0;
        for (i = 0; i <= 9; i++) {
            if (first[i + 2] != '-') {
                *p++ = first[i + 2];
            }
        }
        if (memcmp(name, "220R", 4)) {
            *p++ = '-';
            *p++ = letter;
        }
        char date[7] = {0};
        char hour[3] = {0};
        char minute[3] = {0};
        memcpy(date, stamp + 2, 6);
        memcpy(hour, stamp + 8, 2);
        memcpy(minute, stamp + 10, 2);
        *p++ = '-';
        *p++ = 'V';
        memcpy(p, date, 6);
        p += 6;
        *p++ = '_';
        memcpy(p, hour, 2);
        p += 2;
        *p++ = '_';
        memcpy(p, minute, 2);
        p += 2;
        *p++ = '-';
        for (i = 0; i <= 9; i++) {
            if (second[i + 2] != '-') {
                *p++ = second[i + 2];
            }
        }
    }
    unsigned char copy[56] = {0};
    memcpy(copy, text, sizeof(text));
    memset(pData, 0, len);
    memcpy(pData, copy, len >= 56 ? 56 : len);
    return TRUE;
}

BOOL SonixCam_GetFwVersionFromChip(unsigned char *pData, long len, BOOL bNormalExport)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    char name[10] = {0};
    int got = get_chip_name(name);
    unsigned char id;
    int family;
    if (get_chip(&id, &family) == (DSP_ROM_TYPE)-1) {
        return FALSE;
    }
    unsigned char text[56] = {0};
    unsigned char first[32];
    unsigned char stamp[32];
    unsigned char second[32];
    switch (id) {
    case 0x15:
        read_flash(0x3e00, second + 2, 10);
        read_flash(0x3e0a, first + 2, 10);
        read_flash(0x3e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        break;
    case 0x16:
        read_flash(0xfd0, second + 2, 10);
        read_flash(0xfda, first + 2, 10);
        read_flash(0xfe4, stamp + 2, 10);
        read_flash(0x153, text, 5);
        break;
    case 0x20:
        read_flash(0x5e00, second + 2, 10);
        read_flash(0x5e0a, first + 2, 10);
        read_flash(0x5e14, stamp + 2, 10);
        read_flash(0xb, text, 4);
        break;
    case 0x25:
        read_flash(0x5e00, second + 2, 10);
        read_flash(0x5e0a, first + 2, 10);
        read_flash(0x5e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        break;
    case 0x30:
        read_flash(0x1e00, second + 2, 10);
        read_flash(0x1e0a, first + 2, 10);
        read_flash(0x1e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        // fall through
    case 0x31:
        if (got != 1) {
            return FALSE;
        }
        if (name[5] == 1) {
            read_flash(0x1e00, second + 2, 10);
            read_flash(0x1e0a, first + 2, 10);
            read_flash(0x1e14, stamp + 2, 10);
            read_flash(0x1f3, text, 5);
            break;
        }
        if (name[5] == 2) {
            read_flash(0x61e0, second + 2, 10);
            read_flash(0x7e0a, first + 2, 10);
            read_flash(0x7e14, stamp + 2, 10);
            read_flash(0x61f3, text, 5);
            break;
        }
        return FALSE;
    case 0x32:
        if (got != 1) {
            return FALSE;
        }
        if (name[5] == 1) {
            read_flash(0xfd0, second + 2, 10);
            read_flash(0xfda, first + 2, 10);
            read_flash(0xfe4, stamp + 2, 10);
            read_flash(0x153, text, 5);
            break;
        }
        if (name[5] == 2) {
            read_flash(0xfd0, second + 2, 10);
            read_flash(0xfe2, first + 2, 10);
            read_flash(0xfec, stamp + 2, 10);
            read_flash(0xfda, text, 5);
            break;
        }
        return FALSE;
    case 0x36:
        read_flash(0x3e00, second + 2, 10);
        read_flash(0x3e0a, first + 2, 10);
        read_flash(0x3e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        break;
    case 0x50:
        read_flash(0x5e00, second + 2, 10);
        read_flash(0x5e0a, first + 2, 10);
        read_flash(0x5e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        break;
    case 0x56:
        read_flash(0x3e00, second + 2, 10);
        read_flash(0x3e0a, first + 2, 10);
        read_flash(0x3e14, stamp + 2, 10);
        read_flash(0x1f3, text, 5);
        break;
    case 0x70:
        read_flash(0x3e05, second + 2, 10);
        read_flash(0x3e0f, first + 2, 10);
        read_flash(0x3e19, stamp + 2, 10);
        read_flash(0x3e00, text, 5);
        break;
    case 0x71:
        read_flash(0x3e05, second + 2, 10);
        read_flash(0x3e0f, first + 2, 10);
        read_flash(0x3e19, stamp + 2, 10);
        read_flash(0x3e00, text, 5);
        break;
    case 0x75:
        if (name[5] == 1) {
            read_flash(0x2000, second + 2, 10);
            read_flash(0x2012, first + 2, 10);
            read_flash(0x201c, stamp + 2, 10);
            read_flash(0x200a, text, 5);
            break;
        }
        return FALSE;
    case 0x76:
        if (name[5] == 1) {
            read_flash(0x3fd0, second + 2, 10);
            read_flash(0x3fda, first + 2, 10);
            read_flash(0x3fe4, stamp + 2, 10);
            read_flash(0x153, text, 5);
            break;
        }
        return FALSE;
    case 0x83:
        read_flash(0x2000, second + 2, 10);
        read_flash(0x2012, first + 2, 10);
        read_flash(0x201c, stamp + 2, 10);
        read_flash(0x200a, text, 5);
        break;
    case 0x85:
        read_flash(0x2000, second + 2, 10);
        read_flash(0x2012, first + 2, 10);
        read_flash(0x201c, stamp + 2, 10);
        read_flash(0x200a, text, 5);
        break;
    case 0x86:
        read_flash(0x2000, second + 2, 10);
        read_flash(0x2012, first + 2, 10);
        read_flash(0x201c, stamp + 2, 10);
        read_flash(0x200a, text, 5);
        break;
    case 0x90:
        read_flash(0x2000, second + 2, 10);
        read_flash(0x2012, first + 2, 10);
        read_flash(0x201c, stamp + 2, 10);
        read_flash(0x200a, text, 5);
        break;
    case 0x92:
        read_flash(0x2000, second + 2, 10);
        read_flash(0x2012, first + 2, 10);
        read_flash(0x201c, stamp + 2, 10);
        read_flash(0x200a, text, 5);
        break;
    default:
        return FALSE;
    }
    if (id == 32) {
        text[40] = 0;
    } else {
        text[41] = 0;
    }
    if (bNormalExport != 0) {
        memcpy(text + 5, first + 2, 10);
        memcpy(text + 15, second + 2, 10);
        memcpy(text + 25, stamp + 2, 10);
    } else {
        unsigned char letter = text[4];
        text[4] = '-';
        int unused __attribute__((unused)) = 0;
        unsigned char *p = text;
        p += 5;
        int i = 0;
        for (i = 0; i <= 9; i++) {
            if (first[i + 2] != '-') {
                *p++ = first[i + 2];
            }
        }
        if (memcmp(name, "220R", 4)) {
            *p++ = '-';
            *p++ = letter;
        }
        char date[7] = {0};
        char hour[3] = {0};
        char minute[3] = {0};
        memcpy(date, stamp + 2, 6);
        memcpy(hour, stamp + 8, 2);
        memcpy(minute, stamp + 10, 2);
        *p++ = '-';
        *p++ = 'V';
        memcpy(p, date, 6);
        p += 6;
        *p++ = '_';
        memcpy(p, hour, 2);
        p += 2;
        *p++ = '_';
        memcpy(p, minute, 2);
        p += 2;
        *p++ = '-';
        for (i = 0; i <= 9; i++) {
            if (second[i + 2] != '-') {
                *p++ = second[i + 2];
            }
        }
    }
    unsigned char copy[56] = {0};
    memcpy(copy, text, sizeof(text));
    memset(pData, 0, len);
    memcpy(pData, copy, len >= 56 ? 56 : len);
    return TRUE;
}

BOOL SonixCam_XuRead(unsigned char *pData, unsigned int length, unsigned char unitID, unsigned char cs)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    if (!xu_read(pData, length, unitID, cs)) {
        return FALSE;
    }
    return TRUE;
}

BOOL SonixCam_XuWrite(unsigned char *pData, unsigned int length, unsigned char unitID, unsigned char cs)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    if (!xu_write(pData, length, unitID, cs)) {
        return FALSE;
    }
    return TRUE;
}

BOOL SonixCam_SensorRegisterRead(unsigned char slaveId, unsigned short addr, unsigned short addrLen,
                                 unsigned char *pData, int len, int pollSCL)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    unsigned short value = 0;
    if (!sensor_read(slaveId, addr, addrLen, &value, len, pollSCL)) {
        return FALSE;
    }
    if (len > 1) {
        *pData++ = (unsigned short)(value >> 8);
        *pData++ = value;
    } else {
        *pData = value;
    }
    return TRUE;
}

BOOL SonixCam_SensorRegisterWrite(unsigned char slaveId, unsigned short addr, unsigned short addrLen,
                                  unsigned char *pData, int len, int pollSCL)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    unsigned short value = 0;
    if (len > 1) {
        value = *pData * 256 + pData[1];
    } else {
        value = *pData;
    }
    if (!sensor_write(slaveId, addr, addrLen, value, len, pollSCL)) {
        return FALSE;
    }
    return TRUE;
}

BOOL SonixCam_SensorRegisterCustomRead(unsigned char slaveId, unsigned short addr, unsigned short addrLen,
                                       unsigned char *pData, int len, int pollSCL)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    if (!i2c_read(slaveId, addr, addrLen, pData, len, pollSCL)) {
        return FALSE;
    }
    return TRUE;
}

BOOL SonixCam_SensorRegisterCustomWrite(unsigned char slaveId, unsigned short addr, unsigned short addrLen,
                                        unsigned char *pData, int len, int pollSCL)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    unsigned short value __attribute__((unused)) = 0;
    if (len > 1) {
        value = *pData * 256 + pData[1];
    } else {
        value = *pData;
    }
    if (!i2c_write(slaveId, addr, addrLen, pData, len, pollSCL)) {
        return FALSE;
    }
    return TRUE;
}

BOOL SonixCam_SerialFlashRead(long addr, unsigned char *pData, long len)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    if (has_large_blocks()) {
        return read_flash_large(addr, pData, len);
    }
    return read_flash(addr, pData, len);
}

BOOL SonixCam_SerialFlashSectorWrite(long addr, unsigned char *pData, long len, SERIAL_FLASH_TYPE sft)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    if (sft == 0) {
        return FALSE;
    }
    if (!unprotect_flash(sft)) {
        return FALSE;
    }
    if (!erase_flash_sector(addr, sft)) {
        return FALSE;
    }
    sleep(1);
    if (has_large_blocks()) {
        return write_flash_large(addr, pData, len);
    }
    return write_flash(addr, pData, len);
}

BOOL SonixCam_SerialFlashWrite(long addr, unsigned char *pData, long len)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    if (has_large_blocks()) {
        return write_flash_large(addr, pData, len);
    }
    return write_flash(addr, pData, len);
}

// Without a return at the end, as in stock: it answers what clear_register_bit left in r0.
BOOL SonixCam_SerialFlashSectorCustomWrite(long addr, unsigned char *pData, long len, SERIAL_FLASH_TYPE sft)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    if (sft == 0) {
        return FALSE;
    }
    if (!unprotect_flash(sft)) {
        return FALSE;
    }
    if (!erase_flash_sector(addr, sft)) {
        return FALSE;
    }
    sleep(1);
    wait_flash_command();
    set_register_bit(flashModeRegister, 0);
    clear_register_bit(flashSelectRegister, 0);
    unsigned char value = 6;
    write_register(flashOutRegister, value);
    set_register_bit(flashGoRegister, 0);
    wait_flash_command();
    set_register_bit(flashSelectRegister, 0);
    int at = addr;
    if (sft == 3) {
        clear_register_bit(flashSelectRegister, 0);
        value = 0xaf;
        write_register(flashOutRegister, value);
        set_register_bit(flashGoRegister, 0);
        wait_flash_command();
        value = at >> 16;
        write_register(flashOutRegister, value);
        set_register_bit(flashGoRegister, 0);
        wait_flash_command();
        value = at >> 8;
        write_register(flashOutRegister, value);
        set_register_bit(flashGoRegister, 0);
        wait_flash_command();
        value = at;
        write_register(flashOutRegister, value);
        set_register_bit(flashGoRegister, 0);
        wait_flash_command();
        int i = 0;
        for (i = 0; i < len; i++) {
            write_register(flashOutRegister, pData[i]);
            set_register_bit(flashGoRegister, 0);
            wait_flash_command();
            set_register_bit(flashSelectRegister, 0);
            if (i == len - 1) {
                break;
            }
            clear_register_bit(flashSelectRegister, 0);
            value = 0xaf;
            write_register(flashOutRegister, value);
            set_register_bit(flashGoRegister, 0);
            wait_flash_command();
        }
        clear_register_bit(flashSelectRegister, 0);
        value = 4;
        write_register(flashOutRegister, value);
        set_register_bit(flashGoRegister, 0);
        wait_flash_command();
        set_register_bit(flashSelectRegister, 0);
        usleep(100000);
        wait_flash_command();
    } else if (sft == 1 || sft == 13) {
        int written = 0;
        while (TRUE) {
            clear_register_bit(flashSelectRegister, 0);
            unsigned char byte = 6;
            write_register(flashOutRegister, byte);
            set_register_bit(flashGoRegister, 0);
            wait_flash_command();
            set_register_bit(flashSelectRegister, 0);
            clear_register_bit(flashSelectRegister, 0);
            byte = 2;
            write_register(flashOutRegister, byte);
            set_register_bit(flashGoRegister, 0);
            wait_flash_command();
            byte = at >> 16;
            write_register(flashOutRegister, byte);
            set_register_bit(flashGoRegister, 0);
            wait_flash_command();
            byte = at >> 8;
            write_register(flashOutRegister, byte);
            set_register_bit(flashGoRegister, 0);
            wait_flash_command();
            byte = at;
            write_register(flashOutRegister, byte);
            set_register_bit(flashGoRegister, 0);
            wait_flash_command();
            while (written < len) {
                write_register(flashOutRegister, pData[written]);
                set_register_bit(flashGoRegister, 0);
                wait_flash_command();
                at++;
                written++;
                if ((unsigned char)at == 0) {
                    set_register_bit(flashSelectRegister, 0);
                    break;
                }
            }
            if (written == len) {
                set_register_bit(flashSelectRegister, 0);
                break;
            }
        }
    } else {
        clear_register_bit(flashSelectRegister, 0);
        value = 2;
        write_register(flashOutRegister, value);
        set_register_bit(flashGoRegister, 0);
        wait_flash_command();
        value = at >> 16;
        write_register(flashOutRegister, value);
        set_register_bit(flashGoRegister, 0);
        wait_flash_command();
        value = at >> 8;
        write_register(flashOutRegister, value);
        set_register_bit(flashGoRegister, 0);
        wait_flash_command();
        value = at;
        write_register(flashOutRegister, value);
        set_register_bit(flashGoRegister, 0);
        wait_flash_command();
        int j = 0;
        for (j = 0; j < len; j++) {
            write_register(flashOutRegister, pData[j]);
            set_register_bit(flashGoRegister, 0);
            wait_flash_command();
        }
        set_register_bit(flashSelectRegister, 0);
    }
    clear_register_bit(flashModeRegister, 0);
}

BOOL SonixCam_SerialFlashCustomRead(long addr, unsigned char *pData, long len)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    set_register_bit(flashModeRegister, 0);
    clear_register_bit(flashSelectRegister, 0);
    unsigned char value = 3;
    write_register(4232, value);
    write_register(flashOutRegister, value);
    set_register_bit(flashGoRegister, 0);
    int at = addr;
    value = at >> 16;
    write_register(4233, value);
    write_register(flashOutRegister, value);
    set_register_bit(flashGoRegister, 0);
    wait_flash_command();
    value = at >> 8;
    write_register(4234, value);
    write_register(flashOutRegister, value);
    set_register_bit(flashGoRegister, 0);
    wait_flash_command();
    value = at;
    write_register(4235, value);
    write_register(flashOutRegister, value);
    set_register_bit(flashGoRegister, 0);
    wait_flash_command();
    int i = 0;
    for (i = 0; i < len; i++) {
        value = 0;
        write_register(flashInRegister, value);
        set_register_bit(flashGoRegister, 1);
        wait_flash_command();
        read_register(flashInRegister, &pData[i]);
    }
    set_register_bit(flashSelectRegister, 0);
    clear_register_bit(flashModeRegister, 0);
    return TRUE;
}

BOOL SonixCam_GetManufacturer(unsigned char *pData, long len)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    return read_param_text(pData, len, 128, 1);
}

BOOL SonixCam_GetProduct(unsigned char *pData, long len)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    return read_param_text(pData, len, 64, 1);
}

BOOL SonixCam_GetVidPid(unsigned char *pData, long len)
{
    (void)len;
    if (cameraOpen == 0) {
        return FALSE;
    }
    unsigned int at = 0;
    unsigned int table = 0;
    unsigned int end = 0;
    unsigned int texts = 0;
    if (!find_params((int *)&table, (int *)&end, (int *)&texts)) {
        return FALSE;
    }
    at = table + 6;
    unsigned char ids[4] = {0};
    if (!read_flash(at, ids, 4)) {
        return FALSE;
    }
    memcpy(pData, ids, sizeof(ids));
    return TRUE;
}

BOOL SonixCam_GetString3(unsigned char *pData, long len)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    return read_param_text(pData, len, 256, 1);
}

BOOL SonixCam_GetInterface(unsigned char *pData, long len)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    return read_param_text(pData, len, 320, 1);
}

BOOL SonixCam_GetSerialNumber(unsigned char *pData, long len)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    return read_param_text(pData, len, 192, 1);
}

BOOL SonixCam_DisableSerialFlashWriteProtect(SERIAL_FLASH_TYPE sft)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    if (!unprotect_flash(sft)) {
        return FALSE;
    }
    return TRUE;
}

// Without a return at the end, as in stock: it answers what erase_flash left in r0.
BOOL SonixCam_EraseSerialFlash(SERIAL_FLASH_TYPE sft)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    if (!unprotect_flash(sft)) {
        return FALSE;
    }
    if (!erase_flash(sft)) {
        return FALSE;
    }
}

BOOL SonixCam_EraseSectorFlash(long addr, SERIAL_FLASH_TYPE sft)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    if (!unprotect_flash(sft)) {
        return FALSE;
    }
    if (!erase_flash_sector(addr, sft)) {
        return FALSE;
    }
    return TRUE;
}

BOOL SonixCam_EraseBlockFlash(long addr, SERIAL_FLASH_TYPE sft)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    if (!unprotect_flash(sft)) {
        return FALSE;
    }
    if (!erase_flash_block(addr, sft)) {
        return FALSE;
    }
    return TRUE;
}

BOOL SonixCam_GetAsicRomType(DSP_ROM_TYPE *romType, unsigned char *chipID)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    unsigned char id;
    int family;
    *romType = get_chip(&id, &family);
    *chipID = id;
    return TRUE;
}

BOOL SonixCam_BurnerFW(unsigned char *pFwBuffer, LONG lFwLength, SonixCam_SetProgress setProgress, void *ptrClass,
                       SERIAL_FLASH_TYPE sft, BOOL bFullCheckFW)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    if (sft == 0) {
        return FALSE;
    }
    unsigned char id;
    int family;
    DSP_ROM_TYPE rom = get_chip(&id, &family);
    if (rom == 0) {
        return FALSE;
    }
    switch (id) {
    case 0x85:
        write_register(0x5ff, 0x5a);
        write_register(0xa00, 1);
        write_register(0xa0a, 1);
        break;
    case 0x86:
        write_register(0xa00, 1);
        write_register(0xa0a, 1);
        break;
    }
    if (unprotect_flash(sft) != TRUE) {
        return FALSE;
    }
    if (erase_flash(sft) != TRUE) {
        return FALSE;
    }
    sleep(1);
    int length = lFwLength;
    unsigned char block[8];
    unsigned char blank[8];
    memset(blank, 0xff, 8);
    int i;
    for (i = 0; i < length - 1024; i += 1024) {
        memset(block, 0xff, 8);
        if (!read_flash_block(i, block, sizeof(block))) {
            return FALSE;
        }
        if (memcmp(block, blank, sizeof(blank))) {
            return FALSE;
        }
    }
    unsigned char *image = malloc(lFwLength);
    length = lFwLength;
    if (image == NULL) {
        return FALSE;
    }
    memcpy(image, pFwBuffer, lFwLength);
    unsigned char start[8] = {0};
    memcpy(start, image + 0x160, sizeof(start));
    memset(image + 0x160, 0xff, 4);
    unsigned char bytes0[2] = {0};
    unsigned char bytes6700[2] = {0};
    unsigned char bytes6702[21] = {0};
    if (id == 22) {
        memcpy(bytes0, image, sizeof(bytes0));
        memcpy(bytes6700, image + 0x6700, sizeof(bytes6700));
        memcpy(bytes6702, image + 0x6702, sizeof(bytes6702));
        memset(image, 0xff, 2);
        memset(image + 0x6700, 0xff, 23);
    }
    WriteBlock write = write_flash_block;
    float progress = 0.0f;
    int step = 8;
    if (has_large_blocks()) {
        step = 64;
        write = write_large_block;
        prepare_large_blocks();
        start_large_write(0, length, 64);
    }
    for (i = 0; i < length; i += step) {
        if (setProgress != NULL && i % 512 == 0) {
            progress = (float)i / (float)length;
            if (bFullCheckFW != 0) {
                progress = progress * 0.5f;
            }
            setProgress(ptrClass, progress);
        }
        memset(block, 0xff, step);
        memcpy(block, image + i, step);
        if (!write(i, block, step)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
    }
    if (!write_flash_block(0x160, start, sizeof(start))) {
        SAFE_DELETE_ARRAY(image);
        return FALSE;
    }
    memcpy(image + 0x160, start, sizeof(start));
    if (id == 22) {
        if (!write_flash_block(0x6702, bytes6702, 8)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (!write_flash_block(0x670a, bytes6702 + 8, 8)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (!write_flash_block(0x6712, bytes6702 + 16, 5)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (!write_flash_block(0, bytes0, 2)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (!write_flash_block(0x6700, bytes6700, 2)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        memcpy(image, bytes0, sizeof(bytes0));
        memcpy(image + 0x6700, bytes6700, sizeof(bytes6700));
        memcpy(image + 0x6702, bytes6702, sizeof(bytes6702));
    }
    if (bFullCheckFW != 0) {
        if (setProgress != NULL) {
            setProgress(ptrClass, 0.5f);
        }
    } else if (setProgress != NULL) {
        setProgress(ptrClass, 1.0f);
    }
    step = 1024;
    int size = 8;
    ReadBlock read = read_flash_block;
    if (bFullCheckFW != 0) {
        step = 8;
        if (has_large_blocks()) {
            step = 64;
            size = 64;
            read = read_large_block;
            prepare_large_blocks();
            start_large_read(0, length, 64);
        }
    }
    for (i = 0; i < length; i += step) {
        memset(block, 0xff, size);
        if (!read(i, block, size)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (memcmp(block, image + i, size)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (bFullCheckFW != 0 && setProgress != NULL && i % 512 == 0) {
            progress = (float)i / (float)length * 0.5f;
            progress += 0.5f;
            setProgress(ptrClass, progress);
        }
    }
    if (bFullCheckFW != 0 && setProgress != NULL) {
        setProgress(ptrClass, 1.0f);
    }
    SAFE_DELETE_ARRAY(image);
    return TRUE;
}

static BOOL set_params_crc(unsigned char *image, int table, int size, int texts)
{
    unsigned short crc = -1;
    unsigned char *from = image + table;
    for (int i = 0; i < size; i++) {
        unsigned char byte = from[i];
        crc = crc ^ byte;
        for (int j = 0; j <= 7; j++) {
            if ((crc & 1) != 0) {
                crc = crc >> 1;
                crc ^= 0xa001;
            } else {
                crc = crc >> 1;
            }
        }
    }
    image[texts + 20] = (unsigned short)(crc >> 8);
    image[texts + 21] = crc;
    return TRUE;
}

static BOOL set_param_text(unsigned char *image, int offset, char *text, int length)
{
    unsigned char *to = image + offset;
    memset(to, 0xff, 64);
    *to = (length + 1) * 2;
    to[1] = 3;
    int i = 0;
    for (i = 0; i < length; i++) {
        to[i * 2 + 2] = text[i];
        to[i * 2 + 3] = 0;
    }
    return TRUE;
}

// Without a return at the end, as in stock: it answers the 0 of the last assignment.
BOOL SonixCam_CustomBurnerFW(ChangeParamInfo paramInfo, unsigned char *pFwBuffer, LONG lFwLength,
                             SonixCam_SetProgress setProgress, void *ptrClass, SERIAL_FLASH_TYPE sft, BOOL bFullCheckFW)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    if (sft == 0) {
        return FALSE;
    }
    int unused20 __attribute__((unused)) = 0;
    unsigned int table = 0;
    unsigned int end = 0;
    unsigned int texts = 0;
    if (!find_params_in_image(pFwBuffer, (int *)&table, (int *)&end, (int *)&texts)) {
        return FALSE;
    }
    int length = lFwLength;
    unsigned char *image = malloc(lFwLength);
    length = lFwLength;
    if (image == NULL) {
        return FALSE;
    }
    memcpy(image, pFwBuffer, lFwLength);
    int unused2c __attribute__((unused)) = 0;
    float progress = 0.0f;
    if (paramInfo.pVidPid != NULL) {
        memcpy(image + (table + 6), paramInfo.pVidPid, 4);
    }
    if (paramInfo.pProduct != NULL) {
        set_param_text(image, table + 64, paramInfo.pProduct, paramInfo.ProductLength);
    }
    if (paramInfo.pManufacture != NULL) {
        set_param_text(image, table + 128, paramInfo.pManufacture, paramInfo.ManufactureLength);
    }
    if (paramInfo.pSerialNumber != NULL) {
        set_param_text(image, table + 192, paramInfo.pSerialNumber, paramInfo.SerialNumberLength);
    }
    if (paramInfo.pString3 != NULL) {
        set_param_text(image, table + 256, paramInfo.pString3, paramInfo.String3Length);
    }
    if (paramInfo.pInterface != NULL) {
        set_param_text(image, table + 320, paramInfo.pInterface, paramInfo.InterfaceLength);
    }
    set_params_crc(image, table, end - table, texts);
    unsigned char block[8];
    unsigned char blank[8];
    unsigned char id;
    int family;
    DSP_ROM_TYPE rom = get_chip(&id, &family);
    if (rom == 0) {
        SAFE_DELETE_ARRAY(image);
        return FALSE;
    }
    switch (id) {
    case 0x85:
        write_register(0x5ff, 0x5a);
        write_register(0xa00, 1);
        write_register(0xa0a, 1);
        break;
    case 0x86:
        write_register(0xa00, 1);
        write_register(0xa0a, 1);
        break;
    }
    if (!unprotect_flash(sft)) {
        return FALSE;
    }
    if (!erase_flash(sft)) {
        return FALSE;
    }
    sleep(1);
    int i = 0;
    memset(blank, 0xff, 8);
    for (i = 0; i < length - 1024; i += 1024) {
        memset(block, 0xff, 8);
        if (!read_flash_block(i, block, sizeof(block))) {
            return FALSE;
        }
        if (memcmp(block, blank, sizeof(blank))) {
            return FALSE;
        }
    }
    unsigned char start[8] = {0};
    memcpy(start, image + 0x160, sizeof(start));
    memset(image + 0x160, 0xff, 4);
    unsigned char bytes0[2] = {0};
    unsigned char bytes6700[2] = {0};
    unsigned char bytes6702[21] = {0};
    if (id == 22) {
        memcpy(bytes0, image, sizeof(bytes0));
        memcpy(bytes6700, image + 0x6700, sizeof(bytes6700));
        memcpy(bytes6702, image + 0x6702, sizeof(bytes6702));
        memset(image, 0xff, 2);
        memset(image + 0x6700, 0xff, 23);
    }
    WriteBlock write = write_flash_block;
    int step = 8;
    if (has_large_blocks()) {
        step = 64;
        write = write_large_block;
        prepare_large_blocks();
        start_large_write(0, length, 64);
    }
    for (i = 0; i < length; i += step) {
        if (setProgress != NULL && i % 512 == 0) {
            progress = (float)i / (float)length;
            if (bFullCheckFW != 0) {
                progress = progress * 0.5f;
            }
            setProgress(ptrClass, progress);
        }
        memset(block, 0xff, step);
        memcpy(block, image + i, step);
        if (!write(i, block, step)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
    }
    if (!write_flash_block(0x160, start, sizeof(start))) {
        SAFE_DELETE_ARRAY(image);
        return FALSE;
    }
    memcpy(image + 0x160, start, sizeof(start));
    if (id == 22) {
        if (!write_flash_block(0x6702, bytes6702, 8)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (!write_flash_block(0x670a, bytes6702 + 8, 8)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (!write_flash_block(0x6712, bytes6702 + 16, 5)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (!write_flash_block(0, bytes0, 2)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (!write_flash_block(0x6700, bytes6700, 2)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        memcpy(image, bytes0, sizeof(bytes0));
        memcpy(image + 0x6700, bytes6700, sizeof(bytes6700));
        memcpy(image + 0x6702, bytes6702, sizeof(bytes6702));
    }
    if (bFullCheckFW != 0) {
        if (setProgress != NULL) {
            setProgress(ptrClass, 0.5f);
        }
    } else if (setProgress != NULL) {
        setProgress(ptrClass, 1.0f);
    }
    step = 1024;
    int size = 8;
    ReadBlock read = read_flash_block;
    if (bFullCheckFW != 0) {
        step = 8;
        if (has_large_blocks()) {
            step = 64;
            size = 64;
            read = read_large_block;
            prepare_large_blocks();
            start_large_read(0, length, 64);
        }
    }
    for (i = 0; i < length; i += step) {
        memset(block, 0xff, size);
        if (!read(i, block, size)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (memcmp(block, image + i, size)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (bFullCheckFW != 0 && setProgress != NULL && i % 512 == 0) {
            progress = (float)i / (float)length * 0.5f;
            progress += 0.5f;
            setProgress(ptrClass, progress);
        }
    }
    if (bFullCheckFW != 0 && setProgress != NULL) {
        setProgress(ptrClass, 1.0f);
    }
    SAFE_DELETE_ARRAY(image);
}

BOOL SonixCam_WriteFwToFlash(unsigned char *pFwBuffer, LONG lFwLength, SonixCam_SetProgress setProgress, void *ptrClass,
                             BOOL bFullCheckFW)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    unsigned char id;
    int family;
    DSP_ROM_TYPE rom = get_chip(&id, &family);
    if (rom == 0) {
        return FALSE;
    }
    switch (id) {
    case 0x85:
        write_register(0x5ff, 0x5a);
        write_register(0xa00, 1);
        write_register(0xa0a, 1);
        break;
    case 0x86:
        write_register(0xa00, 1);
        write_register(0xa0a, 1);
        break;
    }
    unsigned char *image = malloc(lFwLength);
    int length = lFwLength;
    if (image == NULL) {
        return FALSE;
    }
    memcpy(image, pFwBuffer, lFwLength);
    unsigned char start[8] = {0};
    memcpy(start, image + 0x160, sizeof(start));
    memset(image + 0x160, 0xff, 4);
    unsigned char bytes0[2] = {0};
    unsigned char bytes6700[2] = {0};
    unsigned char bytes6702[21] = {0};
    if (id == 22) {
        memcpy(bytes0, image, sizeof(bytes0));
        memcpy(bytes6700, image + 0x6700, sizeof(bytes6700));
        memcpy(bytes6702, image + 0x6702, sizeof(bytes6702));
        memset(image, 0xff, 2);
        memset(image + 0x6700, 0xff, 23);
    }
    float progress = 0.0f;
    int i = 0;
    WriteBlock write = write_flash_block;
    int step = 8;
    if (has_large_blocks()) {
        step = 64;
        write = write_large_block;
        prepare_large_blocks();
        start_large_write(0, length, 64);
    }
    unsigned char block[64];
    for (i = 0; i < length; i += step) {
        if (setProgress != NULL && i % 512 == 0) {
            progress = (float)i / (float)length;
            if (bFullCheckFW != 0) {
                progress = progress * 0.5f;
            }
            setProgress(ptrClass, progress);
        }
        memset(block, 0xff, step);
        memcpy(block, image + i, step);
        if (!write(i, block, step)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
    }
    if (!write_flash_block(0x160, start, sizeof(start))) {
        SAFE_DELETE_ARRAY(image);
        return FALSE;
    }
    memcpy(image + 0x160, start, sizeof(start));
    if (id == 22) {
        if (!write_flash_block(0x6702, bytes6702, 8)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (!write_flash_block(0x670a, bytes6702 + 8, 8)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (!write_flash_block(0x6712, bytes6702 + 16, 5)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (!write_flash_block(0, bytes0, 2)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (!write_flash_block(0x6700, bytes6700, 2)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        memcpy(image, bytes0, sizeof(bytes0));
        memcpy(image + 0x6700, bytes6700, sizeof(bytes6700));
        memcpy(image + 0x6702, bytes6702, sizeof(bytes6702));
    }
    if (bFullCheckFW != 0) {
        if (setProgress != NULL) {
            setProgress(ptrClass, 0.5f);
        }
    } else if (setProgress != NULL) {
        setProgress(ptrClass, 1.0f);
    }
    step = 1024;
    int size = 8;
    ReadBlock read = read_flash_block;
    if (bFullCheckFW != 0) {
        step = 8;
        if (has_large_blocks()) {
            step = 64;
            size = 64;
            read = read_large_block;
            prepare_large_blocks();
            start_large_read(0, length, 64);
        }
    }
    for (i = 0; i < length; i += step) {
        memset(block, 0xff, size);
        if (!read(i, block, size)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (memcmp(block, image + i, size)) {
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
        if (bFullCheckFW != 0 && setProgress != NULL && i % 512 == 0) {
            progress = (float)i / (float)length * 0.5f;
            progress += 0.5f;
            setProgress(ptrClass, progress);
        }
    }
    if (bFullCheckFW != 0 && setProgress != NULL) {
        setProgress(ptrClass, 1.0f);
    }
    SAFE_DELETE_ARRAY(image);
    return TRUE;
}

BOOL SonixCam_ExportFW(unsigned char *pFwBuffer, LONG lFwLength, SonixCam_SetProgress setProgress, void *ptrClass)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    unsigned char *image = pFwBuffer;
    int length = lFwLength;
    float progress = 0.0f;
    int i;
    ReadBlock read = read_flash_block;
    int step = 8;
    if (has_large_blocks()) {
        step = 64;
        read = read_large_block;
        prepare_large_blocks();
        start_large_read(0, length, 64);
    }
    for (i = 0; i < length; i += step) {
        if (setProgress != NULL) {
            progress = (float)i / (float)length;
            setProgress(ptrClass, progress);
        }
        unsigned char block[64];
        memset(block, 0xff, step);
        if (!read(i, block, 8)) {
            return FALSE;
        }
        memcpy(image + i, block, step);
    }
    return TRUE;
}

BOOL SonixCam_SetParamTableFormFWFile(unsigned char *pFW, long lFwLength, ChangeParamInfo paramInfo,
                                      SonixCam_SetProgress setProgress, void *ptrClass, SERIAL_FLASH_TYPE sft,
                                      char *pLogFilePath, BOOL bFullCheckFW)
{
    if (cameraOpen == 0) {
        return FALSE;
    }
    if (sft == 0) {
        return FALSE;
    }
    FILE *log = NULL;
    if (pLogFilePath != NULL) {
        log = fopen(pLogFilePath, "a");
        if (log == NULL) {
            puts("Can't open the Log.txt file");
        }
    }
    int unused1c __attribute__((unused)) = 0;
    unsigned int table = 0;
    unsigned int end = 0;
    unsigned int texts = 0;
    if (!find_params_in_image(pFW, (int *)&table, (int *)&end, (int *)&texts)) {
        return FALSE;
    }
    int sector = 4096;
    int unused24 __attribute__((unused)) = 16384;
    int tableSector = sector * (table / sector);
    int at = tableSector;
    unsigned char *image = malloc(lFwLength);
    if (image == NULL) {
        return FALSE;
    }
    memcpy(image, pFW, lFwLength);
    int unused34 __attribute__((unused)) = at;
    int unused38 __attribute__((unused)) = 0;
    float progress = 0.0f;
    if (log != NULL) {
        LOG_TEXT("1.Set param table\n");
        fflush(log);
    }
    if (paramInfo.pVidPid != 0) {
        unsigned char *ids = image + (table + 6);
        memcpy(ids, paramInfo.pVidPid, 4);
    }
    if (paramInfo.pProduct != 0) {
        set_param_text(image, table + 64, paramInfo.pProduct, paramInfo.ProductLength);
    }
    if (paramInfo.pSerialNumber != 0) {
        set_param_text(image, table + 192, paramInfo.pSerialNumber, paramInfo.SerialNumberLength);
    }
    if (paramInfo.pManufacture != 0) {
        set_param_text(image, table + 128, paramInfo.pManufacture, paramInfo.ManufactureLength);
    }
    if (paramInfo.pString3 != 0) {
        set_param_text(image, table + 256, paramInfo.pString3, paramInfo.String3Length);
    }
    if (paramInfo.pInterface != 0) {
        set_param_text(image, table + 320, paramInfo.pInterface, paramInfo.InterfaceLength);
    }
    if (log != NULL) {
        LOG_TEXT("2.Start CRC Check\n");
        fflush(log);
    }
    set_params_crc(image, table, end - table, texts);
    if (log != NULL) {
        LOG_TEXT("3.Start disable flash write protect\n");
        fflush(log);
    }
    if (!unprotect_flash(sft)) {
        if (log != NULL) {
            LOG_TEXT("Disable flash write prote fail\n");
            fflush(log);
            fclose(log);
        }
        SAFE_DELETE_ARRAY(image);
        return FALSE;
    }
    if (log != NULL) {
        LOG_TEXT("4.Start erase flash\n");
        fflush(log);
    }
    erase_flash_sector(table, sft);
    sleep(1);
    int two = 0;
    int textsSector = sector * (texts / sector);
    if (textsSector < tableSector || textsSector > tableSector) {
        two = 1;
        erase_flash_sector(sector * (texts / sector), sft);
        sleep(1);
    }
    unsigned char block[8];
    unsigned char blank[8];
    memset(blank, 0xff, 8);
    int i = 0;
    for (i = 0; i < sector; i += 80) {
        if (two != 0) {
            memset(block, 0xff, 8);
            if (!read_flash_block(textsSector + i, block, sizeof(block))) {
                SAFE_DELETE_ARRAY(image);
                if (log != NULL) {
                    LOG_TEXT("Erase flash fail!\n");
                    fflush(log);
                    fclose(log);
                }
                return FALSE;
            }
            if (memcmp(block, blank, sizeof(blank))) {
                SAFE_DELETE_ARRAY(image);
                if (log != NULL) {
                    LOG_TEXT("Erase flash fail!\n");
                    fflush(log);
                    fclose(log);
                }
                return FALSE;
            }
        }
        memset(block, 0xff, 8);
        if (!read_flash_block(at + i, block, sizeof(block))) {
            SAFE_DELETE_ARRAY(image);
            if (log != NULL) {
                LOG_TEXT("Erase flash fail!\n");
                fflush(log);
                fclose(log);
            }
            return FALSE;
        }
        if (memcmp(block, blank, sizeof(blank))) {
            SAFE_DELETE_ARRAY(image);
            if (log != NULL) {
                LOG_TEXT("Erase flash fail!\n");
                fflush(log);
                fclose(log);
            }
            return FALSE;
        }
    }
    if (log != NULL) {
        LOG_TEXT("Erase flash success\n");
        fflush(log);
    }
    if (log != NULL) {
        LOG_TEXT("6.Start burn param table data\n");
        fflush(log);
    }
    for (i = 0; i < sector; i += 8) {
        if (setProgress != NULL && (i & 31) != 0) {
            progress = (float)i / (float)sector;
            if (bFullCheckFW != 0) {
                progress = progress * 0.5f;
                setProgress(ptrClass, progress);
            }
        }
        if (two != 0) {
            memcpy(block, image + textsSector + i, sizeof(block));
            if (!write_flash_block(textsSector + i, block, sizeof(block))) {
                SAFE_DELETE_ARRAY(image);
                if (log != NULL) {
                    LOG_TEXT("Burn param table data fail\n");
                    fflush(log);
                    fclose(log);
                }
                return FALSE;
            }
        }
        memcpy(block, image + at + i, sizeof(block));
        if (!write_flash_block(at + i, block, sizeof(block))) {
            SAFE_DELETE_ARRAY(image);
            if (log != NULL) {
                LOG_TEXT("Burn param table data fail\n");
                fflush(log);
                fclose(log);
            }
            return FALSE;
        }
    }
    if (bFullCheckFW != 0) {
        progress = progress * 0.5f;
        if (setProgress != NULL) {
            setProgress(ptrClass, progress);
        }
    } else if (setProgress != NULL) {
        setProgress(ptrClass, progress);
    }
    if (log != NULL) {
        LOG_TEXT("Burn param table data success\n");
        fflush(log);
        fclose(log);
    }
    if (log != NULL) {
        LOG_TEXT("7.Start check param table data\n");
        fclose(log);
    }
    int step = 512;
    if (bFullCheckFW != 0) {
        step = 8;
    }
    for (i = 0; i < sector; i += step) {
        if (setProgress != NULL && (i & 31) != 0) {
            progress = (float)i / (float)sector;
            if (bFullCheckFW != 0) {
                setProgress(ptrClass, progress);
            }
        }
        if (two != 0) {
            memset(block, 0xff, 8);
            if (!read_flash_block(textsSector + i, block, sizeof(block))) {
                SAFE_DELETE_ARRAY(image);
                if (log != NULL) {
                    LOG_TEXT("Check param table data fail\n");
                    fclose(log);
                }
                return FALSE;
            }
            if (memcmp(block, image + textsSector + i, 8)) {
                if (log != NULL) {
                    LOG_TEXT("Check param table data fail\n");
                    fclose(log);
                }
                SAFE_DELETE_ARRAY(image);
                return FALSE;
            }
        }
        memset(block, 0xff, 8);
        if (!read_flash_block(at + i, block, sizeof(block))) {
            SAFE_DELETE_ARRAY(image);
            if (log != NULL) {
                LOG_TEXT("Check param table data fail\n");
                fclose(log);
            }
            return FALSE;
        }
        if (memcmp(block, image + at + i, 8)) {
            if (log != NULL) {
                LOG_TEXT("Check param table data fail\n");
                fclose(log);
            }
            SAFE_DELETE_ARRAY(image);
            return FALSE;
        }
    }
    if (bFullCheckFW != 0 && setProgress != NULL) {
        setProgress(ptrClass, progress);
    }
    if (log != NULL) {
        LOG_TEXT("Check param table data success\n");
        fclose(log);
    }
    SAFE_DELETE_ARRAY(image);
    return TRUE;
}
