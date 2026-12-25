/* Replay of SystemCmd.c: preloaded into stock master-server under qemu-arm, this constructor runs stock's SystemCmd.c
 * entries by address and ours on the same inputs. Shell, shm, removal and libpng stage calls are scripted (nothing
 * runs on the host); libjpeg, libpng, OpenSSL, json-c and protobuf-c are stock's own. Each case's trace (calls with
 * arguments, log lines, returns, output bytes) is compared, and the process exits before main. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <unistd.h>

#include <jpeglib.h>
#include <json-c/json.h>
#include <openssl/aes.h>
#include <png.h>
#include <protobuf-c/protobuf-c.h>

#include "FileManager.h"
#include "base64.h"
#include "Main.h"
#include "SystemCmd.h"
#include "logc.h"

#define FAKE_FD 77
#define FAKE_SHM_FD 78

typedef struct {
    unsigned char *(*decodeDecrypt)(const char *text, int len);
    unsigned char *(*readEncryptedFile)(const char *path);
    int (*regexMatch)(const char *text, const char *pattern, SystemCmdMatch *matches, unsigned int max);
    bool (*getOutput)(const char *cmd, char *out, int size);
    bool (*getNetInfo)(SystemCmdNetInfo *info);
    struct json_object *(*jsonGet)(struct json_object *obj, const char *key, int type);
    SystemCmdShm (*shmOpen)(const char *semName, const char *shmName, size_t size, char create);
    int (*shmClose)(SystemCmdShm *shm);
    int (*shmWrite)(SystemCmdShm *shm, const void *src, int n);
    int (*shmRead)(SystemCmdShm *shm, void *dst, int n);
    int (*shmRelease)(SystemCmdShm *shm);
    int (*jpgToPng)(const char *jpgPath, const char *pngPath, int scale);
    uint64_t (*versionToNumber)(const char *version);
    int (*versionNewer)(const char *current, const char *next);
    void (*restartApp)(void);
    void (*restartDisplay)(void);
    size_t (*countFields)(const ProtobufCMessage *message);
} Api;

static const Api stockApi = {
    (unsigned char *(*)(const char *, int))0x1a7984,
    (unsigned char *(*)(const char *))0x1a7a58,
    (int (*)(const char *, const char *, SystemCmdMatch *, unsigned int))0x1a7af0,
    (bool (*)(const char *, char *, int))0x1a7fac,
    (bool (*)(SystemCmdNetInfo *))0x1a8058,
    (struct json_object * (*)(struct json_object *, const char *, int))0x1a8308,
    (SystemCmdShm (*)(const char *, const char *, size_t, char))0x1a8484,
    (int (*)(SystemCmdShm *))0x1a8624,
    (int (*)(SystemCmdShm *, const void *, int))0x1a86c4,
    (int (*)(SystemCmdShm *, void *, int))0x1a8754,
    (int (*)(SystemCmdShm *))0x1a87c8,
    (int (*)(const char *, const char *, int))0x1a8bd8,
    (uint64_t(*)(const char *))0x1a8ca8,
    (int (*)(const char *, const char *))0x1a8de4,
    (void (*)(void))0x1a8fb8,
    (void (*)(void))0x1a90cc,
    (size_t(*)(const ProtobufCMessage *))0x1a91f4,
};

static const Api ourApi = {
    SystemCmdDecodeDecrypt, SystemCmdReadEncryptedFile, SystemCmdRegexMatch, SystemCmdGetOutput, SystemCmdGetNetInfo,
    SystemCmdJsonGet,       SystemCmdShmOpen,           SystemCmdShmClose,   SystemCmdShmWrite,  SystemCmdShmRead,
    SystemCmdShmRelease,    SystemCmdJpgToPng,          SystemCmdVersionToNumber, SystemCmdVersionNewer,
    ActiveRestartAppServer, ActiveRestartDisplayServer, CountProtobufMessageFields,
};

typedef struct {
    int popenFail;
    const int *selects;
    const char *const *chunks;
    const char *const *outputs;
    int removeRet;
    int semFail;
    int shmFd;
    int truncRet;
    int statSize;
    int mmapFail;
    const char *pngFail;
} Script;

static char trace[1 << 17];
static const Script *script;
static int selectIndex, chunkIndex, outputIndex;
static const char *chunkText;
static unsigned char shmBuffer[64];
static const char *dir;

static void record(const char *format, ...)
{
    size_t used = strlen(trace);
    va_list ap;

    va_start(ap, format);
    vsnprintf(trace + used, sizeof(trace) - used, format, ap);
    va_end(ap);
    used = strlen(trace);
    snprintf(trace + used, sizeof(trace) - used, "\n");
}

static void recordBytes(const char *what, const void *data, size_t n)
{
    const unsigned char *bytes = data;
    char hex[2 * 300 + 1];
    size_t i;

    for (i = 0; i < n && i < 300; i++)
        snprintf(hex + 2 * i, 3, "%02x", bytes[i]);
    hex[2 * i] = '\0';
    record("%s %zu [%s]", what, n, hex);
}

static void *next(const char *name)
{
    void *fn = dlsym(RTLD_NEXT, name);

    if (fn == NULL) {
        fprintf(stderr, "no next %s\n", name);
        _exit(4);
    }
    return fn;
}

void logcImpl(int level, const char *location, const char *format, ...)
{
    char text[1024];
    va_list ap;

    va_start(ap, format);
    vsnprintf(text, sizeof(text), format, ap);
    va_end(ap);
    record("log %d %s [%s]", level, location, text);
}

int puts(const char *s)
{
    record("puts [%s]", s);
    return 0;
}

FILE *popen(const char *cmd, const char *mode)
{
    record("popen [%s] %s", cmd, mode);
    if (script->outputs != NULL)
        chunkText = script->outputs[outputIndex++];
    return script->popenFail ? NULL : (FILE *)shmBuffer;
}

int pclose(FILE *fp)
{
    record("pclose %d", fp == (FILE *)shmBuffer);
    return 0;
}

int fileno(FILE *fp)
{
    if (fp == (FILE *)shmBuffer)
        return FAKE_FD;
    return ((int (*)(FILE *))next("fileno"))(fp);
}

int select(int nfds, fd_set *readfds, fd_set *writefds, fd_set *exceptfds, struct timeval *timeout)
{
    int ret = script->selects != NULL ? script->selects[selectIndex++] : 1;

    record("select %d set=%d w=%p e=%p tv=%ld.%06ld -> %d", nfds, FD_ISSET(FAKE_FD, readfds), (void *)writefds,
           (void *)exceptfds, (long)timeout->tv_sec, (long)timeout->tv_usec, ret);
    return ret;
}

ssize_t read(int fd, void *buf, size_t n)
{
    const char *chunk;
    size_t len;

    if (fd != FAKE_FD)
        return ((ssize_t(*)(int, void *, size_t))next("read"))(fd, buf, n);
    if (script->outputs != NULL) {
        len = strlen(chunkText) < n ? strlen(chunkText) : n;
        memcpy(buf, chunkText, len);
        chunkText += len;
        record("read %zu -> %zu", n, len);
        return len;
    }
    chunk = script->chunks[chunkIndex++];
    if (chunk == NULL) {
        record("read %zu -> -1", n);
        errno = EIO;
        return -1;
    }
    len = strlen(chunk);
    memcpy(buf, chunk, len);
    record("read %zu -> %zu", n, len);
    return len;
}

int system(const char *cmd)
{
    record("system [%s]", cmd);
    return 0;
}

int remove(const char *path)
{
    record("remove [%s] -> %d", path, script->removeRet);
    return script->removeRet;
}

sem_t *sem_open(const char *name, int oflag, ...)
{
    unsigned int mode = 0;
    unsigned int value = 0;
    va_list ap;

    if (oflag & O_CREAT) {
        va_start(ap, oflag);
        mode = va_arg(ap, unsigned int);
        value = va_arg(ap, unsigned int);
        va_end(ap);
    }
    record("sem_open [%s] 0x%x 0%o %u -> %s", name, (unsigned int)oflag, mode, value, script->semFail ? "fail" : "sem");
    return script->semFail ? SEM_FAILED : (sem_t *)(shmBuffer + 8);
}

int sem_wait(sem_t *sem)
{
    record("sem_wait %d", sem == (sem_t *)(shmBuffer + 8));
    return 0;
}

int sem_post(sem_t *sem)
{
    record("sem_post %d", sem == (sem_t *)(shmBuffer + 8));
    return 0;
}

int sem_close(sem_t *sem)
{
    record("sem_close %d", sem == (sem_t *)(shmBuffer + 8));
    return 0;
}

int sem_unlink(const char *name)
{
    record("sem_unlink [%s]", name);
    return 0;
}

int shm_open(const char *name, int oflag, mode_t mode)
{
    record("shm_open [%s] 0x%x 0%o -> %d", name, (unsigned int)oflag, (unsigned int)mode, script->shmFd);
    return script->shmFd;
}

int shm_unlink(const char *name)
{
    record("shm_unlink [%s]", name);
    return 0;
}

int ftruncate(int fd, off_t length)
{
    record("ftruncate %d %ld -> %d", fd, (long)length, script->truncRet);
    return script->truncRet;
}

int __fxstat(int ver, int fd, struct stat *st)
{
    if (fd != FAKE_SHM_FD)
        return ((int (*)(int, int, struct stat *))next("__fxstat"))(ver, fd, st);
    memset(st, 0, sizeof(*st));
    st->st_size = script->statSize;
    record("fstat %d %d -> size %d", ver, fd, script->statSize);
    return 0;
}

void *mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off)
{
    if (fd != FAKE_SHM_FD)
        return ((void *(*)(void *, size_t, int, int, int, off_t))next("mmap"))(addr, len, prot, flags, fd, off);
    record("mmap %p %zu %d %d %d %ld -> %s", addr, len, prot, flags, fd, (long)off, script->mmapFail ? "NULL" : "map");
    return script->mmapFail ? NULL : shmBuffer + 16;
}

int munmap(void *addr, size_t len)
{
    if (addr != shmBuffer + 16)
        return ((int (*)(void *, size_t))next("munmap"))(addr, len);
    record("munmap map %zu", len);
    return 0;
}

int msync(void *addr, size_t len, int flags)
{
    record("msync %d %zu %d", addr == shmBuffer + 16, len, flags);
    return 0;
}

int close(int fd)
{
    if (fd != FAKE_SHM_FD)
        return ((int (*)(int))next("close"))(fd);
    record("close %d", fd);
    return 0;
}

static void pngStage(png_structp png, const char *stage)
{
    record("png %s", stage);
    if (script->pngFail != NULL && strcmp(script->pngFail, stage) == 0)
        png_error(png, "scripted");
}

png_structp png_create_write_struct(png_const_charp ver, png_voidp err, png_error_ptr errFn, png_error_ptr warnFn)
{
    record("png create_write_struct [%s] %p %p %p", ver, err, (void *)errFn, (void *)warnFn);
    if (script->pngFail != NULL && strcmp(script->pngFail, "create_write_struct") == 0)
        return NULL;
    return ((png_structp(*)(png_const_charp, png_voidp, png_error_ptr, png_error_ptr))next("png_create_write_struct"))(
        ver, err, errFn, warnFn);
}

png_infop png_create_info_struct(png_const_structrp png)
{
    record("png create_info_struct");
    if (script->pngFail != NULL && strcmp(script->pngFail, "create_info_struct") == 0)
        return NULL;
    return ((png_infop(*)(png_const_structrp))next("png_create_info_struct"))(png);
}

void png_init_io(png_structrp png, png_FILE_p fp)
{
    pngStage(png, "init_io");
    ((void (*)(png_structrp, png_FILE_p))next("png_init_io"))(png, fp);
}

void png_write_info(png_structrp png, png_const_inforp info)
{
    pngStage(png, "write_info");
    ((void (*)(png_structrp, png_const_inforp))next("png_write_info"))(png, info);
}

void png_write_image(png_structrp png, png_bytepp rows)
{
    pngStage(png, "write_image");
    ((void (*)(png_structrp, png_bytepp))next("png_write_image"))(png, rows);
}

void png_write_end(png_structrp png, png_inforp info)
{
    pngStage(png, "write_end");
    ((void (*)(png_structrp, png_inforp))next("png_write_end"))(png, info);
}

char *FileManagerGetTbInfoPath(void)
{
    return ((char *(*)(void))0x1a4ec4)();
}

char *FileManagerGetUserInfoPath(void)
{
    return ((char *(*)(void))0x1a4edc)();
}

char *FileManagerGetTmpMonitorExecuteRunPath(void)
{
    return ((char *(*)(void))0x1a50d4)();
}

int FileManagerGetFileSize(const char *path)
{
    return ((int (*)(const char *))0x1a4dd8)(path);
}

unsigned int FileManagerReadFile(const char *path, char *buf, unsigned int size)
{
    return ((unsigned int (*)(const char *, char *, unsigned int))0x1a4ce8)(path, buf, size);
}

unsigned int Base64_decode(unsigned char *out, unsigned int outSize, const char *in, unsigned int inLen)
{
    return ((unsigned int (*)(unsigned char *, unsigned int, const char *, unsigned int))0x1a2ce8)(out, outSize, in,
                                                                                                    inLen);
}

static const char *path(const char *name)
{
    static char buf[4][512];
    static int slot;

    slot = (slot + 1) % 4;
    snprintf(buf[slot], sizeof(buf[slot]), "%s/%s", dir, name);
    return buf[slot];
}

static void writeFile(const char *name, const void *data, size_t n)
{
    FILE *fp = fopen(path(name), "wb");

    if (fp == NULL || fwrite(data, 1, n, fp) != n || fclose(fp) != 0) {
        fprintf(stderr, "cannot write %s\n", path(name));
        _exit(4);
    }
}

static void recordFile(const char *name)
{
    unsigned char data[1 << 16];
    uint64_t hash = 1469598103934665603ULL;
    FILE *fp = fopen(path(name), "rb");
    size_t n;
    size_t i;

    if (fp == NULL) {
        record("file %s missing", name);
        return;
    }
    n = fread(data, 1, sizeof(data), fp);
    fclose(fp);
    for (i = 0; i < n; i++)
        hash = (hash ^ data[i]) * 1099511628211ULL;
    record("file %s %zu %016llx", name, n, (unsigned long long)hash);
    unlink(path(name));
}

/* Base64 for the encrypted-file cases; the key and IV are read from stock's own literals (0x202070, 0x2020b2). */
static void writeEncrypted(const char *name, const unsigned char *plain, int n)
{
    static const char table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    unsigned char key[16];
    unsigned char iv[16];
    unsigned char cipher[256];
    char text[512];
    AES_KEY aes;
    int out = 0;
    int i;

    memcpy(key, (const void *)0x202070, sizeof(key));
    memcpy(iv, (const void *)0x2020b2, sizeof(iv));
    AES_set_encrypt_key(key, 128, &aes);
    AES_cbc_encrypt(plain, cipher, n, &aes, iv, AES_ENCRYPT);
    for (i = 0; i < n; i += 3) {
        unsigned int v = cipher[i] << 16 | (i + 1 < n ? cipher[i + 1] << 8 : 0) | (i + 2 < n ? cipher[i + 2] : 0);
        text[out++] = table[v >> 18 & 63];
        text[out++] = table[v >> 12 & 63];
        text[out++] = i + 1 < n ? table[v >> 6 & 63] : '=';
        text[out++] = i + 2 < n ? table[v & 63] : '=';
    }
    writeFile(name, text, out);
}

