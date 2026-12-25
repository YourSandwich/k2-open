/* Calls of Allwinner's 2D graphics unit. ai_capture 1.1.8.0, 0x15dd8-0x16a6c; libai_capture.so, 0x66f4-0x7388. After the file of the
   same name in Allwinner's Tina SDK, copyright 2019-2025 Allwinner Technology Co., Ltd. Licence: see docs/origins.md. */
#include "g2d_interface.h"

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "mem_interface.h"

#define FILE_NAME "g2d_interface.c"

static int g2d_fd;

int g2d_init(void)
{
    g2d_fd = open("/dev/g2d", O_RDWR);
    if (g2d_fd == -1) {
        printf("open g2d device fail!\n");
    }
    return 0;
}

int g2d_exit(void)
{
    if (g2d_fd > 0) {
        close(g2d_fd);
    }
    g2d_fd = -1;
    return 0;
}

int g2d_ext_fill(g2d_para_base_t *src, unsigned int color)
{
    g2d_fillrect_h info;
    int ret;
    memset(&info, 0, sizeof(g2d_fillrect_h));
    info.dst_image_h.bbuff = 1;
    info.dst_image_h.format = src->format;
    info.dst_image_h.color = color;
    info.dst_image_h.width = src->width;
    info.dst_image_h.height = src->height;
    info.dst_image_h.clip_rect.x = src->clip_rect.x;
    info.dst_image_h.clip_rect.y = src->clip_rect.y;
    info.dst_image_h.clip_rect.w = src->clip_rect.w;
    info.dst_image_h.clip_rect.h = src->clip_rect.h;
    info.dst_image_h.alpha = src->alpha;
    info.dst_image_h.mode = G2D_MIXER_ALPHA;
    info.dst_image_h.gamut = G2D_BT601;
    info.dst_image_h.use_phy_addr = 1;
    info.dst_image_h.laddr[0] = src->phy_addr[0];
    info.dst_image_h.laddr[1] = src->phy_addr[1];
    info.dst_image_h.laddr[2] = src->phy_addr[2];
    mem_flush_cache((void *)src->vir_addr[0], src->length);
    ret = ioctl(g2d_fd, G2D_CMD_FILLRECT_H, (unsigned long)(&info));
    if (ret != 0) {
        printf("[%d][%s][%s]G2D_CMD_FILLRECT_H failure!\n", 75, FILE_NAME, __func__);
        goto end;
    }
    mem_flush_cache((void *)src->vir_addr[0], src->length);
end:
    return ret;
}

