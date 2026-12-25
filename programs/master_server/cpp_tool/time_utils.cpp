/* The clocks and the time as text. master-server 1.1.8.0's untagged file at 0x1af568, 1:1 reference; its name is ours.
 * GPLv3. */
#include "time_utils.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

using namespace std::chrono;

long long TimeTool::systemSeconds()
{
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

long long TimeTool::systemMs()
{
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

long long TimeTool::systemUs()
{
    return duration_cast<microseconds>(system_clock::now().time_since_epoch()).count();
}

long long TimeTool::steadyUs()
{
    return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
}

long long TimeTool::steadySeconds()
{
    return duration_cast<seconds>(steady_clock::now().time_since_epoch()).count();
}

long long TimeTool::steadyMs()
{
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

long long TimeTool::start()
{
    return steadyUs();
}

float TimeTool::elapsed(const unsigned long &start, const unsigned long &end)
{
    return static_cast<long long>(end) - static_cast<long long>(start);
}

std::string TimeTool::text(long long us, const std::string &format)
{
    system_clock::time_point point{microseconds(us)};
    std::time_t now = system_clock::to_time_t(point);
    std::tm local = *std::localtime(&now);
    std::ostringstream out;
    out << std::put_time(&local, format.c_str());
    auto ms = duration_cast<milliseconds>(point.time_since_epoch()) % 1000;
    out << "." << std::setfill('0') << std::setw(3) << ms.count();
    return out.str();
}
