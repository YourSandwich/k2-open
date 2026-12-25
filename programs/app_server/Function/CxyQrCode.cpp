/* Function/CxyQrCode.cpp of stock 1.1.8.0's app-server, 0x228cc-0x23144. WritePng is writePNG of libqrencode 4.1.1's qrenc.c,
 * Copyright (C) 2006-2017 Kentaro Fukuchi, LGPL-2.1-or-later. The rest GPLv3. */
#include "CxyQrCode.h"

#include <png.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "logc.h"

#define MARGIN 1
#define PICTURE_SIZE 280
#define DOTS_PER_METER 2834 /* 72 dpi */

CxyQrCode::CxyQrCode()
{
    foreground[0] = 0;
    foreground[1] = 0;
    foreground[2] = 0;
    foreground[3] = 255;
    background[0] = 255;
    background[1] = 255;
    background[2] = 255;
    background[3] = 255;
}

CxyQrCode::~CxyQrCode() {}

QRcode *CxyQrCode::Encode(const char *text, int)
{
    QRcode *code = NULL;
    code = QRcode_encodeString(text, 0, QR_ECLEVEL_L, QR_MODE_8, 1);
    return code;
}

int CxyQrCode::WritePng(const QRcode *qrcode, const char *path, int multiple)
{
    int realwidth = (qrcode->width + MARGIN * 2) * multiple;
    unsigned char *row = (unsigned char *)malloc((realwidth + 7) / 8);
    if (row == NULL) {
        logcImpl(3, "Function/CxyQrCode.cpp:79", "Failed to allocate memory.\n");
        return -1;
    }
    FILE *fp = fopen(path, "wb");
    if (fp == NULL) {
        logcImpl(3, "Function/CxyQrCode.cpp:86", "Failed to create file: %s\n", path);
        free(row);
        return -1;
    }
    png_structp png_ptr = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (png_ptr == NULL) {
        logcImpl(3, "Function/CxyQrCode.cpp:93", "Failed to initialize PNG writer.\n");
        free(row);
        fclose(fp);
        return -1;
    }
    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (info_ptr == NULL) {
        logcImpl(3, "Function/CxyQrCode.cpp:101", "Failed to initialize PNG write.\n");
        free(row);
        fclose(fp);
        return -1;
    }
    if (setjmp(png_jmpbuf(png_ptr))) {
        png_destroy_write_struct(&png_ptr, &info_ptr);
        logcImpl(3, "Function/CxyQrCode.cpp:109", "Failed to write PNG image.\n");
        free(row);
        fclose(fp);
        return -1;
    }
    png_colorp palette = (png_colorp)malloc(sizeof(png_color) * 2);
    if (palette == NULL) {
        logcImpl(3, "Function/CxyQrCode.cpp:117", "Failed to allocate memory.\n");
        png_destroy_write_struct(&png_ptr, &info_ptr);
        free(row);
        fclose(fp);
        return -1;
    }
    palette[0].red = foreground[0];
    palette[0].green = foreground[1];
    palette[0].blue = foreground[2];
    palette[1].red = background[0];
    palette[1].green = background[1];
    palette[1].blue = background[2];
    png_byte alpha_values[2];
    alpha_values[0] = foreground[3];
    alpha_values[1] = background[3];
    png_set_PLTE(png_ptr, info_ptr, palette, 2);
    png_set_tRNS(png_ptr, info_ptr, alpha_values, 2, NULL);
    png_init_io(png_ptr, fp);
    png_set_IHDR(png_ptr, info_ptr, realwidth, realwidth, 1, PNG_COLOR_TYPE_PALETTE, PNG_INTERLACE_NONE,
                 PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_set_pHYs(png_ptr, info_ptr, DOTS_PER_METER, DOTS_PER_METER, PNG_RESOLUTION_METER);
    png_write_info(png_ptr, info_ptr);

    /* top margin */
    memset(row, 0xff, (realwidth + 7) / 8);
    for (int y = 0; y < MARGIN * multiple; y++) {
        png_write_row(png_ptr, row);
    }
    /* data */
    unsigned char *p = qrcode->data;
    for (int y = 0; y < qrcode->width; y++) {
        int bit = 7;
        memset(row, 0xff, (realwidth + 7) / 8);
        unsigned char *q = row;
        q += MARGIN * multiple / 8;
        bit = 7 - (MARGIN * multiple % 8);
        for (int x = 0; x < qrcode->width; x++) {
            for (int xx = 0; xx < multiple; xx++) {
                *q ^= (*p & 1) << bit;
                bit--;
                if (bit < 0) {
                    q++;
                    bit = 7;
                }
            }
            p++;
        }
        for (int yy = 0; yy < multiple; yy++) {
            png_write_row(png_ptr, row);
        }
    }
    /* bottom margin */
    memset(row, 0xff, (realwidth + 7) / 8);
    for (int y = 0; y < MARGIN * multiple; y++) {
        png_write_row(png_ptr, row);
    }
    png_write_end(png_ptr, info_ptr);
    png_destroy_write_struct(&png_ptr, &info_ptr);
    fclose(fp);
    free(row);
    free(palette);
    return 0;
}

int CxyQrCode::Create(const char *path, const char *text, int length)
{
    QRcode *code = Encode(text, length);
    if (code == NULL) {
        return -1;
    }
    int multiple = PICTURE_SIZE / (code->width + MARGIN * 2);
    logcImpl(1, "Function/CxyQrCode.cpp:210", "qrcode multiple = %d", multiple);
    int ret = WritePng(code, path, multiple > 0 ? multiple : 1);
    if (code->data) {
        free(code->data);
    }
    free(code);
    if (ret == 0) {
        return 0;
    }
    return -1;
}
