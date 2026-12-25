/* mot_023 0x5040, HAL slot +0x70: a pin's input level; 1 for a port past E. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

uint16_t hal_pin_read(uint16_t pin)
{
    uint8_t num = pin & 0xf;

    switch (pin >> 4) {
    case 0:
        return GPIO_ReadInputDataBit(GPIOA, 1 << num);
    case 1:
        return GPIO_ReadInputDataBit(GPIOB, 1 << num);
    case 2:
        return GPIO_ReadInputDataBit(GPIOC, 1 << num);
    case 3:
        return GPIO_ReadInputDataBit(GPIOD, 1 << num);
    case 4:
        return GPIO_ReadInputDataBit(GPIOE, 1 << num);
    default:
        return 1;
    }
}
