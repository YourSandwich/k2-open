/* cfs0 app: the feed during a print: the buffer's two limit switches as interrupts, and the thread that feeds from
 * the switch that says "free" until the one that says "full", and judges by the measuring wheel when that takes 10 s. */
#include "app_l3up.h"

#define PIN_IRQ_FALLING 1
#define PIN_IRQ_DISABLE 0
#define BUFFER_BOTH_LIMITS 3
#define FOLLOW_POLL_MS 100
#define FOLLOW_POLLS 100u
#define FOLLOW_HUB_ONLY_POLLS 50u
#define FOLLOW_HUB_SPEED 180
#define FEEDER_POLLS 10
#define SLOT_OUTPUT_SAVE 0xff
#define MOVED_NOTHING_MM 5.0f
#define MOVED_FAR_MM 40.0f
#define FREE_AGAIN_LIMIT 3
#define ERROR_NO_MOVE 0x52
#define ERROR_NOT_FULL 0x51

enum { FEEDER_OFF, FEEDER_ON, FEEDER_DONE };

void buffer_irq_init(void)
{
    rt_kprintf("init buffer irq\n");
    rt_pin_attach_irq(BUF_LIMIT_2_PIN, PIN_IRQ_FALLING, buffer_free_event, NULL);
    rt_pin_irq_enable(BUF_LIMIT_2_PIN, PIN_IRQ_DISABLE);
    rt_pin_attach_irq(BUF_LIMIT_1_PIN, PIN_IRQ_FALLING, buffer_full_event, NULL);
    rt_pin_irq_enable(BUF_LIMIT_1_PIN, PIN_IRQ_DISABLE);
}

int buffer_init(void)
{
    buffer_irq_init();
    if (buffer_status() == BUFFER_BOTH_LIMITS)
        g_init_flags.buffer = 1;
    return 0;
}

static void feeder_stop(void)
{
    feeder_run((int8_t)g_slot_sel.fed, 0);
    rt_kprintf("[%d] ch[%d] printf feeder stop\n", rt_tick_get(), g_slot_sel.fed);
}

/* The buffer never filled in time: no filament came (0x52), or too much did without filling it (0x51). */
static void follow_judge(float first, float now)
{
    float moved = first - now;

    rt_kprintf("odom first:%d.%02dmm,now=%d.%02dmm,diff:%d.%02dmm\n", (int)first, hundredths_abs(first), (int)now,
               hundredths_abs(now), (int)moved, hundredths_abs(moved));
    if (moved < MOVED_NOTHING_MM) {
        if (g_cmd_flags.at_08 == 0) {
            rt_kprintf("err 0x52!--1\n");
            box_state_request(ERROR_NO_MOVE);
            hub_stop();
            buffer_irq_off();
            return;
        }
    } else if (g_buffer_state.free_count >= FREE_AGAIN_LIMIT || moved >= MOVED_FAR_MM) {
        rt_kprintf("err 0x51\n");
        box_state_request(ERROR_NOT_FULL);
        g_buffer_state.free_count = 0;
        hub_stop();
        buffer_irq_off();
    }
    hub_stop();
}

void print_check_thread(void *parameter)
{
    (void)parameter;
    uint8_t feeder = FEEDER_OFF;
    uint8_t feeder_polls = 0;

    for (;;) {
        uint32_t polls = FOLLOW_POLLS;
        float now = wheel_mm();
        float first = now;
        g_buffer_state.at_01 = 0;
        while (g_buffer_state.free) {
            polls--;
            if (g_buffer_state.at_01) {
                g_buffer_state.at_01 = 0;
                first = now = wheel_mm();
                polls += 2;
            }
            if (polls < FOLLOW_HUB_ONLY_POLLS && feeder == FEEDER_OFF) {
                feeder_polls = 0;
                feeder = FEEDER_ON;
                slot_output_set(g_slot_sel.fed, 0, SLOT_OUTPUT_SAVE);
                rt_kprintf("[%d] ch[%d] printf feeder start\n", rt_tick_get(), g_slot_sel.fed);
                hub_forward(FOLLOW_HUB_SPEED);
            }
            if (polls == 0) {
                follow_judge(first, now);
                break;
            }
            if (feeder == FEEDER_ON && ++feeder_polls >= FEEDER_POLLS) {
                feeder_polls = 0;
                feeder = FEEDER_DONE;
                feeder_stop();
            }
            rt_thread_mdelay(FOLLOW_POLL_MS);
            now = wheel_mm();
        }
        if (feeder == FEEDER_ON)
            feeder_stop();
        g_buffer_state.free = 0;
        feeder = FEEDER_OFF;
        rt_thread_mdelay(FOLLOW_POLL_MS);
    }
}
