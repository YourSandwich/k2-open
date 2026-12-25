/* Control/GcodEmetadata.c of master-server 1.1.8.0, by stock entry. Names are ours (stock is stripped). GPLv3. */
#ifndef GCODEMETADATA_H
#define GCODEMETADATA_H

#include "ShareState.h"

/* Both fill the print's record from the file's comments; target 1 is the picture beside a running print. */
int GcodEmetadataReadFile(char *path, PrintInfoJob *job);              /* 0xdd6a4, GcodEmetadata.c:410 */
int GcodEmetadataSaveImage(char *path, PrintInfoJob *job, int target); /* 0xdf4fc, GcodEmetadata.c:795 */
int GcodEmetadataPrintTime(char *line, unsigned int *seconds);         /* 0xdc414 */
int GcodEmetadataFilamentLength(char *line, double *mm);               /* 0xdc9d4 */
int GcodEmetadataLayerHeight(char *line, double *mm);                  /* 0xdcd98 */
int GcodEmetadataMaterial(char *line, char *material);                 /* 0xdd00c */

#endif
