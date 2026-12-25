/* What boot-play's parts share, with the settings of stock's build. After boot-play of Allwinner's Tina SDK. GPLv3. */
#ifndef __BOOTANIMATION_H
#define __BOOTANIMATION_H

#include <stdio.h>

/* A debug build sends these to the kernel's log. */
#define LOG(fmt, arg...)
#define ERROR(fmt, arg...)

#define DEFAULT_FRAMEBUFFER "/dev/fb0"

#define BOOT_ANIMATION_PRIORITY (-20)
#define BOOT_MUSIC_PRIORITY (-10)

int bootanimation(void);
void bootanimation_exit(void);

#endif
