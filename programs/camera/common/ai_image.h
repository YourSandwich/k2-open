/* The pictures the camera programs store for the detection of print failures and for the flow test. GPLv3. */
#ifndef AI_IMAGE_H
#define AI_IMAGE_H

#include <stddef.h>

#include "shm.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char path[4096];     /* where a picture goes; that of a group holds a %d */
    char pid_file[4096]; /* tells capture which program to ask */
    int fd;
    ipc_shm_t *shm;
} ai_image_t;

const char *ai_get_main_filename(void);
void ai_set_main_filename(const char *path);
int init_ai_image_file(ai_image_t *image);
int uninit_ai_image_file(ai_image_t *image);
int write_ai_image_file(ai_image_t *image, const void *data, size_t size);
int init_ai_image_group(ai_image_t *image);
int uninit_ai_image_group(ai_image_t *image);
int write_ai_image_group(ai_image_t *image, const void *data, size_t size);

#ifdef __cplusplus
}
#endif

#endif
