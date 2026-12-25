/* The clock object for the C files, from master-server 1.1.8.0's untagged clock and time file (0x1af380): a table of
 * functions. Names are ours. GPLv3. */
#ifndef TIMEUTILS_H
#define TIMEUTILS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct TimeUtils {
    long long (*systemSeconds)(struct TimeUtils *self);
    long long (*systemMs)(struct TimeUtils *self);
    long long (*systemUs)(struct TimeUtils *self);
    long long (*steadyUs)(struct TimeUtils *self);
    long long (*steadySeconds)(struct TimeUtils *self);
    unsigned long long (*nowMs)(struct TimeUtils *self); /* steady */
    long long (*start)(struct TimeUtils *self);          /* steadyUs again */
    float (*elapsed)(struct TimeUtils *self, unsigned long start, unsigned long end);
    const char *(*text)(struct TimeUtils *self, long long us, const char *format); /* strftime's format, then ".mmm" */
} TimeUtils;

#ifndef __cplusplus
_Static_assert(offsetof(TimeUtils, nowMs) == 0x14, "stock offset");
_Static_assert(sizeof(TimeUtils) == 0x24, "stock size (0x1af4e0)");
#endif

TimeUtils *TimeUtilsCreate(void);         /* 0x1af4e0 */
void TimeUtilsDestroy(TimeUtils *utils);  /* 0x1af55c */

#ifdef __cplusplus
}
#endif

#endif
