#pragma once

#include <Windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <climits>
#include <filesystem>
#include <fstream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace config_file {

inline bool ConvertLegacyEncoding(std::string& text) {
    if (text.empty() || text.size() > static_cast<std::size_t>(INT_MAX)) return true;
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
                            static_cast<int>(text.size()), nullptr, 0) != 0) {
        return true;
    }

    // 旧版源码与配置使用系统 ANSI 代码页保存；升级为 /utf-8 后仍需兼容这些配置。
    const UINT legacy_code_page = IsValidCodePage(936) ? 936 : CP_ACP;
    const int wide_size = MultiByteToWideChar(
        legacy_code_page, MB_ERR_INVALID_CHARS, text.data(),
        static_cast<int>(text.size()), nullptr, 0);
    if (wide_size <= 0) return false;
    std::wstring wide(static_cast<std::size_t>(wide_size), L'\0');
    if (MultiByteToWideChar(legacy_code_page, MB_ERR_INVALID_CHARS, text.data(),
                            static_cast<int>(text.size()), wide.data(), wide_size) != wide_size) {
        return false;
    }

    const int utf8_size = WideCharToMultiByte(
        CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(), wide_size, nullptr, 0, nullptr, nullptr);
    if (utf8_size <= 0) return false;
    std::string utf8(static_cast<std::size_t>(utf8_size), '\0');
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(), wide_size,
                            utf8.data(), utf8_size, nullptr, nullptr) != utf8_size) {
        return false;
    }
    text = std::move(utf8);
    return true;
}

// 原子替换文件：先在目标所在卷写入临时文件，完整关闭后再替换旧文件。
// 任一步失败时保留原文件，避免程序退出或异常中断留下半份配置。
class PendingFile {
public:
    explicit PendingFile(const std::filesystem::path& target) {
        if (target.empty() || target.native().find(L'\0') != std::wstring::npos) return;
        // 创建临时文件前固定目标和目录名；工作目录可能在构造、提交和析构之间变化。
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

// 单行格式错误不能阻止后续条目继续读取；只要存在无效行就返回 false，
// 让调用方能够区分“完全成功”和“部分成功”。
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
        if (!ConvertLegacyEncoding(line)) {
            complete = false;
            continue;
        }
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
    // 使用经典 C locale 解析，且要求整段文本都被消费，拒绝尾部垃圾字符。
    std::istringstream input(text);
    input.imbue(std::locale::classic());
    float value;
    if (!(input >> value) || !std::isfinite(value) || !(input >> std::ws).eof()) {
        throw std::invalid_argument("invalid number");
    }
    return value;
}

// 目标数组长度决定必须读取的元素数；只有数量、分隔符和有限值全部正确时
// 才一次性写回，避免半解析列表污染调用方状态。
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
