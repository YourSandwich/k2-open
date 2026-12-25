/* bet0_000_001's main (stock 0x2a86): set-up, the boot banner, then the receive queue, the CS1237 poll and its
 * configuration read every 100000 passes. GPLv3. */
#include "debug.h"

#include "belt_mdl.h"
#include "cs1237.h"
#include "motor.h"
#include "timer.h"
#include "usart.h"

uint32_t Main_LoopCount;

int main(void)
{
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
    Delay_Init();
    USART1_Init();
    TIM2_Init(49, 47);
    Proto_Init();
    Motor_Init();
    CS1237_Init();
    Delay_Ms(100);
    printf("belt_mdl start!\n");
    while (1) {
        USART1_Process();
        CS1237_Poll();
        if (Main_LoopCount++ > 100000) {
            Main_LoopCount = 0;
            CS1237_Config();
        }
    }
}
