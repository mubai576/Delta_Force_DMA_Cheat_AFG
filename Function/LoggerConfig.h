#pragma once

#include "Logger.h"
#include <fstream>
#include <istream>

namespace app_log {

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
    std::ifstream input(filename, std::ios::binary);
    auto level = GetLevel();
    if (!ReadConfigLevel(input, level)) return false;
    SetLevel(level);
    return true;
}

// Use the caller's text stream when saving the complete configuration.
inline void WriteConfigLevel(std::ostream& output, const char* newline = "\n") {
    output << newline << "LogLevel=" << LevelName(GetLevel()) << newline;
}

// Standalone callers can also append to existing legacy-encoded files.
inline bool AppendConfigLevel(const std::string& filename) {
    std::ofstream output(filename, std::ios::binary | std::ios::app);
    if (!output) return false;
    WriteConfigLevel(output, "\r\n");
    output.close();
    return !output.fail();
}

} // namespace app_log
