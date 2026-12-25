/* CFS main board reference: SEGGER RTT as cfs0_153 runs it (0x08024dc4-0x08025883): rings in RAM the debug probe reads
 * and fills, three up and three down. Buffer and terminal indexes are unchecked, as in stock. Follows SEGGER's RTT,
 * Copyright (c) SEGGER Microcontroller GmbH (BSD, firmware/LICENSE.segger). GPLv3. */
#include "segger_rtt.h"

#define RTT_WAIT_SPINS 4096u
#define RTT_WAIT_CREDIT 8u

const char rtt_terminal_name[9] = "Terminal";
__attribute__((nonstring)) const char rtt_terminal_digits[16] = "0123456789ABCDEF";
/* "SEGGER RTT" reversed, so the probe never finds the id in flash, only in the initialised block. */
const char rtt_init_id[17] = "\0\0\0\0\0\0TTR REGGES";

/* Masks every interrupt at priority 0x20 and below while a ring changes (SEGGER_RTT_LOCK on Cortex-M4). */
__attribute__((always_inline)) static inline unsigned rtt_lock(void)
{
    unsigned state;

    __asm volatile("mrs %0, basepri" : "=r"(state));
    __asm volatile("msr basepri, %0" : : "r"(0x20u) : "memory");
    return state;
}

__attribute__((always_inline)) static inline void rtt_unlock(unsigned state)
{
    __asm volatile("msr basepri, %0" : : "r"((unsigned char)state) : "memory");
}

__attribute__((always_inline)) static inline void rtt_check_init(void)
{
    if (_SEGGER_RTT.id[0] != 'S')
        rtt_init();
}

void rtt_init(void)
{
    rtt_control_block *cb = &_SEGGER_RTT;
    unsigned i;

    __aeabi_memclr4(cb, sizeof(*cb));
    cb->max_up = RTT_MAX_UP;
    cb->max_down = RTT_MAX_DOWN;
    cb->up[0].name = rtt_terminal_name;
    cb->up[0].data = rtt_up_buffer;
    cb->up[0].size = sizeof(rtt_up_buffer);
    cb->up[0].rd_off = 0;
    cb->up[0].wr_off = 0;
    cb->up[0].flags = RTT_MODE_NO_BLOCK_SKIP;
    cb->down[0].name = rtt_terminal_name;
    cb->down[0].data = rtt_down_buffer;
    cb->down[0].size = sizeof(rtt_down_buffer);
    cb->down[0].rd_off = 0;
    cb->down[0].wr_off = 0;
    cb->down[0].flags = RTT_MODE_NO_BLOCK_SKIP;
    for (i = 0; i < sizeof(cb->id); i++)
        cb->id[i] = rtt_init_id[sizeof(cb->id) - 1 - i];
}

static unsigned rtt_free_before_wrap(const rtt_buffer *ring, unsigned wr_off, unsigned count)
{
    unsigned rd_off = ring->rd_off;
    unsigned chunk;

    if (rd_off > wr_off)
        chunk = rd_off - wr_off - 1;
    else
        chunk = ring->size - (wr_off - rd_off + 1);
    if (chunk > ring->size - wr_off)
        chunk = ring->size - wr_off;
    if (chunk > count)
        chunk = count;
    return chunk;
}

unsigned rtt_write_blocking(rtt_buffer *ring, const char *data, unsigned count)
{
    unsigned written = 0;
    unsigned wr_off = ring->wr_off;

    do {
        unsigned chunk = rtt_free_before_wrap(ring, wr_off, count);

        __aeabi_memcpy(ring->data + wr_off, data, chunk);
        written += chunk;
        data += chunk;
        count -= chunk;
        wr_off += chunk;
        if (wr_off == ring->size)
            wr_off = 0;
        ring->wr_off = wr_off;
    } while (count);
    return written;
}

