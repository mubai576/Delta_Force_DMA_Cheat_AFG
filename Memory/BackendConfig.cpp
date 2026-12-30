#include "BackendConfig.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <string_view>

// Backend.ini 编解码：统一处理大小写、注释、旧 ATK 键名和危险换行字符。
namespace {

std::string Trim(std::string_view text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) {
        return {};
    }
    const auto last = text.find_last_not_of(" \t\r\n");
    return std::string(text.substr(first, last - first + 1));
}

std::string LowerAscii(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return text;
}

bool EqualsIgnoreCase(const std::string& left, const char* right) {
    const std::size_t rightLength = std::char_traits<char>::length(right);
    if (left.size() != rightLength) {
        return false;
    }
    for (std::size_t i = 0u; i < left.size(); ++i) {
        const unsigned char a = static_cast<unsigned char>(left[i]);
        const unsigned char b = static_cast<unsigned char>(right[i]);
        if (std::tolower(a) != std::tolower(b)) {
            return false;
        }
    }
    return true;
}

bool HasLineBreak(const std::string& text) {
    return text.find('\n') != std::string::npos ||
           text.find('\r') != std::string::npos;
}

bool ValidateValue(const std::string& value, const char* key,
                   std::string* error) {
    if (value.empty() || HasLineBreak(value)) {
        if (error) {
            *error = std::string("Backend.ini 的 ") + key +
                     (value.empty() ? " 不能为空。" : " 不能包含换行符。");
        }
        return false;
    }
    return true;
}

}  // namespace

