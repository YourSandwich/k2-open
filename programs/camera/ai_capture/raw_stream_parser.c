/* Cuts a file with raw H.264, H.265 or AV1 into pictures. ai_capture 1.1.8.0, 0x13764-0x149bc; libai_capture.so, 0x4080-0x52d8.
   After rawStreamParser.c of Allwinner's libcedarc, copyright 2008-2016 Allwinner Technology Co. Ltd.; AV1 is Creality's addition.
   Licence: see docs/origins.md. */
#include "raw_stream_parser.h"

#include <stdlib.h>
#include <string.h>

#define STREAM_BUFFER_LENGTH (512 * 1024)
#define PROBE_LENGTH (10 * 1024)

enum { OBU_TEMPORAL_DELIMITER = 2 };

const char *get_obu_type_name(int type)
{
    switch (type) {
    case 1:
        return "SEQ_H";
    case 2:
        return "TEM_D";
    case 3:
        return "FRA_H";
    case 4:
        return "TIL_G";
    case 5:
        return "MET_D";
    case 6:
        return "FRAME";
    case 7:
        return "R_F_H";
    case 8:
        return "TIL_L";
    case 15:
        return "PADDI";
    }
    return "UNKNOWN";
}

uint64_t readdata(FILE *file, void *data, uint64_t length)
{
    return fread(data, 1, length, file);
}

int64_t skip(FILE *file, uint64_t length)
{
    return fseek(file, length, SEEK_CUR);
}

unsigned int read8(FILE *file)
{
    unsigned char value;
    if (readdata(file, &value, 1) == 1) {
        return value;
    }
    return 0;
}

unsigned int readl16(FILE *file)
{
    unsigned int value = read8(file);
    value |= read8(file) << 8;
    return value;
}

unsigned int readl32(FILE *file)
{
    unsigned int value = readl16(file);
    value |= readl16(file) << 16;
    return value;
}

uint64_t readl64(FILE *file)
{
    uint64_t value = readl32(file);
    value |= (uint64_t)readl32(file) << 32;
    return value;
}

/* A number in groups of seven bits, the lowest first. */
uint64_t leb128(unsigned char *data, int *length)
{
    uint64_t value = 0;
    int i;
    for (i = 0; i < 8; i++) {
        int byte = 0;
        memcpy(&byte, data, 1);
        data++;
        value |= (unsigned int)((byte & 127) << (i * 7));
        if ((byte & 128) == 0) {
            break;
        }
    }
    *length = i + 1;
    return value;
}

RawParserContext *RawParserOpen(FILE *fd)
{
    RawParserContext *context = NULL;
    context = (RawParserContext *)calloc(1, sizeof(RawParserContext));
    if (context == NULL) {
        printf("malloc for rawParserContext failed\n");
        return NULL;
    }
    context->fd = fd;
    context->mBufManager.pStreamBuffer = (char *)calloc(1, STREAM_BUFFER_LENGTH);
    if (context->mBufManager.pStreamBuffer == NULL) {
        printf(" malloc for stream data failed\n");
        free(context);
        return NULL;
    }
    context->mBufManager.nBufferLen = STREAM_BUFFER_LENGTH;
    return context;
}

int RawParserClose(RawParserContext *context)
{
    if (context) {
        if (context->mBufManager.pStreamBuffer) {
            free(context->mBufManager.pStreamBuffer);
        }
        free(context);
    }
    return 0;
}

static int probeH264(char *p)
{
    int code, type;
    code = p[0] & 0x80;
    if (code != 0) {
        return 0;
    }
    type = p[0] & 0x1f;
    if (type <= 13 || type == 19) {
        return 50;
    } else {
        return 0;
    }
    return 0;
}

static int probeH265(char *p)
{
    int code = 0, type = 0, layer __attribute__((unused)) = 0;
    int ret = 0;
    code = p[0] & 0x80;
    if (code != 0) {
        return ret;
    }
    type = (p[0] & 0x7e) >> 1;
    if (type > 63) {
        return ret;
    }
    switch (type) {
    case 0x20:
    case 0x21:
    case 0x22:
        layer = ((p[0] & 0x1) << 5) | ((p[1] & 0xf8) >> 3);
        ret = 50;
        break;
    default:
        break;
    }
    return ret;
}

