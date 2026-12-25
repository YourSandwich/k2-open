/* Turns main_capture.h264 into the raw picture main_capture.nv21 with Allwinner's video decoder. ai_capture 1.1.8.0, 0x149bc-0x15dd8;
   libai_capture.so, 0x52d8-0x66f4. After vdecoderDemo.c of Allwinner's libcedarc, copyright 2008-2016 Allwinner Technology Co. Ltd.
   Licence: see docs/origins.md. */
#include "decode_h264.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#include "include/vdecoder.h"
#include "raw_stream_parser.h"

#define IMAGE_FOLDER "/mnt/UDISK/ai_image"
#define PATH_LENGTH 4096
#define PARSER_MAX_STREAM_NUM 1024

enum {
    PARSER_ERROR = 1 << 0,
    DECODER_ERROR = 1 << 1,
    DISPLAY_ERROR = 1 << 2,
    DECODE_FINISH = 1 << 3,
    PARSER_EXIT = 1 << 5,
    DECODER_EXIT = 1 << 6,
    DISPLAY_EXIT = 1 << 7,
    ANY_ERROR = PARSER_ERROR | DECODER_ERROR | DISPLAY_ERROR,
    ANY_EXIT = ANY_ERROR | DECODE_FINISH,
};

typedef struct {
    pthread_rwlock_t rwrock;
    int nEndofStream;
    int state;
} MultiThreadCtx;

typedef struct {
    char *input;
    int unknown4;
    char *output;
    int finish_number;
    int save_start;
    int unknown14;
    int codec;
    int pixel_format;
    int save_number;
} DecodeParams;

typedef struct {
    VideoDecoder *pVideoDec;
    MultiThreadCtx thread;
    long long totalTime;
    int nDispFrameCount;
    int nFinishNum;
    int nDecodeFrameCount;
    int codec;
    char *pInputFile;
    FILE *pInputFileFp;
    char *pOutputFile;
    pthread_mutex_t parserMutex;
    int nSavePictureStartNumber;
    int nSavePictureNumber;
    struct ScMemOpsS *memops;
    int nVeFreq;
    RawParserContext *pParser;
    int pixel_format;
    DecodeParams params;
} DecDemo;

static long long GetNowUs(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (long long)tv.tv_sec * 1000000ll + tv.tv_usec;
}

static int initDecoder(DecDemo *decoder)
{
    int ret;
    VConfig config;
    VideoStreamInfo stream;
    log_set_level(6);
    AddVDPlugin();
    memset(&config, 0, sizeof(VConfig));
    memset(&stream, 0, sizeof(VideoStreamInfo));
    decoder->memops = MemAdapterGetOpsS();
    if (decoder->memops == NULL) {
        printf("memops is NULL\n");
        return -1;
    }
    CdcMemOpen(decoder->memops);
    pthread_mutex_init(&decoder->parserMutex, NULL);
    decoder->pVideoDec = CreateVideoDecoder();
    if (decoder->pVideoDec == NULL) {
        printf(" decoder demom CreateVideoDecoder() error \n");
        return -1;
    }
    int codec = decoder->codec;
    if (codec == VIDEO_FORMAT_H264) {
        stream.eCodecFormat = VIDEO_CODEC_FORMAT_H264;
        decoder->pParser->streamType = VIDEO_FORMAT_H264;
    } else if (codec == VIDEO_FORMAT_H265) {
        stream.eCodecFormat = VIDEO_CODEC_FORMAT_H265;
        decoder->pParser->streamType = VIDEO_FORMAT_H265;
    } else if (codec == VIDEO_FORMAT_AV1) {
        stream.eCodecFormat = VIDEO_CODEC_FORMAT_H264;
    }
    config.eOutputPixelFormat = decoder->pixel_format;
    config.nDeInterlaceHoldingFrameBufferNum = CdcGetConfigParamterInt("pic_4di_num", 2);
    config.nDisplayHoldingFrameBufferNum = CdcGetConfigParamterInt("pic_4list_num", 3);
    config.nRotateHoldingFrameBufferNum = CdcGetConfigParamterInt("pic_4rotate_num", 0);
    config.nDecodeSmoothFrameBufferNum = CdcGetConfigParamterInt("pic_4smooth_num", 3);
    config.memops = decoder->memops;
    config.nVeFreq = decoder->nVeFreq;
    ret = InitializeVideoDecoder(decoder->pVideoDec, &stream, &config);
    if (ret != 0) {
        printf("decoder demom initialize video decoder fail.\n");
        DestroyVideoDecoder(decoder->pVideoDec);
        decoder->pVideoDec = NULL;
    }
    pthread_rwlock_init(&decoder->thread.rwrock, NULL);
    return 0;
}

