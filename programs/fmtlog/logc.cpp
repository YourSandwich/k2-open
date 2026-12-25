// The logger's interface for C: one log file, formatted as printf does, written by fmtlog.
#include "logc.h"

#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "LogRoller.h"
#include "fmtlog.h"

static char message[4096];
static std::unique_ptr<LogRoller> roller;

// Called by a thread that finds its queue full: the polling thread is woken, every 10 ms at most.
void queueFullCallback(void *) {
  static auto last = std::chrono::steady_clock::now();
  static std::atomic_flag busy = ATOMIC_FLAG_INIT;
  if (busy.test_and_set()) {
    return;
  }
  auto now = std::chrono::steady_clock::now();
  if (now - last > std::chrono::milliseconds(10)) {
    fmtlog::notifyForcePolling();
    last = now;
  }
  busy.clear();
}

void logcSetFileName(const char *directory, const char *name) {
  if (!directory || !name) {
    perror("filename is null");
    return;
  }
  if (!roller) {
    roller = std::make_unique<LogRoller>(directory, name);
  }
}

void logcSetHeaderPattern(const char *pattern) { fmtlog::setHeaderPattern(pattern); }

void logcSetLogLevel(int level) { fmtlog::setLogLevel((fmtlog::LogLevel)level); }

void logcSetThreadName(const char *name) { fmtlog::setThreadName(name); }

void logcStartPollingThread(int64_t intervalNs) {
  fmtlog::setLogQFullCB(queueFullCallback, nullptr);
  fmtlog::startPollingThread(intervalNs);
}

void logcStopPollingThread(void) { fmtlog::stopPollingThread(); }

void logcImpl(int level, const char *location, const char *format, ...) {
  if (!fmtlog::checkLogLevel((fmtlog::LogLevel)level)) {
    return;
  }
  va_list arguments;
  va_start(arguments, format);
  vsnprintf(message, sizeof(message), format, arguments);
  va_end(arguments);
  std::string text(message, strlen(message));
  static uint32_t logId = 0;
  if (!logId) {
    fmtlogWrapper<>::impl.log(logId, fmtlogWrapper<>::impl.tscns.rdtsc(), location, (fmtlog::LogLevel)level, "{:?}", "register logid");
  }
  fmtlogWrapper<>::impl.logOnce(location, (fmtlog::LogLevel)level, "{:s}", text.c_str());
  if (!fmtlog::isRunningPollingThread()) {
    fmtlog::poll(true);
  }
}

void logcPoll(bool forceFlush) { fmtlog::poll(forceFlush); }

void logcSetFlushBufSize(uint32_t bytes) { fmtlog::setFlushBufSize(bytes); }

int logcSetRollingRule(uint8_t hours, uint8_t count) {
  if (!roller) {
    return -1;
  }
  roller->setMaxFileCount(count);
  return roller->setRollingInterval(hours);
}

void logcSetSingleLogFileSize(uint32_t megabytes) {
  if (roller) {
    roller->setMaxFileSize(megabytes);
  }
}

void logcSetLogFileNum(int count) {
  if (roller) {
    roller->setMaxFileCount(count);
  }
}
