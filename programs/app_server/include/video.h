/* Function/video.cpp of stock 1.1.8.0's app-server: the upload of a print's time-lapse video. GPLv3. */
#ifndef VIDEO_H
#define VIDEO_H

#include <string>

int Video_Upload_Local(std::string &path);
int ProcVideoAddPrintid(std::string &path);
int ProcVideoRemove(const std::string &printId, const std::string &path);
int ProcVideoRename(const std::string &printId, const std::string &path, const std::string &newPath);
int ProcVideoUpload(const std::string &printId, const std::string &path, const std::string &token);

#endif
