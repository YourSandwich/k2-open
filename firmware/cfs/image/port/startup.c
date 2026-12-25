/* Vectors and reset for the cfs0 image: stock runs SystemInit, then armlib's scatter load and C library set-up, then
 * the kernel (0x0801a968, 0x08003130). GPLv3. */
#include <stdint.h>

void SystemInit(void);
int entry(void);

extern char stack_top[];
extern uint32_t app_data_start[], app_data_end[], app_data_load[];
extern uint32_t app_bss_start[], app_bss_end[];
extern uint32_t data_start[], data_end[], data_load[];
extern uint32_t bss_start[], bss_end[];

static void copy_words(uint32_t *to, const uint32_t *end, const uint32_t *from)
{
    while (to < end)
        *to++ = *from++;
}

static void zero_words(uint32_t *to, const uint32_t *end)
{
    while (to < end)
        *to++ = 0;
}

__attribute__((used)) static void start(void)
{
    SystemInit();
    copy_words(app_data_start, app_data_end, app_data_load);
    copy_words(data_start, data_end, data_load);
    zero_words(app_bss_start, app_bss_end);
    zero_words(bss_start, bss_end);
    /* armlib's _fp_init (0x0802992e): flush to zero, default NaN. */
    __asm volatile("vmsr fpscr, %0" : : "r"(0x03000000U));
    entry();
    for (;;) {
    }
}

/* Creality's start-up sets the stack itself (0x0802732e) and does not rely on what the bootloader left. */
__attribute__((naked)) void Reset_Handler(void)
{
    __asm volatile("ldr r0, =stack_top\n\tmov sp, r0\n\tb start");
}

void Default_Handler(void)
{
    for (;;) {
    }
}

#define HANDLER(name) void name(void) __attribute__((weak, alias("Default_Handler")))
HANDLER(NMI_Handler);
HANDLER(MemManage_Handler);
HANDLER(BusFault_Handler);
HANDLER(UsageFault_Handler);
HANDLER(SVC_Handler);
HANDLER(DebugMon_Handler);

void HardFault_Handler(void);
void PendSV_Handler(void);
void SysTick_Handler(void);
void EXTI0_IRQHandler(void);
void EXTI1_IRQHandler(void);
void EXTI2_IRQHandler(void);
void EXTI3_IRQHandler(void);
void EXTI4_IRQHandler(void);
void EXTI5_9_IRQHandler(void);
void EXTI10_15_IRQHandler(void);
void USART0_IRQHandler(void);
void USART1_IRQHandler(void);
void USART2_IRQHandler(void);
void UART3_IRQHandler(void);
void TIMER4_IRQHandler(void);

#define CORE_VECTORS 16
#define IRQS 60

typedef void (*vector)(void);

/* The interrupts stock installs a handler for (cfs0_153.md, section 2); every other goes to the default loop. */
__attribute__((used, section(".vectors"))) const vector vector_table[CORE_VECTORS + IRQS] = {
    [0] = (vector)stack_top,
    [1] = Reset_Handler,
    [2] = NMI_Handler,
    [3] = HardFault_Handler,
    [4] = MemManage_Handler,
    [5] = BusFault_Handler,
    [6] = UsageFault_Handler,
    [11] = SVC_Handler,
    [12] = DebugMon_Handler,
    [14] = PendSV_Handler,
    [15] = SysTick_Handler,
    [CORE_VECTORS + 0 ... CORE_VECTORS + 5] = Default_Handler,
    [CORE_VECTORS + 6] = EXTI0_IRQHandler,
    [CORE_VECTORS + 7] = EXTI1_IRQHandler,
    [CORE_VECTORS + 8] = EXTI2_IRQHandler,
    [CORE_VECTORS + 9] = EXTI3_IRQHandler,
    [CORE_VECTORS + 10] = EXTI4_IRQHandler,
    [CORE_VECTORS + 11 ... CORE_VECTORS + 22] = Default_Handler,
    [CORE_VECTORS + 23] = EXTI5_9_IRQHandler,
    [CORE_VECTORS + 24 ... CORE_VECTORS + 36] = Default_Handler,
    [CORE_VECTORS + 37] = USART0_IRQHandler,
    [CORE_VECTORS + 38] = USART1_IRQHandler,
    [CORE_VECTORS + 39] = USART2_IRQHandler,
    [CORE_VECTORS + 40] = EXTI10_15_IRQHandler,
    [CORE_VECTORS + 41 ... CORE_VECTORS + 49] = Default_Handler,
    [CORE_VECTORS + 50] = TIMER4_IRQHandler,
    [CORE_VECTORS + 51] = Default_Handler,
    [CORE_VECTORS + 52] = UART3_IRQHandler,
    [CORE_VECTORS + 53 ... CORE_VECTORS + 59] = Default_Handler,
};
