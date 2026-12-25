/* Turns the raw picture main_capture.nv21 into a bitmap with the 2D graphics unit. ai_capture 1.1.8.0, 0x16e60-0x1761c; libai_capture.so,
   0x777c-0x7f38. GPLv3. */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ai_image.h"
#include "decode_h264.h"
#include "g2d_interface.h"
#include "mem_interface.h"

#define IMAGE_FOLDER "/mnt/UDISK/ai_image"

typedef struct {
    unsigned char unused[2]; /* keeps the numbers aligned; not written */
    char type[2];
    unsigned int file_size;
    unsigned int reserved;
    unsigned int data_offset;
} bmp_file_header_t;

typedef struct {
    unsigned int size;
    int width;
    int height; /* negative: the first line is the top one */
    unsigned short planes;
    unsigned short bits;
    unsigned int compression;
    unsigned int image_size;
    int x_pixels_per_metre;
    int y_pixels_per_metre;
    unsigned int colours;
    unsigned int important_colours;
} bmp_info_header_t;

static int fill_headers(int width, int height, bmp_file_header_t *file, bmp_info_header_t *info)
{
    int length = 0;
    if (file != NULL && info != NULL) {
        length = width * height * 3;
        memset(file, 0, sizeof(*file));
        memset(info, 0, sizeof(*info));
        file->type[0] = 'B';
        file->type[1] = 'M';
        file->data_offset = 54;
        file->file_size = length + file->data_offset;
        file->file_size = (file->file_size + 3) & ~3;
        length = file->file_size - file->data_offset;
        info->size = sizeof(*info);
        info->width = width;
        info->height = -height;
        info->planes = 1;
        info->bits = 24;
        info->compression = 0;
        info->image_size = length;
    }
    return length;
}

static int write_bmp(FILE *fp, int width, int height, void *data)
{
    int ret = 0;
    int length = 0;
    bmp_file_header_t file;
    bmp_info_header_t info;
    length = fill_headers(width, height, &file, &info);
    if (length > 0) {
        fwrite(file.type, 1, sizeof(file.type), fp);
        fwrite(&file.file_size, 1, sizeof(file.file_size), fp);
        fwrite(&file.reserved, 1, sizeof(file.reserved), fp);
        fwrite(&file.data_offset, 1, sizeof(file.data_offset), fp);
        fwrite(&info, 1, sizeof(info), fp);
        fwrite(data, 1, length, fp);
        ret = 1;
    }
    return ret;
}

int get_file_size(const char *path)
{
    struct stat st;
    if (stat(path, &st) == -1) {
        perror("stat");
        return -1;
    }
    return st.st_size;
}

int convert_nv21_to_bmp(void)
{
    int ret;
    struct {
        int fd;
        g2d_blt_h blt;
    } layer;
    char paths[2][64];
    g2d_para_base_t src = {0};
    g2d_para_base_t dst = {0};
    char *src_data = NULL;
    char *dst_data = NULL;
    int bytes = 3;
    int got = 0;
    int src_size = 0;
    int dst_size = 0;
    int out_width = 0;
    int out_height = 0;
    sprintf(paths[0], "%s/%s", IMAGE_FOLDER, "main_capture.nv21");
    int file_size = get_file_size(paths[0]);
    int width = 1920;
    int height = 1088;
    int size_720p = 1280 * 720 * 3 / 2;
    if (file_size == size_720p) {
        width = 1280;
        height = 720;
    }
    layer.blt.src_image_h.clip_rect.x = 0;
    layer.blt.src_image_h.clip_rect.y = 0;
    layer.blt.src_image_h.clip_rect.w = width;
    layer.blt.src_image_h.clip_rect.h = height;
    layer.blt.src_image_h.alpha = 0xff;
    layer.blt.src_image_h.mode = G2D_PIXEL_ALPHA;
    layer.blt.dst_image_h.clip_rect.x = 0;
    layer.blt.dst_image_h.clip_rect.y = 0;
    layer.blt.dst_image_h.clip_rect.w = width;
    layer.blt.dst_image_h.clip_rect.h = height;
    layer.blt.dst_image_h.alpha = 0xff;
    layer.blt.dst_image_h.mode = G2D_PIXEL_ALPHA;
    layer.blt.src_image_h.format = G2D_FORMAT_YUV420UVC_V1U1V0U0;
    layer.blt.dst_image_h.format = G2D_FORMAT_RGB888;
    g2d_init();
    mem_init();
    src_size = layer.blt.src_image_h.clip_rect.w * layer.blt.src_image_h.clip_rect.h;
    src_data = mem_palloc(src_size * bytes);
    if (src_data == NULL) {
        printf("mem_palloc for src fail\n");
        ret = -1;
        goto end;
    }
    layer.fd = open(paths[0], O_RDONLY, 0666);
    if (layer.fd < 0) {
        printf("open src file fail\n");
        ret = -1;
        goto end;
    }
    got = read(layer.fd, src_data, src_size * bytes);
    if (got < 0) {
        printf("read src file error\n");
    }
    close(layer.fd);
    dst_size = layer.blt.dst_image_h.clip_rect.w * layer.blt.dst_image_h.clip_rect.h + 10;
    dst_data = mem_palloc(dst_size * bytes);
    if (dst_data == NULL) {
        printf("mem_palloc for dst fail\n");
    }

    src.alpha = layer.blt.src_image_h.alpha;
    src.alpha_mode = layer.blt.src_image_h.mode;
    src.format = layer.blt.src_image_h.format;
    src.clip_rect.w = layer.blt.src_image_h.clip_rect.w;
    src.clip_rect.h = layer.blt.src_image_h.clip_rect.h;
    src.vir_addr[0] = (unsigned long)src_data;
    src.vir_addr[1] = (unsigned long)(src_data + src_size);
    src.phy_addr[0] = mem_va2pa(src_data);
    src.phy_addr[1] = mem_va2pa(src_data + src_size);
    src.width = layer.blt.src_image_h.clip_rect.w;
    src.height = layer.blt.src_image_h.clip_rect.h;
    src.length = src.width * src.height * 3 / 2;

    dst.clip_rect.w = layer.blt.dst_image_h.clip_rect.w;
    dst.clip_rect.h = layer.blt.dst_image_h.clip_rect.h;
    dst.format = layer.blt.dst_image_h.format;
    dst.vir_addr[0] = (unsigned long)dst_data;
    dst.phy_addr[0] = mem_va2pa(dst_data);
    dst.width = layer.blt.dst_image_h.clip_rect.w;
    dst.height = layer.blt.dst_image_h.clip_rect.h;
    dst.length = dst.width * dst.height * bytes;

    ret = g2d_format_conver(&src, &dst);
    if (ret != 0) {
        printf("g2d_format_conver fail\n");
        goto end;
    }
    out_width = dst.width;
    out_height = dst.height;
    sprintf(paths[1], "%s/%s", IMAGE_FOLDER, ai_get_main_filename());
    FILE *fp = fopen(paths[1], "wb");
    if (fp == NULL) {
        printf("open dst file fail\n");
    }
    if (out_width == 1920 && out_height == 1088) {
        out_height = 1080;
    }
    write_bmp(fp, out_width, out_height, dst_data);
    fclose(fp);
end:
    if (src_data) {
        mem_pfree(src_data, src_size * bytes);
    }
    if (dst_data) {
        mem_pfree(dst_data, dst_size * bytes);
    }
    g2d_exit();
    mem_exit();
    return ret;
}
