/* mcu_util_485 - RS485 flasher for the K2 Plus motor, belt, RFID and CFS boards, the C reference of stock
 * /usr/bin/mcu_util_485 of firmware 1.1.7.0: its update and receive threads, its own copies of klipper's
 * pollreactor and of the RS485 queue and frame check, json-c for the version files, as decoded in
 * notes/mcu_util_485.{surface,decode}.md and mapped in notes/protocol/flashing.md.
 * What it has of Klipper follows klippy/chelper/pollreactor.c, serialqueue.c and msgblock.c, Copyright (C) 2016-2021
 * Kevin O'Connor <kevin@koconnor.net>
 * SPDX-License-Identifier: GPL-3.0-or-later */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <getopt.h>
#include <libgen.h>
#include <math.h>
#include <poll.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

/* json-c 0.14 as the rootfs's libjson-c.so.5 exports it; buster ships 0.12 under another soname */
struct json_object;
struct json_object *json_object_from_file(const char *filename);
struct json_object *json_object_object_get(const struct json_object *obj, const char *key);
size_t json_object_array_length(const struct json_object *obj);
struct json_object *json_object_array_get_idx(const struct json_object *obj, size_t idx);
const char *json_object_get_string(struct json_object *obj);
int json_object_put(struct json_object *obj);
struct json_object *json_object_new_object(void);
struct json_object *json_object_new_array(void);
struct json_object *json_object_new_string(const char *s);
int json_object_object_add(struct json_object *obj, const char *key, struct json_object *val);
int json_object_array_add(struct json_object *obj, struct json_object *val);
int json_object_to_file_ext(const char *filename, struct json_object *obj, int flags);
#define JSON_C_TO_STRING_PRETTY (1 << 1)