static void writeJpeg(const char *name, int width, int height, int quality)
{
    struct jpeg_compress_struct cinfo;
    struct jpeg_error_mgr jerr;
    unsigned char row[3 * 64];
    JSAMPROW rows[1] = {row};
    FILE *fp = fopen(path(name), "wb");
    int x;

    if (fp == NULL) {
        fprintf(stderr, "cannot write %s\n", path(name));
        _exit(4);
    }
    cinfo.err = jpeg_std_error(&jerr);
    jpeg_create_compress(&cinfo);
    jpeg_stdio_dest(&cinfo, fp);
    cinfo.image_width = width;
    cinfo.image_height = height;
    cinfo.input_components = 3;
    cinfo.in_color_space = JCS_RGB;
    jpeg_set_defaults(&cinfo);
    jpeg_set_quality(&cinfo, quality, TRUE);
    jpeg_start_compress(&cinfo, TRUE);
    while (cinfo.next_scanline < cinfo.image_height) {
        for (x = 0; x < width; x++) {
            row[3 * x] = (unsigned char)(x * 37 + cinfo.next_scanline * 11);
            row[3 * x + 1] = (unsigned char)(x * 5 + 90);
            row[3 * x + 2] = (unsigned char)(cinfo.next_scanline * 60);
        }
        jpeg_write_scanlines(&cinfo, rows, 1);
    }
    jpeg_finish_compress(&cinfo);
    jpeg_destroy_compress(&cinfo);
    fclose(fp);
}

