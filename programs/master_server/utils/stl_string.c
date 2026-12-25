/* A growing string with the calls of C++'s std::string, in C. GPLv3. */
#include "stl_string.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "logc.h"

void StlStringGrow(StlString *self, size_t capacity)
{
    char *text;

    if (capacity <= self->capacity)
        return;
    text = realloc(self->text, capacity + 1);
    if (text != NULL) {
        self->text = text;
        self->capacity = capacity;
    } else {
        fprintf(stderr, "Memory reallocation failed\n");
        exit(1);
    }
}

StlString *StlStringCreate(void)
{
    StlString *self = malloc(sizeof(StlString));

    if (self == NULL)
        return NULL;
    self->text = malloc(1);
    if (self->text == NULL) {
        free(self);
        return NULL;
    }
    self->text[0] = '\0';
    self->length = 0;
    self->capacity = 0;
    return self;
}

StlString *StlStringCreateFrom(const char *text)
{
    StlString *self = malloc(sizeof(StlString));

    if (self != NULL) {
        size_t length = strlen(text);

        self->text = malloc(length + 1);
        if (self->text != NULL) {
            memcpy(self->text, text, length + 1);
            self->length = length;
            self->capacity = length;
        } else {
            free(self);
            self = NULL;
        }
    }
    return self;
}

StlString *StlStringCreateCopy(const StlString *other)
{
    return StlStringCreateFrom(other->text);
}

void StlStringDestroy(StlString *self)
{
    if (self != NULL) {
        free(self->text);
        free(self);
    }
}

StlString *StlStringAssign(StlString *self, const char *text)
{
    size_t length = strlen(text);

    if (length > self->capacity)
        StlStringGrow(self, length);
    memcpy(self->text, text, length + 1);
    self->length = length;
    return self;
}

char StlStringAt(const StlString *self, size_t index)
{
    return index < self->length ? self->text[index] : '\0';
}

char StlStringFront(const StlString *self)
{
    return self->length > 0 ? self->text[0] : '\0';
}

char StlStringBack(const StlString *self)
{
    return self->length > 0 ? self->text[self->length - 1] : '\0';
}

const char *StlStringText(const StlString *self)
{
    return self->text;
}

char *StlStringBegin(StlString *self)
{
    return self->text;
}

char *StlStringEnd(StlString *self)
{
    return self->text + self->length;
}

char *StlStringLast(StlString *self)
{
    return self->text + self->length - 1;
}

char *StlStringBeforeBegin(StlString *self)
{
    return self->text - 1;
}

bool StlStringIsEmpty(const StlString *self)
{
    return self->length == 0;
}

size_t StlStringLength(const StlString *self)
{
    return self->length;
}

void StlStringReserve(StlString *self, size_t capacity)
{
    StlStringGrow(self, capacity);
}

size_t StlStringCapacity(const StlString *self)
{
    return self->capacity;
}

void StlStringShrink(StlString *self)
{
    char *text;

    if (self->length < self->capacity) {
        text = realloc(self->text, self->length + 1);
        if (text != NULL) {
            self->text = text;
            self->capacity = self->length;
        }
    }
}

void StlStringClear(StlString *self)
{
    self->text[0] = '\0';
    self->length = 0;
}

void StlStringInsert(StlString *self, size_t index, const char *text)
{
    size_t length = strlen(text);

    if (self->length + length > self->capacity)
        StlStringGrow(self, self->length + length);
    memmove(self->text + index + length, self->text + index, self->length - index + 1);
    memcpy(self->text + index, text, length);
    self->length += length;
}

void StlStringErase(StlString *self, size_t index, size_t count)
{
    if (index + count > self->length)
        count = self->length - index;
    memmove(self->text + index, self->text + index + count, self->length - index - count + 1);
    self->length -= count;
}

void StlStringPushBack(StlString *self, char c)
{
    if (self->length + 1 > self->capacity)
        StlStringGrow(self, self->capacity == 0 ? 1 : self->capacity * 2);
    self->text[self->length] = c;
    self->text[++self->length] = '\0';
}

void StlStringPopBack(StlString *self)
{
    if (self->length > 0) {
        self->length--;
        self->text[self->length] = '\0';
    }
}

void StlStringAppend(StlString *self, const char *text)
{
    size_t length = strlen(text);

    if (self->length + length > self->capacity)
        StlStringGrow(self, self->length + length);
    memcpy(self->text + self->length, text, length + 1);
    self->length += length;
}

