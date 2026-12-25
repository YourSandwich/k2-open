/* CFS Pro main board: drying, 0x0800cc74-0x0800dc5b of cfs6_236. A thread reads both chambers' sensors every 2 s and
 * runs heater, fans and faults for each; the bus and the console command `dry` set what it should do. GPLv3. */
#include "app.h"
#include <stdio.h>

#define TEMP_UNKNOWN (-1280)
#define MINUTES_MAX 5760
#define HEAT_UP_MINUTES 30
#define FAN_RUN_ON_S 60
#define CASE_FAN_RUN_ON_S 300

enum dry_state { STATE_IDLE, STATE_HEAT_UP, STATE_NEAR, STATE_HOLD };
enum dry_fault {
    FAULT_HEATER = 0x01,
    FAULT_FAN = 0x02,
    FAULT_NTC = 0x04,
    FAULT_SENSOR = 0x08,
    FAULT_OUTLET = 0x10,
    FAULT_NO_RISE = 0x20
};

struct dry_chamber {
    rt_tick_t minute_start;
    uint16_t humidity;
    int16_t temp;
    int16_t at_08;
    int16_t outlet_start;
    uint16_t target_humidity;
    int16_t target_temp;
    uint16_t minutes;
    uint16_t minutes_done;
    uint16_t minutes_heating;
    uint16_t fan_run_on;
    uint8_t mode;
    uint8_t set_temp;
    uint8_t set_humidity;
    uint8_t state;
    uint8_t shown_temp;
    uint8_t faults;
    uint8_t fan_power;
    uint8_t heater_power;
    uint8_t sensor_errors;
    uint8_t fan_errors;
    uint8_t back_fan;
    uint8_t reached;
    uint8_t rise_seen;
};

struct pid {
    float kp;
    float ki;
    float kd;
    int16_t sum_max;
    int16_t sum;
    int16_t last;
};

struct dry_message {
    uint32_t type;
    uint8_t mode;
    uint8_t ch;
    uint8_t temp;
    uint8_t humidity;
    uint16_t minutes;
    uint32_t unused;
};

#define SIDE(ch) ((ch) == 0 ? 'L' : 'R')

static struct dry_chamber dry_chambers[HEAT_CHAMBERS];
static uint32_t fan_case_run_on;
static struct rt_messagequeue heat_mq;
static struct rt_thread heat_thread;
static uint8_t heat_thread_stack[2048];
static uint8_t mq_pool[256];
static struct pid pids[HEAT_CHAMBERS];
static rt_tick_t poll_tick;
static uint8_t polling;
static rt_tick_t right_tick;
static rt_tick_t round_tick;

void dry_heaters_off(void)
{
    for (uint8_t i = 0; i < HEAT_CHAMBERS; i++) {
        heat_ptc_stop(i);
        dry_chambers[i].heater_power = 0;
    }
}

/* The screen's heating sign is dark, orange or, from 60 degrees on, red; its water sign is orange while dehumidifying.
 */
void dry_show(void)
{
    uint8_t level = 0;
    uint8_t drying = 0;

    for (uint8_t i = 0; i < HEAT_CHAMBERS; i++) {
        if (dry_chambers[i].mode == DRY_OFF)
            continue;
        if (dry_chambers[i].mode == DRY_HEAT) {
            if (dry_chambers[i].shown_temp >= 60)
                level = 2;
            else if (level < 1)
                level = 1;
        } else {
            drying = 1;
        }
    }
    screen_lamps(level, drying);
}

/* Counts failed readings of a chamber's sensor; the fourth in a row is a fault. */
uint8_t dry_sensor_error(uint8_t ch, uint8_t error)
{
    if (ch == 2)
        return 0;
    if (error == 0) {
        dry_chambers[ch].sensor_errors = 0;
        dry_chambers[ch].faults &= ~FAULT_SENSOR;
        return 0;
    }
    if (dry_chambers[ch].sensor_errors > 2) {
        dry_chambers[ch].faults |= FAULT_SENSOR;
        box_flags.sensor[ch] = 1;
        return error;
    }
    dry_chambers[ch].sensor_errors++;
    return 0;
}

static void heat_thread_entry(void *arg);

