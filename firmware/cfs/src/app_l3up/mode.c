/* cfs0 app: the mode the box starts in (mode_start, the database's key 6): standard, or one of the factory's tests, most
 * of which never come back; the shell commands around them, and the thread that reads tags without end. */
#include "app_l3up.h"

#define BOX_ROUNDS 50
#define CHANNEL_ROUNDS 50
#define LONG_ROUNDS 25000
#define HUB_ROUNDS 4500
#define FEEDER_ROUNDS 99
#define HUB_LENGTH_MM 500.0f
#define LAST_SLOT (CFS_SLOTS - 1)
#define FORWARD 0
#define BACK 1
#define FEEDERS_AND_HUB 0
#define FEEDERS_ONLY 1
#define HUB_ONLY 2
#define AUTHENTICATION_REST_MS 10
#define AUTHENTICATION_PRIORITY 8
#define AUTHENTICATION_TICKS 10

/* Whatever tag lies at each reader's first antenna read again and again. */
void rfid_authentication_thread(void *parameter)
{
    (void)parameter;
    rfid_reader_start(0);
    rfid_reader_start(1);
    for (;;) {
        for (uint8_t reader = 0; reader < BOARD_READERS; reader++) {
            if (rfid_tag_find(reader, 0) == 0)
                rfid_tag_read_aging(reader, 0, 1);
            rt_thread_mdelay(AUTHENTICATION_REST_MS);
        }
    }
}

int rfid_authentication_start(void)
{
    rt_thread_init(&g_rfid_authentication_thread, "RFID_authentication", rfid_authentication_thread, NULL,
                   g_rfid_authentication_stack, sizeof g_rfid_authentication_stack, AUTHENTICATION_PRIORITY,
                   AUTHENTICATION_TICKS);
    rt_thread_startup(&g_rfid_authentication_thread);
    return 0;
}

int mode_start(uint8_t mode)
{
    g_box.test_mode = mode;
    if (mode == MODE_STANDARD) {
        rt_kprintf("switch standard mode!\n");
        return 0;
    }
    rt_kprintf("switch mode:%d\n", mode);
    box_halt();
    switch (mode) {
    case MODE_BOX_AGING:
        box_aging_run(BOX_ROUNDS, 0, LAST_SLOT);
        break;
    case MODE_CHANNELS:
        ch_test_run(CHANNEL_ROUNDS);
        break;
    case MODE_RFID_AUTHENTICATION:
        rfid_authentication_start();
        break;
    case MODE_FEEDERS_HUB_AGING:
        feeders_hub_aging_test();
        break;
    case MODE_CHANNELS_LONG:
        ch_test_run(LONG_ROUNDS);
        break;
    case MODE_OUT_BACK:
        filament_back_until_still();
        filament_out_back_thread();
        break;
    case MODE_HUB_AGING:
        bldc_aging_test(HUB_ROUNDS);
        break;
    case MODE_BUFFER_AGING:
        buffer_aging_test();
        break;
    case MODE_SLOT_TRIGGERS:
        slot_trigger_thread(0, LAST_SLOT);
        break;
    case MODE_MOTHER_BOARD:
        mother_board_test();
        break;
    case MODE_RFID_BATCH:
        rfid_batch_test();
        break;
    case MODE_FEEDERS_IN_OUT:
        feeders_in_out_test();
        break;
    case MODE_HUB_FEED_BACK:
        hub_feed_back_test(HUB_LENGTH_MM);
        break;
    case MODE_BUFFER_LEDS:
        buffer_led_test();
        break;
    case MODE_TRIGGER_LEVEL:
        trigger_level_show_loop();
        break;
    case MODE_ALL_FORWARD:
        slot_outputs_hub_set(0, FORWARD, FEEDERS_AND_HUB);
        break;
    case MODE_ALL_BACK:
        slot_outputs_hub_set(1, BACK, FEEDERS_AND_HUB);
        break;
    case MODE_FEEDERS_FORWARD:
        slot_outputs_hub_set(0, FORWARD, FEEDERS_ONLY);
        break;
    case MODE_FEEDERS_BACK:
        slot_outputs_hub_set(1, BACK, FEEDERS_ONLY);
        break;
    case MODE_HUB_FORWARD:
        slot_outputs_hub_set(0, FORWARD, HUB_ONLY);
        break;
    case MODE_HUB_BACK:
        slot_outputs_hub_set(1, BACK, HUB_ONLY);
        break;
    case MODE_SLOT0_OFF:
        slot0_output_off_hold();
        break;
    case MODE_SLOT0_ON:
        slot0_output_on_hold();
        break;
    case MODE_BUFFER_FOLLOW:
        buffer_follow_test(0);
        break;
    case MODE_FEEDERS_CYCLE:
        slot_outputs_cycle_thread();
        break;
    case MODE_CLIMATE:
        sensor_test();
        break;
    case MODE_HUB_SHUTTLE:
        hub_shuttle_forever();
        break;
    case MODE_RFID_ENDURANCE:
        rfid_test_run(LONG_ROUNDS);
        break;
    case MODE_HUB_WATCH:
        hub_watch_thread();
        break;
    case MODE_FEEDER_AGING:
        feeder_aging(FEEDER_ROUNDS, 0, 0);
        break;
    case MODE_FEED_TO_BUFFER:
        box_preload_start();
        feed_to_buffer_test();
        break;
    case MODE_MAIN_BOARD:
        main_pcb_test_mode();
        break;
    default:
        rt_kprintf("illegal mode!\n");
        return 1;
    }
    return 0;
}

void switch_mode_test(int argc, char **argv)
{
    if (argc != 2) {
        rt_kprintf("switch_mode [mode]\n");
        return;
    }
    mode_start((uint8_t)atoi(argv[1]));
}

static int mode_tally_shown(int argc, uint8_t mode, const char *usage)
{
    if (argc != 1)
        rt_kprintf(usage);
    else if (g_box.test_mode != mode)
        rt_kprintf("Current mode is not support this command\n");
    else
        return 1;
    return 0;
}

void print_buffer_aging(int argc)
{
    if (!mode_tally_shown(argc, MODE_BUFFER_AGING, "print_buffer_aging\n"))
        return;
    rt_kprintf("error_full:%d, error_empty:%d\n", g_test_state.full_missed, g_test_state.empty_missed);
    rt_kprintf("free_count:%d, full_count:%d\n", g_test_state.buffer_free, g_test_state.buffer_full);
}

void print_top_PE_aging(int argc)
{
    if (!mode_tally_shown(argc, MODE_SLOT_TRIGGERS, "print_top_PE_aging\n"))
        return;
    for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
        rt_kprintf("slot%d trigger success:%d\n", slot + 1, g_slot_trigger_counts[slot]);
}
