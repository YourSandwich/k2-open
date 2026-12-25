/* CFS board (cfs0_153) reference: the GD32F303's registers and library calls as stock's code uses them. Their names and
 * declarations are those of GigaDevice's GD32F30x library, Copyright (c) 2020, GigaDevice Semiconductor Inc. (BSD,
 * firmware/LICENSE.gigadevice); addresses and values were read from the image (notes/boards/cfs0_153.md).
 * firmware/cfs/README.md says which names the GD32F30x manual has. Parameters are 32-bit, as stock's
 * code reads each argument register whole. GPLv3. */
#ifndef CFS0_H
#define CFS0_H

#include <stdint.h>

#define BIT(x) ((uint32_t)((uint32_t)0x01U << (x)))
#define REG32(addr) (*(volatile uint32_t *)(uint32_t)(addr))
#define REG16(addr) (*(volatile uint16_t *)(uint32_t)(addr))
#define REG8(addr) (*(volatile uint8_t *)(uint32_t)(addr))

/* stock keeps these zero objects in RW, where other small ones of its are ZI; clang would put them in .bss. */
#define CFS0_RW(name) __attribute__((section(".data." #name)))

#include "core.h"

/* A shift by a register on the core: only the amount's low byte counts, and 32 or more shifts every bit out. */
static inline uint32_t lsl_reg(uint32_t value, uint32_t amount)
{
    return ((amount & 0xFFU) < 32U) ? value << (amount & 0xFFU) : 0U;
}

typedef enum { RESET = 0, SET = 1 } FlagStatus;
typedef enum { ERROR = 0, SUCCESS = 1 } ErrStatus;
typedef enum { DISABLE = 0, ENABLE = 1 } ControlStatus;
typedef enum { FMC_READY = 0, FMC_BUSY, FMC_PGERR, FMC_WPERR, FMC_TOERR } fmc_state_enum;
typedef enum { CK_SYS = 0, CK_AHB, CK_APB1, CK_APB2 } rcu_clock_freq_enum;

#define RCU ((uint32_t)0x40021000U)
#define RCU_CTL REG32(RCU + 0x00U)
#define RCU_CFG0 REG32(RCU + 0x04U)
#define RCU_INT REG32(RCU + 0x08U)
#define RCU_APB1EN REG32(RCU + 0x1CU)
#define RCU_BDCTL REG32(RCU + 0x20U)
#define RCU_RSTSCK REG32(RCU + 0x24U)
#define RCU_CFG1 REG32(RCU + 0x2CU)
#define RCU_DSV REG32(RCU + 0x34U)
#define RCU_ADDCTL REG32(RCU + 0xC0U)
/* An RCU peripheral or reset value packs its register's offset above bit 6 and its bit below bit 5. */
#define RCU_REGIDX_BIT(offset, bit) (((uint32_t)(offset) << 6) | (uint32_t)(bit))
#define RCU_REG_VAL(periph) REG32(RCU + ((uint32_t)(periph) >> 6))
#define RCU_BIT_POS(val) ((uint32_t)(val) & 0x1FU)
#define RCU_APB2RST_OFFSET 0x0CU
#define RCU_APB1RST_OFFSET 0x10U
#define RCU_CTL_IRC8MEN BIT(0)
#define RCU_CTL_IRC8MADJ 0xF8U
#define RCU_CTL_HXTALEN BIT(16)
#define RCU_CTL_HXTALSTB BIT(17)
#define RCU_CTL_HXTALBPS BIT(18)
#define RCU_CTL_CKMEN BIT(19)
#define RCU_CTL_PLLEN BIT(24)
#define RCU_CTL_PLLSTB BIT(25)
#define RCU_CFG0_SCS 0x3U
#define RCU_CFG0_SCSS 0xCU
#define RCU_CFG0_AHBPSC 0xF0U
#define RCU_CFG0_APB1PSC 0x700U
#define RCU_CFG0_APB2PSC 0x3800U
#define RCU_CFG0_ADCPSC 0xC000U
#define RCU_CFG0_PLLSEL BIT(16)
#define RCU_CFG0_PREDV0 BIT(17)
#define RCU_CFG0_PLLMF 0x3C0000U
#define RCU_CFG0_USBDPSC (3U << 22)
#define RCU_CFG0_CKOUT0SEL (7U << 24)
#define RCU_CFG0_PLLMF_4 BIT(27)
#define RCU_CFG0_ADCPSC_2 BIT(28)
#define RCU_CFG0_PLLMF_5 BIT(30)
#define RCU_CFG1_ADCPSC_3 BIT(29)
#define RCU_CFG1_PLLPRESEL BIT(30)
#define RCU_APB1EN_PMUEN BIT(28)
#define RCU_BDCTL_LXTALEN BIT(0)
#define RCU_BDCTL_LXTALBPS BIT(2)
#define RCU_BDCTL_LXTALDRI (3U << 3)
#define RCU_BDCTL_RTCSRC (3U << 8)
#define RCU_BDCTL_BKPRST BIT(16)
#define RCU_RSTSCK_RSTFC BIT(24)
#define RCU_ADDCTL_CK48MSEL BIT(0)
#define RCU_DSV_DSLPVS 7U
#define RCU_PREDV0_DIV2 1U
#define RCU_INT_CLEAR_ALL 0x009F0000U
#define RCU_AHB_CKSYS_DIV1 0x0U
#define RCU_AHB_CKSYS_DIV2 0x80U
#define RCU_APB2_CKAHB_DIV1 0x0U
#define RCU_APB1_CKAHB_DIV2 0x400U
#define RCU_PLL_MUL30 0x08340000U
#define RCU_CKSYSSRC_PLL 0x2U
#define RCU_SCSS_PLL 0x8U
#define IRC8M_VALUE 8000000U
#define HXTAL_VALUE 8000000U
#define IRC48M_VALUE 48000000U
#define HXTAL_STARTUP_TIMEOUT 0xFFFFU
#define LXTAL_STARTUP_TIMEOUT 0x3FFFFFFU
#define IRC8M_STARTUP_TIMEOUT 0x500U
#define OSC_STARTUP_TIMEOUT 0xFFFFFU
#define RCU_IRC8M RCU_REGIDX_BIT(0x00U, 0U)
#define RCU_HXTAL RCU_REGIDX_BIT(0x00U, 16U)
#define RCU_PLL_CK RCU_REGIDX_BIT(0x00U, 24U)
#define RCU_LXTAL RCU_REGIDX_BIT(0x20U, 0U)
#define RCU_IRC40K RCU_REGIDX_BIT(0x24U, 0U)
#define RCU_IRC48M RCU_REGIDX_BIT(0xC0U, 16U)
#define RCU_FLAG_IRC8MSTB RCU_REGIDX_BIT(0x00U, 1U)
#define RCU_FLAG_HXTALSTB RCU_REGIDX_BIT(0x00U, 17U)
#define RCU_FLAG_PLLSTB RCU_REGIDX_BIT(0x00U, 25U)
#define RCU_FLAG_LXTALSTB RCU_REGIDX_BIT(0x20U, 1U)
#define RCU_FLAG_IRC40KSTB RCU_REGIDX_BIT(0x24U, 1U)
#define RCU_FLAG_IRC48MSTB RCU_REGIDX_BIT(0xC0U, 17U)

