/* mot_023 0x517a, HAL slot +0xc4. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_pin_high(uint16_t pin)
{
    uint8_t num = pin & 0xf;

    switch (pin >> 4) {
    case 0:
        GPIO_WriteBit(GPIOA, 1 << num, Bit_SET);
        break;
    case 1:
        GPIO_WriteBit(GPIOB, 1 << num, Bit_SET);
        break;
    case 2:
        GPIO_WriteBit(GPIOC, 1 << num, Bit_SET);
        break;
    case 3:
        GPIO_WriteBit(GPIOD, 1 << num, Bit_SET);
        break;
    case 4:
        GPIO_WriteBit(GPIOE, 1 << num, Bit_SET);
        break;
    default:
        break;
    }
}
