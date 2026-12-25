/* A growing string: what other files ask master-server 1.1.8.0's utils/stl_string.c. Names are ours (stock is stripped).
 * GPLv3. */
#ifndef STL_STRING_H
#define STL_STRING_H

#include <stdbool.h>
#include <stddef.h>

typedef struct StlString {
    char *text;
    size_t length;
    size_t capacity;
} StlString;

void StlStringGrow(StlString *self, size_t capacity);                  /* 0x1ae01c: never smaller */
StlString *StlStringCreate(void);                                      /* 0x1ae074: "", NULL without memory */
StlString *StlStringCreateFrom(const char *text);                      /* 0x1ae0c4 */
StlString *StlStringCreateCopy(const StlString *other);                /* 0x1ae130 */
void StlStringDestroy(StlString *self);                                /* 0x1ae138 */
StlString *StlStringAssign(StlString *self, const char *text);         /* 0x1ae158 */
char StlStringAt(const StlString *self, size_t index);                 /* 0x1ae1a4: 0 behind the end */
char StlStringFront(const StlString *self);                            /* 0x1ae1bc */
char StlStringBack(const StlString *self);                             /* 0x1ae1d4 */
const char *StlStringText(const StlString *self);                      /* 0x1ae1f0 */
char *StlStringBegin(StlString *self);                                 /* 0x1ae1f8 */
char *StlStringEnd(StlString *self);                                   /* 0x1ae200 */
char *StlStringLast(StlString *self);                                  /* 0x1ae20c */
char *StlStringBeforeBegin(StlString *self);                           /* 0x1ae220 */
bool StlStringIsEmpty(const StlString *self);                          /* 0x1ae22c */
size_t StlStringLength(const StlString *self);                         /* 0x1ae23c */
void StlStringReserve(StlString *self, size_t capacity);               /* 0x1ae244 */
size_t StlStringCapacity(const StlString *self);                       /* 0x1ae248 */
void StlStringShrink(StlString *self);                                 /* 0x1ae250 */
void StlStringClear(StlString *self);                                  /* 0x1ae284 */
void StlStringInsert(StlString *self, size_t index, const char *text); /* 0x1ae298 */
void StlStringErase(StlString *self, size_t index, size_t count);      /* 0x1ae314 */
void StlStringPushBack(StlString *self, char c);                       /* 0x1ae364 */
void StlStringPopBack(StlString *self);                                /* 0x1ae3b4 */
void StlStringAppend(StlString *self, const char *text);               /* 0x1ae3d8 */
void StlStringResize(StlString *self, size_t length, char fill);       /* 0x1ae430 */
void StlStringSwap(StlString *a, StlString *b);                        /* 0x1ae48c */
void StlStringReplace(StlString *self, size_t index, size_t count, const char *text); /* 0x1ae4bc */
void StlStringTransform(const StlString *self, StlString *out, char (*change)(char));   /* 0x1ae564 */
/* The place of the first or last text, or of the first or last character that is (not) in chars. */
#define STL_STRING_NONE ((size_t)-1)
size_t StlStringFind(const StlString *self, const char *text, size_t from);            /* 0x1ae5cc */
size_t StlStringFindLast(const StlString *self, const char *text, size_t from);        /* 0x1ae5ec */
size_t StlStringFindFirstOf(const StlString *self, const char *chars, size_t from);    /* 0x1ae650 */
size_t StlStringFindLastOf(const StlString *self, const char *chars, size_t from);     /* 0x1ae698 */
size_t StlStringFindFirstNotOf(const StlString *self, const char *chars, size_t from); /* 0x1ae6dc */
size_t StlStringFindLastNotOf(const StlString *self, const char *chars, size_t from);  /* 0x1ae724 */
int StlStringCompare(StlString *self, const char *text);                               /* 0x1ae768: strcmp's result */
StlString *StlStringConcat(const StlString *a, const StlString *b);                    /* 0x1ae770: a new one */
int StlStringCompareString(const StlString *a, const StlString *b);                    /* 0x1ae790 */
int StlStringToInt(const StlString *self);                                             /* 0x1ae79c */
long StlStringToLong(const StlString *self);                                           /* 0x1ae7a4 */
long long StlStringToLongLong(const StlString *self);                                  /* 0x1ae7ac */
unsigned long StlStringToUnsignedLong(const StlString *self);                          /* 0x1ae7b4 */
unsigned long long StlStringToUnsignedLongLong(const StlString *self);                 /* 0x1ae7c4 */
float StlStringToFloat(const StlString *self);                                         /* 0x1ae7d4 */
double StlStringToDouble(const StlString *self);                                       /* 0x1ae7e0 */
long double StlStringToLongDouble(const StlString *self);                              /* 0x1ae7ec */
StlString *StlStringFromInt(int value);                                                /* 0x1ae7f8 */
void StlStringLog(const StlString *self);                                              /* 0x1ae830 */

#endif
