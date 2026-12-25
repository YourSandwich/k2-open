/* sbin/boot-play of stock 1.1.8.0, 0x11f50-0x12ae8: plays the pictures of /usr/res/boot-play until /tmp/load_done appears. From
   boot-play of Allwinner's Tina SDK, which took load_image from fbv. Copyright (C) 2000, 2001, 2003, 2004 Mateusz 'mteg' Golicz
   This program is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation; either version 2 of the License, or (at your option) any later version. */
#include "bootanimation.h"
#include "de_display.h"
#include "fbviewer.h"
#include "jpeg_wrapper.h"

#include <dirent.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/time.h>
#include <unistd.h>

static int opt_alpha = 0;

typedef int64_t nsecs_t;
#define ms2ns(n)		(n*1000000LL)
#define s2ns(n)			(ms2ns(1000))
#define ns2us(n)		(n*1000LL)
#define BOOT_PLAY_RES_PATH	"/usr/res/boot-play/"
#define LOAD_DONE		"/tmp/load_done"

static bool gExitPending;

void bootanimation_exit()
{
	fprintf(stderr, "bootanimation_exit!\n");
	gExitPending = true;
}

static inline nsecs_t systemTime(void)
{
	struct timeval t = {0};

	gettimeofday(&t, NULL);
	return (nsecs_t)(t.tv_sec)*1000000000LL + (nsecs_t)(t.tv_usec)*1000LL;
}

static int load_image(char *filename, struct Image *i)
{
	int (*load)(char *, unsigned char *, unsigned char **, int, int);
	unsigned char * image = NULL;
	unsigned char * alpha = NULL;

	int x_size, y_size;

	if(fh_png_id(filename))
	if(fh_png_getsize(filename, &x_size, &y_size) == FH_ERROR_OK)
	{
		load = fh_png_load;
		goto identified;
	}
	fprintf(stderr, "%s: Unable to access file or file format unknown.\n", filename);
	return(1);

identified:
	if(!(image = (unsigned char*)malloc(x_size * y_size * 3)))
	{
		fprintf(stderr, "%s: Out of memory.\n", filename);
		return -1;
	}
	if(load(filename, image, &alpha, x_size, y_size) != FH_ERROR_OK)
	{
		fprintf(stderr, "%s: Image data is corrupt?\n", filename);
		free(image);
		return -1;
	}
	if(!opt_alpha)
	{
		free(alpha);
		alpha = NULL;
	}

	i->width = x_size;
	i->height = y_size;
	i->rgb = image;
	i->alpha = alpha;
	i->do_free = 0;

	return 0;
}

static int preload_image(char *filename, struct framebuffer *fb, struct Image *i)
{
	int ret = 0;

	if (!i->fbbuffer) {
		if (!i->rgb) {
			ret = load_image(filename, i);
			if (ret != 0) {
				fprintf(stderr, "load_image [%s] failed\n", filename);
				return ret;
			}
		}
		i->fbbuffer = (unsigned char*)convertRGB2FB(0, i->rgb, i->width * i->height, fb->var.bits_per_pixel, &fb->cpp);
		free(i->rgb);
		i->rgb = NULL;
		if(i->width < fb->screen_x)
			i->x_offs = (fb->screen_x - i->width) / 2;
		else
			i->x_offs = 0;

		if(i->height < fb->screen_y)
			i->y_offs = (fb->screen_y - i->height) / 2;
		else
			i->y_offs = 0;
	}
	return ret;
}

struct Frame {
	char name[32];
	struct Image image;
	struct Frame *next;
};
struct Part {
	char path[64];
	int count;
	int pause;
	int playUntilComplete;
	int frame_num;
	struct Frame *frame;
	struct Part *next;
};
struct Animation {
	int fps;
	int width;
	int height;
	int part_num;
	struct Part *part;
};

static int filter(const struct dirent *dir_ent)
{
	if ('.' == *dir_ent->d_name)
		return 0;
	return 1;
}

FILE *desc_fp;
static struct JpegDecoderWrapper_t DecoderWrapper;
static struct dedisplay de;
static struct framebuffer fb;

