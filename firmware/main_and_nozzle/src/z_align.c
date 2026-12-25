// Z-axis alignment and fine tuning of the K2 Plus klipper MCU images, rebuilt from the closed src/z_align.o of
// CrealityOfficial/K2_Series_Klipper (notes/protocol/nozzle_firmware.md, "The closed parts"); every name, type and
// constant is the object's own, from its DWARF, and the statements follow its LTO bytecode.
#include "autoconf.h" // CONFIG_*
#include "basecmd.h" // oid_alloc
#include "board/gpio.h" // gpio_out_write
#include "board/irq.h" // irq_disable
#include "board/misc.h" // timer_read_time
#include "command.h" // DECL_COMMAND
#include "sched.h" // struct timer

#define USR_EXTRAS_Z_ALIGN_ALIGN_CNT (2)
#define USR_EXTRAS_Z_ALIGN_HEARTBEAT_PERIOD_US (500000)
#define USR_EXTRAS_Z_ALIGN_STEPPER_NUM (4)
#define USR_EXTRAS_Z_ALIGN_MOVE_UP (USR_EXTRAS_Z_ALIGN_MOVE)
#define USR_EXTRAS_Z_ALIGN_MOVE_DOWN (0)
#define USR_EXTRAS_Z_ALIGN_OPERATION_ALIGNING (USR_EXTRAS_Z_ALIGN_OPERATION)
#define USR_EXTRAS_Z_ALIGN_OPERATION_VERIFYING (0)
#define USR_EXTRAS_Z_ALIGN_SAFE_DIST (2000)

enum {
    USR_EXTRAS_Z_ALIGN_START = 1 << 0,
    USR_EXTRAS_Z_ALIGN_MOVE = 1 << 1,
    USR_EXTRAS_Z_ALIGN_OPERATION = 1 << 2,
    USR_EXTRAS_FINE_TUNING_START = 1 << 3,
};

struct stepper {
    uint32_t position;
    struct gpio_out stepper;
    struct gpio_out dir;
    struct gpio_in endstop;
    uint8_t dirUp;
    uint8_t dirDef;
    uint8_t endstopUntrig;
    uint8_t filterCnt;
};

struct z_align {
    struct timer time;
    struct stepper stepperCfg[USR_EXTRAS_Z_ALIGN_STEPPER_NUM];
    uint32_t stepperPeriod;
    uint32_t stepperQuickPeriod;
    uint32_t stepperSlowPeriod;
    uint32_t risingDist;
    uint32_t safeDist;
    uint32_t endstopSta;
    uint32_t stepperNum;
    uint32_t heartBeatTime;
    int32_t deltaError[USR_EXTRAS_Z_ALIGN_STEPPER_NUM];
    uint16_t operation;
    uint8_t enable;
    uint8_t flag;
    uint8_t filterCnt;
    uint8_t alignCnt;
};

static struct task_wake z_align_wake;
static struct task_wake finetuning_wake;

static uint_fast8_t
z_align_event(struct timer *t)
{
    uint_fast8_t ret = SF_DONE;
    struct z_align *za = container_of(t, struct z_align, time);

    za->time.waketime += za->stepperPeriod;
    if (za->operation & USR_EXTRAS_Z_ALIGN_START) {
        sched_wake_task(&z_align_wake);
        ret = SF_RESCHEDULE;
    } else if (za->operation & USR_EXTRAS_FINE_TUNING_START) {
        sched_wake_task(&finetuning_wake);
        ret = SF_RESCHEDULE;
    } else {
        ret = SF_DONE;
    }
    return ret;
}

void
command_z_align_config(uint32_t *args)
{
    uint8_t oid = args[0];
    struct z_align *za = NULL;

    za = oid_alloc(oid, command_z_align_config, sizeof(*za));
    za->time.func = z_align_event;
    za->stepperNum = 0;
    za->operation = 0;
    za->stepperPeriod = 0;
    za->stepperQuickPeriod = 0;
    za->stepperSlowPeriod = 0;
    za->risingDist = 0;
    za->safeDist = 0;
    za->endstopSta = 0;
    za->flag = 0;
    za->enable = 0;
    za->filterCnt = 0;
    return;
}
DECL_COMMAND(command_z_align_config, "config_z_align oid=%c");