#define LOG(fmt, ...)                                                                                          \
    do {                                                                                                       \
        struct timeval tv_;                                                                                    \
        struct tm *tm_;                                                                                        \
        gettimeofday(&tv_, NULL);                                                                              \
        tm_ = localtime(&tv_.tv_sec);                                                                          \
        printf("[%d-%02d-%02d %02d:%02d:%02d.%06ld] " fmt, tm_->tm_year + 1900, tm_->tm_mon + 1, tm_->tm_mday, \
               tm_->tm_hour, tm_->tm_min, tm_->tm_sec, tv_.tv_usec, ##__VA_ARGS__);                            \
    } while (0)

#define PR_NOW 0.
#define PR_NEVER 9999999999999999.
#define VERSION_FILE "/tmp/.485_mcu_version"

enum { TYPE_CFS = 1, TYPE_MOTOR = 2, TYPE_BELT = 3, TYPE_RFID = 4, TYPE_CFS_PRO = 10 };
enum { MODE_BOOT = 1 };
enum { STATUS_NONE = 1, STATUS_NEED, STATUS_DONE, STATUS_OK, STATUS_FAIL };
enum {
    PHASE_INFO = 1, PHASE_ADDR, PHASE_VERSION, PHASE_SECTOR, PHASE_ERASE, PHASE_REQUEST, PHASE_LEN, PHASE_DATA,
    PHASE_END, PHASE_START, PHASE_RUN
};

static const char *const mode_names[] = {"unknown", "boot", "app"};
static const char *const status_names[] = {"unknown", "none", "need", "done", "ok", "fail"};
static const char *const phase_names[] = {"unknown", "get_salve_info", "set_salve_addr", "get_version",
                                          "get_sector_size", "erase_flash", "update_request", "app_len",
                                          "app_data", "update_end", "start_app", "app_run", "end", "error",
                                          "timeout"};

static struct {
    int verbose, force, broadcast, baud;
    char *port, *fw_dir, *json_path, *cfs_dir;
    struct json_object *json;
} opt = {.baud = 460800};

static char filter_str[16];

/* klipper's pollreactor, as the tool links its own copy: errors are logged with the tool's prefix */
struct pollreactor_timer {
    double waketime;
    double (*callback)(void *data, double eventtime);
};

struct pollreactor {
    int num_fds, num_timers, must_exit;
    void *callback_data;
    double next_timer;
    struct pollfd *fds;
    void (**fd_callbacks)(void *data, double eventtime);
    struct pollreactor_timer *timers;
};

struct queue_msg {
    int len;
    uint8_t data[0x208];
};

struct serial_485_queue {
    struct pollreactor *pr;
    int serial_fd, serial_fd_type;
    int pipe_fds[2];
    uint8_t input_buf[4096];
    uint8_t need_sync;
    int input_pos;
    pthread_t tid;
    pthread_mutex_t lock;
    pthread_cond_t cond;
    int receive_waiting;
    struct queue_msg *pending, *receive;
    unsigned int bytes_write, bytes_read, bytes_invalid;
};

struct device {
    struct device *next, *prev;
    uint8_t addr, type, mode, uniid[12];
    int status, size, fd;
    signed char sector;
    char *path;
    char cur_ver[26], new_ver[26];
};

struct reply {
    int len;
    uint8_t frame[0x200];
};

struct ctx {
    int fd, spare_fd, phase;
    struct device devices;
    struct serial_485_queue *queue;
    pthread_mutex_t lock;
    sem_t sem;
    uint8_t recv_ready;
};

static const char *type_name(unsigned int type)
{
    switch (type) {
    case 0: return "unknown";
    case TYPE_CFS: return "cfs";
    case TYPE_MOTOR: return "motor";
    case TYPE_BELT: return "belt";
    case TYPE_RFID: return "rfid";
    case TYPE_CFS_PRO: return "cfs_pro";
    default: return NULL;
    }
}

static const char *mode_name(unsigned int mode) { return mode < 3 ? mode_names[mode] : NULL; }
static const char *status_name(unsigned int status) { return status < 6 ? status_names[status] : NULL; }
static const char *phase_name(unsigned int phase) { return phase < 15 ? phase_names[phase] : NULL; }

static const char *reply_name(unsigned int reply)
{
    switch (reply) {
    case 0x20: return "DONE";
    case 0x21: return "FAIL";
    case 0x1f: return "NACK";
    case 0x75: return "ACK";
    case 0xff: return "NONE";
    default: return NULL;
    }
}

static int is_cfs(int type) { return type == TYPE_CFS_PRO || type == TYPE_CFS; }
static int addr_valid(uint8_t addr, int top) { return (uint8_t)(addr - 1) < top; }

static uint8_t msgblock_485_crc8(const uint8_t *data, int len)
{
    const uint8_t *end = data + len;
    uint8_t crc = 0;
    int bit;

    for (; data != end; data++) {
        crc ^= *data;
        for (bit = 0; bit < 8; bit++)
            crc = crc & 0x80 ? (uint8_t)(crc << 1) ^ 0x07 : (uint8_t)(crc << 1);
    }
    return crc;
}

static void dump(const uint8_t *buf, int buf_len)
{
    int i;

    for (i = 0; i < buf_len; i++)
        LOG("buf[%d] = 0x%x\n", i, buf[i]);
}

/* The tool's own frame check: a frame's length, 0 to wait, -n to drop n bytes. It waits only while fewer than len
 * bytes are buffered, where msgblock_485_check waits for len + 3 (decode, The receive path). */
static int msgblock_485_check(uint8_t *need_sync, uint8_t *buf, int buf_len)
{
    uint8_t *head = buf, *next_head;
    uint8_t msglen, crc;

    if (buf_len < 6) {
        if (buf_len > 0) {
            LOG("buf_len = 0x%x\n", buf_len);
            dump(buf, buf_len);
        }
        return 0;
    }
    if (!*need_sync) {
        msglen = buf[2];
        if (buf[0] != 0xf7) {
            LOG("msghead = 0x%x, buf_len = 0x%x\n", buf[0], buf_len);
            dump(buf, buf_len);
        } else if (msglen < 3) {
            LOG("msglen = 0x%x, buf_len = 0x%x\n", msglen, buf_len);
            dump(buf, buf_len);
            head = buf + 1;
        } else if (buf_len < msglen) {
            LOG("buf_len = 0x%x, msglen = 0x%x\n", buf_len, msglen);
            dump(buf, buf_len);
            return 0;
        } else {
            crc = msgblock_485_crc8(buf + 2, msglen);
            if (buf[2 + msglen] == crc)
                return msglen + 3;
            LOG("crc = 0x%x, msgcrc8 = 0x%x, buf_len = 0x%x\n", crc, buf[2 + msglen], buf_len);
            dump(buf, buf_len);
            head = buf + 1;
        }
    }
    next_head = memchr(head, 0xf7, buf_len - (head - buf));
    LOG("next_head = %p, head = %p, buf = %p\n", (void *)next_head, (void *)head, (void *)buf);
    dump(buf, buf_len);
    if (!next_head) {
        LOG("-buf_len = %d\n", -buf_len);
        *need_sync = 1;
        return -buf_len;
    }
    *need_sync = 0;
    LOG("-(next_head - buf) = %d\n", (int)-(next_head - buf));
    return -(next_head - buf);
}

static double get_time(void)
{
    struct timespec ts;
    int ret = clock_gettime(CLOCK_MONOTONIC_RAW, &ts);

    if (ret) {
        LOG("clock_gettime %d\n", ret);
        return 0.;
    }
    return ts.tv_sec + ts.tv_nsec * .000000001;
}

static struct pollreactor *pollreactor_alloc(int num_fds, int num_timers, void *callback_data)
{
    struct pollreactor *pr = malloc(sizeof(*pr));
    int i;

    pr->num_fds = num_fds;
    pr->num_timers = num_timers;
    pr->must_exit = 0;
    pr->callback_data = callback_data;
    pr->next_timer = PR_NEVER;
    pr->fds = calloc(num_fds, sizeof(*pr->fds));
    pr->fd_callbacks = calloc(num_fds, sizeof(*pr->fd_callbacks));
    pr->timers = calloc(num_timers, sizeof(*pr->timers));
    for (i = 0; i < num_timers; i++)
        pr->timers[i].waketime = PR_NEVER;
    return pr;
}

static void pollreactor_free(struct pollreactor *pr)
{
    free(pr->fds);
    free(pr->fd_callbacks);
    free(pr->timers);
    free(pr);
}

static void pollreactor_add_fd(struct pollreactor *pr, int pos, int fd, void (*callback)(void *, double),
                               int write_only)
{
    pr->fds[pos].fd = fd;
    pr->fds[pos].events = write_only ? POLLHUP : POLLIN | POLLHUP;
    pr->fds[pos].revents = 0;
    pr->fd_callbacks[pos] = callback;
}

static void pollreactor_add_timer(struct pollreactor *pr, int pos, double (*callback)(void *, double))
{
    pr->timers[pos].callback = callback;
    pr->timers[pos].waketime = PR_NEVER;
}

static void pollreactor_update_timer(struct pollreactor *pr, int pos, double waketime)
{
    pr->timers[pos].waketime = waketime;
    if (waketime < pr->next_timer)
        pr->next_timer = waketime;
}

static void pollreactor_run(struct pollreactor *pr)
{
    double eventtime = get_time(), t, timeout;
    int busy = 1, i, ms, ret;

    while (!pr->must_exit) {
        if (eventtime >= pr->next_timer) {
            pr->next_timer = PR_NEVER;
            for (i = 0; i < pr->num_timers; i++) {
                t = pr->timers[i].waketime;
                if (eventtime >= t) {
                    busy = 1;
                    t = pr->timers[i].callback(pr->callback_data, eventtime);
                    pr->timers[i].waketime = t;
                }
                if (t < pr->next_timer)
                    pr->next_timer = t;
            }
        }
        if (busy) {
            ms = 0;
        } else {
            timeout = ceil((pr->next_timer - eventtime) * 1000.);
            ms = timeout < 1. ? 1 : timeout > 1000. ? 1000 : (int)timeout;
        }
        busy = 0;
        ret = poll(pr->fds, pr->num_fds, ms);
        eventtime = get_time();
        if (ret > 0) {
            busy = 1;
            for (i = 0; i < pr->num_fds; i++)
                if (pr->fds[i].revents)
                    pr->fd_callbacks[i](pr->callback_data, eventtime);
        } else if (ret < 0) {
            LOG("poll %d\n", ret);
            pr->must_exit = 1;
        }
    }
}

static void pollreactor_do_exit(struct pollreactor *pr) { pr->must_exit = 1; }
static int pollreactor_is_exit(struct pollreactor *pr) { return pr->must_exit; }

static int fd_set_non_blocking(int fd)
{
    int flags = fcntl(fd, F_GETFL);

    if (flags < 0) {
        LOG("fcntl getfl %d\n", flags);
        return -1;
    }
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
        LOG("fcntl setfl %d\n", flags);
        return -1;
    }
    return 0;
}

