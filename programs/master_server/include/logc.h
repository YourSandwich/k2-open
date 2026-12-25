/* Creality's logger, exported by the unit's /usr/lib/libfmtlog-wrapper.so (logcImpl, FUNC 736 B). No upstream
 * header exists; the declaration follows master-server's calls: level, "Dir/File.c:line", format, arguments. */
#ifndef LOGC_H
#define LOGC_H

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

#ifdef __cplusplus
}
#endif

#endif