void *DecodeThread(void *param)
{
    DecDemo *demo;
    VideoDecoder *decoder;
    int ret = 0, streams = 0, i = 0, state = 0;
    int end_of_stream = 0;
    demo = (DecDemo *)param;
    end_of_stream = 0;
    decoder = demo->pVideoDec;
    i = 0;
    streams = VideoStreamFrameNum(decoder, 0);
    while (streams < 200) {
        usleep(2 * 1000);
        i++;
        if (i > 100) {
            break;
        }
        streams = VideoStreamFrameNum(decoder, 0);
    }
    while (1) {
        usleep(50);
        pthread_rwlock_wrlock(&demo->thread.rwrock);
        end_of_stream = demo->thread.nEndofStream;
        state = demo->thread.state;
        pthread_rwlock_unlock(&demo->thread.rwrock);
        if (state & ANY_EXIT) {
            if (state & ANY_ERROR) {
                printf(" decoer thread recieve an error singnal,  exit..... \n");
            }
            break;
        }
        ret = DecodeVideoStream(decoder, end_of_stream, 0, 0, 0);
        if (end_of_stream == 1 && ret == VDECODE_RESULT_NO_BITSTREAM) {
            break;
        }
        if (ret == VDECODE_RESULT_KEYFRAME_DECODED || ret == VDECODE_RESULT_FRAME_DECODED) {
            demo->nDecodeFrameCount++;
        }
        if (ret < 0) {
            printf(" decoder return error. decoder exit \n");
            pthread_rwlock_wrlock(&demo->thread.rwrock);
            demo->thread.state |= DECODER_ERROR;
            pthread_rwlock_unlock(&demo->thread.rwrock);
            break;
        }
    }
    pthread_rwlock_wrlock(&demo->thread.rwrock);
    demo->thread.state |= DECODER_EXIT;
    pthread_rwlock_unlock(&demo->thread.rwrock);
    pthread_exit(NULL);
    return 0;
}

/* Appends the picture to the output file; the two colours of a planar one change places. */
static void savePicture(VideoPicture *picture, DecDemo *demo)
{
    char *file = demo->pOutputFile;
    int size_y, size_uv, size;
    FILE *fp = NULL;
    char *data = NULL;
    if (picture == NULL) {
        printf(" demo decoder save picture error, picture pointer equals NULL \n");
        return;
    }
    fp = fopen(file, "ab");
    if (fp == NULL) {
        printf(" demo decoder save picture error, open file fail \n");
        return;
    }
    size_y = picture->nWidth * picture->nHeight;
    size_uv = size_y >> 2;
    int length;
    if (picture->bEnableAfbcFlag) {
        length = picture->nAfbcSize;
    } else {
        length = picture->nWidth * picture->nHeight * 3 / 2;
    }
    CdcMemFlushCache(demo->memops, picture->pData0, length);
    data = picture->pData0;
    size = size_y;
    fwrite(data, 1, size, fp);
    if (demo->pixel_format == PIXEL_FORMAT_YUV_PLANER_420 || demo->pixel_format == PIXEL_FORMAT_YV12) {
        data = picture->pData0 + size_y + size_uv;
        size = size_uv;
        fwrite(data, 1, size, fp);
        data = picture->pData0 + size_y;
        size = size_uv;
        fwrite(data, 1, size, fp);
    } else if (demo->pixel_format == PIXEL_FORMAT_NV21 || demo->pixel_format == PIXEL_FORMAT_NV12) {
        data = picture->pData0 + size_y;
        size = size_uv * 2;
        fwrite(data, 1, size, fp);
    }
    fclose(fp);
}

