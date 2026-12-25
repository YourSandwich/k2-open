/* The way back to the station that sent a message. GPLv3. */
#ifndef REPLY_CHANNEL_H
#define REPLY_CHANNEL_H

#include <string>

class replyChannel {
public:
    virtual ~replyChannel() = default;
    virtual bool reply(unsigned short topic, const char *data, int length) = 0;
    virtual bool reply(unsigned short topic, const std::string &data) = 0;

    unsigned short station; /* the other side's number, once it is known */
};

#endif
