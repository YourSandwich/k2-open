/* Small helpers for all other files: shell commands, regular expressions, JSON, shared memory, images, encrypted files,
 * versions, restarts. master-server 1.1.8.0's SystemCmd/SystemCmd.c (0x1a6cb8-0x1a9218), 1:1 reference, built -Os and
 * fortified as stock; the fixed key comes from the stock file at build time (gen_keys.py). GPLv3. */
#include "SystemCmd.h"

#include <dirent.h>
#include <fcntl.h>
#include <regex.h>
#include <setjmp.h>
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
#include "Main.h"
#include "SystemCmdKeys.h"
#include "base64.h"
#include "logc.h"

#define SYSTEMCMD_POPEN_TIMEOUT 1800
#define SYSTEMCMD_IMAGE_BYTES (7680 * 4320 * 4)

typedef struct {
    int width;
    int height;
    int bitDepth;
    int reserved;
    int valid;
    int colorType;
    unsigned char *data;
} SystemCmdImage;

typedef struct {
    struct jpeg_error_mgr pub;
    jmp_buf jump;
} SystemCmdJpegError;

static int SystemCmdAesEncrypt(const unsigned char *in, unsigned char *out, unsigned int len)
{
    unsigned char key[16];
    unsigned char iv[16];
    AES_KEY aes;

    if (len % 16 != 0) {
        puts("length is not a multiple of 16 bytes");
        return 0;
    }
    memcpy(key, SYSTEMCMD_AES_KEY, sizeof(key));
    memcpy(iv, SYSTEMCMD_AES_IV, sizeof(iv));
    AES_set_encrypt_key(key, 128, &aes);
    AES_cbc_encrypt(in, out, len, &aes, iv, AES_ENCRYPT);
    return 1;
}

static int SystemCmdAesDecrypt(const unsigned char *in, unsigned char *out, unsigned int len)
{
    unsigned char key[16];
    unsigned char iv[16];
    AES_KEY aes;

    if (len % 16 != 0) {
        puts("length is not a multiple of 16 bytes");
        return 0;
    }
    memcpy(key, SYSTEMCMD_AES_KEY, sizeof(key));
    memcpy(iv, SYSTEMCMD_AES_IV, sizeof(iv));
    AES_set_decrypt_key(key, 128, &aes);
    AES_cbc_encrypt(in, out, len, &aes, iv, AES_DECRYPT);
    return 1;
}

struct timespec SystemCmdGetClock(void)
{
    struct timespec now;

    clock_gettime(CLOCK_MONOTONIC_RAW, &now);
    return now;
}

char *SystemCmdEncryptEncode(const char *text, int len)
{
    unsigned char *encrypted;
    char *encoded;
    unsigned int size;

    if (len <= 0)
        return NULL;
    size = len;
    if (len % 16 != 0)
        size = 16 - len % 16 + len;
    encrypted = malloc(size);
    memset(encrypted, 0, size);
    if (SystemCmdAesEncrypt((const unsigned char *)text, encrypted, size) == 0)
        puts("encrypt error!");
    encoded = malloc(size * 8);
    memset(encoded, 0, size * 8);
    Base64_encode(encoded, size * 8, encrypted, size);
    free(encrypted);
    return encoded;
}

unsigned char *SystemCmdDecodeDecrypt(const char *text, int len)
{
    unsigned char *decoded;
    unsigned char *plain;
    unsigned int size;

    if (len < 1)
        return NULL;
    decoded = malloc(len);
    memset(decoded, 0, len);
    size = Base64_decode(decoded, len, text, len);
    plain = malloc(size);
    memset(plain, 0, size);
    if (SystemCmdAesDecrypt(decoded, plain, size) == 0)
        puts("decrypt error!");
    free(decoded);
    return plain;
}

int SystemCmdWriteEncryptedFile(const char *path, const char *text, int len)
{
    char *encoded = SystemCmdEncryptEncode(text, len);

    if (encoded == NULL)
        return -1;
    FileManagerWriteFile(path, encoded, strlen(encoded));
    free(encoded);
    return 0;
}

unsigned char *SystemCmdReadEncryptedFile(const char *path)
{
    unsigned char *plain;
    char *text;
    int size;

    if (access(path, F_OK) != 0) {
        logcImpl(1, "SystemCmd/SystemCmd.c:226", "file no exists[%s] !\n", path);
        return NULL;
    }
    size = FileManagerGetFileSize(path) + 10;
    text = malloc(size);
    memset(text, 0, size);
    FileManagerReadFile(path, text, size);
    plain = SystemCmdDecodeDecrypt(text, strlen(text));
    free(text);
    return plain;
}