void api_heat_thread_init(void)
{
    rt_mq_init(&heat_mq, "heat_mq", mq_pool, sizeof(struct dry_message), sizeof(mq_pool), RT_IPC_FLAG_FIFO);
    rt_thread_init(&heat_thread, "heat", heat_thread_entry, RT_NULL, heat_thread_stack, sizeof(heat_thread_stack), 6,
                   10);
    rt_thread_startup(&heat_thread);
}

void dry_stop(uint8_t ch)
{
    if (ch >= HEAT_CHAMBERS)
        return;
    rt_enter_critical();
    dry_chambers[ch].mode = DRY_OFF;
    dry_chambers[ch].state = STATE_IDLE;
    dry_chambers[ch].heater_power = 0;
    dry_chambers[ch].rise_seen = 0;
    dry_chambers[ch].fan_run_on = FAN_RUN_ON_S;
    rt_exit_critical();
    heat_ptc_stop(ch);
    heat_dry_stop(ch);
    screen_lamps(0, 0);
}

static void dry_minutes_show(uint8_t ch)
{
    if (dry_chambers[ch].mode == DRY_HEAT)
        screen_minutes(ch, dry_chambers[ch].minutes - dry_chambers[ch].minutes_done);
    else if (dry_chambers[ch].mode == DRY_DEHUMIDIFY)
        screen_minutes(ch, dry_chambers[ch].minutes_done);
}

void dry_set(uint8_t ch, uint8_t mode, uint8_t temp, uint8_t humidity, uint16_t minutes)
{
    static const uint8_t fan_powers[HEAT_CHAMBERS] = {100, 100};

    if (ch >= HEAT_CHAMBERS)
        return;
    rt_enter_critical();
    if (mode != DRY_CHANGE)
        dry_chambers[ch].mode = mode;
    if (mode != DRY_OFF) {
        temp = temp > 85 ? 85 : temp;
        temp = temp < 30 ? 30 : temp;
        dry_chambers[ch].state = STATE_HEAT_UP;
        dry_chambers[ch].heater_power = 0;
        dry_chambers[ch].set_temp = temp;
        dry_chambers[ch].set_humidity = humidity;
        dry_chambers[ch].fan_power = fan_powers[ch];
        dry_chambers[ch].target_temp = temp * 10;
        uint16_t tenths;
        if (humidity >= 20 && humidity <= 60)
            tenths = humidity * 10;
        else
            tenths = 350;
        dry_chambers[ch].target_humidity = tenths;
        if (mode == DRY_CHANGE) {
            if (dry_chambers[ch].minutes == 0)
                dry_chambers[ch].minutes = 1;
            if (dry_chambers[ch].minutes_done >= dry_chambers[ch].minutes)
                dry_chambers[ch].minutes_done = dry_chambers[ch].minutes - 1;
        } else {
            if (minutes >= MINUTES_MAX)
                minutes = MINUTES_MAX;
            if (mode == DRY_DEHUMIDIFY) {
                if (minutes < 10 || minutes > MINUTES_MAX)
                    minutes = 60;
                dry_chambers[ch].minutes = minutes;
                dry_chambers[ch].minutes_done = 0;
                dry_chambers[ch].rise_seen = 0;
            } else {
                dry_chambers[ch].minutes = minutes;
                dry_chambers[ch].minutes_done = 0;
                dry_chambers[ch].rise_seen = 0;
            }
        }
        dry_chambers[ch].minutes_heating = 0;
        dry_chambers[ch].minute_start = rt_tick_get();
        dry_chambers[ch].outlet_start = TEMP_UNKNOWN;
        dry_chambers[ch].fan_errors = 0;
        dry_chambers[ch].reached = 0;
    } else {
        dry_chambers[ch].state = STATE_IDLE;
        dry_chambers[ch].heater_power = 0;
        dry_chambers[ch].faults = 0;
        dry_chambers[ch].fan_run_on = FAN_RUN_ON_S;
    }
    rt_exit_critical();
    if (dry_chambers[ch].state != STATE_IDLE) {
        heat_fan_start(ch, dry_chambers[ch].fan_power);
        dry_show();
        if (dry_chambers[ch].mode == DRY_HEAT)
            screen_minutes(ch, dry_chambers[ch].minutes - dry_chambers[ch].minutes_done);
        else if (dry_chambers[ch].mode == DRY_DEHUMIDIFY)
            screen_minutes(ch, dry_chambers[ch].minutes_done);
    } else {
        heat_ptc_stop(ch);
        heat_dry_stop(ch);
        dry_show();
    }
}

