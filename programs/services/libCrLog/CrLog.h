/* The calls of Creality's older logger libCrLog.so. The functions' names are the library's own, the levels' are in the texts it and its
   callers print. GPLv3. */
#ifndef CRLOG_H
#define CRLOG_H

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>

enum { CRLOG_DEFAULT, CRLOG_DEBUG, CRLOG_INFO, CRLOG_WARNING, CRLOG_ERROR };

int CrLogOpen(const char *folder, const char *name); /* <folder><name>.log; the folder ends with a slash */
int CrLogWrite(int level, const char *text, int length);
int CrLogClose(void);
int CrLogRecreate(void);
int CrLogLock(void);
int CrLogUnLock(void);

void SetLogLevel(int level);
int GetLogLevel(void);
void SetLogFileNum(int number);
int GetLogFileNum(void);
void SetSingleLogFileSize(int megabytes);
int GetSingleLogFileSize(void);
void SetAsyncLog(bool on);
bool IsAsyncLog(void);

int CrPthreadMutexInit(pthread_mutex_t *mutex, const pthread_mutexattr_t *attributes);
int CrPthreadMutexLock(pthread_mutex_t *mutex);
int CrPthreadMutexUnLock(pthread_mutex_t *mutex);
int CrPthreadMutexDestroy(pthread_mutex_t *mutex);

/* What a caller's log line is made of: one line into its own static text; file and line are the place in stock's source. */
#define CRLOG(text, level, file, line, format, ...) \
    do { \
        if (GetLogLevel() <= CRLOG_##level) { \
            CrLogLock(); \
            memset(text, 0, sizeof(text)); \
            snprintf(text, sizeof(text), "[%s]-[%s](%d) " format "\n", #level, file, line, ##__VA_ARGS__); \
            CrLogWrite(CRLOG_##level, text, strlen(text)); \
            CrLogUnLock(); \
        } \
    } while (0)

#endif
