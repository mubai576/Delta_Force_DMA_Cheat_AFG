#pragma once

#include <cstddef>
#include <string>
#include <string_view>

// 雷达房间与访问令牌规则：校验对外传输使用的标识、处理 URL 编码，
// 并生成浏览器入口地址。访问令牌放在 URL fragment 中，避免进入请求地址和 Referer。
namespace Radar {

inline constexpr std::size_t kMaxRoomIdLength = 32;
inline constexpr char kDefaultRoomId[] = "default";

// 房间号允许为空（表示使用默认房间），非空时最多 32 个字符，仅允许字母、数字、短横线和下划线。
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

// 访问令牌非空时最多 64 个字符，并沿用与房间号相同的安全字符集。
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

// 按 URL 非保留字符规则编码查询参数，避免主机、端口或房间号破坏地址结构。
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

// 生成浏览器雷达入口：把监听通配地址规范化为本机地址，并附加版本、服务端地址、房间和令牌。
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