typedef enum { COLOR_RED = 0, COLOR_BLUE = 1 } Color;

typedef struct {
    ProtobufCMessage base;
    protobuf_c_boolean hasLevel;
    int32_t level;
} SubMsg;

typedef struct {
    ProtobufCMessage base;
    protobuf_c_boolean hasI32, hasS32, hasI64, hasU32, hasU64, hasF, hasD, hasB, hasE, hasE2, hasStr, hasNull;
    protobuf_c_boolean hasBytes, hasFx, hasUnset;
    int32_t i32, s32;
    int64_t i64;
    uint32_t u32;
    uint64_t u64;
    float f;
    double d;
    protobuf_c_boolean b;
    int e, e2;
    char *str, *null;
    ProtobufCBinaryData bytes;
    uint32_t fx;
    int32_t unset, noQuantifier;
    SubMsg *sub, *noSub;
} TestMsg;

static const ProtobufCEnumValue colorValues[] = {{"RED", "COLOR_RED", 0}, {"BLUE", "COLOR_BLUE", 1}};
static const ProtobufCIntRange colorRanges[] = {{0, 0}, {0, 2}};
static const ProtobufCEnumDescriptor colorDescriptor = {
    PROTOBUF_C__ENUM_DESCRIPTOR_MAGIC, "t.Color", "Color", "Color", "t", 2, colorValues, 0, NULL, 1, colorRanges,
    NULL, NULL, NULL, NULL};

