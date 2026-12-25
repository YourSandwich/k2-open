/* All matches of a regular expression in a text. GPLv3. */
#include "regex_match.h"

#include <regex.h>
#include <string.h>

int RegexMatchAll(StlString *text, const char *pattern, RegexMatch *matches, unsigned int max)
{
    regex_t regex;
    regmatch_t found[100];
    int result = regcomp(&regex, pattern, REG_EXTENDED | REG_NEWLINE);
    if (result != 0) {
        size_t size = regerror(result, &regex, NULL, 0);
        char reason[size + 1];
        memset(reason, 0, size + 1);
        regerror(result, &regex, reason, size);
        result = -1;
        regfree(&regex);
        return result;
    }
    int offset = 0;
    for (;;) {
        if (regexec(&regex, text->text + offset, max, found, 0) != 0) {
            break;
        }
        for (unsigned int i = 0; i < max && found[i].rm_so != -1; i++) {
            matches[result].start = found[i].rm_so + offset;
            matches[result].end = found[i].rm_eo + offset;
            result++;
            if ((unsigned int)result >= max) {
                regfree(&regex);
                return result;
            }
        }
        if (found[0].rm_so != -1) {
            offset += found[0].rm_eo;
        }
    }
    regfree(&regex);
    return result;
}

void RegexMatchCopy(StlString *text, RegexMatch *matches, unsigned int index, StlString *out)
{
    int start = matches[index].start;
    if (start == -1) {
        out->text[0] = 0;
        out->length = 0;
        return;
    }
    size_t length = matches[index].end - start;
    if (out->capacity <= length) {
        StlStringGrow(out, length);
    }
    strncpy(out->text, text->text + start, length);
    out->text[length] = 0;
    out->length = length;
}