#define PMU ((uint32_t)0x40007000U)
#define PMU_CTL REG32(PMU + 0x00U)
#define PMU_CS REG32(PMU + 0x04U)
#define PMU_CTL_LDOVS 0xC000U
#define PMU_CTL_HDEN BIT(16)
#define PMU_CTL_HDS BIT(17)
#define PMU_CS_HDRF BIT(16)
#define PMU_CS_HDSRF BIT(17)

#define ADC0 ((uint32_t)0x40012400U)
#define ADC1 ((uint32_t)0x40012800U)
#define ADC2 ((uint32_t)0x40013C00U)
#define ADC_STAT(adc) REG32((adc) + 0x00U)
#define ADC_CTL0(adc) REG32((adc) + 0x04U)
#define ADC_CTL1(adc) REG32((adc) + 0x08U)
#define ADC_SAMPT0(adc) REG32((adc) + 0x0CU)
#define ADC_SAMPT1(adc) REG32((adc) + 0x10U)
#define ADC_IOFF(adc, n) REG32((adc) + 0x14U + 4U * (n))
#define ADC_WDHT(adc) REG32((adc) + 0x24U)
#define ADC_WDLT(adc) REG32((adc) + 0x28U)
#define ADC_RSQ0(adc) REG32((adc) + 0x2CU)
#define ADC_RSQ1(adc) REG32((adc) + 0x30U)
#define ADC_RSQ2(adc) REG32((adc) + 0x34U)
#define ADC_ISQ(adc) REG32((adc) + 0x38U)
#define ADC_IDATA(adc, n) REG32((adc) + 0x3CU + 4U * (n))
#define ADC_RDATA(adc) REG32((adc) + 0x4CU)
#define ADC_OVSAMPCTL(adc) REG32((adc) + 0x80U)
#define ADC_STAT_WDE BIT(0)
#define ADC_STAT_EOC BIT(1)
#define ADC_STAT_EOIC BIT(2)
#define ADC_CTL0_WDCHSEL 0x1FU
#define ADC_CTL0_EOCIE BIT(5)
#define ADC_CTL0_WDEIE BIT(6)
#define ADC_CTL0_EOICIE BIT(7)
#define ADC_CTL0_SM BIT(8)
#define ADC_CTL0_WDSC BIT(9)
#define ADC_CTL0_ICA BIT(10)
#define ADC_CTL0_DISRC BIT(11)
#define ADC_CTL0_DISIC BIT(12)
#define ADC_CTL0_DISNUM (7U << 13)
#define ADC_CTL0_SYNCM (0xFU << 16)
#define ADC_CTL0_IWDEN BIT(22)
#define ADC_CTL0_RWDEN BIT(23)
#define ADC_CTL1_ADCON BIT(0)
#define ADC_CTL1_CTN BIT(1)
#define ADC_CTL1_CLB BIT(2)
#define ADC_CTL1_RSTCLB BIT(3)
#define ADC_CTL1_DMA BIT(8)
#define ADC_CTL1_DAL BIT(11)
#define ADC_CTL1_TSVREN BIT(23)
#define ADC_OVSAMPCTL_OVSEN BIT(0)
#define ADC_OVSAMPCTL_OVSR (7U << 2)
#define ADC_OVSAMPCTL_OVSS (0xFU << 5)
#define ADC_OVSAMPCTL_TOVS BIT(9)
#define ADC_OVSAMPCTL_DRES (3U << 12)
#define ADC_12BIT_DATA 0xFFFU
#define ADC_CTL1_ETSIC (7U << 12)
#define ADC_CTL1_ETEIC BIT(15)
#define ADC_CTL1_ETSRC (7U << 17)
#define ADC_CTL1_ETERC BIT(20)
#define ADC_CTL1_SWICST BIT(21)
#define ADC_CTL1_SWRCST BIT(22)
#define ADC_RSQ0_RL (0xFU << 20)
#define ADC_ISQ_IL (3U << 20)
#define ADC_REGULAR_CHANNEL 0x01U
#define ADC_INSERTED_CHANNEL 0x02U
#define ADC_REGULAR_INSERTED_CHANNEL 0x03U

