/* cfs0 app: the RFID reader's register access over I2C, checked soft reset, register OR, extended registers and
 * antennas, the ISO 14443-A wake-up, anticollision and select, MIFARE key A authentication, block write and read (one
 * caching the sector authenticated), a slot's output set, saved, applied and restored, and detooth_test. */
#include "app_l3up.h"

#define RFID_I2C_WRITE 0x50
#define RFID_I2C_READ 0x51
#define RFID_REG_MASK 0x3f
#define RFID_REG_COMMAND 0x01
#define RFID_REG_STATUS2 0x08
#define RFID_REG_FIFO_DATA 0x09
#define RFID_REG_FIFO_LEVEL 0x0a
#define RFID_REG_BIT_FRAMING 0x0d
#define RFID_REG_EXT 0x0f
#define RFID_REG_TX_MODE 0x12
#define RFID_REG_RX_MODE 0x13
#define RFID_CMD_IDLE 0x00
#define RFID_CMD_TRANSCEIVE 0x0c
#define RFID_CMD_AUTHENT 0x0e
#define RFID_CMD_SOFT_RESET 0x0f
#define RFID_RESET_DONE 0x20
#define RFID_RESET_MS 2
#define RFID_FIFO_FLUSH 0x80
#define RFID_START_SEND 0x80
#define RFID_SHORT_FRAME 0x87
#define RFID_CRC_ON 0x80
#define RFID_EXT_ADDR_WRITE 0x40
#define RFID_EXT_DATA_WRITE 0xc0
#define RFID_EXT_ADDR_READ 0x80
#define RFID_MF_CRYPTO1_ON 0x08
#define RFID_ERR 0xf4
#define RFID_WAKEUP_MS 1
#define RFID_FRAME_MS 2
#define RFID_CL2_MS 10
#define RFID_CARD_MS 10
#define PICC_WUPA 0x52
#define PICC_SEL_CL1 0x93
#define PICC_SEL_CL2 0x95
#define PICC_ANTICOLL_NVB 0x20
#define PICC_SELECT_NVB 0x70
#define PICC_AUTH_KEY_A 0x60
#define PICC_READ 0x30
#define PICC_WRITE 0xa0
#define PICC_ACK 0x0a
#define REC_ATQA 0
#define REC_UID_CL1 2
#define REC_UID_CL2 6
#define REC_BCC 13
#define REC_SAK 14
#define ATQA_BYTES 2
#define UID_BYTES 4
#define KEY_BYTES 6
#define CARD_BLOCKS 64
#define CARD_BLOCK_BYTES 16
#define SLOT_APPLY_SETTLE_MS 200
#define SLOT_APPLY_HOLD_MS 30
#define SLOT_APPLY_SAVE 0xff
#define SLOT_SAVED_NONE 0xff
#define RFID_REG_TX_CONTROL 0x14
#define RFID_TX1_RF_EN 0x01
#define RFID_TX2_RF_EN 0x02
#define RFID_TX_OFF 0
#define RFID_TX1 1
#define RFID_TX2 2
#define RFID_TX_BOTH 3
#define RFID_ANTENNA_MS 10
#define ATQA_CLASSIC_1K 0x04
#define SELECT_NO_CARD 1
#define SELECT_ANTICOLL 2
#define SELECT_FAILED 3
#define SECTOR_BLOCKS 4

int rfid_reg_set(uint8_t reader, uint8_t reg, uint8_t val)
{
    uint8_t nack;

    rfid_i2c_start(reader);
    rfid_i2c_write_byte(reader, RFID_I2C_WRITE, &nack);
    if (nack) {
        rt_kprintf("SetReg: send RFID_ADDR failed!\n");
        return 1;
    }
    rfid_i2c_write_byte(reader, reg & RFID_REG_MASK, &nack);
    if (nack) {
        rt_kprintf("SetReg: send reg_addr failed!\n");
        return 2;
    }
    rfid_i2c_write_byte(reader, val, &nack);
    if (nack) {
        rt_kprintf("SetReg: send data failed!\n");
        return 3;
    }
    rfid_i2c_stop(reader);
    return 0;
}

