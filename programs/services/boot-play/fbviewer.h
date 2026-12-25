/* What fb_display.c and png.c offer. From fbv, as Allwinner changed it.
   fbv - simple image viewer for the linux framebuffer. Copyright (C) 2000, 2001, 2003 Mateusz Golicz
   This program is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by the Free Software Foundation; either version 2 of the
   License, or (at your option) any later version. */
#ifndef __FBV_H__
#define __FBV_H__

#include <linux/fb.h>

#define FH_ERROR_OK     0
#define FH_ERROR_FILE   1	/* read/access error */
#define FH_ERROR_FORMAT 2	/* file format error */

struct framebuffer {
	int fbh;
	unsigned char *fb_base;
	unsigned char *fb_tmp;
	unsigned int screen_x;
	unsigned int screen_y;
	struct fb_var_screeninfo var;
	struct fb_fix_screeninfo fix;
	unsigned int x_stride;
	int cpp;
	int displayed_buffer;
};

struct Image {
	int width, height;
	unsigned char *rgb;
	unsigned char *fbbuffer;
	unsigned char *alpha;
	int do_free;
	unsigned int x_offs;
	unsigned int y_offs;
};

int fb_init(struct framebuffer *fb);
void fb_release(struct framebuffer *fb);
int fb_show(struct Image *i, struct framebuffer *fb);
int fb_display(unsigned char *rgbbuff, unsigned char * alpha,
               unsigned int x_size, unsigned int y_size,
               unsigned int x_pan, unsigned int y_pan,
               unsigned int x_offs, unsigned int y_offs);
int getCurrentRes(int *x, int *y);
void *convertRGB2FB(int fh, unsigned char *rgbbuff, unsigned long count, int bpp, int *cpp);

int fh_png_id(char *name);
int fh_png_load(char *name, unsigned char *buffer, unsigned char **alpha, int x,int y);
int fh_png_getsize(char *name, int *x, int *y);

#endif
