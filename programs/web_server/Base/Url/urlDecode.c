/* web-server 1.1.8.0's decoder of % signs in an address (0x1f700-0x1f920). It decodes again until nothing is left to
 * decode. The names of file and function are ours. GPLv3. */
#include "urlDecode.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

char *urlDecode(const char *text)
{
    int done = 0;
    char *decoded = malloc(strlen(text) + 1);
    char code[3] = "00";
    strcpy(decoded, text);
    while (!done) {
        done = 1;
        for (int i = 0; (size_t)i < strlen(decoded); i++) {
            if (decoded[i] == '%') {
                if (decoded[i + 1] == '\0') {
                    return decoded;
                }
                if (isxdigit(decoded[i + 1]) && isxdigit(decoded[i + 2])) {
                    done = 0;
                    code[0] = decoded[i + 1];
                    code[1] = decoded[i + 2];
                    long value = strtol(code, NULL, 16);
                    memmove(decoded + i + 1, decoded + i + 3, strlen(decoded + i + 3) + 1);
                    decoded[i] = value;
                }
            }
        }
    }
    return decoded;
}