int SystemCmdRegexMatch(const char *text, const char *pattern, SystemCmdMatch *matches, unsigned int max)
{
    regmatch_t groups[100];
    regex_t re;
    int base = 0;
    int count = 0;
    size_t size;
    int ret;
    int i;

    ret = regcomp(&re, pattern, REG_EXTENDED | REG_NEWLINE);
    if (ret != 0) {
        size = regerror(ret, &re, NULL, 0);
        char message[size + 1];
        memset(message, 0, size + 1);
        regerror(ret, &re, message, size);
        regfree(&re);
        return -1;
    }
    for (;;) {
        if (regexec(&re, text, 100, groups, 0) != 0)
            break;
        for (i = 0; i < 100 && groups[i].rm_so != -1; i++) {
            matches[count].start = base + groups[i].rm_so;
            matches[count].end = base + groups[i].rm_eo;
            count++;
            if ((unsigned int)count >= max)
                goto done;
        }
        if (groups[0].rm_so != -1) {
            base += groups[0].rm_eo;
            text += groups[0].rm_eo;
        }
    }
done:
    regfree(&re);
    return count;
}

void SystemCmdCopyMatch(const char *text, const SystemCmdMatch *matches, int index, char *out, size_t size)
{
    int start = matches[index].start;
    size_t len;

    if (start == -1) {
        strcpy(out, "");
        return;
    }
    len = matches[index].end - start;
    if (len < size) {
        strncpy(out, text + start, len);
        out[len] = '\0';
    } else {
        strncpy(out, text + start, size - 1);
        out[size - 1] = '\0';
    }
}

bool SystemCmdEndsWith(const char *text, const char *end)
{
    size_t textLen;
    size_t endLen;

    if (text == NULL || end == NULL)
        return false;
    textLen = strlen(text);
    endLen = strlen(end);
    if (textLen < endLen)
        return false;
    return strncmp(text + textLen - endLen, end, endLen) == 0;
}

void SystemCmdLogMatches(const char *text, const SystemCmdMatch *matches, int count)
{
    int i;

    if (count == 0)
        return;
    logcImpl(1, "SystemCmd/SystemCmd.c:358", "Match results:\n");
    for (i = 0; i < count; i++) {
        if (matches[i].start != -1) {
            int start = matches[i].start;
            int end = matches[i].end;
            int len = end - start;
            char matched[len + 1];
            strncpy(matched, text + start, len);
            matched[len] = '\0';
            logcImpl(1, "SystemCmd/SystemCmd.c:369", "Match %d: start = %d, end = %d, matched string = '%s'\n", i + 1,
                     start, end, matched);
        }
    }
}

int SystemCmdGetLastFileNumber(const char *dir)
{
    int numbers[100];
    unsigned int count = 0;
    struct dirent *entry;
    DIR *handle = opendir(dir);

    if (handle == NULL)
        return -1;
    while ((entry = readdir(handle)) != NULL) {
        char path[512];
        struct stat info;
        SystemCmdMatch matches[2];
        char digits[10];

        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        snprintf(path, sizeof(path), "%s/%s", dir, entry->d_name);
        if (stat(path, &info) != 0 || !S_ISREG(info.st_mode))
            continue;
        if (SystemCmdRegexMatch(entry->d_name, "([0-9]+)\\.jpg$", matches, 2) <= 0)
            continue;
        SystemCmdCopyMatch(entry->d_name, matches, 1, digits, sizeof(digits));
        int number = atoi(digits);
        if (count < 100) {
            numbers[count++] = number;
        } else {
            closedir(handle);
            return -1;
        }
    }
    closedir(handle);
    if (count == 0)
        return -1;
    int last = 0;
    for (unsigned int i = 0; i < count; i++) {
        if (numbers[i] > last)
            last = numbers[i];
    }
    return last;
}

void SystemCmdReverseText(char *text)
{
    int len = strlen(text);
    int i;

    for (i = 0; i < len / 2; i++) {
        char letter = text[i];
        text[i] = text[len - 1 - i];
        text[len - 1 - i] = letter;
    }
}

