/* The video layer of the display, which boot-play draws its pictures on. GPLv3. */
#ifndef DE_DISPLAY_H
#define DE_DISPLAY_H

#include "allwinner.h"

struct dedisplay {
    dispOutPort *mDispOutPort;
    struct SunxiMemOpsS *pMemops;
    char *pPhyBuf;
    char *pVirBuf;
    unsigned int width;
    unsigned int height;
};

int de_display_init(struct dedisplay *de);
void de_disp_display(struct dedisplay *de, void *buf, unsigned int len, VideoPixelFormat format);
void de_disp_uninit(struct dedisplay *de);

#endif
