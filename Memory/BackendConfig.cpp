#include "BackendConfig.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <string_view>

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

}  // namespace

namespace backend_config {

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
        const std::string key = Trim(std::string_view(trimmed).substr(0u, separator));
        const std::string value = Trim(std::string_view(trimmed).substr(separator + 1u));
        if (key.empty()) {
            continue;
        }
        if (EqualsIgnoreCase(key, "Backend")) {
            if (value.empty()) {
                if (error) {
                    *error = "Backend.ini: Backend must not be empty";
                }
                return false;
            }
            parsed.hasBackend = true;
            parsed.backend = LowerAscii(value);
        } else if (EqualsIgnoreCase(key, "Atkf1Device")) {
            if (value.empty()) {
                if (error) {
                    *error = "Backend.ini: Atkf1Device must not be empty";
                }
                return false;
            }
            parsed.hasAtkf1Device = true;
            parsed.atkf1Device = value;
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
            *error = "failed to read config file: " + path;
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

}  // namespace backend_config
