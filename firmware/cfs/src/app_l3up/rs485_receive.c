/* cfs0 app: the bus from the host's side: the thread that takes frames from the uart byte by byte, answers a wrong
 * checksum, gives addressing frames to auto_addr and the rest to command_dispatch; the watch on the host's silence;
 * the box's state printed when it changes; and the shell commands device_uid and check_state. */
#include "app_l3up.h"

#define FRAME_HEAD 0xf7
#define ADDR_ALL 0xea
#define ADDR_ALL_2 0xeb
#define BYTE_TIMEOUT_MS 120
#define STATUS_BAD_CRC 2
#define THREAD_POLL_MS 1
#define HOST_SILENT_MS 60000
#define HEARTBEAT_BUSY_MS 1000
#define HEARTBEAT_ADDRESSED_MS 200

void rs485_rx_init(struct rs485_rx *rx)
{
    __aeabi_memclr4(rx, sizeof *rx);
    rx->state = RX_HEAD;
    buf_init("rs485_lb", &g_rs485_loop, g_rs485_loop_pool, sizeof g_rs485_loop_pool);
}

/* The bytes of an addressing frame from its head on, as auto_addr counts them; the checksum stays behind. */
static void addressing_take(const struct rs485_rx *rx)
{
    __aeabi_memclr4(g_rs485_loop_pool, sizeof g_rs485_loop_pool);
    g_rs485_loop_pool[0] = FRAME_HEAD;
    __aeabi_memcpy(&g_rs485_loop_pool[1], rx->frame, RX_FRAME_BYTES);
    auto_addr_reply_take(g_rs485_loop_pool);
}

static void frame_take(const struct rs485_rx *rx, uint32_t last_byte_tick)
{
    if (!frame_crc_ok(rx->frame)) {
        if (rx->frame[RX_ADDR] != ADDR_ALL)
            reply_frame_send(rx->frame[RX_CMD], STATUS_BAD_CRC, NULL, 0);
    } else if (auto_addr_has(rx->frame[RX_CMD])) {
        addressing_take(rx);
    } else {
        command_dispatch(rx->frame, last_byte_tick);
    }
    g_cmd_flags.frame = 0;
    g_cmd_flags.reply_off = 0;
}

static void byte_take(struct rs485_rx *rx, uint8_t byte, uint32_t tick)
{
    switch (rx->state) {
    case RX_HEAD:
        if (byte == FRAME_HEAD) {
            rx->left = 0;
            rx->state = RX_ADDRESS;
        }
        break;
    case RX_ADDRESS:
        if (*g_rs485_addr != byte && byte != ADDR_ALL && byte != ADDR_ALL_2) {
            rx->state = RX_HEAD;
            break;
        }
        rx->frame[RX_ADDR] = byte;
        rx->state = RX_LENGTH;
        break;
    case RX_LENGTH:
        if (byte < RX_LEN_MIN) {
            rx->state = RX_HEAD;
            break;
        }
        rx->frame[RX_LEN] = byte;
        rx->left = (uint8_t)(byte - RX_LEN_MIN);
        rx->state = RX_STATUS;
        break;
    case RX_STATUS:
        rx->frame[RX_SUB] = byte;
        rx->state = RX_COMMAND;
        break;
    case RX_COMMAND:
        rx->frame[RX_CMD] = byte;
        rx->state = rx->left == 0 ? RX_CHECKSUM : RX_DATA_BYTES;
        break;
    case RX_DATA_BYTES:
        /* Not bounded: a length over 0x67 writes past the frame (notes/issues/cfs_firmware.md). */
        ((uint8_t *)rx)[rx->frame[RX_LEN] - rx->left + 3] = byte;
        rx->left--;
        if (rx->left == 0)
            rx->state = RX_CHECKSUM;
        break;
    case RX_CHECKSUM:
        rx->frame[RX_FRAME_CRC] = byte;
        frame_take(rx, tick);
        rx->state = RX_HEAD;
        break;
    default:
        rx->state = RX_HEAD;
        break;
    }
}

