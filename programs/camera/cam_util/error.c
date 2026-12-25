// Messages with the text of errno, to stderr or to syslog. Nothing in cam_util calls them.
// Matches Creality's cam_util 1.1.8.0, 0x12b14-0x12df7. The functions have the form of those in W. R. Stevens' books, whose
// names they carry here; stock is stripped.
// SPDX-License-Identifier: GPL-3.0-or-later
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>

#define MAXLINE 4096

int debug = 1; // 0 sends the messages of the log_ functions to syslog

static void err_doit(int errnoflag, const char *fmt, va_list ap)
{
    char buf[MAXLINE];
    int errno_save = errno;
    vsprintf(buf, fmt, ap);
    if (errnoflag) {
        sprintf(buf + strlen(buf), ": [%d]%s.", errno_save, strerror(errno_save));
    }
    strcat(buf, "\n");
    fflush(stdout);
    fputs(buf, stderr);
    fflush(NULL);
}

static void log_doit(int errnoflag, const char *fmt, va_list ap)
{
    char buf[MAXLINE];
    int errno_save = errno;
    vsprintf(buf, fmt, ap);
    if (errnoflag) {
        sprintf(buf + strlen(buf), ": [%d]%s.", errno_save, strerror(errno_save));
    }
    strcat(buf, "\n");
    if (debug) {
        fflush(stdout);
        fputs(buf, stderr);
        fflush(stderr);
    } else {
        syslog(LOG_ERR, "%s", buf);
    }
}

void err_quit(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    err_doit(0, fmt, ap);
    va_end(ap);
    exit(1);
}

void err_sys(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    err_doit(1, fmt, ap);
    va_end(ap);
    exit(1);
}

void err_dump(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    err_doit(1, fmt, ap);
    va_end(ap);
    abort();
}

void err_msg(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    err_doit(0, fmt, ap);
    va_end(ap);
}

void err_ret(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    err_doit(1, fmt, ap);
    va_end(ap);
    exit(1);
}

void log_sys(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    log_doit(1, fmt, ap);
    va_end(ap);
    exit(2);
}

void log_msg(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    log_doit(0, fmt, ap);
    va_end(ap);
}

void log_quit(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    log_doit(0, fmt, ap);
    va_end(ap);
    exit(2);
}
