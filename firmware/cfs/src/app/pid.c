/* cfs0 app: the incremental PID of the feeder current into the hub trim (cfs_feed.decode.md section 3). */
#include "app.h"

void pid_init(struct pid *pid)
{
    pid->out = 0.0f;
    pid->min = 0.0f;
    pid->max = 255.0f;
    pid->err = 0.0f;
    pid->err1 = 0.0f;
    pid->err2 = 0.0f;
    pid->kp = 1.8f;
    pid->ki = 0.15f;
    pid->kd = 0.2f;
}

void pid_reset(struct pid *pid)
{
    pid->out = 0.0f;
    pid->err = 0.0f;
    pid->err1 = 0.0f;
    pid->err2 = 0.0f;
}

void pid_limits_set(struct pid *pid, float min, float max)
{
    pid->min = min;
    pid->max = max;
}

void pid_gains_set(struct pid *pid, float kp, float ki, float kd)
{
    pid->kp = kp;
    pid->ki = ki;
    pid->kd = kd;
}

void pid_gains_get(const struct pid *pid, float *kp, float *ki, float *kd)
{
    if (kp)
        *kp = pid->kp;
    if (ki)
        *ki = pid->ki;
    if (kd)
        *kd = pid->kd;
}

float pid_step(struct pid *pid, float target, float actual)
{
    float err = target - actual;
    float err1, delta, out;

    pid->err = err;
    err1 = pid->err1;
    delta = (err - err1) * pid->kp + pid->ki * err;
    delta = delta + pid->kd * (err - err1 * 2.0f + pid->err2);
    pid->err2 = err1;
    pid->err1 = err;
    out = pid->out + delta;
    pid->out = out;
    if (out > pid->max)
        pid->out = pid->max;
    if (pid->out < pid->min) {
        pid->out = pid->min;
        return pid->min;
    }
    return pid->out;
}