/* What the machine does in a round without a byte: a data part already complete goes on, an unknown state ends. */
static void round_without_byte(struct rs485_rx *rx)
{
    if (rx->state != RX_HEAD && (int32_t)(rt_tick_get() - rx->deadline) >= 0) {
        rt_kprintf("rs485 timeout, %d\n", rx->state);
        rx->state = RX_HEAD;
    }
    if (rx->state == RX_DATA_BYTES && rx->left == 0)
        rx->state = RX_CHECKSUM;
    else if (rx->state > RX_CHECKSUM)
        rx->state = RX_HEAD;
}

/* Reads until the uart has no byte left. */
void rs485_receive(struct rs485_rx *rx, void *device)
{
    uint8_t byte;
    uint32_t got;

    do {
        got = rt_device_read(device, 0, &byte, 1);
        if (got) {
            uint32_t tick = rt_tick_get();
            rx->deadline = rt_tick_from_millisecond(BYTE_TIMEOUT_MS) + tick;
            byte_take(rx, byte, tick);
        } else {
            round_without_byte(rx);
        }
        auto_addr_poll(g_rs485_addr);
    } while (got);
}

static const char *state_name(uint8_t state)
{
    switch (state) {
    case BOX_IDLE:
        return "STATE_IDLE\n";
    case BOX_PRELOAD:
        return "STATE_PRELOAD\n";
    case BOX_PRINT:
        return "STATE_PRINT\n";
    case BOX_RELOAD:
        return "STATE_RELOAD\n";
    case BOX_ERROR:
        return "STATE_ERROR\n";
    case BOX_TEST:
        return "STATE_TEST\n";
    default:
        return "unknown\n";
    }
}

void box_state_show(void)
{
    if (g_box.state != g_box_state_shown) {
        if (g_box_state_shown == BOX_PRINT) {
            g_cmd_flags.at_08 = 0;
            buffer_irq_off();
        }
        rt_kprintf("box status:");
        rt_kprintf(state_name(g_box.state));
    }
    g_box_state_shown = g_box.state;
}

void rs485_thread(void *parameter)
{
    (void)parameter;
    rs485_rx_init(&g_rs485_rx);
    for (;;) {
        box_state_show();
        rs485_receive(&g_rs485_rx, g_rs485_device);
        rt_thread_mdelay(THREAD_POLL_MS);
    }
}

/* Each command gives the semaphore; none for a minute counts as a lost host, and the slots' red
 * LEDs then light up one after the other. */
void heartbeat_thread(void *parameter)
{
    (void)parameter;
    rt_sem_init(&g_heartbeat_sem, "heartbeat", 0, 0);
    for (;;) {
        if (g_cmd_flags.frame) {
            rt_thread_mdelay(HEARTBEAT_BUSY_MS);
        } else if (g_cmd_flags.at_01) {
            g_box.connected = 1;
            rt_sem_release(&g_heartbeat_sem);
            g_cmd_flags.at_01 = 0;
            rt_thread_mdelay(HEARTBEAT_ADDRESSED_MS);
        } else {
            int32_t ret = rt_sem_take(&g_heartbeat_sem, HOST_SILENT_MS);
            if (ret == 0) {
                g_box.connected = 1;
                if (g_box.state == BOX_IDLE)
                    led_idle_show();
            } else {
                g_box.connected = 0;
                rt_kprintf("heartbeat_wait ret = %d\n", ret);
                if (g_box.state != BOX_RELOAD && g_box.state != BOX_TEST)
                    led_set(LED_CHASE_RED, 0);
            }
        }
    }
}

int device_uid(void)
{
    rt_kprintf("get device uid=0x%02x\n", *g_rs485_addr);
    return 0;
}

int check_state(void)
{
    rt_kprintf("protocol_dev.status=%d\n", g_rs485_rx.state);
    return 0;
}
