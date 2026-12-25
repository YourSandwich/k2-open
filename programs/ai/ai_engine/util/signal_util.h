/* ai_engine of stock 1.1.8.0, 0x2582c-0x25f28: prints where the program was when a signal ends it. All names were chosen here. GPLv3. */
#pragma once

#include <csignal>
#include <string>

namespace util {

std::string backtrace_text(size_t depth);
void SignalHandler(int number, siginfo_t* info, void* context);
void handle_signals();

}
