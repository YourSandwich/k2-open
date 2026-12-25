/* Settings of lv_drivers 8.0.0 in display-server 1.1.8.0, as its code shows them: frame buffer 0x1cf018, touch device
 * 0x1cf810. GPLv3. */
#ifndef LV_DRV_CONF_H
#define LV_DRV_CONF_H

#define USE_FBDEV 1
#define FBDEV_PATH "/dev/fb0"

#define USE_EVDEV 1
#ifndef EVDEV_NAME /* the panel's number is Creality's kernel's; linux/ has a name for it */
#define EVDEV_NAME "/dev/input/event0"
#endif
#define EVDEV_SWAP_AXES 0
#define EVDEV_CALIBRATE 0

#endif