#define USART0 ((uint32_t)0x40013800U)
#define USART1 ((uint32_t)0x40004400U)
#define USART2 ((uint32_t)0x40004800U)
#define UART3 ((uint32_t)0x40004C00U)
#define UART4 ((uint32_t)0x40005000U)
#define USART_DATA(u) REG32((u) + 0x04U)
#define USART_BAUD(u) REG32((u) + 0x08U)
#define USART_CTL0(u) REG32((u) + 0x0CU)
#define USART_CTL1(u) REG32((u) + 0x10U)
#define USART_CTL2(u) REG32((u) + 0x14U)
#define USART_GP(u) REG32((u) + 0x18U)
#define USART_CTL3(u) REG32((u) + 0x80U)
#define USART_RT(u) REG32((u) + 0x84U)
#define USART_CTL0_SBKCMD BIT(0)
#define USART_CTL0_RWU BIT(1)
#define USART_CTL0_REN BIT(2)
#define USART_CTL0_TEN BIT(3)
#define USART_CTL0_PM (3U << 9)
#define USART_CTL0_WM BIT(11)
#define USART_CTL0_WL BIT(12)
#define USART_CTL0_UEN BIT(13)
#define USART_CTL1_ADDR 0xFU
#define USART_CTL1_LBLEN BIT(5)
#define USART_CTL1_CLEN BIT(8)
#define USART_CTL1_CPH BIT(9)
#define USART_CTL1_CPL BIT(10)
#define USART_CTL1_CKEN BIT(11)
#define USART_CTL1_STB (3U << 12)
#define USART_CTL1_LMEN BIT(14)
#define USART_CTL2_IREN BIT(1)
#define USART_CTL2_IRLP BIT(2)
#define USART_CTL2_HDEN BIT(3)
#define USART_CTL2_NKEN BIT(4)
#define USART_CTL2_SCEN BIT(5)
#define USART_CTL2_DENR BIT(6)
#define USART_CTL2_DENT BIT(7)
#define USART_CTL2_RTSEN BIT(8)
#define USART_CTL2_CTSEN BIT(9)
#define USART_GP_PSC 0xFFU
#define USART_GP_GUAT 0xFF00U
#define USART_CTL3_RTEN BIT(0)
#define USART_CTL3_SCRTNUM (7U << 1)
#define USART_CTL3_RINV BIT(8)
#define USART_CTL3_TINV BIT(9)
#define USART_CTL3_DINV BIT(10)
#define USART_CTL3_MSBF BIT(11)
#define USART_RT_RT 0x00FFFFFFU
#define USART_RT_BL 0xFF000000U
#define USART_DINV_ENABLE 0U
#define USART_DINV_DISABLE 1U
#define USART_TXPIN_ENABLE 2U
#define USART_TXPIN_DISABLE 3U
#define USART_RXPIN_ENABLE 4U
#define USART_RXPIN_DISABLE 5U
#define USART_DATA_DATA 0x1FFU
/* A USART flag or interrupt value packs its register's offset above bit 6 and its bit below bit 5; an interrupt flag
 * also packs its enable bit's register offset above bit 22 and that bit at bits 16-20. */
#define USART_REG_VAL(u, val) REG32((u) + ((uint32_t)(val) >> 6))
#define USART_BIT_POS(val) ((uint32_t)(val) & 0x1FU)
#define USART_REG_VAL2(u, val) REG32((u) + ((uint32_t)(val) >> 22))
#define USART_BIT_POS2(val) (((uint32_t)(val) >> 16) & 0x1FU)

#define EXTI ((uint32_t)0x40010400U)
#define EXTI_INTEN REG32(EXTI + 0x00U)
#define EXTI_EVEN REG32(EXTI + 0x04U)
#define EXTI_RTEN REG32(EXTI + 0x08U)
#define EXTI_FTEN REG32(EXTI + 0x0CU)
#define EXTI_SWIEV REG32(EXTI + 0x10U)
#define EXTI_PD REG32(EXTI + 0x14U)
#define EXTI_INTERRUPT 0U
#define EXTI_EVENT 1U
#define EXTI_TRIG_RISING 0U
#define EXTI_TRIG_FALLING 1U
#define EXTI_TRIG_BOTH 2U

#define GPIOA ((uint32_t)0x40010800U)
#define GPIOB ((uint32_t)0x40010C00U)
#define GPIOC ((uint32_t)0x40011000U)
#define GPIOD ((uint32_t)0x40011400U)
#define GPIOE ((uint32_t)0x40011800U)
#define GPIOF ((uint32_t)0x40011C00U)
#define GPIOG ((uint32_t)0x40012000U)
#define GPIO_CTL0(g) REG32((g) + 0x00U)
#define GPIO_CTL1(g) REG32((g) + 0x04U)
#define GPIO_ISTAT(g) REG32((g) + 0x08U)
#define GPIO_OCTL(g) REG32((g) + 0x0CU)
#define GPIO_BOP(g) REG32((g) + 0x10U)
#define GPIO_BC(g) REG32((g) + 0x14U)
#define GPIO_LOCK(g) REG32((g) + 0x18U)
#define GPIO_SPD(g) REG32((g) + 0x3CU)
#define GPIO_LOCK_LKK BIT(16)
#define GPIO_MODE_OUTPUT_FLAG 0x10U
#define GPIO_MODE_IPD 0x28U
#define GPIO_MODE_IPU 0x48U
#define GPIO_OSPEED_MAX 0x04U
#define AFIO ((uint32_t)0x40010000U)
#define AFIO_EC REG32(AFIO + 0x00U)
#define AFIO_PCF0 REG32(AFIO + 0x04U)
#define AFIO_CPSCTL REG32(AFIO + 0x20U)
#define AFIO_EC_PIN 0xFU
#define AFIO_EC_PORT (7U << 4)
#define AFIO_EC_EOE BIT(7)
#define AFIO_CPSCTL_CPS_EN BIT(0)
#define AFIO_CPSCTL_CPS_RDY BIT(8)
#define AFIO_EXTISS0 REG32(AFIO + 0x08U)
#define AFIO_EXTISS1 REG32(AFIO + 0x0CU)
#define AFIO_EXTISS2 REG32(AFIO + 0x10U)
#define AFIO_EXTISS3 REG32(AFIO + 0x14U)
#define AFIO_PCF1 REG32(AFIO + 0x1CU)
#define AFIO_PCF0_SWJ_CFG (7U << 24)
#define PCF_POSITION_MASK 0x000F0000U
#define PCF_LOCATION2_MASK BIT(20)
#define PCF_LOCATION1_MASK BIT(21)
#define AFIO_PCF1_FIELDS BIT(31)

