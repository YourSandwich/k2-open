/* cfs0 app: every slot's feeder outputs back to off, and the at8236_test shell command that drives one. */
#include "app_l3up.h"

int slot_outputs_reset(void)
{
    for (int i = 0; i < CFS_SLOTS; i++) {
        feeder_drive_init((int8_t)i);
        feeder_dir_set((int8_t)i, 0);
        feeder_run((int8_t)i, 0);
    }
    return 0;
}

int at8236_test(int argc, char **argv)
{
    int id = 0;
    int speed = 0x80;
    int dir = 0;

    if (argc >= 4) {
        id = atoi(argv[1]);
        speed = atoi(argv[2]);
        dir = atoi(argv[3]);
    }
    rt_kprintf("at8236_test id=%d speed=%d dir=%d\n", id, speed, dir);
    int8_t slot = (int8_t)id;
    feeder_drive_init(slot);
    feeder_dir_set(slot, (uint8_t)dir);
    feeder_run(slot, (uint8_t)speed);
    return 0;
}
