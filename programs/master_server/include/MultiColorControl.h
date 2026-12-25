/* Control/MultiColorControl.c of master-server 1.1.8.0: the older colour match. Names but the file's are made up.
 * GPLv3. */
#ifndef MULTICOLORCONTROL_H
#define MULTICOLORCONTROL_H

void MultiColorControlRequestMatch(void);        /* 0xa32f4: the only one that other files call */
void MultiColorControlRun(void);                 /* 0xa331c: nothing calls it, nor the two below */
void MultiColorControlSelectRack(int isSelected); /* 0xa285c */
void MultiColorControlModifyMaterial(char *text); /* 0xa2968: a material that was entered by hand, as JSON */

#endif