static struct queue_msg *message_alloc(void)
{
    struct queue_msg *msg = malloc(sizeof(*msg));

    memset(msg, 0, sizeof(*msg));
    return msg;
}

static void kick_bg_thread(int fd)
{
    int ret = write(fd, ".", 1);

    if (ret < 0)
        LOG("pipe write %d\n", ret);
}

static void kick_event(void *data, double eventtime)
{
    struct serial_485_queue *sq = data;
    char dummy[4096];
    int ret = read(sq->pipe_fds[0], dummy, sizeof(dummy));

    (void)eventtime;
    if (ret < 0)
        LOG("pipe read %d\n", ret);
    pollreactor_update_timer(sq->pr, 0, PR_NOW);
}

/* A frame replaces the one waiting in the single receive slot, unfreed (decode, One receive slot). */
static void input_event(void *data, double eventtime)
{
    struct serial_485_queue *sq = data;
    struct queue_msg *msg;
    int ret = read(sq->serial_fd, sq->input_buf + sq->input_pos, sizeof(sq->input_buf) - sq->input_pos);
    int len, used;

    (void)eventtime;
    if (ret < 1) {
        if (ret == 0)
            LOG("Got EOF when reading from device\n");
        else
            LOG("read %d, errno: %s\n", ret, strerror(errno));
        pollreactor_do_exit(sq->pr);
        return;
    }
    sq->input_pos += ret;
    while ((len = msgblock_485_check(&sq->need_sync, sq->input_buf, sq->input_pos)) != 0) {
        pthread_mutex_lock(&sq->lock);
        if (len < 0) {
            sq->bytes_invalid -= len;
            used = -len;
        } else {
            sq->bytes_read += len;
            msg = message_alloc();
            memcpy(msg->data, sq->input_buf, len);
            msg->len = len;
            sq->receive = msg;
            used = len;
            if (sq->receive_waiting) {
                sq->receive_waiting = 0;
                pthread_cond_signal(&sq->cond);
            }
        }
        pthread_mutex_unlock(&sq->lock);
        sq->input_pos -= used;
        if (sq->input_pos == 0) {
            if (sq->need_sync)
                sq->need_sync = 0;
        } else {
            memmove(sq->input_buf, sq->input_buf + used, sq->input_pos);
        }
    }
}

static double command_event(void *data, double eventtime)
{
    struct serial_485_queue *sq = data;
    uint8_t buf[0x200];
    int len, n, ret;

    (void)eventtime;
    pthread_mutex_lock(&sq->lock);
    memset(buf, 0, sizeof(buf));
    if (sq->pending) {
        buf[0] = 0xf7;
        memcpy(buf + 1, sq->pending->data, sq->pending->len);
        len = sq->pending->len;
        free(sq->pending);
        sq->pending = NULL;
        n = len + 2;
        buf[1 + len] = msgblock_485_crc8(buf + 2, buf[2]);
        if (n != 0) {
            ret = write(sq->serial_fd, buf, n);
            if (ret < 0)
                LOG("write %d\n", ret);
            sq->bytes_write += n;
        }
    }
    pthread_mutex_unlock(&sq->lock);
    return PR_NEVER;
}

static void *background_thread(void *data)
{
    struct serial_485_queue *sq = data;

    pollreactor_run(sq->pr);
    pthread_mutex_lock(&sq->lock);
    if (sq->receive_waiting) {
        sq->receive_waiting = 0;
        pthread_cond_signal(&sq->cond);
    }
    pthread_mutex_unlock(&sq->lock);
    return NULL;
}

static struct serial_485_queue *serial_485_queue_alloc(int serial_fd, int serial_fd_type)
{
    struct serial_485_queue *sq = malloc(sizeof(*sq));

    memset(sq, 0, sizeof(*sq));
    sq->serial_fd = serial_fd;
    sq->serial_fd_type = serial_fd_type;
    if (pipe(sq->pipe_fds))
        return NULL;
    sq->pr = pollreactor_alloc(2, 1, sq);
    pollreactor_add_fd(sq->pr, 0, serial_fd, input_event, serial_fd_type == 'f');
    pollreactor_add_fd(sq->pr, 1, sq->pipe_fds[0], kick_event, 0);
    pollreactor_add_timer(sq->pr, 0, command_event);
    fd_set_non_blocking(serial_fd);
    fd_set_non_blocking(sq->pipe_fds[0]);
    fd_set_non_blocking(sq->pipe_fds[1]);
    if (pthread_mutex_init(&sq->lock, NULL) || pthread_cond_init(&sq->cond, NULL) ||
        pthread_create(&sq->tid, NULL, background_thread, sq))
        return NULL;
    return sq;
}

static void serial_485_queue_exit(struct serial_485_queue *sq)
{
    int ret;

    pollreactor_do_exit(sq->pr);
    kick_bg_thread(sq->pipe_fds[1]);
    ret = pthread_join(sq->tid, NULL);
    if (ret)
        LOG("pthread_join %d\n", ret);
}

static void serial_485_queue_free(struct serial_485_queue *sq)
{
    if (!sq)
        return;
    if (!pollreactor_is_exit(sq->pr)) {
        serial_485_queue_exit(sq);
        usleep(10000);
        if (sq->receive_waiting) {
            sq->receive_waiting = 0;
            pthread_cond_signal(&sq->cond);
        }
    }
    pthread_mutex_lock(&sq->lock);
    if (sq->pending) {
        free(sq->pending);
        sq->pending = NULL;
    }
    pthread_mutex_unlock(&sq->lock);
    pollreactor_free(sq->pr);
    free(sq);
}

/* An unsent message is replaced, unfreed, as in stock. */
static void serial_485_queue_send(struct serial_485_queue *sq, const uint8_t *data, int len)
{
    struct queue_msg *msg;

    pthread_mutex_lock(&sq->lock);
    msg = message_alloc();
    memcpy(msg->data, data, len);
    msg->len = len;
    sq->pending = msg;
    pthread_mutex_unlock(&sq->lock);
    kick_bg_thread(sq->pipe_fds[1]);
}

static void serial_485_queue_pull(struct serial_485_queue *sq, struct reply *out)
{
    int ret;

    pthread_mutex_lock(&sq->lock);
    for (;;) {
        if (sq->receive) {
            memcpy(out->frame, sq->receive->data, sq->receive->len);
            out->len = sq->receive->len;
            free(sq->receive);
            sq->receive = NULL;
            break;
        }
        if (pollreactor_is_exit(sq->pr)) {
            out->len = -1;
            break;
        }
        sq->receive_waiting = 1;
        ret = pthread_cond_wait(&sq->cond, &sq->lock);
        if (ret)
            LOG("pthread_cond_wait %d\n", ret);
    }
    pthread_mutex_unlock(&sq->lock);
}

