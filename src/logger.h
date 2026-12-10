#pragma once
// Minimal flushing file logger: /mnt/usb0/discord_ps4.log, fallback /data/discord_ps4.log
#include <cstdio>
#include <cstdarg>
#include <ctime>

namespace dlog {

inline FILE*& fileHandle() { static FILE* f = nullptr; return f; }
inline const char*& filePath() { static const char* p = "(none)"; return p; }

inline bool open() {
    if (fileHandle()) return true;
    static const char* candidates[] = {
        "/mnt/usb0/discord_ps4.log",
        "/data/discord_ps4.log",
    };
    for (const char* p : candidates) {
        FILE* f = std::fopen(p, "a");
        if (f) {
            fileHandle() = f;
            filePath() = p;
            return true;
        }
    }
    return false;
}

inline void write(const char* level, const char* fmt, ...) {
    if (!open()) return;
    FILE* f = fileHandle();
    std::fprintf(f, "[%lld][%s] ", (long long)std::time(nullptr), level);
    va_list ap;
    va_start(ap, fmt);
    std::vfprintf(f, fmt, ap);
    va_end(ap);
    std::fputc('\n', f);
    std::fflush(f);
}

inline void close() {
    if (fileHandle()) {
        std::fclose(fileHandle());
        fileHandle() = nullptr;
    }
}

} // namespace dlog

#define LOGI(...) dlog::write("INFO", __VA_ARGS__)
#define LOGW(...) dlog::write("WARN", __VA_ARGS__)
#define LOGE(...) dlog::write("ERR ", __VA_ARGS__)