/* The output of a shell command, cut at size; timeout is in s, for each wait. */
bool SystemCmdGetOutputTimeout(const char *cmd, char *out, int size, int timeout)
{
    char buf[256];
    fd_set fds;
    size_t end;
    ssize_t n;
    int len = 0;
    int left;
    FILE *fp;
    int fd;
    int ret;

    if (cmd == NULL || out == NULL || size <= 0 || timeout < 0) {
        logcImpl(2, "SystemCmd/SystemCmd.c:460", "Popen parameter exception\n");
        return false;
    }
    fp = popen(cmd, "r");
    if (fp == NULL) {
        logcImpl(2, "SystemCmd/SystemCmd.c:466", "Popen fail\n");
        return false;
    }
    fd = fileno(fp);
    out[0] = '\0';
    while (1) {
        struct timeval tv;

        FD_ZERO(&fds);
        FD_SET(fd, &fds);
        tv.tv_sec = timeout;
        tv.tv_usec = 0;
        ret = select(fd + 1, &fds, NULL, NULL, &tv);
        if (ret <= 0) {
            logcImpl(2, "SystemCmd/SystemCmd.c:482", "Popen timeout\n");
            break;
        }
        n = read(fd, buf, sizeof(buf) - 1);
        if (n <= 0) {
            if (n != 0)
                logcImpl(2, "SystemCmd/SystemCmd.c:488", "Popen read fail\n");
            break;
        }
        buf[n] = '\0';
        left = size - len - 1;
        if (left <= 0) {
            logcImpl(2, "SystemCmd/SystemCmd.c:495", "Popen space overflow\n");
            break;
        }
        strncat(out, buf, left);
        len += n;
    }
    pclose(fp);
    end = strlen(out);
    /* Stock's trim, kept: an empty output reads, and may clear, the byte before out. */
    if (out[end - 1] == '\n')
        out[end - 1] = '\0';
    return true;
}

bool SystemCmdGetOutput(const char *cmd, char *out, int size)
{
    return SystemCmdGetOutputTimeout(cmd, out, size, SYSTEMCMD_POPEN_TIMEOUT);
}

bool SystemCmdGetFileMd5(const char *path, char *md5)
{
    char cmd[300];
    char output[1024];
    char *space;
    bool ret;

    memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "md5sum '%s'", path);
    memset(output, 0, sizeof(output));
    ret = SystemCmdGetOutput(cmd, output, sizeof(output));
    if (ret) {
        space = strchr(output, ' ');
        if (space != NULL)
            *space = '\0';
        strcat(md5, output);
    }
    return ret;
}

bool SystemCmdGetNetInfo(SystemCmdNetInfo *info)
{
    char text[10240];
    char line[1024];
    struct json_object *root;
    bool found = false;

    memset(text, 0, sizeof(text));
    if (!SystemCmdGetOutput("ip -j address", text, sizeof(text))) {
        logcImpl(2, "SystemCmd/SystemCmd.c:554", "get system ip addr fail !!\n");
        return false;
    }
    root = json_tokener_parse(text);
    if (root == NULL) {
        logcImpl(2, "SystemCmd/SystemCmd.c:561", "get ip info obj fail, buff = %s\n", text);
        return false;
    }
    for (int i = 0; (size_t)i < json_object_array_length(root); i++) {
        struct json_object *iface = json_object_array_get_idx(root, i);
        struct json_object *name = json_object_object_get(iface, "ifname");
        if (strstr(json_object_get_string(name), "eth0") != NULL) {
            struct json_object *state = json_object_object_get(iface, "operstate");
            if (strstr(json_object_get_string(state), "UP") == NULL &&
                strstr(json_object_get_string(state), "UNKNOWN") == NULL)
                break;
            struct json_object *addrs = json_object_object_get(iface, "addr_info");
            if (addrs != NULL && json_object_is_type(addrs, json_type_array) && json_object_array_length(addrs) != 0) {
                struct json_object *addr = json_object_array_get_idx(addrs, 0);
                struct json_object *local = json_object_object_get(addr, "local");
                strcat(info->ip, json_object_get_string(local));
                found = true;
            }
        }
    }
    json_object_put(root);
    if (found) {
        memset(line, 0, sizeof(line));
        if (!SystemCmdGetOutput("ip route | grep \"default via.*eth0\" | awk '{print $3}'", line, sizeof(line)))
            logcImpl(2, "SystemCmd/SystemCmd.c:601", "get info fail !!\n");
        strcat(info->gateway, line);
        memset(line, 0, sizeof(line));
        if (!SystemCmdGetOutput("ifconfig eth0 | grep Mask | cut -d ':' -f 4", line, sizeof(line)))
            logcImpl(2, "SystemCmd/SystemCmd.c:607", "get info fail !!\n");
        strcat(info->mask, line);
        memset(line, 0, sizeof(line));
        if (!SystemCmdGetOutput("cat /etc/resolv.conf | grep nameserver | awk '{print $2}'", line, sizeof(line)))
            logcImpl(2, "SystemCmd/SystemCmd.c:613", "get info fail !!\n");
        strcat(info->dns, line);
    }
    return found;
}

struct json_object *SystemCmdJsonGet(struct json_object *obj, const char *key, int type)
{
    struct json_object *value = json_object_object_get(obj, key);

