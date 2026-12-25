/* The motor app's HAL object, stock's `mcu` at 0x20001ccc: fields at stock's offsets, added as the functions that use them
 * are written (notes/boards/mot_023.md, "Chip and core"). GPLv3. */
#ifndef MCU_H
#define MCU_H

#include <stdint.h>

typedef struct Mcu Mcu;

/* A pin the app uses: its number (port * 16 + bit, written by hal_pin_map_init) and its mode code (0: not set up). */
typedef struct {
    uint16_t num;
    uint32_t mode;
} Pin;

/* PA0 .. PE15: the pin record of each port pin the app uses, NULL for the others. */
typedef struct {
    Pin *pin[80];
} PinMap;

struct Mcu {
    PinMap *pins;
    float task_period_s;
    float pwm_period_s;
    uint32_t sysclk;
    uint32_t hse;
    uint32_t baud;
    uint32_t hclk;
    uint32_t pll_mult;
    uint32_t pllmul_cfg;
    uint32_t pll_src;
    uint32_t sws;
    uint16_t counter_reload;
    uint16_t input_pulse_counter_filter_level;
    uint16_t input_pulse_counter_trigger_mode;
    uint16_t ticks_per_ms;
    uint16_t pwm_period;
    int16_t adc1_calibration;
    int16_t adc2_calibration;
    uint16_t duty[4];
    uint8_t ahb_shift;
    uint8_t ticks_per_us;
    uint8_t (*spi_xfer)(uint16_t *tx, uint8_t *rx, uint16_t len, uint16_t timeout);
    uint8_t (*spi_write)(uint8_t reg, uint8_t *data, uint16_t len);
    void (*encoder_read)(Mcu *self, uint8_t *rx);
    uint8_t (*spi_send)(uint16_t data);
    uint8_t (*spi_receive)(void);
    uint8_t (*setup)(Mcu *self);
    uint8_t (*uart_rx_frame)(Mcu *self, uint16_t *len);
    uint8_t (*tim1_update_pending)(void);
    uint8_t (*exti8_pending)(void);
    uint16_t (*tim1_counting_down)(void);
    uint16_t (*gpio_mode)(uint16_t v);
    uint16_t (*pin_read)(uint16_t pin);
    uint16_t (*step_count)(void);
    int16_t (*adc_read)(uint8_t unit, uint8_t ch);
    void (*chip_uid)(uint32_t *uid);
    void (*construct)(Mcu *self);
    void (*clock_reset)(Mcu *self);
    void (*clock_init)(Mcu *self);
    void (*gpio_init_all)(Mcu *self);
    void (*adc_init)(Mcu *self);
    void (*uart_init)(Mcu *self);
    void (*rs485_dma_init)(Mcu *self);
    void (*pwm_init)(Mcu *self);
    void (*nop)(Mcu *self);
    void (*spi_init)(Mcu *self);
    void (*flash_clock)(Mcu *self);
    void (*step_counter_init)(Mcu *self);
    void (*dir_irq_init)(Mcu *self);
    void (*iwdg_init)(Mcu *self);
    void (*wwdg_init)(Mcu *self);
    void (*delay_init)(Mcu *self);
    void (*pin_toggle)(uint16_t pin);
    void (*pin_high)(uint16_t pin);
    void (*pin_low)(uint16_t pin);
    void (*delay_ms)(Mcu *self, uint16_t n);
    void (*delay_us)(Mcu *self, uint32_t n);
    void (*timers_on)(uint8_t on);
    void (*timers_off)(void);
    void (*gpio_init)(Mcu *self, uint16_t pin, uint16_t mode);
    void (*set_duty)(Mcu *self, uint8_t ch, float duty);
    void (*set_duties)(Mcu *self, float a, float b, float c, float d);
    void (*tim1_update_irq_on)(void);
    void (*irq_enable)(void);
    void (*irq_disable)(void);
    void (*adc_start_injected)(void);
    void (*adc_wait_injected)(void);
    void (*flash_page_program)(uint32_t base, uint32_t page, uint32_t *data);
    void (*flash_halfword_program)(uint32_t base, uint32_t offset, uint16_t data);
    void (*flash_page_erase)(uint32_t base, uint32_t page);
    void (*flash_block_erase)(uint32_t base, uint32_t kb);
    void (*nop_10c)(void);
    void (*flash_fast_unlock)(void);
    void (*flash_fast_lock)(void);
    void (*flash_unlock)(void);
    void (*flash_lock)(void);
    void (*flash_clear_flags)(void);
    void (*step_count_clear)(void);
    void (*step_count_set)(uint16_t n);
    void (*step_count_add)(uint16_t n);
    void (*step_timer_on)(void);
    void (*step_timer_off)(void);
    void (*usart_tx_dma_on)(void);
    void (*periph_reset)(void);
    void (*pin_map_init)(Mcu *self);
    void (*dma_tx_start)(uint32_t addr, uint32_t len);
    void (*step_count_up)(void);
    void (*step_count_down)(void);
    void (*iwdg_enable)(uint16_t ignored);
    void (*wwdg_enable)(void);
    void (*iwdg_feed)(void);
    void (*wwdg_feed)(void);
    void (*uart_putc)(uint16_t c);
    void (*nop_164)(void);
    void (*rs485_send_text)(void);
    void (*rs485_send_bin)(void);
    void (*nop_170)(void);
    void (*hclk_div1)(void);
    void (*hclk_div2)(void);
    void (*tim1_update_clear)(void);
    void (*exti8_clear)(void);
};