/* Mode 4: while the host keeps reading (credit left), spin for room; then drop the oldest bytes to make it. */
unsigned rtt_write_wait(rtt_buffer *ring, const char *data, unsigned count)
{
    unsigned spins = RTT_WAIT_SPINS;
    unsigned written = 0;
    unsigned wr_off = ring->wr_off;

    do {
        unsigned chunk = rtt_free_before_wrap(ring, wr_off, count);

        if (chunk != 0) {
            rtt_wait_credit = RTT_WAIT_CREDIT;
            spins = RTT_WAIT_SPINS;
        } else {
            unsigned to_end = ring->size - wr_off;

            if (rtt_wait_reload != RTT_WAIT_SPINS) {
                spins = rtt_wait_reload;
                rtt_wait_reload = RTT_WAIT_SPINS;
            }
            if (spins != 0 && rtt_wait_credit != 0) {
                spins--;
            } else {
                spins = RTT_WAIT_SPINS;
                if (rtt_wait_credit != 0)
                    rtt_wait_credit--;
                unsigned dropped_to;

                chunk = to_end < count ? to_end : count;
                dropped_to = ring->rd_off + chunk;
                ring->rd_off = dropped_to - rtt_udiv(dropped_to, ring->size) * ring->size;
            }
        }
        __aeabi_memcpy(ring->data + wr_off, data, chunk);
        written += chunk;
        data += chunk;
        count -= chunk;
        wr_off += chunk;
        if (wr_off == ring->size)
            wr_off = 0;
        ring->wr_off = wr_off;
    } while (count);
    return written;
}

void rtt_write_no_check(rtt_buffer *ring, const char *data, unsigned count)
{
    unsigned wr_off = ring->wr_off;
    unsigned to_end = ring->size - wr_off;

    if (to_end > count) {
        __aeabi_memcpy(ring->data + wr_off, data, count);
        ring->wr_off = wr_off + count;
    } else {
        __aeabi_memcpy(ring->data + wr_off, data, to_end);
        count -= to_end;
        __aeabi_memcpy(ring->data, data + to_end, count);
        ring->wr_off = count;
    }
}

static unsigned rtt_read_ring(rtt_buffer *ring, void *data, unsigned size)
{
    unsigned char *out = data;
    unsigned rd_off = ring->rd_off;
    unsigned wr_off = ring->wr_off;
    unsigned read = 0;
    unsigned chunk;

    if (rd_off > wr_off) {
        chunk = ring->size - rd_off;
        if (chunk > size)
            chunk = size;
        __aeabi_memcpy(out, ring->data + rd_off, chunk);
        read += chunk;
        out += chunk;
        size -= chunk;
        rd_off += chunk;
        if (rd_off == ring->size)
            rd_off = 0;
    }
    chunk = wr_off - rd_off;
    if (chunk > size)
        chunk = size;
    if (chunk != 0) {
        __aeabi_memcpy(out, ring->data + rd_off, chunk);
        read += chunk;
        rd_off += chunk;
    }
    if (read != 0)
        ring->rd_off = rd_off;
    return read;
}

unsigned SEGGER_RTT_ReadUpBufferNoLock(unsigned index, void *data, unsigned size)
{
    rtt_check_init();
    return rtt_read_ring(&_SEGGER_RTT.up[index], data, size);
}

unsigned SEGGER_RTT_ReadNoLock(unsigned index, void *data, unsigned size)
{
    rtt_check_init();
    return rtt_read_ring(&_SEGGER_RTT.down[index], data, size);
}

unsigned SEGGER_RTT_ReadUpBuffer(unsigned index, void *data, unsigned size)
{
    unsigned state = rtt_lock();
    unsigned read = SEGGER_RTT_ReadUpBufferNoLock(index, data, size);

    rtt_unlock(state);
    return read;
}

unsigned SEGGER_RTT_Read(unsigned index, void *data, unsigned size)
{
    unsigned state = rtt_lock();
    unsigned read = SEGGER_RTT_ReadNoLock(index, data, size);

    rtt_unlock(state);
    return read;
}

