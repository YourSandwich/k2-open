/* CFS Pro main board: what the modules of Creality's program (src/app/) share. Names are ours where the image has none.
 * GPLv3. */
#ifndef CFS_PRO_APP_H
#define CFS_PRO_APP_H

#include "board.h"
#include "box.h"

/* api_motor.c: a movement for the motor thread; its result comes back with the kind given, when a queue is given */
enum motor_action {
    MOTOR_FEED = 1,
    MOTOR_BACK,
    MOTOR_DONE,
    MOTOR_FEED_HUB_CHECKED,
    MOTOR_FEED_BUFFER,
    MOTOR_PRINT_BUFFER,
    MOTOR_NOTHING,
    MOTOR_BACK_BUFFER,
    MOTOR_BACK_HUB,
    MOTOR_FEED_HUB,
    MOTOR_FEED_DET,
    MOTOR_PRETENSION,
    MOTOR_BACK_HUB_ALL,
    MOTOR_BACK_HEAT,
    MOTOR_WIND,
    MOTOR_ABORT
};
enum motor_result {
    MOTOR_BAD_CH = 1,
    MOTOR_NOT_AT_HUB = 5,
    MOTOR_HUB_TAKEN = 7,
    MOTOR_NO_FILAMENT,
    MOTOR_BLOCKED,
    MOTOR_TIMEOUT,
    MOTOR_STALLED = 12,
    MOTOR_BUFFER_TIMEOUT = 19,
    MOTOR_BACK_TIMEOUT,
    MOTOR_BACK_STALLED = 25,
    MOTOR_BACK_BLOCKED
};
struct motor_message {
    struct rt_messagequeue *reply;
    uint8_t action;
    uint8_t ch;
    uint8_t speed;
    uint8_t result;
    uint16_t way;
    uint16_t kind;
    uint32_t ms;
};
int api_motor_send(struct rt_messagequeue *reply, uint16_t kind, uint8_t ch, uint8_t action);
int api_motor_send_run(struct rt_messagequeue *reply, uint16_t kind, uint8_t ch, uint8_t feed, uint8_t speed, uint16_t way);
int api_motor_send_wind(struct rt_messagequeue *reply, uint16_t kind, uint8_t ch, uint8_t speed, uint32_t ms);
float motor_odom_get(uint8_t ch);
void motor_odom_reset(uint8_t ch);
void motor_direction(uint8_t ch, uint8_t forward);
void feeder_forward(uint8_t ch, uint8_t power);
void feeder_backward(uint8_t ch, uint8_t power);
void feeder_stop(uint8_t ch);
void hub_forward(uint8_t power);
void hub_backward(uint8_t power);
void hub_stop(void);
uint8_t api_motor_feed_hub_gear(uint8_t ch);
uint8_t api_motor_feed_det(uint8_t ch);
uint8_t api_motor_feed_to_buffer_full(uint8_t ch, uint8_t speed, uint32_t way);
uint8_t api_motor_print_to_buffer_full(uint8_t ch);
uint8_t api_motor_back_to_buffer_empty(uint8_t ch);
uint8_t api_motor_back_hub(uint8_t ch);
uint8_t api_motor_back_hub_all(void);
uint8_t api_motor_feed_by_distance(uint8_t ch, uint8_t speed, uint32_t way);
uint8_t api_motor_back_by_distance(uint8_t ch, uint8_t speed, uint32_t way);
uint8_t api_motor_pretension(uint8_t ch, uint8_t count);
uint8_t api_motor_back_heat(uint8_t chamber);

/* buffer.c */
enum { BUFFER_FULL = 1, BUFFER_EMPTY = 2 };
enum { SLACK_LOOSE = 1, SLACK_TIGHT = 2 };
void buffer_init(void);
void buffer_irq_enable(void);
uint8_t buffer_read(void);
uint8_t buffer_get(void);
uint8_t slack_read(void);
uint8_t slack_get(void);
uint8_t buffer_ran_empty(void);

/* bdc.c: power 0 to 255 */
void bdc_init(void);
void bdc_run(uint8_t ch, uint8_t forward, uint8_t power);
float bdc_volts(uint8_t ch);

/* bldc.c: power 0 to 255 */
void bldc_init(void);
void bldc_feed(uint8_t power);
void bldc_back(uint8_t power);
void bldc_stop(void);
uint8_t bldc_stalled(uint8_t feeding);
int32_t bldc_pulses(void);
uint8_t bldc_test_run(uint8_t feeding, uint32_t ms);
uint8_t bldc_test_stop(void);

/* det.c: a mask has one bit a slot */
void det_init(void);
uint8_t feed_det_read(void);
uint8_t feed_det_get(void);
uint32_t hub_det_adc(uint8_t ch);
uint8_t hub_det_has(uint8_t ch);
uint8_t hub_det_read(void);
uint8_t hub_det_get(void);

/* api_preload.c: the kind of movement it waits for, 0 when there is none */
extern uint8_t preload_waits;
uint8_t preload_done(uint8_t *result);
void preload_done_clear(void);

/* api_heat.c: temperatures and humidities are tenths */
enum dry_mode { DRY_OFF, DRY_HEAT, DRY_DEHUMIDIFY, DRY_CHANGE };
void dry_stop(uint8_t ch);
void dry_set(uint8_t ch, uint8_t mode, uint8_t temp, uint8_t humidity, uint16_t minutes);
int api_dry_send(uint8_t ch, uint8_t mode, uint8_t temp, uint8_t humidity, uint16_t minutes);
int api_dry_status(uint8_t ch, uint8_t *reply);
int dry_air(uint8_t ch, uint8_t *reply);
int dry_mcu_temperature(uint8_t *reply);
uint8_t dry_state(uint8_t ch);
uint8_t dry_door_open(uint8_t ch);
uint8_t dry_is_running(uint8_t ch);
uint8_t dry_error(uint8_t ch);

/* sensor.c: temperature and humidity; 0 is success */
void sensor_init(void);
int sensor_start(uint8_t id);
int sensor_read(uint8_t id, uint16_t *humidity, int16_t *temperature);

/* screen_home.c */
void screen_minutes(uint8_t ch, uint16_t minutes);
void screen_lamps(uint8_t level, uint8_t drying);
void screen_air(uint8_t ch, uint8_t temperature, uint8_t humidity);

/* api_test.c: 0 while the box works normally */
uint8_t test_mode_get(void);
void test_mode_set(uint8_t mode);
int test_value_set(const uint8_t *data, uint8_t length);
void main_pcb_test_mode(void);
void test_detect_count(uint8_t ch);
extern uint8_t test_rfid_measured;

#endif
