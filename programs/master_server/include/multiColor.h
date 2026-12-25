/* C interface of master-server 1.1.8.0's Control/MultiColor/multiColor.cpp (the CFS material worker). GPLv3. */
#ifndef MULTICOLOR_H
#define MULTICOLOR_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

struct json_object;
struct BoxSlotInfo;

void multicolor_init(void);
void multicolor_add_task(const char *name, struct json_object *obj);
void multicolor_add_all_task(const char *name, struct json_object *obj, const void *data, size_t len);
void multicolor_add_point_task(const char *name, const void *data, size_t len);
void multicolor_match_file(const char *path, int *count);
bool multicolor_get_slot_info(unsigned char box, int slot, struct BoxSlotInfo *info);
void multicolor_set_box_info(int box, int value, const char *text);

#ifdef __cplusplus
}
#endif

#endif
