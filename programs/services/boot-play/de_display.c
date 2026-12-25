/* sbin/boot-play of stock 1.1.8.0, 0x13c40-0x13efc: shows a decoded picture on the video layer. GPLv3. */
#include "de_display.h"

#include <stdio.h>
#include <string.h>

int de_display_init(struct dedisplay *de)
{
    VoutRect rect;

    de->mDispOutPort = CreateVideoOutport(0);
    if (de->mDispOutPort == NULL) {
        printf("CreateVideoOutport ERR");
        return -1;
    }
    rect.x = 0;
    rect.y = 0;
    rect.width = de->width;
    rect.height = de->height;
    de->mDispOutPort->init(de->mDispOutPort, 0, 0, &rect);
    rect.x = 0;
    rect.y = 0;
    rect.width = de->mDispOutPort->getScreenWidth(de->mDispOutPort);
    rect.height = de->mDispOutPort->getScreenHeight(de->mDispOutPort);
    de->mDispOutPort->setRect(de->mDispOutPort, &rect);

    de->pMemops = GetMemAdapterOpsS();
    de->pMemops->open();
    de->pVirBuf = de->pMemops->palloc(de->width * de->height * 4);
    de->pPhyBuf = de->pMemops->get_phyaddr(de->pVirBuf);
    memset(de->pVirBuf, 0, de->width * de->height * 4);
    return 0;
}

void de_disp_display(struct dedisplay *de, void *buf, unsigned int len, VideoPixelFormat format)
{
    videoParam param;
    renderBuf frame;

    memset(&param, 0, sizeof(param));
    memcpy(de->pVirBuf, buf, len);
    de->pMemops->flush_cache(de->pVirBuf, de->width * de->height * 4);

    param.srcInfo.crop_x = 0;
    param.srcInfo.crop_y = 0;
    param.srcInfo.crop_w = de->width;
    param.srcInfo.crop_h = de->height;
    param.srcInfo.w = de->width;
    param.srcInfo.h = de->height;
    param.srcInfo.color_space = VIDEO_BT601;
    param.srcInfo.format = format;
    switch (format) {
    case VIDEO_PIXEL_FORMAT_NV21:
        frame.y_phaddr = (unsigned long)de->pPhyBuf;
        frame.v_phaddr = (unsigned long)(de->pPhyBuf + de->width * de->height);
        frame.u_phaddr = (unsigned long)(de->pPhyBuf + de->width * de->height);
        break;
    case VIDEO_PIXEL_FORMAT_YV12:
    case VIDEO_PIXEL_FORMAT_YUV_PLANER_420:
        frame.y_phaddr = (unsigned long)de->pPhyBuf;
        frame.u_phaddr = (unsigned long)(de->pPhyBuf + de->width * de->height);
        frame.v_phaddr = (unsigned long)(de->pPhyBuf + de->width * de->height * 5 / 4);
        break;
    }
    frame.isExtPhy = 1;
    frame.share_fd = de->pMemops->get_buffer_fd(de->pVirBuf);

    de->mDispOutPort->queueToDisplay(de->mDispOutPort, param.srcInfo.w * param.srcInfo.h * 4, &param, &frame);
    de->mDispOutPort->SetZorder(de->mDispOutPort, 1);
    de->mDispOutPort->setEnable(de->mDispOutPort, 1);
}

void de_disp_uninit(struct dedisplay *de)
{
    if (de->mDispOutPort)
        de->mDispOutPort->setEnable(de->mDispOutPort, 0);
    if (de->pMemops && de->pVirBuf) {
        de->pMemops->pfree(de->pVirBuf);
        de->pMemops->close();
        de->pMemops = NULL;
        de->pVirBuf = NULL;
    }
    if (de->mDispOutPort) {
        de->mDispOutPort->deinit(de->mDispOutPort);
        DestroyVideoOutport(de->mDispOutPort);
        de->mDispOutPort = NULL;
    }
}
