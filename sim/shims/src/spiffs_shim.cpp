// SPIFFS backed by a host directory (the repo's data/ folder by default).
#include "SPIFFS.h"
#include <dirent.h>
#include <sys/stat.h>
#include <vector>
#include <algorithm>

SPIFFSFS SPIFFS;

static std::string hostPath(const char* path) {
    std::string p = path ? path : "";
    if (!p.empty() && p[0] == '/') p.erase(0, 1);
    return SPIFFS.root() + "/" + p;
}

File::File(FILE* f, const char* name, bool dir, const char* hp)
    : f_(f), name_(name ? name : ""), isDir_(dir), hostPath_(hp ? hp : "") {}
size_t File::read(uint8_t* buf, size_t n) { return f_ ? fread(buf, 1, n, f_) : 0; }
int File::read() { uint8_t c; return read(&c, 1) == 1 ? c : -1; }
size_t File::write(const uint8_t* buf, size_t n) { return f_ ? fwrite(buf, 1, n, f_) : 0; }
bool File::seek(uint32_t pos, SeekMode mode) {
    if (!f_) return false;
    int whence = mode == SeekCur ? SEEK_CUR : mode == SeekEnd ? SEEK_END : SEEK_SET;
    return fseek(f_, (long)pos, whence) == 0;
}
size_t File::position() const { return f_ ? (size_t)ftell(f_) : 0; }
size_t File::size() const {
    if (!f_) return 0;
    long cur = ftell(f_);
    fseek(f_, 0, SEEK_END);
    long end = ftell(f_);
    fseek(f_, cur, SEEK_SET);
    return (size_t)end;
}
void File::close() { if (f_) fclose(f_); f_ = nullptr; }
File File::openNextFile() {
    if (!isDir_) return File();
    std::vector<std::string> names;
    if (DIR* d = opendir(hostPath_.c_str())) {
        while (dirent* e = readdir(d)) if (e->d_name[0] != '.') names.push_back(e->d_name);
        closedir(d);
    }
    std::sort(names.begin(), names.end());
    if (dirIndex_ >= names.size()) return File();
    std::string name = "/" + names[dirIndex_++];
    return File(fopen((hostPath_ + name).c_str(), "rb"), name.c_str());
}

bool SPIFFSFS::begin(bool, const char*, uint8_t, const char*) {
    struct stat st;
    return stat(root_.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}
bool SPIFFSFS::exists(const char* path) {
    struct stat st;
    return stat(hostPath(path).c_str(), &st) == 0;
}
File SPIFFSFS::open(const char* path, const char* mode, bool) {
    std::string hp = hostPath(path);
    struct stat st;
    if (stat(hp.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) return File(nullptr, path, true, hp.c_str());
    std::string m = mode && *mode ? mode : "r";
    if (m.find('b') == std::string::npos) m += "b";
    FILE* f = fopen(hp.c_str(), m.c_str());
    return f ? File(f, path) : File();
}
bool SPIFFSFS::remove(const char* path) { return ::remove(hostPath(path).c_str()) == 0; }
