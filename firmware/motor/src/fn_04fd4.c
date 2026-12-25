/* mot_023 0x4fd4, HAL slot +0xb4. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_iwdg_init(Mcu *self)
{
    (void)self;
    IWDG_WriteAccessCmd(IWDG_WriteAccess_Enable);
    IWDG_SetPrescaler(IWDG_Prescaler_4);
    IWDG_SetReload(10);
    IWDG_ReloadCounter();
}
