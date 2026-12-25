/* Files and folders for the C++ files; utils/FileSystem.cpp hands them to the C files. GPLv3. */
#include "fs.hpp"

#include <dirent.h>
#include <errno.h>
#include <exception>
#include <fcntl.h>
#include <fstream>
#include <iterator>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "logc.h"

class ScopeGuard
{
  public:
    explicit ScopeGuard(const std::function<void()> &leave) : leave(leave)
    {
    }
    ~ScopeGuard()
    {
        if (leave) {
            leave();
        }
    }

  private:
    std::function<void()> leave;
};

bool FileExists(const std::string &path)
{
    return access(path.c_str(), F_OK) == 0;
}

bool ReadTextFile(const std::string &path, std::string &text)
{
    try {
        std::ifstream file(path);
        if (!file.fail()) {
            text = std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
            return true;
        }
        logcImpl(1, "cpp_tool/fs.cpp:49", "open failed, %s", path.c_str());
    } catch (const std::exception &error) {
        logcImpl(1, "cpp_tool/fs.cpp:54", "catch exception: %s", error.what());
    }
    return false;
}

bool ReadEachLineFromTextFile(const std::string &path, const std::function<void(const std::string &)> &take)
{
    try {
        std::ifstream file(path);
        if (!file.fail()) {
            std::string line;
            while (std::getline(file, line)) {
                take(line);
            }
            return true;
        }
        logcImpl(1, "cpp_tool/fs.cpp:73", "open failed, %s", path.c_str());
    } catch (const std::exception &error) {
        logcImpl(1, "cpp_tool/fs.cpp:78", "catch exception: %s", error.what());
    }
    return false;
}

bool ReadBinaryFile(const std::string &path, std::string &data)
{
    return ReadTextFile(path, data);
}

bool WriteFile(const char *path, const void *data, size_t size, bool sync)
{
    int flags = O_WRONLY | O_CREAT | O_TRUNC;
    if (sync) {
        flags |= O_SYNC;
    }
    int fd = open(path, flags, S_IRUSR | S_IWUSR);
    if (fd >= 0) {
        ScopeGuard guard([fd]() { close(fd); });
        ssize_t written = write(fd, data, size);
        if (written == (ssize_t)size) {
            return true;
        }
        if (written == -1) {
            int error = errno;
            logcImpl(1, "cpp_tool/fs.cpp:125", "write errno:%d, %s", error, strerror(error));
        } else {
            logcImpl(1, "cpp_tool/fs.cpp:127", "wsize:%d, size:%d", written, size);
        }
    } else {
        int error = errno;
        logcImpl(1, "cpp_tool/fs.cpp:130", "open %s failed, %d, %s", path, error, strerror(error));
    }
    return false;
}

bool AppendFile(const char *path, const void *data, size_t size, bool sync)
{
    int flags = O_WRONLY | O_CREAT | O_APPEND;
    if (sync) {
        flags |= O_SYNC;
    }
    int fd = open(path, flags, S_IRUSR | S_IWUSR);
    if (fd >= 0) {
        ScopeGuard guard([fd]() { close(fd); });
        ssize_t written = write(fd, data, size);
        if (written == (ssize_t)size) {
            return true;
        }
        if (written == -1) {
            int error = errno;
            logcImpl(1, "cpp_tool/fs.cpp:152", "write errno:%d, %s", error, strerror(error));
        } else {
            logcImpl(1, "cpp_tool/fs.cpp:154", "wsize:%d, size:%d", written, size);
        }
    } else {
        int error = errno;
        logcImpl(1, "cpp_tool/fs.cpp:157", "open %s failed, %d, %s", path, error, strerror(error));
    }
    return false;
}

bool WriteTextFile(const std::string &path, const std::string &text, bool sync)
{
    return WriteFile(path.c_str(), text.data(), text.size(), sync);
}

bool AppendTextFile(const std::string &path, const std::string &text, bool sync)
{
    return AppendFile(path.c_str(), text.data(), text.size(), sync);
}

bool WriteBinaryFile(const std::string &path, const std::string &data, bool sync)
{
    return WriteTextFile(path, data, sync);
}

bool RemoveFile(const std::string &path, bool log)
{
    if (unlink(path.c_str()) == 0) {
        return true;
    }
    int error = errno;
    if (error != ENOENT && log) {
        logcImpl(1, "cpp_tool/fs.cpp:169", "errno:%d (%s)", error, strerror(error));
    }
    return false;
}

bool CreateSymbolicLink(const std::string &target, const std::string &path, bool log)
{
    if (symlink(target.c_str(), path.c_str()) == 0) {
        return true;
    }
    if (log) {
        int error = errno;
        logcImpl(1, "cpp_tool/fs.cpp:180", "errno:%d (%s)", error, strerror(error));
    }
    return false;
}

bool CreateHardLink(const std::string &target, const std::string &path, bool log)
{
    if (link(target.c_str(), path.c_str()) == 0) {
        return true;
    }
    if (log) {
        int error = errno;
        logcImpl(1, "cpp_tool/fs.cpp:191", "errno:%d (%s)", error, strerror(error));
    }
    return false;
}