#define FIELD(name, type, has, member, desc)                                                                           \
    {name, 0, PROTOBUF_C_LABEL_OPTIONAL, type, has, offsetof(TestMsg, member), desc, NULL, 0, 0, NULL, NULL}

static const ProtobufCFieldDescriptor subFields[] = {
    {"level", 1, PROTOBUF_C_LABEL_OPTIONAL, PROTOBUF_C_TYPE_INT32, offsetof(SubMsg, hasLevel), offsetof(SubMsg, level),
     NULL, NULL, 0, 0, NULL, NULL}};
static const ProtobufCMessageDescriptor subDescriptor = {
    PROTOBUF_C__MESSAGE_DESCRIPTOR_MAGIC, "t.Sub", "Sub", "Sub", "t", sizeof(SubMsg), 1, subFields, NULL, 0, NULL,
    NULL, NULL, NULL, NULL};

static const ProtobufCFieldDescriptor testFields[] = {
    FIELD("i32", PROTOBUF_C_TYPE_INT32, offsetof(TestMsg, hasI32), i32, NULL),
    FIELD("s32", PROTOBUF_C_TYPE_SINT32, offsetof(TestMsg, hasS32), s32, NULL),
    FIELD("i64", PROTOBUF_C_TYPE_INT64, offsetof(TestMsg, hasI64), i64, NULL),
    FIELD("u32", PROTOBUF_C_TYPE_UINT32, offsetof(TestMsg, hasU32), u32, NULL),
    FIELD("u64", PROTOBUF_C_TYPE_UINT64, offsetof(TestMsg, hasU64), u64, NULL),
    FIELD("f", PROTOBUF_C_TYPE_FLOAT, offsetof(TestMsg, hasF), f, NULL),
    FIELD("d", PROTOBUF_C_TYPE_DOUBLE, offsetof(TestMsg, hasD), d, NULL),
    FIELD("b", PROTOBUF_C_TYPE_BOOL, offsetof(TestMsg, hasB), b, NULL),
    FIELD("e", PROTOBUF_C_TYPE_ENUM, offsetof(TestMsg, hasE), e, &colorDescriptor),
    FIELD("e2", PROTOBUF_C_TYPE_ENUM, offsetof(TestMsg, hasE2), e2, &colorDescriptor),
    FIELD("str", PROTOBUF_C_TYPE_STRING, offsetof(TestMsg, hasStr), str, NULL),
    FIELD("null", PROTOBUF_C_TYPE_STRING, offsetof(TestMsg, hasNull), null, NULL),
    FIELD("bytes", PROTOBUF_C_TYPE_BYTES, offsetof(TestMsg, hasBytes), bytes, NULL),
    FIELD("fx", PROTOBUF_C_TYPE_FIXED32, offsetof(TestMsg, hasFx), fx, NULL),
    FIELD("unset", PROTOBUF_C_TYPE_INT32, offsetof(TestMsg, hasUnset), unset, NULL),
    FIELD("noQuantifier", PROTOBUF_C_TYPE_INT32, 0, noQuantifier, NULL),
    FIELD("sub", PROTOBUF_C_TYPE_MESSAGE, 0, sub, &subDescriptor),
    FIELD("noSub", PROTOBUF_C_TYPE_MESSAGE, 0, noSub, &subDescriptor),
};
static const ProtobufCMessageDescriptor testDescriptor = {
    PROTOBUF_C__MESSAGE_DESCRIPTOR_MAGIC, "t.Test", "Test", "Test", "t", sizeof(TestMsg),
    sizeof(testFields) / sizeof(testFields[0]), testFields, NULL, 0, NULL, NULL, NULL, NULL, NULL};

