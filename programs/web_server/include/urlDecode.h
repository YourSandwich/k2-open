/* Decodes %XX; the caller frees the result. web-server 1.1.8.0's 0x1f700, the name is ours. GPLv3. */
#ifndef URL_DECODE_H
#define URL_DECODE_H

#ifdef __cplusplus
extern "C" {
#endif

char *urlDecode(const char *text);

#ifdef __cplusplus
}
#endif

#endif
