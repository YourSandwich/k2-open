/* cfs0 app: the RFID manager's per-slot filament records, 4 x 0x64 at 0x20004590 (rfid_mgr_fila_* in the callers). */
#include "app.h"

uint8_t fila_value(uint8_t slot)
{
    const struct fila *f;

    if (slot >= 4)
        return 5;
    f = &g_fila[slot];
    if (!f->known)
        return 0;
    if (f->tag.info.uid_len == 7)
        return (uint8_t)f->tag.unused_pct;
    return f->percent;
}

uint8_t fila_unread(uint8_t slot)
{
    const struct fila *f;

    if (slot >= 4)
        return 5;
    f = &g_fila[slot];
    if (f->known && f->tag.info.uid_len == 7 && f->tag.life == 0)
        return 1;
    return 0;
}

uint8_t fila_clear(uint8_t slot)
{
    struct fila *f;

    if (slot >= 4)
        return 5;
    f = &g_fila[slot];
    f->known = 0;
    f->used_inc = 0;
    f->due = 0;
    f->state = 0;
    return 0;
}

uint8_t fila_first_ready(void)
{
    for (uint8_t slot = 0; slot < 4; slot++) {
        const struct fila *f = &g_fila[slot];
        if (f->known && (f->tag.info.uid_len == 7 || f->tag.info.uid_len == 4))
            return slot;
    }
    return 0xff;
}
