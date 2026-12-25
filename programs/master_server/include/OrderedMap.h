/* A sorted map over a red-black tree, one of master-server 1.1.8.0's helpers without a name of its own. The names are
 * made up. GPLv3. */
#ifndef ORDERED_MAP_H
#define ORDERED_MAP_H

typedef struct OrderedMap OrderedMap;

typedef struct MapEntry {
    void *key;
    void *value;
} MapEntry;

typedef struct MapIterator {
    struct rb_node *node; /* NULL behind the last entry */
} MapIterator;

/* compare: below 0, 0 or above 0 as a lies before, on or behind b; NULL compares keys that point to an int. */
OrderedMap *OrderedMapCreate(int (*compare)(void *a, void *b)); /* 0x1ada90 */
void OrderedMapDestroy(OrderedMap *map);                        /* 0x1adacc: keys and values stay */
void OrderedMapInit(OrderedMap *map);                           /* 0x1ad84c: empty, its compare function stays */
int OrderedMapInsert(OrderedMap *map, void *key, void *value);  /* 0x1ad85c: replaces the value of a key it has; -1 without memory */
void *OrderedMapGet(OrderedMap *map, void *key);                /* 0x1ad90c: the value */
int OrderedMapErase(OrderedMap *map, void *key);                /* 0x1ad954: -1 when it is not there */
void OrderedMapClear(OrderedMap *map);                          /* 0x1ad9c0 */
int OrderedMapCount(OrderedMap *map);                           /* 0x1ad9f4 */
MapEntry *OrderedMapFind(OrderedMap *map, void *key);           /* 0x1ada20 */

MapIterator OrderedMapBegin(OrderedMap *map);    /* 0x1ad9fc */
MapIterator OrderedMapEnd(OrderedMap *map);      /* 0x1ada08 */
MapEntry *OrderedMapEntryOf(MapIterator *iterator); /* 0x1ada10 */
void OrderedMapNext(MapIterator *iterator);      /* 0x1ada6c */

#endif