static int movie(void)
{
	struct Animation animation;
	struct Part *part_cur = NULL;
	char buf[128];
	char path[128];
	int i,j,r;
	FILE *done_fp = NULL;

	nsecs_t frameDuration, lastFrame, nowFrame, delay;

	setpriority(PRIO_PROCESS, 0, BOOT_ANIMATION_PRIORITY);

	desc_fp = fopen(BOOT_PLAY_RES_PATH"desc.txt", "r");
	if (!desc_fp) {
		fprintf(stderr, "open desc failed\n");
		return -1;
	}
	printf("%s %d\n", __func__, 220);
	JpegDecoderInit(&DecoderWrapper);
	DecoderWrapper.ScaleRatio = JPEG_DECODE_SCALE_DOWN_1;
	DecoderWrapper.OutputDataTpe = JpegDecodeOutputDataYU12;

	if (fb_init(&fb) < 0) {
		fprintf(stderr, "fb_init failed.\n");
		fclose(desc_fp);
		return -1;
	}
	de.width = fb.screen_x;
	de.height = fb.screen_y;
	fb_release(&fb);

	if (de_display_init(&de) < 0) {
		fprintf(stderr, "fb_init failed.\n");
		fclose(desc_fp);
		return -1;
	}
	memset(&animation, 0, sizeof(animation));
	while(fgets(buf, sizeof(buf), desc_fp) != NULL) {
		int fps, width, height, count, pause;
		char pathType;
		if (sscanf(buf, "%d %d %d", &width, &height, &fps) == 3) {
			animation.width = width;
			animation.height = height;
			animation.fps = fps;
		} else if (sscanf(buf, " %c %d %d %32s", &pathType, &count, &pause, path) == 4) {
			struct Part *part;

			part = (struct Part *)malloc(sizeof(struct Part));
			memset(part, 0, sizeof(struct Part));
			part->playUntilComplete = pathType == 'c';
			part->count = count;
			part->pause = pause;
			if (snprintf(part->path, sizeof(part->path), "%s", path) < 0)
				fprintf(stderr, "string truncated\n");
			if (!part_cur) {
				part_cur = part;
				animation.part = part;
			} else {
				part_cur->next = part;
				part_cur = part;
			}
			animation.part_num++;
		}
	}

	frameDuration = s2ns(1) / animation.fps;

	part_cur = animation.part;
	for (i=0; (i < animation.part_num) && (part_cur != NULL); i++) {
		struct Frame *frame, *frame_cur = NULL;
		struct dirent **namelist;
		int num;

		if (snprintf(path, sizeof(path), BOOT_PLAY_RES_PATH"%s", part_cur->path) < 0)
			fprintf(stderr, "string truncated\n");
		num = scandir(path, &namelist, filter, alphasort);
		if (num < 0) {
			fprintf(stderr, "scandir num = %d\n", num);
			goto exit;
		}
		for (j=0; j < num; j++) {
			if (namelist[j]->d_type & DT_REG) {
				frame = (struct Frame *)malloc(sizeof(struct Frame));
				memset(frame, 0, sizeof(struct Frame));
				if (snprintf(frame->name, sizeof(frame->name), "%s", namelist[j]->d_name) <0 )
					fprintf(stderr, "string truncated\n");
				if (!frame_cur) {
					frame_cur = frame;
					part_cur->frame = frame;
				} else {
					frame_cur->next = frame;
					frame_cur = frame;
				}
				part_cur->frame_num++;
			}
			free(namelist[j]);
		}
		free(namelist);
		part_cur = part_cur->next;
	}
	part_cur = animation.part;
	for (i=0; i < animation.part_num; i++) {
		for (r=0; (part_cur != NULL) && (!part_cur->count || r < part_cur->count); r++) {
			struct Frame *frame = part_cur->frame;
			if (!frame)
				break;
			if (gExitPending && !part_cur->playUntilComplete)
				break;
			for (j=0; j < part_cur->frame_num && (frame != NULL) && (!gExitPending || part_cur->playUntilComplete); j++) {
				lastFrame = systemTime();
				if (snprintf(path, sizeof(path), BOOT_PLAY_RES_PATH"%s/%s", part_cur->path, frame->name) < 0)
					fprintf(stderr, "string truncated\n");
				JpegDecompress(path, &DecoderWrapper);
				if (DecoderWrapper.ImgFrame != NULL)
					de_disp_display(&de, DecoderWrapper.ImgFrame->mYuvData, DecoderWrapper.ImgFrame->mYuvSize,
							VIDEO_PIXEL_FORMAT_YUV_PLANER_420);
				nowFrame = systemTime();
				delay = frameDuration - (nowFrame - lastFrame);
				if (delay > 0) {
					usleep(delay/1000);
				}
				frame = frame->next;

				done_fp = fopen(LOAD_DONE, "r");
				if (NULL == done_fp)
					continue;
				fclose(done_fp);
				gExitPending = true;
				part_cur->count = 0;
				break;
			}
			usleep(part_cur->pause * ns2us(frameDuration));
			if ((gExitPending || part_cur->playUntilComplete)
				&& !part_cur->count)
				break;
			if (!part_cur->count)
				setpriority(PRIO_PROCESS, 0, 0);
		}
		part_cur = part_cur->next;
	}

exit:
	part_cur = animation.part;
	for (i=0; (i < animation.part_num) && (part_cur != NULL); i++) {
		struct Part *part_next = part_cur->next;
		struct Frame *frame = part_cur->frame;
		for (j=0; (j < part_cur->frame_num) && (frame != NULL); j++) {
			struct Frame *frame_next = frame->next;
			if (frame->image.fbbuffer != NULL) {
				free(frame->image.fbbuffer);
				frame->image.fbbuffer = NULL;
			}
			free(frame);
			frame = frame_next;
		}
		free(part_cur);
		part_cur = part_next;
	}
	de_disp_uninit(&de);
	JpegDecoderUnInit(&DecoderWrapper);
	fclose(desc_fp);

	return 0;
}

