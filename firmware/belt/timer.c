/* bet0_000_001's TIM2 tick (stock 0x2cbe-0x2dca): every 50 us the reply budget, the receive idle count and one
 * slider half-step. Names are ours: stock is stripped. GPLv3. */
#include "motor.h"
#include "timer.h"
#include "usart.h"

void TIM2_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

uint8_t Timer_StepLevel;

void TIM2_Init(uint16_t arr, uint16_t psc)
{
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure = {0};
    NVIC_InitTypeDef NVIC_InitStructure = {0};

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);
    TIM_DeInit(TIM2);
    TIM_UpdateRequestConfig(TIM2, TIM_UpdateSource_Regular);
    TIM_TimeBaseStructure.TIM_Period = arr;
    TIM_TimeBaseStructure.TIM_Prescaler = psc;
    TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM2, &TIM_TimeBaseStructure);
    NVIC_InitStructure.NVIC_IRQChannel = TIM2_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 2;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
    TIM_ClearITPendingBit(TIM2, TIM_IT_Update);
    TIM_ITConfig(TIM2, TIM_IT_Update, ENABLE);
    TIM_Cmd(TIM2, ENABLE);
}

void TIM2_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM2, TIM_IT_Update) != RESET) {
        TIM_ClearITPendingBit(TIM2, TIM_IT_Update);
        if (USART1_SendTimer)
            USART1_SendTimer++;
        if (USART1_IdleCnt) {
            USART1_IdleCnt++;
            if (USART1_IdleCnt > 60) {
                USART1_IdleCnt = 0;
                USART1_Judge();
            }
        }
        if (Motor_Steps) {
            GPIO_WriteBit(GPIOD, GPIO_Pin_2, Timer_StepLevel);
            if (Timer_StepLevel == 1)
                Timer_StepLevel = 0;
            else
                Timer_StepLevel = 1;
            Motor_Steps--;
            if (Motor_Steps == 0)
                GPIO_WriteBit(GPIOD, GPIO_Pin_4, Bit_SET);
        }
    }
}
