/* RFID board (rfd0_010) reference: the chip's addresses, registers and driver calls as the stock image uses them
 * (notes/boards/rfd0_010.md). Values come from the image's own code. Names and declarations of
 * registers and library calls are those of GigaDevice's GD32E23x library where it has them, Copyright (c) 2020,
 * GigaDevice Semiconductor Inc. (BSD, firmware/LICENSE.gigadevice). GPLv3. */
#ifndef RFD0_H
#define RFD0_H

#include <stdint.h>

#define BIT(x) ((uint32_t)((uint32_t)0x01U << (x)))
#define REG32(addr) (*(volatile uint32_t *)(uint32_t)(addr))

#include "core.h"

#define GPIOA ((uint32_t)0x48000000U)
#define GPIO_PIN_0 BIT(0)
#define GPIO_PIN_1 BIT(1)
#define GPIO_PIN_6 BIT(6)
#define GPIO_PIN_7 BIT(7)
#define GPIO_PIN_9 BIT(9)
#define GPIO_PIN_10 BIT(10)
#define GPIO_MODE_INPUT 0U
#define GPIO_MODE_OUTPUT 1U
#define GPIO_MODE_AF 2U
#define GPIO_PUPD_NONE 0U
#define GPIO_PUPD_PULLUP 1U
#define GPIO_OTYPE_PP 0U
#define GPIO_OTYPE_OD 1U
#define GPIO_OSPEED_1 1U
#define GPIO_OSPEED_3 3U
#define GPIO_AF_1 1U
#define GPIO_CTL(gpiox) REG32((gpiox) + 0x00U)
#define GPIO_OMODE(gpiox) REG32((gpiox) + 0x04U)
#define GPIO_OSPD(gpiox) REG32((gpiox) + 0x08U)
#define GPIO_PUD(gpiox) REG32((gpiox) + 0x0CU)
#define GPIO_ISTAT(gpiox) REG32((gpiox) + 0x10U)
#define GPIO_BOP(gpiox) REG32((gpiox) + 0x18U)
#define GPIO_AFSEL0(gpiox) REG32((gpiox) + 0x20U)
#define GPIO_AFSEL1(gpiox) REG32((gpiox) + 0x24U)
#define GPIO_BC(gpiox) REG32((gpiox) + 0x28U)

#define RCU ((uint32_t)0x40021000U)
#define RCU_CTL0 REG32(RCU + 0x00U)
#define RCU_CFG0 REG32(RCU + 0x04U)
#define RCU_INT REG32(RCU + 0x08U)
#define RCU_RSTSCK REG32(RCU + 0x24U)
#define RCU_CFG1 REG32(RCU + 0x2CU)
#define RCU_CFG2 REG32(RCU + 0x30U)
#define RCU_CTL1 REG32(RCU + 0x34U)
/* An RCU peripheral, flag or reset value packs its register's offset above bit 6 and its bit below bit 5. */
#define RCU_REG_VAL(periph) REG32(RCU + ((uint32_t)(periph) >> 6))
#define RCU_BIT_POS(val) ((uint32_t)(val) & 0x1FU)
#define IRC8M_VALUE 8000000U
#define HXTAL_VALUE 8000000U
#define LXTAL_VALUE 32768U
#define IRC28M_VALUE 28000000U
#define HXTAL_STARTUP_TIMEOUT 0xFFFFU

#define FMC_WS REG32(0x40022000U)

#define FWDGT ((uint32_t)0x40003000U)
#define FWDGT_CTL REG32(FWDGT + 0x00U)
#define FWDGT_PSC REG32(FWDGT + 0x04U)
#define FWDGT_RLD REG32(FWDGT + 0x08U)
#define FWDGT_STAT REG32(FWDGT + 0x0CU)
#define FWDGT_PSC_DIV64 4U
#define FWDGT_TIMEOUT 0xFFFFFU

