/* mot_023 0x10d2e: main. Builds sys and starts it, then loops: whenever no TIM1 step is pending and a task is due,
 * it clears +0x78 and the due flag, runs the task and the driver's pin_128_low. GPLv3. */
#include "drv.h"
#include "sys.h"

int main(void)
{
    sys.construct((Sys *)&sys);
    sys.init((Sys *)&sys);
    for (;;) {
        if (sys.tim1_steps != 0 || sys.task_due == 0) {
            continue;
        }
        sys.u32_78 = 0;
        sys.task_due = 0;
        sys.task((Sys *)&sys);
        sys.drv->pin_128_low(sys.drv);
    }
}
