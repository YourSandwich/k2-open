/* mcu_util - UART bootloader flasher for the K2 Plus MCUs, the C reference of stock /usr/bin/mcu_util of firmware
 * 1.1.7.0: the same send and receive threads, states, messages and quirks, as decoded in
 * notes/mcu_util.{surface,decode}.md and mapped in notes/protocol/flashing.md.
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <fcntl.h>
#include <getopt.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>

#define SEND "usart_send_Process"
#define REC "usart_rec_Process"

enum {
    ST_IDENTIFY = 1, ST_IDENTIFY_WAIT, ST_ENTER, ST_ENTER_WAIT, ST_EXIT, ST_EXIT_WAIT, ST_VERSION, ST_VERSION_WAIT,
    ST_SECTOR, ST_SECTOR_WAIT, ST_REQUEST, ST_REQUEST_WAIT, ST_LEN, ST_LEN_WAIT, ST_DATA, ST_DATA_WAIT, ST_START,
    ST_START_WAIT, ST_RUN, ST_DONE, ST_ERROR, ST_TIMEOUT
};

static struct {
    int verbose, delay, handshake, enter_transparent, exit_transparent, get_version, no_startup;
    char *port, *file;
    int update, startup;
} opt;

struct mcu {
    int fd, file_fd;
    off_t size;
    char version[25];
    signed char sector;
    char retry;
    uint8_t data_retry, err_cnt, timeouts;
    int state;
    pthread_mutex_t lock;
};

static const struct option long_options[] = {
    {"port", 1, NULL, 'i'}, {"file", 1, NULL, 'f'}, {"handshake", 0, NULL, 'c'}, {"get-version", 0, NULL, 'g'},
    {"enter-transparent", 0, NULL, 't'}, {"exit-transparent", 0, NULL, 'e'}, {"update", 0, NULL, 'u'},
    {"no-startup", 0, NULL, 'n'}, {"startup", 0, NULL, 's'}, {"ignore-hw-ver", 0, NULL, 'H'},
    {"ignore-fw-ver", 0, NULL, 'F'}, {"delay", 1, NULL, 'd'}, {"quiet", 0, NULL, 'q'}, {"verbose", 0, NULL, 'v'},
    {"help", 0, NULL, 'h'}, {NULL, 0, NULL, 0}
};

static uint8_t checksum(const uint8_t *buf, int len)
{
    const uint8_t *end = buf + len;
    uint8_t sum = 0;

    for (; buf != end; buf++)
        sum += *buf;
    return ~sum;
}

static void usage(char *name)
{
    char *slash = strrchr(name, '/');

    if (slash)
        name = slash + 1;
    printf("%s -- MCU fw update util\n\nUsage: %s [options]\n\nOptions:\n"
           "    -i --port          Input serial port, like /dev/ttyS1\n"
           "    -f --file          MCU binary firmware\n"
           "    -c --handshake     Handshake with mcu only\n"
           "    -g --get-version   Get mcu hw/fw version only, need handshake first!\n"
           "    -t --enter-transparent  Enter transparent mode\n"
           "    -e --exit-transparent   Exit transparent mode\n"
           "    -u --update        Switch to update fw workflow, auto startup when success\n"
           "    -n --no-startup    Not auto startup when success\n"
           "    -s --startup       Startup only, need handshake first!\n"
           "    -d --delay         Delay in microseconds between bytes\n"
           "    -q --quiet         Do not print debug info\n"
           "    -v --verbose       Print debug info\n"
           "    -h --help          Show this help\n", name, name);
}

/* -H and -F are accepted and change nothing; -h prints the usage only once every option is parsed. */
static void parse_args(int argc, char **argv)
{
    int help = 0, index = 0, c;

    while ((c = getopt_long(argc, argv, "cgtequvsnhi:f:HFd:", long_options, &index)) >= 0) {
        switch (c) {
        case 'h': help = 1; break;
        case 'd': opt.delay = atoi(optarg); break;
        case 'c': opt.handshake = 1; break;
        case 'f': opt.file = strdup(optarg); break;
        case 'e': opt.exit_transparent = 1; break;
        case 'g': opt.get_version = 1; break;
        case 's': opt.startup = 1; break;
        case 'n': opt.no_startup = 1; break;
        case 'i': opt.port = strdup(optarg); break;
        case 'q': opt.verbose--; break;
        case 'u': opt.update = 1; break;
        case 't': opt.enter_transparent = 1; break;
        case 'v': opt.verbose++; break;
        case 'H': case 'F': break;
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

static void set_state(struct mcu *mcu, int state, char retry)
{
    pthread_mutex_lock(&mcu->lock);
    __atomic_store_n(&mcu->state, state, __ATOMIC_RELAXED);
    mcu->retry = retry;
    pthread_mutex_unlock(&mcu->lock);
}

static int get_state(struct mcu *mcu)
{
    int state;

    pthread_mutex_lock(&mcu->lock);
    state = mcu->state;
    pthread_mutex_unlock(&mcu->lock);
    return state;
}

static void *usart_send_Process(void *arg)
{
    struct mcu *mcu = arg;
    /* + 1: a full sector-17 block puts its checksum at buf[0x4400], where stock's store lands in a dead
     * stack slot (programs/flash_tools.md) */
    uint8_t buf[0x4400 + 1];
    /* stock tests a register here it never set, the thread's ctid address: under qemu the write fails with
     * EFAULT, on the printer it is negative and skipped; no byte goes out either way (decode, r4) */
    int len = 0, i, n, state;
    char retry;

    for (;;) {
        pthread_mutex_lock(&mcu->lock);
        state = mcu->state;
        retry = mcu->retry;
        pthread_mutex_unlock(&mcu->lock);
        switch (state) {
        case ST_IDENTIFY:
            buf[0] = 0x75;
            len = 1;
            break;
        case ST_ENTER:
            buf[0] = 0x04, buf[1] = 0xfb;
            if (opt.verbose > 0)
                printf("%s: %s\n", SEND, "enter_transparent");
            len = 2;
            break;
        case ST_EXIT:
            buf[0] = 0x05, buf[1] = 0xfa;
            if (opt.verbose > 0)
                printf("%s: %s\n", SEND, "exit_transparent");
            len = 2;
            break;
        case ST_VERSION:
            buf[0] = 0x00, buf[1] = 0xff;
            if (opt.verbose > 0)
                printf("%s: %s\n", SEND, "get_version");
            len = 2;
            break;
        case ST_SECTOR:
            buf[0] = 0x03, buf[1] = 0xfc;
            if (opt.verbose > 0)
                printf("%s: %s\n", SEND, "get_sector_size");
            len = 2;
            break;
        case ST_REQUEST:
            buf[0] = 0x01, buf[1] = 0xfe;
            if (retry) {
                lseek(mcu->file_fd, 0, SEEK_SET);
                printf("%s: retry update, so lseek fw bin\n", SEND);
            }
            if (opt.verbose > 0)
                printf("%s: %s\n", SEND, "update_request");
            retry = 0;
            len = 2;
            break;
        case ST_LEN:
            memcpy(buf, &mcu->size, 4);
            buf[4] = checksum(buf, 4);
            if (opt.verbose > 0)
                printf("%s: %s\n", SEND, "app_len");
            len = 5;
            break;
        case ST_DATA:
            if (mcu->sector == 0)
                puts("invalid sector size!");
            /* sector 18..127 asks for more than buf holds: fortified read aborts, as stock's does */
            n = read(mcu->file_fd, buf, mcu->sector > 0 ? mcu->sector * 1024 : -4 * mcu->sector);
            /* stock passes -1 on to checksum(), which walks the stack until it faults; the same end without the
             * walk (programs/flash_tools.md) */
            if (n < 0)
                raise(SIGSEGV);
            if (n == 0) {
                if (opt.verbose > 0)
                    printf("%s: wait for mcu update done\n", SEND);
            } else {
                len = n + 1;
                buf[n] = checksum(buf, n);
            }
            break;
        case ST_START:
            buf[0] = 0x02, buf[1] = 0xfd;
            len = 2;
            break;
        case ST_RUN:
        case ST_DONE:
            pthread_exit((void *)0);
        case ST_ERROR:
            pthread_exit((void *)2);
        case ST_TIMEOUT:
            pthread_exit((void *)1);
        default:
            goto send;
        }
        set_state(mcu, state + 1, retry);
send:
        if (len > 0) {
/* stock never looks at these writes' results: a failed write goes unnoticed until the reply times out */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-result"
            if (opt.delay < 1) {
                write(mcu->fd, buf, len);
            } else {
                for (i = 0;;) {
                    write(mcu->fd, buf + i++, 1);
                    if (i == len)
                        break;
                    usleep(opt.delay);
                }
            }
#pragma GCC diagnostic pop
            len = 0;
        }
        usleep(100000);
    }
}

static int keep_char(uint8_t c)
{
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '_';
}

/* next and retry outlive each reply: a check that fails without a retry state stores the last next state again,
 * so a bad -e reply drops the state to 0 (decode, Failures and retries) */
static void *usart_rec_Process(void *arg)
{
    struct mcu *mcu = arg;
    struct timeval tv;
    fd_set set;
    /* + 25: a split version reply leaves up to 25 bytes before the next 0x400-byte read; stock's spill lands in
     * dead frame slots (programs/flash_tools.md) */
    uint8_t buf[0x400 + 25];
    const char *fmt, *retry_fmt, *step = NULL;
    int got = 0, need, count, next = 0, state, i;
    char retry = 0;
    /* stock's r9 holds the thread's stack size until the first read, so the first timeout before any reply
     * is judged as a zeroed reply (decode, The first timeout counts as a failed reply) */
    ssize_t n = 1;

    memset(buf, 0, sizeof(buf));
    for (;;) {
        for (;;) {
            FD_ZERO(&set);
            FD_SET(mcu->fd, &set);
            tv.tv_sec = 1;
            tv.tv_usec = 0;
            if (select(mcu->fd + 1, &set, NULL, NULL, &tv) < 1) {
                /* stock reads the state without the lock; a relaxed load is the same ldr, and defined
                 * (programs/flash_tools.md) */
                printf("%s: select time out, state = %d\n", REC, __atomic_load_n(&mcu->state, __ATOMIC_RELAXED));
                if (++mcu->timeouts > 2) {
                    pthread_mutex_lock(&mcu->lock);
                    mcu->state = ST_TIMEOUT;
                    pthread_mutex_unlock(&mcu->lock);
                    printf("%s: %s\n", REC, "timeout");
                    pthread_exit((void *)1);
                }
            } else {
                n = read(mcu->fd, buf + got, 0x400);
                mcu->timeouts = 0;
                state = get_state(mcu);
                count = n;
                if (state != ST_IDENTIFY_WAIT) {
                    need = state == ST_VERSION_WAIT ? 0x1a : 2;
                    got += n;
                    count = got;
                    if (got < need) {
                        printf("need more data, get %d, need len %d\n", got, need);
                        continue;
                    }
                }
                if (opt.verbose > 0) {
                    printf("rec: ");
                    for (i = 0; i < count; i++)
                        printf("0x%x, ", buf[i]);
                    putchar('\n');
                }
                got = 0;
                n = count;
            }
            if (n != 0)
                break;
        }

        state = get_state(mcu);
        fmt = "%s: %s fail\n";
        switch (state) {
        case ST_IDENTIFY_WAIT:
            step = "identify";
            if (buf[0] != 0x75)
                goto fail;
            next = opt.handshake ? ST_DONE : ST_VERSION;
            break;
        case ST_ENTER_WAIT:
            if (buf[0] == 0x75) {
                mcu->err_cnt = 0;
                if (opt.enter_transparent)
                    next = ST_DONE;
                goto unchanged;
            }
            step = "transparent_confirm";
            printf("%s: %s, err_cnt %d\n", REC, step, ++mcu->err_cnt);
            if (mcu->err_cnt > 2)
                goto fail;
            next = ST_ENTER;
            usleep(500000);
            break;
        case ST_EXIT_WAIT:
            if (buf[0] == 0x75) {
                if (opt.exit_transparent) {
                    next = ST_DONE;
                    break;
                }
            } else {
                step = "exit_transparent_confirm";
                if (++mcu->err_cnt > 2)
                    goto fail;
            }
unchanged:
            if (state != next)
                break;
            goto again;
        case ST_VERSION_WAIT:
            if (checksum(buf, 25) == buf[25]) {
                for (i = 0; i < 25; i++) {
                    mcu->version[i] = keep_char(buf[i]) ? buf[i] : '0';
                    putchar(mcu->version[i]);
                }
                putchar('\n');
                mcu->err_cnt = 0;
                next = opt.get_version ? ST_DONE : ST_SECTOR;
            } else {
                step = "version_confirm";
                if (++mcu->err_cnt > 2)
                    goto fail;
                next = ST_VERSION;
            }
            break;
        case ST_SECTOR_WAIT:
            if (buf[1] == checksum(buf, 1)) {
                mcu->err_cnt = 0;
                mcu->sector = buf[0];
                next = ST_REQUEST;
            } else {
                step = "sector_size_confirm";
                if (++mcu->err_cnt > 2)
                    goto fail;
                next = ST_SECTOR;
            }
            break;
        case ST_REQUEST_WAIT:
            step = "update_start";
            if (buf[1] != checksum(buf, 1) || buf[0] != 0x75)
                goto fail;
            next = ST_LEN;
            break;
        case ST_LEN_WAIT:
            if (buf[1] != checksum(buf, 1) || buf[0] != 0x75) {
                step = "app_len_confirm";
                if (++mcu->err_cnt < 3) {
                    next = ST_LEN;
                    break;
                }
                goto fail;
            }
            mcu->err_cnt = 0;
            next = ST_DATA;
            break;
        case ST_DATA_WAIT:
            step = "app_data_confirm";
            if (buf[1] == checksum(buf, 1)) {
                if (buf[0] == 0x20) {
                    next = opt.no_startup ? ST_DONE : ST_START;
                    break;
                }
                if (buf[0] != 0x1f) {
                    fmt = "%s: %s, flash fail\n";
                    if (buf[0] != 0x21) {
                        next = ST_DATA;
                        break;
                    }
                    goto fail;
                }
                fmt = "%s: retry_cnt %d, no ack\n";
                retry_fmt = "%s: %s, no ack, retry...\n";
            } else {
                fmt = "%s: retry_cnt %d, checksum fail\n";
                retry_fmt = "%s: %s, checksum fail, retry...\n";
            }
            if (++mcu->data_retry < 3) {
                printf(retry_fmt, REC, step);
                retry = 1;
                next = ST_REQUEST;
                break;
            }
            next = ST_ERROR;
            printf(fmt, REC, mcu->data_retry);
            break;
        case ST_START_WAIT:
            if (buf[1] == checksum(buf, 1) && buf[0] == 0x75) {
                mcu->err_cnt = 0;
                next = ST_RUN;
            } else {
                step = "start_app";
                if (++mcu->err_cnt > 2)
                    goto fail;
                next = ST_START;
            }
            break;
        default:
            next = state;
            goto stored;
        }
        goto store;
fail:
        next = ST_ERROR;
        printf(fmt, REC, step);
store:
        set_state(mcu, next, retry);
stored:
        if (next == ST_ERROR) {
            printf("%s: %s\n", REC, "error");
            pthread_exit((void *)2);
        }
        if (next == ST_RUN)
            printf("%s: %s\n", REC, "app_run");
        else if (next != ST_DONE)
            goto again;
        pthread_exit((void *)0);
again:
        n = 0;
        memset(buf, 0, sizeof(buf));
    }
}

int main(int argc, char **argv)
{
    struct mcu *mcu;
    struct termios tio;
    pthread_t send_thread, rec_thread;
    void *send_ret = (void *)-1, *rec_ret;

    parse_args(argc, argv);
    mcu = calloc(1, sizeof(*mcu));
    if (!mcu) {
        puts("calloc fail!");
        return -12;
    }
    if (!opt.port || (mcu->fd = open(opt.port, O_RDWR)) < 0) {
        if (opt.port)
            printf("Fail to Open %s device\n", opt.port);
        mcu->fd = -1;
        goto out;
    }
    tcgetattr(mcu->fd, &tio);
    tcflush(mcu->fd, TCIOFLUSH);
    cfsetospeed(&tio, B115200);
    cfsetispeed(&tio, B115200);
    tcsetattr(mcu->fd, TCSANOW, &tio);
    tio.c_cc[VTIME] = 1;
    tio.c_cc[VMIN] = 0;
    /* stock's masks, PARENB left as it was */
    tio.c_cflag = (tio.c_cflag & ~(CSIZE | CSTOPB | PARODD)) | CS8;
    tio.c_lflag &= ~(ISIG | ICANON | ECHO | ECHOE);
    tio.c_iflag &= ~(INPCK | INLCR | IGNCR | ICRNL | IXON | IXOFF);
    tio.c_oflag &= ~(ONLCR | OCRNL | OFILL | OFDEL | NLDLY);
    tcsetattr(mcu->fd, TCSANOW, &tio);
    tcflush(mcu->fd, TCIOFLUSH);
    if (opt.handshake)
        mcu->state = ST_IDENTIFY;
    if (opt.get_version)
        mcu->state = ST_VERSION;
    if (opt.update)
        mcu->state = ST_SECTOR;
    if (opt.startup)
        mcu->state = ST_START;
    if (opt.enter_transparent)
        mcu->state = ST_ENTER;
    if (opt.exit_transparent)
        mcu->state = ST_EXIT;
    else if (!opt.handshake && !opt.get_version && !opt.startup && !opt.enter_transparent) {
        if (!opt.file)
            goto out;
        mcu->file_fd = open(opt.file, O_RDONLY);
        if (mcu->file_fd < 0) {
            printf("Fail to Open %s\n", opt.file);
            goto out;
        }
        mcu->retry = 0;
        mcu->size = lseek(mcu->file_fd, 0, SEEK_END);
        if (opt.verbose > 0)
            printf("%s: size is %ld\n", "fw_init", mcu->size);
        lseek(mcu->file_fd, 0, SEEK_SET);
    }
    pthread_mutex_init(&mcu->lock, NULL);
    pthread_create(&send_thread, NULL, usart_send_Process, mcu);
    pthread_create(&rec_thread, NULL, usart_rec_Process, mcu);
    pthread_join(send_thread, &send_ret);
    pthread_join(rec_thread, &rec_ret);
    if (opt.verbose > 0)
        printf("usart_sent_retval: %d, usart_rec_retval: %d\n", (int)(intptr_t)send_ret, (int)(intptr_t)rec_ret);
out:
    free(opt.file);
    free(opt.port);
    if (mcu->fd >= 0)
        close(mcu->fd);
    /* file_fd stays 0 from calloc when no image was opened, so stock closes stdin here */
    if (mcu->file_fd >= 0)
        close(mcu->file_fd);
    pthread_mutex_destroy(&mcu->lock);
    free(mcu);
    return (int)(intptr_t)send_ret;
}
