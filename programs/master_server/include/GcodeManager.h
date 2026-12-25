/* The gcode lists and the unpacking of 3MF files: master-server 1.1.8.0's Control/GcodeManager.c, the calls other
 * parts use, by stock entry. Names are ours (stock is stripped). GPLv3. */
#ifndef GCODEMANAGER_H
#define GCODEMANAGER_H

#include <stdbool.h>

bool GcodeManagerIsUnpacking(void);            /* 0xb00c4: a 3MF is being unpacked */
bool GcodeManagerIsUnpackedDir(char *path);    /* 0xb00e8: the folder holds .3mf_dir */
char *GcodeManagerTo3mfFile(char *path);       /* 0xb0244: an unpacked folder's path into its 3MF file's */
char *GcodeManagerTo3mfDir(char *path);        /* 0xb032c: a 3MF file's path into its unpacked folder's */
void GcodeManagerSetUdisk(char *path);         /* 0xb4d0c: a USB stick came, or went when path is empty */
void GcodeManagerInit(void);                   /* 0xb5b40 */
int GcodeManagerStop(void);                    /* 0xb5b90 */
void GcodeManagerRecheckNozzle(void);          /* 0xb54ac: every listed file is checked again for the nozzle */

#endif