int g2d_base_blt(g2d_para_base_t *src, g2d_para_base_t *dst, g2d_blt_flags_h blt_cmd)
{
    g2d_blt_h blt = {0};
    int ret;
    memset(&blt, 0, sizeof(g2d_blt_h));
    blt.flag_h = blt_cmd;
    printf("blt_cmd = %d\n", blt_cmd);

    blt.src_image_h.bbuff = 1;
    blt.src_image_h.format = src->format;
    blt.src_image_h.width = src->width;
    blt.src_image_h.height = src->height;
    blt.src_image_h.clip_rect.x = src->clip_rect.x;
    blt.src_image_h.clip_rect.y = src->clip_rect.y;
    blt.src_image_h.clip_rect.w = src->clip_rect.w;
    blt.src_image_h.clip_rect.h = src->clip_rect.h;
    blt.src_image_h.alpha = 0xff;
    blt.src_image_h.mode = G2D_GLOBAL_ALPHA;
    blt.src_image_h.use_phy_addr = 1;
    blt.src_image_h.laddr[0] = src->phy_addr[0];
    blt.src_image_h.laddr[1] = src->phy_addr[1];
    blt.src_image_h.laddr[2] = src->phy_addr[2];
    printf("src w = %d h = %d x = %x y = %d w = %d h = %d\n", src->width, src->height, src->clip_rect.x, src->clip_rect.y, src->clip_rect.w,
           src->clip_rect.h);
    printf("src->phy_addr[0] = 0x%lx\n", src->phy_addr[0]);

    blt.dst_image_h.bbuff = 1;
    blt.dst_image_h.format = dst->format;
    blt.dst_image_h.width = dst->width;
    blt.dst_image_h.height = dst->height;
    blt.dst_image_h.clip_rect.x = dst->clip_rect.x;
    blt.dst_image_h.clip_rect.y = dst->clip_rect.y;
    blt.dst_image_h.clip_rect.w = dst->clip_rect.w;
    blt.dst_image_h.clip_rect.h = dst->clip_rect.h;
    blt.dst_image_h.alpha = 0xff;
    blt.dst_image_h.mode = G2D_GLOBAL_ALPHA;
    blt.dst_image_h.use_phy_addr = 1;
    blt.dst_image_h.laddr[0] = dst->phy_addr[0];
    blt.dst_image_h.laddr[1] = dst->phy_addr[1];
    blt.dst_image_h.laddr[2] = dst->phy_addr[2];
    printf("dst w = %d h = %d x = %x y = %d w = %d h = %d\n", dst->width, dst->height, dst->clip_rect.x, dst->clip_rect.y, dst->clip_rect.w,
           dst->clip_rect.h);
    printf("src->phy_addr[0] = 0x%lx\n", dst->phy_addr[0]);

    if ((blt.flag_h >= G2D_ROT_90) && (blt.flag_h <= G2D_ROT_V)) {
        blt.dst_image_h.align[0] = 8;
        blt.dst_image_h.align[1] = 8;
        blt.dst_image_h.align[2] = 8;
        if (blt.dst_image_h.width % 8) {
            printf("warning:g2d rotate dst width should align to 8!\n");
        }
    }
    printf("src format = %d %d\n", src->format, dst->format);
    mem_flush_cache((void *)src->vir_addr[0], src->length);
    ret = ioctl(g2d_fd, G2D_CMD_BITBLT_H, (unsigned long)(&blt));
    if (ret != 0) {
        printf("[%d][%s][%s]G2D_CMD_BITBLT_H failure!\n", 174, FILE_NAME, __func__);
        goto end;
    }
    mem_flush_cache((void *)dst->vir_addr[0], src->length);
end:
    return ret;
}

int g2d_base_bld(g2d_para_base_t *src, g2d_para_base_t *dst, int src_num, g2d_bld_cmd_flag bld_cmd)
{
    g2d_bld info;
    int i, ret;
    memset(&info, 0, sizeof(info));
    info.bld_cmd = bld_cmd;
    for (i = 0; i < src_num; i++) {
        info.src_image[i].laddr[0] = (unsigned long)src[i].phy_addr[0];
        info.src_image[i].use_phy_addr = 1;
        info.src_image[i].format = src[i].format;
        info.src_image[i].width = src[i].width;
        info.src_image[i].height = src[i].height;
        info.src_image[i].clip_rect.x = src[i].clip_rect.x;
        info.src_image[i].clip_rect.y = src[i].clip_rect.y;
        info.src_image[i].clip_rect.w = src[i].clip_rect.w;
        info.src_image[i].clip_rect.h = src[i].clip_rect.h;
        info.src_image[i].mode = src[i].alpha_mode;
        info.src_image[i].alpha = src[i].alpha;
    }
    info.dst_image.format = dst->format;
    info.dst_image.width = dst->width;
    info.dst_image.height = dst->height;
    info.dst_image.clip_rect.x = dst->clip_rect.x;
    info.dst_image.clip_rect.y = dst->clip_rect.y;
    info.dst_image.clip_rect.w = dst->clip_rect.w;
    info.dst_image.clip_rect.h = dst->clip_rect.h;
    info.dst_image.mode = dst->alpha_mode;
    info.dst_image.alpha = dst->alpha;
    info.dst_image.laddr[0] = (unsigned long)dst->phy_addr[0];
    info.dst_image.use_phy_addr = 1;
    info.src_image[0].align[0] = 0;
    info.src_image[0].align[1] = 0;
    info.src_image[0].align[2] = 0;
    info.src_image[1].align[0] = 0;
    info.src_image[1].align[1] = 0;
    info.src_image[1].align[2] = 0;
    info.dst_image.align[0] = 0;
    info.dst_image.align[1] = 0;
    info.dst_image.align[2] = 0;
    mem_flush_cache((void *)src->vir_addr[0], src->length);
    ret = ioctl(g2d_fd, G2D_CMD_BLD_H, (unsigned long)(&info));
    mem_flush_cache((void *)dst->vir_addr[0], dst->length);
    return ret;
}