static int dry(int argc, char **argv)
{
    if (argc > 1) {
        if (strcmp(argv[1], "start") == 0) {
            uint8_t ch = atoi(argv[2]);
            int temp = atoi(argv[3]);
            int minutes = atoi(argv[4]);

            if (ch < HEAT_CHAMBERS && minutes > 0 && minutes <= MINUTES_MAX) {
                uint8_t degrees = temp;

                degrees = degrees > 85 ? 85 : degrees;
                degrees = degrees < 35 ? 35 : degrees;
                log_printf(0, "CH[%d] temp=%d, minute=%d start\n", ch, degrees, minutes);
                dry_set(ch, DRY_HEAT, degrees, 20, minutes);
            }
        } else if (strcmp(argv[1], "stop") == 0) {
            uint8_t ch = atoi(argv[2]);

            if (ch < HEAT_CHAMBERS) {
                log_printf(0, "CH[%d] stop\n", ch);
                dry_stop(ch);
            }
        } else if (strcmp(argv[1], "fan") == 0) {
            uint8_t count = atoi(argv[2]);

            while (count--) {
                for (uint8_t i = 0; i < HEAT_CHAMBERS; i++) {
                    log_printf(0, "CH[%d] dry fan run\n", i);
                    heat_dry_start(i);
                    rt_thread_mdelay(500);
                    heat_dry_stop(i);
                    rt_thread_mdelay(500);
                }
            }
        } else if (strcmp(argv[1], "fan_dry") == 0) {
            for (uint8_t i = 0; i < HEAT_CHAMBERS; i++) {
                log_printf(0, "CH[%d] dry fan run\n", i);
                if (strcmp(argv[2], "on") == 0) {
                    heat_dry_start(i);
                    dry_chambers[i].back_fan = 1;
                } else {
                    heat_dry_stop(i);
                    dry_chambers[i].back_fan = 0;
                }
            }
        }
    } else {
        log_printf(0, "Usage: \n");
        log_printf(0, "dry <start> <ch> <temperature> <minute>\n");
        log_printf(0, "dry <stop> <ch>\n");
        log_printf(0, "dry <fan> <cnt>\n");
        log_printf(0, "dry <fan_dry> <on/off>\n");
    }
    return 0;
}
CONSOLE_COMMAND(dry, "dry [start/stop] [ch] [temp] [minute]");

int api_dry_send(uint8_t ch, uint8_t mode, uint8_t temp, uint8_t humidity, uint16_t minutes)
{
    struct dry_message message = {0};

    message.type = 0;
    message.mode = mode;
    message.ch = ch;
    message.temp = temp;
    message.humidity = humidity;
    message.minutes = minutes;
    return rt_mq_send_wait(&heat_mq, &message, sizeof(message), 0);
}

void dry_heater_set(uint8_t ch, uint8_t power)
{
    rt_enter_critical();
    heat_ptc_start(ch, power);
    rt_exit_critical();
}

static void dry_heater_change(uint8_t ch, uint8_t power)
{
    if (dry_chambers[ch].heater_power != power) {
        dry_chambers[ch].heater_power = power;
        dry_heater_set(ch, power);
    }
}

static uint8_t dry_near(uint8_t ch, uint8_t power, int16_t target, int16_t temp, int16_t outlet, int16_t limit)
{
    if (temp > target - 10) {
        dry_chambers[ch].state = STATE_HOLD;
        power = 0;
    }
    if (outlet >= limit)
        power = 0;
    else if (outlet >= limit - 40)
        power = 20;
    else if (outlet >= limit - 80)
        power = 50;
    else if (power < 100)
        power = 100;
    return power;
}

