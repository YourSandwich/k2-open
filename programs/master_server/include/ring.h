/* A ring of records. Each record carries a link; the ring itself is a link too, before the first record and after the last.
 * master-server's C files share it, and at -O0 each file has its own copies (gcode_point.c 0x29080-0x29184, PrintControl.c
 * 0xa12c0-0xa143c). A record taken out by ring_take points nowhere, one taken out by ring_take_clear at itself, and one of
 * webrtc's taken out by ring_take_marked at two addresses that hold nothing. */
#ifndef RING_H
#define RING_H

#include <stddef.h>

struct ring_link {
    struct ring_link *next;
    struct ring_link *prev;
};

/* The record of a type whose link of that name this is. */
#define RING_RECORD(link, type, name) ((type *)((char *)(link) - offsetof(type, name)))

#define RING_EACH_LINK(link, ring) for (link = (ring)->next; link != (ring); link = link->next)

/* The loop's body may take link out: following is read before it. */
#define RING_EACH_LINK_TAKING(link, following, ring)                                                       \
    for (link = (ring)->next, following = link->next; link != (ring); link = following, following = link->next)

#define RING_EACH(record, ring, name)                                                                      \
    for (record = RING_RECORD((ring)->next, __typeof__(*record), name); &record->name != (ring);           \
         record = RING_RECORD(record->name.next, __typeof__(*record), name))

/* The loop's body may take record out: following is read before it. */
#define RING_EACH_TAKING(record, following, ring, name)                                                    \
    for (record = RING_RECORD((ring)->next, __typeof__(*record), name),                                    \
        following = RING_RECORD(record->name.next, __typeof__(*record), name);                             \
         &record->name != (ring);                                                                          \
         record = following, following = RING_RECORD(following->name.next, __typeof__(*following), name))

static inline void ring_clear(struct ring_link *ring)
{
    ring->next = ring;
    ring->prev = ring;
}

static inline void ring_put_between(struct ring_link *link, struct ring_link *before, struct ring_link *after)
{
    after->prev = link;
    link->next = after;
    link->prev = before;
    before->next = link;
}

static inline void ring_put_first(struct ring_link *link, struct ring_link *ring)
{
    ring_put_between(link, ring, ring->next);
}

static inline void ring_put_last(struct ring_link *link, struct ring_link *ring)
{
    ring_put_between(link, ring->prev, ring);
}

static inline void ring_close_gap(struct ring_link *before, struct ring_link *after)
{
    after->prev = before;
    before->next = after;
}

static inline void ring_take(struct ring_link *link)
{
    ring_close_gap(link->prev, link->next);
    link->next = NULL;
    link->prev = NULL;
}

static inline void ring_take_clear(struct ring_link *link)
{
    ring_close_gap(link->prev, link->next);
    ring_clear(link);
}

static inline void ring_take_marked(struct ring_link *link)
{
    ring_close_gap(link->prev, link->next);
    link->next = (struct ring_link *)0x100100;
    link->prev = (struct ring_link *)0x200200;
}

static inline int ring_is_empty(const struct ring_link *ring)
{
    return ring->next == ring;
}

#endif
