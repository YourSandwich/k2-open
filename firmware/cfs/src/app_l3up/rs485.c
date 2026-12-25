/* cfs0 app: the rs485 command replies (status 10, slot tags 2, buffer 4, slot output 6, RFID key 0x5c) and the slot
 * wait code the status reply carries. */
#include "app_l3up.h"

#define CMD_SLOT_TAGS 2
#define CMD_BUFFER 4
#define CMD_SLOT_OUTPUT 6
#define CMD_STATUS 10
#define CMD_RFID_KEY 0x5c
#define STATUS_PRELOAD_SUB 0x30
#define SLOT_WAIT_PENDING 0x50
#define SLOT_WAIT_STOP 0x53

uint8_t slot_wait_reply(uint8_t slot)
{
    return slot_wait_bits(slot) ? SLOT_WAIT_PENDING : 0;
}

void rfid_key_report(const uint8_t key[16])
{
    uint8_t back[16] = {0};

    eeprom_auth_block_store(key);
    rfid_key_read(back);
    reply_frame_send(CMD_RFID_KEY, 0, back, sizeof back);
}

void slot_tags_report(uint8_t bits)
{
    uint8_t out[184];
    uint8_t len = 0;

    for (int i = 0; i < 4; i++) {
        if (bits & (1 << i)) {
            uint8_t tmp[44];
            int n;
            tmp[0] = 'A' + i;
            tmp[1] = ':';
            n = slot_tag_text(&tmp[2], (uint8_t)i);
            tmp[2 + n] = ';';
            __aeabi_memcpy(&out[len], tmp, n + 3);
            len = (uint8_t)(len + n + 3);
        }
    }
    reply_frame_send(CMD_SLOT_TAGS, 0, out, len);
}

void slot_output_command(uint8_t slot, uint8_t op)
{
    uint8_t status = 0;

    if (g_box.state != 0) {
        status = 3;
    } else {
        const struct speeds *speeds = g_speed_params;
        if (op == 1) {
            slot_output_set(slot, 0, speeds->feeder_forward);
        } else if (op == 2) {
            slot_output_set(slot, 1, speeds->feeder_back);
        } else if (op == 0) {
            feeders_stop();
        } else {
            status = 1;
        }
    }
    /* Stock calls box_state_request only where it set the status (state or a bad op), not for op 0-2. */
    if (status != 0) {
        box_state_request(status);
    }
    reply_frame_send(CMD_SLOT_OUTPUT, status, NULL, 0);
}

void buffer_command(uint8_t op)
{
    uint8_t status = 0;
    uint8_t cur;

    if (g_box.state == 3 || g_box.state == 1) {
        box_state_request(3);
        reply_frame_send(CMD_BUFFER, 3, NULL, 0);
        return;
    }
    cur = g_slot_sel.index;
    if (op == 0 && cur < 4) {
        rt_kprintf("enable buffer!\n");
        g_box.state = 2;
        slot_led_set(g_slot_sel.fed, 0);
        buffer_irq_on();
        int run = buffer_status();
        if (run == 2) {
            hub_forward(g_speed_params->hub_forward);
            g_buffer_state.free = 1;
        } else if (run == 1) {
            hub_stop();
        }
        rfid_mgr_fila_print(g_slot_sel.index);
    } else if (op == 1) {
        if (cur >= 4) {
            g_slot_sel.index = g_slot_sel.at_01;
        }
        rt_kprintf("disable buffer!\n");
        g_buffer_state.free = 0;
        buffer_irq_off();
        hub_stop();
        box_state_clear();
        rfid_mgr_fila_idle(g_slot_sel.index);
    } else {
        status = 1;
        box_state_request(1);
    }
    reply_frame_send(CMD_BUFFER, status, NULL, 0);
}

void status_report(void)
{
    uint8_t r[8] = {0};
    uint8_t bits;
    uint8_t wait;

    if (g_control.report) {
        rt_kprintf("preload_check_flag = 1, heartbeat update\n"); /* stock's text at 0x0800ee94 */
        g_control.report = 0;
        if (slot_actions_take(r, &g_slots_present) != 0) {
            reply_frame_send(CMD_STATUS, STATUS_PRELOAD_SUB, r, 4);
            return;
        }
    }
    r[0] = (uint8_t)g_box.temperature;
    r[1] = g_box.humidity;
    if (g_cmd_flags.at_03) {
        r[2] = g_cmd_flags.at_03 | 0x80;
        g_cmd_flags.at_03 = 0;
    } else {
        r[2] = g_cmd_flags.at_05;
    }
    g_cmd_flags.at_05 = 0;
    r[3] = g_box.state;
    bits = 0;
    for (int i = 0; i < 4; i++) {
        bits |= (uint8_t)((1u - hub_input_read((uint8_t)i)) << i);
    }
    r[4] = bits;
    bits = 0;
    for (int i = 0; i < 4; i++) {
        bits |= (uint8_t)(engine_fila_unread((uint8_t)i) << i);
    }
    r[5] = bits;
    if (g_box.state == 4) {
        reply_frame_send(CMD_STATUS, g_box.error, r, 6);
    } else if (g_box.state == 2) {
        wait = slot_wait_reply(g_slot_sel.index);
        if (wait == SLOT_WAIT_PENDING) {
            g_cmd_flags.at_08 = 1;
            slot_led_set(g_slot_sel.fed, wait);
        } else if (wait == SLOT_WAIT_STOP) {
            /* As stock: slot_wait_reply never returns this. */
            hub_stop();
            box_state_request(wait);
        }
        reply_frame_send(CMD_STATUS, wait, r, 6);
    } else {
        reply_frame_send(CMD_STATUS, 0, r, 6);
    }
}