static void recordShm(const SystemCmdShm *shm)
{
    record("shm status=%d sem=%d held=%d fd=%d map=%d size=%d", shm->status, shm->sem == (sem_t *)(shmBuffer + 8),
           shm->held, shm->fd, shm->map == shmBuffer + 16, shm->size);
}

static const Script plain = {0};

static void caseRegex(const Api *api)
{
    static const struct {
        const char *text, *pattern;
        unsigned int max;
    } inputs[] = {
        {"V1.1.7.0", "[0-9]{1,3}", 8},       {"1.2.3.4.5.6.7.8.9.10", "[0-9]{1,3}", 8},
        {"no digits", "[0-9]+", 4},          {"12\n34\n56", "^[0-9]+$", 5},
        {"a1b22c333", "([a-z])([0-9]+)", 9}, {"x", "(", 4},
        {"aaaa", "a", 2},                    {"T12 T3", "^T([0-9]+)", 5},
    };
    SystemCmdMatch matches[20];
    unsigned int i;
    unsigned int n;

    for (i = 0; i < sizeof(inputs) / sizeof(inputs[0]); i++) {
        memset(matches, 0x5a, sizeof(matches));
        n = api->regexMatch(inputs[i].text, inputs[i].pattern, matches, inputs[i].max);
        record("regex %u -> 0x%x", i, n);
        recordBytes("offsets", matches, sizeof(matches));
    }
}

