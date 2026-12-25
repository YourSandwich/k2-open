/* libncnn_yolov5.so of stock 1.1.8.0, 0x2be30-0x2cea4: files, folders and zip files. The names it exports are stock's, the others and the file's were
   chosen here. GPLv3. */
#pragma once
#include <ios>
#include <string>
#include <vector>

namespace cv2d {
std::string getRelativePath(const std::string& base, const std::string& path);
std::string getFileName(const std::string& path);
std::string getFilePath(const std::string& path);
bool createDirectories(const std::string& path);
std::string getBaseName(const std::string& path);
int getPIDbyName(const char* name);
std::string mergePath(const std::string& a, const std::string& b);
std::string mergePath(const std::vector<std::string>& parts);
void deleteFilesbyDirs(const std::string& folder);
unsigned int get_memory_usage();
unsigned int get_peak_memory_usage();
bool copyFile(const std::string& from, const std::string& to);
bool copyFolder(const std::string& from, const std::string& to);
bool zipDirectory(const std::string& folder, const std::string& zip);
std::string getFirstNLevels(const std::string& path, int levels);
int clearFileContent(const std::string& path);
void printMem(const char* label);
std::streampos getFileSize(const std::string& path);
std::string getCurrentTime();
std::string getCurrentDate();
}
