/* The red-black tree of Linux 2.6 (include/linux/rbtree.h), which stock carries unchanged. (C) 1999 Andrea Arcangeli.
 * GPL-2.0-or-later. */
#ifndef RBTREE_H
#define RBTREE_H

#include <stddef.h>

struct rb_node {
    unsigned long rb_parent_color;
#define RB_RED 0
#define RB_BLACK 1
    struct rb_node *rb_right;
    struct rb_node *rb_left;
} __attribute__((aligned(sizeof(long))));

struct rb_root {
    struct rb_node *rb_node;
};

#define rb_parent(r) ((struct rb_node *)((r)->rb_parent_color & ~3ul))
#define rb_color(r) ((r)->rb_parent_color & 1)
#define rb_is_red(r) (!rb_color(r))
#define rb_is_black(r) rb_color(r)
#define rb_set_red(r) do { (r)->rb_parent_color &= ~1ul; } while (0)
#define rb_set_black(r) do { (r)->rb_parent_color |= 1; } while (0)
#define rb_entry(ptr, type, member) ((type *)((char *)(ptr) - offsetof(type, member)))

static inline void rb_set_parent(struct rb_node *rb, struct rb_node *p)
{
    rb->rb_parent_color = (rb->rb_parent_color & 3) | (unsigned long)p;
}

static inline void rb_set_color(struct rb_node *rb, int color)
{
    rb->rb_parent_color = (rb->rb_parent_color & ~1ul) | color;
}

static inline void rb_link_node(struct rb_node *node, struct rb_node *parent, struct rb_node **rb_link)
{
    node->rb_parent_color = (unsigned long)parent;
    node->rb_left = node->rb_right = NULL;
    *rb_link = node;
}

void rb_insert_color(struct rb_node *node, struct rb_root *root);                              /* 0x1b230c */
void rb_erase(struct rb_node *node, struct rb_root *root);                                     /* 0x1b2458 */
struct rb_node *rb_first(const struct rb_root *root);                                          /* 0x1b279c */
struct rb_node *rb_last(const struct rb_root *root);                                           /* 0x1b27bc */
struct rb_node *rb_next(const struct rb_node *node);                                           /* 0x1b27dc */
struct rb_node *rb_prev(const struct rb_node *node);                                           /* 0x1b2838 */
void rb_replace_node(struct rb_node *victim, struct rb_node *new, struct rb_root *root);       /* 0x1b2894 */

#endif
