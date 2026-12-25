/* mot_023 0x10788, command 0e rs485_addr: frame 01 or shell "set" re-reads the bus address from two pins with the stall
 * pin switched to mode 4 for the read ("set" also prints that pin), then restores it; frame 02 replies the address,
 * shell "get" prints it. GPLv3. */
#include <stdio.h>
#include <string.h>
#include "cmd.h"
#include "drv.h"
#include "out.h"

/* The address straps: 0x81 plus two pins, then the stall pin back in its own mode. */
static inline void addr_reread(Sys *self)
{
    self->bus_addr = ((self->mcu->pin_read(self->drv->io[DRV_IO_PIN_108].num) << 1)
                      | self->mcu->pin_read(self->drv->io[DRV_IO_DIR].num)) + 0x81;
    self->mcu->gpio_init(self->mcu, self->drv->io[DRV_IO_STALL].num, self->drv->io[DRV_IO_STALL].mode);
}

void cmd_rs485_addr(Sys *self, void *arg)
{
    if (self->comm.from_frame == 1) {
        if (self->comm.data[0] == 1) {
            self->mcu->gpio_init(self->mcu, self->drv->io[DRV_IO_STALL].num, 4);
            addr_reread(self);
        } else if (self->comm.data[0] == 2) {
            self->comm.put(&self->comm, self->bus_addr);
            self->reply_send(self);
        }
    } else {
        char (*words)[50] = arg;
        if (strcmp(words[1], "set") == 0) {
            self->mcu->gpio_init(self->mcu, self->drv->io[DRV_IO_STALL].num, 4);
            printf("%d\r\n", self->mcu->pin_read(self->drv->io[DRV_IO_STALL].num));
            addr_reread(self);
        } else if (strcmp(words[1], "get") == 0) {
            out_puts("rs485_addr: ");
            sprintf(out_text, "%#x\r\n", self->bus_addr);
            out_puts(out_text);
        }
    }
}