void SEGGER_RTT_WriteWithOverwriteNoLock(unsigned index, const void *data, unsigned count)
{
    rtt_buffer *ring = &_SEGGER_RTT.up[index];
    const char *in = data;
    unsigned avail;

    if (ring->wr_off == ring->rd_off)
        avail = ring->size - 1;
    else if (ring->wr_off < ring->rd_off)
        avail = ring->rd_off - ring->wr_off - 1;
    else
        avail = ring->rd_off - ring->wr_off - 1 + ring->size;
    if (count > avail) {
        ring->rd_off += count - avail;
        while (ring->rd_off >= ring->size)
            ring->rd_off -= ring->size;
    }
    avail = ring->size - ring->wr_off;
    do {
        if (avail > count) {
            __aeabi_memcpy(ring->data + ring->wr_off, in, count);
            ring->wr_off += count;
            break;
        }
        __aeabi_memcpy(ring->data + ring->wr_off, in, avail);
        in += avail;
        ring->wr_off = 0;
        count -= avail;
        avail = ring->size - 1;
    } while (count);
}

unsigned SEGGER_RTT_WriteSkipNoLock(unsigned index, const void *data, unsigned count)
{
    rtt_buffer *ring = &_SEGGER_RTT.up[index];
    const char *in = data;
    unsigned rd_off = ring->rd_off;
    unsigned wr_off = ring->wr_off;
    char *dst = ring->data + wr_off;
    unsigned avail;

    if (rd_off <= wr_off) {
        unsigned to_end = ring->size - wr_off;

        avail = to_end - 1;
        if (avail >= count) {
            __aeabi_memcpy(dst, in, count);
            ring->wr_off = wr_off + count;
            return 1;
        }
        avail += rd_off;
        if (avail >= count) {
            __aeabi_memcpy(dst, in, to_end);
            count -= to_end;
            if (count != 0)
                __aeabi_memcpy(ring->data, in + to_end, count);
            ring->wr_off = count;
            return 1;
        }
    } else {
        avail = rd_off - wr_off - 1;
        if (avail >= count) {
            __aeabi_memcpy(dst, in, count);
            ring->wr_off = wr_off + count;
            return 1;
        }
    }
    return 0;
}

/* Flags values other than these four write nothing, as in stock. */
static unsigned rtt_write_by_mode(rtt_buffer *ring, const char *data, unsigned count)
{
    unsigned avail;

    switch (ring->flags) {
    case RTT_MODE_NO_BLOCK_SKIP:
        if (rtt_avail_write_space(ring) < count)
            return 0;
        rtt_write_no_check(ring, data, count);
        return count;
    case RTT_MODE_NO_BLOCK_TRIM:
        avail = rtt_avail_write_space(ring);
        if (avail < count)
            count = avail;
        rtt_write_no_check(ring, data, count);
        return count;
    case RTT_MODE_BLOCK_IF_FIFO_FULL:
        return rtt_write_blocking(ring, data, count);
    case RTT_MODE_WAIT_THEN_DROP:
        return rtt_write_wait(ring, data, count);
    default:
        return 0;
    }
}

unsigned SEGGER_RTT_WriteDownBufferNoLock(unsigned index, const void *data, unsigned count)
{
    return rtt_write_by_mode(&_SEGGER_RTT.down[index], data, count);
}

unsigned SEGGER_RTT_WriteNoLock(unsigned index, const void *data, unsigned count)
{
    return rtt_write_by_mode(&_SEGGER_RTT.up[index], data, count);
}

unsigned SEGGER_RTT_WriteDownBuffer(unsigned index, const void *data, unsigned count)
{
    unsigned state, written;

    rtt_check_init();
    state = rtt_lock();
    written = SEGGER_RTT_WriteDownBufferNoLock(index, data, count);
    rtt_unlock(state);
    return written;
}

