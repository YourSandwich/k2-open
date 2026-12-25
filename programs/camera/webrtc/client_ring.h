/* Loops over the rings of webrtc's clients and of what waits for them, beside those of ring.h. GPLv3. */
#ifndef CLIENT_RING_H
#define CLIENT_RING_H

#include "ring.h"

/* As RING_RECORD, but it keeps the link in a variable: other code in a file without optimisation. */
#define RING_RECORD_OF(link, type, name)                          \
    ({                                                            \
        const __typeof__(((type *)0)->name) *link_kept = (link); \
        (type *)((char *)link_kept - offsetof(type, name));       \
    })

#define RING_EACH_OF(record, ring, name)                                                        \
    for (record = RING_RECORD_OF((ring)->next, __typeof__(*record), name); &record->name != (ring); \
         record = RING_RECORD_OF(record->name.next, __typeof__(*record), name))

/* The loop's body may take record out: following is read before it. */
#define RING_EACH_OF_TAKING(record, following, ring, name)                                      \
    for (record = RING_RECORD_OF((ring)->next, __typeof__(*record), name),                      \
        following = RING_RECORD_OF(record->name.next, __typeof__(*record), name);               \
         &record->name != (ring);                                                               \
         record = following, following = RING_RECORD_OF(following->name.next, __typeof__(*following), name))

#define RING_EACH_OF_BACKWARDS(record, ring, name)                                              \
    for (record = RING_RECORD_OF((ring)->prev, __typeof__(*record), name); &record->name != (ring); \
         record = RING_RECORD_OF(record->name.prev, __typeof__(*record), name))

#endif
