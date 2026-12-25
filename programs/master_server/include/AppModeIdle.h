/* The idle mode: master-server 1.1.8.0's Control/AppModeIdle.c, 1:1 reference. Names are ours (stock is stripped).
 * GPLv3. */
#ifndef APPMODEIDLE_H
#define APPMODEIDLE_H

void AppModeIdleEnter(void); /* 0x10071c */
void AppModeIdleRun(void);   /* 0x100750: every 10 ms */
void AppModeIdleExit(void);  /* 0x100774 */

#endif