int RawParserProbe(RawParserContext *context)
{
    char *data = NULL;
    char *p = NULL;
    int mask = 0xffffff;
    int code = -1;
    int i = 0, ret = 0;
    int length = PROBE_LENGTH;
    data = calloc(1, length);
    if (data == NULL) {
        printf("malloc for probe data failed\n");
        return -1;
    }
    fread(data, 1, length, context->fd);
    for (i = 0; i < length; i++) {
        code = (code << 8) | data[i];
        if ((code & mask) == 1) {
            p = &data[i + 1];
            break;
        }
    }
    if (p != NULL) {
        ret = probeH265(p);
        if (ret == 0) {
            ret = probeH264(p);
            if (ret != 0) {
                context->streamType = VIDEO_FORMAT_H264;
            }
        } else {
            context->streamType = VIDEO_FORMAT_H265;
        }
    }
    fseek(context->fd, 0, SEEK_SET);
    free(data);
    return context->streamType;
}

/* Reads on behind what the buffer still holds: -1 at the end of the file. */
static int supplyData(RawParserContext *context)
{
    int length = 0;
    if (context->mBufManager.nValidSize <= 0) {
        length = fread(context->mBufManager.pStreamBuffer, 1, context->mBufManager.nBufferLen, context->fd);
        if (length <= 0) {
            return -1;
        } else {
            context->mBufManager.nValidSize = length;
            context->mBufManager.nCurIndex = 0;
        }
    } else {
        char *rest = calloc(1, context->mBufManager.nValidSize);
        if (rest == NULL) {
            printf("malloc for tmpBuf, size = %d\n", context->mBufManager.nValidSize);
            return -1;
        }
        memcpy(rest, context->mBufManager.pStreamBuffer + context->mBufManager.nCurIndex, context->mBufManager.nValidSize);
        int room = context->mBufManager.nBufferLen - context->mBufManager.nValidSize;
        length = fread(context->mBufManager.pStreamBuffer + context->mBufManager.nValidSize, 1, room, context->fd);
        memcpy(context->mBufManager.pStreamBuffer, rest, context->mBufManager.nValidSize);
        free(rest);
        rest = NULL;
        if (length <= 0) {
            return -1;
        } else {
            context->mBufManager.nValidSize += length;
            context->mBufManager.nCurIndex = 0;
        }
    }
    return 0;
}

/* H.264 and H.265: from one 0 0 1 to the next. */
static int prefetchNalu(RawParserContext *context, DataPacketT *packet)
{
    int i = 0;
    char bytes[3];
    int found = 0;
    int start = 0;
    int length = -1;
    int ret = 0;
    char *data = NULL;
    if (context->mBufManager.nValidSize <= 0) {
        ret = supplyData(context);
        if (ret == -1) {
            return -1;
        }
    }
find_start_code:
    data = context->mBufManager.pStreamBuffer + context->mBufManager.nCurIndex;
    for (i = 0; i < (context->mBufManager.nValidSize - 3); i++) {
        bytes[0] = *(data + i);
        bytes[1] = *(data + i + 1);
        bytes[2] = *(data + i + 2);
        if (bytes[0] == 0 && bytes[1] == 0 && bytes[2] == 1) {
            found = 1;
            break;
        }
    }
    if (found == 1) {
        context->mBufManager.nCurIndex += i;
        start = i;
        if (*(data + i - 1) == 0) {
            context->mBufManager.nCurIndex -= 1;
            start -= 1;
        }
        found = 0;
        for (i += 3; i < (context->mBufManager.nValidSize - 3); i++) {
            bytes[0] = *(data + i);
            bytes[1] = *(data + i + 1);
            bytes[2] = *(data + i + 2);
            if (bytes[0] == 0 && bytes[1] == 0 && bytes[2] == 1) {
                found = 1;
                break;
            }
        }
        if (found == 1 && ((context->mBufManager.nCurIndex + i - 1) > 0)) {
            if (*(data + i - 1) == 0) {
                length = i - start - 1;
            } else {
                length = i - start;
            }
        } else {
            ret = supplyData(context);
            if (ret == -1) {
                return -1;
            }
            goto find_start_code;
        }
    } else {
        ret = supplyData(context);
        if (ret == -1) {
            return -1;
        }
        goto find_start_code;
    }
    packet->length = length;
    return 0;
}