void hal_clock_init(Mcu *self);
uint8_t hal_setup(Mcu *self);
void mcu_construct(Mcu *self);
void hal_gpio_init_all(Mcu *self);
void mcu_nop(Mcu *self);
void mcu_delay_init(Mcu *self);
void mcu_delay_ms(Mcu *self, uint16_t n);
void mcu_delay_us(Mcu *self, uint32_t n);
uint16_t hal_gpio_mode(uint16_t v);
void hal_set_duty(Mcu *self, uint8_t ch, float duty);
void hal_set_duties(Mcu *self, float a, float b, float c, float d);
uint8_t hal_spi_xfer(uint16_t *tx, uint8_t *rx, uint16_t len, uint16_t timeout);
void hal_irq_enable(void);
void hal_irq_disable(void);
void hal_adc_start_injected(void);
void hal_nop_10c(void);
void hal_step_count_clear(void);
void hal_step_count_add(uint16_t n);
void hal_pin_map_init(Mcu *self);
void hal_nop_164(void);
void hal_hclk_div1(void);
void hal_hclk_div2(void);
void hal_tim1_update_clear(void);
uint16_t hal_tim1_counting_down(void);
void hal_chip_uid(uint32_t *uid);
void hal_clock_reset(Mcu *self);
void hal_adc_init(Mcu *self);
void hal_uart_init(Mcu *self);
void hal_dma_tx_start(uint32_t addr, uint32_t len);
void hal_rs485_dma_init(Mcu *self);
void hal_usart_tx_dma_on(void);
void hal_gpio_init(Mcu *self, uint16_t pin, uint16_t mode);
void hal_timers_on(uint8_t on);
void hal_timers_off(void);
void hal_step_timer_on(void);
void hal_step_timer_off(void);
void hal_pwm_init(Mcu *self);
void hal_spi_init(Mcu *self);
void hal_flash_clock(Mcu *self);
void hal_step_count_up(void);
void hal_step_count_down(void);
void hal_step_counter_init(Mcu *self);
void hal_dir_irq_init(Mcu *self);
void hal_iwdg_init(Mcu *self);
void hal_iwdg_feed(void);
void hal_wwdg_feed(void);
void hal_wwdg_init(Mcu *self);
uint16_t hal_pin_read(uint16_t pin);
void hal_pin_toggle(uint16_t pin);
void hal_pin_high(uint16_t pin);
void hal_pin_low(uint16_t pin);
void hal_adc_wait_injected(void);
int16_t hal_adc_read(uint8_t unit, uint8_t ch);
uint8_t hal_spi_send(uint16_t data);
void hal_encoder_read(Mcu *self, uint8_t *rx);
uint8_t hal_spi_receive(void);
void hal_tim1_update_irq_on(void);
void hal_flash_page_program(uint32_t base, uint32_t page, uint32_t *data);
void hal_flash_halfword_program(uint32_t base, uint32_t offset, uint16_t data);
void hal_flash_page_erase(uint32_t base, uint32_t page);
void hal_flash_block_erase(uint32_t base, uint32_t kb);
void hal_flash_fast_unlock(void);
void hal_flash_fast_lock(void);
void hal_flash_unlock(void);
void hal_flash_lock(void);
void hal_flash_clear_flags(void);
uint16_t hal_step_count(void);
void hal_step_count_set(uint16_t n);
void hal_periph_reset(void);
void hal_iwdg_enable(uint16_t ignored);
void hal_wwdg_enable(void);
void hal_uart_putc(uint16_t c);
void hal_rs485_send_text(void);
uint8_t hal_tim1_update_pending(void);
uint8_t hal_exti8_pending(void);
void hal_exti8_clear(void);
uint8_t hal_spi_write(uint8_t reg, uint8_t *data, uint16_t len);
uint8_t hal_uart_rx_frame(Mcu *self, uint16_t *len);
void hal_rs485_send_bin(void);
void hal_nop_170(void);

/* The RS485 buffers: DMA1 channel 3 receives into rs485_rx; replies are built in rs485_out (text, or
 * rs485_out_len bytes) and copied into rs485_tx_dma at rs485_tx_off, which channel 2 sends. */
extern uint8_t rs485_rx[100];
extern char rs485_tx_dma[256];
extern char rs485_out[256];
extern uint16_t rs485_tx_off, rs485_dma_used, rs485_out_len;
#if MOT_VARIANT == 22
extern char rs485_dbuf[2][256];
extern int8_t rs485_dbuf_idx;
#endif

#endif