int rfid_reg_get(uint8_t reader, uint8_t reg, uint8_t *out)
{
    uint8_t nack;

    rfid_i2c_start(reader);
    rfid_i2c_write_byte(reader, RFID_I2C_WRITE, &nack);
    if (nack) {
        rt_kprintf("GetReg: send RFID_ADDR failed!\n");
        return 1;
    }
    rfid_i2c_write_byte(reader, reg & RFID_REG_MASK, &nack);
    if (nack) {
        rt_kprintf("GetReg: send reg_addr failed!\n");
        return 2;
    }
    rfid_i2c_stop(reader);
    rfid_i2c_start(reader);
    rfid_i2c_write_byte(reader, RFID_I2C_READ, &nack);
    if (nack) {
        rt_kprintf("GetReg:  RFID_ADDR read failed!\n");
        return 3;
    }
    rfid_i2c_read_byte(reader, out, 1);
    rfid_i2c_stop(reader);
    return 0;
}

int slot_output_set(uint8_t slot, uint8_t on, uint8_t save)
{
    feeder_dir_set((int8_t)slot, on != 0);
    feeder_run((int8_t)slot, save);
    if (save)
        g_table_200001ec[slot] = on;
    return 0;
}

void slot_output_apply(uint8_t slot, uint8_t on)
{
    rt_thread_mdelay(SLOT_APPLY_SETTLE_MS);
    slot_output_set(slot, on, SLOT_APPLY_SAVE);
    rt_thread_mdelay(SLOT_APPLY_HOLD_MS);
    feeder_run((int8_t)slot, 0);
}

static void rfid_fifo_open(uint8_t reader, uint8_t tx_mode, uint8_t rx_mode)
{
    rfid_reg_set(reader, RFID_REG_TX_MODE, tx_mode);
    rfid_reg_set(reader, RFID_REG_RX_MODE, rx_mode);
    rfid_reg_set(reader, RFID_REG_COMMAND, RFID_CMD_IDLE);
    rfid_reg_set(reader, RFID_REG_FIFO_LEVEL, RFID_FIFO_FLUSH);
}

static void rfid_fifo_put(uint8_t reader, uint8_t byte)
{
    rfid_reg_set(reader, RFID_REG_FIFO_DATA, byte);
}

static void rfid_run(uint8_t reader, uint8_t command, uint8_t framing)
{
    rfid_reg_set(reader, RFID_REG_COMMAND, command);
    rfid_reg_set(reader, RFID_REG_BIT_FRAMING, framing);
}

uint8_t rfid_reg_read(uint8_t reader, uint8_t reg)
{
    uint8_t value;

    /* a failed read leaves value unset, and stock acts on it as it is (notes/issues/cfs_firmware.md) */
    rfid_reg_get(reader, reg, &value);
    return value;
}

int rfid_reg_bits(uint8_t reader, uint8_t reg, uint8_t mask, int set)
{
    uint8_t value = rfid_reg_read(reader, reg);

    value = (uint8_t)(set ? value | mask : value & ~mask);
    return rfid_reg_set(reader, reg, value);
}

int rfid_soft_reset(uint8_t reader)
{
    rfid_reg_set(reader, RFID_REG_COMMAND, RFID_CMD_SOFT_RESET);
    rt_thread_mdelay(RFID_RESET_MS);
    uint8_t command = rfid_reg_read(reader, RFID_REG_COMMAND);
    if (command == RFID_RESET_DONE)
        return 0;
    rt_kprintf("rfid[%d] softReset failed, reg_data = %x!\n", reader, command);
    return 1;
}

int rfid_ext_reg_set(uint8_t reader, uint8_t addr, uint8_t val)
{
    rfid_reg_set(reader, RFID_REG_EXT, (uint8_t)(addr + RFID_EXT_ADDR_WRITE));
    rfid_reg_set(reader, RFID_REG_EXT, (uint8_t)(val + RFID_EXT_DATA_WRITE));
    return 0;
}

int rfid_ext_reg_get(uint8_t reader, uint8_t addr, uint8_t *out)
{
    rfid_reg_set(reader, RFID_REG_EXT, (uint8_t)(addr + RFID_EXT_ADDR_READ));
    rfid_reg_get(reader, RFID_REG_EXT, out);
    return 0;
}