/* Stock 0x172f4: global and never called, as klipper's serialqueue_get_stats. */
void serial_485_queue_get_stats(struct serial_485_queue *sq, char *buf, int len)
{
    struct serial_485_queue stats;

    pthread_mutex_lock(&sq->lock);
    memcpy(&stats, sq, sizeof(stats));
    pthread_mutex_unlock(&sq->lock);
    snprintf(buf, len, "bytes_write=%u bytes_read=%u bytes_invalid=%u", stats.bytes_write, stats.bytes_read,
             stats.bytes_invalid);
}

static void uuid_str(const struct device *dev, char *out)
{
    int i;

    for (i = 0; i < 12; i++)
        sprintf(out + 3 * i, "%02x ", dev->uniid[i]);
}

static void print_device(const struct device *dev)
{
    LOG("\naddr: [%02x], dev: %s, mode: %s\n", dev->addr, type_name(dev->type), mode_name(dev->mode));
}

static void print_uuid(const struct device *dev)
{
    char uuid[37];

    uuid_str(dev, uuid);
    LOG("uuid:\n");
    LOG("%s\n", uuid);
}

static struct device *device_new(const struct reply *r)
{
    struct device *dev = calloc(1, sizeof(*dev));

    dev->addr = r->frame[1];
    dev->type = r->frame[5];
    dev->mode = r->frame[6];
    memcpy(dev->uniid, r->frame + 7, 12);
    return dev;
}

static void device_append(struct ctx *ctx, struct device *dev)
{
    dev->prev = ctx->devices.prev;
    dev->next = &ctx->devices;
    ctx->devices.prev->next = dev;
    ctx->devices.prev = dev;
}

/* The next node is taken before each body, so a node appended while the last one is handled is not visited. */
#define for_each_device(dev, n, ctx) \
    for (dev = (ctx)->devices.next, n = dev->next; dev != &(ctx)->devices; dev = n, n = dev->next)

static int count_devices(struct ctx *ctx, int type)
{
    struct device *dev, *n;
    int count = 0;

    if (!ctx) {
        LOG("invalid fu pointer!\n");
        return 0;
    }
    for_each_device(dev, n, ctx)
        count += dev->type == type;
    return count;
}

static void slave_info_handler(struct ctx *ctx, const struct reply *r)
{
    struct device *dev = device_new(r), *d, *n;

    if (opt.verbose) {
        print_device(dev);
        print_uuid(dev);
    }
    for_each_device(d, n, ctx) {
        if (dev->type == d->type && !memcmp(dev->uniid, d->uniid, 12)) {
            LOG("duplicate uuid, skip!\n");
            free(dev);
            return;
        }
    }
    device_append(ctx, dev);
}

static void set_addr_handler(struct ctx *ctx, const struct reply *r)
{
    struct device *dev, *n;

    for_each_device(dev, n, ctx) {
        if (!memcmp(dev->uniid, r->frame + 7, 12)) {
            dev->addr = r->frame[1];
            print_device(dev);
            if (opt.verbose)
                print_uuid(dev);
            return;
        }
    }
}

static void online_check_handler(struct ctx *ctx, const struct reply *r)
{
    struct device *dev = device_new(r);

    if (opt.verbose) {
        print_device(dev);
        print_uuid(dev);
    }
    device_append(ctx, dev);
}

static void boot_handler(struct ctx *ctx, const struct reply *r)
{
    struct device *dev, *n;
    uint8_t reply = r->frame[5];

    for_each_device(dev, n, ctx)
        if (dev->addr == r->frame[1])
            break;
    if (dev == &ctx->devices)
        return;
    switch (ctx->phase) {
    case PHASE_VERSION:
        memcpy(dev->cur_ver, r->frame + 5, 25);
        LOG("slave [%02x], fw.cur_ver: %s\n", dev->addr, dev->cur_ver);
        break;
    case PHASE_SECTOR:
        dev->sector = reply;
        break;
    case PHASE_ERASE:
        LOG("state: %s, get %s\n", phase_name(ctx->phase), reply_name(reply));
        break;
    case PHASE_REQUEST:
    case PHASE_LEN:
        if (reply == 0x75)
            ctx->phase++;
        else
            LOG("get %s, state: %s\n", reply_name(reply), phase_name(ctx->phase));
        break;
    case PHASE_DATA:
        if (reply == 0x20) {
            ctx->phase = PHASE_END;
            if (opt.verbose)
                LOG("get app_data %s, next_state: %s\n", reply_name(reply), phase_name(ctx->phase));
        } else if (reply != 0x75) {
            LOG("get %s\n", reply_name(reply));
        }
        break;
    case PHASE_START:
        if (reply != 0x75) {
            LOG("get start_app %s\n", reply_name(reply));
        } else {
            ctx->phase = PHASE_RUN;
            if (opt.verbose)
                LOG("get start_app %s, next state: %s\n", reply_name(reply), phase_name(ctx->phase));
        }
        break;
    default:
        LOG("invalid state!!!\n");
    }
}

static const struct {
    uint8_t func;
    void (*handler)(struct ctx *, const struct reply *);
} handlers[] = {
    {0xa1, slave_info_handler}, {0xa0, set_addr_handler}, {0xa2, online_check_handler}, {0xf0, boot_handler}
};

/* Every handled frame posts the one semaphore outside discovery, whichever command it answers (decode, What
 * counts as an answer); the frame buffer is reused, so a short frame leaves the longer one's tail behind. */
static void *recv_thread(void *arg)
{
    struct ctx *ctx = arg;
    struct reply *r = calloc(1, sizeof(*r));
    unsigned int i;
    int phase;

    if (!r) {
        LOG("calloc failed!\n");
    } else {
        pthread_mutex_lock(&ctx->lock);
        ctx->recv_ready = 1;
        pthread_mutex_unlock(&ctx->lock);
        for (;;) {
            serial_485_queue_pull(ctx->queue, r);
            if (r->len < 0)
                break;
            if (r->len == 0)
                continue;
            pthread_mutex_lock(&ctx->lock);
            phase = ctx->phase;
            pthread_mutex_unlock(&ctx->lock);
            for (i = 0; i < sizeof(handlers) / sizeof(handlers[0]); i++) {
                if (r->frame[4] == handlers[i].func) {
                    handlers[i].handler(ctx, r);
                    if (phase != PHASE_INFO)
                        sem_post(&ctx->sem);
                }
            }
        }
        free(r);
    }
    pthread_mutex_lock(&ctx->lock);
    ctx->recv_ready = 0;
    pthread_mutex_unlock(&ctx->lock);
    pthread_exit(NULL);
}

