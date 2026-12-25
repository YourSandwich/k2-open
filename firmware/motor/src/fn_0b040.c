/* mot_023 0xb040 (Store +0x10d0, installed by 0x6846): the store's methods, the header 0x100 below the area and the
 * area's end. GPLv3. */
#include "store.h"

void store_init(Store *self)
{
    self->reg = store_reg;
    self->save_key = store_save_key;
    self->load_key = store_load_key;
    self->save_all = store_save_all;
    self->load_all = store_load_all;
    self->print_key = store_print_key;
    self->print_all = store_print_all;
    self->peek_key = store_peek_key;
    self->peek_all = store_peek_all;
    self->print_start = store_print_start;
    self->print_step = store_print_step;
    self->print_poll = store_print_poll;
    self->find = store_find;
    self->param_io = store_param_io;
    self->verify = store_verify;
    self->erase_all = store_erase_all;
    self->write_all = store_write_all;
    self->erase_key = store_erase_key;
    self->write_key = store_write_key;
    self->get_key = store_get_key;
    self->set_text = store_set_text;
    self->hdr_read = store_hdr_read;
    self->hdr_write = store_hdr_write;
    self->hdr_check = store_hdr_check;
    self->hdr_erase = store_hdr_erase;
    self->end = self->base + self->size;
    self->hdr = self->base - 0x100;
}
