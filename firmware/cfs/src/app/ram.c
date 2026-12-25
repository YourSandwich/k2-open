/* cfs0 app: functions.tsv's RAM objects, stock's RW part (to 0x20000bc4) then its zeroed part (cfs0_153.md), in
 * address order, for the board build (the per-function differential pins them to their rows and does not compile this
 * file). GPLv3. */
#include "cfs0.h"
#include "app_l3up.h"

uint8_t g_secure_chip CFS0_RW(g_secure_chip);
struct detooth g_detooth CFS0_RW(g_detooth);
struct control g_control CFS0_RW(g_control);
struct auto_addr_entry g_auto_addr[4] = {
    {.name = "get_uniid", .id = 0xa1, .handler = auto_addr_uid_announce, .data = g_payload_20004364, .size = 0x20,
     .sent = 1, .repeat = 1, .delayed = 1, .delay_max = 1000},
    {.name = "set_addr", .id = 0xa0, .handler = auto_addr_uid_assign, .data = g_payload_20004384, .size = 0x20,
     .sent = 1, .repeat = 3},
    {.name = "online_check", .id = 0xa2, .handler = auto_addr_uid_reply, .sent = 1, .repeat = 1},
    {.name = "get_addr_table", .id = 0xa3, .handler = auto_addr_uid_reply, .sent = 1, .repeat = 1}};
struct wheel g_wheel = {.pins = {0x1d, 0x1f, 0x1e}};
uint8_t g_table_200001ec[4] CFS0_RW(g_table_200001ec);
union conv16 g_conv16 CFS0_RW(g_conv16);
union conv32 g_conv32 CFS0_RW(g_conv32);
struct feeder g_feeder[4] = {{.out.pins = {0x32, 0x33}, .adc_name = "adc1", .adc_channel = 15},
                             {.out.pins = {0x30, 0x31}, .adc_name = "adc1", .adc_channel = 10},
                             {.out.pins = {0x3e, 0x3f}, .adc_name = "adc1", .adc_channel = 1},
                             {.out.pins = {0x3c, 0x3d}, .adc_name = "adc1"}};
struct led_req g_led CFS0_RW(g_led);
struct slot_sel g_slot_sel CFS0_RW(g_slot_sel);
struct aging g_aging CFS0_RW(g_aging);
uint32_t SystemCoreClock = 120000000;
struct list_head g_list = {(struct list_node *)&g_list, (struct list_node *)&g_list};

struct box g_box;
struct cmd_flags g_cmd_flags;
struct engine g_engine;
uint8_t g_payload_20004364[0x20];
uint8_t g_payload_20004384[0x20];
uint8_t g_rfid_rec[2][2][16];
struct fm15_tag g_rfid_readers[4];
struct fila g_fila[4];
struct hub g_hub;
