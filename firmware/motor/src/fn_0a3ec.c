/* mot_023 0xa3ec, Store +0x1110: one operation (STORE_*) on parameter p, whose flash value sits at off in the area,
 * element by element, switched on the C type's name; 32-bit values go to flash as two halfwords. Returns 0.
 * GPLv3. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ch32v30x.h"
#include "out.h"
#include "store.h"

uint8_t store_param_io(Store *self, Param p, uint32_t off, uint8_t mode, void *arg)
{
    union {
        uint32_t u;
        uint16_t h[2];
        float f;
    } w;
    uint8_t i;
    float *f;

    if (strcmp(p.type_name, "uint16_t") == 0) {
        for (i = 0; i < p.size; i += 2) {
            uint16_t *v = (uint16_t *)((uint8_t *)p.ptr + i);

            switch (mode) {
            case STORE_SAVE:
                __disable_irq();
                self->mcu->flash_unlock();
                self->mcu->flash_halfword_program(self->base, off + i, *v);
                self->mcu->flash_lock();
                self->mcu->delay_ms(self->mcu, 20);
                __enable_irq();
                break;
            case STORE_LOAD:
                *v = *(uint16_t *)(self->base + off + i);
                break;
            case STORE_PRINT:
                out_puts(p.name);
                sprintf(out_text, ": %u\r\n", *v);
                out_puts(out_text);
                break;
            case STORE_SAVE_TEXT:
                __disable_irq();
                self->mcu->flash_unlock();
                self->mcu->flash_halfword_program(self->base, off + i, atoi(arg));
                self->mcu->flash_lock();
                self->mcu->delay_ms(self->mcu, 20);
                __enable_irq();
                break;
            case STORE_PEEK:
                *(uint16_t *)arg = *(uint16_t *)(self->base + off + i);
                break;
            case STORE_SET_TEXT:
                *v = atoi(arg);
                break;
            case STORE_GET:
                *(uint16_t *)arg = *v;
                break;
            }
        }
    } else if (strcmp(p.type_name, "int16_t") == 0) {
        for (i = 0; i < p.size; i += 2) {
            int16_t *v = (int16_t *)((uint8_t *)p.ptr + i);

            switch (mode) {
            case STORE_SAVE:
                __disable_irq();
                self->mcu->flash_unlock();
                self->mcu->flash_halfword_program(self->base, off + i, *v);
                self->mcu->flash_lock();
                self->mcu->delay_ms(self->mcu, 20);
                __enable_irq();
                break;
            case STORE_LOAD:
                *v = *(uint16_t *)(self->base + off + i);
                break;
            case STORE_PRINT:
                out_puts(p.name);
                sprintf(out_text, ": %d\r\n", (int16_t)*(uint16_t *)v);
                out_puts(out_text);
                break;
            case STORE_SAVE_TEXT:
                __disable_irq();
                self->mcu->flash_unlock();
                self->mcu->flash_halfword_program(self->base, off + i, atoi(arg));
                self->mcu->flash_lock();
                self->mcu->delay_ms(self->mcu, 20);
                __enable_irq();
                break;
            case STORE_PEEK:
                *(int16_t *)arg = *(uint16_t *)(self->base + off + i);
                break;
            case STORE_SET_TEXT:
                *v = atoi(arg);
                break;
            case STORE_GET:
                *(int16_t *)arg = *(uint16_t *)v;
                break;
            }
        }
    } else if (strcmp(p.type_name, "uint32_t") == 0) {
        for (i = 0; i < p.size; i += 4) {
            uint32_t *v = (uint32_t *)((uint8_t *)p.ptr + i);

            switch (mode) {
            case STORE_SAVE:
                __disable_irq();
                self->mcu->flash_unlock();
                w.u = *v;
                self->mcu->flash_halfword_program(self->base, off + i, w.h[0]);
                self->mcu->flash_halfword_program(self->base, off + i + 2, w.h[1]);
                self->mcu->flash_lock();
                self->mcu->delay_ms(self->mcu, 20);
                __enable_irq();
                break;
            case STORE_LOAD:
                w.h[0] = *(uint16_t *)(self->base + off + i);
                w.h[1] = *(uint16_t *)(self->base + off + i + 2);
                *v = w.u;
                break;
            case STORE_PRINT:
                out_puts(p.name);
                sprintf(out_text, ": %lu\r\n", *v);
                out_puts(out_text);
                break;
            case STORE_SAVE_TEXT:
                __disable_irq();
                self->mcu->flash_unlock();
                w.u = atol(arg);
                self->mcu->flash_halfword_program(self->base, off + i, w.h[0]);
                self->mcu->flash_halfword_program(self->base, off + i + 2, w.h[1]);
                self->mcu->flash_lock();
                self->mcu->delay_ms(self->mcu, 20);
                __enable_irq();
                break;
            case STORE_PEEK:
                w.h[0] = *(uint16_t *)(self->base + off + i);
                w.h[1] = *(uint16_t *)(self->base + off + i + 2);
                *(uint32_t *)arg = w.u;
                break;
            case STORE_SET_TEXT:
                *v = atol(arg);
                break;
            case STORE_GET:
                *(uint32_t *)arg = *v;
                break;
            }
        }
    } else if (strcmp(p.type_name, "int32_t") == 0) {
        for (i = 0; i < p.size; i += 4) {
            int32_t *v = (int32_t *)((uint8_t *)p.ptr + i);

            switch (mode) {
            case STORE_SAVE:
                __disable_irq();
                self->mcu->flash_unlock();
                w.u = *v;
                self->mcu->flash_halfword_program(self->base, off + i, w.h[0]);
                self->mcu->flash_halfword_program(self->base, off + i + 2, w.h[1]);
                self->mcu->flash_lock();
                self->mcu->delay_ms(self->mcu, 20);
                __enable_irq();
                break;
            case STORE_LOAD:
                w.h[0] = *(uint16_t *)(self->base + off + i);
                w.h[1] = *(uint16_t *)(self->base + off + i + 2);
                *v = w.u;
                break;
            case STORE_PRINT:
                out_puts(p.name);
                sprintf(out_text, ": %ld\r\n", *v);
                out_puts(out_text);
                break;
            case STORE_SAVE_TEXT:
                __disable_irq();
                self->mcu->flash_unlock();
                w.u = atol(arg);
                self->mcu->flash_halfword_program(self->base, off + i, w.h[0]);
                self->mcu->flash_halfword_program(self->base, off + i + 2, w.h[1]);
                self->mcu->flash_lock();
                self->mcu->delay_ms(self->mcu, 20);
                __enable_irq();
                break;
            case STORE_PEEK:
                w.h[0] = *(uint16_t *)(self->base + off + i);
                w.h[1] = *(uint16_t *)(self->base + off + i + 2);
                *(int32_t *)arg = w.u;
                break;
            case STORE_SET_TEXT:
                *v = atol(arg);
                break;
            case STORE_GET:
                *(int32_t *)arg = *v;
                break;
            }
        }
    } else if (strcmp(p.type_name, "float") == 0) {
        for (i = 0; i < p.size; i += 4) {
            f = (float *)((uint8_t *)p.ptr + i);
            switch (mode) {
            case STORE_SAVE:
                __disable_irq();
                self->mcu->flash_unlock();
                w.u = *(uint32_t *)f;
                self->mcu->flash_halfword_program(self->base, off + i, w.h[0]);
                self->mcu->flash_halfword_program(self->base, off + i + 2, w.h[1]);
                self->mcu->flash_lock();
                self->mcu->delay_ms(self->mcu, 20);
                __enable_irq();
                break;
            case STORE_LOAD:
                w.h[0] = *(uint16_t *)(self->base + off + i);
                w.h[1] = *(uint16_t *)(self->base + off + i + 2);
                *(uint32_t *)f = w.u;
                break;
            case STORE_PRINT:
                out_puts(p.name);
                if (*f >= 1.0f || *f == 0.0f) {
                    sprintf(out_text, ": %s\r\n", ftoa(*f, 1));
                } else {
                    sprintf(out_text, ": %s\r\n", ftoa(*f, 6));
                }
                out_puts(out_text);
                break;
            case STORE_SAVE_TEXT:
                __disable_irq();
                self->mcu->flash_unlock();
                w.f = atof(arg);
                self->mcu->flash_halfword_program(self->base, off + i, w.h[0]);
                self->mcu->flash_halfword_program(self->base, off + i + 2, w.h[1]);
                self->mcu->flash_lock();
                self->mcu->delay_ms(self->mcu, 20);
                __enable_irq();
                break;
            case STORE_PEEK:
                w.h[0] = *(uint16_t *)(self->base + off + i);
                w.h[1] = *(uint16_t *)(self->base + off + i + 2);
                *(uint32_t *)arg = w.u;
                break;
            case STORE_SET_TEXT:
                *f = atof(arg);
                break;
            case STORE_GET:
                *(float *)arg = *f;
                break;
            }
        }
    }
    return 0;
}
