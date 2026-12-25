/* mot_023 0x5012, HAL slot +0xb8. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_wwdg_init(Mcu *self)
{
    (void)self;
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_WWDG, ENABLE);
    WWDG_SetCounter(0x7f);
    WWDG_SetPrescaler(WWDG_Prescaler_1);
    WWDG_SetWindowValue(0x5f);
    WWDG_ClearFlag();
}
