/* mot_023 0x4ba4, HAL slot +0xdc: a pin's port clock on and the pin set up at 50 MHz in the mode the object's
 * +0x6c lookup gives for `mode`; pin = port * 16 + bit, ports A-E. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

void hal_gpio_init(Mcu *self, uint16_t pin, uint16_t mode)
{
    GPIO_InitTypeDef init = {0};

    init.GPIO_Pin = 1 << (pin & 0xf);
    init.GPIO_Mode = self->gpio_mode(mode);
    init.GPIO_Speed = GPIO_Speed_50MHz;
    switch (pin >> 4) {
    case 0:
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
        GPIO_Init(GPIOA, &init);
        break;
    case 1:
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
        GPIO_Init(GPIOB, &init);
        break;
    case 2:
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC, ENABLE);
        GPIO_Init(GPIOC, &init);
        break;
    case 3:
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOD, ENABLE);
        GPIO_Init(GPIOD, &init);
        break;
    case 4:
        RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOE, ENABLE);
        GPIO_Init(GPIOE, &init);
        break;
    default:
        break;
    }
}