static int tina()
{
	struct framebuffer fb;
	struct Image image[2];
	int loop,w,h,fps=20;
	nsecs_t duration, now, last, delay;

	if (access(BOOT_PLAY_RES_PATH"mask.png", F_OK) != 0)
		return -1;
	if (access(BOOT_PLAY_RES_PATH"shine.png", F_OK) != 0)
		return -1;

	duration = s2ns(1)/fps;
	memset(&fb, 0, sizeof(fb));
	memset(&image, 0, sizeof(image));
	setpriority(PRIO_PROCESS, 0, BOOT_ANIMATION_PRIORITY);

	if (fb_init(&fb) < 0) {
		fprintf(stderr, "fb_init failed.\n");
		return -1;
	}
	memset(fb.fb_base, 0x00, fb.fix.smem_len);

	if (preload_image(BOOT_PLAY_RES_PATH"mask.png", &fb, &image[0]) != 0)
		goto exit;
	if (preload_image(BOOT_PLAY_RES_PATH"shine.png", &fb, &image[1]) != 0)
		goto exit;

	if (image[1].width < image[0].width)
		goto exit;

	while(true) {
		for (loop=0; loop < image[1].width-image[0].width+1; loop++) {
			last = systemTime();
			for (w=0; w < image[0].width; w++) {
				for (h=0; h < image[0].height; h++) {
					if (image[0].fbbuffer[4*((h*(image[0].width))+w)+3] != 0) {
						image[0].fbbuffer[4*(h*image[0].width+w)] =
							image[1].fbbuffer[4*(h*image[1].width+w+loop)];
						image[0].fbbuffer[4*(h*image[0].width+w)+1] =
							image[1].fbbuffer[4*(h*image[1].width+w+loop)+1];
						image[0].fbbuffer[4*(h*image[0].width+w)+2] =
							image[1].fbbuffer[4*(h*image[1].width+w+loop)+2];
					}
				}
			}

			fb_show(&image[0], &fb);
			loop += 5;
			now = systemTime();
			delay = duration - (now - last);
			if (delay > 0)
				usleep(delay/1000);
		}
	}
exit:
	free(image[0].fbbuffer);
	image[0].fbbuffer = NULL;
	free(image[1].fbbuffer);
	image[1].fbbuffer = NULL;
	fb_release(&fb);
	return 0;
}

static void terminate(int sig_no)
{
	(void)sig_no;
	LOG("bootanimation shutdown sig_no %d\n", sig_no);
	fflush(stderr);
	sync();
	de_disp_uninit(&de);
	JpegDecoderUnInit(&DecoderWrapper);
	if(desc_fp)
		fclose(desc_fp);

	exit(0);
}

static void install_sig_handler(void)
{
	signal(SIGBUS, terminate);
	signal(SIGFPE, terminate);
	signal(SIGHUP, terminate);
	signal(SIGILL, terminate);
	signal(SIGINT, terminate);
	signal(SIGIOT, terminate);
	signal(SIGPIPE, terminate);
	signal(SIGQUIT, terminate);
	signal(SIGSEGV, terminate);
	signal(SIGSYS, terminate);
	signal(SIGTERM, terminate);
	signal(SIGTRAP, terminate);
	signal(SIGKILL, terminate);
	signal(SIGUSR1, terminate);
	signal(SIGUSR2, terminate);
}

int bootanimation(void)
{
	install_sig_handler();
	if (movie() < 0)
		return tina();

	return 0;
}