bool IsDirectory(const std::string &path)
{
    struct stat info;
    return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}

bool CreateDirectories(const std::string &path, bool log)
{
    if (path.empty()) {
        if (log) {
            logcImpl(1, "cpp_tool/fs.cpp:207", "origin_dir_path is empty");
        }
        return false;
    }
    if (IsDirectory(path)) {
        return true;
    }
    std::string dir;
    dir.reserve(path.size());
    for (char c : path) {
        if (dir.empty() || c != '/' || dir.back() != '/') {
            dir.push_back(c);
        }
    }
    if (dir.back() != '/') {
        dir.push_back('/');
    }
    for (size_t i = 1; i < dir.size(); i++) {
        if (dir.at(i) != '/') {
            continue;
        }
        dir.at(i) = 0;
        struct stat info;
        if (stat(dir.c_str(), &info) != 0) {
            if (errno == ENOENT) {
                if (mkdir(dir.c_str(), 0775) != 0) {
                    if (log) {
                        int error = errno;
                        logcImpl(1, "cpp_tool/fs.cpp:240", "mkdir(%s) fail, errno:%d, %s", dir.c_str(), error,
                                 strerror(error));
                    }
                    return false;
                }
            } else {
                if (log) {
                    int error = errno;
                    logcImpl(1, "cpp_tool/fs.cpp:247", "stat(%s) fail, errno:%d, %s", dir.c_str(), error,
                             strerror(error));
                }
                return false;
            }
        } else if (!S_ISDIR(info.st_mode)) {
            if (log) {
                logcImpl(1, "cpp_tool/fs.cpp:256", "inode %s is not directory", dir.c_str());
            }
            return false;
        }
        dir.at(i) = '/';
    }
    return true;
}

bool RemoveDirectory(const std::string &path, bool keep)
{
    DIR *dir = opendir(path.c_str());
    if (dir == NULL) {
        int error = errno;
        if (error == ENOENT) {
            logcImpl(1, "cpp_tool/fs.cpp:276", "directory %s does not exist", path.c_str());
        } else {
            logcImpl(1, "cpp_tool/fs.cpp:280", "open directory %s fail, errno:%d, %s", path.c_str(), error,
                     strerror(error));
        }
        return false;
    }
    ScopeGuard guard([dir]() { closedir(dir); });
    bool removed = true;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        std::string name(entry->d_name);
        if (name == "." || name == "..") {
            continue;
        }
        std::string inner = path + '/' + name;
        struct stat info;
        if (stat(inner.c_str(), &info) == 0) {
            if (S_ISDIR(info.st_mode)) {
                if (!RemoveDirectory(inner, keep)) {
                    removed = false;
                }
            } else if (remove(inner.c_str()) != 0) {
                logcImpl(1, "cpp_tool/fs.cpp:318", "removing file %s fail, errno:%d, %s", inner.c_str(), errno,
                         strerror(errno));
                removed = false;
            }
        } else {
            logcImpl(1, "cpp_tool/fs.cpp:326", "getting state of %s fail, errno:%d, %s", inner.c_str(), errno,
                     strerror(errno));
            removed = false;
        }
    }
    if (!keep && rmdir(path.c_str()) != 0) {
        logcImpl(1, "cpp_tool/fs.cpp:336", "removing directory %s fail, errno:%d, %s", path.c_str(), errno,
                 strerror(errno));
        removed = false;
    }
    return removed;
}

std::string GetFileName(const std::string &path)
{
    return path.substr(path.rfind('/') + 1);
}

std::string GetDirectoryName(const std::string &path)
{
    size_t start = path.find_first_not_of("\t ");
    size_t end = path.rfind('/');
    if (start == std::string::npos || end == std::string::npos) {
        return ".";
    }
    if (start == end) {
        return "/";
    }
    return path.substr(start, end - start);
}

bool IsDirectoryEmpty(const char *path)
{
    DIR *dir = opendir(path);
    if (dir == NULL) {
        logcImpl(3, "cpp_tool/fs.cpp:384", "IsDirectoryEmpty Error opening directory");
        return false;
    }
    bool isEmpty = true;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        const char *name = entry->d_name;
        if (name[0] == '.' && name[1] == 0) {
            continue;
        }
        if (name[0] == '.' && (name[1] | name[2] << 8) == '.') {
            continue;
        }
        isEmpty = false;
        break;
    }
    closedir(dir);
    logcImpl(1, "cpp_tool/fs.cpp:405", "IsDirectoryEmpty path[%s] is_empty[%d]", path, isEmpty);
    return isEmpty;
}

int CountFiles(const char *path, const char *suffix)
{
    DIR *dir = opendir(path);
    if (dir == NULL) {
        perror("Failed to open directory");
        return -1;
    }
    int count = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_type != DT_REG) {
            continue;
        }
        char *dot = strrchr(entry->d_name, '.');
        if (dot != NULL && strcmp(dot, suffix) == 0) {
            count++;
        }
    }
    closedir(dir);
    return count;
}