#define TIMER0 ((uint32_t)0x40012C00U)
#define TIMER2 ((uint32_t)0x40000400U)
#define TIMER5 ((uint32_t)0x40001000U)
#define TIMER13 ((uint32_t)0x40002000U)
#define TIMER14 ((uint32_t)0x40014000U)
#define TIMER15 ((uint32_t)0x40014400U)
#define TIMER16 ((uint32_t)0x40014800U)
#define TIMER_CTL0(t) REG32((t) + 0x00U)
#define TIMER_CTL1(t) REG32((t) + 0x04U)
#define TIMER_DMAINTEN(t) REG32((t) + 0x0CU)
#define TIMER_INTF(t) REG32((t) + 0x10U)
#define TIMER_SWEVG(t) REG32((t) + 0x14U)
#define TIMER_CHCTL0(t) REG32((t) + 0x18U)
#define TIMER_CHCTL1(t) REG32((t) + 0x1CU)
#define TIMER_CHCTL2(t) REG32((t) + 0x20U)
#define TIMER_PSC(t) REG32((t) + 0x28U)
#define TIMER_CAR(t) REG32((t) + 0x2CU)
#define TIMER_CREP(t) REG32((t) + 0x30U)
#define TIMER_CH0CV(t) REG32((t) + 0x34U)
#define TIMER_CH1CV(t) REG32((t) + 0x38U)
#define TIMER_CH2CV(t) REG32((t) + 0x3CU)
#define TIMER_CH3CV(t) REG32((t) + 0x40U)
#define TIMER_CH_0 0U
#define TIMER_CH_1 1U
#define TIMER_CH_2 2U
#define TIMER_CH_3 3U
#define TIMER_OC_MODE_PWM0 0x60U
#define TIMER_INT_FLAG_UP 0x1U

#define USART0 ((uint32_t)0x40013800U)
#define USART1 ((uint32_t)0x40004400U)
#define USART_CTL0(u) REG32((u) + 0x00U)
#define USART_CTL1(u) REG32((u) + 0x04U)
#define USART_BAUD(u) REG32((u) + 0x0CU)
#define USART_RT(u) REG32((u) + 0x14U)
#define USART_INTC(u) REG32((u) + 0x20U)
#define USART_RDATA(u) REG32((u) + 0x24U)
#define USART_TDATA(u) REG32((u) + 0x28U)
#define USART_RFCS(u) REG32((u) + 0xD0U)
/* A USART flag or interrupt packs its register's offset above bit 6 and its bit below bit 5; an interrupt flag
 * also packs its enable register's offset above bit 22 and the enable bit at bits 16-20. */
#define USART_REG_VAL(u, offset) REG32((u) + (((uint32_t)(offset) & 0x0000FFFFU) >> 6))
#define USART_BIT_POS(val) ((uint32_t)(val) & 0x1FU)
#define USART_REG_VAL2(u, offset) REG32((u) + ((uint32_t)(offset) >> 22))
#define USART_BIT_POS2(val) (((uint32_t)(val) & 0x001F0000U) >> 16)
#define USART_RECEIVE_ENABLE 0x4U
#define USART_TRANSMIT_ENABLE 0x8U
#define USART_INT_RBNE 5U
#define USART_INT_RT 26U

#define NVIC_VECTTAB_FLASH ((uint32_t)0x08000000U)
#define disable_irq() __asm volatile("cpsid i" : : : "memory")

typedef enum { RESET = 0, SET = 1 } FlagStatus;
typedef enum { ERROR = 0, SUCCESS = 1 } ErrStatus;

typedef enum {
    RCU_GPIOA = 0x511,
    RCU_USART0 = 0x60E,
    RCU_TIMER2 = 0x701,
    RCU_TIMER5 = 0x704,
} rcu_periph_enum;

typedef enum {
    RCU_TIMER0RST = 0x30B,
    RCU_USART0RST = 0x30E,
    RCU_TIMER14RST = 0x310,
    RCU_TIMER15RST = 0x311,
    RCU_TIMER16RST = 0x312,
    RCU_TIMER2RST = 0x401,
    RCU_TIMER5RST = 0x404,
    RCU_TIMER13RST = 0x408,
    RCU_USART1RST = 0x411,
} rcu_periph_reset_enum;

typedef enum { RCU_FLAG_FWDGTRST = 0x91D } rcu_flag_enum;

typedef enum { CK_SYS, CK_AHB, CK_APB1, CK_APB2, CK_ADC, CK_USART } rcu_clock_freq_enum;

typedef enum {
    USART_FLAG_ORERR = 0x703,
    USART_FLAG_RBNE = 0x705,
    USART_FLAG_TBE = 0x707,
    USART_FLAG_RT = 0x70B,
} usart_flag_enum;

typedef enum {
    USART_INT_FLAG_IDLE = 0x07040004,
    USART_INT_FLAG_RBNE = 0x07050005,
    USART_INT_FLAG_RFF = 0x340F3409,
} usart_interrupt_flag_enum;

/* Field offsets as 0x0800627c fills them: halfwords at +0..+6, the period word at +8, a byte at +12. */
typedef struct {
    uint16_t prescaler;
    uint16_t alignedmode;
    uint16_t counterdirection;
    uint16_t clockdivision;
    uint32_t period;
    uint8_t repetitioncounter;
} timer_parameter_struct;

