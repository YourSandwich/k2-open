/* The state of a print in an ini file: master-server 1.1.8.0's Base/SaveFile/PrintStatusIniFile.c, by stock entry.
 * Names are ours: stock is stripped. GPLv3. */
#ifndef PRINTSTATUSINIFILE_H
#define PRINTSTATUSINIFILE_H

#include <stdbool.h>

bool PrintStatusIniFileOpen(void);                     /* 0x3df58: reads the file when there is one */
void PrintStatusIniFileClose(void);                    /* 0x3e180 */
int PrintStatusIniFileGetLayers(void);                 /* 0x3e228: -1 when not there */
bool PrintStatusIniFileSetLayers(int layers);          /* 0x3e2a4 */
char *PrintStatusIniFileGetPrintTime(void);            /* 0x3e310: to be freed, like the path */
bool PrintStatusIniFileSetPrintTime(const char *time); /* 0x3e358 */
char *PrintStatusIniFileGetPath(void);                 /* 0x3e3ac */
bool PrintStatusIniFileSetPath(const char *path);      /* 0x3e3f4 */
int PrintStatusIniFileGetStatus(void);                 /* 0x3e448: 0 when not there */
bool PrintStatusIniFileSetStatus(unsigned int status); /* 0x3e4c4 */
bool PrintStatusIniFileSave(void);                     /* 0x3e530 */

#endif