static int64_t get_time_us(void)
{
    struct timespec ts;
    int ret = clock_gettime(CLOCK_MONOTONIC_RAW, &ts);

    if (ret) {
        LOG("clock_gettime %d\n", ret);
        return 0;
    }
    return (int64_t)ts.tv_sec * 1000000 + ts.tv_nsec / 1000;
}

static int wait_ack(sem_t *sem, int timeout_ms)
{
    int64_t start = get_time_us();
    int ret;

    for (;;) {
        if (sem_trywait(sem) == 0)
            return 1;
        if (errno != EAGAIN)
            break;
        ret = usleep(1000);
        if (ret)
            LOG("usleep error, return %d\n", ret);
        if (get_time_us() - start > timeout_ms * 1000)
            return 0;
    }
    LOG("sem_trywait error, %d\n", errno);
    return 0;
}

/* 0 when a handled frame came within the timeout, 1 when none came, -1 on no memory */
static int send_msg(struct ctx *ctx, uint8_t addr, uint8_t state, uint8_t func, const void *data, uint8_t len,
                    int timeout_ms)
{
    uint8_t *msg = calloc(1, len + 4);
    int acked;

    if (!msg) {
        LOG("calloc failed!\n");
        return -1;
    }
    msg[0] = addr;
    msg[2] = state;
    msg[1] = len + 3;
    msg[3] = func;
    if (len)
        memcpy(msg + 4, data, len);
    serial_485_queue_send(ctx->queue, msg, len + 4);
    acked = wait_ack(&ctx->sem, timeout_ms);
    if (!acked)
        LOG("send msg timeout\n");
    free(msg);
    return !acked;
}

static int dir_check(const char *path)
{
    DIR *dir;

    if (!path) {
        LOG("Dir path is null!\n");
        return 0;
    }
    dir = opendir(path);
    if (!dir) {
        LOG("Fail to Open %s!\n", path);
        return 0;
    }
    closedir(dir);
    return 1;
}

static int version_check(const char *ver)
{
    if (!ver) {
        LOG("invalid pointer!");
        return 1;
    }
    if (ver[4] == '_' && ver[8] == '_')
        return 0;
    LOG("invalid version: %s\n", ver);
    return 1;
}

/* Stock 0x1372c: global and never called. It builds the uniid text and then prints only the type. */
int log_no_fw_bin(const struct device *dev)
{
    char uuid[512];
    int i;

    memset(uuid, 0, sizeof(uuid));
    for (i = 0; i < 12; i++)
        snprintf(uuid + 3 * i, 4, "%02x ", dev->uniid[i]);
    uuid[35] = 0;
    LOG("Can't find specify Device:%s fw bin\n", type_name(dev->type));
    return 0;
}

static int fw_filter(const struct dirent *entry)
{
    return entry->d_name[0] != '.' && !strncmp(entry->d_name, filter_str, strlen(filter_str));
}

static int scan_fw_bin(struct device *dev)
{
    struct dirent **names = NULL;
    char path[0x1000];
    int found = 0, count, i;

    if (is_cfs(dev->type))
        snprintf(path, sizeof(path), "%s", opt.cfs_dir);
    else
        snprintf(path, sizeof(path), "%s/%s", opt.fw_dir, type_name(dev->type));
    if (dir_check(path) && version_check(dev->cur_ver) == 0) {
        strncpy(filter_str, dev->cur_ver, 12);
        if (opt.verbose)
            LOG("filter: %s, scan path: %s\n", filter_str, path);
        count = scandir(path, &names, fw_filter, versionsort);
        if (count == 1) {
            strncpy(dev->new_ver, names[0]->d_name, 25);
            if (opt.verbose)
                LOG("fw.bin_ver: %s\n", dev->new_ver);
            found = 1;
        } else {
            LOG("we should keep only one firmware file for %s board!\n", filter_str);
            for (i = 0; i < count; i++)
                LOG("file list[%d]: %s\n", i, names[i]->d_name);
        }
        for (i = 0; i < count; i++)
            free(names[i]);
        free(names);
    }
    memset(filter_str, 0, sizeof(filter_str));
    return found;
}

/* atoi past offsets 5 and 9 of a short app_ver reads beyond its end, as stock's does (notes/issues/flashing.md) */
static int need_update(struct device *dev)
{
    struct json_object *root, *cfss, *entry;
    const char *boot, *app;
    char path[0x1000];
    size_t i;
    int cur, req;

    if (!is_cfs(dev->type))
        return memcmp(dev->cur_ver + 18, dev->new_ver + 18, 7) != 0;
    if (strlen(dev->cur_ver) == 13 || !memcmp(dev->cur_ver + 18, "000_000", 7))
        return 1;
    snprintf(path, sizeof(path), "%s/version.json", opt.cfs_dir);
    if (access(path, F_OK))
        return 0;
    root = json_object_from_file(path);
    if (!root) {
        LOG("open json file failed!\n");
        return 0;
    }
    cfss = json_object_object_get(root, "CFSs");
    for (i = 0; i < json_object_array_length(cfss); i++) {
        entry = json_object_array_get_idx(cfss, i);
        boot = json_object_get_string(json_object_object_get(entry, "boot_ver"));
        app = json_object_get_string(json_object_object_get(entry, "app_ver"));
        if (boot && app && !strncmp(dev->cur_ver, boot, 12)) {
            cur = atoi(dev->cur_ver + 18) * 1000 + atoi(dev->cur_ver + 22);
            req = atoi(app + 5) * 1000 + atoi(app + 9);
            LOG("cur_ver[%d] - %s\n", cur, dev->cur_ver);
            LOG("req_ver[%d] - %s\n", req, app);
            if (cur < req) {
                json_object_put(root);
                return 1;
            }
        }
    }
    json_object_put(root);
    return 0;
}

