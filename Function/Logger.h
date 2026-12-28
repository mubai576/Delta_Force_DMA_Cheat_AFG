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

// 日志级别按严重度递增；Off 单独表示完全关闭，不能参与普通大小比较语义。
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
    // 先排除 Off 自身，再与全局最小级别比较；调用宏会在此处短路昂贵格式化。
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
    // 大小写不敏感地解析级别，并兼容旧配置中的 WARNING 别名。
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
    // 把消息中的 CR/LF 转义成字面量，确保一条日志永远是一条完整记录；
    // 从第一个换行开始逐段扫描，避免对长文本重复查找。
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

// 一条完整记录在同一把锁内完成格式化、路由与刷新，stdout/stderr 不会互相穿插；
// 内嵌换行会被转义，防止并发线程把另一条日志插到当前记录中间。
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

// 把原先多次 printf 组成的诊断先聚合成完整消息，再一次性发布。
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

// 先判断级别再求值参数；部分诊断参数会复制大快照，关闭级别时不应付出该成本。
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
