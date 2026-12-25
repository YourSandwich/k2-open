/* The camera checks on a page of their own: display-server 1.1.8.0's k1_horizontal_ui/ui_screen_DetectionAI.c, by
 * stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_DETECTIONAI_H
#define UI_SCREEN_DETECTIONAI_H

#include <stdbool.h>

void DetectionAILoad(void);              /* 0x151ea8 */
void DetectionAIShowSwitch(bool on);     /* 0x151f08 */
void DetectionAIShowPausePrint(bool on); /* 0x151fd0: empty */
void DetectionAIShowLanguage(void);      /* 0x15264c */
void DetectionAIShowHelp(int what);      /* 0x152a60 */

/* nobody calls these */
void ui_screen_DetectionAI_screen_init(void); /* 0x14ef58 */
void DetectionAIShowDetection(char on);       /* 0x152000 */

#endif
