/* The clocks and the time as text; the C files reach them through TimeUtils.h. GPLv3. */
#ifndef TIME_UTILS_HPP
#define TIME_UTILS_HPP

#include <string>

class TimeTool {
public:
    static long long systemSeconds();
    static long long systemMs();
    static long long systemUs();
    static long long steadyUs();
    static long long steadySeconds();
    static long long steadyMs();
    static long long start();
    static float elapsed(const unsigned long &start, const unsigned long &end);
    static std::string text(long long us, const std::string &format);
};

#endif
