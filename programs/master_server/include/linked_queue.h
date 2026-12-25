/* A list with a head, first in first out: master-server 1.1.8.0's untagged file from 0x1b28f4. Its file and its names are
 * not known, these are ours. GPLv3. */
#ifndef LINKED_QUEUE_H
#define LINKED_QUEUE_H

#include <stdbool.h>

#include "ring.h"

typedef struct QueueNode {
    struct ring_link link;
    void *data;
} QueueNode;

typedef struct LinkedQueue {
    struct ring_link nodes;
    int count;
} LinkedQueue;

typedef int (*QueueMatch)(void *key, void *data); /* 0 for a match, as strcmp */

void LinkedQueueInit(LinkedQueue *queue);                 /* 0x1b2910 */
void LinkedQueuePutFirst(LinkedQueue *queue, void *data); /* 0x1b2924 */
void LinkedQueuePutLast(LinkedQueue *queue, void *data);  /* 0x1b295c */
QueueNode *LinkedQueueTakeFirst(LinkedQueue *queue);      /* 0x1b2998: the caller frees it; NULL when empty */
QueueNode *LinkedQueueTakeLast(LinkedQueue *queue);       /* 0x1b29cc: the same */
void *LinkedQueueFirst(LinkedQueue *queue);               /* 0x1b2a04: its data, NULL when empty */
void *LinkedQueueLast(LinkedQueue *queue);                /* 0x1b2a18 */
int LinkedQueueCount(LinkedQueue *queue);                 /* 0x1b2a30 */
bool LinkedQueueIsEmpty(LinkedQueue *queue);              /* 0x1b2a38 */
void LinkedQueueClear(LinkedQueue *queue);                /* 0x1b2a4c: frees nodes and data */
void LinkedQueueDestroy(LinkedQueue *queue);              /* 0x1b2a94 */
void LinkedQueueForEach(LinkedQueue *queue, void (*call)(void *data));       /* 0x1b2a98 */
QueueNode *LinkedQueueFind(LinkedQueue *queue, void *key, QueueMatch match); /* 0x1b2ac0 */
void LinkedQueueInsert(LinkedQueue *queue, void *data, size_t index);        /* 0x1b2b04 */
int LinkedQueueRemove(LinkedQueue *queue, void *key, QueueMatch match);      /* 0x1b2b60: 1 when one was removed */
int LinkedQueueRemoveAll(LinkedQueue *queue, void *key, QueueMatch match);   /* 0x1b2bc8: how many */

#endif