void
command_z_align_add(uint32_t *args)
{
    uint8_t oid = args[0];
    struct z_align *za = NULL;

    za = oid_lookup(oid, command_z_align_config);
    if (args[1] >= USR_EXTRAS_Z_ALIGN_STEPPER_NUM)
        shutdown("The stepper number is more than USR_EXTRAS_Z_ALIGN_STEPPER_NUM");
    za->stepperNum++;
    za->stepperCfg[args[1]].stepper = gpio_out_setup(args[2], 0);
    za->stepperCfg[args[1]].dirDef = gpio_out_read(args[3]);
    za->stepperCfg[args[1]].dir = gpio_out_setup(args[3], za->stepperCfg[args[1]].dirDef);
    za->stepperCfg[args[1]].dirUp = args[4];
    za->stepperCfg[args[1]].endstop = gpio_in_setup(args[5], args[6]);
    za->stepperCfg[args[1]].endstopUntrig = args[6];
    za->stepperCfg[args[1]].position = 0;
    za->operation = 0;
    za->stepperPeriod = 0;
    za->risingDist = 0;
    za->safeDist = 0;
    za->endstopSta = 0;
    za->filterCnt = 0;
    return;
}
DECL_COMMAND(command_z_align_add, "config_z_align_add oid=%c z_indx=%c zs_pin=%c zd_pin=%c zd_up=%c"
             " zes_pin=%c zes_untrig=%c");

void
command_z_align_force_stop(uint32_t *args)
{
    uint8_t oid = args[0];
    uint8_t i = 0;
    struct z_align *za = oid_lookup(oid, command_z_align_config);

    for (i = 0; i < za->stepperNum; i++)
        gpio_out_write(za->stepperCfg[i].dir, za->stepperCfg[i].dirDef);
    za->operation = 0;
    za->stepperPeriod = 0;
    za->risingDist = 0;
    za->safeDist = 0;
    za->endstopSta = 0;
    za->filterCnt = 0;
    sched_del_timer(&za->time);
    return;
}
DECL_COMMAND(command_z_align_force_stop, "z_align_force_stop oid=%c");

void
command_query_z_align(uint32_t *args)
{
    uint8_t oid = args[0];
    uint8_t i = 0;
    uint8_t tmp = 0;
    struct z_align *za = oid_lookup(oid, command_z_align_config);

    sched_del_timer(&za->time);
    if (args[2] == 0 || args[3] == 0 || args[4] == 0)
        shutdown("query_z_align speed and distance are invalid");
    za->enable = args[1];
    za->stepperQuickPeriod = args[2];
    za->stepperSlowPeriod = args[3];
    za->operation &= ~USR_EXTRAS_FINE_TUNING_START;
    if (za->enable == 1) {
        za->risingDist = args[4];
        za->filterCnt = args[5];
        za->safeDist = args[6];
        za->endstopSta = 0;
        za->operation |= USR_EXTRAS_Z_ALIGN_START;
        for (i = 0; i < za->stepperNum; i++)
            tmp |= (za->stepperCfg[i].endstopUntrig != gpio_in_read(za->stepperCfg[i].endstop));
        if (tmp) {
            za->operation |= USR_EXTRAS_Z_ALIGN_MOVE_UP | USR_EXTRAS_Z_ALIGN_OPERATION_ALIGNING;
            for (i = 0; i < za->stepperNum; i++) {
                za->stepperCfg[i].dirDef = gpio_out_read(za->stepperCfg[i].dir.pin);
                gpio_out_write(za->stepperCfg[i].dir, za->stepperCfg[i].dirUp);
                za->stepperCfg[i].position = 0;
                za->stepperCfg[i].filterCnt = 0;
            }
            za->stepperPeriod = za->stepperSlowPeriod;
        } else {
            za->operation |= USR_EXTRAS_Z_ALIGN_MOVE_DOWN | USR_EXTRAS_Z_ALIGN_OPERATION_ALIGNING;
            for (i = 0; i < za->stepperNum; i++) {
                za->stepperCfg[i].dirDef = gpio_out_read(za->stepperCfg[i].dir.pin);
                gpio_out_write(za->stepperCfg[i].dir, !za->stepperCfg[i].dirUp);
                za->stepperCfg[i].position = 0;
                za->stepperCfg[i].filterCnt = 0;
            }
            za->stepperPeriod = za->stepperQuickPeriod;
        }
        irq_disable();
        za->flag = 0;
        za->alignCnt = 0;
        za->time.waketime = timer_read_time() + za->stepperPeriod;
        za->heartBeatTime = za->time.waketime + timer_from_us(USR_EXTRAS_Z_ALIGN_HEARTBEAT_PERIOD_US);
        sched_add_timer(&za->time);
        irq_enable();
    } else {
        za->operation = 0;
    }
    sendf("z_align_status oid=%c flag=%i deltaError1=%i", oid, za->flag, za->deltaError[1]);
    return;
}
DECL_COMMAND(command_query_z_align, "query_z_align oid=%c enable=%c quickSpeed=%u slowSpeed=%u"
             " risingDist=%u filterCnt=%c safeDist=%u");

