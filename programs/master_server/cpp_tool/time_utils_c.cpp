/* The clocks of time_utils.cpp as a table of functions for the C files. master-server 1.1.8.0's untagged file at
 * 0x1af380-0x1af568, 1:1 reference; its name is ours. GPLv3. */
#include "TimeUtils.h"

#include <string>

#include "time_utils.hpp"

static long long SystemSeconds(TimeUtils *)
{
    return TimeTool::systemSeconds();
}

static long long SystemMs(TimeUtils *)
{
    return TimeTool::systemMs();
}

static long long SystemUs(TimeUtils *)
{
    return TimeTool::systemUs();
}

static long long SteadyUs(TimeUtils *)
{
    return TimeTool::steadyUs();
}

static long long SteadySeconds(TimeUtils *)
{
    return TimeTool::steadySeconds();
}

static unsigned long long NowMs(TimeUtils *)
{
    return TimeTool::steadyMs();
}

static long long Start(TimeUtils *)
{
    return TimeTool::start();
}

static float Elapsed(TimeUtils *, unsigned long start, unsigned long end)
{
    return TimeTool::elapsed(start, end);
}

static const char *Text(TimeUtils *, long long us, const char *format)
{
    static thread_local std::string text;
    text = TimeTool::text(us, format);
    return text.c_str();
}

TimeUtils *TimeUtilsCreate(void)
{
    TimeUtils *utils = new TimeUtils;
    utils->systemSeconds = SystemSeconds;
    utils->systemMs = SystemMs;
    utils->systemUs = SystemUs;
    utils->steadyUs = SteadyUs;
    utils->steadySeconds = SteadySeconds;
    utils->nowMs = NowMs;
    utils->start = Start;
    utils->elapsed = Elapsed;
    utils->text = Text;
    return utils;
}

void TimeUtilsDestroy(TimeUtils *utils)
{
    delete utils;
}
