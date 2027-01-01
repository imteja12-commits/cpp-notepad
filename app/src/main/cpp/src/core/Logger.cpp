#include "core/Logger.hpp"

#include <cstdio>

#if defined(__ANDROID__)
#include <android/log.h>
#endif

namespace notepad {

void Logger::log(LogLevel level, const char* tag, const std::string& message) {
#if defined(__ANDROID__)
    int prio = ANDROID_LOG_INFO;
    switch (level) {
        case LogLevel::Debug: prio = ANDROID_LOG_DEBUG; break;
        case LogLevel::Info:  prio = ANDROID_LOG_INFO;  break;
        case LogLevel::Warn:  prio = ANDROID_LOG_WARN;  break;
        case LogLevel::Error: prio = ANDROID_LOG_ERROR; break;
    }
    __android_log_print(prio, tag ? tag : "CppNotepad", "%s", message.c_str());
#else
    const char* prefix = "I";
    switch (level) {
        case LogLevel::Debug: prefix = "D"; break;
        case LogLevel::Info:  prefix = "I"; break;
        case LogLevel::Warn:  prefix = "W"; break;
        case LogLevel::Error: prefix = "E"; break;
    }
    std::fprintf(stderr, "[%s/%s] %s\n", prefix, tag ? tag : "CppNotepad", message.c_str());
#endif
}

void Logger::debug(const char* tag, const std::string& message) {
    log(LogLevel::Debug, tag, message);
}

void Logger::info(const char* tag, const std::string& message) {
    log(LogLevel::Info, tag, message);
}

void Logger::warn(const char* tag, const std::string& message) {
    log(LogLevel::Warn, tag, message);
}

void Logger::error(const char* tag, const std::string& message) {
    log(LogLevel::Error, tag, message);
}

} // namespace notepad
