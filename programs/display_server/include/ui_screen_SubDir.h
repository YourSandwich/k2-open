/* The same for one folder: display-server 1.1.8.0's k1_horizontal_ui/ui_screen_SubDir.c, by stock entry. Names are
 * ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_SUBDIR_H
#define UI_SCREEN_SUBDIR_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

#include "lvgl_horizontal_screen_interface.h"

extern lv_obj_t *ui_screen_SubDir; /* 0x1abad64 */

void ui_screen_SubDir_screen_init(void);                                      /* 0x183bbc */
void SubDirLoad(void);                                                        /* 0x186b74 */
bool IsSubDirShown(void);                                                     /* 0x186bd0 */
bool SubDirIsLocal(void);                                                     /* 0x186c08 */
void SubDirShowCount(int count);                                              /* 0x187eb8 */
void SubDirShowFiles(FileInfo *files, int count);                             /* 0x188040 */
void SubDirOpen(const char *name, unsigned short id, bool local, bool first); /* 0x1883f8 */
void SubDirShowLanguage(void);                                                /* 0x188694 */
void SubDirRefresh(void);                                                     /* 0x188990 */
bool SubDirHasCopyBox(void);                                                  /* 0x1889c4 */
void SubDirForgetCopyBox(void);                                               /* 0x1889e8 */
void SubDirSetRefresh(void);                                                  /* 0x188a10 */

#endif
