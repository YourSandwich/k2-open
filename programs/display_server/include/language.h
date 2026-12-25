/* The language of the pages: part of display-server 1.1.8.0, by stock entry; stock does not name the file. Names are
 * ours: stock is stripped. GPLv3. */
#ifndef LANGUAGE_H
#define LANGUAGE_H

void SetLanguage(unsigned short language); /* 0x4f364: 10 at most */
unsigned short GetLanguage(void);          /* 0x4f3ac: the index of every table of texts */

#endif