#define TIMER0 ((uint32_t)0x40012C00U)
#define TIMER1 ((uint32_t)0x40000000U)
#define TIMER2 ((uint32_t)0x40000400U)
#define TIMER3 ((uint32_t)0x40000800U)
#define TIMER4 ((uint32_t)0x40000C00U)
#define TIMER5 ((uint32_t)0x40001000U)
#define TIMER6 ((uint32_t)0x40001400U)
#define TIMER7 ((uint32_t)0x40013400U)
#define TIMER_CTL0(t) REG32((t) + 0x00U)
#define TIMER_CTL1(t) REG32((t) + 0x04U)
#define TIMER_SMCFG(t) REG32((t) + 0x08U)
#define TIMER_DMAINTEN(t) REG32((t) + 0x0CU)
#define TIMER_INTF(t) REG32((t) + 0x10U)
#define TIMER_SWEVG(t) REG32((t) + 0x14U)
#define TIMER_CHCTL0(t) REG32((t) + 0x18U)
#define TIMER_CHCTL1(t) REG32((t) + 0x1CU)
#define TIMER_CHCTL2(t) REG32((t) + 0x20U)
#define TIMER_CNT(t) REG32((t) + 0x24U)
#define TIMER_PSC(t) REG32((t) + 0x28U)
#define TIMER_CAR(t) REG32((t) + 0x2CU)
#define TIMER_CREP(t) REG32((t) + 0x30U)
#define TIMER_CH0CV(t) REG32((t) + 0x34U)
#define TIMER_CH1CV(t) REG32((t) + 0x38U)
#define TIMER_CH2CV(t) REG32((t) + 0x3CU)
#define TIMER_CH3CV(t) REG32((t) + 0x40U)
#define TIMER_CCHP(t) REG32((t) + 0x44U)
#define TIMER_DMACFG(t) REG32((t) + 0x48U)
#define TIMER_CFG(t) REG32((t) + 0xFCU)
#define TIMER_CTL0_CEN BIT(0)
#define TIMER_CTL0_UPDIS BIT(1)
#define TIMER_CTL0_UPS BIT(2)
#define TIMER_CTL0_SPM BIT(3)
#define TIMER_CTL0_DIR BIT(4)
#define TIMER_CTL0_CAM (3U << 5)
#define TIMER_CTL0_ARSE BIT(7)
#define TIMER_CTL0_CKDIV (3U << 8)
#define TIMER_CTL1_CCSE BIT(0)
#define TIMER_CTL1_CCUC BIT(2)
#define TIMER_CTL1_DMAS BIT(3)
#define TIMER_CTL1_MMC (7U << 4)
#define TIMER_CTL1_TI0S BIT(7)
#define TIMER_SMCFG_SMC 7U
#define TIMER_SMCFG_TRGSEL (7U << 4)
#define TIMER_SMCFG_MSM BIT(7)
#define TIMER_SMCFG_ETFC (0xFU << 8)
#define TIMER_SMCFG_ETPSC (3U << 12)
#define TIMER_SMCFG_SMC1 BIT(14)
#define TIMER_SMCFG_ETP BIT(15)
#define TIMER_SWEVG_UPG BIT(0)
#define TIMER_CCHP_BRKEN BIT(12)
#define TIMER_CCHP_OAEN BIT(14)
#define TIMER_CCHP_POEN BIT(15)
#define TIMER_DMACFG_DMATA 0x1FU
#define TIMER_DMACFG_DMATC (0x1FU << 8)
#define TIMER_CFG_OUTSEL BIT(0)
#define TIMER_CFG_CHVSEL BIT(1)
#define TIMER_CHCTL_COMFEN BIT(2)
#define TIMER_CHCTL_CAPPSC (3U << 2)
#define TIMER_CHCTL_COMSEN BIT(3)
#define TIMER_CHCTL_COMCTL (7U << 4)
#define TIMER_CHCTL_COMCEN BIT(7)
#define TIMER_SMCFG_TRGSEL_ETIFP 0x70U
#define TIMER_UPDATE_SRC_REGULAR 0U
#define TIMER_UPDATE_SRC_GLOBAL 1U
#define TIMER_DMAREQUEST_UPDATEEVENT 0U
#define TIMER_DMAREQUEST_CHANNELEVENT 1U
#define TIMER_UPDATECTL_CCU 0U
#define TIMER_UPDATECTL_CCUTRI 1U
#define TIMER_HALLINTERFACE_ENABLE 0U
#define TIMER_HALLINTERFACE_DISABLE 1U
#define TIMER_MASTER_SLAVE_MODE_ENABLE 0U
#define TIMER_MASTER_SLAVE_MODE_DISABLE 1U
#define TIMER_CHVSEL_DISABLE 0U
#define TIMER_CHVSEL_ENABLE 2U
#define TIMER_OUTSEL_DISABLE 0U
#define TIMER_OUTSEL_ENABLE 1U
#define TIMER_CH_0 0U
#define TIMER_CH_1 1U
#define TIMER_CH_2 2U
#define TIMER_CH_3 3U
#define TIMER_PSC_RELOAD_NOW 0U
#define TIMER_SP_MODE_SINGLE 0U
#define TIMER_SP_MODE_REPETITIVE 1U
#define TIMER_IC_POLARITY_RISING 0U
#define TIMER_IC_POLARITY_FALLING 2U
#define TIMER_IC_SELECTION_DIRECTTI 1U
#define TIMER_IC_SELECTION_INDIRECTTI 2U
#define TIMER_SMCFG_TRGSEL_CI1FE1 0x60U
#define TIMER_SLAVE_MODE_EXTERNAL0 7U

typedef struct {
    uint16_t prescaler;
    uint16_t alignedmode;
    uint16_t counterdirection;
    uint16_t clockdivision;
    uint32_t period;
    uint8_t repetitioncounter;
} timer_parameter_struct;

typedef struct {
    uint16_t outputstate;
    uint16_t outputnstate;
    uint16_t ocpolarity;
    uint16_t ocnpolarity;
    uint16_t ocidlestate;
    uint16_t ocnidlestate;
} timer_oc_parameter_struct;

typedef struct {
    uint16_t icpolarity;
    uint16_t icselection;
    uint16_t icprescaler;
    uint16_t icfilter;
} timer_ic_parameter_struct;

