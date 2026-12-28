#pragma once

#include "Logger.h"
#include <fstream>
#include <istream>

namespace app_log {

// 从配置流中查找 LogLevel；忽略注释与无关键，只有至少一个合法值且流状态
// 正常时才提交给输出参数。
inline bool ReadConfigLevel(std::istream& input, Level& level) {
    const auto trim = [](std::string_view text) {
        const auto first = text.find_first_not_of(" \t\r\n");
        if (first == std::string_view::npos) return std::string_view{};
        const auto last = text.find_last_not_of(" \t\r\n");
        return text.substr(first, last - first + 1);
    };
    auto parsed = level;
    bool found = false;
    bool firstLine = true;
    std::string line;
    while (std::getline(input, line)) {
        std::string_view text(line);
        if (firstLine && text.substr(0, 3) == "\xEF\xBB\xBF") text.remove_prefix(3);
        firstLine = false;
        text = trim(text);
        if (text.empty() || text.front() == '#' || text.front() == ';') continue;
        const auto separator = text.find('=');
        if (separator == std::string_view::npos || trim(text.substr(0, separator)) != "LogLevel") continue;
        if (ParseLevel(trim(text.substr(separator + 1)), parsed)) found = true;
    }
    if (!found || input.bad() || (input.fail() && !input.eof())) return false;
    level = parsed;
    return true;
}

inline bool LoadConfigLevel(const std::string& filename) {
    // 文件不存在或没有合法 LogLevel 时保留当前级别，不覆盖命令行显式选择。
    std::ifstream input(filename, std::ios::binary);
    auto level = GetLevel();
    if (!ReadConfigLevel(input, level)) return false;
    SetLevel(level);
    return true;
}

// 保存完整配置时由调用方提供输出流，确保 LogLevel 与其他配置写在同一份文件中。
inline void WriteConfigLevel(std::ostream& output, const char* newline = "\n") {
    output << newline << "LogLevel=" << LevelName(GetLevel()) << newline;
}

// 独立工具可以直接向旧编码文件追加当前日志级别。
inline bool AppendConfigLevel(const std::string& filename) {
    std::ofstream output(filename, std::ios::binary | std::ios::app);
    if (!output) return false;
    WriteConfigLevel(output, "\r\n");
    output.close();
    return !output.fail();
}

} // namespace app_log
