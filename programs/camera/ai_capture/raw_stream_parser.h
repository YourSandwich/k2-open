/* Cuts a file with raw H.264, H.265 or AV1 into pictures. The names of types and fields are those of Allwinner's decoder demo.
   Licence: see docs/origins.md. */
#ifndef RAW_STREAM_PARSER_H
#define RAW_STREAM_PARSER_H

#include <stdint.h>
#include <stdio.h>

enum { VIDEO_FORMAT_H264 = 1, VIDEO_FORMAT_H265 = 2, VIDEO_FORMAT_AV1 = 3 };

typedef struct {
    void *buf;
    void *ringBuf; /* where the rest goes when buf ends */
    int buflen;
    int ringBufLen;
    int64_t pts;
    int64_t length;
    int64_t pcr;
} DataPacketT;

typedef struct {
    char *pStreamBuffer;
    int nCurIndex;
    int nBufferLen;
    int nValidSize;
} StreamBufMan;

typedef struct {
    FILE *fd;
    int streamType;
    StreamBufMan mBufManager;
} RawParserContext;

/* One unit of an AV1 stream. */
typedef struct {
    int64_t header_length;
    int type;
    int64_t length;
    int has_extension;
    int has_length;
    int temporal_id;
    int spatial_id;
} OBU_t;

const char *get_obu_type_name(int type);
int get_obu(OBU_t *obu, unsigned char *data);

RawParserContext *RawParserOpen(FILE *fd);
int RawParserClose(RawParserContext *context);
int RawParserProbe(RawParserContext *context);
int RawParserPrefetch(RawParserContext *context, DataPacketT *packet); /* finds the next picture and its length */
int RawParserRead(RawParserContext *context, DataPacketT *packet);

#endif
