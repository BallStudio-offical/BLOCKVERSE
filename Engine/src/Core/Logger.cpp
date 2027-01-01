#include "blockverse/core/Logger.hpp"

#include <iostream>
#include <mutex>
#include <string_view>

namespace blockverse {
namespace {
std::mutex g_logMutex;

std::string_view prefixFor(LogLevel level) {
    switch (level) {
    case LogLevel::Info:    return "[INFO] ";
    case LogLevel::Warning: return "[WARN] ";
    case LogLevel::Error:   return "[ERROR] ";
    }
    return "[UNKNOWN] ";
}
} // namespace

void Logger::write(LogLevel level, std::string_view message) {
    const std::lock_guard<std::mutex> lock(g_logMutex);
    std::ostream& output = (level == LogLevel::Error) ? std::cerr : std::clog;
    output << prefixFor(level) << message << '\n';
}

void Logger::info(std::string_view message) {
    write(LogLevel::Info, message);
}

void Logger::warning(std::string_view message) {
    write(LogLevel::Warning, message);
}

void Logger::error(std::string_view message) {
    write(LogLevel::Error, message);
}

} // namespace blockverse
