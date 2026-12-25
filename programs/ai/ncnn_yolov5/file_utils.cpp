/* libncnn_yolov5.so of stock 1.1.8.0, 0x2be30-0x2cea4: files, folders and zip files. The names it exports are stock's, the others and the file's were
   chosen here. GPLv3. */
#include "file_utils.h"
#include "sscanf_c99.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <libgen.h>
#include <sstream>
#include <sys/stat.h>

#include <mz.h>
#include <mz_strm.h>
#include <mz_zip.h>
#include <mz_zip_rw.h>

namespace cv2d {

std::string getRelativePath(const std::string& base, const std::string& path)
{
    size_t pos = path.find(base);
    if (pos == std::string::npos)
        return path;
    std::string relative = path.substr(pos + base.size());
    if (!relative.empty() && (relative[0] == '/' || relative[0] == '\\'))
        relative.erase(0, 1);
    return relative;
}

std::string getFileName(const std::string& path)
{
    size_t pos = path.find_last_of("\\/");
    if (pos != std::string::npos)
        return path.substr(pos + 1);
    return path;
}

std::string getFilePath(const std::string& path)
{
    size_t pos = path.find_last_of("\\/");
    if (pos != std::string::npos)
        return path.substr(0, pos);
    return ".";
}

// Makes the folder a file lies in: the part behind the last slash is not made.
bool createDirectories(const std::string& path)
{
    std::string folder = getFilePath(path);
    size_t pos = 0;
    do {
        pos = folder.find_first_of("/\\", pos + 1);
        std::string part = folder.substr(0, pos);
        if (!part.empty()) {
            struct stat info;
            if (stat(part.c_str(), &info) != 0) {
                if (mkdir(part.c_str(), 0755) != 0) {
                    std::cerr << "createDirectory: Failed to create directory: " << part << std::endl;
                    return false;
                }
            } else if (!(info.st_mode & S_IFDIR)) {
                std::cerr << part << "createDirectory: exists but is not a directory! " << std::endl;
                return false;
            }
        }
    } while (pos != std::string::npos);
    return true;
}

std::string getBaseName(const std::string& path)
{
    char* copy = strdup(path.c_str());
    std::string name = basename(copy);
    free(copy);
    return name;
}

int getPIDbyName(const char* name)
{
    char command[256];
    snprintf(command, sizeof(command), "pgrep -f %s", name);
    FILE* pipe = popen(command, "r");
    if (pipe == nullptr) {
        perror("popen");
        return -1;
    }
    char line[10];
    if (fgets(line, sizeof(line), pipe) != nullptr) {
        pclose(pipe);
        return atoi(line);
    }
    pclose(pipe);
    return -1;
}

std::string mergePath(const std::string& a, const std::string& b)
{
    std::string path = a;
    if (!path.empty() && path.back() != '/')
        path.push_back('/');
    std::string rest = b;
    if (!rest.empty() && rest[0] == '/')
        rest = rest.substr(1);
    if (rest.find("./") == 0)
        rest = rest.substr(2);
    path += rest;
    size_t pos;
    while ((pos = path.find("//")) != std::string::npos)
        path.replace(pos, 2, "/");
    return path;
}

std::string mergePath(const std::vector<std::string>& parts)
{
    if (parts.empty())
        return "";
    std::string path = parts[0];
    for (size_t i = 1; i < parts.size(); i++)
        path = mergePath(path, parts[i]);
    return path;
}

void deleteFilesbyDirs(const std::string& folder)
{
    DIR* dir = opendir(folder.c_str());
    if (dir == nullptr)
        return;
    while (dirent* entry = readdir(dir)) {
        std::string path = folder + "/" + entry->d_name;
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        struct stat info;
        if (stat(path.c_str(), &info) == 0) {
            if (S_ISDIR(info.st_mode))
                deleteFilesbyDirs(path);
            else if (S_ISREG(info.st_mode))
                remove(path.c_str());
        }
    }
    closedir(dir);
}

unsigned int get_memory_usage()
{
    char line[128] = {0};
    unsigned int kb = 0;
    FILE* file = fopen("/proc/self/status", "r");
    if (file == nullptr)
        return 0;
    while (fgets(line, sizeof(line), file) != nullptr) {
        if (SscanfC99(line, "VmRSS: %u kB", &kb) == 1)
            break;
    }
    fclose(file);
    return kb;
}

unsigned int get_peak_memory_usage()
{
    char line[128] = {0};
    unsigned int kb = 0;
    FILE* file = fopen("/proc/self/status", "r");
    if (file == nullptr)
        return 0;
    while (fgets(line, sizeof(line), file) != nullptr) {
        if (SscanfC99(line, "VmHWM: %u kB", &kb) == 1)
            break;
    }
    fclose(file);
    return kb;
}

bool copyFile(const std::string& from, const std::string& to)
{
    std::ifstream in(from, std::ios::binary);
    if (!in)
        return false;
    std::ofstream out(to, std::ios::binary);
    if (!out)
        return false;
    out << in.rdbuf();
    return true;
}

bool copyFolder(const std::string& from, const std::string& to)
{
    DIR* dir = opendir(from.c_str());
    if (dir == nullptr) {
        std::cerr << "Failed to open source directory: " << from << std::endl;
        return false;
    }
    mkdir(to.c_str(), 0755);
    while (dirent* entry = readdir(dir)) {
        std::string name = entry->d_name;
        if (name == "." || name == "..")
            continue;
        std::string from_path = from + "/" + name;
        std::string to_path = to + "/" + name;
        struct stat info;
        if (stat(from_path.c_str(), &info) == 0 && S_ISREG(info.st_mode)) {
            if (!copyFile(from_path, to_path))
                std::cerr << "Failed to copy: " << from_path << std::endl;
        }
    }
    closedir(dir);
    return true;
}

bool zipDirectory(const std::string& folder, const std::string& zip)
{
    void* writer = mz_zip_writer_create();
    if (mz_zip_writer_open_file(writer, zip.c_str(), 0, 0) != MZ_OK) {
        printf("Failed to open zip file: %s\n", zip.c_str());
        return false;
    }
    std::string root = folder;
    if (!root.empty() && root.back() == '/')
        root.pop_back();
    size_t pos = root.rfind('/');
    if (pos != std::string::npos)
        root = root.substr(0, pos);
    else
        root = ".";
    if (mz_zip_writer_add_path(writer, folder.c_str(), root.c_str(), 0, 0) != MZ_OK) {
        printf("Failed to add path to zip: %s (root: %s)\n", folder.c_str(), root.c_str());
        return false;
    }
    if (mz_zip_writer_close(writer) != MZ_OK) {
        printf("Failed to close zip file\n");
        return false;
    }
    mz_zip_writer_delete(&writer);
    return true;
}

std::string getFirstNLevels(const std::string& path, int levels)
{
    if (levels <= 0)
        return "";
    int slashes = 0;
    for (size_t i = 0; i < path.size(); i++) {
        if (path[i] == '/' && slashes++ == levels)
            return path.substr(0, i);
    }
    return path;
}

int clearFileContent(const std::string& path)
{
    std::ofstream file(path, std::ios::trunc);
    if (!file.is_open()) {
        std::cerr << "Failed to clear file: " << path << std::endl;
        return -1;
    }
    file.close();
    return 0;
}

void printMem(const char* label)
{
    unsigned int used = get_memory_usage();
    unsigned int peak = get_peak_memory_usage();
    std::cout << "[mem] " << label << "  VmRSS=" << used / 1024.0 << " MB" << "  VmHWM=" << peak / 1024.0 << " MB" << std::endl;
}

std::streampos getFileSize(const std::string& path)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    return file.tellg();
}

std::string getCurrentTime()
{
    using namespace std::chrono;
    auto ms = duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
    return std::to_string(ms);
}

std::string getCurrentDate()
{
    std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm day;
    localtime_r(&now, &day);
    std::ostringstream text;
    text << std::put_time(&day, "%Y%m%d");
    return text.str();
}

}
