/* mot_023 0x5780: fills the HAL object's method slots, then starts the hardware in stock's order. GPLv3. */
#include "ch32v30x.h"
#include "mcu.h"

#if MOT_VARIANT == 22
void hal_rs485_send_dbuf(void);
#endif

uint8_t hal_setup(Mcu *self)
{
    self->clock_reset = hal_clock_reset;
    self->clock_init = hal_clock_init;
    self->gpio_init_all = hal_gpio_init_all;
    self->adc_init = hal_adc_init;
    self->uart_init = hal_uart_init;
    self->rs485_dma_init = hal_rs485_dma_init;
    self->pwm_init = hal_pwm_init;
    self->nop = mcu_nop;
    self->spi_init = hal_spi_init;
    self->flash_clock = hal_flash_clock;
    self->step_counter_init = hal_step_counter_init;
    self->dir_irq_init = hal_dir_irq_init;
    self->iwdg_init = hal_iwdg_init;
    self->wwdg_init = hal_wwdg_init;
    self->delay_init = mcu_delay_init;
    self->pin_toggle = hal_pin_toggle;
    self->pin_high = hal_pin_high;
    self->pin_low = hal_pin_low;
    self->pin_read = hal_pin_read;
    self->delay_ms = mcu_delay_ms;
    self->delay_us = mcu_delay_us;
    self->adc_read = hal_adc_read;
    self->timers_on = hal_timers_on;
    self->timers_off = hal_timers_off;
    self->gpio_init = hal_gpio_init;
    self->gpio_mode = hal_gpio_mode;
    self->set_duty = hal_set_duty;
    self->set_duties = hal_set_duties;
    self->spi_xfer = hal_spi_xfer;
    self->spi_write = hal_spi_write;
    self->encoder_read = hal_encoder_read;
    self->spi_send = hal_spi_send;
    self->spi_receive = hal_spi_receive;
    self->tim1_update_irq_on = hal_tim1_update_irq_on;
    self->irq_enable = hal_irq_enable;
    self->irq_disable = hal_irq_disable;
    self->adc_start_injected = hal_adc_start_injected;
    self->adc_wait_injected = hal_adc_wait_injected;
    self->flash_page_program = hal_flash_page_program;
    self->flash_halfword_program = hal_flash_halfword_program;
    self->flash_page_erase = hal_flash_page_erase;
    self->flash_block_erase = hal_flash_block_erase;
    self->nop_10c = hal_nop_10c;
    self->flash_fast_unlock = hal_flash_fast_unlock;
    self->flash_fast_lock = hal_flash_fast_lock;
    self->flash_unlock = hal_flash_unlock;
    self->flash_lock = hal_flash_lock;
    self->flash_clear_flags = hal_flash_clear_flags;
    self->step_count = hal_step_count;
    self->step_count_clear = hal_step_count_clear;
    self->step_count_set = hal_step_count_set;
    self->step_count_add = hal_step_count_add;
    self->step_timer_on = hal_step_timer_on;
    self->step_timer_off = hal_step_timer_off;
    self->usart_tx_dma_on = hal_usart_tx_dma_on;
    self->uart_rx_frame = hal_uart_rx_frame;
    self->periph_reset = hal_periph_reset;
    self->pin_map_init = hal_pin_map_init;
    self->dma_tx_start = hal_dma_tx_start;
    self->step_count_up = hal_step_count_up;
    self->step_count_down = hal_step_count_down;
    self->iwdg_enable = hal_iwdg_enable;
    self->wwdg_enable = hal_wwdg_enable;
    self->iwdg_feed = hal_iwdg_feed;
    self->wwdg_feed = hal_wwdg_feed;
    self->uart_putc = hal_uart_putc;
#if MOT_VARIANT == 22
    self->nop_164 = hal_rs485_send_dbuf;
#else
    self->nop_164 = hal_nop_164;
#endif
    self->rs485_send_text = hal_rs485_send_text;
    self->rs485_send_bin = hal_rs485_send_bin;
#if MOT_VARIANT == 22
    self->nop_170 = hal_nop_164;
#else
    self->nop_170 = hal_nop_170;
#endif
    self->hclk_div1 = hal_hclk_div1;
    self->hclk_div2 = hal_hclk_div2;
    self->tim1_update_pending = hal_tim1_update_pending;
    self->exti8_pending = hal_exti8_pending;
    self->tim1_update_clear = hal_tim1_update_clear;
    self->exti8_clear = hal_exti8_clear;
    self->tim1_counting_down = hal_tim1_counting_down;
    self->chip_uid = hal_chip_uid;
    self->hclk = self->sysclk;
    hal_pin_map_init(self);
    self->uart_init(self);
    self->rs485_dma_init(self);
    self->flash_clock(self);
    self->gpio_init_all(self);
    self->adc_init(self);
    self->pwm_init(self);
    self->nop(self);
    self->spi_init(self);
    self->step_counter_init(self);
    self->iwdg_init(self);
    self->wwdg_init(self);
    self->delay_init(self);
    return 1;
}