/* AV1: from one temporal delimiter to the next. */
static int prefetchObu(RawParserContext *context, DataPacketT *packet)
{
    int i = 0;
    int found = 0;
    int start = 0;
    int length = -1;
    int ret = 0;
    char *data = NULL;
    if (context->mBufManager.nValidSize <= 0) {
        ret = supplyData(context);
        if (ret == -1) {
            return -1;
        }
    }
find_start_code:
    data = context->mBufManager.pStreamBuffer + context->mBufManager.nCurIndex;
    int error = 0;
    OBU_t *obu = calloc(1, sizeof(OBU_t));
    if (obu == NULL) {
        fprintf(stdout, "Alloc OBU_t Error\n");
        return -1;
    }
    for (i = 0; i < context->mBufManager.nValidSize; i++) {
        error = get_obu(obu, (unsigned char *)data);
        if (error == 0 && obu->length == 0 && obu->type == OBU_TEMPORAL_DELIMITER) {
            found = 1;
            break;
        }
    }
    if (found == 1) {
        context->mBufManager.nCurIndex += i;
        start = i;
        found = 0;
        int64_t whole = 0;
        while (i < context->mBufManager.nValidSize) {
            whole = obu->header_length + obu->length;
            i += whole;
            error = get_obu(obu, (unsigned char *)(data + i));
            if (error == 0) {
                if (obu->length == 0 && obu->type == OBU_TEMPORAL_DELIMITER) {
                    found = 1;
                    break;
                }
            } else {
                return -1;
            }
        }
        if (found == 1) {
            length = i - start;
            packet->length = length;
            return 0;
        } else {
            ret = supplyData(context);
            if (ret == -1) {
                return -1;
            }
            goto find_start_code;
        }
    } else {
        ret = supplyData(context);
        if (ret == -1) {
            return -1;
        }
        goto find_start_code;
    }
}

int RawParserRead(RawParserContext *context, DataPacketT *packet)
{
    if (packet->length <= 0) {
        return -1;
    }
    char *data = context->mBufManager.pStreamBuffer + context->mBufManager.nCurIndex;
    if (packet->length <= packet->buflen) {
        memcpy(packet->buf, data, packet->length);
    } else {
        memcpy(packet->buf, data, packet->buflen);
        memcpy(packet->ringBuf, data + packet->buflen, packet->length - packet->buflen);
    }
    context->mBufManager.nCurIndex += packet->length;
    context->mBufManager.nValidSize -= packet->length;
    return 0;
}

int get_obu(OBU_t *obu, unsigned char *data)
{
    unsigned char header;
    memcpy(&header, data, 1);
    obu->type = (header >> 3) & 15;
    obu->has_extension = (header >> 2) & 1;
    obu->has_length = (header >> 1) & 1;
    if (obu->has_extension == 1) {
        unsigned char extension;
        memcpy(&extension, data + 1, 1);
        obu->temporal_id = (extension >> 5) & 7;
        obu->spatial_id = (extension >> 3) & 3;
    }
    int length = 0;
    if (obu->has_length == 1) {
        obu->length = leb128(data + 2, &length);
    }
    obu->header_length = 1 + obu->has_extension + length;
    return 0;
}

int RawParserPrefetch(RawParserContext *context, DataPacketT *packet)
{
    int ret = -1;
    if (context->streamType == VIDEO_FORMAT_AV1) {
        ret = prefetchObu(context, packet);
    } else if (context->streamType == VIDEO_FORMAT_H264 || context->streamType == VIDEO_FORMAT_H265) {
        ret = prefetchNalu(context, packet);
    }
    return ret;
}
