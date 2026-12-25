/* A ring of fixed blocks, for the auto-print mode. Names are ours: stock is stripped. GPLv3. */
#ifndef CIRCULARQUEUE_H
#define CIRCULARQUEUE_H

typedef struct CircularQueueItem {
    unsigned char bytes[100];
} CircularQueueItem;

typedef struct CircularQueue {
    unsigned int read;
    unsigned int write;
    unsigned int capacity; /* one slot stays free: full is write + 1 == read */
    CircularQueueItem *items;
} CircularQueue;

int CircularQueueInit(CircularQueue *queue, CircularQueueItem *items, unsigned int capacity); /* 0x2bd04 */
int CircularQueueFreeSpace(CircularQueue *queue);                                             /* 0x2bd60 */
int CircularQueuePush(CircularQueue *queue, CircularQueueItem item); /* 0x2bdd8: -1 when full */
int CircularQueuePop(CircularQueue *queue, CircularQueueItem *item); /* 0x2bec8: -1 when empty */

#endif