static int find_json_fw(struct device *dev)
{
    struct json_object *cfss, *entry;
    const char *uuid, *fw;
    char mine[37], *copy, *name;
    size_t i;

    uuid_str(dev, mine);
    mine[35] = '\0';
    cfss = is_cfs(dev->type) ? json_object_object_get(opt.json, "CFSs") : NULL;
    for (i = 0; cfss && i < json_object_array_length(cfss); i++) {
        entry = json_object_array_get_idx(cfss, i);
        uuid = json_object_get_string(json_object_object_get(entry, "uuid"));
        fw = json_object_get_string(json_object_object_get(entry, "fw"));
        if (!uuid || !fw || strncmp(uuid, mine, 35))
            continue;
        dev->path = strdup(fw);
        dev->fd = open(fw, O_RDONLY);
        if (dev->fd < 0) {
            LOG("open file %s failed!\n", fw);
            dev->status = STATUS_NONE;
            free(dev->path);
            dev->path = NULL;
            return 0;
        }
        dev->size = lseek(dev->fd, 0, SEEK_END);
        lseek(dev->fd, 0, SEEK_SET);
        dev->status = STATUS_NEED;
        copy = strdup(fw);
        name = basename(copy);
        if (strlen(name) > 25)
            memcpy(dev->new_ver, name, 25);
        free(copy);
        return 1;
    }
    return 0;
}

static void select_fw(struct ctx *ctx)
{
    struct device *dev, *n;
    char path[0x1000];

    for_each_device(dev, n, ctx) {
        if (dev->mode != MODE_BOOT || !addr_valid(dev->addr, 0xef))
            continue;
        if (opt.json && find_json_fw(dev))
            continue;
        if (!opt.json && scan_fw_bin(dev)) {
            if (is_cfs(dev->type))
                snprintf(path, sizeof(path), "%s/%s.bin", opt.cfs_dir, dev->new_ver);
            else
                snprintf(path, sizeof(path), "%s/%s/%s.bin", opt.fw_dir, type_name(dev->type), dev->new_ver);
            dev->path = strdup(path);
            if (opt.verbose)
                LOG("fw bin path: %s\n", dev->path);
            if (!opt.force && !need_update(dev)) {
                dev->fd = -1;
                dev->status = STATUS_NONE;
            } else {
                dev->fd = open(dev->path, O_RDONLY);
                if (dev->fd >= 0) {
                    dev->size = lseek(dev->fd, 0, SEEK_END);
                    lseek(dev->fd, 0, SEEK_SET);
                    dev->status = STATUS_NEED;
                } else {
                    LOG("open file %s failed!\n", dev->path);
                    dev->status = STATUS_NONE;
                }
            }
        } else {
            free(dev->path);
            dev->path = NULL;
            dev->fd = -1;
            dev->status = STATUS_NONE;
        }
        LOG("slave [%02x], force: %d, update: %s\n", dev->addr, opt.force, status_name(dev->status));
    }
}

static void save_version_file(struct ctx *ctx)
{
    static const struct {
        const char *key;
        int type, other;
    } groups[] = {{"Motors", TYPE_MOTOR, -1}, {"Belts", TYPE_BELT, -1}, {"RFIDs", TYPE_RFID, -1},
                  {"CFSs", TYPE_CFS_PRO, TYPE_CFS}};
    struct json_object *root = json_object_new_object(), *array, *entry;
    struct device *dev, *n;
    char uuid[37], addr[3];
    unsigned int g;

    if (!root) {
        LOG("json_object_new_object root failed!\n");
        return;
    }
    for (g = 0; g < sizeof(groups) / sizeof(groups[0]); g++) {
        array = json_object_new_array();
        json_object_object_add(root, groups[g].key, array);
        for_each_device(dev, n, ctx) {
            if ((dev->type != groups[g].type && dev->type != groups[g].other) || dev->mode != MODE_BOOT ||
                !addr_valid(dev->addr, 0xef))
                continue;
            entry = json_object_new_object();
            uuid_str(dev, uuid);
            uuid[35] = '\0';
            snprintf(addr, sizeof(addr), "%02x", dev->addr);
            json_object_object_add(entry, "uuid", json_object_new_string(uuid));
            json_object_object_add(entry, "version", json_object_new_string(dev->cur_ver));
            json_object_object_add(entry, "update", json_object_new_string(status_name(dev->status)));
            json_object_object_add(entry, "addr", json_object_new_string(addr));
            json_object_array_add(array, entry);
        }
    }
    if (json_object_to_file_ext(VERSION_FILE, root, JSON_C_TO_STRING_PRETTY))
        LOG("save file %s failed!\n", VERSION_FILE);
    json_object_put(root);
}

/* a device that never had a file keeps calloc's fd 0, so stock closes stdin here, once per such device */
static void free_devices(struct ctx *ctx)
{
    struct device *dev, *n;

    for_each_device(dev, n, ctx) {
        if (dev->fd >= 0)
            close(dev->fd);
        free(dev->path);
        free(dev);
    }
    ctx->devices.next = ctx->devices.prev = &ctx->devices;
}

static void discover(struct ctx *ctx, uint8_t *data, const char *name, uint8_t broadcast)
{
    data[0] = data[1] = broadcast;
    LOG("send ADDR_%s\n", name);
    send_msg(ctx, broadcast, 0, 0xa1, data, 2, 1000);
}

/* Stock passes no value for the %d: it prints whatever word the call finds there (programs/flash_tools.md). */
static void log_retry_remain(uint8_t addr)
{
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat"
    LOG("set slave address [%02x] failed, retry remain:%d\n", addr);
#pragma GCC diagnostic pop
}

static void set_addresses(struct ctx *ctx, uint8_t *data)
{
    uint8_t next_cfs = 0x01, next_rfid = 0x11, next_belt = 0x23, next_motor = 0x85;
    uint8_t *next, broadcast, addr;
    struct device *dev, *n;
    int tries;

    for_each_device(dev, n, ctx) {
        if (is_cfs(dev->type)) {
            tries = 2, broadcast = 0xfe, next = &next_cfs;
        } else if (dev->type == TYPE_MOTOR && dev->addr == 0xfd) {
            tries = 1, broadcast = 0xfd, next = &next_motor;
        } else if (dev->type == TYPE_BELT && dev->addr == 0xfc) {
            tries = 1, broadcast = 0xfc, next = &next_belt;
        } else if (dev->type == TYPE_RFID) {
            tries = 1, broadcast = 0xfb, next = &next_rfid;
        } else {
            if (dev->type != TYPE_MOTOR && dev->type != TYPE_BELT)
                dev->addr = 0;
            continue;
        }
        addr = *next;
        data[0] = addr;
        memcpy(data + 1, dev->uniid, 12);
        for (;;) {
            if (!send_msg(ctx, broadcast, 0, 0xa0, data, 13, 1500)) {
                LOG("set slave address [%02x] success!\n", addr);
                *next = addr + 1;
                break;
            }
            if (tries == 1) {
                LOG("set slave address [%02x] failed\n", addr);
                dev->addr = 0;
                break;
            }
            log_retry_remain(addr);
            dev->addr = 0;
            tries = 1;
        }
    }
}

