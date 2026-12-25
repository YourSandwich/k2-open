/* ai_engine of stock 1.1.8.0, 0x21a58-0x236b8: files and folders. All names were chosen here. GPLv3. */
#include "file_util.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <iterator>
#include <sys/stat.h>
#include <unistd.h>

namespace util {
namespace file {

bool exists(const std::string& path)
{
    int result = access(path.c_str(), F_OK);
    return result == 0;
}

bool read_text(const std::string& path, std::string& text)
{
    try {
        std::ifstream file(path);
        if (file) {
            text = std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
            return true;
        }
        printf("open failed, %s", path.c_str());
    } catch (const std::exception& error) {
        printf("catch exception: %s", error.what());
    }
    return false;
}

bool read_lines(const std::string& path, const std::function<void(const std::string&)>& take)
{
    try {
        std::ifstream file(path);
        if (file) {
            std::string line;
            while (std::getline(file, line))
                take(line);
            return true;
        }
        printf("open failed, %s", path.c_str());
    } catch (const std::exception& error) {
        printf("catch exception: %s", error.what());
    }
    return false;
}

bool write_text(const std::string& path, const std::string& text, bool sync)
{
    return write(path.c_str(), text.data(), text.size(), sync);
}

bool append_text(const std::string& path, const std::string& text, bool sync)
{
    return append(path.c_str(), text.data(), text.size(), sync);
}

bool read_binary(const std::string& path, std::string& data)
{
    return read_text(path, data);
}

bool write_binary(const std::string& path, const std::string& data, bool sync)
{
    return write(path.c_str(), data.data(), data.size(), sync);
}

bool write(const char* path, const void* data, size_t size, bool sync)
{
    int flags = O_WRONLY | O_CREAT | O_TRUNC;
    if (sync)
        flags |= O_SYNC;
    int file = open(path, flags, S_IRUSR | S_IWUSR);
    if (file >= 0) {
        ssize_t written = ::write(file, data, size);
        close(file);
        if (written == (ssize_t)size)
            return true;
        if (written == -1)
            printf("write errno:%d, %s", errno, strerror(errno));
        else
            printf("wsize:%d, size:%d", written, size);
    } else {
        printf("open %s failed, %d, %s", path, errno, strerror(errno));
    }
    return false;
}

bool append(const char* path, const void* data, size_t size, bool sync)
{
    int flags = O_WRONLY | O_CREAT | O_APPEND;
    if (sync)
        flags |= O_SYNC;
    int file = open(path, flags, S_IRUSR | S_IWUSR);
    if (file >= 0) {
        ssize_t written = ::write(file, data, size);
        close(file);
        if (written == (ssize_t)size)
            return true;
        if (written == -1)
            printf("write errno:%d, %s", errno, strerror(errno));
        else
            printf("wsize:%d, size:%d", written, size);
    } else {
        printf("open %s failed, %d, %s", path, errno, strerror(errno));
    }
    return false;
}

bool remove(const std::string& path, bool log)
{
    int result = unlink(path.c_str());
    if (result == 0)
        return true;
    if (errno != ENOENT && log)
        printf("errno:%d (%s)", errno, strerror(errno));
    return false;
}

bool create_symbolic_link(const std::string& target, const std::string& path, bool log)
{
    int result = symlink(target.c_str(), path.c_str());
    if (result == 0)
        return true;
    if (log)
        printf("errno:%d (%s)", errno, strerror(errno));
    return false;
}

bool create_hard_link(const std::string& target, const std::string& path, bool log)
{
    int result = link(target.c_str(), path.c_str());
    if (result == 0)
        return true;
    if (log)
        printf("errno:%d (%s)", errno, strerror(errno));
    return false;
}

bool is_directory(const std::string& path)
{
    struct stat info;
    return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}

bool create_directories(const std::string& path, bool log)
{
    if (path.empty()) {
        if (log)
            printf("origin_dir_path is empty");
        return false;
    }
    if (is_directory(path))
        return true;
    std::string dir;
    dir.reserve(path.size());
    for (char c : path) {
        if (dir.empty() || c != '/' || dir.back() != '/')
            dir.push_back(c);
    }
    if (dir.back() != '/')
        dir.push_back('/');
    for (size_t i = 1; i < dir.size(); i++) {
        if (dir.at(i) == '/') {
            dir.at(i) = '\0';
            struct stat info;
            if (stat(dir.c_str(), &info) != 0) {
                if (errno == ENOENT) {
                    if (mkdir(dir.c_str(), 0775) != 0) {
                        if (log)
                            printf("mkdir(%s) fail, errno:%d, %s", dir.c_str(), errno, strerror(errno));
                        return false;
                    }
                } else {
                    if (log)
                        printf("stat(%s) fail, errno:%d, %s", dir.c_str(), errno, strerror(errno));
                    return false;
                }
            } else if (!S_ISDIR(info.st_mode)) {
                if (log)
                    printf("inode %s is not directory", dir.c_str());
                return false;
            }
            dir.at(i) = '/';
        }
    }
    return true;
}

bool remove_directory(const std::string& path, bool keep)
{
    DIR* dir = opendir(path.c_str());
    if (dir == nullptr) {
        if (errno == ENOENT)
            printf("directory %s does not exist", path.c_str());
        else
            printf("open directory %s fail, errno:%d, %s", path.c_str(), errno, strerror(errno));
        return false;
    }
    bool removed = true;
    struct dirent* entry = nullptr;
    while ((entry = readdir(dir)) != nullptr) {
        std::string name(entry->d_name);
        if (name == "." || name == "..")
            continue;
        std::string inner = path + '/' + name;
        struct stat info;
        if (stat(inner.c_str(), &info) == 0) {
            if (S_ISDIR(info.st_mode)) {
                if (!remove_directory(inner, keep))
                    removed = false;
            } else if (::remove(inner.c_str()) != 0) {
                printf("removing file %s fail, errno:%d, %s", inner.c_str(), errno, strerror(errno));
                removed = false;
            }
        } else {
            printf("getting state of %s fail, errno:%d, %s", inner.c_str(), errno, strerror(errno));
            removed = false;
        }
    }
    if (!keep) {
        if (rmdir(path.c_str()) != 0) {
            printf("removing directory %s fail, errno:%d, %s", path.c_str(), errno, strerror(errno));
            removed = false;
        }
    }
    closedir(dir);
    return removed;
}

std::string file_name(const std::string& path)
{
    size_t slash = path.find_last_of('/');
    return path.substr(slash + 1);
}

std::string directory_name(const std::string& path)
{
    size_t start = path.find_first_not_of("\t ");
    size_t end = path.find_last_of('/');
    if (start == std::string::npos || end == std::string::npos)
        return ".";
    if (start == end)
        return "/";
    return path.substr(start, end - start);
}

}
}