unsigned SEGGER_RTT_Write(unsigned index, const void *data, unsigned count)
{
    unsigned state, written;

    rtt_check_init();
    state = rtt_lock();
    written = SEGGER_RTT_WriteNoLock(index, data, count);
    rtt_unlock(state);
    return written;
}

unsigned SEGGER_RTT_WriteString(unsigned index, const char *s)
{
    return SEGGER_RTT_Write(index, s, strlen(s));
}

unsigned SEGGER_RTT_PutCharSkipNoLock(unsigned index, char c)
{
    rtt_buffer *ring = &_SEGGER_RTT.up[index];
    unsigned wr_off = ring->wr_off;
    unsigned next = wr_off + 1;

    if (next == ring->size)
        next = 0;
    if (next == ring->rd_off)
        return 0;
    ring->data[wr_off] = c;
    ring->wr_off = next;
    return 1;
}

unsigned SEGGER_RTT_PutCharSkip(unsigned index, char c)
{
    unsigned state, stored;

    rtt_check_init();
    state = rtt_lock();
    stored = SEGGER_RTT_PutCharSkipNoLock(index, c);
    rtt_unlock(state);
    return stored;
}

unsigned SEGGER_RTT_PutChar(unsigned index, char c)
{
    rtt_buffer *ring;
    unsigned state, wr_off, next, stored;

    rtt_check_init();
    state = rtt_lock();
    ring = &_SEGGER_RTT.up[index];
    wr_off = ring->wr_off;
    next = wr_off + 1;
    if (next == ring->size)
        next = 0;
    if (ring->flags == RTT_MODE_BLOCK_IF_FIFO_FULL)
        while (next == ring->rd_off)
            ;
    if (next != ring->rd_off) {
        ring->data[wr_off] = c;
        ring->wr_off = next;
        stored = 1;
    } else if (ring->flags == RTT_MODE_WAIT_THEN_DROP) {
        rtt_write_wait(ring, &c, 1);
        stored = 1;
    } else {
        stored = 0;
    }
    rtt_unlock(state);
    return stored;
}

int SEGGER_RTT_GetKey(void)
{
    char c;

    if (SEGGER_RTT_Read(0, &c, 1) == 1)
        return (unsigned char)c;
    return -1;
}

int SEGGER_RTT_WaitKey(void)
{
    int key;

    do
        key = SEGGER_RTT_GetKey();
    while (key < 0);
    return key;
}

int SEGGER_RTT_HasKey(void)
{
    unsigned rd_off;

    rtt_check_init();
    rd_off = _SEGGER_RTT.down[0].rd_off;
    return _SEGGER_RTT.down[0].wr_off != rd_off;
}

unsigned SEGGER_RTT_HasData(unsigned index)
{
    const rtt_buffer *ring = &_SEGGER_RTT.down[index];
    unsigned wr_off = ring->wr_off;

    return wr_off - ring->rd_off;
}

unsigned SEGGER_RTT_HasDataUp(unsigned index)
{
    const rtt_buffer *ring = &_SEGGER_RTT.up[index];
    unsigned rd_off = ring->rd_off;

    return ring->wr_off - rd_off;
}

/* Both allocs read the max count after the block is initialised, as stock reads MaxNum*Buffers. */
int SEGGER_RTT_AllocDownBuffer(const char *name, void *buffer, unsigned size, unsigned flags)
{
    unsigned state;
    int index = 0;

    rtt_check_init();
    state = rtt_lock();
    do {
        if (_SEGGER_RTT.down[index].data == 0)
            break;
        index++;
    } while (index < _SEGGER_RTT.max_down);
    if (index < _SEGGER_RTT.max_down) {
        rtt_buffer *ring = &_SEGGER_RTT.down[index];

        ring->name = name;
        ring->data = buffer;
        ring->size = size;
        ring->rd_off = 0;
        ring->wr_off = 0;
        ring->flags = flags;
    } else {
        index = -1;
    }
    rtt_unlock(state);
    return index;
}

