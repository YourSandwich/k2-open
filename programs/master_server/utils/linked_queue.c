/* A list with a head, first in first out. Its name in stock is not known. GPLv3. */
#include "linked_queue.h"

#include <stdlib.h>

void LinkedQueueInit(LinkedQueue *queue)
{
    ring_clear(&queue->nodes);
    queue->count = 0;
}

void LinkedQueuePutFirst(LinkedQueue *queue, void *data)
{
    QueueNode *node = malloc(sizeof(QueueNode));

    node->data = data;
    ring_put_first(&node->link, &queue->nodes);
    queue->count++;
}

void LinkedQueuePutLast(LinkedQueue *queue, void *data)
{
    QueueNode *node = malloc(sizeof(QueueNode));

    node->data = data;
    ring_put_last(&node->link, &queue->nodes);
    queue->count++;
}

QueueNode *LinkedQueueTakeFirst(LinkedQueue *queue)
{
    QueueNode *node;

    if (ring_is_empty(&queue->nodes))
        return NULL;
    node = RING_RECORD(queue->nodes.next, QueueNode, link);
    ring_take(&node->link);
    queue->count--;
    return node;
}

QueueNode *LinkedQueueTakeLast(LinkedQueue *queue)
{
    QueueNode *node;

    if (ring_is_empty(&queue->nodes))
        return NULL;
    node = RING_RECORD(queue->nodes.prev, QueueNode, link);
    ring_take(&node->link);
    queue->count--;
    return node;
}

void *LinkedQueueFirst(LinkedQueue *queue)
{
    if (ring_is_empty(&queue->nodes))
        return NULL;
    return RING_RECORD(queue->nodes.next, QueueNode, link)->data;
}

void *LinkedQueueLast(LinkedQueue *queue)
{
    if (ring_is_empty(&queue->nodes))
        return NULL;
    return RING_RECORD(queue->nodes.prev, QueueNode, link)->data;
}

int LinkedQueueCount(LinkedQueue *queue)
{
    return queue->count;
}

bool LinkedQueueIsEmpty(LinkedQueue *queue)
{
    return ring_is_empty(&queue->nodes);
}

void LinkedQueueClear(LinkedQueue *queue)
{
    struct ring_link *link;
    struct ring_link *next;

    RING_EACH_LINK_TAKING(link, next, &queue->nodes) {
        QueueNode *node = RING_RECORD(link, QueueNode, link);

        ring_take(link);
        free(node->data);
        free(node);
    }
    queue->count = 0;
}

void LinkedQueueDestroy(LinkedQueue *queue)
{
    LinkedQueueClear(queue);
}

void LinkedQueueForEach(LinkedQueue *queue, void (*call)(void *data))
{
    struct ring_link *link;

    RING_EACH_LINK(link, &queue->nodes) {
        QueueNode *node = RING_RECORD(link, QueueNode, link);

        call(node->data);
    }
}

QueueNode *LinkedQueueFind(LinkedQueue *queue, void *key, QueueMatch match)
{
    struct ring_link *link;

    RING_EACH_LINK(link, &queue->nodes) {
        QueueNode *node = RING_RECORD(link, QueueNode, link);

        if (match(key, node->data) == 0)
            return node;
    }
    return NULL;
}

void LinkedQueueInsert(LinkedQueue *queue, void *data, size_t index)
{
    struct ring_link *before = &queue->nodes;
    QueueNode *node;

    if (index > (size_t)queue->count)
        return;
    for (size_t i = 0; i < index; i++)
        before = before->next;
    node = malloc(sizeof(QueueNode));
    node->data = data;
    ring_put_first(&node->link, before);
    queue->count++;
}

int LinkedQueueRemove(LinkedQueue *queue, void *key, QueueMatch match)
{
    struct ring_link *link;
    struct ring_link *next;

    RING_EACH_LINK_TAKING(link, next, &queue->nodes) {
        QueueNode *node = RING_RECORD(link, QueueNode, link);

        if (match(key, node->data) == 0) {
            ring_take(link);
            free(node);
            queue->count--;
            return 1;
        }
    }
    return 0;
}

int LinkedQueueRemoveAll(LinkedQueue *queue, void *key, QueueMatch match)
{
    struct ring_link *link;
    struct ring_link *next;
    int removed = 0;

    RING_EACH_LINK_TAKING(link, next, &queue->nodes) {
        QueueNode *node = RING_RECORD(link, QueueNode, link);

        if (match(key, node->data) == 0) {
            ring_take(link);
            free(node);
            queue->count--;
            removed++;
        }
    }
    return removed;
}
