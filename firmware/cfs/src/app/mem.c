/* cfs0 app: the settings database's lower half: the stores in the list at 0x2000055c, the checksum
 * over the stored values and a key's place.
 * g_list is reached as a struct list_node and never at +8, a pun that keeps stock's code under clang's alias tags. */
#include "app.h"

void word_store(uint32_t *p, uint32_t value)
{
    *p = value;
}

void list_append(struct list_node *node, void *data)
{
    struct list_node *last;

    node->data = data;
    last = ((struct list_node *)&g_list)->prev;
    ((struct list_node *)&g_list)->prev = node;
    node->next = (struct list_node *)&g_list;
    node->prev = last;
    last->next = node;
}

void list_del(struct list_node *node)
{
    struct list_node *next = node->next, *prev = node->prev;

    node->data = NULL;
    next->prev = prev;
    prev->next = next;
    node->next = (struct list_node *)0x00100100;
    node->prev = (struct list_node *)0x00200200;
}

void node_erase(const struct list_node *node, uint32_t offset, uint32_t size)
{
    const struct store *store = node->data;

    if (store->erase)
        store->erase(store->part, offset, size);
}

void node_erase_all(const struct list_node *node)
{
    const struct store *store = node->data;

    if (store->erase)
        store->erase(store->part, 0, store->size);
}

void node_read(const struct list_node *node, uint32_t offset, uint8_t *out, uint32_t len)
{
    const struct store *store = node->data;

    if (store->read)
        store->read(store->part, offset, out, len);
}

uint8_t database_crc_check(const struct db_table *table, uint32_t *out)
{
    const struct db_header *header = table->values[0].value;
    const uint8_t *p = table->data + sizeof *header;
    int32_t n = (int32_t)(table->size - sizeof *header);
    uint32_t crc = 0;

    while (n > 0) {
        n--;
        crc ^= (uint32_t)*p++ << 8;
        for (uint32_t bit = 8; bit; bit--)
            crc = crc & 0x8000 ? ((crc << 1) ^ 0x1021) & 0xffff : (crc << 1) & 0xffff;
    }
    if (out)
        *out = crc;
    return header->crc == crc;
}

/* A key is its table's hundreds and its place there: 5 to 199 in the first, 200 to 399 in the second. */
int32_t db_key_split(uint32_t v, uint32_t *out)
{
    if (v - 5 < 195) {
        *out = v - 4;
        return 0;
    }
    if (v - 200 < 200) {
        *out = v - 199;
        return 1;
    }
    return -1;
}