static void caseVersion(const Api *api)
{
    static const char *const versions[] = {"V1.1.7.0", "1.1.7.0", "1.2.0.1", "2.0", "", "1.2.3.4.5.6.7.8.9", "v999.1"};
    unsigned int i;
    unsigned int j;

    for (i = 0; i < sizeof(versions) / sizeof(versions[0]); i++) {
        record("version [%s] -> %016llx", versions[i], (unsigned long long)api->versionToNumber(versions[i]));
        for (j = 0; j < sizeof(versions) / sizeof(versions[0]); j++)
            record("newer [%s] [%s] -> %d", versions[i], versions[j], api->versionNewer(versions[i], versions[j]));
    }
}

static void caseJson(const Api *api)
{
    struct json_object *root = json_tokener_parse("{\"boxID\":\"7\",\"result\":3,\"arr\":[1],\"n\":null}");
    static const struct {
        const char *key;
        int type;
    } asks[] = {{"boxID", json_type_string}, {"boxID", json_type_int}, {"result", json_type_int},
                {"arr", json_type_array},    {"n", json_type_null},    {"missing", json_type_int}};
    unsigned int i;

    for (i = 0; i < sizeof(asks) / sizeof(asks[0]); i++) {
        struct json_object *got = api->jsonGet(root, asks[i].key, asks[i].type);
        record("json [%s] %d -> %s", asks[i].key, asks[i].type,
               got == NULL ? "NULL" : got == json_object_object_get(root, asks[i].key) ? "member" : "other");
    }
    json_object_put(root);
}

static void runGetOutput(const Api *api, const char *cmd, int size, int noOut, char before)
{
    char guard[8 + 64 + 8];
    char ret;

    memset(guard, '#', sizeof(guard));
    guard[7] = before;
    ret = api->getOutput(cmd, noOut ? NULL : guard + 8, size);
    record("getOutput -> %d", ret);
    recordBytes("out", guard, sizeof(guard));
}

static void caseGetOutput(const Api *api)
{
    static const int ok[] = {1, 1, 1, 1, 1};
    static const int timeout[] = {1, 0};
    static const int failSelect[] = {-1};
    static const char *const lines[] = {"hello ", "world\n", "", NULL};
    static const char *const noNewline[] = {"abc", ""};
    static const char *const readFail[] = {"ab", NULL};
    static const char *const big[] = {"0123456789012345678901234567890123456789", "0123456789012345678901234567890",
                                      "xyz", ""};
    static const char *const empty[] = {""};
    const Script scripts[] = {
        {.selects = ok, .chunks = lines},     {.selects = ok, .chunks = noNewline}, {.selects = ok, .chunks = readFail},
        {.selects = timeout, .chunks = lines}, {.selects = failSelect, .chunks = lines},
        {.selects = ok, .chunks = big},       {.selects = ok, .chunks = empty},     {.popenFail = 1},
    };
    unsigned int i;

    for (i = 0; i < sizeof(scripts) / sizeof(scripts[0]); i++) {
        script = &scripts[i];
        selectIndex = chunkIndex = 0;
        runGetOutput(api, "echo hi", 64, 0, '#');
        selectIndex = chunkIndex = 0;
        runGetOutput(api, "echo hi", 64, 0, '\n');
    }
    script = &scripts[0];
    selectIndex = chunkIndex = 0;
    runGetOutput(api, "echo small", 8, 0, '#');
    runGetOutput(api, NULL, 64, 0, '#');
    runGetOutput(api, "x", 64, 1, '#');
    runGetOutput(api, "x", 0, 0, '#');
    script = &plain;
}

static void caseNetInfo(const Api *api)
{
    static const char *const up[] = {
        "[{\"ifname\":\"lo\",\"operstate\":\"UNKNOWN\",\"addr_info\":[{\"local\":\"127.0.0.1\"}]},"
        "{\"ifname\":\"eth0\",\"operstate\":\"UP\",\"addr_info\":[{\"local\":\"10.0.0.5\"},{\"local\":\"fe80::1\"}]}]",
        "10.0.0.1\n", "255.255.255.0\n", "1.1.1.1\n9.9.9.9\n"};
    static const char *const down[] = {
        "[{\"ifname\":\"eth0\",\"operstate\":\"DOWN\",\"addr_info\":[{\"local\":\"10.0.0.5\"}]}]"};
    static const char *const unknown[] = {
        "[{\"ifname\":\"eth0\",\"operstate\":\"UNKNOWN\",\"addr_info\":[]},"
        "{\"ifname\":\"eth0\",\"operstate\":\"UNKNOWN\",\"addr_info\":[{\"local\":\"10.1.1.1\"}]}]",
        "", "", ""};
    static const char *const bad[] = {"not json"};
    static const int always[] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    const Script scripts[] = {
        {.selects = always, .outputs = up},
        {.selects = always, .outputs = down},
        {.selects = always, .outputs = unknown},
        {.selects = always, .outputs = bad},
        {.popenFail = 1},
    };
    SystemCmdNetInfo info;
    unsigned int i;
    int ret;

    for (i = 0; i < sizeof(scripts) / sizeof(scripts[0]); i++) {
        script = &scripts[i];
        selectIndex = outputIndex = 0;
        memset(&info, 0, sizeof(info));
        ret = api->getNetInfo(&info);
        record("netinfo -> %d [%s] [%s] [%s] [%s]", ret, info.ip, info.gateway, info.mask, info.dns);
    }
    script = &plain;
}