    if (value == NULL || !json_object_is_type(value, type))
        return NULL;
    return value;
}

int SystemCmdJsonRead(struct json_object *obj, const char *key, int type, void *out, size_t size)
{
    struct json_object *value = NULL;
    const char *text;
    size_t len;

    if (obj == NULL || key == NULL || out == NULL)
        return -1;
    if (!json_object_object_get_ex(obj, key, &value))
        return -2;
    if ((int)json_object_get_type(value) != type)
        return -2;
    switch (type) {
    case json_type_int:
        *(int *)out = json_object_get_int(value);
        return 0;
    case json_type_double:
        *(double *)out = json_object_get_double(value);
        return 0;
    case json_type_boolean:
        *(bool *)out = json_object_get_boolean(value);
        return 0;
    case json_type_string:
        text = json_object_get_string(value);
        len = json_object_get_string_len(value);
        if (size == 0)
            return -1;
        if (len > size - 1)
            len = size - 1;
        memcpy(out, text, len);
        ((char *)out)[len] = '\0';
        return 0;
    default:
        return -2;
    }
}

void SystemCmdFormatTime(time_t seconds, char *text, size_t size)
{
    strftime(text, size, "%Y-%m-%d %H:%M:%S", localtime(&seconds));
}

SystemCmdShm SystemCmdShmOpen(const char *semName, const char *shmName, size_t size, char create)
{
    SystemCmdShm shm;
    struct stat st;
    int status;
    sem_t *sem;
    int fd = -1;
    void *map;

    if (create)
        sem = sem_open(semName, O_CREAT, 0777, 1);
    else
        sem = sem_open(semName, 0);
    if (sem == SEM_FAILED) {
        status = 2;
        logcImpl(3, "SystemCmd/SystemCmd.c:724", "sem_open failed\n");
        goto unlink;
    }
    if (create)
        fd = shm_open(shmName, O_CREAT | O_RDWR, 0777);
    else
        fd = shm_open(shmName, O_RDWR, 0);
    if (fd < 0) {
        status = 3;
        logcImpl(3, "SystemCmd/SystemCmd.c:733", "fail to shm_open\n");
        goto unlink;
    }
    if (create) {
        if (ftruncate(fd, size) == -1) {
            status = 4;
            logcImpl(3, "SystemCmd/SystemCmd.c:741", "ftruncate shm_fd failed\n");
            goto unlink;
        }
    } else {
        fstat(fd, &st);
        size = st.st_size;
    }
    map = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (map == NULL) {
        status = 5;
        logcImpl(3, "SystemCmd/SystemCmd.c:755", "fail to mmap\n");
        goto unlink;
    }
    shm.held = 0;
    shm.status = 1;
    shm.sem = sem;
    shm.fd = fd;
    shm.map = map;
    shm.size = size;
    return shm;
unlink:
    if (sem != SEM_FAILED)
        sem_unlink(semName);
    if (fd > 0)
        shm_unlink(shmName);
    shm.status = status;
    shm.sem = sem;
    shm.held = 0;
    shm.fd = fd;
    shm.map = NULL;
    shm.size = size;
    return shm;
}

int SystemCmdShmClose(SystemCmdShm *shm)
{
    if (shm->status != 1) {
        logcImpl(2, "SystemCmd/SystemCmd.c:780", "shm no read\n");
        return -1;
    }
    if (shm->held)
        sem_post(shm->sem);
    if (shm->sem != NULL)
        sem_close(shm->sem);
    if (shm->fd > 0)
        close(shm->fd);
    if (shm->map != NULL)
        munmap(shm->map, shm->size);
    shm->status = 0;
    shm->sem = NULL;
    shm->held = 0;
    shm->fd = -1;
    shm->map = NULL;
    shm->size = 0;
    return 0;
}

int SystemCmdShmWrite(SystemCmdShm *shm, const void *src, int n)
{
    if (shm->status != 1) {
        logcImpl(2, "SystemCmd/SystemCmd.c:811", "shm no read\n");
        return -1;
    }
    sem_wait(shm->sem);
    shm->held = 1;
    memset(shm->map, 0, shm->size);
    memcpy(shm->map, src, n < shm->size ? n : shm->size);
    msync(shm->map, shm->size, MS_SYNC);
    sem_post(shm->sem);
    shm->held = 0;
    return 0;
}

int SystemCmdShmRead(SystemCmdShm *shm, void *dst, int n)
{
    if (shm->status != 1) {
        logcImpl(2, "SystemCmd/SystemCmd.c:840", "shm no read\n");
        return -1;
    }
    sem_wait(shm->sem);
    shm->held = 1;
    memcpy(dst, shm->map, n < shm->size ? n : shm->size);
    sem_post(shm->sem);
    shm->held = 0;
    return 0;
}

