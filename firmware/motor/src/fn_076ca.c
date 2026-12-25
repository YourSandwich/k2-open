/* mot_023 0x76ca: hands the text reply in rs485_out to the HAL's sender. GPLv3. */
#include "sys.h"
#include "out.h"

void out_send_text(void)
{
    sys.mcu->rs485_send_text();
}
