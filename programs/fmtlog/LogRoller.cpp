// The thread that rolls a full or old log file, packs it and removes the oldest ones.
#include "LogRoller.h"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem> // not used, but with it two functions lie as in stock
#include <vector>

#include "fmtlog.h"

struct LogFileInfo {
  std::string path;
  time_t modified;
};

LogRoller::LogRoller(const std::string &directory, const std::string &name)
    : directory(directory), name(name), running(true), interval(1), maxFileCount(10), mode(RollingMode::BySize),
      maxFileSize(20) {
  char command[256] = {0};
  snprintf(command, sizeof(command), "mkdir -p %s", directory.c_str());
  system(command);
  path = this->directory + "/" + this->name + ".log";
  fmtlog::setLogFile(path.c_str(), false);
  thread = std::thread(&LogRoller::rollLoop, this);
}

LogRoller::~LogRoller() {
  running = false;
  condition.notify_all();
  if (thread.joinable()) {
    thread.join();
  }
}

std::string LogRoller::baseName() const { return name; }

int LogRoller::setRollingInterval(uint8_t hours) {
  if (hours == 0) {
    return -1;
  }
  interval = hours;
  condition.notify_all();
  return 0;
}

void LogRoller::setMaxFileCount(uint8_t count) { maxFileCount = count; }

size_t LogRoller::getCurrentLogFileSize() {
  if (path.empty()) {
    return 0;
  }
  struct stat status;
  if (stat(path.c_str(), &status) != 0) {
    return 0;
  }
  return status.st_size;
}

bool LogRoller::needRollBySize() { return getCurrentLogFileSize() >= maxFileSize * 1024 * 1024; }

int LogRoller::setRollingMode(RollingMode newMode) {
  mode = newMode;
  condition.notify_all();
  return 0;
}

int LogRoller::setMaxFileSize(uint32_t megabytes) {
  if (megabytes == 0) {
    return -1;
  }
  maxFileSize = megabytes;
  return 0;
}

uint32_t LogRoller::getMaxFileSize() const { return maxFileSize; }

RollingMode LogRoller::getRollingMode() const { return mode; }

bool LogRoller::compressLogFile(const std::string &file) {
  if (file.empty()) {
    return false;
  }
  struct stat status;
  if (stat(file.c_str(), &status) != 0) {
    return false;
  }
  char command[512] = {0};
  snprintf(command, sizeof(command), "gzip -f \"%s\"", file.c_str());
  if (system(command) == 0) {
    system("sync");
    return true;
  }
  return false;
}

void LogRoller::renameLogFiles() {
  int count = maxFileCount;
  char from[4096] = {0};
  char to[4096] = {0};
  for (int i = count; i > 0; i--) {
    if (i == maxFileCount) {
      continue;
    }
    snprintf(from, sizeof(from), "%s.%d.gz", path.c_str(), i - 1);
    if (access(from, F_OK) == 0) {
      snprintf(to, sizeof(to), "%s.%d.gz", path.c_str(), i);
      rename(from, to);
    }
  }
}

void LogRoller::rollLog() {
  char number[20];
  strcpy(number, "0");
  std::string rolled = path + "." + number;
  fmtlog::closeLogFile();
  rename(path.c_str(), rolled.c_str());
  fmtlog::setLogFile(path.c_str(), false);
  system("sync");
  compressLogFile(rolled);
  renameLogFiles();
}

// Every file of the folder with the log's name in it counts, the open one too.
void LogRoller::cleanOldLogs() {
  std::vector<LogFileInfo> files;
  DIR *folder = opendir(directory.c_str());
  if (folder) {
    struct dirent *entry;
    while ((entry = readdir(folder)) != nullptr) {
      std::string file = entry->d_name;
      if (file.find(name) == std::string::npos) {
        continue;
      }
      std::string filePath = directory + "/" + file;
      struct stat status;
      if (stat(filePath.c_str(), &status) == 0 && S_ISREG(status.st_mode)) {
        files.push_back({filePath, status.st_mtime});
      }
    }
    closedir(folder);
  }
  std::sort(files.begin(), files.end(),
            [](const LogFileInfo &a, const LogFileInfo &b) { return a.modified < b.modified; });
  uint8_t keep = maxFileCount;
  if (files.size() > keep) {
    for (size_t i = 0; i < files.size() - keep; ++i) {
      remove(files[i].path.c_str());
    }
  }
  system("sync");
}

void LogRoller::rollLoop() {
  while (running) {
    if (mode == RollingMode::ByTime) {
      time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
      struct tm *local = localtime(&now);
      int hour = local->tm_hour;
      int hours = interval;
      int next = (hour / hours + 1) * hours;
      if (next >= 24) {
        next = 0;
      }
      int seconds = (next - hour) * 3600 - (local->tm_min * 60 + local->tm_sec);
      if (seconds <= 0) {
        seconds += 24 * 3600;
      }
      {
        std::unique_lock<std::mutex> lock(mutex);
        condition.wait_for(lock, std::chrono::seconds(seconds));
      }
      if (!running) {
        break;
      }
    } else {
      {
        std::unique_lock<std::mutex> lock(mutex);
        condition.wait_for(lock, std::chrono::seconds(60));
      }
      if (!running) {
        break;
      }
      if (!needRollBySize()) {
        continue;
      }
    }
    rollLog();
    cleanOldLogs();
  }
}