int g2d_ext_bld_alpha(g2d_para_base_t *src, g2d_para_base_t *dst, int src_num)
{
    g2d_base_bld(src, dst, src_num, G2D_BLD_SRCOVER);
    return 0;
}

int g2d_ext_rotate(g2d_para_base_t *src, g2d_para_base_t *dst, int angle)
{
    g2d_base_blt(src, dst, angle);
    return 0;
}

int g2d_ext_blt_conver(g2d_para_base_t *src, g2d_para_base_t *dst)
{
    g2d_base_blt(src, dst, G2D_BLT_NONE_H);
    return 0;
}

int g2d_format_conver(g2d_para_base_t *src, g2d_para_base_t *dst)
{
    int ret = 0;
    unsigned long arg[3];
    struct mixer_para para;
    memset(&para, 0, sizeof(struct mixer_para));
    para.flag_h = G2D_BLT_NONE_H;
    para.op_flag = OP_BITBLT;

    para.src_image_h.use_phy_addr = 1;
    para.src_image_h.laddr[0] = (unsigned long)src->phy_addr[0];
    para.src_image_h.laddr[1] = (unsigned long)src->phy_addr[1];
    para.src_image_h.laddr[2] = (unsigned long)src->phy_addr[2];
    para.src_image_h.format = src->format;
    para.src_image_h.width = src->width;
    para.src_image_h.height = src->height;
    para.src_image_h.clip_rect.x = src->clip_rect.x;
    para.src_image_h.clip_rect.y = src->clip_rect.y;
    para.src_image_h.clip_rect.w = src->clip_rect.w;
    para.src_image_h.clip_rect.h = src->clip_rect.h;
    para.src_image_h.alpha = src->alpha;
    para.src_image_h.mode = src->alpha_mode;

    para.dst_image_h.use_phy_addr = 1;
    para.dst_image_h.laddr[0] = (unsigned long)dst->phy_addr[0];
    para.dst_image_h.laddr[1] = (unsigned long)dst->phy_addr[1];
    para.dst_image_h.laddr[2] = (unsigned long)dst->phy_addr[2];
    para.dst_image_h.format = dst->format;
    para.dst_image_h.width = dst->width;
    para.dst_image_h.height = dst->height;
    para.dst_image_h.clip_rect.x = dst->clip_rect.x;
    para.dst_image_h.clip_rect.y = dst->clip_rect.y;
    para.dst_image_h.clip_rect.w = dst->clip_rect.w;
    para.dst_image_h.clip_rect.h = dst->clip_rect.h;
    para.dst_image_h.alpha = src->alpha;
    para.dst_image_h.mode = src->alpha_mode;

    arg[0] = (unsigned long)&para;
    arg[1] = 1;
    mem_flush_cache((void *)src->vir_addr[0], src->length);
    ret = ioctl(g2d_fd, G2D_CMD_MIXER_TASK, (arg));
    if (ret != 0) {
        printf("[%d][%s][%s]G2D_CMD_MIXER_TASK failure!\n", 312, FILE_NAME, __func__);
        ret = -1;
        goto end;
    }
    mem_flush_cache((void *)dst->vir_addr[0], dst->length);
end:
    return ret;
}
