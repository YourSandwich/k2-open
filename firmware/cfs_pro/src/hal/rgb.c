/* CFS Pro main board: a chain of RGB lights on pin A0, driven by TIMER1 through DMA; only the console command uses it.
 * 0x08014eec-0x0801516f of cfs6_236. GPLv3. */
#include "bus.h"
#include "gd32f30x.h"

#define LIGHTS 4
#define LIGHT_BITS (LIGHTS * 24)
#define BIT_PERIOD 150

static uint16_t rgb_buffer[LIGHT_BITS + 1];
static volatile uint8_t rgb_busy;

void DMA0_Channel1_IRQHandler(void)
{
    if (dma_interrupt_flag_get(DMA0, DMA_CH1, DMA_INT_FLAG_FTF)) {
        rgb_busy = 0;
        dma_interrupt_flag_clear(DMA0, DMA_CH1, DMA_INT_FLAG_FTF);
        dma_channel_disable(DMA0, DMA_CH1);
        timer_disable(TIMER1);
    }
}

void rgb_send(void)
{
    rgb_busy = 1;
    rgb_buffer[LIGHT_BITS] = 0;
    dma_transfer_number_config(DMA0, DMA_CH1, LIGHT_BITS + 1);
    dma_channel_enable(DMA0, DMA_CH1);
    timer_enable(TIMER1);
}

void hal_rgb_init(void)
{
    timer_parameter_struct timer;
    timer_oc_parameter_struct output;
    dma_parameter_struct dma;

    LOG_D("RGB", "%s", __func__);
    rgb_busy = 0;
    memset(rgb_buffer, 0, sizeof(rgb_buffer));
    rcu_periph_clock_enable(RCU_TIMER1);
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_AF);
    rcu_periph_clock_enable(RCU_DMA0);
    gpio_init(GPIOA, GPIO_MODE_AF_PP, GPIO_OSPEED_10MHZ, GPIO_PIN_0);
    timer_deinit(TIMER1);
    timer.prescaler = 0;
    timer.alignedmode = TIMER_COUNTER_EDGE;
    timer.counterdirection = TIMER_COUNTER_UP;
    timer.period = BIT_PERIOD - 1;
    timer.clockdivision = TIMER_CKDIV_DIV1;
    timer.repetitioncounter = 0;
    timer_init(TIMER1, &timer);
    output.outputstate = TIMER_CCX_ENABLE;
    output.outputnstate = TIMER_CCXN_DISABLE;
    output.ocpolarity = TIMER_OC_POLARITY_HIGH;
    output.ocnpolarity = TIMER_OCN_POLARITY_HIGH;
    output.ocidlestate = TIMER_OC_IDLE_STATE_LOW;
    output.ocnidlestate = TIMER_OCN_IDLE_STATE_LOW;
    timer_channel_output_config(TIMER1, TIMER_CH_0, &output);
    timer_channel_output_pulse_value_config(TIMER1, TIMER_CH_0, 0);
    timer_channel_output_mode_config(TIMER1, TIMER_CH_0, TIMER_OC_MODE_PWM0);
    timer_channel_output_shadow_config(TIMER1, TIMER_CH_0, TIMER_OC_SHADOW_ENABLE);
    rcu_periph_clock_enable(RCU_DMA0);
    dma_deinit(DMA0, DMA_CH1);
    dma_struct_para_init(&dma);
    dma.direction = DMA_MEMORY_TO_PERIPHERAL;
    dma.memory_addr = (uint32_t)rgb_buffer;
    dma.memory_inc = DMA_MEMORY_INCREASE_ENABLE;
    dma.memory_width = DMA_MEMORY_WIDTH_16BIT;
    dma.periph_addr = (uint32_t)&TIMER_DMATB(TIMER1);
    dma.periph_inc = DMA_PERIPH_INCREASE_DISABLE;
    dma.periph_width = DMA_PERIPHERAL_WIDTH_16BIT;
    dma.number = LIGHT_BITS + 1;
    dma.priority = DMA_PRIORITY_HIGH;
    dma_init(DMA0, DMA_CH1, &dma);
    dma_circulation_disable(DMA0, DMA_CH1);
    dma_memory_to_memory_disable(DMA0, DMA_CH1);
    timer_primary_output_config(TIMER1, ENABLE);
    timer_dma_transfer_config(TIMER1, TIMER_DMACFG_DMATA_CH0CV, TIMER_DMACFG_DMATC_1TRANSFER);
    timer_dma_enable(TIMER1, TIMER_DMA_UPD);
    timer_channel_dma_request_source_select(TIMER1, TIMER_DMAREQUEST_UPDATEEVENT);
    timer_auto_reload_shadow_enable(TIMER1);
    dma_channel_disable(DMA0, DMA_CH1);
    timer_event_software_generate(TIMER1, TIMER_EVENT_SRC_UPG);
    timer_enable(TIMER1);
    dma_interrupt_enable(DMA0, DMA_CH1, DMA_INT_FTF);
    nvic_irq_enable(DMA0_Channel1_IRQn, 2, 0);
    rgb_send();
}

static int rgb(int argc, char **argv)
{
    if (argc > 1) {
        if (strcmp(argv[1], "init") == 0) {
            log_printf(0, "rgb init\n");
            hal_rgb_init();
        } else if (strcmp(argv[1], "start") == 0) {
            log_printf(0, "rgb start ..\n");
            dma_channel_enable(DMA0, DMA_CH1);
            timer_enable(TIMER1);
        }
    } else {
        log_printf(0, "Usage: \n");
        log_printf(0, "rgb <init>  --init\n");
        log_printf(0, "rgb <start>  --start\n");
    }
    return 0;
}
CONSOLE_COMMAND(rgb, "rgb [init/start]");
