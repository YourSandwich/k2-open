/* bet0_000_001's CS1237 strain ADC on PC5 (SCLK) and PC6 (DOUT) (stock 0x2716-0x29b4): the data-ready poll, the
 * 27-clock sample read and the command 0x56 configuration read. Names are ours: stock is stripped. GPLv3. */
#include "debug.h"

#include "belt_mdl.h"
#include "cs1237.h"

#define CS1237_SCLK(v)                              \
    do {                                            \
        CS1237_Delay();                             \
        GPIO_WriteBit(GPIOC, GPIO_Pin_5, (v));      \
        CS1237_Delay();                             \
    } while (0)
#define CS1237_DOUT(v)                              \
    do {                                            \
        CS1237_Delay();                             \
        GPIO_WriteBit(GPIOC, GPIO_Pin_6, (v));      \
        CS1237_Delay();                             \
    } while (0)

uint32_t CS1237_Adc;
uint8_t CS1237_Armed;
uint8_t CS1237_Level;

void CS1237_DoutInput(void)
{
    GPIOC->CFGLR = (GPIOC->CFGLR & 0xF0FFFFFF) | 0x08000000;
    GPIOC->BCR = GPIO_Pin_6;
}

void CS1237_DoutOutput(void)
{
    GPIOC->CFGLR = (GPIOC->CFGLR & 0xF0FFFFFF) | 0x03000000;
}

void CS1237_Delay(void)
{
    volatile uint8_t i = 0;

    (void)i;
}

/* The read loop's own int8_t counter gives stock's register use (belt_firmware.md). */
uint8_t CS1237_ReadConfig(void)
{
    uint8_t cnt = 0xFC;
    uint8_t value = 0;
    int i;
    int8_t j;

    CS1237_SCLK(Bit_RESET);
    while (GPIO_ReadInputDataBit(GPIOC, GPIO_Pin_6) && --cnt)
        Delay_Ms(1);
    for (i = 0; i < 29; i++) {
        CS1237_SCLK(Bit_SET);
        CS1237_SCLK(Bit_RESET);
    }
    CS1237_DoutOutput();
    for (i = 0; i < 7; i++) {
        CS1237_SCLK(Bit_SET);
        CS1237_DOUT(((0x56 << i) >> 6) & 0x01);
        CS1237_SCLK(Bit_RESET);
    }
    CS1237_SCLK(Bit_SET);
    CS1237_SCLK(Bit_RESET);
    CS1237_DoutInput();
    for (j = 7; j >= 0; j--) {
        CS1237_SCLK(Bit_SET);
        CS1237_SCLK(Bit_RESET);
        value |= GPIO_ReadInputDataBit(GPIOC, GPIO_Pin_6) << j;
    }
    CS1237_SCLK(Bit_SET);
    CS1237_SCLK(Bit_RESET);
    return value;
}

uint32_t CS1237_ReadData(void)
{
    int cnt = 0xFC;
    uint32_t value = 0;
    int i;

    CS1237_SCLK(Bit_RESET);
    while (GPIO_ReadInputDataBit(GPIOC, GPIO_Pin_6) && --cnt)
        Delay_Ms(1);
    for (i = 0; i < 27; i++) {
        CS1237_SCLK(Bit_SET);
        value = (value << 1) + (GPIO_ReadInputDataBit(GPIOC, GPIO_Pin_6) & 0x01);
        CS1237_SCLK(Bit_RESET);
    }
    value >>= 3;
    value |= (value & 0x800000) ? 0xFF000000 : 0;
    return value;
}

/* Returning the value keeps GCC from inlining this into CS1237_Init; stock calls it. */
uint8_t CS1237_Config(void)
{
    return CS1237_ReadConfig();
}

void CS1237_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC, ENABLE);
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOC, &GPIO_InitStructure);
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_5;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOC, &GPIO_InitStructure);
    Delay_Ms(2);
    CS1237_Config();
}

void CS1237_Poll(void)
{
    CS1237_Level = GPIO_ReadInputDataBit(GPIOC, GPIO_Pin_6);
    if (CS1237_Level) {
        CS1237_Armed = 1;
    } else if (CS1237_Armed) {
        CS1237_Adc = CS1237_ReadData();
        CS1237_Armed = 0;
        Proto_Sample = CS1237_Adc;
    }
}
