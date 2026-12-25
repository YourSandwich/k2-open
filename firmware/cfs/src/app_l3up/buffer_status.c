/* cfs0 app: the buffer status print, reached by its one code pointer. */
#include "app_l3up.h"

void buffer_status_print(void)
{
    rt_kprintf("buffer status = %d\n", buffer_status());
}
