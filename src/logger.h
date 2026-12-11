#pragma once

#include <cstdio>
#include <cstdarg>

#ifndef LOG_LEVEL_DEBUG
#define LOG_LEVEL_DEBUG 0
#define LOG_LEVEL_INFO  1
#define LOG_LEVEL_WARN  2
#define LOG_LEVEL_ERROR 3
#endif

#ifndef ACTIVE_LOG_LEVEL
#define ACTIVE_LOG_LEVEL LOG_LEVEL_DEBUG
#endif

namespace logger {

inline void log_msg(const char* level, const char* fmt, ...) {
    std::printf("[%s] ", level);
    va_list args;
    va_start(args, fmt);
    std::vprintf(fmt, args);
    va_end(args);
    std::printf("\n");
    std::fflush(stdout);
}

} // namespace logger

#if ACTIVE_LOG_LEVEL <= LOG_LEVEL_DEBUG
#ifndef LOG_DEBUG
#define LOG_DEBUG(...) ::logger::log_msg("DEBUG", __VA_ARGS__)
#endif
#else
#ifndef LOG_DEBUG
#define LOG_DEBUG(...) do {} while (0)
#endif
#endif

#if ACTIVE_LOG_LEVEL <= LOG_LEVEL_INFO
#ifndef LOG_INFO
#define LOG_INFO(...) ::logger::log_msg("INFO", __VA_ARGS__)
#endif
#else
#ifndef LOG_INFO
#define LOG_INFO(...) do {} while (0)
#endif
#endif

#if ACTIVE_LOG_LEVEL <= LOG_LEVEL_WARN
#ifndef LOG_WARN
#define LOG_WARN(...) ::logger::log_msg("WARN", __VA_ARGS__)
#endif
#else
#ifndef LOG_WARN
#define LOG_WARN(...) do {} while (0)
#endif
#endif

#if ACTIVE_LOG_LEVEL <= LOG_LEVEL_ERROR
#ifndef LOG_ERROR
#define LOG_ERROR(...) ::logger::log_msg("ERROR", __VA_ARGS__)
#endif
#else
#ifndef LOG_ERROR
#define LOG_ERROR(...) do {} while (0)
#endif
#endif