void *displayPictureThreadFunc(void *param)
{
    DecDemo *demo;
    VideoDecoder *decoder;
    VideoPicture *picture;
    int state, pictures, valid;
    int ret = -1;
    demo = (DecDemo *)param;
    pictures = 0;
    valid = 0;
    decoder = demo->pVideoDec;
    demo->nDispFrameCount = 0;
    while (1) {
        usleep(100);
        pthread_rwlock_wrlock(&demo->thread.rwrock);
        state = demo->thread.state;
        pthread_rwlock_unlock(&demo->thread.rwrock);
        if (state & ANY_EXIT) {
            printf(" display thread recieve an error singnal,  exit..... \n");
            break;
        }
        picture = RequestPicture(decoder, 0);
        if (picture != NULL) {
            pictures += 1;
            if (pictures >= demo->nSavePictureStartNumber && pictures < (demo->nSavePictureStartNumber + demo->nSavePictureNumber)) {
                savePicture(picture, demo);
                ret = 0;
            }
            if (pictures >= demo->nFinishNum) {
                pthread_rwlock_wrlock(&demo->thread.rwrock);
                demo->thread.state |= DECODE_FINISH;
                pthread_rwlock_unlock(&demo->thread.rwrock);
                break;
            }
        } else {
            pthread_rwlock_wrlock(&demo->thread.rwrock);
            state = demo->thread.state;
            pthread_rwlock_unlock(&demo->thread.rwrock);
            if (state & DECODER_EXIT) {
                valid = ValidPictureNum(decoder, 0);
                if (valid <= 0) {
                    break;
                }
            }
        }
    }
    demo->nDispFrameCount += pictures;
    pthread_rwlock_wrlock(&demo->thread.rwrock);
    demo->thread.state |= DISPLAY_EXIT;
    pthread_rwlock_unlock(&demo->thread.rwrock);
    pthread_exit((void *)ret);
    return 0;
}

void *parserThreadFunc(void *param)
{
    DecDemo *demo;
    RawParserContext *parser;
    VideoDecoder *decoder;
    int ret, streams, state;
    int valid;
    int wanted, tries;
    VideoStreamDataInfo info;
    DataPacketT packet;
    demo = (DecDemo *)param;
    decoder = demo->pVideoDec;
    parser = demo->pParser;
    memset(&packet, 0, sizeof(packet));
    state = 0;
    tries = 0;
    while (0 == RawParserPrefetch(parser, &packet)) {
        usleep(50);
        valid = VideoStreamBufferSize(decoder, 0) - VideoStreamDataSize(decoder, 0);
        wanted = packet.length;
        pthread_rwlock_wrlock(&demo->thread.rwrock);
        state = demo->thread.state;
        pthread_rwlock_unlock(&demo->thread.rwrock);
        if (state & ANY_EXIT) {
            printf(" hevc parser receive other thread error. exit flag \n");
            goto end;
        }
        if (tries >= 2000) {
            printf("  parser thread trytime >= 2000, maybe some error happen \n");
            pthread_rwlock_wrlock(&demo->thread.rwrock);
            demo->thread.state |= PARSER_ERROR;
            pthread_rwlock_unlock(&demo->thread.rwrock);
            goto end;
        }
        if (wanted > valid) {
            usleep(50 * 1000);
            tries++;
            continue;
        }
        ret = RequestVideoStreamBuffer(decoder, wanted, (char **)&packet.buf, &packet.buflen, (char **)&packet.ringBuf, &packet.ringBufLen, 0);
        if (ret != 0) {
            printf(" RequestVideoStreamBuffer fail. request size: %d, valid size: %d \n", wanted, valid);
            usleep(50 * 1000);
            continue;
        }
        if (packet.buflen + packet.ringBufLen < wanted) {
            printf(" RequestVideoStreamBuffer fail, require size is too small \n");
            pthread_rwlock_wrlock(&demo->thread.rwrock);
            demo->thread.state |= PARSER_ERROR;
            pthread_rwlock_unlock(&demo->thread.rwrock);
            goto end;
        }
        tries = 0;
        streams = VideoStreamFrameNum(decoder, 0);
        if (streams > PARSER_MAX_STREAM_NUM) {
            usleep(50 * 1000);
        }
        ret = RawParserRead(parser, &packet);
        if (ret != 0) {
            printf(" parser thread read video data error \n");
            pthread_rwlock_wrlock(&demo->thread.rwrock);
            demo->thread.state |= PARSER_ERROR;
            pthread_rwlock_unlock(&demo->thread.rwrock);
            goto end;
        }
        memset(&info, 0, sizeof(VideoStreamDataInfo));
        info.pData = packet.buf;
        info.nLength = packet.length;
        info.nPts = packet.pts;
        info.nPcr = packet.pcr;
        info.bIsFirstPart = 1;
        info.bIsLastPart = 1;
        info.bValid = 1;
        ret = SubmitVideoStreamData(decoder, &info, 0);
        if (ret != 0) {
            printf(" parser thread  SubmitVideoStreamData() error \n");
            pthread_rwlock_wrlock(&demo->thread.rwrock);
            demo->thread.state |= PARSER_ERROR;
            pthread_rwlock_unlock(&demo->thread.rwrock);
            goto end;
        }
    }
    pthread_rwlock_wrlock(&demo->thread.rwrock);
    demo->thread.nEndofStream = 1;
    demo->thread.state |= PARSER_EXIT;
    pthread_rwlock_unlock(&demo->thread.rwrock);
end:
    pthread_exit(NULL);
    return 0;
}

