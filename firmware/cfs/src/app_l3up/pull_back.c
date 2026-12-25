/* cfs0 app: filament pulled back into the box (command 0x11): out of the hub until the wheel rests, then until the
 * hub's sensor is clear; and the preload the host forces for chosen slots (command 0x0d). */
#include "app_l3up.h"

#define CMD_RETRUDE_PROCESS 0x11
#define PULL_BACK_NEAR 0
#define PULL_BACK_FAR 1
#define HUB_IN_A_ROW 5
#define POLL_MS 20
#define POLLS 2000
#define MOVED_MM 0.01f
#define STILL_POLLS 150u
#define ODOMETER_RETRIES 2
#define HUB_BLOCK_BIT 0x10
#define RETRY_FORWARD_MS 50
#define RETRY_REST_MS 200
#define CLEAR_NOW_POLLS 50
#define CLEAR_POLLS 700
#define CLEAR_RETRY_POLLS 300
#define CLEAR_IN_A_ROW 10
#define CLEAR_TRIES 3
#define CLEAR_REST_MS 300
#define PRELOAD_START_MS 5000
#define PRELOAD_WAIT_S 180

static void pull_back_start(uint8_t slot)
{
    slot_on_hub_reverse(slot, g_feed_speeds->hub_back, g_feed_speeds->feeder_back);
}

/* Until the hub's sensor is clear or the wheel has stood still for 3 s. */
int pull_back_hub(uint8_t slot, int retry)
{
    uint8_t retries = ODOMETER_RETRIES;
    uint32_t still = 0, blocked = 0, turning = 0;
    uint16_t polls = 0;
    float moved, prev;

    /* Stock compares the first reading with whatever a register held: this leaves prev unset without the compiler
     * building on it. */
    __asm__("" : "=t"(prev));
    trigger_detectors_reset_a();
    pull_back_start(slot);
    do {
        if (hub_high_trigger(slot, 0, HUB_IN_A_ROW))
            break;
        float now = wheel_mm();
        moved = now - prev;
        if (float_bits(moved) >= float_bits(MOVED_MM)) {
            still = 0;
        } else {
            still++;
            if (g_cmd_flags.at_03) {
                rt_kprintf("\033[33m[W/system] ");
                rt_kprintf("pull_back_hub motor block, state=%02x", g_cmd_flags.at_03);
                rt_kprintf("\033[0m\n");
                motors_stop(slot, 1);
                return ERR_MOTOR_BLOCK;
            }
            if (g_cmd_flags.motor_block & HUB_BLOCK_BIT) {
                blocked++;
                turning = 0;
            } else {
                blocked = 0;
                turning++;
            }
            if (still >= STILL_POLLS && turning >= STILL_POLLS)
                break;
            if (still >= STILL_POLLS && blocked >= STILL_POLLS && retry == 1 && retries) {
                odometer_print("%s: odom - last_odom = %d.%02dmm\n", __func__, moved);
                rt_kprintf("pull back odometer retry:%d\n", 5 - retries);
                retries--;
                still = blocked = turning = 0;
                slot_output_restore(slot);
                hub_forward(g_feed_speeds->hub_forward);
                rt_thread_mdelay(RETRY_FORWARD_MS);
                hub_stop();
                rt_thread_mdelay(RETRY_REST_MS);
                pull_back_start(slot);
                now = wheel_mm();
            }
        }
        prev = now;
        rt_thread_mdelay(POLL_MS);
    } while (++polls < POLLS);
    if (polls == POLLS) {
        odometer_print("%s: odom - last_odom = %d.%02dmm\n", __func__, moved);
        rt_kprintf("pull back odometer timeout\n");
        motors_stop(slot, 1);
        return ERR_PULL_BACK_TIME;
    }
    rt_kprintf("already pull back odometer\n");
    return 0;
}

static int hub_clear_failed(uint8_t slot, uint32_t polls)
{
    return hub_input_wait(slot, polls, 1, CLEAR_IN_A_ROW);
}

static int hub_not_clear(uint8_t slot, const char *why)
{
    rt_kprintf(why);
    motors_stop(slot, 1);
    return ERR_HUB_NOT_CLEAR;
}

