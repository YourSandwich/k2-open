/* RFID board reference: start-up, the main loop, the watchdog feed and the discarding printf output (0x08004d64,
 * 0x08004830, 0x08004838). GPLv3. */
#include "app.h"
#include "rfd0.h"

int fputc(int ch, FILE *f)
{
    return ch;
}

void wdg_feed(void)
{
    fwdgt_counter_reload();
}

int main(void)
{
    systick_config();
    system_init();
    wdg_init();
    while (1) {
        rfid_poll();
        wdg_feed();
    }
}

uint32_t chip_id[3];

void chip_id_read(void)
{
    chip_id[0] = *(volatile uint32_t *)0x1FFFF7AC;
    chip_id[1] = *(volatile uint32_t *)0x1FFFF7B0;
    chip_id[2] = *(volatile uint32_t *)0x1FFFF7B4;
}

void extra_init(void)
{
}

void system_init(void)
{
    nvic_vector_table_set(NVIC_VECTTAB_FLASH, 0x3000);
    usart_init();
    beep_init();
    beep_off();
    chip_id_read();
    extra_init();
    i2c_gpio_init();
    timer5_init();
    led_init();
}

void wdg_init(void)
{
    if (rcu_flag_get(RCU_FLAG_FWDGTRST)) {
        rcu_all_reset_flag_clear();
    }
    fwdgt_config(1000, FWDGT_PSC_DIV64);
    fwdgt_enable();
}