void
z_align_task(void)
{
    uint8_t oid = 0;
    uint32_t i = 0;
    uint32_t flag = 0;
    uint32_t curTime = 0;
    struct z_align *za;
    uint32_t max = 0;
    uint32_t min = 0xFFFFFFFF;

    if (!sched_check_wake(&z_align_wake))
        return;
    foreach_oid(oid, za, command_z_align_config) {
        if (za->operation & USR_EXTRAS_Z_ALIGN_MOVE) {
            flag = 0;
            for (i = 0; i < za->stepperNum; i++) {
                gpio_out_toggle(za->stepperCfg[i].stepper);
                za->stepperCfg[i].position++;
                if (za->stepperCfg[i].position < za->risingDist)
                    flag = 1;
            }
            if (flag == 0) {
                for (i = 0; i < za->stepperNum; i++) {
                    if (gpio_in_read(za->stepperCfg[i].endstop) != za->stepperCfg[i].endstopUntrig) {
                        za->flag = 2;
                        for (i = 0; i < za->stepperNum; i++)
                            gpio_out_write(za->stepperCfg[i].dir, za->stepperCfg[i].dirDef);
                        za->operation = 0;
                        sched_del_timer(&za->time);
                        break;
                    }
                }
                za->operation &= (uint8_t)~USR_EXTRAS_Z_ALIGN_MOVE;
                za->operation |= USR_EXTRAS_Z_ALIGN_MOVE_DOWN;
            }
            if ((za->operation & USR_EXTRAS_Z_ALIGN_MOVE) == USR_EXTRAS_Z_ALIGN_MOVE_DOWN) {
                for (i = 0; i < za->stepperNum; i++) {
                    gpio_out_write(za->stepperCfg[i].dir, !za->stepperCfg[i].dirUp);
                    za->endstopSta = 0;
                    za->stepperCfg[i].filterCnt = 0;
                    za->stepperCfg[i].position = 0;
                }
            }
        } else {
            for (i = 0; i < za->stepperNum; i++) {
                if (gpio_in_read(za->stepperCfg[i].endstop) == za->stepperCfg[i].endstopUntrig) {
                    gpio_out_toggle(za->stepperCfg[i].stepper);
                    za->stepperCfg[i].position++;
                    za->endstopSta &= ~(1 << i);
                    za->stepperCfg[i].filterCnt = 0;
                } else {
                    za->stepperCfg[i].filterCnt++;
                    if (za->stepperCfg[i].filterCnt >= za->filterCnt)
                        za->endstopSta |= (1 << i);
                }
                if (za->stepperCfg[i].position > max)
                    max = za->stepperCfg[i].position;
                if (za->stepperCfg[i].position < min)
                    min = za->stepperCfg[i].position;
            }
            if (za->safeDist < (max - min)) {
                for (i = 0; i < za->stepperNum; i++)
                    gpio_out_write(za->stepperCfg[i].dir, za->stepperCfg[i].dirDef);
                za->operation = 0;
                za->flag = 2;
                sched_del_timer(&za->time);
            }
            if (za->endstopSta == ((1 << za->stepperNum) - 1) && za->flag != 2) {
                za->stepperPeriod = za->stepperSlowPeriod;
                if (za->operation & USR_EXTRAS_Z_ALIGN_OPERATION) {
                    za->operation &= (uint8_t)~USR_EXTRAS_Z_ALIGN_OPERATION;
                    za->operation |= USR_EXTRAS_Z_ALIGN_OPERATION_VERIFYING;
                    za->operation &= (uint8_t)~USR_EXTRAS_Z_ALIGN_MOVE;
                    za->operation |= USR_EXTRAS_Z_ALIGN_MOVE_UP;
                    for (i = 0; i < za->stepperNum; i++) {
                        gpio_out_write(za->stepperCfg[i].dir, za->stepperCfg[i].dirUp);
                        za->endstopSta = 0;
                        za->stepperCfg[i].position = 0;
                        za->deltaError[i] = za->stepperCfg[i].position - za->stepperCfg[0].position;
                        za->stepperCfg[i].filterCnt = 0;
                    }
                } else {
                    for (i = 1; i < za->stepperNum; i++) {
                        za->deltaError[i] = za->stepperCfg[i].position - za->stepperCfg[0].position;
                        za->stepperCfg[i].filterCnt = 0;
                    }
                    za->alignCnt++;
                    if (za->alignCnt == USR_EXTRAS_Z_ALIGN_ALIGN_CNT) {
                        for (i = 0; i < za->stepperNum; i++)
                            gpio_out_write(za->stepperCfg[i].dir, za->stepperCfg[i].dirDef);
                        za->operation = 0;
                        za->flag = 1;
                        sched_del_timer(&za->time);
                    } else {
                        za->operation &= (uint8_t)~USR_EXTRAS_Z_ALIGN_MOVE;
                        za->operation &= (uint8_t)~USR_EXTRAS_Z_ALIGN_OPERATION;
                        za->operation |= USR_EXTRAS_Z_ALIGN_MOVE_UP | USR_EXTRAS_Z_ALIGN_OPERATION_ALIGNING;
                        for (i = 0; i < za->stepperNum; i++) {
                            gpio_out_write(za->stepperCfg[i].dir, za->stepperCfg[i].dirUp);
                            za->stepperCfg[i].position = 0;
                            za->stepperCfg[i].filterCnt = 0;
                        }
                        za->endstopSta = 0;
                    }
                }
            }
        }
        curTime = timer_read_time();
        if (timer_is_before(za->heartBeatTime, curTime) || za->flag) {
            za->heartBeatTime = curTime + timer_from_us(USR_EXTRAS_Z_ALIGN_HEARTBEAT_PERIOD_US);
            sendf("z_align_status oid=%c flag=%i deltaError1=%i", oid, za->flag, za->deltaError[1]);
            za->flag = 0;
        }
    }
    return;
}
DECL_TASK(z_align_task);

