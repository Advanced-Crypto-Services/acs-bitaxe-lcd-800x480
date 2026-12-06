#pragma once
#include "FS.h"
class SPIFFSFS {
public:
    bool begin(bool formatOnFail = false, const char* basePath = "/spiffs", uint8_t maxOpenFiles = 10, const char* label = nullptr);
    bool exists(const char* path);
    bool exists(const String& path) { return exists(path.c_str()); }
    File open(const char* path, const char* mode = "r", bool create = false);
    File open(const String& path, const char* mode = "r") { return open(path.c_str(), mode); }
    bool remove(const char* path);
    size_t totalBytes() { return 3 * 1024 * 1024; }
    size_t usedBytes() { return 0; }
    // Host directory that stands in for the SPIFFS partition (default: ../data).
    void setRoot(const char* dir) { root_ = dir; }
    const std::string& root() const { return root_; }
private:
    std::string root_ = "data";
};
extern SPIFFSFS SPIFFS;
