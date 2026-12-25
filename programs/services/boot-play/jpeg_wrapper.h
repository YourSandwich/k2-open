/* One JPEG picture after the other through Allwinner's decoder. GPLv3. */
#ifndef JPEG_WRAPPER_H
#define JPEG_WRAPPER_H

#include "allwinner.h"

struct JpegDecoderWrapper_t {
    JpegDecoder *JpegDecoder;
    int ScaleRatio;
    int OutputDataTpe;
    ImgFrame *ImgFrame;
};

int JpegDecoderInit(struct JpegDecoderWrapper_t *DecoderWrapper);
int JpegDecompress(char *Path, struct JpegDecoderWrapper_t *DecoderWrapper);
int JpegDecoderUnInit(struct JpegDecoderWrapper_t *DecoderWrapper);

#endif
