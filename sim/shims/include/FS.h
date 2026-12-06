#pragma once
#include "Arduino.h"
enum SeekMode { SeekSet = 0, SeekCur = 1, SeekEnd = 2 };

// Thin wrapper over stdio. Paths are resolved against the sim data directory.
class File {
public:
    File() {}
    File(FILE* f, const char* name, bool dir = false, const char* hostPath = "");
    explicit operator bool() const { return f_ != nullptr || isDir_; }
    size_t read(uint8_t* buf, size_t n);
    int read();
    size_t write(const uint8_t* buf, size_t n);
    size_t write(uint8_t b) { return write(&b, 1); }
    bool seek(uint32_t pos, SeekMode mode = SeekSet);
    size_t position() const;
    size_t size() const;
    int available() const { return (int)(size() - position()); }
    const char* name() const { return name_.c_str(); }
    const char* path() const { return name_.c_str(); }
    bool isDirectory() const { return isDir_; }
    File openNextFile();
    void close();
private:
    FILE* f_ = nullptr;
    std::string name_;
    bool isDir_ = false;
    std::string hostPath_;
    size_t dirIndex_ = 0;
};