typedef struct {
    uint16_t runoffstate;
    uint16_t ideloffstate;
    uint16_t deadtime;
    uint16_t breakpolarity;
    uint16_t outputautostate;
    uint16_t protectmode;
    uint16_t breakstate;
} timer_break_parameter_struct;

#define FMC ((uint32_t)0x40022000U)
#define FMC_KEY0 REG32(FMC + 0x04U)
#define FMC_STAT0 REG32(FMC + 0x0CU)
#define FMC_CTL0 REG32(FMC + 0x10U)
#define FMC_ADDR0 REG32(FMC + 0x14U)
#define FMC_OBSTAT REG32(FMC + 0x1CU)
#define FMC_KEY1 REG32(FMC + 0x44U)
#define FMC_STAT1 REG32(FMC + 0x4CU)
#define FMC_CTL1 REG32(FMC + 0x50U)
#define FMC_ADDR1 REG32(FMC + 0x54U)
#define FMC_SIZE REG16(0x1FFFF7E0U)
#define OB_SPC REG16(0x1FFFF800U)
#define OB_WP(i) REG16(0x1FFFF808U + 2U * (i))
#define FMC_STAT_BUSY BIT(0)
#define FMC_STAT_PGERR BIT(2)
#define FMC_STAT_WPERR BIT(4)
#define FMC_CTL_PG BIT(0)
#define FMC_CTL_PER BIT(1)
#define FMC_CTL_MER BIT(2)
#define FMC_CTL0_OBPG BIT(4)
#define FMC_CTL0_OBER BIT(5)
#define FMC_CTL_START BIT(6)
#define FMC_CTL_LK BIT(7)
#define FMC_OBSTAT_SPC BIT(1)
#define FMC_WS REG32(FMC + 0x00U)
#define FMC_OBKEY REG32(FMC + 0x08U)
#define FMC_WP REG32(FMC + 0x20U)
#define FMC_WSEN REG32(FMC + 0xFCU)
#define FMC_WS_WSCNT 7U
#define FMC_CTL0_OBWEN BIT(9)
#define FMC_WSEN_BPEN BIT(1)
#define FMC_OBSTAT_USER (0xFFU << 2)
#define FMC_OBSTAT_DATA (0xFFFFU << 10)
#define OB_USER REG16(0x1FFFF802U)
#define OB_USER_MASK 0xF0U
#define FMC_UNLOCK_KEY0 0x45670123U
#define FMC_UNLOCK_KEY1 0xCDEF89ABU
#define FMC_NSPC 0xA5U
#define FMC_USPC 0xBBU
#define FMC_BANK0_SIZE 0x200U
#define FMC_BANK0_END_ADDRESS 0x0807FFFFU
#define FMC_TIMEOUT_COUNT 0x0FFF0000U
#define FMC_STAT0_REG_OFFSET 0x0CU
/* An FMC interrupt flag packs its flag register's offset above bit 12, the flag bit at bits 6-10 and the enable bit
 * below bit 5; an FMC interrupt packs its register's offset above bit 6 and its bit below bit 5. */
#define FMC_REG_VALS(flag) REG32(FMC + ((uint32_t)(flag) >> 12))
#define FMC_BIT_POS0(flag) (((uint32_t)(flag) >> 6) & 0x1FU)
#define FMC_BIT_POS1(flag) ((uint32_t)(flag) & 0x1FU)
#define FMC_REG_VAL(val) REG32(FMC + ((uint32_t)(val) >> 6))
#define FMC_BIT_POS(val) ((uint32_t)(val) & 0x1FU)

/* At 0x20000b88; defined with the image's initialised data, whose start value was not read. */
extern uint32_t SystemCoreClock;

void SystemInit(void);
void SystemCoreClockUpdate(void);

FlagStatus rcu_flag_get(uint32_t flag);
ErrStatus rcu_osci_stab_wait(uint32_t osci);
void rcu_deinit(void);
void rcu_periph_clock_enable(uint32_t periph);
void rcu_periph_clock_disable(uint32_t periph);
void rcu_periph_clock_sleep_enable(uint32_t periph);
void rcu_periph_clock_sleep_disable(uint32_t periph);
void rcu_periph_reset_enable(uint32_t periph_reset);
void rcu_periph_reset_disable(uint32_t periph_reset);
void rcu_bkp_reset_enable(void);
void rcu_bkp_reset_disable(void);
void rcu_system_clock_source_config(uint32_t ck_sys);
uint32_t rcu_system_clock_source_get(void);
void rcu_ahb_clock_config(uint32_t ck_ahb);
void rcu_apb1_clock_config(uint32_t ck_apb1);
void rcu_apb2_clock_config(uint32_t ck_apb2);
void rcu_ckout0_config(uint32_t ckout0_src);
void rcu_pll_config(uint32_t pll_src, uint32_t pll_mul);
void rcu_pllpresel_config(uint32_t pll_presel);
void rcu_predv0_config(uint32_t predv0_div);
void rcu_adc_clock_config(uint32_t adc_psc);
void rcu_usb_clock_config(uint32_t usb_psc);
void rcu_rtc_clock_config(uint32_t rtc_clock_source);
void rcu_ck48m_clock_config(uint32_t ck48m_clock_source);
void rcu_all_reset_flag_clear(void);
FlagStatus rcu_interrupt_flag_get(uint32_t int_flag);
void rcu_interrupt_flag_clear(uint32_t int_flag_clear);
void rcu_interrupt_enable(uint32_t interrupt);
void rcu_interrupt_disable(uint32_t interrupt);
void rcu_lxtal_drive_capability_config(uint32_t lxtal_dricap);
void rcu_osci_on(uint32_t osci);
void rcu_osci_off(uint32_t osci);
void rcu_osci_bypass_mode_enable(uint32_t osci);
void rcu_osci_bypass_mode_disable(uint32_t osci);
void rcu_hxtal_clock_monitor_enable(void);
void rcu_hxtal_clock_monitor_disable(void);
void rcu_irc8m_adjust_value_set(uint32_t irc8m_adjval);
void rcu_deepsleep_voltage_set(uint32_t dsvol);
uint32_t rcu_clock_freq_get(uint32_t clock);

