/* CFS Pro main board: the bus's frames over CAN, cut into messages of eight bytes, 0x0800e158-0x0800e4ab of cfs6_236.
 * GPLv3. */
#include "bus.h"

#define ID_IN 0x3A1
#define ID_OUT 0x435

static uint8_t can_frames[256];
static uint8_t can_hex[100];
static uint8_t can_online;
static uint8_t can_ready;
static uint8_t can_rest;
static uint8_t can_running;
static uint8_t can_rx_pool[256];
static struct ring can_rx_ring;
static uint8_t can_tx_pool[256];
static struct ring can_tx_ring;

static uint8_t hex_digit(uint8_t c)
{
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    if (c >= '0' && c <= '9')
        return c - '0';
    return 0;
}

static void canbus_rx(const struct can_message *message)
{
    if (message->id != ID_IN)
        return;
    ring_write(&can_rx_ring, message->data, message->length);
    if (message->length < 8) {
        can_running = 0;
        can_rest = 0;
        can_ready = 1;
    } else if (can_running == 0) {
        if (message->data[0] == BUS_HEAD) {
            if ((uint8_t)(message->data[2] + 3) <= 8) {
                can_rest = 0;
                can_ready = 1;
            } else {
                can_rest = message->data[2] - 5;
                can_running = 1;
            }
        }
    } else if (can_rest > 8) {
        can_rest -= 8;
    } else {
        can_rest = 0;
        can_running = 0;
        can_ready = 1;
    }
}

void canbus_send(uint8_t address, uint8_t command, uint8_t status, const uint8_t *data, uint8_t length)
{
    uint8_t frame[length + 6];

    frame[0] = BUS_HEAD;
    frame[1] = address;
    frame[2] = length + 3;
    frame[3] = status;
    frame[4] = command;
    for (int i = 0; i < length; i++)
        frame[5 + i] = data[i];
    frame[length + 5] = crc8(&frame[2], length + 3);
    ring_write(&can_tx_ring, frame, length + 6);
}

static int canbus(int argc, char **argv)
{
    if (argc > 1) {
        if (strcmp(argv[1], "online") == 0) {
            canbus_send(0x35, 0x0A, 0xFF, NULL, 0);
            log_printf(0, "canbus send online\n");
        } else if (strcmp(argv[1], "set_idle") == 0) {
            memcpy(can_hex, "\xF7\x35\x05\xFF\x04\x01\x01\x85", 8);
            ring_write(&can_tx_ring, can_hex, 8);
        } else if (strcmp(argv[1], "get_sn") == 0) {
            memcpy(can_hex, "\xF7\x35\x03\xFF\x14\x06", 6);
            ring_write(&can_tx_ring, can_hex, 6);
        } else if (strcmp(argv[1], "send") == 0) {
            const char *text = argv[2];
            uint8_t length = strlen(text);

            length = length > 201 ? 100 : length / 2;
            for (uint8_t i = 0; i < length; i++)
                can_hex[i] = (hex_digit(text[i * 2]) << 4) + hex_digit(text[i * 2 + 1]);
            ring_write(&can_tx_ring, can_hex, length);
        }
    } else {
        log_printf(0, "Usage: \n");
        log_printf(0, "canbus <online>  --send online command\n");
        log_printf(0, "canbus <set_idle> --set work idle \n");
        log_printf(0, "canbus <get_sn> --get version&sn \n");
        log_printf(0, "canbus <send> <hex string> --canbus send f7f605ffa1f6f6B9 \n");
    }
    return 0;
}
CONSOLE_COMMAND(canbus, "canbus [online/set_idle/get_sn]");

void canbus_poll(void)
{
    struct can_message message;
    const uint8_t *frame;
    uint8_t length, got, checksum, address, command;

    while (ring_used(&can_tx_ring)) {
        if (!can_mailbox_free())
            break;
        length = ring_read(&can_tx_ring, message.data, 8);
        if (length) {
            message.length = length;
            message.id = ID_OUT;
            can_send(&message);
        }
    }
    if (can_ready == 0)
        return;
    can_ready = 0;
    got = ring_read(&can_rx_ring, can_frames, sizeof(can_frames));
    for (uint8_t i = 0; i < got;) {
        if (can_frames[i] != BUS_HEAD) {
            i++;
            continue;
        }
        length = can_frames[i + 2];
        frame = &can_frames[i];
        if (frame[1] == bus_address() || frame[1] == BUS_ALL_BOXES || frame[1] >= BUS_ALL) {
            if (can_online == 0)
                can_online = 1;
            checksum = crc8(&can_frames[i + 2], length);
            address = can_frames[i + 1];
            command = can_frames[i + 4];
            if (can_frames[i + 2 + length] == checksum)
                box_command(BUS_CAN, address, command, &can_frames[i + 5], length);
            else
                canbus_send(address, command, 2, NULL, 0);
        }
        i += length + 3;
    }
}

void canbus_init(void)
{
    ring_init(&can_rx_ring, can_rx_pool, sizeof(can_rx_pool));
    ring_init(&can_tx_ring, can_tx_pool, sizeof(can_tx_pool));
    can_setup();
    can_callback_set(canbus_rx);
}
