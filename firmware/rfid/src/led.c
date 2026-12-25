/* RFID board reference: the PA6 output, low at start, set after a good tag read, cleared by GET_RFID (0x08005aac,
 * 0x08005ae8). GPLv3. */
#include "app.h"
#include "rfd0.h"

void led_init(void)
{
    rcu_periph_clock_enable(RCU_GPIOA);
    gpio_mode_set(GPIOA, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, GPIO_PIN_6);
    gpio_output_options_set(GPIOA, GPIO_OTYPE_PP, GPIO_OSPEED_3, GPIO_PIN_6);
    gpio_bit_reset(GPIOA, GPIO_PIN_6);
}

void led_on(void)
{
    gpio_bit_set(GPIOA, GPIO_PIN_6);
}
