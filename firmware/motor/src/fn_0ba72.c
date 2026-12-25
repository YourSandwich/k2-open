/* mot_023 0xba72, sys+0xa08: reboot: interrupts off, drv off with zero duties, the independent watchdog on, then a
 * 1 ms wait for it. GPLv3. */
#include "drv.h"
#include "sys.h"

void sys_reboot(Sys *self)
{
    self->mcu->irq_disable();
    self->drv->enabled = 0;
    self->mcu->set_duties(self->mcu, 0.0f, 0.0f, 0.0f, 0.0f);
    self->mcu->iwdg_enable(1);
    self->mcu->delay_ms(self->mcu, 1);
}