/* Field offsets as 0x08004540 fills them: six halfwords. */
typedef struct {
    uint16_t outputstate;
    uint16_t outputnstate;
    uint16_t ocpolarity;
    uint16_t ocnpolarity;
    uint16_t ocidlestate;
    uint16_t ocnidlestate;
} timer_oc_parameter_struct;

extern uint32_t SystemCoreClock;

void SystemInit(void);
void gpio_mode_set(uint32_t gpio_periph, uint32_t mode, uint32_t pull_up_down, uint32_t pin);
void gpio_output_options_set(uint32_t gpio_periph, uint8_t otype, uint32_t speed, uint32_t pin);
void gpio_bit_set(uint32_t gpio_periph, uint32_t pin);
void gpio_bit_reset(uint32_t gpio_periph, uint32_t pin);
FlagStatus gpio_input_bit_get(uint32_t gpio_periph, uint32_t pin);
void gpio_af_set(uint32_t gpio_periph, uint32_t alt_func_num, uint32_t pin);
void rcu_periph_clock_enable(rcu_periph_enum periph);
void rcu_periph_reset_enable(rcu_periph_reset_enum periph_reset);
void rcu_periph_reset_disable(rcu_periph_reset_enum periph_reset);
FlagStatus rcu_flag_get(rcu_flag_enum flag);
void rcu_all_reset_flag_clear(void);
uint32_t rcu_clock_freq_get(rcu_clock_freq_enum clock);
ErrStatus fwdgt_config(uint16_t reload_value, uint8_t prescaler_div);
void fwdgt_counter_reload(void);
void fwdgt_enable(void);
void nvic_irq_enable(uint8_t nvic_irq, uint8_t nvic_irq_priority);
void nvic_system_reset(void);
void nvic_vector_table_set(uint32_t nvic_vict_tab, uint32_t offset);
void timer_deinit(uint32_t timer_periph);
void timer_struct_para_init(timer_parameter_struct *initpara);
void timer_init(uint32_t timer_periph, timer_parameter_struct *initpara);
void timer_enable(uint32_t timer_periph);
void timer_auto_reload_shadow_enable(uint32_t timer_periph);
void timer_channel_output_struct_para_init(timer_oc_parameter_struct *ocpara);
void timer_channel_output_config(uint32_t timer_periph, uint16_t channel, timer_oc_parameter_struct *ocpara);
void timer_channel_output_pulse_value_config(uint32_t timer_periph, uint16_t channel, uint32_t pulse);
void timer_channel_output_mode_config(uint32_t timer_periph, uint16_t channel, uint16_t ocmode);
void timer_channel_output_shadow_config(uint32_t timer_periph, uint16_t channel, uint16_t ocshadow);
void timer_interrupt_enable(uint32_t timer_periph, uint32_t interrupt);
FlagStatus timer_interrupt_flag_get(uint32_t timer_periph, uint32_t interrupt);
void timer_interrupt_flag_clear(uint32_t timer_periph, uint32_t interrupt);
void usart_deinit(uint32_t usart_periph);
void usart_baudrate_set(uint32_t usart_periph, uint32_t baudval);
void usart_parity_config(uint32_t usart_periph, uint32_t paritycfg);
void usart_word_length_set(uint32_t usart_periph, uint32_t wlen);
void usart_stop_bit_set(uint32_t usart_periph, uint32_t stblen);
void usart_enable(uint32_t usart_periph);
void usart_transmit_config(uint32_t usart_periph, uint32_t txconfig);
void usart_receive_config(uint32_t usart_periph, uint32_t rxconfig);
void usart_receiver_timeout_threshold_config(uint32_t usart_periph, uint32_t rtimeout);
void usart_receiver_timeout_enable(uint32_t usart_periph);
void usart_data_transmit(uint32_t usart_periph, uint32_t data);
uint16_t usart_data_receive(uint32_t usart_periph);
void usart_interrupt_enable(uint32_t usart_periph, uint16_t interrupt);
FlagStatus usart_flag_get(uint32_t usart_periph, usart_flag_enum flag);
void usart_flag_clear(uint32_t usart_periph, usart_flag_enum flag);
FlagStatus usart_interrupt_flag_get(uint32_t usart_periph, usart_interrupt_flag_enum int_flag);
void usart_interrupt_flag_clear(uint32_t usart_periph, usart_interrupt_flag_enum int_flag);

#endif