void
command_query_finetuning(uint32_t *args)
{
    uint8_t oid = args[0];
    uint8_t i = 0;
    uint8_t tmp = 0;
    uint32_t position = 0;
    struct z_align *za = oid_lookup(oid, command_z_align_config);

    sched_del_timer(&za->time);
    if (args[2] == 0 || args[3] == 0 || args[4] == 0)
        shutdown("query_finetuning speed and distance are invalid");
    za->enable = args[1];
    za->stepperSlowPeriod = args[2];
    za->operation &= ~USR_EXTRAS_Z_ALIGN_START;
    if (za->enable == 1) {
        za->risingDist = args[3];
        za->filterCnt = args[4];
        za->operation |= USR_EXTRAS_FINE_TUNING_START;
        for (i = 0; i < za->stepperNum; i++)
            tmp |= (za->stepperCfg[i].endstopUntrig != gpio_in_read(za->stepperCfg[i].endstop));
        if (tmp) {
            position = 0;
            za->flag = 1;
        } else {
            for (i = 0; i < za->stepperNum; i++) {
                za->stepperCfg[i].dirDef = gpio_out_read(za->stepperCfg[i].dir.pin);
                gpio_out_write(za->stepperCfg[i].dir, !za->stepperCfg[i].dirUp);
                za->stepperCfg[i].position = 0;
            }
            za->stepperPeriod = za->stepperSlowPeriod;
            za->flag = 0;
            irq_disable();
            za->alignCnt = 0;
            za->time.waketime = timer_read_time() + za->stepperPeriod;
            za->heartBeatTime = za->time.waketime + timer_from_us(USR_EXTRAS_Z_ALIGN_HEARTBEAT_PERIOD_US);
            sched_add_timer(&za->time);
            irq_enable();
        }
    } else {
        za->flag = 0;
        za->operation = 0;
    }
    sendf("finetuning_status oid=%c flag=%i steps=%u", oid, za->flag, position);
    return;
}
DECL_COMMAND(command_query_finetuning, "query_finetuning oid=%c enable=%c speed=%u maxDist=%u"
             " filterCnt=%c");

