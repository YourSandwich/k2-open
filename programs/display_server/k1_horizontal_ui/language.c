/* The language of the pages, as the index of every table of texts.
 * Part of display-server 1.1.8.0 (0x4f364-0x4f3d0), 1:1 reference; stock does not name the file. GPLv3. */
#include "language.h"

static unsigned short current;

void SetLanguage(unsigned short language)
{
    if (language > 10) {
        language = 10;
    }
    current = language;
}

unsigned short GetLanguage(void)
{
    return current;
}