void StlStringResize(StlString *self, size_t length, char fill)
{
    if (length > self->length) {
        if (length > self->capacity)
            StlStringGrow(self, length);
        for (size_t i = self->length; i < length; i++)
            self->text[i] = fill;
    }
    self->text[length] = '\0';
    self->length = length;
}

void StlStringSwap(StlString *a, StlString *b)
{
    StlString kept = *a;

    *a = *b;
    *b = kept;
}

void StlStringReplace(StlString *self, size_t index, size_t count, const char *text)
{
    size_t length;

    if (index + count > self->length)
        count = self->length - index;
    length = strlen(text);
    if (length > count) {
        if (self->length + length - count > self->capacity)
            StlStringGrow(self, self->length + length - count);
        memmove(self->text + index + length, self->text + index + count, self->length - index - count + 1);
    } else {
        memmove(self->text + index + length, self->text + index + count, self->length - index - count + 1);
    }
    memcpy(self->text + index, text, length);
    self->length = self->length + length - count;
}

void StlStringTransform(const StlString *self, StlString *out, char (*change)(char))
{
    if (out->capacity < self->length)
        StlStringGrow(out, self->length);
    for (size_t i = 0; i < self->length; i++)
        out->text[i] = change(self->text[i]);
    out->text[self->length] = '\0';
    out->length = self->length;
}

size_t StlStringFind(const StlString *self, const char *text, size_t from)
{
    char *found = strstr(self->text + from, text);

    return found != NULL ? (size_t)(found - self->text) : STL_STRING_NONE;
}

size_t StlStringFindLast(const StlString *self, const char *text, size_t from)
{
    size_t length = strlen(text);

    if (self->length < length)
        return STL_STRING_NONE;
    for (size_t i = self->length - length; i >= from; i--) {
        if (strncmp(self->text + i, text, length) == 0)
            return i;
    }
    return STL_STRING_NONE;
}

size_t StlStringFindFirstOf(const StlString *self, const char *chars, size_t from)
{
    for (size_t i = from; i < self->length; i++) {
        if (strchr(chars, self->text[i]) != NULL)
            return i;
    }
    return STL_STRING_NONE;
}

size_t StlStringFindLastOf(const StlString *self, const char *chars, size_t from)
{
    for (size_t i = self->length - 1; i >= from; i--) {
        if (strchr(chars, self->text[i]) != NULL)
            return i;
    }
    return STL_STRING_NONE;
}

size_t StlStringFindFirstNotOf(const StlString *self, const char *chars, size_t from)
{
    for (size_t i = from; i < self->length; i++) {
        if (strchr(chars, self->text[i]) == NULL)
            return i;
    }
    return STL_STRING_NONE;
}

size_t StlStringFindLastNotOf(const StlString *self, const char *chars, size_t from)
{
    for (size_t i = self->length - 1; i >= from; i--) {
        if (strchr(chars, self->text[i]) == NULL)
            return i;
    }
    return STL_STRING_NONE;
}

int StlStringCompare(StlString *self, const char *text)
{
    return strcmp(self->text, text);
}

StlString *StlStringConcat(const StlString *a, const StlString *b)
{
    StlString *joined = StlStringCreateCopy(a);

    StlStringAppend(joined, b->text);
    return joined;
}

int StlStringCompareString(const StlString *a, const StlString *b)
{
    return strcmp(a->text, b->text);
}

int StlStringToInt(const StlString *self)
{
    return atoi(self->text);
}

long StlStringToLong(const StlString *self)
{
    return atol(self->text);
}

long long StlStringToLongLong(const StlString *self)
{
    return atoll(self->text);
}

unsigned long StlStringToUnsignedLong(const StlString *self)
{
    return strtoul(self->text, NULL, 10);
}

unsigned long long StlStringToUnsignedLongLong(const StlString *self)
{
    return strtoull(self->text, NULL, 10);
}

float StlStringToFloat(const StlString *self)
{
    return strtof(self->text, NULL);
}

double StlStringToDouble(const StlString *self)
{
    return strtod(self->text, NULL);
}

long double StlStringToLongDouble(const StlString *self)
{
    return strtold(self->text, NULL);
}

StlString *StlStringFromInt(int value)
{
    char text[12];

    snprintf(text, sizeof(text), "%d", value);
    return StlStringCreateFrom(text);
}

void StlStringLog(const StlString *self)
{
    logcImpl(1, "utils/stl_string.c:638", "stl_string: \"%s\", Size: %zu, Capacity: %zu\n", self->text, self->length,
             self->capacity);
}