int SystemCmdShmRelease(SystemCmdShm *shm)
{
    if (shm->status != 1) {
        logcImpl(2, "SystemCmd/SystemCmd.c:865", "shm no read\n");
        return -1;
    }
    if (shm->held) {
        sem_post(shm->sem);
        shm->held = 0;
    }
    return 0;
}

/* What the factory's label shows, under Chinese names: serial numbers, MAC, model, the three versions. */
int SystemCmdWriteDeviceInfo(const char *path)
{
    const char *productionSn = "";
    const char *deviceSn = "";
    const char *deviceMac = "";
    const char *modelStr = "";
    const char *sysVersion = "";
    const char *hwVersion = "";
    const char *structureVersion = "";
    struct json_object *value;
    int ret;

    if (path == NULL)
        return -1;
    struct json_object *production = json_object_from_file(FileManagerGetMachineProductionInfoPath());
    if (production != NULL) {
        value = SystemCmdJsonGet(production, "productionSn", json_type_string);
        if (value != NULL)
            productionSn = json_object_get_string(value);
    } else {
        logcImpl(2, "SystemCmd/SystemCmd.c:893", "no production info\n");
    }
    struct json_object *config = json_object_from_file(FileManagerGetSystemConfigPath());
    if (config != NULL) {
        struct json_object *device = SystemCmdJsonGet(config, "device_info", json_type_object);
        if (device != NULL) {
            value = SystemCmdJsonGet(device, "device_sn", json_type_string);
            if (value != NULL)
                deviceSn = json_object_get_string(value);
            value = SystemCmdJsonGet(device, "device_mac", json_type_string);
            if (value != NULL)
                deviceMac = json_object_get_string(value);
            value = SystemCmdJsonGet(device, "model_str", json_type_string);
            if (value != NULL)
                modelStr = json_object_get_string(value);
        }
    } else {
        logcImpl(2, "SystemCmd/SystemCmd.c:911", "no system config\n");
    }
    struct json_object *version = json_object_from_file(FileManagerGetSystemVersionPath());
    if (version != NULL) {
        value = SystemCmdJsonGet(version, "sys_version", json_type_string);
        if (value != NULL)
            sysVersion = json_object_get_string(value);
        value = SystemCmdJsonGet(version, "hw_version", json_type_string);
        if (value != NULL)
            hwVersion = json_object_get_string(value);
        value = SystemCmdJsonGet(version, "st_version", json_type_string);
        if (value != NULL)
            structureVersion = json_object_get_string(value);
    } else {
        logcImpl(2, "SystemCmd/SystemCmd.c:926", "no version config\n");
    }
    struct json_object *info = json_object_new_object();
    json_object_object_add(info, "整机SN", json_object_new_string(productionSn));
    json_object_object_add(info, "DN", json_object_new_string(deviceSn));
    json_object_object_add(info, "MAC", json_object_new_string(deviceMac));
    json_object_object_add(info, "机型", json_object_new_string(modelStr));
    json_object_object_add(info, "固件版本", json_object_new_string(sysVersion));
    json_object_object_add(info, "硬件版本", json_object_new_string(hwVersion));
    json_object_object_add(info, "结构版本", json_object_new_string(structureVersion));
    ret = json_object_to_file_ext(path, info, JSON_C_TO_STRING_PRETTY);
    if (production != NULL)
        json_object_put(production);
    if (config != NULL)
        json_object_put(config);
    if (version != NULL)
        json_object_put(version);
    if (info != NULL)
        json_object_put(info);
    return ret;
}

void SystemCmdRemoveLogArchives(void)
{
    char cmd[4096];

    memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "rm -rf %s*.7z && sync", FileManagerGetLogPath());
    system(cmd);
    memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "rm -rf %s*.tar.gz && sync", FileManagerGetLogPath());
    system(cmd);
}

void SystemCmdJpegErrorExit(j_common_ptr cinfo)
{
    longjmp(((SystemCmdJpegError *)cinfo->err)->jump, 1);
}

