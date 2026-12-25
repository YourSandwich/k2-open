/* mot_023 0x50cc, HAL slot +0xc0: a pin set to the opposite of its input level. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_pin_toggle(uint16_t pin)
{
    uint8_t num = pin & 0xf;

    switch (pin >> 4) {
    case 0:
        GPIO_WriteBit(GPIOA, 1 << num, !GPIO_ReadInputDataBit(GPIOA, 1 << num));
        break;
    case 1:
        GPIO_WriteBit(GPIOB, 1 << num, !GPIO_ReadInputDataBit(GPIOB, 1 << num));
        break;
    case 2:
        GPIO_WriteBit(GPIOC, 1 << num, !GPIO_ReadInputDataBit(GPIOC, 1 << num));
        break;
    case 3:
        GPIO_WriteBit(GPIOD, 1 << num, !GPIO_ReadInputDataBit(GPIOD, 1 << num));
        break;
    case 4:
        GPIO_WriteBit(GPIOE, 1 << num, !GPIO_ReadInputDataBit(GPIOE, 1 << num));
        break;
    default:
        break;
    }
}
