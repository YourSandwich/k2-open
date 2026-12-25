/* The time-lapse film: one H.264 file that grows by a picture at a time. GPLv3. */
#ifndef TIMELAPSE_H
#define TIMELAPSE_H

#include <stddef.h>

#include "shm.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char path[4096];
    char pid_file[4096]; /* tells capture which program to ask */
    int fd;
    ipc_shm_t *shm;
} timelapse_t;

int init_timelapse_file(timelapse_t *timelapse);
int uninit_timelapse_file(timelapse_t *timelapse);
int write_timelapse_file(timelapse_t *timelapse, const void *data, size_t size);

#ifdef __cplusplus
}
#endif

#endif