static int LoadJPG(const char *path, SystemCmdImage *image, int scale)
{
    struct jpeg_decompress_struct cinfo;
    SystemCmdJpegError jerr;
    JSAMPARRAY row;
    int pixel;
    int x;
    FILE *fp;

    fp = fopen(path, "rb");
    if (fp == NULL) {
        logcImpl(3, "SystemCmd/SystemCmd.c:992", "can't open %s\n", path);
        return -1;
    }
    cinfo.err = jpeg_std_error(&jerr.pub);
    jerr.pub.error_exit = SystemCmdJpegErrorExit;
    jpeg_create_decompress(&cinfo);
    jpeg_stdio_src(&cinfo, fp);
    if (setjmp(jerr.jump)) {
        logcImpl(2, "SystemCmd/SystemCmd.c:1006", "invalid jpeg file");
        jpeg_destroy_decompress(&cinfo);
        fclose(fp);
        return -1;
    }
    jpeg_read_header(&cinfo, TRUE);
    cinfo.scale_num = 1;
    cinfo.scale_denom = scale;
    jpeg_start_decompress(&cinfo);
    image->width = cinfo.output_width;
    image->height = cinfo.output_height;
    image->bitDepth = 8;
    image->valid = 1;
    image->colorType = PNG_COLOR_TYPE_RGB_ALPHA;
    row = (*cinfo.mem->alloc_sarray)((j_common_ptr)&cinfo, JPOOL_IMAGE,
                                     cinfo.output_width * cinfo.output_components, 1);
    pixel = 0;
    while (cinfo.output_scanline < cinfo.output_height) {
        jpeg_read_scanlines(&cinfo, row, 1);
        for (x = 0; (JDIMENSION)x < cinfo.output_width; x++) {
            image->data[pixel * 4] = row[0][x * 3];
            image->data[pixel * 4 + 1] = row[0][x * 3 + 1];
            image->data[pixel * 4 + 2] = row[0][x * 3 + 2];
            image->data[pixel * 4 + 3] = 0xff;
            pixel++;
        }
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    fclose(fp);
    return 0;
}

static int PutPNG(const char *path, SystemCmdImage *image)
{
    FILE *fp;
    png_structp png;
    png_infop info;
    int rowBytes;
    png_bytep *rows;
    int y;
    int x;
    int pixel;

    fp = fopen(path, "wb");
    if (fp == NULL) {
        logcImpl(3, "SystemCmd/SystemCmd.c:1072", "can't open %s\n", path);
        return -1;
    }
    rowBytes = image->width * 4;
    png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (png == NULL) {
        logcImpl(3, "SystemCmd/SystemCmd.c:1079", "png_create_write_struct failed\n");
        return -1;
    }
    info = png_create_info_struct(png);
    if (info == NULL) {
        logcImpl(3, "SystemCmd/SystemCmd.c:1085", "png_create_info_struct failed\n");
        return -1;
    }
    if (setjmp(png_jmpbuf(png))) {
        logcImpl(3, "SystemCmd/SystemCmd.c:1090", "write error on init io\n");
        return -1;
    }
    png_init_io(png, fp);
    if (setjmp(png_jmpbuf(png))) {
        logcImpl(3, "SystemCmd/SystemCmd.c:1096", "write error on write header\n");
        return -1;
    }
    png_set_IHDR(png, info, image->width, image->height, image->bitDepth, image->colorType, PNG_INTERLACE_NONE,
                 PNG_COMPRESSION_TYPE_BASE, PNG_FILTER_TYPE_BASE);
    png_write_info(png, info);
    if (setjmp(png_jmpbuf(png))) {
        logcImpl(3, "SystemCmd/SystemCmd.c:1104", "write error on writing bytes\n");
        return -1;
    }
    if (image->valid == 1) {
        rows = malloc(sizeof(png_bytep) * image->height);
        pixel = 0;
        for (y = 0; y < image->height; y++) {
            rows[y] = malloc(rowBytes);
            for (x = 0; x < rowBytes; x += 4) {
                rows[y][x] = image->data[pixel * 4];
                rows[y][x + 1] = image->data[pixel * 4 + 1];
                rows[y][x + 2] = image->data[pixel * 4 + 2];
                rows[y][x + 3] = image->data[pixel * 4 + 3];
                pixel++;
            }
        }
        png_write_image(png, rows);
        if (setjmp(png_jmpbuf(png))) {
            logcImpl(3, "SystemCmd/SystemCmd.c:1127", "write error on write end\n");
            return -1;
        }
        png_write_end(png, NULL);
        for (y = 0; y < image->height; y++)
            free(rows[y]);
        free(rows);
    }
    png_destroy_write_struct(&png, &info);
    fclose(fp);
    return 0;
}

int SystemCmdJpgToPng(const char *jpgPath, const char *pngPath, int scale)
{
    SystemCmdImage image = {0};

    image.data = malloc(SYSTEMCMD_IMAGE_BYTES);
    if (image.data == NULL) {
        logcImpl(3, "SystemCmd/SystemCmd.c:1156", " malloc error!\n");
        return -1;
    }
    if (LoadJPG(jpgPath, &image, scale) < 0) {
        logcImpl(3, "SystemCmd/SystemCmd.c:1162", " LoadJPG error!\n");
        free(image.data);
        return -1;
    }
    if (PutPNG(pngPath, &image) < 0) {
        logcImpl(3, "SystemCmd/SystemCmd.c:1169", " PutPNG error!\n");
        free(image.data);
        return -1;
    }
    free(image.data);
    return 0;
}

uint64_t SystemCmdVersionToNumber(const char *version)
{
    uint64_t parts[8] = {0};
    SystemCmdMatch matches[8] = {0};
    uint64_t value = 0;
    int count;
    int len;
    int i;

    count = SystemCmdRegexMatch(version, "[0-9]{1,3}", matches, 8);
    for (i = 0; i < count; i++) {
        len = matches[i].end - matches[i].start;
        char digits[len + 1];
        memset(digits, 0, len + 1);
        memcpy(digits, version + matches[i].start, len);
        parts[i] = atoi(digits);
    }
    for (i = 0; i < count; i++)
        value += parts[i] << (56 - 8 * i);
    return value;
}

int SystemCmdVersionNewer(const char *current, const char *next)
{
    uint64_t nextValue = SystemCmdVersionToNumber(next);
    uint64_t currentValue = SystemCmdVersionToNumber(current);

    return nextValue > currentValue;
}

bool SystemCmdFileContains(const char *path, const char *text)
{
    bool found = false;

    if (access(path, F_OK) == 0) {
        int size = FileManagerGetFileSize(path) + 10;
        char *content = malloc(size);
        memset(content, 0, size);
        FileManagerReadFile(path, content, size);
        found = strstr(content, text) != NULL;
        free(content);
    }
    return found;
}

/* The newest file first. */
static int CompareFileTime(const void *a, const void *b)
{
    struct stat statA;
    struct stat statB;

    stat(*(const char *const *)a, &statA);
    stat(*(const char *const *)b, &statB);
    return statB.st_mtime - statA.st_mtime;
}

void SystemCmdKeepNewestJpg(const char *dir, int count)
{
    char **files = NULL;
    int total = 0;
    int i;
    struct dirent *entry;
    DIR *handle = opendir(dir);

    if (handle == NULL) {
        perror("opendir");
        return;
    }
    while ((entry = readdir(handle)) != NULL) {
        if (entry->d_type == DT_REG && strstr(entry->d_name, ".jpg") != NULL) {
            total++;
            files = realloc(files, total * sizeof(char *));
            files[total - 1] = malloc(512);
            snprintf(files[total - 1], 512, "%s/%s", dir, entry->d_name);
        }
    }
    closedir(handle);
    if (total > count) {
        qsort(files, total, sizeof(char *), CompareFileTime);
        for (i = count; i < total; i++) {
            remove(files[i]);
            free(files[i]);
        }
        free(files);
    }
}

void ActiveRestartAppServer(void)
{
    char touch[256];
    char cmd[128];

    if (remove(FileManagerGetTbInfoPath()) != 0)
        logcImpl(2, "SystemCmd/SystemCmd.c:1305", "remove iot tb info fail\n,");
    memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "rm -f %s", FileManagerGetTbInfoPath());
    system(cmd);
    memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "rm -f %s", FileManagerGetUserInfoPath());
    system(cmd);
    logcImpl(3, "SystemCmd/SystemCmd.c:1314", "active restart app server\n");
    memset(touch, 0, sizeof(touch));
    snprintf(touch, sizeof(touch), "touch %s", FileManagerGetTmpMonitorExecuteRunPath());
    system(touch);
    system("killall -9 app-server");
}

