/* Stock never runs this: a sorted map over a red-black tree, only for MultiColorControl.c. GPLv3. */
#include "OrderedMap.h"

#include <stdlib.h>

#include "rbtree.h"

struct OrderedMap {
    struct rb_root tree;
    int count;
    int (*compare)(void *a, void *b);
};

typedef struct MapNode {
    MapEntry entry;
    struct rb_node node;
} MapNode;

static int CompareInts(void *a, void *b)
{
    int first = *(int *)a;
    int second = *(int *)b;
    if (first < second) {
        return -1;
    }
    return first > second;
}

void OrderedMapInit(OrderedMap *map)
{
    map->tree.rb_node = NULL;
    map->count = 0;
}

int OrderedMapInsert(OrderedMap *map, void *key, void *value)
{
    struct rb_node **next = &map->tree.rb_node;
    struct rb_node *parent = NULL;
    while (*next != NULL) {
        MapNode *node = rb_entry(*next, MapNode, node);
        parent = *next;
        int order = map->compare(key, node->entry.key);
        if (order < 0) {
            next = &(*next)->rb_left;
        } else if (order > 0) {
            next = &(*next)->rb_right;
        } else {
            node->entry.value = value;
            return 0;
        }
    }
    MapNode *node = malloc(sizeof(MapNode));
    if (node == NULL) {
        return -1;
    }
    node->entry.key = key;
    node->entry.value = value;
    rb_link_node(&node->node, parent, next);
    rb_insert_color(&node->node, &map->tree);
    map->count++;
    return 0;
}

void *OrderedMapGet(OrderedMap *map, void *key)
{
    struct rb_node *next = map->tree.rb_node;
    while (next != NULL) {
        MapNode *node = rb_entry(next, MapNode, node);
        int order = map->compare(key, node->entry.key);
        if (order < 0) {
            next = next->rb_left;
        } else if (order > 0) {
            next = next->rb_right;
        } else {
            return node->entry.value;
        }
    }
    return NULL;
}

int OrderedMapErase(OrderedMap *map, void *key)
{
    struct rb_node *next = map->tree.rb_node;
    while (next != NULL) {
        int order = map->compare(key, rb_entry(next, MapNode, node)->entry.key);
        if (order < 0) {
            next = next->rb_left;
        } else if (order > 0) {
            next = next->rb_right;
        } else {
            MapNode *node = rb_entry(next, MapNode, node);
            rb_erase(&node->node, &map->tree);
            free(node);
            map->count--;
            return 0;
        }
    }
    return -1;
}

void OrderedMapClear(OrderedMap *map)
{
    struct rb_node *next;
    while ((next = rb_first(&map->tree)) != NULL) {
        rb_erase(next, &map->tree);
        free(rb_entry(next, MapNode, node));
    }
    map->count = 0;
}

int OrderedMapCount(OrderedMap *map)
{
    return map->count;
}

MapIterator OrderedMapBegin(OrderedMap *map)
{
    MapIterator iterator = {rb_first(&map->tree)};
    return iterator;
}

MapIterator OrderedMapEnd(OrderedMap *map)
{
    (void)map;
    MapIterator iterator = {NULL};
    return iterator;
}

MapEntry *OrderedMapEntryOf(MapIterator *iterator)
{
    return iterator->node != NULL ? &rb_entry(iterator->node, MapNode, node)->entry : NULL;
}

MapEntry *OrderedMapFind(OrderedMap *map, void *key)
{
    struct rb_node *next = map->tree.rb_node;
    while (next != NULL) {
        MapNode *node = rb_entry(next, MapNode, node);
        int order = map->compare(key, node->entry.key);
        if (order < 0) {
            next = next->rb_left;
        } else if (order == 0) {
            return &node->entry;
        } else {
            next = next->rb_right;
        }
    }
    return NULL;
}

void OrderedMapNext(MapIterator *iterator)
{
    if (iterator->node != NULL) {
        iterator->node = rb_next(iterator->node);
    }
}

OrderedMap *OrderedMapCreate(int (*compare)(void *a, void *b))
{
    OrderedMap *map = malloc(sizeof(OrderedMap));
    if (map != NULL) {
        map->compare = compare != NULL ? compare : CompareInts;
        OrderedMapInit(map);
    }
    return map;
}

void OrderedMapDestroy(OrderedMap *map)
{
    if (map != NULL) {
        OrderedMapClear(map);
        free(map);
    }
}
