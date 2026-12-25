/* CFS Pro main board: main and the program's threads, 0x08017888-0x08017a57 of cfs6_236. GPLv3. */
#include "board.h"
#include "gd32f30x.h"

#define APPLICATION_BASE 0x08004000

void SEGGER_RTT_Init(void);
void console_init(void);
void console_poll(void);
void box_state_init(void);

static struct rt_thread app_thread;
static uint8_t app_thread_stack[1024];
static struct rt_thread cli_thread;
static uint8_t cli_thread_stack[4096];

void cli_thread_entry(void *arg)
{
    static uint32_t loops;

    LOG_D("MAIN", "%s tick=%d", __func__, rt_tick_get());
    while (1) {
        rt_thread_mdelay(10);
        console_poll();
        loops++;
        if (loops >= 100)
            loops = 0;
    }
}

void app_thread_entry(void *arg)
{
    static uint32_t loops;

    LOG_D("MAIN", "%s tick=%d", __func__, rt_tick_get());
    while (1) {
        rt_thread_mdelay(5000);
        loops++;
    }
}

int main(void)
{
    SCB->VTOR = APPLICATION_BASE;
    systick_init();
    nvic_priority_group_set(NVIC_PRIGROUP_PRE2_SUB2);
    rcu_periph_clock_enable(RCU_AF);
    gpio_pin_remap_config(GPIO_SWJ_SWDPENABLE_REMAP, ENABLE);
    SEGGER_RTT_Init();
    console_init();
    box_state_init();
    LOG_I("MAIN", "CFS 2 START... \nVersion:%d.%d.%d %s %s %s\r\n", 2, 3, 6, "gd32f303xc", __DATE__, __TIME__);
    rtthread_startup();
    LOG_D("MAIN", "never reach here");
    while (1)
        ;
}

void os_application_init(void)
{
    LOG_D("MAIN", "%s", __func__);
    rt_thread_init(&app_thread, "app", app_thread_entry, RT_NULL, app_thread_stack, sizeof(app_thread_stack), 1, 10);
    rt_thread_startup(&app_thread);
    rt_thread_init(&cli_thread, "cli", cli_thread_entry, RT_NULL, cli_thread_stack, sizeof(cli_thread_stack), 9, 10);
    rt_thread_startup(&cli_thread);
    comm_thread_init();
    ind_thread_init();
    api_motor_thread_init();
    api_preload_thread_init();
    api_heat_thread_init();
    api_test_thread_init();
}

void system_reset(void)
{
    rt_hw_cpu_reset();
}
