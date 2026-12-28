#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <mutex>
#include <string>
#include <string_view>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace app_log {

// 日志级别按严重度递增；Off 单独表示完全关闭，不能参与普通大小比较语义。
enum class Level { Trace, Debug, Info, Warn, Error, Fatal, Off };
enum class ColorMode { Auto, Always, Never };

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

inline std::atomic<ColorMode>& ColorSetting() {
    static std::atomic<ColorMode> mode{ ColorMode::Auto };
    return mode;
}

inline void SetColorMode(ColorMode mode) {
    ColorSetting().store(mode, std::memory_order_relaxed);
}

inline ColorMode GetColorMode() {
    return ColorSetting().load(std::memory_order_relaxed);
}

inline std::atomic<bool>& AutoColorSupported() {
#ifdef _WIN32
    static std::atomic<bool> supported{ false };
#else
    static std::atomic<bool> supported{ true };
#endif
    return supported;
}

inline void SetAutoColorSupported(bool supported) {
    AutoColorSupported().store(supported, std::memory_order_relaxed);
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

inline bool IsTerminal(FILE* stream) {
    if (!stream) return false;
#ifdef _WIN32
    return _isatty(_fileno(stream)) != 0;
#else
    return isatty(fileno(stream)) != 0;
#endif
}

inline bool NoColorRequested() {
#ifdef _MSC_VER
    static const bool requested = []() {
        char* value = nullptr;
        std::size_t size = 0;
        const bool set =
            _dupenv_s(&value, &size, "NO_COLOR") == 0 && value && *value;
        std::free(value);
        return set;
    }();
    return requested;
#else
    static const bool requested = []() {
        const char* value = std::getenv("NO_COLOR");
        return value && *value;
    }();
    return requested;
#endif
}

inline bool ColorEnabled(FILE* stream) {
    switch (GetColorMode()) {
    case ColorMode::Always:
        return true;
    case ColorMode::Never:
        return false;
    case ColorMode::Auto:
        break;
    }
    return AutoColorSupported().load(std::memory_order_relaxed) &&
           IsTerminal(stream) && !NoColorRequested();
}

inline const char* LevelColor(Level level) {
    switch (level) {
    case Level::Trace: return "\x1B[90m";
    case Level::Debug: return "\x1B[36m";
    case Level::Info: return "\x1B[32m";
    case Level::Warn: return "\x1B[33m";
    case Level::Error: return "\x1B[31m";
    case Level::Fatal: return "\x1B[1;31m";
    case Level::Off: return "";
    }
    return "";
}

inline std::string Format(const char* format, va_list args) {
    if (!format) return {};
    char buffer[1024];
    va_list copy;
    va_copy(copy, args);
    const int size = std::vsnprintf(buffer, sizeof(buffer), format, copy);
    va_end(copy);
    if (size < 0) return "[日志格式化失败]";
    if (static_cast<std::size_t>(size) < sizeof(buffer)) {
        return std::string(buffer, static_cast<std::size_t>(size));
    }
    std::string result(static_cast<std::size_t>(size) + 1, '\0');
    va_copy(copy, args);
    const int written = std::vsnprintf(result.data(), result.size(), format, copy);
    va_end(copy);
    if (written != size) return "[日志格式化失败]";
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
    char timestamp[64]{};
    std::snprintf(timestamp, sizeof(timestamp), "[%02d:%02d:%02d.%03lld] ",
        local.tm_hour, local.tm_min, local.tm_sec, static_cast<long long>(millis));

    std::size_t end = message.size();
    while (end && (message[end - 1] == '\n' || message[end - 1] == '\r')) --end;
    const std::string_view name = module ? module : "应用";
    FILE* output = level >= Level::Warn ? stderr : stdout;
    const bool color = detail::ColorEnabled(output);
    std::string line;
    line.reserve(name.size() + end + 64);
    line += timestamp;
    if (color) line += detail::LevelColor(level);
    line += '[';
    line += LevelName(level);
    line += ']';
    if (color) line += "\x1B[0m";
    line += " [";
    detail::AppendEscaped(line, name);
    line += "] ";
    detail::AppendEscaped(line, std::string_view(message).substr(0, end));
    line += '\n';

    std::lock_guard<std::mutex> lock(detail::OutputMutex());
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
