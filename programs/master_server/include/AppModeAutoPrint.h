/* The mode that feeds gcode itself: master-server 1.1.8.0's Control/AppModeAutoPrint.c, the calls other parts use.
 * Names are ours (stock is stripped). GPLv3. */
#ifndef APPMODEAUTOPRINT_H
#define APPMODEAUTOPRINT_H

void AppModeAutoPrintEnter(void); /* 0xac0d0 */
void AppModeAutoPrintRun(void);   /* 0xac498 */
void AppModeAutoPrintExit(void);  /* 0xac4b4 */
int AppModeAutoPrintInit(void);   /* 0xad5c4: its thread */
/* What a serial printer gets when it asks for the next line, or for the one with this number. */
int AppModeAutoPrintSendNext(void);                 /* 0xac570 */
int AppModeAutoPrintSendLine(unsigned int line);    /* 0xac68c */

#endif