void ActiveRestartDisplayServer(void)
{
    char touch[256];

    logcImpl(3, "SystemCmd/SystemCmd.c:1328", "active restart display server\n");
    memset(touch, 0, sizeof(touch));
    snprintf(touch, sizeof(touch), "touch %s", FileManagerGetTmpMonitorExecuteRunPath());
    system(touch);
    system("killall -9 display-server");
}

void ActiveRestartMasterServer(void)
{
    char touch[256];

    logcImpl(3, "SystemCmd/SystemCmd.c:1342", "active restart master server\n");
    memset(touch, 0, sizeof(touch));
    snprintf(touch, sizeof(touch), "touch %s", FileManagerGetTmpMonitorExecuteRunPath());
    system(touch);
    system("killall -9 master-server");
}

int SystemCmdCountText(const char *text, const char *part)
{
    int count = 0;

    while ((text = strstr(text, part)) != NULL) {
        count++;
        text += strlen(part);
    }
    return count;
}

static size_t CountProtobufMessageFieldsRecursive(const ProtobufCMessage *message,
                                                  const ProtobufCMessageDescriptor *descriptor, int top)
{
    const ProtobufCFieldDescriptor *field;
    const ProtobufCEnumValue *enumValue;
    const ProtobufCMessage *sub;
    const char *base = (const char *)message;
    const char *text;
    const void *data;
    size_t count = 0;
    unsigned int i;
    int value;

    if (message == NULL || descriptor == NULL)
        return 0;
    if (top)
        logcImpl(1, "SystemCmd/SystemCmd.c:1391", "CountProtobufMessageFieldsRecursive---------start");
    for (i = 0; i < descriptor->n_fields; i++) {
        field = &descriptor->fields[i];
        data = base + field->offset;
        if (field->type == PROTOBUF_C_TYPE_MESSAGE) {
            sub = *(const ProtobufCMessage *const *)data;
            if (sub != NULL) {
                logcImpl(1, "SystemCmd/SystemCmd.c:1403", "Field \"%s\": (message) {", field->name);
                count += CountProtobufMessageFieldsRecursive(sub, field->descriptor, 0);
                logcImpl(1, "SystemCmd/SystemCmd.c:1408", "}  // end of \"%s\"", field->name);
            }
            continue;
        }
        if (field->quantifier_offset == 0 || *(base + field->quantifier_offset) == 0)
            continue;
        count++;
        switch (field->type) {
        case PROTOBUF_C_TYPE_INT32:
            logcImpl(1, "SystemCmd/SystemCmd.c:1429", "Field \"%s\": (int32) %d", field->name,
                     *(const int32_t *)data);
            break;
        case PROTOBUF_C_TYPE_UINT32:
            logcImpl(1, "SystemCmd/SystemCmd.c:1434", "Field \"%s\": (uint32) %u", field->name,
                     *(const uint32_t *)data);
            break;
        case PROTOBUF_C_TYPE_INT64:
            logcImpl(1, "SystemCmd/SystemCmd.c:1440", "Field \"%s\": (int64) %lld", field->name,
                     *(const long long *)data);
            break;
        case PROTOBUF_C_TYPE_UINT64:
            logcImpl(1, "SystemCmd/SystemCmd.c:1446", "Field \"%s\": (uint64) %llu", field->name,
                     *(const unsigned long long *)data);
            break;
        case PROTOBUF_C_TYPE_FLOAT:
            logcImpl(1, "SystemCmd/SystemCmd.c:1451", "Field \"%s\": (float) %f", field->name,
                     *(const float *)data);
            break;
        case PROTOBUF_C_TYPE_DOUBLE:
            logcImpl(1, "SystemCmd/SystemCmd.c:1456", "Field \"%s\": (double) %f", field->name,
                     *(const double *)data);
            break;
        case PROTOBUF_C_TYPE_BOOL:
            logcImpl(1, "SystemCmd/SystemCmd.c:1462", "Field \"%s\": (bool) %s", field->name,
                     *(const protobuf_c_boolean *)data ? "true" : "false");
            break;
        case PROTOBUF_C_TYPE_ENUM:
            value = *(const int *)data;
            enumValue = protobuf_c_enum_descriptor_get_value(field->descriptor, value);
            if (enumValue != NULL)
                logcImpl(1, "SystemCmd/SystemCmd.c:1474", "Field \"%s\": (enum) %s (%d)", field->name,
                         enumValue->name, value);
            else
                logcImpl(1, "SystemCmd/SystemCmd.c:1477", "Field \"%s\": (enum) <unknown> (%d)", field->name,
                         value);
            break;
        case PROTOBUF_C_TYPE_STRING:
            text = *(const char *const *)data;
            logcImpl(1, "SystemCmd/SystemCmd.c:1485", "Field \"%s\": (string) \"%s\"", field->name,
                     text != NULL ? text : "");
            break;
        case PROTOBUF_C_TYPE_BYTES:
            logcImpl(1, "SystemCmd/SystemCmd.c:1492", "Field \"%s\": (bytes, len=%zu) ", field->name,
                     ((const ProtobufCBinaryData *)data)->len);
            break;
        default:
            logcImpl(1, "SystemCmd/SystemCmd.c:1498", "Field \"%s\": (unhandled type %d)", field->name,
                     field->type);
            break;
        }
    }
    if (top)
        logcImpl(1, "SystemCmd/SystemCmd.c:1505", "CountProtobufMessageFieldsRecursive---------end, total fields: %zu",
                 count);
    return count;
}

size_t CountProtobufMessageFields(const ProtobufCMessage *message)
{
    if (message == NULL || message->descriptor == NULL)
        return 0;
    return CountProtobufMessageFieldsRecursive(message, message->descriptor, 1);
}
