/* mot_023 0x735e, Logger +0x20 (called by sys_construct): clears all but the first ten bytes, installs itself and
 * logger_latch, and sets its defaults and the date string. GPLv3. */
#include <string.h>
#include "logger.h"

void logger_construct(Logger *self)
{
    memset((uint8_t *)self + 0x0a, 0, sizeof(Logger) - 0x0a);
    self->construct = logger_construct;
    self->latch = logger_latch;
    self->version = 0x100;
    self->date = "2025-4-30 15:40:05";
    *(uint8_t *)&self->u16_0c = 0xff;
    self->u32_00 = 10;
    self->u32_04 = 0x10001;
    self->u16_08 = 100;
}
