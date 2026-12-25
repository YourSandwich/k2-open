/* sbin/boot-play of stock 1.1.8.0, 0x13efc-0x13fc8: one JPEG picture after the other through Allwinner's decoder. GPLv3. */
#include "jpeg_wrapper.h"

#include <stdio.h>

int JpegDecoderInit(struct JpegDecoderWrapper_t *DecoderWrapper)
{
    DecoderWrapper->JpegDecoder = JpegDecoderCreate();
    if (DecoderWrapper->JpegDecoder == NULL) {
        printf("create jpegdecoder failed\n");
        return -1;
    }
    return 0;
}

int JpegDecompress(char *Path, struct JpegDecoderWrapper_t *DecoderWrapper)
{
    JpegDecoderSetDataSource(DecoderWrapper->JpegDecoder, Path, DecoderWrapper->ScaleRatio, DecoderWrapper->OutputDataTpe);
    DecoderWrapper->ImgFrame = JpegDecoderGetFrame(DecoderWrapper->JpegDecoder);
    if (DecoderWrapper->ImgFrame == NULL) {
        printf("[%s] %s %d JpegDecoderGetFrame fail\n", __FILE__, __func__, 55);
        return -1;
    }
    return 0;
}

int JpegDecoderUnInit(struct JpegDecoderWrapper_t *DecoderWrapper)
{
    if (DecoderWrapper->JpegDecoder) {
        JpegDecoderDestory(DecoderWrapper->JpegDecoder);
        DecoderWrapper->JpegDecoder = NULL;
    }
    return 0;
}