int pull_back_hub_sensor(uint8_t slot, int retry)
{
    if (hub_input_read(slot)) {
        motors_stop(slot, 0);
        if (!hub_clear_failed(slot, CLEAR_NOW_POLLS)) {
            rt_kprintf("already pull back hub PE\n");
            return 0;
        }
        pull_back_start(slot);
    }
    if (retry == 1) {
        uint16_t tries = 0;
        while (tries < CLEAR_TRIES && hub_clear_failed(slot, CLEAR_RETRY_POLLS)) {
            rt_kprintf("pull back hub PE retry:%d\n", tries + 1);
            slot_output_set(slot, 0, g_feed_speeds->feeder_forward);
            feed_hub_outside(slot, 0);
            pull_back_start(slot);
            tries++;
        }
        if (tries == CLEAR_TRIES)
            return hub_not_clear(slot, "pull back hub PE timeout, retry times exhausted\n");
    } else if (hub_clear_failed(slot, CLEAR_POLLS)) {
        return hub_not_clear(slot, "pull back hub PE timeout\n");
    }
    rt_kprintf("already pull back hub PE\n");
    rt_thread_mdelay(CLEAR_REST_MS);
    motors_stop(slot, 0);
    return 0;
}

int cmd_parse_back_stage2(uint8_t slot)
{
    if (input_read(slot))
        return ERR_SLOT_EMPTY;
    rt_kprintf("%s: %d!\n", __func__, slot);
    if (g_box.connected)
        slot_led_set(slot, 0);
    int error = pull_back_hub(slot, 0);
    if (error)
        return error;
    return pull_back_hub_sensor(slot, 0);
}

static int slot_back(uint8_t slot, int far)
{
    if (far == PULL_BACK_NEAR)
        return slot_back_until_buffer(slot);
    if (far == PULL_BACK_FAR)
        return cmd_parse_back_stage2(slot);
    rt_kprintf("illegal data\n");
    return 1;
}

/* One slot, or for a slot past 3 each one whose filament is in the hub; mask gets a bit per slot tried. */
int slots_pull_back(uint8_t slot, int far, uint8_t *mask)
{
    *mask = 0;
    if (slot < CFS_SLOTS) {
        *mask = (uint8_t)(1 << slot);
        return slot_back(slot, far);
    }
    for (int i = 0; i < CFS_SLOTS; i++) {
        if (hub_input_read((uint8_t)i))
            continue;
        *mask |= (uint8_t)(1 << i);
        g_slot_sel.fed = (uint8_t)i;
        int error = slot_back((uint8_t)i, far);
        if (error)
            return error;
        led_idle_show();
    }
    return 0;
}

void retrude_command(uint8_t slot, uint8_t far)
{
    uint8_t mask;
    int error = slot_state_request(slot);

    if (error == 0) {
        g_box.state = BOX_RELOAD;
        error = slots_pull_back(slot, far, &mask);
        box_state_set((uint8_t)error);
    }
    reply_frame_send(CMD_RETRUDE_PROCESS, (uint8_t)error, NULL, 0);
}

/* The engine back to waiting and to the mode it had before the forced preload. */
void engine_mode_restore(void)
{
    if (!engine_busy())
        g_engine.state = STATE_IDLE;
    g_control.mode = g_control.saved_mode;
}

static void engine_wait(void)
{
    for (int i = 0; i < PRELOAD_WAIT_S && engine_busy(); i++)
        rt_thread_mdelay(1000);
}

void forced_preload_slot(uint8_t slot, uint8_t mode)
{
    rt_kprintf("forced_preloading %d\n", slot);
    g_control.forced[slot] = 1;
    preload_mode_force(slot, mode);
    rt_thread_mdelay(PRELOAD_START_MS);
    engine_wait();
    engine_mode_restore();
}

int forced_preload(uint8_t mask, uint8_t mode)
{
    uint8_t running = 0xff, done;

    rt_kprintf("forced_preloading!\n");
    int error = slot_state_request(CFS_SLOTS);
    if (error)
        return error;
    if (g_box.state == BOX_PRELOAD) {
        running = g_engine.slot;
        engine_wait();
    } else if (g_box.state == BOX_IDLE) {
        error = slots_pull_back(CFS_SLOTS, PULL_BACK_FAR, &done);
        if (error)
            return error;
    }
    for (uint8_t i = 0; i < CFS_SLOTS; i++) {
        if (!(mask & 1 << i))
            continue;
        g_slot_sel.fed = i;
        if (running != i && slot_level_wait(i, 1))
            forced_preload_slot(g_slot_sel.fed, mode);
    }
    return 0;
}