static void query_devices(struct ctx *ctx, uint8_t *data, int phase, uint8_t sub, int cfs_only, const char *what)
{
    struct device *dev, *n;
    int i;

    ctx->phase = phase;
    for_each_device(dev, n, ctx) {
        if ((cfs_only && !is_cfs(dev->type)) || !addr_valid(dev->addr, 0xf0))
            continue;
        data[0] = sub;
        for (i = 0; i < 3; i++) {
            if (!send_msg(ctx, dev->addr, 0, 0xf0, data, 1, 500))
                break;
            LOG("%s slave [%02x] failed, %d, retry...\n", what, dev->addr, i);
        }
    }
}

/* A read result is kept in a byte, so -1 sends 255 bytes; positive sectors give 0-byte blocks (decode, Block size). */
static void update_devices(struct ctx *ctx, uint8_t *data)
{
    struct device *dev, *n;
    int64_t start;
    int length, i, aborted;
    uint8_t got;

    for_each_device(dev, n, ctx) {
        if (dev->status != STATUS_NEED)
            continue;
        start = get_time_us();
        LOG("slave [%02x] old version: %s, will update: %s\n", dev->addr, dev->cur_ver, dev->new_ver);
        data[0] = 1;
        ctx->phase = PHASE_REQUEST;
        for (i = 0; i < 3; i++) {
            if (!send_msg(ctx, dev->addr, 0, 0xf0, data, 1, 500))
                break;
            LOG("request update for slave [%02x] failed, %d, retry...\n", dev->addr, i);
        }
        memcpy(data, &dev->size, 4);
        for (i = 0; i < 3; i++) {
            if (!send_msg(ctx, dev->addr, 0, 0xf0, data, 4, 500))
                break;
            LOG("send fw len to slave [%02x] failed, %d, retry...\n", dev->addr, i);
        }
        if (dev->sector < 1) {
            if (dev->sector == 0) {
                LOG("invalid sector size!\n");
                continue;
            }
            length = (uint8_t)(dev->sector * 0xfc);
        } else {
            length = 0;
        }
        aborted = 0;
        while ((got = read(dev->fd, data, length)) != 0) {
            for (i = 0; i < 3; i++) {
                if (!send_msg(ctx, dev->addr, 0, 0xf0, data, got, 500))
                    break;
                LOG("send fw data to slave [%02x] failed, %d, retry...\n", dev->addr, i);
            }
            if (i == 3) {
                aborted = 1;
                break;
            }
        }
        if (!aborted && opt.verbose)
            LOG("read done\n");
        if (ctx->phase == PHASE_END) {
            if (opt.verbose)
                LOG("addr [%02x] dev [%s], update end, wait to startup app\n", dev->addr, type_name(dev->type));
        } else {
            dev->status = STATUS_FAIL;
            LOG("update fw bin fail!\n");
        }
        LOG("update cost time: %d ms\n", (int)((get_time_us() - start) / 1000));
    }
}

static void start_devices(struct ctx *ctx, uint8_t *data)
{
    struct device *dev, *n;
    int i;

    for_each_device(dev, n, ctx) {
        if (!addr_valid(dev->addr, 0xf0) || dev->status == STATUS_FAIL)
            continue;
        ctx->phase = PHASE_START;
        data[0] = 2;
        for (i = 0; i < 3; i++) {
            if (!send_msg(ctx, dev->addr, 0, 0xf0, data, 1, 500))
                break;
            LOG("startup slave [%02x] failed, %d, retry...\n", dev->addr, i);
        }
        if (ctx->phase == PHASE_RUN) {
            if (dev->status == STATUS_NEED) {
                dev->status = STATUS_OK;
                memcpy(dev->cur_ver, dev->new_ver, strlen(dev->new_ver));
            } else {
                dev->status = STATUS_DONE;
            }
            LOG("addr [%02x] dev [%s], update: %s\n", dev->addr, type_name(dev->type), status_name(dev->status));
        } else {
            dev->status = STATUS_FAIL;
            LOG("startup app failed!\n");
        }
    }
}

static void *update_thread(void *arg)
{
    struct ctx *ctx = arg;
    uint8_t data[0xff];
    pthread_t recv;
    int i;

    memset(data, 0, sizeof(data));
    pthread_create(&recv, NULL, recv_thread, ctx);
    do
        usleep(5000);
    while (!ctx->recv_ready);
    if (!opt.broadcast) {
        ctx->phase = PHASE_INFO;
        for (i = 0; i < 3; i++) {
            discover(ctx, data, "MOTOR", 0xfd);
            usleep(1000000);
            if (count_devices(ctx, TYPE_MOTOR) == 4) {
                LOG("found all motors\n");
                break;
            }
        }
        for (i = 0; i < 3; i++) {
            discover(ctx, data, "BELT", 0xfc);
            usleep(1000000);
            if (count_devices(ctx, TYPE_BELT) == 2) {
                LOG("found all belts\n");
                break;
            }
        }
        discover(ctx, data, "RFID", 0xfb);
        usleep(500000);
        for (i = 0; i < 3; i++) {
            discover(ctx, data, "CFS", 0xfe);
            usleep(1000000);
            if (count_devices(ctx, TYPE_CFS) + count_devices(ctx, TYPE_CFS_PRO) == 4) {
                LOG("found all CFS\n");
                break;
            }
        }
        ctx->phase = PHASE_ADDR;
        set_addresses(ctx, data);
        query_devices(ctx, data, PHASE_VERSION, 0, 0, "get version from");
        query_devices(ctx, data, PHASE_SECTOR, 3, 0, "get sector size from");
        query_devices(ctx, data, PHASE_ERASE, 6, 1, "erase private flash sector");
        select_fw(ctx);
        update_devices(ctx, data);
        start_devices(ctx, data);
        save_version_file(ctx);
        free_devices(ctx);
    } else {
        data[0] = 0;
        send_msg(ctx, 0xff, 0, 0x0b, data, 1, 100);
        usleep(1000000);
    }
    serial_485_queue_free(ctx->queue);
    ctx->queue = NULL;
    pthread_join(recv, NULL);
    return NULL;
}