static uint8_t dry_pid(uint8_t ch, int16_t target, int16_t temp, int16_t outlet)
{
    struct pid *pid = &pids[ch];
    int16_t limit = target + 100;
    int16_t error = target - temp;
    int16_t out;
    uint8_t power;

    float p = pid->kp * error;
    pid->sum += error;
    if (pid->sum > pid->sum_max)
        pid->sum = pid->sum_max;
    float i = pid->ki * pid->sum;
    float d = pid->kd * (error - pid->last);
    pid->last = error;
    out = p + i + d;
    if (error > 50) {
        pid->sum = 0;
        out = 100;
    } else if (error < -50) {
        pid->sum = 0;
        out = 0;
    } else if (error >= -4 && error <= 4) {
        pid->sum = 0;
    }
    if (out < 0)
        out = 0;
    else if (out > 100)
        out = 100;
    power = out;
    if (outlet >= limit)
        power = 0;
    if (temp > target - 10)
        dry_chambers[ch].reached = 1;
    if (outlet >= limit) {
        power = 0;
    } else if (outlet >= limit - 30) {
        if (power > 20)
            power = 20;
    } else if (outlet >= limit - 50) {
        if (power > 50)
            power = 50;
    }
    return power;
}

static void dry_control(uint8_t ch)
{
    int16_t outlet = heat_ntc_get(ch);
    int16_t temp = dry_chambers[ch].temp;
    int16_t target = dry_chambers[ch].target_temp;
    int16_t limit;
    uint16_t rpm;
    uint8_t power;

    if (!heat_ac_connected() && dry_chambers[ch].state != STATE_IDLE) {
        LOG_W("HT", "%c Chamber AC not connected stop!!!!", SIDE(ch));
        dry_stop(ch);
    }
    if (dry_chambers[ch].state == STATE_IDLE) {
        if (dry_chambers[ch].fan_run_on > 2) {
            dry_chambers[ch].fan_run_on -= 2;
        } else {
            dry_chambers[ch].fan_run_on = 0;
            if (dry_chambers[ch].fan_power) {
                dry_chambers[ch].fan_power = 0;
                heat_fan_stop(ch);
                LOG_I("HT", "%c Chamber ptc fan stop!!!!", SIDE(ch));
            }
        }
        screen_minutes(ch, 0);
        return;
    }
    if (outlet < -150) {
        dry_chambers[ch].faults |= FAULT_NTC;
        LOG_W("HT", "%c Chamber ntc fault heat stop!!!!", SIDE(ch));
        dry_stop(ch);
    }
    if (dry_chambers[ch].faults & FAULT_SENSOR) {
        LOG_W("HT", "%c Chamber temperature and humidity sensor fault heat stop!!!!", SIDE(ch));
        dry_stop(ch);
    }
    if (rt_tick_get() - dry_chambers[ch].minute_start >= rt_tick_from_millisecond(60000)) {
        dry_chambers[ch].minute_start = rt_tick_get();
        dry_chambers[ch].minutes_done++;
        dry_chambers[ch].minutes_heating++;
        if (dry_chambers[ch].minutes_done >= dry_chambers[ch].minutes) {
            if (dry_chambers[ch].mode == DRY_DEHUMIDIFY) {
                if (dry_chambers[ch].humidity < dry_chambers[ch].target_humidity - 50 ||
                    dry_chambers[ch].minutes_done >= 720) {
                    dry_stop(ch);
                    LOG_I("HT", "%c Chamber dehumidifying completed.", SIDE(ch));
                }
            } else {
                dry_stop(ch);
                LOG_I("HT", "%c Chamber drying completed.", SIDE(ch));
                return;
            }
        }
        if (dry_chambers[ch].minutes_done <= 3) {
            if (!dry_chambers[ch].back_fan) {
                dry_chambers[ch].back_fan = 1;
                heat_dry_start(ch);
                LOG_I("HT", "%c Chamber backside fan start.(within 3 minutes)", SIDE(ch));
            }
        } else {
            if (dry_chambers[ch].minutes_done % 5 == 0) {
                if (dry_chambers[ch].state == STATE_HOLD && !dry_chambers[ch].back_fan) {
                    dry_chambers[ch].back_fan = 1;
                    heat_dry_start(ch);
                    LOG_I("HT", "%c Chamber backside fan start.", SIDE(ch));
                }
            } else if (dry_chambers[ch].back_fan) {
                dry_chambers[ch].back_fan = 0;
                heat_dry_stop(ch);
                LOG_I("HT", "%c Chamber backside fan stop.", SIDE(ch));
            }
            if (dry_chambers[ch].minutes_done % 3 == 0 && dry_chambers[ch].mode == DRY_HEAT && box_mode_get() != 1) {
                api_motor_send(NULL, 0, ch, 14);
                LOG_I("HT", "%c Chamber rollback start.", SIDE(ch));
            }
        }
        if (dry_chambers[ch].mode == DRY_HEAT)
            screen_minutes(ch, dry_chambers[ch].minutes - dry_chambers[ch].minutes_done);
        else if (dry_chambers[ch].mode == DRY_DEHUMIDIFY)
            screen_minutes(ch, dry_chambers[ch].minutes_done);
        if (dry_chambers[ch].minutes_heating == HEAT_UP_MINUTES && !dry_chambers[ch].rise_seen) {
            LOG_W("HT", "%c Chamber temp rise abnormal fault heat stop!!!!", SIDE(ch));
            dry_chambers[ch].faults |= FAULT_NO_RISE;
            dry_stop(ch);
        }
    }
    if (dry_chambers[ch].minutes_heating < HEAT_UP_MINUTES && (outlet >= target || temp >= target - 50) &&
        !dry_chambers[ch].rise_seen) {
        dry_chambers[ch].rise_seen = 1;
        LOG_I("HT", "%c Chamber temp rise ok!!!!", SIDE(ch));
    }
    if (dry_chambers[ch].outlet_start == TEMP_UNKNOWN)
        dry_chambers[ch].outlet_start = outlet;
    if (dry_chambers[ch].minutes_done == 2 && outlet < 370 && outlet - dry_chambers[ch].outlet_start < 30 &&
        temp < 370 && !(dry_chambers[ch].faults & FAULT_HEATER)) {
        LOG_W("HT", "%c Chamber ptc fault heat stop!!!!", SIDE(ch));
        dry_chambers[ch].faults |= FAULT_HEATER;
        dry_stop(ch);
    }
    rpm = heat_fan_rpm(ch);
    if (rpm < 300) {
        if (!(dry_chambers[ch].faults & FAULT_FAN)) {
            dry_chambers[ch].fan_errors++;
            if (dry_chambers[ch].fan_errors > 5) {
                LOG_W("HT", "%c Chamber fan fault heat stop!!!!", SIDE(ch));
                dry_chambers[ch].faults |= FAULT_FAN;
                dry_stop(ch);
            }
        }
    } else {
        dry_chambers[ch].fan_errors = 0;
    }
    if (outlet >= 1200) {
        dry_chambers[ch].faults |= FAULT_OUTLET;
        LOG_W("HT", "%c Chamber Outlet Temperature Too High, Drying Paused.", SIDE(ch));
        dry_stop(ch);
    }
    limit = target + 150;
    limit = limit > 950 ? 950 : limit;
    if (dry_chambers[ch].state == STATE_HEAT_UP) {
        if (temp >= target || outlet >= limit)
            dry_chambers[ch].state = STATE_NEAR;
        if (dry_chambers[ch].heater_power != 100) {
            dry_chambers[ch].heater_power = 100;
            dry_heater_set(ch, 100);
        }
    } else if (dry_chambers[ch].state == STATE_NEAR) {
        power = dry_near(ch, dry_chambers[ch].heater_power, target, temp, outlet, limit);
        dry_heater_change(ch, power);
    } else if (dry_chambers[ch].state == STATE_HOLD) {
        power = dry_pid(ch, target, temp, outlet);
        dry_heater_change(ch, power);
    }
    float mcu = heat_mcu_temperature();

    printf("%c Chamber state=%d power=%d rpm=%d target=%d.%d hum=%d.%d temp=%d.%d ntc=%d.%d mcu=%d.%d run=%dm@%dm",
           SIDE(ch), dry_chambers[ch].state, dry_chambers[ch].heater_power, rpm, dry_chambers[ch].target_temp / 10,
           dry_chambers[ch].target_temp % 10, dry_chambers[ch].humidity / 10, dry_chambers[ch].humidity % 10, temp / 10,
           (int16_t)abs(temp % 10), outlet / 10, (uint16_t)abs(outlet % 10), (uint32_t)mcu, (uint32_t)(mcu * 10) % 10,
           dry_chambers[ch].minutes_done, dry_chambers[ch].minutes);
}

