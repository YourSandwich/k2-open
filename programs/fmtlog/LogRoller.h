// Rolls one log file by size or by the hour in a thread of its own: <name>.log is closed, packed as <name>.log.0.gz,
// and the packed ones move up by one.
#ifndef LOG_ROLLER_H
#define LOG_ROLLER_H

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

enum class RollingMode { ByTime, BySize };

class LogRoller {
public:
  LogRoller(const std::string &directory, const std::string &name);
  virtual ~LogRoller();

  std::string baseName() const;
  int setRollingInterval(uint8_t hours);
  void setMaxFileCount(uint8_t count);
  size_t getCurrentLogFileSize();
  bool needRollBySize();
  int setRollingMode(RollingMode mode);
  int setMaxFileSize(uint32_t megabytes);
  uint32_t getMaxFileSize() const;
  RollingMode getRollingMode() const;
  bool compressLogFile(const std::string &file);
  void renameLogFiles();
  void rollLog();
  void cleanOldLogs();
  void rollLoop();

private:
  std::string directory;
  std::string name;
  std::string path;
  std::thread thread;
  std::atomic<bool> running;
  std::mutex mutex;
  std::condition_variable condition;
  std::atomic<uint8_t> interval; // hours
  std::atomic<uint8_t> maxFileCount;
  std::atomic<RollingMode> mode;
  std::atomic<uint32_t> maxFileSize; // megabytes
};

#endif