void adc_deinit(uint32_t adc_periph);
void adc_enable(uint32_t adc_periph);
void adc_disable(uint32_t adc_periph);
void adc_calibration_enable(uint32_t adc_periph);
void adc_dma_mode_enable(uint32_t adc_periph);
void adc_dma_mode_disable(uint32_t adc_periph);
void adc_tempsensor_vrefint_enable(void);
void adc_tempsensor_vrefint_disable(void);
void adc_resolution_config(uint32_t adc_periph, uint32_t resolution);
void adc_discontinuous_mode_config(uint32_t adc_periph, uint32_t adc_channel_group, uint32_t length);
void adc_mode_config(uint32_t mode);
void adc_special_function_config(uint32_t adc_periph, uint32_t function, uint32_t newvalue);
void adc_data_alignment_config(uint32_t adc_periph, uint32_t data_alignment);
void adc_channel_length_config(uint32_t adc_periph, uint32_t adc_channel_group, uint32_t length);
void adc_regular_channel_config(uint32_t adc_periph, uint32_t rank, uint32_t adc_channel, uint32_t sample_time);
void adc_inserted_channel_config(uint32_t adc_periph, uint32_t rank, uint32_t adc_channel, uint32_t sample_time);
void adc_inserted_channel_offset_config(uint32_t adc_periph, uint32_t inserted_channel, uint32_t offset);
void adc_external_trigger_config(uint32_t adc_periph, uint32_t adc_channel_group, uint32_t newvalue);
void adc_external_trigger_source_config(uint32_t adc_periph, uint32_t adc_channel_group,
                                        uint32_t external_trigger_source);
void adc_software_trigger_enable(uint32_t adc_periph, uint32_t adc_channel_group);
uint16_t adc_regular_data_read(uint32_t adc_periph);
uint16_t adc_inserted_data_read(uint32_t adc_periph, uint32_t inserted_channel);
uint32_t adc_sync_mode_convert_value_read(void);
FlagStatus adc_flag_get(uint32_t adc_periph, uint32_t adc_flag);
void adc_flag_clear(uint32_t adc_periph, uint32_t adc_flag);
FlagStatus adc_interrupt_flag_get(uint32_t adc_periph, uint32_t adc_interrupt);
void adc_interrupt_flag_clear(uint32_t adc_periph, uint32_t adc_interrupt);
void adc_interrupt_enable(uint32_t adc_periph, uint32_t adc_interrupt);
void adc_interrupt_disable(uint32_t adc_periph, uint32_t adc_interrupt);
void adc_watchdog_single_channel_enable(uint32_t adc_periph, uint32_t adc_channel);
void adc_watchdog_group_channel_enable(uint32_t adc_periph, uint32_t adc_channel_group);
void adc_watchdog_disable(uint32_t adc_periph);
void adc_watchdog_threshold_config(uint32_t adc_periph, uint32_t low_threshold, uint32_t high_threshold);
void adc_oversample_mode_config(uint32_t adc_periph, uint32_t mode, uint32_t shift, uint32_t ratio);
void adc_oversample_mode_enable(uint32_t adc_periph);
void adc_oversample_mode_disable(uint32_t adc_periph);

void usart_deinit(uint32_t usart_periph);
void usart_baudrate_set(uint32_t usart_periph, uint32_t baudval);
void usart_parity_config(uint32_t usart_periph, uint32_t paritycfg);
void usart_word_length_set(uint32_t usart_periph, uint32_t wlen);
void usart_stop_bit_set(uint32_t usart_periph, uint32_t stblen);
void usart_enable(uint32_t usart_periph);
void usart_disable(uint32_t usart_periph);
void usart_transmit_config(uint32_t usart_periph, uint32_t txconfig);
void usart_receive_config(uint32_t usart_periph, uint32_t rxconfig);
void usart_data_first_config(uint32_t usart_periph, uint32_t msbf);
void usart_invert_config(uint32_t usart_periph, uint32_t invertpara);
void usart_receiver_timeout_enable(uint32_t usart_periph);
void usart_receiver_timeout_disable(uint32_t usart_periph);
void usart_receiver_timeout_threshold_config(uint32_t usart_periph, uint32_t rtimeout);
void usart_data_transmit(uint32_t usart_periph, uint32_t data);
uint16_t usart_data_receive(uint32_t usart_periph);
void usart_address_config(uint32_t usart_periph, uint32_t addr);
void usart_mute_mode_enable(uint32_t usart_periph);
void usart_mute_mode_disable(uint32_t usart_periph);
void usart_mute_mode_wakeup_config(uint32_t usart_periph, uint32_t wmethod);
void usart_lin_mode_enable(uint32_t usart_periph);
void usart_lin_mode_disable(uint32_t usart_periph);
void usart_lin_break_detection_length_config(uint32_t usart_periph, uint32_t lblen);
void usart_send_break(uint32_t usart_periph);
void usart_halfduplex_enable(uint32_t usart_periph);
void usart_halfduplex_disable(uint32_t usart_periph);
void usart_synchronous_clock_enable(uint32_t usart_periph);
void usart_synchronous_clock_disable(uint32_t usart_periph);
void usart_synchronous_clock_config(uint32_t usart_periph, uint32_t clen, uint32_t cph, uint32_t cpl);
void usart_guard_time_config(uint32_t usart_periph, uint32_t guat);
void usart_smartcard_mode_enable(uint32_t usart_periph);
void usart_smartcard_mode_disable(uint32_t usart_periph);
void usart_smartcard_mode_nack_enable(uint32_t usart_periph);
void usart_smartcard_mode_nack_disable(uint32_t usart_periph);
void usart_smartcard_autoretry_config(uint32_t usart_periph, uint32_t scrtnum);
void usart_block_length_config(uint32_t usart_periph, uint32_t bl);
void usart_irda_mode_enable(uint32_t usart_periph);
void usart_irda_mode_disable(uint32_t usart_periph);
void usart_prescaler_config(uint32_t usart_periph, uint32_t psc);
void usart_irda_lowpower_config(uint32_t usart_periph, uint32_t irlp);
void usart_hardware_flow_rts_config(uint32_t usart_periph, uint32_t rtsconfig);
void usart_hardware_flow_cts_config(uint32_t usart_periph, uint32_t ctsconfig);
void usart_dma_receive_config(uint32_t usart_periph, uint32_t dmacmd);
void usart_dma_transmit_config(uint32_t usart_periph, uint32_t dmacmd);
FlagStatus usart_flag_get(uint32_t usart_periph, uint32_t flag);
void usart_flag_clear(uint32_t usart_periph, uint32_t flag);
void usart_interrupt_enable(uint32_t usart_periph, uint32_t interrupt);
void usart_interrupt_disable(uint32_t usart_periph, uint32_t interrupt);
FlagStatus usart_interrupt_flag_get(uint32_t usart_periph, uint32_t int_flag);
void usart_interrupt_flag_clear(uint32_t usart_periph, uint32_t int_flag);

