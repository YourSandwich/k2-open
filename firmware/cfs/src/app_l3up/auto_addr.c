/* cfs0 app: the RS485 auto-addressing: a request kept until its answer is due, at once or after a random wait, and
 * the replies that carry the board's 96-bit unique ID. */
#include "app_l3up.h"

#define UID_BYTES 12
#define UID_REPLY_LEN (2 + UID_BYTES)

static void uid_reply_send(uint8_t addr, uint8_t at_04, int32_t repeat, const uint32_t *uid)
{
    uint8_t frame[REPLY_FRAME_SIZE];
    uint8_t reply[UID_REPLY_LEN];

    reply[0] = 1;
    reply[1] = 0;
    __aeabi_memcpy(reply + 2, uid, UID_BYTES);
    reply_frame_build(frame, addr, at_04, reply, UID_REPLY_LEN);
    for (int32_t i = 0; i < repeat; i++)
        frame_write(g_rs485_device, frame);
}

void auto_addr_uid_announce(const struct auto_addr_entry *cmd, uint8_t *addr)
{
    uint8_t at_04 = (uint8_t)cmd->id;
    int32_t repeat = cmd->repeat;
    const uint8_t *payload = cmd->data;
    uint32_t uid[3];

    g_cmd_flags.at_01 = 1;
    if (payload == NULL)
        return;
    uint8_t first = payload[0];
    uint8_t second = payload[1];
    if (*addr != 0xfe || first > 0xfe || second < 0xfe)
        return;
    device_uid_get(uid);
    uid_reply_send(*addr, at_04, repeat, uid);
}

void auto_addr_uid_assign(const struct auto_addr_entry *cmd, uint8_t *addr)
{
    uint32_t uid[3];

    device_uid_get(uid);
    const uint8_t *payload = cmd->data;
    uint8_t at_04 = (uint8_t)cmd->id;
    int32_t repeat = cmd->repeat;
    if (payload == NULL)
        return;
    uint8_t assigned = payload[0];
    if (memcmp(payload + 1, uid, UID_BYTES) != 0)
        return;
    *addr = assigned;
    uid_reply_send(*addr, at_04, repeat, uid);
}

void auto_addr_uid_reply(const struct auto_addr_entry *cmd, uint8_t *addr)
{
    uint32_t uid[3];

    device_uid_get(uid);
    uint8_t at_04 = (uint8_t)cmd->id;
    int32_t repeat = cmd->repeat;
    g_cmd_flags.at_01 = 1;
    uid_reply_send(*addr, at_04, repeat, uid);
}

/* An addressing frame, its head first: its data go to the entry of its command, which then answers. */
void auto_addr_reply_take(const uint8_t *frame)
{
    for (int i = 0; i < AUTO_ADDR_ENTRIES; i++) {
        struct auto_addr_entry *e = &g_auto_addr[i];
        if (e->id != frame[4])
            continue;
        if (!e->sent)
            return;
        e->sent = 0;
        if (!e->data)
            return;
        int32_t n = frame[2] - 3;
        __aeabi_memcpy(e->data, frame + 5, (size_t)(e->size < n ? e->size : n));
        return;
    }
}

static void answer(struct auto_addr_entry *e, uint8_t *addr)
{
    e->handler(e, addr);
    e->sent = 1;
}

int auto_addr_poll(uint8_t *addr)
{
    for (int i = 0; i < AUTO_ADDR_ENTRIES; i++) {
        struct auto_addr_entry *e = &g_auto_addr[i];
        if (e->sent)
            continue;
        if (!e->delayed) {
            answer(e, addr);
        } else if (e->state == 0) {
            e->start_tick = rt_tick_get_millisecond();
            srand(rt_tick_get());
            e->delay = (uint32_t)rand() % (e->delay_max - e->delay_min + 1) + e->delay_min;
            e->state++;
        } else if (e->state == 1 && rt_tick_get_millisecond() - e->start_tick > e->delay) {
            e->state = 0;
            answer(e, addr);
        }
    }
    return 0;
}
