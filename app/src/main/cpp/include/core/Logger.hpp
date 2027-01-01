#pragma once

#include <string>

namespace notepad {

enum class LogLevel {
    Debug,
    Info,
    Warn,
    Error
};

class Logger {
public:
    static void log(LogLevel level, const char* tag, const std::string& message);
    static void debug(const char* tag, const std::string& message);
    static void info(const char* tag, const std::string& message);
    static void warn(const char* tag, const std::string& message);
    static void error(const char* tag, const std::string& message);
};

} // namespace notepad
