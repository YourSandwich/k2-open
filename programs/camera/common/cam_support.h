/* The USB cameras that Creality's camera programs know. GPLv3. */
#ifndef CAM_SUPPORT_H
#define CAM_SUPPORT_H

#define CAM_SUPPORT_COUNT 21

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int model;
    const char *name; /* what the camera's firmware calls its maker */
} cam_support_t;

extern cam_support_t cam_support_list[CAM_SUPPORT_COUNT];

#ifdef __cplusplus
}
#endif

#endif