static void dry_show_air(uint8_t ch, int16_t temp, uint16_t humidity)
{
    if (dry_chambers[ch].state != STATE_IDLE) {
        if (dry_chambers[ch].reached) {
            if (temp < dry_chambers[ch].target_temp)
                temp += 10;
            else if (temp >= dry_chambers[ch].target_temp + 10)
                temp -= 10;
        } else if (temp >= 700) {
            temp += (temp - 700) / 2;
            if (temp > dry_chambers[ch].target_temp)
                temp = dry_chambers[ch].target_temp;
        }
    }
    dry_chambers[ch].shown_temp = temp / 10;
    screen_air(ch, temp / 10, humidity / 10);
}

static void dry_back_fan_on(uint8_t ch)
{
    dry_chambers[ch].back_fan = 1;
    heat_dry_start(ch);
}

static inline __attribute__((always_inline)) void dry_back_fan_off(uint8_t ch)
{
    dry_chambers[ch].back_fan = 0;
    heat_dry_stop(ch);
    LOG_I("HT", "%c Chamber backside fan stop.(task)", SIDE(ch));
}

static uint8_t dry_idle(void)
{
    return !dry_chambers[0].mode && !dry_chambers[1].mode;
}

static void heat_thread_entry(void *arg)
{
    struct dry_message msg;
    uint16_t humidity;
    int16_t temp;
    uint8_t right_due = 0;
    uint8_t active, ch;
    uint8_t test;

    heat_init();
    sensor_init();
    memset(dry_chambers, 0, sizeof(dry_chambers));
    for (uint8_t i = 0; i < HEAT_CHAMBERS; i++) {
        pids[i].kp = 2.0f;
        pids[i].ki = 0.5f;
        pids[i].kd = 3.0f;
        pids[i].sum_max = 200;
        pids[i].sum = 0;
        pids[i].last = 0;
    }
    dry_heaters_off();
    poll_tick = rt_tick_get();
    round_tick = rt_tick_get();
    watchdog_init();
    watchdog_feed();
    while (1) {
        test = test_mode_get();
        if (test != 0 && test != 0x10 && test != 12) {
            if (test != 21)
                dry_heaters_off();
            watchdog_feed();
            rt_thread_mdelay(100);
            continue;
        }
        if (rt_mq_recv(&heat_mq, &msg, sizeof(msg), 10) == RT_EOK)
            dry_set(msg.ch, msg.mode, msg.temp, msg.humidity, msg.minutes);
        if (!polling) {
            if (rt_tick_get() - poll_tick >= rt_tick_from_millisecond(2000)) {
                for (uint8_t i = 0; i < HEAT_CHAMBERS; i++) {
                    if (sensor_start(i))
                        dry_sensor_error(i, 1);
                }
                poll_tick = rt_tick_get();
                polling = 1;
            }
        } else if (rt_tick_get() - poll_tick >= rt_tick_from_millisecond(100)) {
            poll_tick = rt_tick_get();
            polling = 0;
            for (uint8_t i = 0; i < HEAT_CHAMBERS; i++) {
                if (sensor_read(i, &humidity, &temp) == 0) {
                    dry_chambers[i].humidity = humidity;
                    dry_chambers[i].temp = temp;
                    if (humidity > 1000 || temp < -400 || temp > 1200)
                        dry_sensor_error(i, 1);
                    else
                        dry_sensor_error(i, 0);
                    if (temp > 350) {
                        int16_t over = temp - 350;
                        over /= 5;
                        temp += over;
                        dry_chambers[i].temp = temp;
                    }
                    dry_show_air(i, temp, humidity);
                } else {
                    LOG_W("HT", "%c Chamber sen_measure_get error!!!", SIDE(i));
                    dry_sensor_error(i, 1);
                }
            }
        }
        if (tick_elapsed(rt_tick_get(), round_tick, rt_tick_from_millisecond(2000))) {
            dry_control(0);
            watchdog_feed();
            round_tick = right_tick = rt_tick_get();
            right_due = 1;
            dry_show();
            active = dry_chambers[0].mode ? 1 : 0;
            if (dry_chambers[1].mode)
                active++;
            if (dry_chambers[1].temp >= 700)
                ch = 0;
            else
                ch = 1;
            if (active == 1 && (ch == 0 || dry_chambers[0].temp >= 700)) {
                dry_back_fan_on(ch);
            } else {
                uint8_t left_runs = dry_chambers[0].back_fan;

                if (active == 0) {
                    if (left_runs)
                        dry_back_fan_off(0);
                    if (dry_chambers[1].back_fan)
                        dry_back_fan_off(1);
                }
            }
            if (dry_idle()) {
                if (fan_case_run_on >= 2) {
                    fan_case_run_on -= 2;
                } else {
                    fan_case_run_on = 0;
                    heat_case_fan_off();
                }
            } else {
                heat_case_fan_on();
                fan_case_run_on = CASE_FAN_RUN_ON_S;
            }
        } else if (right_due && tick_elapsed(rt_tick_get(), right_tick, rt_tick_from_millisecond(500))) {
            dry_control(1);
            watchdog_feed();
            right_due = 0;
        }
    }
}

