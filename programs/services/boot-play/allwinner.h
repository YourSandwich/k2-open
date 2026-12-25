/* The part of Allwinner's libuapi and libjpegdecode that boot-play calls, as stock's machine code uses it. A member named other
   is never touched here; what it holds is not known. GPLv3. */
#ifndef ALLWINNER_H
#define ALLWINNER_H

typedef struct {
    int x, y;
    unsigned int width, height;
} VoutRect;

typedef enum {
    VIDEO_PIXEL_FORMAT_NV21 = 5,
    VIDEO_PIXEL_FORMAT_YV12 = 1,
    VIDEO_PIXEL_FORMAT_YUV_PLANER_420 = 4,
} VideoPixelFormat;

enum { VIDEO_BT601 = 0 };

typedef struct {
    int other;
    unsigned int w, h;
    unsigned int crop_x, crop_y, crop_w, crop_h;
    VideoPixelFormat format;
    int color_space;
} VideoSource;

typedef struct {
    VideoSource srcInfo;
    int other[8];
} videoParam;

typedef struct {
    int isExtPhy;
    int other[2];
    unsigned long y_phaddr, u_phaddr, v_phaddr;
    int share_fd;
} renderBuf;

typedef struct dispOutPort {
    int (*init)(struct dispOutPort *port, int enable, int rotate, VoutRect *rect);
    int (*deinit)(struct dispOutPort *port);
    void *other1[2];
    int (*queueToDisplay)(struct dispOutPort *port, int size, videoParam *param, renderBuf *buf);
    int (*setEnable)(struct dispOutPort *port, int enable);
    int (*setRect)(struct dispOutPort *port, VoutRect *rect);
    void *other2[3];
    int (*SetZorder)(struct dispOutPort *port, int zorder);
    int (*getScreenWidth)(struct dispOutPort *port);
    int (*getScreenHeight)(struct dispOutPort *port);
} dispOutPort;

dispOutPort *CreateVideoOutport(int index);
void DestroyVideoOutport(dispOutPort *port);

struct SunxiMemOpsS {
    int (*open)(void);
    void (*close)(void);
    void *other1;
    void *(*palloc)(int size);
    void (*pfree)(void *virt);
    void (*flush_cache)(void *virt, int size);
    void *(*get_phyaddr)(void *virt);
    void *other2[8];
    int (*get_buffer_fd)(void *virt);
};

struct SunxiMemOpsS *GetMemAdapterOpsS(void);

typedef struct JpegDecoder JpegDecoder;

typedef struct {
    int other[4];
    unsigned int mYuvSize;
    char *mYuvData;
} ImgFrame;

enum { JPEG_DECODE_SCALE_DOWN_1 = 0 };
enum { JpegDecodeOutputDataYU12 = 4 };

JpegDecoder *JpegDecoderCreate(void);
void JpegDecoderDestory(JpegDecoder *decoder);
void JpegDecoderSetDataSource(JpegDecoder *decoder, const char *path, int scale, int format);
ImgFrame *JpegDecoderGetFrame(JpegDecoder *decoder);

#endif
