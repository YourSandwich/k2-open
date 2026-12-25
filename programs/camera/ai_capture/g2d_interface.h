/* Calls of Allwinner's 2D graphics unit: fill, copy with another format or turned, blend. Licence: see docs/origins.md. */
#ifndef G2D_INTERFACE_H
#define G2D_INTERFACE_H

#include "include/g2d_driver_enh.h"

typedef struct {
    int alpha;
    int alpha_mode;
    int format;
    unsigned int width;
    unsigned int height;
    unsigned int length;
    g2d_rect clip_rect;
    unsigned long vir_addr[3];
    unsigned long phy_addr[3];
} g2d_para_base_t;

int g2d_init(void);
int g2d_exit(void);
int g2d_ext_fill(g2d_para_base_t *src, unsigned int color);
int g2d_base_blt(g2d_para_base_t *src, g2d_para_base_t *dst, g2d_blt_flags_h blt_cmd);
int g2d_base_bld(g2d_para_base_t *src, g2d_para_base_t *dst, int src_num, g2d_bld_cmd_flag bld_cmd);
int g2d_ext_bld_alpha(g2d_para_base_t *src, g2d_para_base_t *dst, int src_num);
int g2d_ext_rotate(g2d_para_base_t *src, g2d_para_base_t *dst, int angle);
int g2d_ext_blt_conver(g2d_para_base_t *src, g2d_para_base_t *dst);
int g2d_format_conver(g2d_para_base_t *src, g2d_para_base_t *dst);

#endif