static void caseShm(const Api *api)
{
    const Script scripts[] = {
        {.shmFd = FAKE_SHM_FD},
        {.semFail = 1, .shmFd = FAKE_SHM_FD},
        {.shmFd = -1},
        {.shmFd = FAKE_SHM_FD, .truncRet = -1},
        {.shmFd = FAKE_SHM_FD, .mmapFail = 1},
        {.shmFd = FAKE_SHM_FD, .statSize = 24},
        {.shmFd = FAKE_SHM_FD, .statSize = 24, .mmapFail = 1},
        {.shmFd = -1, .statSize = 24},
    };
    unsigned char data[40];
    unsigned char out[48];
    SystemCmdShm shm;
    unsigned int i;
    int create;

    for (i = 0; i < sizeof(data); i++)
        data[i] = (unsigned char)(i * 7 + 1);
    for (i = 0; i < sizeof(scripts) / sizeof(scripts[0]); i++) {
        script = &scripts[i];
        create = i < 5;
        memset(&shm, 0xa5, sizeof(shm));
        memset(shmBuffer, 0xee, sizeof(shmBuffer));
        shm = api->shmOpen("/t_sem", "/t_shm", 32, create);
        record("open %u", i);
        recordShm(&shm);
        record("write 40 -> %d", api->shmWrite(&shm, data, 40));
        recordBytes("map", shmBuffer + 16, 48);
        record("write 9 -> %d", api->shmWrite(&shm, data, 9));
        recordBytes("map", shmBuffer + 16, 48);
        memset(out, 0x33, sizeof(out));
        record("read 5 -> %d", api->shmRead(&shm, out, 5));
        recordBytes("out", out, sizeof(out));
        memset(out, 0x33, sizeof(out));
        record("read 40 -> %d", api->shmRead(&shm, out, 40));
        recordBytes("out", out, sizeof(out));
        record("release -> %d", api->shmRelease(&shm));
        shm.held = 1;
        record("release held -> %d", api->shmRelease(&shm));
        recordShm(&shm);
        shm.held = 1;
        record("close -> %d", api->shmClose(&shm));
        recordShm(&shm);
        record("close again -> %d", api->shmClose(&shm));
    }
    script = &plain;
}

static void caseEncrypted(const Api *api)
{
    static const char plain32[] = "{\"key\":\"value\",\"n\":12345678}..";
    unsigned char *got;

    writeEncrypted("enc32.txt", (const unsigned char *)plain32, 32);
    writeFile("short.txt", "QUJD", 4);
    writeFile("empty.txt", "", 0);
    got = api->readEncryptedFile(path("enc32.txt"));
    recordBytes("plain", got, got != NULL ? 32 : 0);
    free(got);
    got = api->readEncryptedFile(path("short.txt"));
    recordBytes("plain", got, got != NULL ? 3 : 0);
    free(got);
    got = api->readEncryptedFile(path("empty.txt"));
    record("empty -> %s", got == NULL ? "NULL" : "buffer");
    free(got);
    got = api->readEncryptedFile(path("missing.txt"));
    record("missing -> %s", got == NULL ? "NULL" : "buffer");
    got = api->decodeDecrypt("QUJD", 0);
    record("decode 0 -> %s", got == NULL ? "NULL" : "buffer");
    got = api->decodeDecrypt("QUJDREVGR0hJSktMTU5PUA==", 24);
    recordBytes("decode", got, got != NULL ? 16 : 0);
    free(got);
}

