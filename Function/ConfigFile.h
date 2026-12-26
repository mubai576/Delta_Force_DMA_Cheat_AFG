#pragma once

#include <Windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>

namespace config_file {

// Keep the previous file until the complete replacement, including any buffered
// output, has been written successfully on the same volume.
class PendingFile {
public:
    explicit PendingFile(const std::filesystem::path& target) {
        if (target.empty() || target.native().find(L'\0') != std::wstring::npos) return;
        // Pin both names before creating the file. The process working directory
        // may change between construction, commit and cleanup.
        std::error_code error;
        target_ = std::filesystem::absolute(target, error);
        if (error) return;
        const auto directory = target_.parent_path();
        if (!GetTempFileNameW(directory.c_str(), L"cfg", 0, temp_)) {
            temp_[0] = L'\0';
            return;
        }
        stream_.open(temp_);
    }

    ~PendingFile() {
        if (temp_[0]) {
            if (stream_.is_open()) stream_.close();
            DeleteFileW(temp_);
        }
    }

    std::ofstream& Stream() { return stream_; }

    bool Commit() {
        if (!stream_.is_open()) return false;
        stream_.close();
        if (stream_.fail() || !MoveFileExW(temp_, target_.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            return false;
        }
        temp_[0] = L'\0';
        return true;
    }

private:
    std::filesystem::path target_;
    wchar_t temp_[MAX_PATH]{};
    std::ofstream stream_;
};

// One malformed setting must not prevent later entries from loading. Return
// false on incomplete loads so the settings page can report partial success.
template<typename Apply>
bool ReadLines(std::istream& input, Apply apply) {
    bool complete = true;
    bool first = true;
    std::string line;
    while (std::getline(input, line)) {
        if (first && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        first = false;
        const auto start = line.find_first_not_of(" \t\r");
        if (start == std::string::npos || line[start] == '#' || line[start] == ';') continue;
        if (line.find('\0') != std::string::npos) {
            complete = false;
            continue;
        }
        line.erase(0, start);
        try {
            apply(line);
        } catch (const std::invalid_argument&) {
            complete = false;
        } catch (const std::out_of_range&) {
            complete = false;
        }
    }
    return complete && input.eof() && !input.bad();
}

inline float ParseFloat(const std::string& text) {
    std::istringstream input(text);
    input.imbue(std::locale::classic());
    float value;
    if (!(input >> value) || !std::isfinite(value) || !(input >> std::ws).eof()) {
        throw std::invalid_argument("invalid number");
    }
    return value;
}

// Deduce the exact count from the destination and commit only complete lists.
template<typename T, std::size_t N>
void ParseList(const std::string& text, T (&destination)[N]) {
    std::istringstream input(text);
    input.imbue(std::locale::classic());
    std::array<T, N> values{};
    for (std::size_t i = 0; i < N; ++i) {
        char separator;
        if (i && (!(input >> separator) || separator != ',')) {
            throw std::invalid_argument("invalid list separator");
        }
        if (!(input >> values[i]) || !std::isfinite(values[i])) {
            throw std::invalid_argument("invalid list value");
        }
    }
    if (!(input >> std::ws).eof()) throw std::invalid_argument("extra list values");
    std::copy(values.begin(), values.end(), destination);
}

} // namespace config_file
