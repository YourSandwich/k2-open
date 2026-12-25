/* Creality's logger as its programs call it: a printf format, the place in the source and a level go to fmtlog. */
#ifndef LOGC_H
#define LOGC_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void logcImpl(int level, const char *location, const char *format, ...);
void logcSetLogLevel(int level);
void logcSetFileName(const char *directory, const char *name);
void logcSetHeaderPattern(const char *pattern);
void logcSetThreadName(const char *name);
void logcStartPollingThread(int64_t intervalNs);
void logcStopPollingThread(void);
void logcPoll(bool forceFlush);
void logcSetFlushBufSize(uint32_t bytes);
int logcSetRollingRule(uint8_t hours, uint8_t count);
void logcSetSingleLogFileSize(uint32_t megabytes);
void logcSetLogFileNum(int count);

#ifdef __cplusplus
}
#endif

#endif
