/* Copying a file or a folder with progress: master-server 1.1.8.0's ConfigFile/CopyFile.c, by stock entry. Names are
 * ours: stock is stripped. GPLv3. */
#ifndef COPYFILE_H
#define COPYFILE_H

/* 0x1a6b40: 0 when done, 1 after CopyFileCancel, -1 on an error, -2 when less than 512 MB would stay free. progress
 * gets the percent once a second from a thread of its own. */
int CopyFileWithProgress(const char *from, const char *to, void (*progress)(int percent, int arg), int arg);
void CopyFileCancel(void); /* 0x1a6ca4: after the block being written */

#endif
