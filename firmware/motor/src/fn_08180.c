/* mot_023 0x8180, Logger +0x24: copies u16_0c into u16_0e. GPLv3. */
#include "logger.h"

void logger_latch(Logger *self)
{
    self->u16_0e = self->u16_0c;
}
