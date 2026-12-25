/* cfs0 app: two LED outputs swapped, held, and swapped back; the box and slot state requests handed to the slot LED
 * call 0x08010c8a, their dispatch, and the box's preload start and halt. */
#include "app_l3up.h"

#define BOX_STATE_PENDING 4
#define SEL_KEEP_A 1
#define SEL_KEEP_B 3
#define BOX_STATE_IDLE 0
#define BOX_STATE_HALTED 5
#define BOX_HALT_LED_MODE 9

void led_swap_blink(int32_t ms)
{
    led_line_all(1, 0);
    led_line_all(0, 1);
    rt_thread_mdelay(ms);
    led_line_all(0, 0);
    led_line_all(1, 1);
    rt_thread_mdelay(ms);
}

void box_state_request(uint8_t request)
{
    if (request == SEL_KEEP_A || request == SEL_KEEP_B) {
        g_slot_sel.index = g_slot_sel.at_01;
        return;
    }
    g_box.error = request;
    g_box.state = BOX_STATE_PENDING;
    slot_led_set(g_slot_sel.fed, request);
}

int slot_state_request(uint8_t slot)
{
    uint8_t state = g_box.state;
    if (state != 0 && state != 1) {
        rt_kprintf("\033[0m[D/system] ");
        rt_kprintf("err_status_1= %d ", g_box.state);
        rt_kprintf("\033[0m\n");
        return ERR_STATE;
    }
    uint8_t arg = slot_empty_error(slot);
    if (arg == 0)
        return 0;
    slot_led_set(slot, arg);
    g_box.error = ERR_SLOT_OUT;
    g_box.state = BOX_STATE_PENDING;
    return ERR_SLOT_OUT;
}

void box_state_set(uint8_t request)
{
    if (request != 0)
        box_state_request(request);
    else
        box_state_clear();
}

void box_preload_start(void)
{
    g_box.testing = 0;
    g_box.state = BOX_STATE_IDLE;
    preload_mode_run();
    led_set(0, 0);
    lcd_clear();
    trigger_detectors_reset_b();
}

void box_halt(void)
{
    g_box.testing = 1;
    g_box.state = BOX_STATE_HALTED;
    engine_halt();
    led_set(BOX_HALT_LED_MODE, 0);
    lcd_clear();
    trigger_detectors_reset_b();
}
