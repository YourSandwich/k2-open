/* CFS Pro main board: the byte ring, 0x080154d0-0x080155ef of cfs6_236. It is RT-Thread's ring buffer
 * (components/drivers/ipc/ringbuffer.c of 4.1.1, Apache-2.0) with 32-bit indices. Apache-2.0. */
#include "bus.h"
#include <string.h>

void ring_init(struct ring *ring, uint8_t *pool, uint32_t size)
{
    ring->read_mirror = ring->read_index = 0;
    ring->write_mirror = ring->write_index = 0;
    ring->size = size;
    ring->pool = pool;
}

uint32_t ring_used(struct ring *ring)
{
    if (ring->write_index == ring->read_index) {
        if (ring->write_mirror == ring->read_mirror)
            return 0;
        return ring->size;
    }
    if (ring->write_index > ring->read_index)
        return ring->write_index - ring->read_index;
    return ring->size + ring->write_index - ring->read_index;
}

/* Takes what fits and returns how much that was. */
uint32_t ring_write(struct ring *ring, const uint8_t *data, uint32_t length)
{
    int32_t space = ring->size - ring_used(ring);

    if (space == 0)
        return 0;
    if (space < length)
        length = space;
    if (ring->size - ring->write_index > length) {
        memcpy(&ring->pool[ring->write_index], data, length);
        ring->write_index += length;
        return length;
    }
    memcpy(&ring->pool[ring->write_index], &data[0], ring->size - ring->write_index);
    memcpy(&ring->pool[0], &data[ring->size - ring->write_index], length - (ring->size - ring->write_index));
    ring->write_mirror = ~ring->write_mirror;
    ring->write_index = length - (ring->size - ring->write_index);
    return length;
}

uint32_t ring_read(struct ring *ring, uint8_t *data, uint32_t length)
{
    uint32_t used = ring_used(ring);

    if (used == 0)
        return 0;
    if (used < length)
        length = used;
    if (ring->size - ring->read_index > length) {
        memcpy(data, &ring->pool[ring->read_index], length);
        ring->read_index += length;
        return length;
    }
    memcpy(&data[0], &ring->pool[ring->read_index], ring->size - ring->read_index);
    memcpy(&data[ring->size - ring->read_index], &ring->pool[0], length - (ring->size - ring->read_index));
    ring->read_mirror = ~ring->read_mirror;
    ring->read_index = length - (ring->size - ring->read_index);
    return length;
}
