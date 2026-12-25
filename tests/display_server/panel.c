/* Stands in for the panel and the touch device: /dev/fb0 is the file /out/panel, 480 x 800 with 32 bits, and
 * touches are read from the pipe /out/touch. Each message the program sends and each shared memory it opens is a line in
 * /out/sent. Preloaded into display-server by pages.py. GPLv3. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/msg.h>
#include <unistd.h>

enum { WIDTH = 480, HEIGHT = 800, BYTES = WIDTH * 4 * HEIGHT };

static int panel = -1;

static void Note(const char *line, size_t length)
{
    static int (*open_file)(const char *, int, ...);
    if (open_file == NULL) {
        open_file = (int (*)(const char *, int, ...))dlsym(RTLD_NEXT, "open");
    }
    int fd = open_file("/out/sent", O_WRONLY | O_CREAT | O_APPEND, 0600);
    if (fd >= 0) {
        if (write(fd, line, length) != (ssize_t)length) {
            _exit(3);
        }
        close(fd);
    }
}

int open(const char *path, int flags, ...)
{
    static int (*next)(const char *, int, ...);
    if (next == NULL) {
        next = (int (*)(const char *, int, ...))dlsym(RTLD_NEXT, "open");
    }
    va_list args;
    va_start(args, flags);
    int mode = flags & O_CREAT ? va_arg(args, int) : 0;
    va_end(args);
    if (strcmp(path, "/dev/fb0") == 0) {
        panel = next("/out/panel", O_RDWR | O_CREAT, 0600);
        return ftruncate(panel, BYTES) == 0 ? panel : -1;
    }
    if (strcmp(path, "/dev/input/event0") == 0 || strcmp(path, "/run/k2-touch") == 0) { /* the second one: linux/ */
        return next("/out/touch", O_RDWR | O_NONBLOCK);
    }
    return next(path, flags, mode);
}

int ioctl(int fd, unsigned long request, ...)
{
    static int (*next)(int, unsigned long, ...);
    if (next == NULL) {
        next = (int (*)(int, unsigned long, ...))dlsym(RTLD_NEXT, "ioctl");
    }
    va_list args;
    va_start(args, request);
    void *arg = va_arg(args, void *);
    va_end(args);
    if (fd == panel && request == FBIOGET_FSCREENINFO) {
        struct fb_fix_screeninfo *fix = arg;
        memset(fix, 0, sizeof(*fix));
        fix->smem_len = BYTES;
        fix->line_length = WIDTH * 4;
        return 0;
    }
    if (fd == panel && request == FBIOGET_VSCREENINFO) {
        struct fb_var_screeninfo *var = arg;
        memset(var, 0, sizeof(*var));
        var->xres = var->xres_virtual = WIDTH;
        var->yres = var->yres_virtual = HEIGHT;
        var->bits_per_pixel = 32;
        return 0;
    }
    return next(fd, request, arg);
}

/* the frame of master_server/include/MsgFrame.h: type, sender, number, length, data */
int msgsnd(int queue, const void *message, size_t size, int flags)
{
    static int (*next)(int, const void *, size_t, int);
    if (next == NULL) {
        next = (int (*)(int, const void *, size_t, int))dlsym(RTLD_NEXT, "msgsnd");
    }
    const int *frame = message;
    const unsigned char *data = (const unsigned char *)&frame[4];
    char line[2 * 0x2000 + 32];
    int length = snprintf(line, sizeof(line), "message %d ", frame[2]);
    for (unsigned int i = 0; i < (unsigned int)frame[3] && i < 0x2000; i++) {
        length += snprintf(&line[length], 3, "%02x", data[i]);
    }
    line[length++] = '\n';
    Note(line, length);
    return next(queue, message, size, flags);
}

int shm_open(const char *name, int flags, mode_t mode)
{
    static int (*next)(const char *, int, mode_t);
    if (next == NULL) {
        next = (int (*)(const char *, int, mode_t))dlsym(RTLD_NEXT, "shm_open");
    }
    char line[256];
    int length = snprintf(line, sizeof(line), "memory %s\n", name);
    Note(line, length < (int)sizeof(line) ? length : (int)sizeof(line) - 1);
    return next(name, flags, mode);
}
