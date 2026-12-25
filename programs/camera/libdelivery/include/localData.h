/* One message: a topic and its bytes. The bytes belong to the message. GPLv3. */
#ifndef LOCAL_DATA_H
#define LOCAL_DATA_H

#include <string.h>

struct localData {
    localData(char *data, int length, unsigned int topic = 0)
    {
        this->data = data;
        this->length = length;
        this->topic = topic;
    }
    ~localData()
    {
        if (data)
            delete[] data;
    }

    /* Keeps the end of the message, which begins at rest. */
    void shorten(const char *rest, int length)
    {
        if (length < this->length && length != 0) {
            memmove(data, rest, length);
            this->length = length;
        }
    }

    unsigned int topic;
    int length;
    char *data;
};

#endif