void exti_deinit(void);
void exti_init(uint32_t linex, uint32_t mode, uint32_t trig_type);
void exti_interrupt_enable(uint32_t linex);
void exti_event_enable(uint32_t linex);
void exti_interrupt_disable(uint32_t linex);
void exti_event_disable(uint32_t linex);
FlagStatus exti_flag_get(uint32_t linex);
void exti_flag_clear(uint32_t linex);
FlagStatus exti_interrupt_flag_get(uint32_t linex);
void exti_interrupt_flag_clear(uint32_t linex);
void exti_software_interrupt_enable(uint32_t linex);
void exti_software_interrupt_disable(uint32_t linex);

void gpio_deinit(uint32_t gpio_periph);
void gpio_afio_deinit(void);
void gpio_init(uint32_t gpio_periph, uint32_t mode, uint32_t speed, uint32_t pin);
void gpio_bit_set(uint32_t gpio_periph, uint32_t pin);
void gpio_bit_reset(uint32_t gpio_periph, uint32_t pin);
void gpio_bit_write(uint32_t gpio_periph, uint32_t pin, uint32_t bit_value);
void gpio_port_write(uint32_t gpio_periph, uint32_t data);
FlagStatus gpio_input_bit_get(uint32_t gpio_periph, uint32_t pin);
uint16_t gpio_input_port_get(uint32_t gpio_periph);
FlagStatus gpio_output_bit_get(uint32_t gpio_periph, uint32_t pin);
uint16_t gpio_output_port_get(uint32_t gpio_periph);
void gpio_pin_remap_config(uint32_t remap, uint32_t newvalue);
void gpio_exti_source_select(uint32_t output_port, uint32_t output_pin);
void gpio_event_output_config(uint32_t output_port, uint32_t output_pin);
void gpio_event_output_enable(void);
void gpio_event_output_disable(void);
void gpio_pin_lock(uint32_t gpio_periph, uint32_t pin);
void gpio_compensation_config(uint32_t compensation);
FlagStatus gpio_compensation_flag_get(void);

void nvic_priority_group_set(uint32_t nvic_prigroup);
void nvic_irq_enable(uint32_t nvic_irq, uint32_t nvic_irq_pre_priority, uint32_t nvic_irq_sub_priority);
void nvic_irq_disable(uint32_t nvic_irq);
void nvic_vector_table_set(uint32_t nvic_vict_tab, uint32_t offset);
void system_lowpower_set(uint32_t lowpower_mode);
void system_lowpower_reset(uint32_t lowpower_mode);
void systick_clksource_set(uint32_t systick_clksource);

