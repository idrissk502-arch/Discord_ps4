#pragma once

#include <cstdio>
#include <cstdarg>

namespace detail {

inline void LogWrite(const char* level, const char* fmt, ...) {
    std::fprintf(stderr, "[%s] ", level);
    va_list args;
    va_start(args, fmt);
    std::vfprintf(stderr, fmt, args);
    va_end(args);
    std::fprintf(stderr, "\n");
    std::fflush(stderr);
}

} // namespace detail

#ifndef LOG_INFO
#define LOG_INFO(...) ::detail::LogWrite("INFO", __VA_ARGS__)
#endif

#ifndef LOG_WARN
#define LOG_WARN(...) ::detail::LogWrite("WARN", __VA_ARGS__)
#endif

#ifndef LOG_ERROR
#define LOG_ERROR(...) ::detail::LogWrite("ERROR", __VA_ARGS__)
#endif

#ifndef LOG_DEBUG
#define LOG_DEBUG(...) ::detail::LogWrite("DEBUG", __VA_ARGS__)
#endif

#ifndef LOGI
#define LOGI(...) LOG_INFO(__VA_ARGS__)
#endif
