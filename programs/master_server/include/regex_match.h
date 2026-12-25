/* utils/regex_match.c of master-server 1.1.8.0. The names, the file's too, are made up here: stock leaves none. GPLv3. */
#ifndef REGEX_MATCH_H
#define REGEX_MATCH_H

#include <stddef.h>

#include "stl_string.h"

typedef struct RegexMatch {
    int start; /* bytes from the text's begin, -1 for none */
    int end;
} RegexMatch;

/* 0x1ae868: all matches of pattern in text one after the other, each followed by its groups; how many, -1 for a bad pattern. */
int RegexMatchAll(StlString *text, const char *pattern, RegexMatch *matches, unsigned int max);
void RegexMatchCopy(StlString *text, RegexMatch *matches, unsigned int index, StlString *out); /* 0x1ae98c */

#endif
