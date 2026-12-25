/* A ring of fixed blocks, which the auto-print mode fills with gcode. The file is a finding: SaveFile.c behind it starts at a
 * multiple of 8, this code does not. Its name and folder are ours. master-server 1.1.8.0, 0x2bd04-0x2bf68. GPLv3. */
#include "CircularQueue.h"

#include <string.h>

int CircularQueueInit(CircularQueue *queue, CircularQueueItem *items, unsigned int capacity)
{
    queue->items = items;
    queue->capacity = capacity;
    queue->read = 0;
    queue->write = 0;
    return 0;
}

int CircularQueueFreeSpace(CircularQueue *queue)
{
    if (queue->write > queue->read) {
        return queue->capacity - queue->write + queue->read - 1;
    }
    return queue->read - queue->write - 1;
}

int CircularQueuePush(CircularQueue *queue, CircularQueueItem item)
{
    if ((queue->write + 1) % queue->capacity == queue->read) {
        return -1;
    }
    memset(&queue->items[queue->write], 0, sizeof(CircularQueueItem));
    memcpy(&queue->items[queue->write], &item, sizeof(CircularQueueItem));
    queue->write = (queue->write + 1) % queue->capacity;
    return 0;
}

int CircularQueuePop(CircularQueue *queue, CircularQueueItem *item)
{
    if (queue->read == queue->write) {
        return -1;
    }
    *item = queue->items[queue->read];
    queue->read = (queue->read + 1) % queue->capacity;
    return 0;
}
