/* mot_023 0x9d0a, Store +0x10f4: saves every parameter: the whole area erased and rewritten at half HCLK. GPLv3. */
#include "store.h"

uint8_t store_save_all(Store *self)
{
    uint8_t ok;

    self->mcu->hclk_div2();
    self->erase_all(self);
    ok = self->write_all(self);
    self->mcu->hclk_div1();
    return ok;
}
