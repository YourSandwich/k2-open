/* Z offset: display-server 1.1.8.0's k1_horizontal_ui/ui_screen_ExpertZoffset.c, by stock entry. Names are ours:
 * stock is stripped. GPLv3. */
#ifndef UI_SCREEN_EXPERTZOFFSET_H
#define UI_SCREEN_EXPERTZOFFSET_H

void ExpertZoffsetShowOffset(double offset);    /* 0x15b154 */
void ui_screen_ExpertZoffset_screen_init(void); /* 0x15b464: a part of the expert page */
void ExpertZoffsetOpen(void);                   /* 0x15be98 */
void ExpertZoffsetShowLanguage(void);           /* 0x15bf44 */

/* nobody calls this */
void ExpertZoffsetLoad(void); /* 0x15bf1c */

#endif