static const struct option long_options[] = {
    {"port", 1, NULL, 'i'}, {"dir", 1, NULL, 'd'}, {"baud", 1, NULL, 'b'}, {"json", 1, NULL, 'j'},
    {"broadcast", 0, NULL, 'c'}, {"force", 0, NULL, 'f'}, {"quiet", 0, NULL, 'q'}, {"verbose", 0, NULL, 'v'},
    {"help", 0, NULL, 'h'}, {NULL, 0, NULL, 0}
};

static void usage(char *name)
{
    char *slash = strrchr(name, '/');

    if (slash)
        name = slash + 1;
    printf("%s -- RS485 MCU fw update util\n\nUsage: %s [options]\n\nOptions:\n"
           "    -i --port          Input serial port, like /dev/ttyS1\n"
           "    -f --force         Force update all MCU\n"
           "    -b --baud          MCU baudrate\n"
           "    -c --broadcast     Broadcast to all MCU\n"
           "    -d --dir           Machine MCU binary firmware base dir\n"
           "    -j --json          CFS update json file\n"
           "    -q --quiet         Do not print debug info\n"
           "    -v --verbose       Print debug info\n"
           "    -h --help          Show this help\n", name, name);
}

static void parse_args(int argc, char **argv)
{
    int help = 0, index = 0, c;

    while ((c = getopt_long(argc, argv, "qvhcfb:d:i:j:", long_options, &index)) >= 0) {
        switch (c) {
        case 'b': opt.baud = atoi(optarg); break;
        case 'c': opt.broadcast = 1; break;
        case 'd': opt.fw_dir = strdup(optarg); break;
        case 'f': opt.force = 1; break;
        case 'h': help = 1; break;
        case 'i': opt.port = strdup(optarg); break;
        case 'j': opt.json_path = strdup(optarg); break;
        case 'q': opt.verbose--; break;
        case 'v': opt.verbose++; break;
        default:
            puts("Unknown parameter.");
            exit(1);
        }
    }
    if (help) {
        usage(argv[0]);
        exit(0);
    }
}

static speed_t baud_speed(int baud)
{
    if (baud == 115200)
        return B115200;
    if (baud > 115200)
        return baud == 460800 ? B460800 : baud == 1000000 ? B1000000 : B230400;
    return baud == 9600 ? B9600 : B230400;
}

int main(int argc, char **argv)
{
    struct termios tio;
    struct ctx *ctx;
    pthread_t worker;
    char *path = NULL;
    int ret = -1;

    parse_args(argc, argv);
    ctx = calloc(1, sizeof(*ctx));
    if (!ctx) {
        LOG("calloc fail!\n");
        ret = -12;
        goto out;
    }
    memset(&tio, 0, sizeof(tio));
    if (!opt.port) {
        ctx->fd = -1;
        goto out;
    }
    ctx->fd = open(opt.port, O_RDWR);
    if (ctx->fd < 0) {
        LOG("Fail to Open %s device\n", opt.port);
        goto out;
    }
    if (tcgetattr(ctx->fd, &tio))
        LOG("tcgetattr error!\n");
    tio.c_cc[VTIME] = 0;
    tio.c_cc[VMIN] = 0;
    /* stock's masks: PARENB left as it was, OPOST cleared here where mcu_util keeps it */
    tio.c_cflag = (tio.c_cflag & ~(CSIZE | CSTOPB | PARODD)) | CS8;
    tio.c_lflag &= ~(ISIG | ICANON | ECHO | ECHOE);
    tio.c_iflag &= ~(INPCK | INLCR | IGNCR | ICRNL | IXON | IXOFF);
    tio.c_oflag &= ~(OPOST | ONLCR | OCRNL | OFILL | OFDEL | NLDLY);
    cfsetospeed(&tio, baud_speed(opt.baud));
    cfsetispeed(&tio, baud_speed(opt.baud));
    if (tcsetattr(ctx->fd, TCSANOW, &tio))
        LOG("tcsetattr error!\n");
    tcflush(ctx->fd, TCIOFLUSH);
    if (!dir_check(opt.fw_dir))
        goto out;
    path = strdup(opt.fw_dir);
    opt.cfs_dir = calloc(1, 0x1000);
    if (!opt.cfs_dir) {
        LOG("calloc fail!\n");
        ret = -12;
        goto out;
    }
    strcat(opt.cfs_dir, dirname(path));
    strcat(opt.cfs_dir, "/");
    strcat(opt.cfs_dir, "cfs");
    if (!dir_check(opt.cfs_dir))
        goto out;
    if (opt.json_path) {
        opt.json = json_object_from_file(opt.json_path);
        if (!opt.json) {
            LOG("open json file failed!\n");
            goto out;
        }
        if (!json_object_object_get(opt.json, "CFSs")) {
            LOG("find json object CFSs failed!\n");
            goto out;
        }
    }
    ctx->devices.next = ctx->devices.prev = &ctx->devices;
    sem_init(&ctx->sem, 0, 0);
    pthread_mutex_init(&ctx->lock, NULL);
    ctx->recv_ready = 0;
    ctx->phase = 0;
    ctx->queue = serial_485_queue_alloc(ctx->fd, '4');
    if (!ctx->queue) {
        /* stock returns a register it never set on this path; -1 stands in for it */
        LOG("serial_485_queue_alloc fail!\n");
        goto out;
    }
    ret = pthread_create(&worker, NULL, update_thread, ctx);
    if (ret)
        LOG("pthread_create failed, res %d\n", ret);
    else
        pthread_join(worker, NULL);
out:
    free(opt.fw_dir);
    free(path);
    free(opt.cfs_dir);
    free(opt.port);
    if (opt.json)
        json_object_put(opt.json);
    free(opt.json_path);
    if (ctx) {
        if (ctx->fd >= 0)
            close(ctx->fd);
        /* never set, so 0 from calloc: stock closes stdin here */
        if (ctx->spare_fd >= 0)
            close(ctx->spare_fd);
        pthread_mutex_destroy(&ctx->lock);
        serial_485_queue_free(ctx->queue);
        sem_destroy(&ctx->sem);
        free(ctx);
    }
    return ret;
}
