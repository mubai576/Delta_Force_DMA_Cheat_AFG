#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace Radar {

inline constexpr std::size_t kMaxRoomIdLength = 32;
inline constexpr char kDefaultRoomId[] = "default";

inline bool IsValidRoomId(std::string_view room_id) {
    if (room_id.empty()) return true;
    if (room_id.size() > kMaxRoomIdLength) return false;

    for (const unsigned char ch : room_id) {
        const bool alphanumeric = (ch >= 'a' && ch <= 'z') ||
                                  (ch >= 'A' && ch <= 'Z') ||
                                  (ch >= '0' && ch <= '9');
        if (!alphanumeric && ch != '-' && ch != '_') return false;
    }
    return true;
}

inline std::string NormalizeRoomId(std::string_view room_id) {
    if (room_id.empty()) return kDefaultRoomId;
    if (!IsValidRoomId(room_id)) return kDefaultRoomId;
    return std::string(room_id);
}

inline bool IsValidAccessToken(std::string_view token) {
    if (token.empty() || token.size() > 64) return false;
    for (const unsigned char ch : token) {
        const bool alphanumeric = (ch >= 'a' && ch <= 'z') ||
                                  (ch >= 'A' && ch <= 'Z') ||
                                  (ch >= '0' && ch <= '9');
        if (!alphanumeric && ch != '-' && ch != '_') return false;
    }
    return true;
}

inline std::string NormalizeAccessToken(std::string_view token) {
    if (!IsValidAccessToken(token)) return {};
    return std::string(token);
}

inline std::string UrlEncode(std::string_view value) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string encoded;
    encoded.reserve(value.size());
    for (const unsigned char ch : value) {
        const bool unreserved = (ch >= 'a' && ch <= 'z') ||
                                (ch >= 'A' && ch <= 'Z') ||
                                (ch >= '0' && ch <= '9') || ch == '-' ||
                                ch == '_' || ch == '.' || ch == '~';
        if (unreserved) {
            encoded.push_back(static_cast<char>(ch));
        } else {
            encoded.push_back('%');
            encoded.push_back(kHex[ch >> 4]);
            encoded.push_back(kHex[ch & 0x0F]);
        }
    }
    return encoded;
}

inline std::string BuildWebUrl(std::string_view host, std::string_view ip,
                               std::string_view port,
                               std::string_view room_id,
                               std::string_view access_token = {}) {
    const auto normalize_host = [](std::string_view value) {
        if (value.empty() || value == "0.0.0.0" || value == "*")
            return std::string("127.0.0.1");
        return std::string(value);
    };
    std::string host_text = normalize_host(host);
    std::string ip_text = normalize_host(ip);
    if (host_text.rfind("0.0.0.0:", 0) == 0)
        host_text.replace(0, 7, "127.0.0.1");
    else if (host_text.rfind("*:", 0) == 0)
        host_text.replace(0, 1, "127.0.0.1");

    std::string url = "http://";
    url += host_text;
    url += "/?version=10&ip=";
    url += UrlEncode(ip_text);
    url += "&port=";
    url += UrlEncode(port);
    url += "&room=";
    url += UrlEncode(NormalizeRoomId(room_id));
    const std::string token = NormalizeAccessToken(access_token);
    if (!token.empty()) {
        // Keep the token out of the HTTP request target and referrer headers.
        url += "#token=";
        url += UrlEncode(token);
    }
    return url;
}

}  // namespace Radar
