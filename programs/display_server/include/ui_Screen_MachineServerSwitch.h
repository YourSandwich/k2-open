/* Write the server's region into the secure storage: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_MachineServerSwitch.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MACHINESERVERSWITCH_H
#define UI_SCREEN_MACHINESERVERSWITCH_H

#include <stdbool.h>

int SetServer(int server); /* 0xb28a4: 2 abroad, else China */
/* NULL: not that one */
int WriteServerKeybox(const int *option, const int *deploy, const int *local, const int *config); /* 0xb29b0 */
int ReadServerKeybox(int *option, int *deploy, int *local, int *config);                          /* 0xb2d7c */
void CheckServerConfigFile(bool udisk); /* 0xb3474: a file on the USB stick can choose the server */

#endif
