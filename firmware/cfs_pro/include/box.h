/* CFS Pro main board: what the box remembers of itself (src/app/box.c) and its lamps (src/app/ind.c). Names are ours
 * where the image has none. GPLv3. */
#ifndef CFS_PRO_BOX_H
#define CFS_PRO_BOX_H

#include "hal.h"

#define SLOTS 4
#define NO_SLOT 0xFF

enum box_mode { BOX_IDLE, BOX_PRELOAD, BOX_FEED, BOX_MOVE, BOX_ERROR, BOX_UPDATE };

/* What the board has found wrong with itself; command 15 reports it. */
struct box_flags {
    uint8_t at_00[3];
    uint8_t buffer;
    uint8_t reader[2];
    uint8_t sensor[2];
};
extern struct box_flags box_flags;

void box_state_init(void);
uint8_t box_mode_get(void);
void box_mode_set(uint8_t mode);
/* A command came in; the box counts as alone again after a minute without one. */
void box_online_mark(void);
void box_online_wait(uint32_t ms);
uint8_t box_online_get(void);
void box_abort_set(uint8_t on);
uint8_t box_abort_get(void);
void box_fault_set(uint8_t slots, uint8_t code);
uint8_t box_fault_get(uint8_t *codes);
void box_loaded_set(uint8_t slots);
uint8_t box_loaded_get(void);
void box_preload_enable(uint8_t slots, uint8_t on);
uint8_t box_preload_enabled(void);
void box_preload_slot_set(uint8_t slot);
uint8_t box_preload_slot_get(void);
uint8_t box_slot(uint8_t slots);
void box_error_set(uint8_t slot, uint8_t code);
uint8_t box_error_slot(void);
uint8_t box_error_code(void);
void box_feed_slot_set(uint8_t slot);
uint8_t box_feed_slot_get(void);
void box_chip_id(uint8_t *id);
void box_test_set(uint8_t on);
uint8_t box_test_get(void);
void box_power_set(uint8_t mode);
uint8_t box_power_get(void);
void box_preload_wanted_set(uint8_t slots);
uint8_t box_preload_wanted_get(void);
void box_printing_set(uint8_t on);
uint8_t box_printing_get(void);

/* ind.c: colours are RGB565 */
void ind_thread_init(void);

#endif
