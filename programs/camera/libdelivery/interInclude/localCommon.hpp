/* What several parts need: the number of the topics between libraries, the socket's name, the process's name. GPLv3. */
#ifndef LOCAL_COMMON_HPP
#define LOCAL_COMMON_HPP

#include <stdio.h>

#include <string>

/* Messages between two libraries; an application's topics lie below. */
enum SYSTEM_TOPICS { SYSTEM_TOPIC_EXPORT = 0x10000, SYSTEM_TOPIC_SUBSCRIBE, SYSTEM_TOPIC_UNSUBSCRIBE };

class localCommon {
public:
    static std::string get_process_name()
    {
        char name[256] = {0};
        FILE *file = fopen("/proc/self/comm", "r");
        if (file) {
            fgets(name, sizeof(name), file);
            fclose(file);
        }
        return std::string(name);
    }

    static std::string get_socket_path(unsigned int station)
    {
        const std::string prefix = "/tmp/delivery_socket";
        return prefix + std::to_string(station);
    }
};

#endif
