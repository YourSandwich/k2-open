/* What the camera programs need of the driver for Allwinner's 2D graphics unit, /dev/g2d. The names are the driver's; the layout is
   read from ai_capture 1.1.8.0. Licence: see docs/origins.md. */
#ifndef G2D_DRIVER_ENH_H
#define G2D_DRIVER_ENH_H

typedef enum {
    G2D_BLT_NONE_H = 0,
    G2D_ROT_90 = 0x100,
    G2D_ROT_V = 0x2000,
} g2d_blt_flags_h;

typedef enum { G2D_BLD_SRCOVER = 4 } g2d_bld_cmd_flag;

typedef enum { G2D_PIXEL_ALPHA, G2D_GLOBAL_ALPHA, G2D_MIXER_ALPHA } g2d_alpha_mode_enh;

typedef enum { G2D_FORMAT_RGB888 = 8, G2D_FORMAT_YUV420UVC_V1U1V0U0 = 41 } g2d_fmt_enh;

typedef enum { G2D_BT601 } g2d_color_gmt;

typedef struct {
    int x;
    int y;
    unsigned int w;
    unsigned int h;
} g2d_rect;

typedef struct {
    int bbuff;
    unsigned int color;
    g2d_fmt_enh format;
    unsigned int laddr[3];
    unsigned int haddr[3];
    unsigned int width;
    unsigned int height;
    unsigned int align[3];
    g2d_rect clip_rect;
    unsigned int resize[2];
    int coor[2];
    unsigned int gamut;
    int bpremul;
    unsigned char alpha;
    g2d_alpha_mode_enh mode;
    int fd;
    unsigned int use_phy_addr;
    int color_range;
} g2d_image_enh;

typedef struct {
    g2d_image_enh dst_image_h;
} g2d_fillrect_h;

typedef struct {
    g2d_blt_flags_h flag_h;
    g2d_image_enh src_image_h;
    g2d_image_enh dst_image_h;
} g2d_blt_h;

typedef struct {
    g2d_bld_cmd_flag bld_cmd;
    g2d_image_enh dst_image;
    g2d_image_enh src_image[4];
    unsigned int ck_para[3];
} g2d_bld;

typedef enum { OP_BITBLT = 2 } g2d_operation_flag;

struct mixer_para {
    g2d_operation_flag op_flag;
    g2d_blt_flags_h flag_h;
    unsigned int back_flag;
    unsigned int fore_flag;
    unsigned int bld_cmd;
    g2d_image_enh src_image_h;
    g2d_image_enh dst_image_h;
    g2d_image_enh ptn_image_h;
    g2d_image_enh mask_image_h;
    unsigned int ck_para[3];
};

enum { G2D_CMD_BITBLT_H = 0x55, G2D_CMD_FILLRECT_H = 0x56, G2D_CMD_BLD_H = 0x57, G2D_CMD_MIXER_TASK = 0x5f };

#endif
