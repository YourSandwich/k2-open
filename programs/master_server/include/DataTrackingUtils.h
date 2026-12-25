/* master-server's Control/DataTrackingUtils.c: the calls other parts use, by stock entry (1.1.8.0, 1.1.7.0 in
 * brackets); names are ours. GPLv3. */
#ifndef DATATRACKINGUTILS_H
#define DATATRACKINGUTILS_H

#include <stdbool.h>
#include <stdint.h>

struct json_object;

uint64_t DataTrackingNowMs(void);                    /* 0xaf7c4 [0xace20]: CLOCK_REALTIME in ms */
bool DataTrackingIsMultiColor(const char *colorMap); /* 0xaf9b4, new in 1.1.8.0: a setting not 0x3fe, map > 7 chars */
/* 0xaf888 [0xacee4]: a new reference to obj's key, else a new int 0 */
intptr_t DataTrackingFieldOrZero(struct json_object *obj, const char *key); /* stock's callers see an integer */
/* 0xaf8ec [0xacf48]: a new reference to obj's key, else a new empty string */
struct json_object *DataTrackingFieldOrEmpty(struct json_object *obj, const char *key);
char *DataTrackingPrintId(void); /* 0xaf954 [0xacfb0]: "<dn>_<print number>" in a static buffer */
void DataTrackingPutFile(struct json_object *record, const char *prefix);  /* 0xafcbc [0xad298] */
void DataTrackingPut(int key, const char *code, struct json_object *data); /* 0xafde0 [0xad3bc] */

#endif
