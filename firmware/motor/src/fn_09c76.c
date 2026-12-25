/* mot_023 0x9c76, Store +0x10ec: saves one parameter by name: its pages erased and rewritten at half HCLK.
 * GPLv3. */
#include "store.h"

uint8_t store_save_key(Store *self, const char *key)
{
    uint8_t ok;

    self->mcu->hclk_div2();
    self->erase_key(self, key);
    ok = self->write_key(self, key);
    self->mcu->hclk_div1();
    return ok;
}