/* Mode, target temperature and humidity in whole units, minutes left (drying) or done; the reply's length. */
int api_dry_status(uint8_t ch, uint8_t *reply)
{
    uint16_t minutes;

    if (ch >= HEAT_CHAMBERS)
        return 0;
    if (!reply)
        return 0;
    reply[0] = dry_chambers[ch].mode;
    if (dry_chambers[ch].mode != DRY_OFF) {
        reply[1] = dry_chambers[ch].target_temp / 10;
        reply[2] = dry_chambers[ch].target_humidity / 10;
        if (dry_chambers[ch].mode == DRY_HEAT) {
            if (dry_chambers[ch].minutes > dry_chambers[ch].minutes_done)
                minutes = dry_chambers[ch].minutes - dry_chambers[ch].minutes_done;
            else
                minutes = 0;
        } else {
            minutes = dry_chambers[ch].minutes_done;
        }
        reply[3] = minutes >> 8;
        reply[4] = minutes;
    } else {
        reply[1] = 0;
        reply[2] = 0;
        reply[3] = 0;
        reply[4] = 0;
    }
    return 6;
}

/* For the bus: the chamber's shown temperature and its humidity in percent. */
int dry_air(uint8_t ch, uint8_t *reply)
{
    if (ch >= HEAT_CHAMBERS || reply == NULL)
        return 0;
    reply[0] = dry_chambers[ch].shown_temp;
    reply[1] = dry_chambers[ch].humidity / 10;
    return 2;
}

int dry_mcu_temperature(uint8_t *reply)
{
    if (reply == NULL)
        return 0;
    reply[0] = (uint32_t)heat_mcu_temperature();
    reply[1] = 0;
    return 2;
}

uint8_t dry_state(uint8_t ch)
{
    if (ch >= HEAT_CHAMBERS)
        return 0;
    return dry_chambers[ch].faults;
}

/* For the factory test: 1 the temperature sensor, 2 the air sensor, 3 the fan. */
uint8_t dry_error(uint8_t ch)
{
    if (ch >= HEAT_CHAMBERS)
        return 0;
    if (dry_chambers[ch].faults & FAULT_NTC)
        return 1;
    if (dry_chambers[ch].faults & FAULT_SENSOR)
        return 2;
    if (dry_chambers[ch].faults & FAULT_FAN)
        return 3;
    return 0;
}

uint8_t dry_is_running(uint8_t ch)
{
    if (ch >= HEAT_CHAMBERS)
        return 0;
    return dry_chambers[ch].mode == DRY_HEAT;
}

uint8_t dry_door_open(uint8_t ch)
{
    if (ch >= HEAT_CHAMBERS)
        return 0;
    return dry_chambers[ch].back_fan;
}
