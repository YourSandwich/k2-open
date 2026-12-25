/* mot_023 0xbd4c, sys+0xa2c: sets entry i of the command table and counts it. GPLv3. */
#include "sys.h"

void sys_cmd_set(Sys *self, uint16_t i, uint8_t code, uint8_t flag, const char *name, const char *text_8,
                 const char *text_c, void (*handler)(Sys *self, void *arg))
{
    self->cmds[i].code = code;
    self->cmds[i].flag = flag;
    self->cmds[i].name = name;
    self->cmds[i].text_8 = text_8;
    self->cmds[i].text_c = text_c;
    self->cmds[i].handler = handler;
    self->cmd_count++;
}