void timer_deinit(uint32_t timer_periph);
void timer_struct_para_init(timer_parameter_struct *initpara);
void timer_init(uint32_t timer_periph, const timer_parameter_struct *initpara);
void timer_enable(uint32_t timer_periph);
void timer_disable(uint32_t timer_periph);
void timer_auto_reload_shadow_enable(uint32_t timer_periph);
void timer_auto_reload_shadow_disable(uint32_t timer_periph);
void timer_update_event_enable(uint32_t timer_periph);
void timer_update_event_disable(uint32_t timer_periph);
void timer_counter_alignment(uint32_t timer_periph, uint32_t aligned);
void timer_counter_up_direction(uint32_t timer_periph);
void timer_counter_down_direction(uint32_t timer_periph);
void timer_prescaler_config(uint32_t timer_periph, uint32_t prescaler, uint32_t pscreload);
void timer_repetition_value_config(uint32_t timer_periph, uint32_t repetition);
void timer_autoreload_value_config(uint32_t timer_periph, uint32_t autoreload);
void timer_counter_value_config(uint32_t timer_periph, uint32_t counter);
uint32_t timer_counter_read(uint32_t timer_periph);
uint16_t timer_prescaler_read(uint32_t timer_periph);
void timer_single_pulse_mode_config(uint32_t timer_periph, uint32_t spmode);
void timer_update_source_config(uint32_t timer_periph, uint32_t update);
void timer_interrupt_enable(uint32_t timer_periph, uint32_t interrupt);
void timer_interrupt_disable(uint32_t timer_periph, uint32_t interrupt);
FlagStatus timer_interrupt_flag_get(uint32_t timer_periph, uint32_t interrupt);
void timer_interrupt_flag_clear(uint32_t timer_periph, uint32_t interrupt);
FlagStatus timer_flag_get(uint32_t timer_periph, uint32_t flag);
void timer_flag_clear(uint32_t timer_periph, uint32_t flag);
void timer_dma_enable(uint32_t timer_periph, uint32_t dma);
void timer_dma_disable(uint32_t timer_periph, uint32_t dma);
void timer_channel_dma_request_source_select(uint32_t timer_periph, uint32_t dma_request);
void timer_dma_transfer_config(uint32_t timer_periph, uint32_t dma_baseaddr, uint32_t dma_lenth);
void timer_event_software_generate(uint32_t timer_periph, uint32_t event);
void timer_break_struct_para_init(timer_break_parameter_struct *breakpara);
void timer_break_config(uint32_t timer_periph, const timer_break_parameter_struct *breakpara);
void timer_break_enable(uint32_t timer_periph);
void timer_break_disable(uint32_t timer_periph);
void timer_automatic_output_enable(uint32_t timer_periph);
void timer_automatic_output_disable(uint32_t timer_periph);
void timer_primary_output_config(uint32_t timer_periph, uint32_t newvalue);
void timer_channel_control_shadow_config(uint32_t timer_periph, uint32_t newvalue);
void timer_channel_control_shadow_update_config(uint32_t timer_periph, uint32_t ccuctl);
void timer_channel_output_struct_para_init(timer_oc_parameter_struct *ocpara);
void timer_channel_output_config(uint32_t timer_periph, uint32_t channel, const timer_oc_parameter_struct *ocpara);
void timer_channel_output_mode_config(uint32_t timer_periph, uint32_t channel, uint32_t ocmode);
void timer_channel_output_pulse_value_config(uint32_t timer_periph, uint32_t channel, uint32_t pulse);
void timer_channel_output_shadow_config(uint32_t timer_periph, uint32_t channel, uint32_t ocshadow);
void timer_channel_output_fast_config(uint32_t timer_periph, uint32_t channel, uint32_t ocfast);
void timer_channel_output_clear_config(uint32_t timer_periph, uint32_t channel, uint32_t occlear);
void timer_channel_output_polarity_config(uint32_t timer_periph, uint32_t channel, uint32_t ocpolarity);
void timer_channel_complementary_output_polarity_config(uint32_t timer_periph, uint32_t channel, uint32_t ocnpolarity);
void timer_channel_output_state_config(uint32_t timer_periph, uint32_t channel, uint32_t state);
void timer_channel_complementary_output_state_config(uint32_t timer_periph, uint32_t channel, uint32_t ocnstate);
void timer_channel_input_struct_para_init(timer_ic_parameter_struct *icpara);
void timer_channel_input_capture_prescaler_config(uint32_t timer_periph, uint32_t channel, uint32_t prescaler);
void timer_input_capture_config(uint32_t timer_periph, uint32_t channel, const timer_ic_parameter_struct *icpara);
uint32_t timer_channel_capture_value_register_read(uint32_t timer_periph, uint32_t channel);
void timer_input_pwm_capture_config(uint32_t timer_periph, uint32_t channel, const timer_ic_parameter_struct *icpwm);
void timer_hall_mode_config(uint32_t timer_periph, uint32_t hallmode);
void timer_input_trigger_source_select(uint32_t timer_periph, uint32_t intrigger);
void timer_master_output_trigger_source_select(uint32_t timer_periph, uint32_t outrigger);
void timer_slave_mode_select(uint32_t timer_periph, uint32_t slavemode);
void timer_master_slave_mode_config(uint32_t timer_periph, uint32_t masterslave);
void timer_external_trigger_config(uint32_t timer_periph, uint32_t extprescaler, uint32_t extpolarity,
                                   uint32_t extfilter);
void timer_quadrature_decoder_mode_config(uint32_t timer_periph, uint32_t decomode, uint32_t ic0polarity,
                                          uint32_t ic1polarity);
void timer_internal_clock_config(uint32_t timer_periph);
void timer_internal_trigger_as_external_clock_config(uint32_t timer_periph, uint32_t intrigger);
void timer_external_trigger_as_external_clock_config(uint32_t timer_periph, uint32_t extrigger,
                                                     uint32_t extpolarity, uint32_t extfilter);
void timer_external_clock_mode0_config(uint32_t timer_periph, uint32_t extprescaler, uint32_t extpolarity,
                                       uint32_t extfilter);
void timer_external_clock_mode1_config(uint32_t timer_periph, uint32_t extprescaler, uint32_t extpolarity,
                                       uint32_t extfilter);
void timer_external_clock_mode1_disable(uint32_t timer_periph);
void timer_write_chxval_register_config(uint32_t timer_periph, uint32_t ccsel);
void timer_output_value_selection_config(uint32_t timer_periph, uint32_t outsel);

void fmc_wscnt_set(uint32_t wscnt);
void fmc_unlock(void);
void fmc_bank0_unlock(void);
void fmc_bank1_unlock(void);
void fmc_lock(void);
void fmc_bank0_lock(void);
void fmc_bank1_lock(void);
fmc_state_enum fmc_bank0_state_get(void);
fmc_state_enum fmc_bank0_ready_wait(uint32_t timeout);
fmc_state_enum fmc_bank1_state_get(void);
fmc_state_enum fmc_bank1_ready_wait(uint32_t timeout);
fmc_state_enum fmc_page_erase(uint32_t page_address);
fmc_state_enum fmc_mass_erase(void);
fmc_state_enum fmc_bank0_erase(void);
fmc_state_enum fmc_bank1_erase(void);
fmc_state_enum fmc_word_program(uint32_t address, uint32_t data);
fmc_state_enum fmc_halfword_program(uint32_t address, uint32_t data);
fmc_state_enum fmc_word_reprogram(uint32_t address, uint32_t data);
void ob_unlock(void);
void ob_lock(void);
FlagStatus ob_spc_get(void);
fmc_state_enum ob_erase(void);
fmc_state_enum ob_write_protection_enable(uint32_t ob_wp);
fmc_state_enum ob_security_protection_config(uint32_t ob_spc);
fmc_state_enum ob_user_write(uint32_t ob_fwdgt, uint32_t ob_deepsleep, uint32_t ob_stdby, uint32_t ob_boot);
fmc_state_enum ob_data_program(uint32_t address, uint32_t data);
uint8_t ob_user_get(void);
uint16_t ob_data_get(void);
uint32_t ob_write_protection_get(void);
void fmc_interrupt_enable(uint32_t interrupt);
void fmc_interrupt_disable(uint32_t interrupt);
FlagStatus fmc_flag_get(uint32_t flag);
void fmc_flag_clear(uint32_t flag);
FlagStatus fmc_interrupt_flag_get(uint32_t flag);
void fmc_interrupt_flag_clear(uint32_t flag);

#endif
