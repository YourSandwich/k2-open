/* CFS main board reference: the FM15L013 driver's RAM objects, for the board build (the per-function differential
 * pins them to their rows' addresses and does not compile this file). fm15_reader_cfg comes per build from
 * gen_des_fm15_data.py; fm15_i2c_lock needs RT-Thread's struct rt_mutex (include/rtdef.h:1004). GPLv3. */
#include "cfs0.h"
#include "des_fm15.h"

uint8_t fm15_session_ok CFS0_RW(fm15_session_ok);
uint8_t fm15_inited CFS0_RW(fm15_inited);
uint16_t fm15_plain_len CFS0_RW(fm15_plain_len);
uint16_t fm15_rx_len CFS0_RW(fm15_rx_len);
uint32_t fm15_seed CFS0_RW(fm15_seed);
rt_base_t fm15_pins[2] = {26, 27};
uint8_t fm15_plain[64];
uint8_t fm15_tx[261];
uint8_t fm15_rx[64];
uint8_t fm15_key[16];
