/* The file lists: internal, USB stick, printed; sort, copy, delete: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_screen_FileManage.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_FILEMANAGE_H
#define UI_SCREEN_FILEMANAGE_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

#include "lvgl_horizontal_screen_interface.h"

extern lv_obj_t *ui_screen_FileManage; /* 0x1aba498 */

void ui_screen_FileManage_screen_init(void);          /* 0x15cd1c */
void FileManageLoad(void);                            /* 0x160358 */
void FileManageSetView(int view);                     /* 0x161874: 0 the list itself, 1 a folder, 2 printed files */
void FileManageShowCount(int count);                  /* 0x161a84 */
void FileManageShowFiles(FileInfo *files, int count); /* 0x161b00: a page of eight */
void FileManageShowPrintedFiles(PrintedFile *files, int count); /* 0x161b74: a page of three */
void FileManageShowPrintedCount(int count);                     /* 0x161ba0 */
void FileManageShowUdisk(bool there);                           /* 0x162044 */
void FileManageShowUdiskScan(signed char percent);              /* 0x1621d4 */
void FileManageShowLocalScan(signed char percent);              /* 0x162424 */
void FileManageShowLanguage(void);                              /* 0x162664 */
/* what 2 copy, 3 the copy of a printed file; below 0 a fault */
void FileManageShowCopy(int percent, int what);       /* 0x162b94 */
void FileManageSetLocal(bool local);                  /* 0x1630d8: internal memory or USB stick */
int FileManageGetPage(void);                          /* 0x16310c: 1 and up */
void FileManageSetRefresh(int refresh);               /* 0x16314c */
void FileManageFilesChanged(bool local, bool folder); /* 0x163628 */

/* nobody calls these */
int FileManageGetSortMode(void); /* 0x1634c4 */

#endif
