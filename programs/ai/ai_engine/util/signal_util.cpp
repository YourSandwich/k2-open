/* ai_engine of stock 1.1.8.0, 0x2582c-0x25f28: prints where the program was when a signal ends it. All names were chosen here. GPLv3. */
#include "signal_util.h"

#include <array>
#include <cstdlib>
#include <cstring>
#include <cxxabi.h>
#include <dlfcn.h>
#include <execinfo.h>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace util {

std::string backtrace_text(const size_t depth)
{
    void* frames[depth];
    Dl_info info;
    std::ostringstream out;
    size_t count = backtrace(frames, depth);
    char** symbols = backtrace_symbols(frames, count);
    for (size_t i = 0; i < count; i++) {
        std::string name;
        if (dladdr(frames[i], &info)) {
            int status = -1;
            char* plain = abi::__cxa_demangle(info.dli_sname, nullptr, nullptr, &status);
            if (plain != nullptr) {
                name = plain;
                free(plain);
            } else if (info.dli_sname != nullptr) {
                name = info.dli_sname;
            } else {
                name = "null";
            }
        } else {
            name = symbols == nullptr ? "null" : symbols[i];
        }
        out << '[' << std::setw(2) << i << "]: " << name << " <" << frames[i] << '>' << std::endl;
    }
    if (symbols != nullptr)
        free(symbols);
    if (count >= depth)
        out << "[truncated]" << std::endl;
    return out.str();
}

void SignalHandler(int number, siginfo_t*, void*)
{
    std::cerr << "Error: signal=" << number << "(" << strsignal(number) << "):\n" << backtrace_text(64) << std::endl;
    _Exit(1);
}

void handle_signals()
{
    struct sigaction action;
    action.sa_flags = SA_SIGINFO;
    action.sa_sigaction = SignalHandler;
    sigemptyset(&action.sa_mask);
    std::array<int, 6> numbers = {SIGSEGV, SIGABRT, SIGFPE, SIGILL, SIGBUS, SIGTERM};
    for (int number : numbers) {
        if (sigaction(number, &action, nullptr) == -1)
            std::cerr << "Error: cannot handle signal " << number << std::endl;
    }
}

}
