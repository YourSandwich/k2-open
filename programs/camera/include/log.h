/* The log lines of the camera programs, through Creality's older logger. A source names its file in LOG_FILE; line is the place in
   stock's source. GPLv3. */
#ifndef LOG_H
#define LOG_H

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
            snprintf(log_text, sizeof(log_text), "[%s]-[%s](%d) " format "\n", #level, LOG_FILE, line, ##__VA_ARGS__); \
            CrLogWrite(CRLOG_##level, log_text, strlen(log_text)); \
            CrLogUnLock(); \
        } \
    } while (0)

#endif