int SEGGER_RTT_AllocUpBuffer(const char *name, void *buffer, unsigned size, unsigned flags)
{
    unsigned state;
    int index = 0;

    rtt_check_init();
    state = rtt_lock();
    do {
        if (_SEGGER_RTT.up[index].data == 0)
            break;
        index++;
    } while (index < _SEGGER_RTT.max_up);
    if (index < _SEGGER_RTT.max_up) {
        rtt_buffer *ring = &_SEGGER_RTT.up[index];

        ring->name = name;
        ring->data = buffer;
        ring->size = size;
        ring->rd_off = 0;
        ring->wr_off = 0;
        ring->flags = flags;
    } else {
        index = -1;
    }
    rtt_unlock(state);
    return index;
}

/* In both configs ring 0 keeps its name, buffer and offsets; only its flags change. */
int SEGGER_RTT_ConfigUpBuffer(unsigned index, const char *name, void *buffer, unsigned size, unsigned flags)
{
    rtt_buffer *ring;
    unsigned state;

    rtt_check_init();
    if (index >= RTT_MAX_UP)
        return -1;
    state = rtt_lock();
    ring = &_SEGGER_RTT.up[index];
    if (index != 0) {
        ring->name = name;
        ring->data = buffer;
        ring->size = size;
        ring->rd_off = 0;
        ring->wr_off = 0;
    }
    ring->flags = flags;
    rtt_unlock(state);
    return 0;
}

int SEGGER_RTT_ConfigDownBuffer(unsigned index, const char *name, void *buffer, unsigned size, unsigned flags)
{
    rtt_buffer *ring;
    unsigned state;

    rtt_check_init();
    if (index >= RTT_MAX_DOWN)
        return -1;
    state = rtt_lock();
    ring = &_SEGGER_RTT.down[index];
    if (index != 0) {
        ring->name = name;
        ring->data = buffer;
        ring->size = size;
        ring->rd_off = 0;
        ring->wr_off = 0;
    }
    ring->flags = flags;
    rtt_unlock(state);
    return 0;
}

int SEGGER_RTT_SetNameUpBuffer(unsigned index, const char *name)
{
    unsigned state;

    rtt_check_init();
    if (index >= RTT_MAX_UP)
        return -1;
    state = rtt_lock();
    _SEGGER_RTT.up[index].name = name;
    rtt_unlock(state);
    return 0;
}

int SEGGER_RTT_SetNameDownBuffer(unsigned index, const char *name)
{
    unsigned state;

    rtt_check_init();
    if (index >= RTT_MAX_DOWN)
        return -1;
    state = rtt_lock();
    _SEGGER_RTT.down[index].name = name;
    rtt_unlock(state);
    return 0;
}

int SEGGER_RTT_SetFlagsUpBuffer(unsigned index, unsigned flags)
{
    unsigned state;

    rtt_check_init();
    if (index >= RTT_MAX_UP)
        return -1;
    state = rtt_lock();
    _SEGGER_RTT.up[index].flags = flags;
    rtt_unlock(state);
    return 0;
}

int SEGGER_RTT_SetFlagsDownBuffer(unsigned index, unsigned flags)
{
    unsigned state;

    rtt_check_init();
    if (index >= RTT_MAX_DOWN)
        return -1;
    state = rtt_lock();
    _SEGGER_RTT.down[index].flags = flags;
    rtt_unlock(state);
    return 0;
}

void SEGGER_RTT_Init(void)
{
    rtt_init();
}