int rfid_a_wakeup(uint8_t reader, uint8_t antenna)
{
    uint8_t *rec = g_rfid_rec[reader][antenna];

    rfid_fifo_open(reader, 0, 0);
    rfid_fifo_put(reader, PICC_WUPA);
    rfid_run(reader, RFID_CMD_TRANSCEIVE, RFID_SHORT_FRAME);
    rt_thread_mdelay(RFID_WAKEUP_MS);
    if (rfid_reg_read(reader, RFID_REG_FIFO_LEVEL) != ATQA_BYTES)
        return 1;
    for (int i = 0; i < ATQA_BYTES; i++)
        rfid_reg_get(reader, RFID_REG_FIFO_DATA, rec + REC_ATQA + i);
    return 0;
}

static int rfid_a_anticoll(uint8_t reader, uint8_t antenna, uint8_t sel, int32_t wait_ms, int uid_at)
{
    uint8_t *rec = g_rfid_rec[reader][antenna];

    rfid_fifo_open(reader, 0, 0);
    rfid_fifo_put(reader, sel);
    rfid_fifo_put(reader, PICC_ANTICOLL_NVB);
    rfid_run(reader, RFID_CMD_TRANSCEIVE, RFID_START_SEND);
    rt_thread_mdelay(wait_ms);
    if (rfid_reg_read(reader, RFID_REG_FIFO_LEVEL) != UID_BYTES + 1)
        return RFID_ERR;
    for (int i = 0; i < UID_BYTES; i++)
        rfid_reg_get(reader, RFID_REG_FIFO_DATA, rec + uid_at + i);
    rfid_reg_get(reader, RFID_REG_FIFO_DATA, rec + REC_BCC);
    const uint8_t *uid = rec + uid_at;
    return (uid[0] ^ uid[1] ^ uid[2] ^ uid[3]) == rec[REC_BCC] ? 0 : RFID_ERR;
}

int rfid_a_anticoll_cl1(uint8_t reader, uint8_t antenna)
{
    return rfid_a_anticoll(reader, antenna, PICC_SEL_CL1, RFID_FRAME_MS, REC_UID_CL1);
}

int rfid_a_anticoll_cl2(uint8_t reader, uint8_t antenna)
{
    return rfid_a_anticoll(reader, antenna, PICC_SEL_CL2, RFID_CL2_MS, REC_UID_CL2);
}

static int rfid_a_select(uint8_t reader, uint8_t antenna, uint8_t sel, int uid_at)
{
    uint8_t *rec = g_rfid_rec[reader][antenna];

    rfid_fifo_open(reader, RFID_CRC_ON, RFID_CRC_ON);
    rfid_fifo_put(reader, sel);
    rfid_fifo_put(reader, PICC_SELECT_NVB);
    for (int i = 0; i < UID_BYTES; i++)
        rfid_fifo_put(reader, rec[uid_at + i]);
    rfid_fifo_put(reader, rec[REC_BCC]);
    rfid_run(reader, RFID_CMD_TRANSCEIVE, RFID_START_SEND);
    rt_thread_mdelay(RFID_FRAME_MS);
    uint8_t level = rfid_reg_read(reader, RFID_REG_FIFO_LEVEL);
    if (level != 1) {
        rt_kprintf("ReaderA_Select: rfid[%d] reg_data = %x\n", reader, level);
        return RFID_ERR;
    }
    rfid_reg_get(reader, RFID_REG_FIFO_DATA, rec + REC_SAK);
    return 0;
}

int rfid_a_select_cl1(uint8_t reader, uint8_t antenna)
{
    return rfid_a_select(reader, antenna, PICC_SEL_CL1, REC_UID_CL1);
}

int rfid_a_select_cl2(uint8_t reader, uint8_t antenna)
{
    return rfid_a_select(reader, antenna, PICC_SEL_CL2, REC_UID_CL2);
}

