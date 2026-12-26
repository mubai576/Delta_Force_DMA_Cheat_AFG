#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <string>
#include <string_view>

namespace app_log {

enum class Level { Trace, Debug, Info, Warn, Error, Fatal, Off };

inline std::atomic<Level>& MinimumLevel() {
    static std::atomic<Level> level{ Level::Info };
    return level;
}

inline void SetLevel(Level level) {
    MinimumLevel().store(level, std::memory_order_relaxed);
}

inline Level GetLevel() {
    return MinimumLevel().load(std::memory_order_relaxed);
}

inline bool IsEnabled(Level level) {
    return level != Level::Off && level >= GetLevel();
}

inline const char* LevelName(Level level) {
    switch (level) {
    case Level::Trace: return "TRACE";
    case Level::Debug: return "DEBUG";
    case Level::Info: return "INFO";
    case Level::Warn: return "WARN";
    case Level::Error: return "ERROR";
    case Level::Fatal: return "FATAL";
    case Level::Off: return "OFF";
    }
    return "UNKNOWN";
}

inline bool ParseLevel(std::string_view value, Level& level) {
    constexpr Level levels[] = {
        Level::Trace, Level::Debug, Level::Info, Level::Warn,
        Level::Error, Level::Fatal, Level::Off
    };
    const auto equals = [value](std::string_view name) {
        if (value.size() != name.size()) return false;
        for (std::size_t i = 0; i < value.size(); ++i) {
            const char c = value[i] >= 'a' && value[i] <= 'z'
                ? static_cast<char>(value[i] - 'a' + 'A') : value[i];
            if (c != name[i]) return false;
        }
        return true;
    };
    for (const auto candidate : levels) {
        if (equals(LevelName(candidate))) {
            level = candidate;
            return true;
        }
    }
    if (equals("WARNING")) {
        level = Level::Warn;
        return true;
    }
    return false;
}

namespace detail {

inline std::mutex& OutputMutex() {
    static std::mutex mutex;
    return mutex;
}

inline std::string Format(const char* format, va_list args) {
    if (!format) return {};
    char buffer[1024];
    va_list copy;
    va_copy(copy, args);
    const int size = std::vsnprintf(buffer, sizeof(buffer), format, copy);
    va_end(copy);
    if (size < 0) return "[log formatting failed]";
    if (static_cast<std::size_t>(size) < sizeof(buffer)) {
        return std::string(buffer, static_cast<std::size_t>(size));
    }
    std::string result(static_cast<std::size_t>(size) + 1, '\0');
    va_copy(copy, args);
    const int written = std::vsnprintf(result.data(), result.size(), format, copy);
    va_end(copy);
    if (written != size) return "[log formatting failed]";
    result.resize(static_cast<std::size_t>(size));
    return result;
}

inline void AppendEscaped(std::string& line, std::string_view value) {
    // Single-byte searches are faster on long single-line messages in MSVC.
    // After the first break, scan each remaining span only once.
    auto next = (std::min)(value.find('\r'), value.find('\n'));
    while (next != std::string_view::npos) {
        line.append(value.substr(0, next));
        value.remove_prefix(next);
        do {
            line.append(value.front() == '\r' ? "\\r" : "\\n", 2);
            value.remove_prefix(1);
        } while (!value.empty() && (value.front() == '\r' || value.front() == '\n'));
        next = value.find_first_of("\r\n");
    }
    line.append(value);
}

} // namespace detail

// A complete record is emitted under one lock, including stdout/stderr routing.
// Embedded line breaks are escaped so concurrent messages cannot split a record.
inline void Write(Level level, const char* module, const std::string& message) {
    if (!IsEnabled(level)) return;
    const auto now = std::chrono::system_clock::now();
    const auto time = std::chrono::system_clock::to_time_t(now);
    const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()).count() % 1000;
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &time);
#else
    localtime_r(&time, &local);
#endif
    char prefix[64]{};
    std::snprintf(prefix, sizeof(prefix), "[%02d:%02d:%02d.%03lld] [%s] [",
        local.tm_hour, local.tm_min, local.tm_sec, static_cast<long long>(millis),
        LevelName(level));

    std::size_t end = message.size();
    while (end && (message[end - 1] == '\n' || message[end - 1] == '\r')) --end;
    const std::string_view name = module ? module : "App";
    std::string line;
    line.reserve(name.size() + end + 32);
    line += prefix;
    detail::AppendEscaped(line, name);
    line += "] ";
    detail::AppendEscaped(line, std::string_view(message).substr(0, end));
    line += '\n';

    std::lock_guard<std::mutex> lock(detail::OutputMutex());
    FILE* output = level >= Level::Warn ? stderr : stdout;
    std::fwrite(line.data(), 1, line.size(), output);
    std::fflush(output);
}

inline void Log(Level level, const char* module, const char* format, ...) {
    if (!IsEnabled(level)) return;
    va_list args;
    va_start(args, format);
    const auto message = detail::Format(format, args);
    va_end(args);
    Write(level, module, message);
}

// Compose former multi-printf diagnostics before publishing a single record.
class Message {
public:
    void Append(const char* format, ...) {
        va_list args;
        va_start(args, format);
        text_ += detail::Format(format, args);
        va_end(args);
    }

    const std::string& Text() const { return text_; }

private:
    std::string text_;
};

} // namespace app_log

// Check the level before evaluating arguments (some diagnostics take snapshots).
#define APP_LOG_AT(level, module, ...) \
    do { \
        const auto app_log_severity_ = (level); \
        if (::app_log::IsEnabled(app_log_severity_)) { \
            ::app_log::Log(app_log_severity_, module, __VA_ARGS__); \
        } \
    } while (false)

#define LOG_TRACE(module, ...) APP_LOG_AT(::app_log::Level::Trace, module, __VA_ARGS__)
#define LOG_DEBUG(module, ...) APP_LOG_AT(::app_log::Level::Debug, module, __VA_ARGS__)
#define LOG_INFO(module, ...) APP_LOG_AT(::app_log::Level::Info, module, __VA_ARGS__)
#define LOG_WARN(module, ...) APP_LOG_AT(::app_log::Level::Warn, module, __VA_ARGS__)
#define LOG_ERROR(module, ...) APP_LOG_AT(::app_log::Level::Error, module, __VA_ARGS__)
#define LOG_FATAL(module, ...) APP_LOG_AT(::app_log::Level::Fatal, module, __VA_ARGS__)