namespace backend_config {

bool IsValidMode(const std::string& mode) {
    return mode == "local" || mode == "quic" ||
           mode == "l2" || mode == "vmcall";
}

bool ParseText(const std::string& text, Values& values, std::string* error) {
    Values parsed;
    std::istringstream input(text);
    std::string line;
    bool firstLine = true;
    while (std::getline(input, line)) {
        std::string_view view(line);
        if (firstLine && view.size() >= 3u &&
            static_cast<unsigned char>(view[0]) == 0xEFu &&
            static_cast<unsigned char>(view[1]) == 0xBBu &&
            static_cast<unsigned char>(view[2]) == 0xBFu) {
            view.remove_prefix(3u);
        }
        firstLine = false;
        const std::string trimmed = Trim(view);
        if (trimmed.empty() || trimmed.front() == '#' || trimmed.front() == ';') {
            continue;
        }
        if (trimmed.front() == '[' && trimmed.back() == ']') {
            continue;
        }
        const auto separator = trimmed.find('=');
        if (separator == std::string::npos) {
            continue;
        }
        const std::string rawKey = Trim(std::string_view(trimmed).substr(0u, separator));
        const std::string value = Trim(std::string_view(trimmed).substr(separator + 1u));
        if (rawKey.empty()) {
            continue;
        }
        if (EqualsIgnoreCase(rawKey, "Backend")) {
            if (!ValidateValue(value, "Backend", error)) {
                return false;
            }
            parsed.hasBackend = true;
            parsed.backend = LowerAscii(value);
        } else if (EqualsIgnoreCase(rawKey, "AtkMode")) {
            if (value.empty()) {
                if (error) *error = "Backend.ini 的 AtkMode 不能为空。";
                return false;
            }
            const std::string mode = LowerAscii(value);
            if (!IsValidMode(mode)) {
                if (error) {
                    *error =
                        "Backend.ini 的 AtkMode 只能是 local、quic、l2 或 vmcall。";
                }
                return false;
            }
            parsed.hasMode = true;
            parsed.mode = mode;
        } else if (EqualsIgnoreCase(rawKey, "AtkLocal")) {
            if (!ValidateValue(value, "AtkLocal", error)) return false;
            parsed.hasLocalDevice = true;
            parsed.localDevice = value;
        } else if (EqualsIgnoreCase(rawKey, "AtkQuic")) {
            if (!ValidateValue(value, "AtkQuic", error)) return false;
            parsed.hasQuicDevice = true;
            parsed.quicDevice = value;
        } else if (EqualsIgnoreCase(rawKey, "AtkL2")) {
            if (!ValidateValue(value, "AtkL2", error)) return false;
            parsed.hasL2Device = true;
            parsed.l2Device = value;
        } else if (EqualsIgnoreCase(rawKey, "AtkVmcall")) {
            if (!ValidateValue(value, "AtkVmcall", error)) return false;
            parsed.hasVmcallDevice = true;
            parsed.vmcallDevice = value;
        } else if (EqualsIgnoreCase(rawKey, "AtkDevice") ||
                   EqualsIgnoreCase(rawKey, "Atkf1Device")) {
            if (!ValidateValue(value, "AtkDevice", error)) {
                if (error) {
                    // Report the key name the user actually wrote.
                    const std::string prefix = "Backend.ini 的 AtkDevice";
                    if (error->rfind(prefix, 0u) == 0u) {
                        *error = "Backend.ini 的 " + rawKey + error->substr(prefix.size());
                    }
                }
                return false;
            }
            parsed.hasAtkDevice = true;
            parsed.atkDevice = value;
        }
    }
    values = parsed;
    if (error) {
        error->clear();
    }
    return true;
}

bool LoadFile(const std::string& path, Values& values, bool& found,
              std::string* error) {
    found = false;
    values = Values{};
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        if (error) {
            error->clear();
        }
        return true;
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    if (input.bad()) {
        if (error) {
            *error = "读取配置文件失败：" + path;
        }
        return false;
    }
    found = true;
    if (!ParseText(buffer.str(), values, error)) {
        if (error) {
            *error = path + ": " + *error;
        }
        return false;
    }
    return true;
}

bool SaveFile(const std::string& path, const Values& values, std::string* error) {
    auto writeLine = [&](const char* key, const std::string& value) -> bool {
        if (value.empty() || HasLineBreak(value)) {
            if (error) {
                *error = std::string("Backend.ini 的 ") + key +
                         (value.empty() ? " 不能为空。" : " 不能包含换行符。");
            }
            return false;
        }
        return true;
    };

    if (values.hasBackend && !writeLine("Backend", values.backend)) return false;
    if (values.hasMode && !writeLine("AtkMode", values.mode)) return false;
    if (values.hasLocalDevice && !writeLine("AtkLocal", values.localDevice)) return false;
    if (values.hasQuicDevice && !writeLine("AtkQuic", values.quicDevice)) return false;
    if (values.hasL2Device && !writeLine("AtkL2", values.l2Device)) return false;
    if (values.hasVmcallDevice &&
        !writeLine("AtkVmcall", values.vmcallDevice)) {
        return false;
    }
    if (values.hasAtkDevice && !writeLine("AtkDevice", values.atkDevice)) return false;

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        if (error) {
            *error = "写入配置文件失败：" + path;
        }
        return false;
    }
    out << "# AFG ATK configuration (auto-saved after a successful connection)\n";
    if (values.hasBackend) out << "Backend=" << values.backend << "\n";
    if (values.hasMode) out << "AtkMode=" << values.mode << "\n";
    if (values.hasLocalDevice) out << "AtkLocal=" << values.localDevice << "\n";
    if (values.hasQuicDevice) out << "AtkQuic=" << values.quicDevice << "\n";
    if (values.hasL2Device) out << "AtkL2=" << values.l2Device << "\n";
    if (values.hasVmcallDevice) out << "AtkVmcall=" << values.vmcallDevice << "\n";
    if (values.hasAtkDevice) out << "AtkDevice=" << values.atkDevice << "\n";
    out.flush();
    if (!out) {
        if (error) {
            *error = "写入配置文件失败：" + path;
        }
        return false;
    }
    if (error) {
        error->clear();
    }
    return true;
}

}  // namespace backend_config
