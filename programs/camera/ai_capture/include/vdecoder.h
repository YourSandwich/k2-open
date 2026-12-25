/* What the camera programs need of Allwinner's video decoder, libvdecoder.so. The names are those of its published header; the layout is
   read from ai_capture 1.1.8.0. Licence: see docs/origins.md. */
#ifndef VDECODER_H
#define VDECODER_H

#include <stdint.h>

#include "sc_interface.h"

typedef void VideoDecoder;

enum { VIDEO_CODEC_FORMAT_H264 = 0x115, VIDEO_CODEC_FORMAT_H265 = 0x116 };
enum {
    PIXEL_FORMAT_YUV_PLANER_420 = 1,
    PIXEL_FORMAT_YV12 = 4,
    PIXEL_FORMAT_NV21 = 5,
    PIXEL_FORMAT_NV12 = 6,
};
enum { VDECODE_RESULT_FRAME_DECODED = 1, VDECODE_RESULT_KEYFRAME_DECODED = 3, VDECODE_RESULT_NO_BITSTREAM = 5 };

typedef struct {
    int eCodecFormat;
    int unknown4[14];
} VideoStreamInfo;

typedef struct {
    int unknown0[12];
    int eOutputPixelFormat;
    int unknown34[13];
    int nDeInterlaceHoldingFrameBufferNum;
    int nDisplayHoldingFrameBufferNum;
    int nRotateHoldingFrameBufferNum;
    int nDecodeSmoothFrameBufferNum;
    int unknown78;
    struct ScMemOpsS *memops;
    int unknown80[5];
    int nVeFreq;
    int unknown98[11];
} VConfig;

typedef struct {
    int unknown0[3];
    int nWidth;
    int nHeight;
    int unknown14[15];
    char *pData0;
    int unknown54[26];
    int bEnableAfbcFlag;
    int unknownc0;
    int nAfbcSize;
} VideoPicture;

typedef struct {
    char *pData;
    int nLength;
    int64_t nPts;
    int64_t nPcr;
    int bIsFirstPart;
    int bIsLastPart;
    int nID;
    int nStreamIndex;
    int bValid;
    unsigned int bVideoInfoFlag;
    void *pVideoInfo;
} VideoStreamDataInfo;

void log_set_level(unsigned int level);
void AddVDPlugin(void);
int CdcGetConfigParamterInt(const char *key, int fallback);
VideoDecoder *CreateVideoDecoder(void);
void DestroyVideoDecoder(VideoDecoder *decoder);
int InitializeVideoDecoder(VideoDecoder *decoder, VideoStreamInfo *stream, VConfig *config);
int DecodeVideoStream(VideoDecoder *decoder, int end_of_stream, int key_frames_only, int drop_b_frames, int64_t time);
int RequestVideoStreamBuffer(VideoDecoder *decoder, int length, char **buffer, int *buffer_length, char **ring, int *ring_length, int stream);
int SubmitVideoStreamData(VideoDecoder *decoder, VideoStreamDataInfo *data, int stream);
int VideoStreamBufferSize(VideoDecoder *decoder, int stream);
int VideoStreamDataSize(VideoDecoder *decoder, int stream);
int VideoStreamFrameNum(VideoDecoder *decoder, int stream);
VideoPicture *RequestPicture(VideoDecoder *decoder, int stream);
int ValidPictureNum(VideoDecoder *decoder, int stream);

#endif
