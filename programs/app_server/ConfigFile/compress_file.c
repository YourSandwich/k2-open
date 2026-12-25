/* ConfigFile/compress_file.c of stock 1.1.8.0's app-server, 0x78d04-0x78ec8: runs a command and reports the percent it prints.
 * GPLv3. */
#include "compress_file.h"

#include <stdio.h>
#include <string.h>

#include "logc.h"

#define KEPT 5 /* the end of the last piece stays before the next one: a number may be cut in two */
#define PIECE 64

/* The last "12% " in KEPT + size bytes of text, or -1. */
static int FindPercent(const char *text, int size)
{
    const char *start = &text[KEPT - 1];
    const char *end = start + size;
    int percent = -1;
    for (const char *at = end; at >= start; at--) {
        char sign = *at;
        if (at == end || sign != '%' || at[1] != ' ') {
            continue;
        }
        int scale = 1;
        percent = -1;
        for (int i = 0; i < 4; i++) {
            at--;
            if (at < text) {
                break;
            }
            char c = *at;
            if (c >= '0' && c <= '9') {
                int digit = c - '0';
                if (percent == -1) {
                    percent = digit;
                } else {
                    percent += scale * digit;
                }
            } else {
                if (c != ' ' && c != '\b') {
                    percent = -1;
                }
                break;
            }
            scale *= 10;
        }
        if (percent >= 0 && percent <= 100) {
            break;
        }
    }
    return percent;
}

int CompressFile(const char *command, void (*report)(int percent))
{
    char text[KEPT + PIECE] = {0};
    char *piece = &text[KEPT];
    int last = -1;
    FILE *output = popen(command, "r");
    if (output == NULL) {
        logcImpl(3, "ConfigFile/compress_file.c:83", "cmd popen failed");
        return -1;
    }
    while (1) {
        memset(piece, 0, PIECE);
        int size = fread(piece, 1, PIECE, output);
        if (size <= 0) {
            logcImpl(1, "ConfigFile/compress_file.c:91", "read len = %d, break", size);
            break;
        }
        int percent = FindPercent(text, size);
        if (percent >= 0 && percent <= 100 && percent > last) {
            if (report != NULL) {
                report(percent);
            }
            last = percent;
        }
        memmove(text, piece + (size - KEPT), KEPT);
    }
    pclose(output);
    return 0;
}
