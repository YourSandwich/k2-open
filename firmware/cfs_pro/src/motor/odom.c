/* CFS Pro main board: the wheel that measures the filament, one step for each edge of its pin,
 * 0x0800dd20-0x0800de23 of cfs6_236. GPLv3. */
#include "bus.h"

#define WHEEL_DIAMETER 16.66f
#define WHEEL_STEPS 24

static struct odom odom_test = {.pin = 28};

static void odom_step(void *arg)
{
    struct odom *odom = arg;

    odom->level = rt_pin_read(odom->pin);
    if (odom->forward == 1)
        odom->steps++;
    else
        odom->steps--;
}

void odom_init(struct odom *odom)
{
    rt_pin_mode(odom->pin, PIN_PULL_UP);
    odom->level = rt_pin_read(odom->pin);
    odom->steps = 0;
    odom->forward = 1;
    pin_irq_attach(odom->pin, odom_step, odom);
    pin_irq_enable(odom->pin, 3);
}

static int odom(int argc, char **argv)
{
    if (argc > 1) {
        if (strcmp(argv[1], "init") == 0)
            odom_init(&odom_test);
        if (strcmp(argv[1], "get") == 0) {
            for (int i = 0; i < 4; i++)
                log_printf(0, "odom<%d> step=%d | ", i, odom_test.steps);
            log_printf(0, "\n");
        }
    } else {
        log_printf(0, "Usage: \n");
        log_printf(0, "odom <init>  --init\n");
        log_printf(0, "odom <get>   --get\n");
    }
    return 0;
}
CONSOLE_COMMAND(odom, "odom [init/get]");

void odom_reset(struct odom *odom)
{
    odom->level = rt_pin_read(odom->pin);
    odom->steps = 0;
    odom->forward = 1;
}

/* The way in mm. */
float odom_get(struct odom *odom)
{
    return odom->steps * (3.14159265f * WHEEL_DIAMETER / WHEEL_STEPS);
}

void odom_direction(struct odom *odom, uint8_t forward)
{
    odom->forward = forward;
}
