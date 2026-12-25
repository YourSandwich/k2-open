/* An event that threads wait for: master-server 1.1.8.0's utils/std_event_signal.c. GPLv3. */
#ifndef STD_EVENT_SIGNAL_H
#define STD_EVENT_SIGNAL_H

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>

typedef struct EventSignal {
    pthread_mutex_t mutex;
    unsigned int flags;
    pthread_cond_t cond;
    bool set;
    void (*raise)(struct EventSignal *self);
    void (*raiseFlags)(struct EventSignal *self, unsigned int flags);
    void (*raiseWhenAll)(struct EventSignal *self, unsigned int flags, unsigned int all); /* once the flags are all */
    void (*raiseOnly)(struct EventSignal *self, unsigned int flags); /* these flags instead of those set */
    int (*wait)(struct EventSignal *self, int timeoutMs); /* the flags, -1 when the time is over */
    void (*destroy)(struct EventSignal *self);
} EventSignal;

#ifndef __cplusplus
_Static_assert(offsetof(EventSignal, flags) == 0x18, "stock offset");
_Static_assert(offsetof(EventSignal, cond) == 0x20, "stock offset");
_Static_assert(offsetof(EventSignal, set) == 0x50, "stock offset");
_Static_assert(offsetof(EventSignal, wait) == 0x64, "stock offset");
#endif

int EventSignalInit(EventSignal *signal); /* 0x1ad3e0 */

#endif
