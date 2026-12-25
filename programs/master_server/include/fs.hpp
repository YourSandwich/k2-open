/* cpp_tool/fs.cpp of master-server 1.1.8.0: files and folders for the C++ files, each by stock entry. WriteFile, AppendFile,
 * RemoveDirectory, IsDirectoryEmpty and ReadEachLineFromTextFile are stock's names, the others are made up. GPLv3. */
#ifndef FS_HPP
#define FS_HPP

#include <functional>
#include <string>

extern "C" {
bool FileExists(const std::string &path); /* 0x1b10e4 */
bool ReadTextFile(const std::string &path, std::string &text);   /* 0x1b1d54 */
bool ReadBinaryFile(const std::string &path, std::string &data); /* 0x1b1e80 */
bool ReadEachLineFromTextFile(const std::string &path, const std::function<void(const std::string &)> &take); /* 0x1b1100 */

/* sync: the data is on the disk when the call returns. */
bool WriteFile(const char *path, const void *data, size_t size, bool sync);          /* 0x1b17d4 */
bool WriteTextFile(const std::string &path, const std::string &text, bool sync);     /* 0x1b191c */
bool WriteBinaryFile(const std::string &path, const std::string &data, bool sync);   /* 0x1b192c */
bool AppendFile(const char *path, const void *data, size_t size, bool sync);         /* 0x1b1930 */
bool AppendTextFile(const std::string &path, const std::string &text, bool sync);    /* 0x1b1a78 */

/* log: a failure gets a line in the log. */
bool RemoveFile(const std::string &path, bool log);                                  /* 0x1b1240 */
bool CreateSymbolicLink(const std::string &target, const std::string &path, bool log); /* 0x1b12ac */
bool CreateHardLink(const std::string &target, const std::string &path, bool log);   /* 0x1b1314 */

bool IsDirectory(const std::string &path);                  /* 0x1b137c */
bool CreateDirectories(const std::string &path, bool log);  /* 0x1b13b4: with all folders above it */
bool RemoveDirectory(const std::string &path, bool keep);   /* 0x1b1a88: all in it, and itself unless keep */
bool IsDirectoryEmpty(const char *path);                    /* 0x1b16ac */
int CountFiles(const char *path, const char *suffix);       /* 0x1b1754: -1 when the folder does not open */

std::string GetFileName(const std::string &path);      /* 0x1b15f4 */
std::string GetDirectoryName(const std::string &path); /* 0x1b162c */
}

#endif
