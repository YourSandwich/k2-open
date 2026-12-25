/* ConfigFile/compress_file.c of stock 1.1.8.0's app-server: runs a command and reads its percent from what it prints. GPLv3. */
#ifndef COMPRESS_FILE_H
#define COMPRESS_FILE_H

#ifdef __cplusplus
extern "C" {
#endif

int CompressFile(const char *command, void (*report)(int percent)); /* 0x78d04 */

#ifdef __cplusplus
}
#endif

#endif
