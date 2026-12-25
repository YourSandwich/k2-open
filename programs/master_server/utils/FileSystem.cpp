/* cpp_tool/fs.cpp for the C files: a table of functions that take and give C texts. GPLv3. */
#include "FileSystem.h"

#include <string.h>

#include "fs.hpp"

bool FileExistsAdapter(const char *path)
{
    return FileExists(path);
}

bool ReadTextFileAdapter(const char *path, char **out)
{
    std::string text;
    bool isRead = ReadTextFile(path, text);
    if (isRead) {
        *out = new char[text.size() + 1];
        strcpy(*out, text.c_str());
    }
    return isRead;
}

bool WriteTextFileAdapter(const char *path, const char *text, bool sync)
{
    return WriteTextFile(path, text, sync);
}

bool AppendTextFileAdapter(const char *path, const char *text, bool sync)
{
    return AppendTextFile(path, text, sync);
}

bool ReadBinaryFileAdapter(const char *path, char **out)
{
    std::string data;
    bool isRead = ReadBinaryFile(path, data);
    if (isRead) {
        *out = new char[data.size() + 1];
        strcpy(*out, data.c_str());
    }
    return isRead;
}

bool WriteBinaryFileAdapter(const char *path, const char *data, bool sync)
{
    return WriteBinaryFile(path, data, sync);
}

bool WriteFileAdapter(const char *path, const void *data, size_t size, bool sync)
{
    return WriteFile(path, data, size, sync);
}

bool AppendFileAdapter(const char *path, const void *data, size_t size, bool sync)
{
    return AppendFile(path, data, size, sync);
}

bool RemoveFileAdapter(const char *path)
{
    return RemoveFile(path, true);
}

bool CreateSymbolicLinkAdapter(const char *target, const char *path)
{
    return CreateSymbolicLink(target, path, true);
}

bool CreateHardLinkAdapter(const char *target, const char *path)
{
    return CreateHardLink(target, path, true);
}

bool IsDirectoryAdapter(const char *path)
{
    return IsDirectory(path);
}

bool CreateDirectoriesAdapter(const char *path)
{
    return CreateDirectories(path, true);
}

bool RemoveDirectoryAdapter(const char *path)
{
    return RemoveDirectory(path, false);
}

char *GetFileNameAdapter(const char *path)
{
    std::string name = GetFileName(path);
    char *out = new char[name.size() + 1];
    strcpy(out, name.c_str());
    return out;
}

char *GetDirectoryNameAdapter(const char *path)
{
    std::string name = GetDirectoryName(path);
    char *out = new char[name.size() + 1];
    strcpy(out, name.c_str());
    return out;
}

bool ReadEachLineFromTextFileAdapter(const char *path, void (*take)(const char *line))
{
    return ReadEachLineFromTextFile(path, [&take](const std::string &line) { take(line.c_str()); });
}

bool IsDirectoryEmptyAdapter(const char *path)
{
    return IsDirectoryEmpty(path);
}

int CountFilesAdapter(const char *path, const char *suffix)
{
    return CountFiles(path, suffix);
}

FileSystem *FileSystemCreate(void)
{
    FileSystem *files = new FileSystem;
    files->exists = FileExistsAdapter;
    files->readText = ReadTextFileAdapter;
    files->readEachLine = ReadEachLineFromTextFileAdapter;
    files->writeText = WriteTextFileAdapter;
    files->appendText = AppendTextFileAdapter;
    files->readBinary = ReadBinaryFileAdapter;
    files->writeBinary = WriteBinaryFileAdapter;
    files->write = WriteFileAdapter;
    files->append = AppendFileAdapter;
    files->removeFile = RemoveFileAdapter;
    files->createSymbolicLink = CreateSymbolicLinkAdapter;
    files->createHardLink = CreateHardLinkAdapter;
    files->isDirectory = IsDirectoryAdapter;
    files->createDirectories = CreateDirectoriesAdapter;
    files->removeDirectory = RemoveDirectoryAdapter;
    files->getFileName = GetFileNameAdapter;
    files->getDirectoryName = GetDirectoryNameAdapter;
    files->isDirEmpty = IsDirectoryEmptyAdapter;
    files->countFiles = CountFilesAdapter;
    return files;
}

void FileSystemDestroy(FileSystem *files)
{
    delete files;
}
