/* mot_023 0x73ac, Mcu +0x80 (called by sys_construct): clears the HAL object, installs itself, hal_setup and the clock
 * functions, sets 144 MHz from the 12 MHz crystal and 230400 baud, and builds the pin map: for each port pin PA0 .. PE15
 * the driver board's pin record it is, NULL for the pins the board does not use (four more on mot_022). GPLv3. */
#include <stdlib.h>
#include <string.h>
#include "drv.h"
#include "mcu.h"
#include "sys.h"

void mcu_construct(Mcu *self)
{
    PinMap *map;

    memset(self, 0, sizeof(Mcu));
    self->construct = mcu_construct;
    self->setup = hal_setup;
    self->clock_reset = hal_clock_reset;
    self->clock_init = hal_clock_init;
    map = malloc(sizeof(PinMap));
    self->sysclk = 144000000;
    self->hse = 12000000;
    self->baud = 230400;
    self->input_pulse_counter_trigger_mode = 1;
    map->pin[0] = &sys.drv->io[27];
    map->pin[1] = &sys.drv->io[26];
    map->pin[2] = &sys.drv->io[3];
    map->pin[3] = &sys.drv->io[4];
    map->pin[4] = &sys.drv->io[5];
    map->pin[5] = &sys.drv->io[6];
    map->pin[6] = &sys.drv->io[7];
    map->pin[7] = &sys.drv->io[8];
    map->pin[8] = &sys.drv->io[15];
    map->pin[9] = &sys.drv->io[16];
    map->pin[10] = &sys.drv->io[17];
    map->pin[11] = &sys.drv->io[18];
#if MOT_VARIANT == 22
    map->pin[12] = NULL;
#else
    map->pin[12] = &sys.drv->io[30];
#endif
    map->pin[13] = &sys.drv->io[19];
    map->pin[14] = &sys.drv->io[20];
#if MOT_VARIANT == 22
    map->pin[15] = NULL;
#else
    map->pin[15] = &sys.drv->io[31];
#endif
    map->pin[16] = NULL;
    map->pin[17] = NULL;
    map->pin[18] = NULL;
    map->pin[19] = &sys.drv->io[24];
    map->pin[20] = &sys.drv->io[21];
    map->pin[21] = &sys.drv->io[23];
    map->pin[22] = NULL;
    map->pin[23] = NULL;
    map->pin[24] = &sys.drv->io[22];
    map->pin[25] = &sys.drv->io[25];
    map->pin[26] = &sys.drv->io[9];
    map->pin[27] = &sys.drv->io[10];
#if MOT_VARIANT == 22
    map->pin[28] = NULL;
    map->pin[29] = NULL;
#else
    map->pin[28] = &sys.drv->io[28];
    map->pin[29] = &sys.drv->io[29];
#endif
    map->pin[30] = NULL;
    map->pin[31] = NULL;
    map->pin[32] = NULL;
    map->pin[33] = NULL;
    map->pin[34] = NULL;
    map->pin[35] = NULL;
    map->pin[36] = NULL;
    map->pin[37] = NULL;
    map->pin[38] = NULL;
    map->pin[39] = NULL;
    map->pin[40] = NULL;
    map->pin[41] = NULL;
    map->pin[42] = NULL;
    map->pin[43] = NULL;
    map->pin[44] = NULL;
    map->pin[45] = &sys.drv->io[0];
    map->pin[46] = NULL;
    map->pin[47] = NULL;
    map->pin[48] = &sys.drv->io[1];
    map->pin[49] = &sys.drv->io[2];
    map->pin[50] = NULL;
    map->pin[51] = NULL;
    map->pin[52] = NULL;
    map->pin[53] = NULL;
    map->pin[54] = NULL;
    map->pin[55] = NULL;
    map->pin[56] = NULL;
    map->pin[57] = NULL;
    map->pin[58] = NULL;
    map->pin[59] = NULL;
    map->pin[60] = NULL;
    map->pin[61] = NULL;
    map->pin[62] = NULL;
    map->pin[63] = NULL;
    map->pin[64] = NULL;
    map->pin[65] = NULL;
    map->pin[66] = NULL;
    map->pin[67] = NULL;
    map->pin[68] = NULL;
    map->pin[69] = NULL;
    map->pin[70] = NULL;
    map->pin[71] = NULL;
    map->pin[72] = NULL;
    map->pin[73] = NULL;
    map->pin[74] = NULL;
    map->pin[75] = NULL;
    map->pin[76] = NULL;
    map->pin[77] = NULL;
    map->pin[78] = NULL;
    map->pin[79] = NULL;
    self->pins = map;
    self->input_pulse_counter_filter_level = 4;
}