static int init_params(DecodeParams *params)
{
    params->input = calloc(PATH_LENGTH, 1);
    if (params->input == NULL) {
        printf(" input file. calloc memory fail. \n");
        return -1;
    }
    sprintf(params->input, "%s/%s", IMAGE_FOLDER, "main_capture.h264");
    params->output = calloc(PATH_LENGTH, 1);
    if (params->output == NULL) {
        printf(" output file. calloc memory fail. \n");
        free(params->input);
        return -1;
    }
    sprintf(params->output, "%s/%s", IMAGE_FOLDER, "main_capture.nv21");
    params->finish_number = 1;
    params->save_start = 1;
    params->save_number = 1;
    params->unknown14 = 0;
    params->codec = VIDEO_FORMAT_H264;
    params->pixel_format = PIXEL_FORMAT_NV21;
    return 0;
}

static int uninit_params(DecodeParams *params)
{
    if (params->input) {
        free(params->input);
    }
    if (params->output) {
        free(params->output);
    }
    return 0;
}

void *ChannelThread(void *param)
{
    DecDemo *demo = (DecDemo *)param;
    int ret = 0;
    pthread_t decoder_thread, parser_thread, display_thread;
    long long end_time;
    demo->nFinishNum = demo->params.finish_number;
    demo->nSavePictureNumber = demo->params.save_number;
    demo->nSavePictureStartNumber = demo->params.save_start;
    demo->pixel_format = demo->params.pixel_format;
    demo->codec = demo->params.codec;
    demo->pInputFile = demo->params.input;
    demo->pOutputFile = demo->params.output;
    demo->pInputFileFp = fopen(demo->pInputFile, "r");
    demo->pParser = RawParserOpen(demo->pInputFileFp);
    if (demo->pParser == NULL) {
        printf("RawParserOpen failed\n");
        return 0;
    }
    ret = initDecoder(demo);
    if (ret != 0) {
        printf(" decoder initDecoder error \n");
        return 0;
    }
    demo->totalTime = GetNowUs();
    pthread_create(&parser_thread, NULL, parserThreadFunc, demo);
    pthread_create(&decoder_thread, NULL, DecodeThread, demo);
    pthread_create(&display_thread, NULL, displayPictureThreadFunc, demo);
    pthread_join(parser_thread, (void **)&ret);
    pthread_join(decoder_thread, (void **)&ret);
    pthread_join(display_thread, (void **)&ret);
    end_time = GetNowUs();
    demo->totalTime = end_time - demo->totalTime;
    pthread_mutex_destroy(&demo->parserMutex);
    DestroyVideoDecoder(demo->pVideoDec);
    CdcMemClose(demo->memops);
    if (demo->pParser) {
        RawParserClose(demo->pParser);
    }
    pthread_exit((void *)ret);
}

int decode_h264_to_nv21(void)
{
    DecDemo *demo = NULL;
    pthread_t thread;
    int ret = -1;
    DecodeParams *params = calloc(sizeof(DecDemo), 1);
    if (params == NULL) {
        printf("malloc for params failed\n");
        return -1;
    }
    if (init_params(params) != 0) {
        goto end;
    }
    demo = calloc(sizeof(DecDemo), 1);
    if (demo == NULL) {
        printf("malloc for pDecoder failed\n");
        goto end;
    }
    memcpy(&demo->params, params, sizeof(DecodeParams));
    pthread_create(&thread, NULL, ChannelThread, demo);
    pthread_join(thread, (void **)&ret);
end:
    if (params) {
        uninit_params(params);
        free(params);
    }
    if (demo) {
        free(demo);
    }
    return ret;
}