void
finetuning_task(void)
{
    uint8_t oid = 0;
    uint32_t i = 0;
    uint32_t curTime = 0;
    uint32_t position = 0;
    struct z_align *za;

    if (!sched_check_wake(&finetuning_wake))
        return;
    foreach_oid(oid, za, command_z_align_config) {
        for (i = 0; i < za->stepperNum; i++) {
            if (za->stepperCfg[i].position < za->risingDist) {
                if (gpio_in_read(za->stepperCfg[i].endstop) == za->stepperCfg[i].endstopUntrig) {
                    gpio_out_toggle(za->stepperCfg[i].stepper);
                    za->stepperCfg[i].position++;
                    za->stepperCfg[i].filterCnt = 0;
                } else {
                    za->stepperCfg[i].filterCnt++;
                    if (za->stepperCfg[i].filterCnt >= za->filterCnt) {
                        position = za->stepperCfg[i].position;
                        za->flag = 1;
                    }
                }
            } else {
                za->flag = 2;
            }
            if (za->flag) {
                for (i = 0; i < za->stepperNum; i++)
                    gpio_out_write(za->stepperCfg[i].dir, za->stepperCfg[i].dirDef);
                za->operation = 0;
                sched_del_timer(&za->time);
            }
        }
        curTime = timer_read_time();
        if (timer_is_before(za->heartBeatTime, curTime) || za->flag) {
            za->heartBeatTime = curTime + timer_from_us(USR_EXTRAS_Z_ALIGN_HEARTBEAT_PERIOD_US);
            sendf("finetuning_status oid=%c flag=%i steps=%u", oid, za->flag, position);
            za->flag = 0;
        }
    }
    return;
}
DECL_TASK(finetuning_task);

void
z_align_shutdown(void)
{
    uint8_t oid;
    struct z_align *za;

    foreach_oid(oid, za, command_z_align_config) {
        za->operation = 0;
        za->stepperNum = 0;
        // Stock has a statement here that leaves no code (an empty one, or a store a later line overwrites); its
        // object keeps only the statement's mark, which this empty statement reproduces.
        ;
        za->stepperPeriod = 0;
        za->risingDist = 0;
        za->endstopSta = 0;
        za->flag = 0;
        za->enable = 0;
        za->filterCnt = 0;
        sched_del_timer(&za->time);
    }
    return;
}
DECL_SHUTDOWN(z_align_shutdown);
