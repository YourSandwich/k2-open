/* The log lines of webrtc's signalling and connections, through Creality's older logger. line is the place in stock's source. */
#ifndef LOG_H
#define LOG_H

#include <stdio.h>
#include <string.h>
#include <strings.h>

#ifdef __cplusplus
extern "C" {
#endif
#include "CrLog.h"
#ifdef __cplusplus
}
#endif

static char log_text[2048];

#define LOG(level, line, format, ...) \
    do { \
        if (GetLogLevel() <= CRLOG_##level) { \
            CrLogLock(); \
            bzero(log_text, sizeof(log_text)); \
            snprintf(log_text, sizeof(log_text), "[%s]-[%s](%d) " format, #level, __FILE__, line, ##__VA_ARGS__); \
            CrLogWrite(CRLOG_##level, log_text, strlen(log_text)); \
            CrLogUnLock(); \
        } \
    } while (0)

#endif
