/* cfs0 app: a byte that takes a new value only after it was seen limit times in a row. */
#include "app.h"

void debounce_init(struct debounce *d, uint8_t value, uint8_t limit)
{
    d->value = value;
    d->limit = limit;
    d->count = 0;
}

uint8_t debounce_step(struct debounce *d, uint8_t value)
{
    uint8_t count;

    if (d->value == value) {
        d->count = 0;
    } else {
        count = d->count;
        if (count < d->limit)
            d->count = ++count;
        if (count >= d->limit)
            d->value = value;
    }
    return d->value;
}