int rfid_card_auth(uint8_t reader, uint8_t block, const uint8_t *key, const uint8_t *uid)
{
    if (g_word_200001cc != 0)
        rfid_reg_set(reader, RFID_REG_STATUS2, 0);
    g_word_200001cc = 0;
    rfid_fifo_open(reader, RFID_CRC_ON, RFID_CRC_ON);
    rfid_fifo_put(reader, PICC_AUTH_KEY_A);
    rfid_fifo_put(reader, block);
    for (int i = 0; i < KEY_BYTES; i++)
        rfid_fifo_put(reader, key[i]);
    for (int i = 0; i < UID_BYTES; i++)
        rfid_fifo_put(reader, uid[i]);
    rfid_run(reader, RFID_CMD_AUTHENT, RFID_START_SEND);
    rt_thread_mdelay(RFID_CARD_MS);
    uint8_t status = rfid_reg_read(reader, RFID_REG_STATUS2);
    if (status & RFID_MF_CRYPTO1_ON)
        return 0;
    rt_kprintf("card %d auth block %d failed, reg_data = %x\n", reader, block, status);
    return 1;
}

int rfid_card_write(uint8_t reader, uint8_t block, const uint8_t *data)
{
    if (block >= CARD_BLOCKS || block == 0 || (block & 3) == 3) {
        rt_kprintf("card_write: block num %d is error!\n", block);
        return 2;
    }
    rfid_fifo_open(reader, RFID_CRC_ON, 0);
    rfid_fifo_put(reader, PICC_WRITE);
    rfid_fifo_put(reader, block);
    rfid_run(reader, RFID_CMD_TRANSCEIVE, RFID_START_SEND);
    rt_thread_mdelay(RFID_CARD_MS);
    uint8_t level = rfid_reg_read(reader, RFID_REG_FIFO_LEVEL);
    if (level != 1)
        rt_kprintf("card %d card_write:JREG_FIFOLEVEL reg_data = %d\n", reader, level);
    else if (rfid_reg_read(reader, RFID_REG_FIFO_DATA) != PICC_ACK)
        return 1;
    rfid_reg_set(reader, RFID_REG_FIFO_LEVEL, RFID_FIFO_FLUSH);
    for (uint8_t i = 0; i < CARD_BLOCK_BYTES; i++)
        rfid_fifo_put(reader, data[i]);
    rfid_run(reader, RFID_CMD_TRANSCEIVE, RFID_START_SEND);
    rt_thread_mdelay(RFID_CARD_MS);
    level = rfid_reg_read(reader, RFID_REG_FIFO_LEVEL);
    if (level != 1) {
        rt_kprintf("card %d card_write 2:JREG_FIFOLEVEL reg_data = %d\n", reader, level);
        return 1;
    }
    uint8_t ack = rfid_reg_read(reader, RFID_REG_FIFO_DATA);
    if (ack == PICC_ACK)
        return 0;
    rt_kprintf("card %d card_write 2:JREG_FIFODATA reg_data = %d\n", reader, ack);
    return 1;
}

int rfid_card_read(uint8_t reader, uint8_t block, uint8_t *data)
{
    if (block >= CARD_BLOCKS) {
        rt_kprintf("card_read: block num %d is error!\n", block);
        return 2;
    }
    rfid_fifo_open(reader, RFID_CRC_ON, RFID_CRC_ON);
    rfid_fifo_put(reader, PICC_READ);
    rfid_fifo_put(reader, block);
    rfid_run(reader, RFID_CMD_TRANSCEIVE, RFID_START_SEND);
    rt_thread_mdelay(RFID_CARD_MS);
    uint8_t level = rfid_reg_read(reader, RFID_REG_FIFO_LEVEL);
    if (level != CARD_BLOCK_BYTES) {
        rt_kprintf("card %d card_read: reg_data = %d\n", reader, level);
        return 1;
    }
    for (uint8_t i = 0; i < CARD_BLOCK_BYTES; i++)
        rfid_reg_get(reader, RFID_REG_FIFO_DATA, data + i);
    return 0;
}

/* Stock carries a second, byte-identical copy of rfid_card_read's body (0x0800c8e6). */
int rfid_card_read_2(uint8_t reader, uint8_t block, uint8_t *data)
{
    return rfid_card_read(reader, block, data);
}

int rfid_reset_checked(uint8_t reader)
{
    rfid_i2c_init(reader);
    return rfid_soft_reset(reader) != 0;
}

