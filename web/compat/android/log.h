#pragma once

#include <cstdarg>
#include <cstdio>

constexpr int ANDROID_LOG_INFO = 4;
constexpr int ANDROID_LOG_WARN = 5;
constexpr int ANDROID_LOG_ERROR = 6;
inline int __android_log_print(int priority, const char*, const char* format, ...) {
    if (priority < ANDROID_LOG_WARN) return 0;
    std::va_list args;
    va_start(args, format);
    const int written = std::vfprintf(stderr, format, args);
    va_end(args);
    std::fputc('\n', stderr);
    return written;
}
