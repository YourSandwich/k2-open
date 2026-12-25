/* mot_023 0xdc40, sys+0xa38: prints the module versions one line per call: version_req starts it at line 1; lines 1,
 * 6, ... 46 each print a version or its date ("fireware" is stock's spelling), the calls between only count. GPLv3. */
#include <stdio.h>
#include "logger.h"
#include "out.h"
#include "store.h"
#include "sys.h"

/* Defined in this file as in stock: GCC then forms its address once, through a section anchor, as stock does. */
uint16_t version_line;

/* Stock prints each u16 version as major.minor from its two bytes, each read on its own (little-endian). */
#define VER_MAJOR(v) (((const uint8_t *)&(v))[1])
#define VER_MINOR(v) (((const uint8_t *)&(v))[0])

void sys_version_print(Sys *self)
{
    if (self->version_req == 1) {
        self->version_req = 0;
        version_line = 1;
    }
    switch (version_line) {
    case 1:
        sprintf(out_text, "fireware ver: %d.%d.%d.%d | ", ((const uint8_t *)&self->fw_version)[3],
                ((const uint8_t *)&self->fw_version)[2], ((const uint8_t *)&self->fw_version)[1],
                ((const uint8_t *)&self->fw_version)[0]);
        break;
    case 6:
        sprintf(out_text, " %s\r\n", self->build_date);
        break;
    case 11:
        sprintf(out_text, "cmd_system ver: %d.%d | ", VER_MAJOR(self->comm.version), VER_MINOR(self->comm.version));
        break;
    case 16:
        sprintf(out_text, " %s\r\n", self->comm.build_date);
        break;
    case 21:
        sprintf(out_text, "protection ver: %d.%d | ", VER_MAJOR(self->protect.version),
                VER_MINOR(self->protect.version));
        break;
    case 26:
        sprintf(out_text, " %s\r\n", self->protect.build_date);
        break;
    case 31:
        sprintf(out_text, "flash_param ver: %d.%d | ", VER_MAJOR(self->store->flash_param_version),
                VER_MINOR(self->store->flash_param_version));
        break;
    case 36:
        sprintf(out_text, " %s\r\n", self->store->date);
        break;
    case 41:
        sprintf(out_text, "logger ver: %d.%d | ", VER_MAJOR(self->logger->version), VER_MINOR(self->logger->version));
        break;
    case 46:
        sprintf(out_text, " %s\r\n", self->logger->date);
        break;
    case 2 ... 5:
    case 7 ... 10:
    case 12 ... 15:
    case 17 ... 20:
    case 22 ... 25:
    case 27 ... 30:
    case 32 ... 35:
    case 37 ... 40:
    case 42 ... 45:
        version_line++;
        return;
    default:
        return;
    }
    out_puts(out_text);
    version_line++;
}