int rfid_reg_or(uint8_t reader, uint8_t reg, uint8_t mask)
{
    return rfid_reg_set(reader, reg, rfid_reg_read(reader, reg) | mask);
}

int slot_output_restore(uint8_t slot)
{
    feeder_run((int8_t)slot, 0);
    uint8_t saved = g_table_200001ec[slot];
    if (saved != SLOT_SAVED_NONE) {
        slot_output_apply(slot, saved != 1);
        g_table_200001ec[slot] = SLOT_SAVED_NONE;
    }
    return 0;
}

void rfid_antenna_set(uint8_t reader, uint8_t mode)
{
    switch (mode) {
    case RFID_TX_OFF:
        rfid_reg_bits(reader, RFID_REG_TX_CONTROL, RFID_TX1_RF_EN | RFID_TX2_RF_EN, 0);
        break;
    case RFID_TX1:
        rfid_reg_bits(reader, RFID_REG_TX_CONTROL, RFID_TX1_RF_EN, 1);
        rfid_reg_bits(reader, RFID_REG_TX_CONTROL, RFID_TX2_RF_EN, 0);
        break;
    case RFID_TX2:
        rfid_reg_bits(reader, RFID_REG_TX_CONTROL, RFID_TX1_RF_EN, 0);
        rfid_reg_bits(reader, RFID_REG_TX_CONTROL, RFID_TX2_RF_EN, 1);
        break;
    case RFID_TX_BOTH:
        rfid_reg_bits(reader, RFID_REG_TX_CONTROL, RFID_TX1_RF_EN | RFID_TX2_RF_EN, 1);
        break;
    }
    rt_thread_mdelay(RFID_ANTENNA_MS);
}

int rfid_card_select(uint8_t reader, uint8_t antenna)
{
    if (rfid_a_wakeup(reader, antenna) != 0)
        return SELECT_NO_CARD;
    if (rfid_a_anticoll_cl1(reader, antenna) != 0)
        return SELECT_ANTICOLL;
    const uint8_t *rec = g_rfid_rec[reader][antenna];
    if (rec[REC_ATQA] == ATQA_CLASSIC_1K && rec[REC_ATQA + 1] == 0)
        return rfid_a_select_cl1(reader, antenna) != 0 ? SELECT_FAILED : 0;
    if (rfid_a_select_cl1(reader, antenna) != 0)
        return SELECT_FAILED;
    if (rfid_a_anticoll_cl2(reader, antenna) != 0)
        return SELECT_ANTICOLL;
    return rfid_a_select_cl2(reader, antenna) != 0 ? SELECT_FAILED : 0;
}

void detooth_test(int argc, char **argv)
{
    if (argc != 3) {
        rt_kprintf("detooth_test [id] [dir]\n");
        return;
    }
    uint8_t id = (uint8_t)atoi(argv[1]);
    if (id >= CFS_SLOTS) {
        rt_kprintf("id is between 0 to 3\n");
        return;
    }
    uint8_t dir = (uint8_t)atoi(argv[2]);
    if (dir > 1) {
        rt_kprintf("dir illegal\n");
        return;
    }
    slot_output_apply(id, dir);
}

int rfid_block_auth_read(uint8_t reader, const uint8_t *uid, const uint8_t *key, uint8_t block, uint8_t *data)
{
    uint8_t sector = block & (uint8_t)~(SECTOR_BLOCKS - 1);
    if (sector != g_rfid_auth_block && rfid_card_auth(reader, sector, key, uid) == 0)
        g_rfid_auth_block = sector;
    if (rfid_card_read(reader, block, data) != 0) {
        rt_kprintf("card read failed!\n");
        return 1;
    }
    return 0;
}

/* A reader set up from its reset and its card selected; its antennas go off again when none answers. */
int rfid_card_activate(uint8_t reader, uint8_t antenna)
{
    rfid_soft_reset(reader);
    rfid_reader_setup(reader);
    rfid_antenna_set(reader, RFID_TX_BOTH);
    int error = rfid_card_select(reader, antenna);
    if (error) {
        rfid_antenna_set(reader, RFID_TX_OFF);
        return error;
    }
    g_rfid_auth_block = CARD_BLOCKS;
    return 0;
}