int SEGGER_RTT_SetTerminal(unsigned char terminal)
{
    char seq[2];
    rtt_buffer *ring;
    unsigned state;
    int status = 0;

    rtt_check_init();
    seq[0] = (char)0xff;
    if (terminal >= sizeof(rtt_terminal_digits))
        return -1;
    seq[1] = rtt_terminal_digits[terminal];
    ring = &_SEGGER_RTT.up[0];
    state = rtt_lock();
    switch (ring->flags & RTT_MODE_MASK) {
    case RTT_MODE_BLOCK_IF_FIFO_FULL:
        rtt_active_terminal = terminal;
        rtt_write_blocking(ring, seq, 2);
        break;
    case RTT_MODE_WAIT_THEN_DROP:
        rtt_active_terminal = terminal;
        rtt_write_wait(ring, seq, 2);
        break;
    default:
        if (rtt_avail_write_space(ring) >= 2) {
            rtt_active_terminal = terminal;
            rtt_write_no_check(ring, seq, 2);
        } else {
            status = -1;
        }
        break;
    }
    rtt_unlock(state);
    return status;
}

int SEGGER_RTT_TerminalOut(unsigned char terminal, const char *s)
{
    char seq[2];
    rtt_buffer *ring;
    unsigned length, avail, state;
    int status = -1;

    rtt_check_init();
    if (terminal >= sizeof(rtt_terminal_digits))
        return -1;
    ring = &_SEGGER_RTT.up[0];
    length = strlen(s);
    state = rtt_lock();
    avail = rtt_avail_write_space(ring);
    switch (ring->flags & RTT_MODE_MASK) {
    case RTT_MODE_NO_BLOCK_SKIP:
        if (avail < length + 4) {
            status = 0;
            break;
        }
        rtt_post_terminal_switch(ring, terminal);
        status = (int)rtt_write_blocking(ring, s, length);
        rtt_post_terminal_switch(ring, rtt_active_terminal);
        break;
    case RTT_MODE_NO_BLOCK_TRIM:
        if (avail < 4)
            break;
        rtt_post_terminal_switch(ring, terminal);
        status = (int)rtt_write_blocking(ring, s, length < avail - 4 ? length : avail - 4);
        rtt_post_terminal_switch(ring, rtt_active_terminal);
        break;
    case RTT_MODE_BLOCK_IF_FIFO_FULL:
        rtt_post_terminal_switch(ring, terminal);
        status = (int)rtt_write_blocking(ring, s, length);
        rtt_post_terminal_switch(ring, rtt_active_terminal);
        break;
    case RTT_MODE_WAIT_THEN_DROP:
        seq[0] = (char)0xff;
        seq[1] = rtt_terminal_digits[terminal];
        rtt_write_wait(ring, seq, 2);
        status = (int)rtt_write_wait(ring, s, length);
        seq[1] = rtt_terminal_digits[rtt_active_terminal];
        rtt_write_wait(ring, seq, 2);
        break;
    default:
        break;
    }
    rtt_unlock(state);
    return status;
}

unsigned SEGGER_RTT_GetAvailWriteSpace(unsigned index)
{
    return rtt_avail_write_space(&_SEGGER_RTT.up[index]);
}

/* Stock's slip, kept: with the read offset past the write offset this is size - (wr - rd), not size - (rd - wr). */
unsigned SEGGER_RTT_GetBytesInBuffer(unsigned index)
{
    const rtt_buffer *ring = &_SEGGER_RTT.up[index];
    unsigned rd_off = ring->rd_off;
    unsigned wr_off = ring->wr_off;

    if (rd_off <= wr_off)
        return wr_off - rd_off;
    return ring->size - (wr_off - rd_off);
}

void rtt_post_terminal_switch(rtt_buffer *ring, unsigned char terminal)
{
    char seq[2];

    seq[0] = (char)0xff;
    seq[1] = rtt_terminal_digits[terminal];
    rtt_write_blocking(ring, seq, 2);
}

unsigned rtt_avail_write_space(const rtt_buffer *ring)
{
    unsigned rd_off = ring->rd_off;
    unsigned wr_off = ring->wr_off;

    if (rd_off <= wr_off)
        return ring->size - 1 - wr_off + rd_off;
    return rd_off - wr_off - 1;
}