static void caseImage(const Api *api)
{
    static const char *const stages[] = {"create_write_struct", "create_info_struct", "init_io", "write_info",
                                         "write_image", "write_end"};
    Script fail = {0};
    unsigned int i;

    writeJpeg("in.jpg", 8, 5, 90);
    writeJpeg("wide.jpg", 37, 3, 50);
    writeFile("bad.jpg", "not a jpeg at all", 17);
    script = &plain;
    record("jpg2png -> %d", api->jpgToPng(path("in.jpg"), path("out.png"), 1));
    recordFile("out.png");
    record("jpg2png half -> %d", api->jpgToPng(path("in.jpg"), path("out.png"), 2));
    recordFile("out.png");
    record("jpg2png wide -> %d", api->jpgToPng(path("wide.jpg"), path("out.png"), 1));
    recordFile("out.png");
    record("jpg2png bad -> %d", api->jpgToPng(path("bad.jpg"), path("out.png"), 1));
    recordFile("out.png");
    record("jpg2png missing -> %d", api->jpgToPng(path("none.jpg"), path("out.png"), 1));
    record("jpg2png nodir -> %d", api->jpgToPng(path("in.jpg"), path("nodir/out.png"), 1));
    for (i = 0; i < sizeof(stages) / sizeof(stages[0]); i++) {
        fail.pngFail = stages[i];
        script = &fail;
        record("jpg2png fail %s -> %d", stages[i], api->jpgToPng(path("in.jpg"), path("out.png"), 1));
        recordFile("out.png");
    }
    script = &plain;
}

static void caseRestart(const Api *api)
{
    static const Script removeFails = {.removeRet = -1};

    script = &plain;
    api->restartApp();
    script = &removeFails;
    api->restartApp();
    script = &plain;
    api->restartDisplay();
}

static void caseFields(const Api *api)
{
    SubMsg sub = {{&subDescriptor, 0, NULL}, 1, 42};
    TestMsg msg;
    ProtobufCMessage bare = {NULL, 0, NULL};
    static unsigned char blob[5] = {1, 2, 3, 4, 5};

    memset(&msg, 0, sizeof(msg));
    msg.base.descriptor = &testDescriptor;
    msg.hasI32 = msg.hasS32 = msg.hasI64 = msg.hasU32 = msg.hasU64 = msg.hasF = msg.hasD = 1;
    msg.hasB = msg.hasE = msg.hasE2 = msg.hasStr = msg.hasNull = msg.hasBytes = msg.hasFx = 1;
    msg.hasUnset = 0x100;
    msg.i32 = -7;
    msg.s32 = 9;
    msg.i64 = -1234567890123LL;
    msg.u32 = 4000000000U;
    msg.u64 = 18000000000000000000ULL;
    msg.f = 1.5f;
    msg.d = -2.25;
    msg.b = 1;
    msg.e = COLOR_BLUE;
    msg.e2 = 9;
    msg.str = "text";
    msg.bytes.len = sizeof(blob);
    msg.bytes.data = blob;
    msg.fx = 3;
    msg.noQuantifier = 5;
    msg.sub = &sub;
    record("fields -> %zu", api->countFields(&msg.base));
    msg.b = 0;
    msg.hasI32 = 0;
    record("fields -> %zu", api->countFields(&msg.base));
    record("fields bare -> %zu", api->countFields(&bare));
    record("fields NULL -> %zu", api->countFields(NULL));
}

static const struct {
    const char *name;
    void (*run)(const Api *api);
} cases[] = {
    {"regex", caseRegex},   {"version", caseVersion},     {"json", caseJson},   {"getOutput", caseGetOutput},
    {"netinfo", caseNetInfo}, {"shm", caseShm},           {"encrypted", caseEncrypted}, {"image", caseImage},
    {"restart", caseRestart}, {"fields", caseFields},
};

__attribute__((constructor)) static void replay(void)
{
    static char stockTrace[sizeof(trace)];
    size_t i, n = sizeof(cases) / sizeof(cases[0]);
    int mismatches = 0;
    int same;

    dir = getenv("SYSTEMCMD_DIFF_DIR");
    if (dir == NULL) {
        fprintf(stderr, "SYSTEMCMD_DIFF_DIR unset\n");
        _exit(2);
    }
    strcpy((char *)0x45bd38, "/userdata/tb_info.json");
    strcpy((char *)0x45c038, "/userdata/user_info.json");
    strcpy((char *)0x45d338, "/tmp/creality/monitor_execute_run");
    script = &plain;
    for (i = 0; i < n; i++) {
        trace[0] = '\0';
        cases[i].run(&stockApi);
        memcpy(stockTrace, trace, sizeof(trace));
        trace[0] = '\0';
        cases[i].run(&ourApi);
        same = strcmp(stockTrace, trace) == 0;
        mismatches += !same;
        printf("%s %s\n--- stock\n%s--- ours\n%s", same ? "OK" : "MISMATCH", cases[i].name, stockTrace, trace);
    }
    printf("TOTAL %zu MISMATCH %d\n", n, mismatches);
    fflush(stdout);
    _exit(mismatches == 0 ? 0 : 1);
}
