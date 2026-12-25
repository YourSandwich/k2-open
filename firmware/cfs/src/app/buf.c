/* cfs0 app: a byte buffer's accessors: base +4, size +8, read index +10, write index +12, flags +14. */
#include "app.h"

void buf_init(const char *name, struct buf *b, uint8_t *base, uint16_t size)
{
    b->name = name;
    b->base = base;
    b->size = size;
    b->rd = 0;
    b->wr = 0;
    b->flags = 0;
}

void buf_reset(struct buf *b)
{
    b->wr = 0;
    b->rd = 0;
}

int buf_space(const struct buf *b)
{
    return b->size - b->wr;
}

int buf_used(const struct buf *b)
{
    return b->wr - b->rd;
}

uint8_t *buf_read_ptr(const struct buf *b)
{
    return b->base + b->rd;
}
