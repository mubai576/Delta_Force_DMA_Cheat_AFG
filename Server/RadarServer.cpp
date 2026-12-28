#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <csignal>
#include <poll.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

#include <zlib.h>
#include <nlohmann/json.hpp>

#include "../Radar/RoomId.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "libz.lib")
#endif

// 独立雷达服务端（跨平台单文件实现）。它不访问游戏内存：
// WebSocket 接收 Radar 生产者发送的压缩 JSON 快照，按 roomId 存入 RoomState；
// 浏览器通过 HTTP 读取 /api/state，静态文件和 JSON 资源均来自 web-root。

namespace {

using json = nlohmann::json;
using Clock = std::chrono::steady_clock;

#ifdef _WIN32
using Socket = SOCKET;
constexpr Socket kInvalidSocket = INVALID_SOCKET;
constexpr int kSendFlags = 0;
constexpr int kShutdownBoth = SD_BOTH;

void CloseSocket(Socket sock) { closesocket(sock); }
int SocketError() { return WSAGetLastError(); }
#else
using Socket = int;
constexpr Socket kInvalidSocket = -1;
constexpr int kSendFlags = MSG_NOSIGNAL;
constexpr int kShutdownBoth = SHUT_RDWR;

void CloseSocket(Socket sock) { close(sock); }
int SocketError() { return errno; }
#endif

bool SetSocketTimeout(Socket sock, int option, int seconds) {
#ifdef _WIN32
    const DWORD timeout = static_cast<DWORD>(seconds) * 1000;
#else
    const timeval timeout{seconds, 0};
#endif
    return setsockopt(sock, SOL_SOCKET, option,
                      reinterpret_cast<const char*>(&timeout), sizeof(timeout)) == 0;
}

// 这些上限同时约束内存占用、房间/连接数量和单帧 JSON 规模，
// 所有来自网络的长度或数组计数在分配或解析前都必须经过对应检查。
constexpr std::size_t kMaxHeaderBytes = 64 * 1024;
constexpr std::size_t kMaxMessageBytes = 16 * 1024 * 1024;
constexpr std::size_t kMaxRooms = 128;
constexpr std::size_t kMaxClients = 64;
constexpr std::size_t kMaxPlayers = 512;
constexpr std::size_t kMaxItems = 4096;
constexpr std::size_t kMaxDeadBoxes = 1024;
constexpr std::size_t kMaxTextFieldBytes = 2048;
constexpr char kWebSocketGuid[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

struct RoomState {
    // 每个房间只保留最新一份已规范化的 JSON；sequence 单调递增，浏览器据此去重。
    std::uint64_t sequence = 0;
    bool has_data = false;
    std::string state_json;
    Clock::time_point updated{};
};

std::atomic<bool> g_running{true};
std::filesystem::path g_web_root;
// g_rooms 由各个客户端线程共同读写，状态读写与房间枚举都必须持有此互斥锁。
std::mutex g_rooms_mutex;
std::unordered_map<std::string, RoomState> g_rooms;
std::string g_access_token;

std::string Trim(std::string_view text) {
    std::size_t begin = 0;
    while (begin < text.size() &&
           (text[begin] == ' ' || text[begin] == '\t' || text[begin] == '\r' ||
            text[begin] == '\n')) {
        ++begin;
    }
    std::size_t end = text.size();
    while (end > begin &&
           (text[end - 1] == ' ' || text[end - 1] == '\t' ||
            text[end - 1] == '\r' || text[end - 1] == '\n')) {
        --end;
    }
    return std::string(text.substr(begin, end - begin));
}

std::string ToLower(std::string text) {
    for (char& ch : text) {
        if (ch >= 'A' && ch <= 'Z')
            ch = static_cast<char>(ch - 'A' + 'a');
    }
    return text;
}

std::string UrlDecode(std::string_view text, bool plus_as_space) {
    auto hex_value = [](char ch) -> int {
        if (ch >= '0' && ch <= '9') return ch - '0';
        if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
        if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
        return -1;
    };
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && i + 2 < text.size()) {
            const int hi = hex_value(text[i + 1]);
            const int lo = hex_value(text[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
        }
        if (plus_as_space && text[i] == '+')
            out.push_back(' ');
        else
            out.push_back(text[i]);
    }
    return out;
}

std::string QueryParam(std::string_view query, std::string_view key) {
    std::size_t pos = 0;
    while (pos <= query.size()) {
        const std::size_t amp = query.find('&', pos);
        const std::string_view pair =
            query.substr(pos, amp == std::string_view::npos ? query.size() - pos
                                                            : amp - pos);
        const std::size_t eq = pair.find('=');
        const std::string_view raw_key = pair.substr(0, eq);
        if (UrlDecode(raw_key, true) == key) {
            if (eq == std::string_view::npos)
                return {};
            return UrlDecode(pair.substr(eq + 1), true);
        }
        if (amp == std::string_view::npos)
            break;
        pos = amp + 1;
    }
    return {};
}

using RequestHeaders = std::map<std::string, std::string>;

bool ParseHeaders(std::string_view headers, RequestHeaders& result) {
    std::size_t pos = headers.find("\r\n");
    if (pos == std::string_view::npos)
        return false;
    pos += 2;
    while (pos < headers.size()) {
        const std::size_t end = headers.find("\r\n", pos);
        const std::string_view line =
            headers.substr(pos, end == std::string_view::npos ? headers.size() - pos
                                                              : end - pos);
        if (line.empty())
            break;
        const std::size_t colon = line.find(':');
        if (colon != std::string_view::npos) {
            const std::string name = ToLower(Trim(line.substr(0, colon)));
            // Keep only the fields we consume. A second host, origin or
            // credential must never silently replace the first one.
            if (name == "host" || name == "origin" || name == "authorization" ||
                name == "upgrade" || name == "sec-websocket-key") {
                if (!result.emplace(name, Trim(line.substr(colon + 1))).second)
                    return false;
            }
        }
        if (end == std::string_view::npos)
            break;
        pos = end + 2;
    }
    return true;
}

// An anonymous listener is only available on loopback. Check Host even when
// a browser omits Origin, and check Origin before a WebSocket upgrade as well.
bool IsLoopbackRequest(const RequestHeaders& headers) {
    const auto host = headers.find("host");
    if (host == headers.end()) return false;
    const std::string authority = ToLower(host->second);
    const auto hostname = std::string_view(authority).substr(0, authority.find(':'));
    if (hostname != "127.0.0.1" && hostname != "localhost")
        return false;
    const auto origin = headers.find("origin");
    return origin == headers.end() || ToLower(origin->second) == "http://" + authority;
}

bool IsAuthorized(std::string_view query, const RequestHeaders& headers) {
    // 配置 token 后允许 Authorization: Bearer 或查询参数 token；
    // token 为空时由上层限制为回环地址访问。
    if (g_access_token.empty()) return true;
    const auto it = headers.find("authorization");
    if (it == headers.end())
        return QueryParam(query, "token") == g_access_token;
    constexpr std::string_view prefix = "Bearer ";
    const std::string_view authorization = it->second;
    if (authorization.substr(0, prefix.size()) != prefix)
        return false;
    return authorization.substr(prefix.size()) == g_access_token;
}

bool SendAll(Socket sock, const void* data, std::size_t size) {
    const char* bytes = static_cast<const char*>(data);
    std::size_t sent = 0;
    while (sent < size) {
        const int chunk =
            static_cast<int>((std::min)(size - sent, static_cast<std::size_t>(0x7fffffff)));
        const auto n = send(sock, bytes + sent, chunk, kSendFlags);
        if (n <= 0)
            return false;
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

class SocketReader {
 public:
    explicit SocketReader(Socket sock) : sock_(sock) {}

    bool ReadHttpHeaders(std::string& headers_out) {
        constexpr std::string_view marker = "\r\n\r\n";
        char buffer[4096];
        while (pending_.size() < kMaxHeaderBytes) {
            const auto previous = pending_.size();
            const auto capacity = (std::min)(sizeof(buffer), kMaxHeaderBytes - previous);
            const auto n = recv(sock_, buffer, static_cast<int>(capacity), 0);
            if (n <= 0)
                return false;
            pending_.append(buffer, static_cast<std::size_t>(n));
            // 分隔符可能被 TCP 拆到两次 recv；只从前一缓冲尾部三字节开始查找，
            // 同时避免对已扫描过的大段请求头重复搜索。
            const auto start = previous < marker.size() ? 0 : previous - marker.size() + 1;
            const std::size_t end = pending_.find(marker, start);
            if (end != std::string::npos) {
                headers_out = pending_.substr(0, end + marker.size());
                pending_.erase(0, end + marker.size());
                return true;
            }
        }
        return false;
    }

    bool ReadExact(void* output, std::size_t size) {
        char* dest = static_cast<char*>(output);
        std::size_t copied = 0;
        if (!pending_.empty()) {
            const std::size_t take = (std::min)(size, pending_.size());
            std::memcpy(dest, pending_.data(), take);
            pending_.erase(0, take);
            copied += take;
        }
        while (copied < size) {
            const auto n = recv(sock_, dest + copied,
                               static_cast<int>((std::min)(
                                   size - copied, static_cast<std::size_t>(0x7fffffff))),
                               0);
            if (n <= 0)
                return false;
            copied += static_cast<std::size_t>(n);
        }
        return true;
    }

 private:
    Socket sock_;
    std::string pending_;
};

// Minimal SHA-1 implementation used only for the WebSocket handshake.
class Sha1 {
 public:
    Sha1() { Reset(); }

    void Update(const void* data, std::size_t length) {
        const auto* bytes = static_cast<const std::uint8_t*>(data);
        for (std::size_t i = 0; i < length; ++i)
            AddByte(bytes[i]);
    }

    std::array<std::uint8_t, 20> Finish() {
        const std::uint64_t bit_length = total_bytes_ * 8;
        AddByte(0x80);
        while (buffer_size_ != 56)
            AddByte(0x00);
        for (int shift = 56; shift >= 0; shift -= 8)
            AddByte(static_cast<std::uint8_t>((bit_length >> shift) & 0xff));
        std::array<std::uint8_t, 20> digest{};
        for (int i = 0; i < 5; ++i) {
            digest[static_cast<std::size_t>(i * 4)] =
                static_cast<std::uint8_t>((state_[i] >> 24) & 0xff);
            digest[static_cast<std::size_t>(i * 4 + 1)] =
                static_cast<std::uint8_t>((state_[i] >> 16) & 0xff);
            digest[static_cast<std::size_t>(i * 4 + 2)] =
                static_cast<std::uint8_t>((state_[i] >> 8) & 0xff);
            digest[static_cast<std::size_t>(i * 4 + 3)] =
                static_cast<std::uint8_t>(state_[i] & 0xff);
        }
        return digest;
    }

 private:
    void Reset() {
        state_[0] = 0x67452301;
        state_[1] = 0xEFCDAB89;
        state_[2] = 0x98BADCFE;
        state_[3] = 0x10325476;
        state_[4] = 0xC3D2E1F0;
        buffer_size_ = 0;
        total_bytes_ = 0;
    }

    static std::uint32_t RotateLeft(std::uint32_t value, int bits) {
        return (value << bits) | (value >> (32 - bits));
    }

    void AddByte(std::uint8_t byte) {
        buffer_[buffer_size_++] = byte;
        ++total_bytes_;
        if (buffer_size_ == 64)
            ProcessBlock();
    }

    void ProcessBlock() {
        std::uint32_t w[80]{};
        for (int i = 0; i < 16; ++i) {
            w[i] = (static_cast<std::uint32_t>(buffer_[i * 4]) << 24) |
                   (static_cast<std::uint32_t>(buffer_[i * 4 + 1]) << 16) |
                   (static_cast<std::uint32_t>(buffer_[i * 4 + 2]) << 8) |
                   static_cast<std::uint32_t>(buffer_[i * 4 + 3]);
        }
        for (int i = 16; i < 80; ++i)
            w[i] = RotateLeft(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

        std::uint32_t a = state_[0], b = state_[1], c = state_[2];
        std::uint32_t d = state_[3], e = state_[4];
        for (int i = 0; i < 80; ++i) {
            std::uint32_t f = 0;
            std::uint32_t k = 0;
            if (i < 20) {
                f = (b & c) | ((~b) & d);
                k = 0x5A827999;
            } else if (i < 40) {
                f = b ^ c ^ d;
                k = 0x6ED9EBA1;
            } else if (i < 60) {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDC;
            } else {
                f = b ^ c ^ d;
                k = 0xCA62C1D6;
            }
            const std::uint32_t temp =
                RotateLeft(a, 5) + f + e + k + w[i];
            e = d;
            d = c;
            c = RotateLeft(b, 30);
            b = a;
            a = temp;
        }
        state_[0] += a;
        state_[1] += b;
        state_[2] += c;
        state_[3] += d;
        state_[4] += e;
        buffer_size_ = 0;
    }

    std::uint32_t state_[5]{};
    std::uint8_t buffer_[64]{};
    std::size_t buffer_size_ = 0;
    std::uint64_t total_bytes_ = 0;
};

std::string Base64Encode(const void* data, std::size_t size) {
    static constexpr char kAlphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    std::string out;
    out.reserve(((size + 2) / 3) * 4);
    for (std::size_t i = 0; i < size; i += 3) {
        const std::uint32_t b0 = bytes[i];
        const std::uint32_t b1 = i + 1 < size ? bytes[i + 1] : 0;
        const std::uint32_t b2 = i + 2 < size ? bytes[i + 2] : 0;
        const std::uint32_t triple = (b0 << 16) | (b1 << 8) | b2;
        out.push_back(kAlphabet[(triple >> 18) & 0x3f]);
        out.push_back(kAlphabet[(triple >> 12) & 0x3f]);
        out.push_back(i + 1 < size ? kAlphabet[(triple >> 6) & 0x3f] : '=');
        out.push_back(i + 2 < size ? kAlphabet[triple & 0x3f] : '=');
    }
    return out;
}

std::string WebSocketAccept(std::string_view key) {
    Sha1 sha;
    sha.Update(key.data(), key.size());
    sha.Update(kWebSocketGuid, sizeof(kWebSocketGuid) - 1);
    const auto digest = sha.Finish();
    return Base64Encode(digest.data(), digest.size());
}

bool SendWebSocketFrame(Socket sock, std::uint8_t opcode,
                        std::string_view payload) {
    // 服务端只发送单个 FIN 帧；按载荷长度选择 7 位、16 位或 64 位长度编码。
    std::string frame;
    frame.reserve(payload.size() + 10);
    frame.push_back(static_cast<char>(0x80 | (opcode & 0x0f)));
    if (payload.size() < 126) {
        frame.push_back(static_cast<char>(payload.size()));
    } else if (payload.size() <= 0xffff) {
        frame.push_back(static_cast<char>(126));
        frame.push_back(static_cast<char>((payload.size() >> 8) & 0xff));
        frame.push_back(static_cast<char>(payload.size() & 0xff));
    } else {
        frame.push_back(static_cast<char>(127));
        const std::uint64_t size = payload.size();
        for (int shift = 56; shift >= 0; shift -= 8)
            frame.push_back(static_cast<char>((size >> shift) & 0xff));
    }
    frame.append(payload.data(), payload.size());
    return SendAll(sock, frame.data(), frame.size());
}

bool ReadWebSocketMessage(Socket sock, SocketReader& reader,
                          std::string& message) {
    // 解析 Radar 生产者发送的掩码帧并重组分片，任何单帧或累计消息超过上限都直接断开。
    message.clear();
    bool fragmented = false;
    while (true) {
        std::uint8_t header[2]{};
        if (!reader.ReadExact(header, sizeof(header)))
            return false;
        const bool fin = (header[0] & 0x80) != 0;
        const std::uint8_t opcode = header[0] & 0x0f;
        const bool masked = (header[1] & 0x80) != 0;
        std::uint64_t length = header[1] & 0x7f;
        if (length == 126) {
            std::uint8_t ext[2]{};
            if (!reader.ReadExact(ext, sizeof(ext)))
                return false;
            length = (static_cast<std::uint64_t>(ext[0]) << 8) | ext[1];
        } else if (length == 127) {
            std::uint8_t ext[8]{};
            if (!reader.ReadExact(ext, sizeof(ext)))
                return false;
            length = 0;
            for (std::uint8_t byte : ext)
                length = (length << 8) | byte;
        }
        if (length > kMaxMessageBytes)
            return false;
        std::uint8_t mask[4]{};
        if (masked && !reader.ReadExact(mask, sizeof(mask)))
            return false;
        std::string payload(static_cast<std::size_t>(length), '\0');
        if (length > 0 && !reader.ReadExact(payload.data(), payload.size()))
            return false;
        if (masked) {
            for (std::size_t i = 0; i < payload.size(); ++i)
                payload[i] = static_cast<char>(
                    static_cast<std::uint8_t>(payload[i]) ^ mask[i & 3]);
        }

        if (opcode >= 0x8) {
            if (opcode == 0x8) {
                SendWebSocketFrame(sock, opcode, payload);
                return false;
            }
            if (opcode == 0x9)
                SendWebSocketFrame(sock, 0xA, payload);
            continue;
        }
        if (opcode == 0x0) {
            if (!fragmented)
                return false;
            message.append(payload);
            if (fin)
                return true;
        } else if (opcode == 0x1 || opcode == 0x2) {
            message = std::move(payload);
            fragmented = true;
            if (fin)
                return true;
        } else {
            return false;
        }
        if (message.size() > kMaxMessageBytes)
            return false;
    }
}

std::string MimeType(const std::string& path) {
    const std::size_t dot = path.find_last_of('.');
    std::string ext = dot == std::string::npos ? std::string() : path.substr(dot);
    ext = ToLower(ext);
    if (ext == ".html" || ext == ".htm") return "text/html; charset=utf-8";
    if (ext == ".js") return "application/javascript; charset=utf-8";
    if (ext == ".css") return "text/css; charset=utf-8";
    if (ext == ".json") return "application/json; charset=utf-8";
    if (ext == ".png") return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".gif") return "image/gif";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".ico") return "image/x-icon";
    if (ext == ".txt") return "text/plain; charset=utf-8";
    return "application/octet-stream";
}

bool SendHttpHeaders(Socket sock, int status, const char* status_text,
                     const char* content_type, std::uint64_t length) {
    std::ostringstream header;
    header << "HTTP/1.1 " << status << ' ' << status_text << "\r\n"
           << "Content-Type: " << content_type << "\r\n"
           << "Content-Length: " << length << "\r\n"
           << "Cache-Control: no-store\r\n"
           << "Referrer-Policy: no-referrer\r\n"
           << "X-Content-Type-Options: nosniff\r\n";
    if (g_access_token.empty())
        header << "Cross-Origin-Resource-Policy: same-origin\r\n";
    else
        header << "Access-Control-Allow-Origin: *\r\n";
    header << "Connection: close\r\n\r\n";
    const std::string head = header.str();
    return SendAll(sock, head.data(), head.size());
}

void SendHttpResponse(Socket sock, int status, const char* status_text,
                      const char* content_type, const std::string& body,
                      bool head_only = false) {
    if (SendHttpHeaders(sock, status, status_text, content_type, body.size()) &&
        !head_only && !body.empty())
        SendAll(sock, body.data(), body.size());
}

void SendStaticFile(Socket client, const std::filesystem::path& file_path,
                    const std::string& mime_type, bool head_only) {
    // 在同一个已打开文件句柄上确定长度；HEAD 只发送头，不读取内容。
    std::ifstream input(file_path, std::ios::binary | std::ios::ate);
    if (!input) {
        SendHttpResponse(client, 404, "Not Found", "text/plain; charset=utf-8",
                         "Not Found", head_only);
        return;
    }
    const std::streamoff length = input.tellg();
    if (length < 0 || (!head_only && !input.seekg(0))) {
        SendHttpResponse(client, 500, "Internal Server Error", "text/plain; charset=utf-8",
                         "File read failed", head_only);
        return;
    }
    if (!SendHttpHeaders(client, 200, "OK", mime_type.c_str(), static_cast<std::uint64_t>(length)) ||
        head_only || length == 0)
        return;

    // 文件传输期间即使磁盘文件增长，也只发送 Content-Length 声明的前 length 字节；
    // 短读或断连直接结束连接，不能再补发第二个 HTTP 响应。
    std::array<char, 64 * 1024> block;
    std::streamoff remaining = length;
    while (remaining > 0) {
        const auto count = (std::min)(remaining, static_cast<std::streamoff>(block.size()));
        if (!input.read(block.data(), static_cast<std::streamsize>(count)) ||
            !SendAll(client, block.data(), static_cast<std::size_t>(count)))
            return;
        remaining -= count;
    }
}

bool DecompressZlib(const std::string& input, std::string& output) {
    // Radar 通常发送 zlib 压缩帧；同时接受未压缩 JSON。
    // 解压后的累积长度仍受 kMaxMessageBytes 限制，防止压缩炸弹放大内存。
    output.clear();
    if (input.empty())
        return false;
    z_stream stream{};
    if (inflateInit(&stream) != Z_OK)
        return false;
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(input.data()));
    stream.avail_in = static_cast<uInt>(input.size());
    char buffer[65536];
    int result = Z_OK;
    do {
        stream.next_out = reinterpret_cast<Bytef*>(buffer);
        stream.avail_out = sizeof(buffer);
        result = inflate(&stream, Z_NO_FLUSH);
        if (result != Z_OK && result != Z_STREAM_END) {
            inflateEnd(&stream);
            return false;
        }
        const std::size_t produced = sizeof(buffer) - stream.avail_out;
        if (produced > 0) {
            if (output.size() + produced > kMaxMessageBytes) {
                inflateEnd(&stream);
                return false;
            }
            output.append(buffer, produced);
        }
        if (result == Z_OK && stream.avail_in == 0 && produced == 0)
            break;
    } while (result != Z_STREAM_END);
    inflateEnd(&stream);
    return result == Z_STREAM_END;
}

double NumberField(const json& object, const char* key, double fallback = 0.0) {
    const auto it = object.find(key);
    if (it == object.end() || it->is_null())
        return fallback;
    if (it->is_number()) {
        const double value = it->get<double>();
        return std::isfinite(value) ? value : fallback;
    }
    if (it->is_boolean())
        return it->get<bool>() ? 1.0 : 0.0;
    return fallback;
}

double BoundedNumberField(const json& object, const char* key, double fallback,
                          double minimum, double maximum) {
    const double value = NumberField(object, key, fallback);
    if (!std::isfinite(value) || value < minimum || value > maximum)
        return fallback;
    return value;
}

int BoundedIntField(const json& object, const char* key, int fallback,
                   int minimum, int maximum) {
    const double value = NumberField(object, key, static_cast<double>(fallback));
    if (!std::isfinite(value) || value < static_cast<double>(minimum) ||
        value > static_cast<double>(maximum))
        return fallback;
    return static_cast<int>(value);
}

std::int64_t BoundedInt64Field(const json& object, const char* key,
                              std::int64_t fallback, std::int64_t minimum,
                              std::int64_t maximum) {
    const double value = NumberField(object, key, static_cast<double>(fallback));
    const double min_value = static_cast<double>(minimum);
    const double max_value = static_cast<double>(maximum);
    if (!std::isfinite(value) || value < min_value || value > max_value)
        return fallback;
    return static_cast<std::int64_t>(value);
}

bool BoolField(const json& object, const char* key, bool fallback = false) {
    const auto it = object.find(key);
    if (it == object.end() || it->is_null())
        return fallback;
    if (it->is_boolean())
        return it->get<bool>();
    if (it->is_number())
        return it->get<double>() != 0.0;
    return fallback;
}

std::string StringField(const json& object, const char* key,
                        const char* fallback = "") {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string())
        return fallback;
    const auto& value = it->get_ref<const std::string&>();
    if (value.size() > kMaxTextFieldBytes)
        return fallback;
    return value;
}

std::string CleanLabel(const std::string& value) {
    if (value.empty() || value == "None" || value == "unknown")
        return {};
    return value;
}

const json* ArrayField(const json& object, const char* key) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_array())
        return nullptr;
    return &*it;
}

bool SnapshotWithinLimits(const json& payload, std::string& reason) {
    // 在结构化转换前先检查三个可变长数组，避免超大输入进入后续 JSON 构建。
    const auto check = [&](const char* key, std::size_t maximum) {
        const auto it = payload.find(key);
        if (it == payload.end() || it->is_null()) return true;
        if (!it->is_array()) {
            reason = std::string(key) + " must be an array";
            return false;
        }
        if (it->size() > maximum) {
            reason = std::string(key) + " exceeds the item limit";
            return false;
        }
        return true;
    };
    return check("Player", kMaxPlayers) &&
           check("Item", kMaxItems) &&
           check("DeadBox", kMaxDeadBoxes);
}

std::pair<std::string, std::string> MapInfoFromPayload(const json& payload) {
    // 把生产端的内部地图代号映射为浏览器协议使用的稳定 key 和中文显示名。
    const std::string raw = StringField(payload, "map", "null");
    if (raw == "map_db" || raw == "daba")
        return {"daba", "零号大坝"};
    if (raw == "map_yc" || raw == "cgxg")
        return {"cgxg", "长弓溪谷"};
    if (raw == "map_bks" || raw == "bks")
        return {"bks", "巴克什"};
    if (raw == "map_htjd" || raw == "htjd")
        return {"htjd", "航天基地"};
    if (raw == "map_cxjy" || raw == "cxjy")
        return {"cxjy", "潮汐监狱"};
    if (raw == "map_az3" || raw == "az3")
        return {"az3", "AZ3核电站"};
    return {"unknown", "未知地图"};
}

json MakePoint(const std::string& actor, bool player, const std::string& relation,
               double x, double y, double z = 0.0) {
    json point;
    point["actor"] = actor;
    point["player"] = player;
    point["local"] = false;
    point["relation"] = relation;
    point["x"] = x;
    point["y"] = y;
    point["z"] = z;
    point["playerName"] = "";
    point["playerNameValid"] = false;
    point["heroId"] = 0;
    point["heroName"] = "";
    point["teamId"] = 0;
    point["distanceM"] = -1.0;
    point["vitalsValid"] = false;
    point["health"] = 0.0;
    point["maxHealth"] = 0.0;
    point["armorValid"] = false;
    point["armor"] = 0.0;
    point["maxArmor"] = 0.0;
    point["armorLevel"] = 0;
    point["helmetValid"] = false;
    point["helmet"] = 0.0;
    point["maxHelmet"] = 0.0;
    point["helmetLevel"] = 0;
    point["weaponValid"] = false;
    point["weaponId"] = "";
    point["weaponIdentity"] = "";
    point["weaponName"] = "";
    point["equipmentValid"] = false;
    point["chestLevel"] = 0;
    point["bagLevel"] = 0;
    point["headingValid"] = false;
    point["yawDeg"] = 0.0;
    point["killsValid"] = false;
    point["kills"] = 0;
    point["loot"] = false;
    point["lootContainer"] = false;
    point["lootEmpty"] = false;
    point["lootId"] = "";
    point["lootName"] = "";
    point["lootStack"] = 0;
    point["lootDurability"] = 0.0;
    point["lootPriceValid"] = false;
    point["lootPrice"] = 0;
    point["lootQuality"] = 0;
    return point;
}

json BuildStateFromSnapshot(const json& payload, const std::string& room_id,
                            std::uint64_t sequence) {
    // 把 Radar 外发 DTO 规范化为浏览器消费的固定字段集合：
    // 缺失/越界字段回退到安全值，避免网页端为兼容历史输入承担解析分支。
    const json* players = ArrayField(payload, "Player");
    const json* items = ArrayField(payload, "Item");
    const json* dead_boxes = ArrayField(payload, "DeadBox");
    const auto map_info = MapInfoFromPayload(payload);

    bool has_local = false;
    double local_x = 0.0;
    double local_y = 0.0;
    double local_z = 0.0;
    int local_team = -1;
    if (players) {
        for (const auto& player : *players) {
            if (!BoolField(player, "Local", false))
                continue;
            has_local = true;
            local_x = BoundedNumberField(player, "LocationX", 0.0, -1.0e7, 1.0e7);
            local_y = BoundedNumberField(player, "LocationY", 0.0, -1.0e7, 1.0e7);
            local_z = 0.0;
            local_team = BoundedIntField(player, "TeamId", 0, 0, 1000000);
            break;
        }
    }

    auto distance_to_local = [&](double x, double y, double z) {
        if (!has_local)
            return -1.0;
        const double dx = x - local_x;
        const double dy = y - local_y;
        const double dz = z - local_z;
        return std::sqrt(dx * dx + dy * dy + dz * dz) / 100.0;
    };

    json points = json::array();
    std::size_t player_count = 0;
    if (players) {
        player_count = players->size();
        for (std::size_t index = 0; index < players->size(); ++index) {
            const auto& player = (*players)[index];
            const double x = BoundedNumberField(player, "LocationX", 0.0, -1.0e7, 1.0e7);
            const double y = BoundedNumberField(player, "LocationY", 0.0, -1.0e7, 1.0e7);
            const bool local = BoolField(player, "Local", false);
            const bool is_team = BoolField(player, "IsTeam", false);
            const std::string relation =
                local ? "local" : (is_team ? "teammate" : "enemy");
            json point = MakePoint("p" + std::to_string(index), true, relation, x, y);
            point["local"] = local;
            const std::string name = StringField(player, "Name");
            point["playerName"] = name;
            point["playerNameValid"] = !name.empty() && name != "None";
            point["heroName"] = CleanLabel(StringField(player, "HeroName"));
            point["teamId"] = BoundedIntField(player, "TeamId", 0, 0, 1000000);
            point["distanceM"] = distance_to_local(x, y, 0.0);

            const bool down = BoolField(player, "IsDown", false);
            const double health = down ? 0.0 :
                BoundedNumberField(player, "Health", 0.0, 0.0, 1000000.0);
            point["vitalsValid"] = true;
            point["health"] = health;
            point["maxHealth"] = (std::max)(100.0, health);

            const int armor_level = BoundedIntField(player, "ArmorLevel", 0, 0, 6);
            const double armor = BoundedNumberField(player, "ArmorHealth", 0.0, 0.0, 1000000.0);
            point["armorValid"] = armor_level > 0 || armor > 0.0;
            point["armor"] = armor;
            point["maxArmor"] = armor > 0.0 ? armor : (armor_level > 0 ? 100.0 : 0.0);
            point["armorLevel"] = armor_level;

            const int helmet_level = BoundedIntField(player, "HeadLevel", 0, 0, 6);
            const double helmet = BoundedNumberField(player, "HeadHealth", 0.0, 0.0, 1000000.0);
            point["helmetValid"] = helmet_level > 0 || helmet > 0.0;
            point["helmet"] = helmet;
            point["maxHelmet"] = helmet > 0.0 ? helmet : (helmet_level > 0 ? 100.0 : 0.0);
            point["helmetLevel"] = helmet_level;

            const std::string weapon = CleanLabel(StringField(player, "WeaponName"));
            point["weaponIdentity"] = weapon;
            point["weaponName"] = weapon;
            point["weaponValid"] = !weapon.empty();
            point["headingValid"] = true;
            point["yawDeg"] = BoundedNumberField(player, "AngleX", 0.0, -360.0, 360.0);
            point["killsValid"] = true;
            point["kills"] = 0;
            points.push_back(std::move(point));
        }
    }

    std::size_t item_count = 0;
    if (items) {
        item_count = items->size();
        for (std::size_t index = 0; index < items->size(); ++index) {
            const auto& item = (*items)[index];
            const double x = BoundedNumberField(item, "LocationX", 0.0, -1.0e7, 1.0e7);
            const double y = BoundedNumberField(item, "LocationY", 0.0, -1.0e7, 1.0e7);
            json point = MakePoint("i" + std::to_string(index), false, "loot", x, y);
            const std::string id = StringField(item, "IdName");
            point["loot"] = true;
            point["lootContainer"] = false;
            point["lootEmpty"] = false;
            point["lootId"] = id == "0" ? std::string() : id;
            point["lootName"] = CleanLabel(StringField(item, "ItemName"));
            point["lootStack"] = 1;
            point["lootPriceValid"] = true;
            point["lootPrice"] = BoundedInt64Field(item, "price", 0, 0, 9000000000000000LL);
            point["lootQuality"] = BoundedIntField(item, "Quality", 0, 0, 6);
            point["distanceM"] = distance_to_local(x, y, 0.0);
            points.push_back(std::move(point));
        }
    }

    if (dead_boxes) {
        for (std::size_t index = 0; index < dead_boxes->size(); ++index) {
            const auto& box = (*dead_boxes)[index];
            const double x = BoundedNumberField(box, "LocationX", 0.0, -1.0e7, 1.0e7);
            const double y = BoundedNumberField(box, "LocationY", 0.0, -1.0e7, 1.0e7);
            json point = MakePoint("d" + std::to_string(index), true, "dead", x, y);
            point["playerName"] = "无名盒子";
            point["playerNameValid"] = true;
            point["heroName"] = "盒子";
            point["vitalsValid"] = true;
            point["health"] = 0.0;
            point["maxHealth"] = 100.0;
            point["distanceM"] = distance_to_local(x, y, 0.0);
            points.push_back(std::move(point));
        }
    }

    json state;
    state["status"] = "实时采集 · 房间=" + room_id + " · 玩家 " +
                      std::to_string(player_count) + " · 物资 " +
                      std::to_string(item_count);
    state["roomId"] = room_id;
    state["mapKey"] = map_info.first;
    state["mapName"] = map_info.second;
    state["sequence"] = sequence;
    state["driverOk"] = true;
    state["versionOk"] = true;
    state["localTeam"] = local_team;
    state["decoded"] = player_count;
    state["failed"] = 0;
    state["lootCount"] = item_count;
    state["lootContainerCount"] = 0;
    state["lootMetadataReady"] = items != nullptr;
    state["points"] = std::move(points);
    return state;
}

json BuildEmptyState(const std::string& room_id) {
    // 房间尚未收到快照时也返回完整结构，让浏览器无需区分“空房间”和“协议错误”。
    json state;
    state["status"] = "等待雷达数据推送 · 房间=" + room_id;
    state["roomId"] = room_id;
    state["mapKey"] = "unknown";
    state["mapName"] = "未知地图";
    state["sequence"] = 0;
    state["driverOk"] = false;
    state["versionOk"] = false;
    state["localTeam"] = -1;
    state["decoded"] = 0;
    state["failed"] = 0;
    state["lootCount"] = 0;
    state["lootContainerCount"] = 0;
    state["lootMetadataReady"] = false;
    state["points"] = json::array();
    return state;
}

bool StoreSnapshot(const json& payload, const std::string& room_id) {
    // 在锁内把线协议 DTO 转换为网页状态并原子地递增 sequence；
    // 浏览器轮询拿到的是同一房间某一次完整快照，不会看到跨版本的字段拼接。
    json state;
    {
        std::lock_guard<std::mutex> lock(g_rooms_mutex);
        if (g_rooms.find(room_id) == g_rooms.end() && g_rooms.size() >= kMaxRooms)
            return false;
        RoomState& room = g_rooms[room_id];
        const std::uint64_t next_sequence = room.sequence + 1;
        state = BuildStateFromSnapshot(payload, room_id, next_sequence);
        room.sequence = next_sequence;
        room.has_data = true;
        room.updated = Clock::now();
        room.state_json = state.dump();
        if (next_sequence == 1) {
            std::printf("[RadarServer] room '%s' first snapshot: map=%s players=%u loot=%u\n",
                        room_id.c_str(), state.value("mapKey", "unknown").c_str(),
                        state.value("decoded", static_cast<std::uint32_t>(0)),
                        state.value("lootCount", static_cast<std::uint32_t>(0)));
            std::fflush(stdout);
        }
    }
    return true;
}

std::string StateJsonForRoom(const std::string& room_id) {
    std::lock_guard<std::mutex> lock(g_rooms_mutex);
    const auto it = g_rooms.find(room_id);
    if (it != g_rooms.end() && it->second.has_data)
        return it->second.state_json;
    return BuildEmptyState(room_id).dump();
}

std::string RoomsJson() {
    json rooms = json::array();
    {
        std::lock_guard<std::mutex> lock(g_rooms_mutex);
        for (const auto& [room_id, state] : g_rooms) {
            rooms.push_back({
                {"roomId", room_id},
                {"sequence", state.sequence},
                {"hasData", state.has_data},
            });
        }
    }
    json response;
    response["ok"] = true;
    response["webRoot"] = g_web_root.u8string();
    response["rooms"] = std::move(rooms);
    return response.dump();
}

void HandleHttpRequest(Socket client, const std::string& method,
                       const std::string& target,
                       const RequestHeaders& headers) {
    // 只实现 GET/HEAD：/api/state、/api/health、/api/rooms 返回 JSON，
    // 其余路径作为 web-root 下的静态文件提供，并在规范化后检查目录逃逸。
    const std::size_t query_pos = target.find('?');
    const std::string raw_path =
        query_pos == std::string::npos ? target : target.substr(0, query_pos);
    const std::string query =
        query_pos == std::string::npos ? std::string() : target.substr(query_pos + 1);
    std::string path = UrlDecode(raw_path, false);
    const bool head_only = method == "HEAD";
    if (method != "GET" && !head_only) {
        SendHttpResponse(client, 405, "Method Not Allowed",
                         "text/plain; charset=utf-8", "Method Not Allowed");
        return;
    }
    if (path.empty() || path == "/")
        path = "/index.html";

    if (path == "/api/state") {
        if (!IsAuthorized(query, headers)) {
            SendHttpResponse(client, 401, "Unauthorized", "text/plain; charset=utf-8",
                             "Unauthorized", head_only);
            return;
        }
        const std::string room_id =
            Radar::NormalizeRoomId(QueryParam(query, "room"));
        SendHttpResponse(client, 200, "OK", "application/json; charset=utf-8",
                         StateJsonForRoom(room_id), head_only);
        return;
    }
    if (path == "/api/health") {
        if (!IsAuthorized(query, headers)) {
            SendHttpResponse(client, 401, "Unauthorized", "text/plain; charset=utf-8",
                             "Unauthorized", head_only);
            return;
        }
        std::size_t room_count = 0;
        {
            std::lock_guard<std::mutex> lock(g_rooms_mutex);
            room_count = g_rooms.size();
        }
        SendHttpResponse(client, 200, "OK", "application/json; charset=utf-8",
                         "{\"ok\":true,\"rooms\":" + std::to_string(room_count) + "}",
                         head_only);
        return;
    }
    if (path == "/api/rooms") {
        if (!IsAuthorized(query, headers)) {
            SendHttpResponse(client, 401, "Unauthorized", "text/plain; charset=utf-8",
                             "Unauthorized", head_only);
            return;
        }
        SendHttpResponse(client, 200, "OK", "application/json; charset=utf-8",
                         RoomsJson(), head_only);
        return;
    }

    if (path[0] != '/' || path[1] == '/' || path.find("..") != std::string::npos ||
        path.find('\\') != std::string::npos ||
        path.find(':') != std::string::npos ||
        path.find('\0') != std::string::npos) {
        SendHttpResponse(client, 403, "Forbidden", "text/plain; charset=utf-8",
                         "Forbidden", head_only);
        return;
    }
    // 先规范化符号链接，再用词法相对路径确认目标仍位于 web-root 内；
    // 仅检查 URL 中的 ".." 不足以阻止通过链接逃逸目录。
    std::error_code error;
    const auto file_path = std::filesystem::canonical(
        g_web_root / std::filesystem::u8path(path.substr(1)), error);
    if (error || !std::filesystem::is_regular_file(file_path, error)) {
        SendHttpResponse(client, 404, "Not Found", "text/plain; charset=utf-8",
                         "Not Found", head_only);
        return;
    }
    const auto relative = file_path.lexically_relative(g_web_root);
    if (relative.empty() || *relative.begin() == "..") {
        SendHttpResponse(client, 403, "Forbidden", "text/plain; charset=utf-8",
                         "Forbidden", head_only);
        return;
    }
    SendStaticFile(client, file_path, MimeType(path), head_only);
}

bool HandleWebSocketHandshake(Socket client, std::string_view key) {
    const std::string accept = WebSocketAccept(key);
    const std::string response =
        "HTTP/1.1 101 Switching Protocols\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Accept: " +
        accept + "\r\n\r\n";
    return SendAll(client, response.data(), response.size());
}

void HandleClient(Socket client) {
    // 每个连接在独立线程处理。先解析 HTTP 头并鉴权；同一端口既接受
    // Radar 的 WebSocket 快照写入，也接受浏览器的普通 HTTP 读取。
    if (!SetSocketTimeout(client, SO_RCVTIMEO, 5) ||
        !SetSocketTimeout(client, SO_SNDTIMEO, 5))
        return;

    SocketReader reader(client);
    std::string headers_text;
    if (!reader.ReadHttpHeaders(headers_text))
        return;
    const std::size_t line_end = headers_text.find("\r\n");
    const std::string first_line =
        headers_text.substr(0, line_end == std::string::npos ? headers_text.size()
                                                             : line_end);
    std::istringstream line_stream(first_line);
    std::string method;
    std::string target;
    line_stream >> method >> target;
    RequestHeaders headers;
    if (method.empty() || target.empty() || !ParseHeaders(headers_text, headers)) {
        SendHttpResponse(client, 400, "Bad Request", "text/plain; charset=utf-8",
                         "Bad Request", method == "HEAD");
        return;
    }
    if (g_access_token.empty() && !IsLoopbackRequest(headers)) {
        SendHttpResponse(client, 403, "Forbidden", "text/plain; charset=utf-8",
                         "Forbidden", method == "HEAD");
        return;
    }

    const auto upgrade_it = headers.find("upgrade");
    const auto key_it = headers.find("sec-websocket-key");
    const bool is_websocket =
        upgrade_it != headers.end() &&
        ToLower(upgrade_it->second).find("websocket") != std::string::npos &&
        key_it != headers.end() && !key_it->second.empty();
    if (is_websocket) {
        const std::size_t query_pos = target.find('?');
        const std::string query = query_pos == std::string::npos
            ? std::string()
            : target.substr(query_pos + 1);
        if (!IsAuthorized(query, headers)) {
            SendHttpResponse(client, 401, "Unauthorized", "text/plain; charset=utf-8",
                             "Unauthorized");
            return;
        }
        if (!HandleWebSocketHandshake(client, key_it->second))
            return;
        // WebSocket 接收端允许空闲等待生产者；发送超时仍保留用于识别断连。
        if (!SetSocketTimeout(client, SO_RCVTIMEO, 0))
            return;
        std::string message;
        while (g_running.load(std::memory_order_relaxed) &&
               ReadWebSocketMessage(client, reader, message)) {
            if (message.empty())
                continue;
            std::string raw;
            if (!DecompressZlib(message, raw))
                raw = message;
            try {
                const json payload = json::parse(raw);
                if (!payload.is_object())
                    throw std::runtime_error("payload is not a JSON object");
                std::string limit_error;
                if (!SnapshotWithinLimits(payload, limit_error)) {
                    std::fprintf(stderr, "[RadarServer] snapshot rejected: %s\n",
                                 limit_error.c_str());
                    continue;
                }
                const std::string room_raw =
                    StringField(payload, "roomId", Radar::kDefaultRoomId);
                const std::string room_id = Radar::NormalizeRoomId(room_raw);
                if (!StoreSnapshot(payload, room_id)) {
                    std::fprintf(stderr,
                                 "[RadarServer] snapshot rejected: room limit reached\n");
                }
            } catch (const std::exception& error) {
                std::fprintf(stderr, "[RadarServer] invalid snapshot: %s\n",
                             error.what());
            }
        }
        return;
    }

    HandleHttpRequest(client, method, target, headers);
}

// 即使没有新客户端也要周期性唤醒以检查停止标志；信号处理器只写标志，
// listener 的创建、轮询和关闭始终由主线程负责。
int WaitForConnection(Socket listener) {
#ifdef _WIN32
    WSAPOLLFD descriptor{listener, POLLIN, 0};
    return WSAPoll(&descriptor, 1, 250);
#else
    pollfd descriptor{listener, POLLIN, 0};
    const int result = poll(&descriptor, 1, 250);
    return result < 0 && errno == EINTR ? 0 : result;
#endif
}

int AcceptLoop(Socket listener) {
    // 限制同时存在的客户端，并为每个连接分离工作线程；退出时先关闭监听，
    // 再等待所有已登记连接结束，之后调用方才能销毁共享房间状态和 Winsock。
    std::mutex clients_mutex;
    std::condition_variable clients_done;
    std::set<Socket> clients;
    int result = 0;
    while (g_running.load(std::memory_order_relaxed)) {
        const int ready = WaitForConnection(listener);
        if (ready < 0) {
            std::fprintf(stderr, "RadarServer: poll failed err=%d\n", SocketError());
            result = 1;
            break;
        }
        if (ready == 0)
            continue;
        const Socket client = accept(listener, nullptr, nullptr);
        if (client == kInvalidSocket)
            continue;

        std::lock_guard<std::mutex> lock(clients_mutex);
        if (clients.size() >= kMaxClients) {
            CloseSocket(client);
            continue;
        }
        try {
            clients.insert(client);
            std::thread([&, client] {
                try {
                    HandleClient(client);
                } catch (const std::exception& error) {
                    std::fprintf(stderr, "[RadarServer] client handler failed: %s\n",
                                 error.what());
                } catch (...) {
                    std::fprintf(stderr, "[RadarServer] client handler failed\n");
                }
                // 每个工作线程只关闭自己负责的 socket，并在计数条件变量上通知主线程。
                std::lock_guard<std::mutex> cleanup(clients_mutex);
                CloseSocket(client);
                clients.erase(client);
                clients_done.notify_one();
            }).detach();
        } catch (const std::exception& error) {
            clients.erase(client);
            CloseSocket(client);
            std::fprintf(stderr, "[RadarServer] cannot start client: %s\n", error.what());
        }
    }

    // 对仍在线的连接执行 shutdown，唤醒阻塞中的 WebSocket 读取；
    // 等所有工作线程自行 close 并退出后，调用方才能安全执行 WSACleanup 和销毁房间数据。
    std::unique_lock<std::mutex> lock(clients_mutex);
    for (Socket client : clients)
        shutdown(client, kShutdownBoth);
    clients_done.wait(lock, [&] { return clients.empty(); });
    return result;
}

#ifdef _WIN32
BOOL WINAPI ConsoleCtrlHandler(DWORD ctrl_type) {
    if (ctrl_type == CTRL_C_EVENT || ctrl_type == CTRL_BREAK_EVENT ||
        ctrl_type == CTRL_CLOSE_EVENT || ctrl_type == CTRL_SHUTDOWN_EVENT) {
        g_running.store(false, std::memory_order_relaxed);
        return TRUE;
    }
    return FALSE;
}
#else
static_assert(std::atomic<bool>::is_always_lock_free);
void StopServer(int) {
    g_running.store(false, std::memory_order_relaxed);
}
#endif

std::filesystem::path ExecutableDirectory() {
#ifdef _WIN32
    wchar_t module_path[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, module_path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH)
        return {};
    return std::filesystem::path(module_path).parent_path();
#else
    std::error_code error;
    return std::filesystem::read_symlink("/proc/self/exe", error).parent_path();
#endif
}

bool ParsePort(const char* text, std::uint16_t& port) {
    if (!text || !*text)
        return false;
    char* end = nullptr;
    const unsigned long value = std::strtoul(text, &end, 10);
    if (!end || *end || value == 0 || value > 65535)
        return false;
    port = static_cast<std::uint16_t>(value);
    return true;
}

void PrintUsage(const char* program) {
    std::printf(
        "Usage: %s [--host 127.0.0.1] [--port 9000] "
        "[--token TOKEN] [--web-root web]\n"
        "  --host HOST       listen address (default: 127.0.0.1)\n"
        "  --port PORT       listen port (default: 9000)\n"
        "  --token TOKEN     access token for remote clients\n"
        "  --web-root DIR    frontend static directory (default: web)\n", program);
}

int RunServer(Socket listener, const std::string& host, std::uint16_t port) {
    // 绑定前解析监听地址；通配地址允许局域网访问，但 main 会强制要求 token。
    const int reuse = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    const bool wildcard_host = host.empty() || host == "0.0.0.0" || host == "*";
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    if (wildcard_host) {
        address.sin_addr.s_addr = htonl(INADDR_ANY);
    } else if (host == "localhost") {
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    } else if (inet_pton(AF_INET, host.c_str(), &address.sin_addr) != 1) {
        std::fprintf(stderr, "RadarServer: invalid host '%s'\n", host.c_str());
        return 2;
    }
    if (bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        std::fprintf(stderr, "RadarServer: bind %s:%u failed err=%d\n",
                     host.c_str(), port, SocketError());
        return 1;
    }
    if (listen(listener, SOMAXCONN) != 0) {
        std::fprintf(stderr, "RadarServer: listen failed err=%d\n", SocketError());
        return 1;
    }

    const char* access_host = wildcard_host || host == "localhost" ? "127.0.0.1" : host.c_str();
    std::printf("RadarServer listening on %s:%u\n", host.c_str(), port);
    std::printf("Open locally: http://%s:%u/?room=default\n", access_host, port);
    if (wildcard_host) {
        std::printf("From other devices: http://<server-lan-ip>:%u/?room=default\n",
                    port);
    }
    std::printf("WebSocket push endpoint: ws://%s:%u/\n", access_host, port);
    std::printf("Web root: %s\n", g_web_root.u8string().c_str());
    std::fflush(stdout);
    return AcceptLoop(listener);
}

}  // namespace

int main(int argc, char** argv) {
    // 启动阶段只解析参数并校验安全边界，随后初始化 Winsock/信号处理与监听 socket。
    std::string host = "127.0.0.1";
    std::uint16_t port = 9000;
    std::string access_token;
    std::string web_root_arg;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--help") == 0 ||
            std::strcmp(argv[i], "-h") == 0) {
            PrintUsage(argv[0]);
            return 0;
        }
        if (std::strcmp(argv[i], "--host") == 0 && i + 1 < argc) {
            host = argv[++i];
        } else if (std::strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            if (!ParsePort(argv[++i], port)) {
                std::fprintf(stderr, "RadarServer: invalid port\n");
                return 2;
            }
        } else if (std::strcmp(argv[i], "--token") == 0 && i + 1 < argc) {
            access_token = argv[++i];
        } else if (std::strcmp(argv[i], "--web-root") == 0 && i + 1 < argc) {
            web_root_arg = argv[++i];
        } else {
            std::fprintf(stderr, "RadarServer: unknown argument '%s'\n",
                         argv[i]);
            PrintUsage(argv[0]);
            return 2;
        }
    }

    if (!access_token.empty() && !Radar::IsValidAccessToken(access_token)) {
        std::fprintf(stderr,
                     "RadarServer: token must contain 1-64 ASCII letters, digits, '-' or '_'\n");
        return 2;
    }
    const bool loopback_host = host == "127.0.0.1" || host == "localhost";
    if (!loopback_host && access_token.empty()) {
        std::fprintf(stderr,
                     "RadarServer: --token is required when listening beyond localhost\n");
        return 2;
    }
    g_access_token = access_token;

    if (web_root_arg.empty()) {
        const auto exe_web = ExecutableDirectory() / "web";
        if (std::filesystem::is_directory(exe_web))
            g_web_root = exe_web;
        else
            g_web_root = std::filesystem::current_path() / "web";
    } else {
        g_web_root = std::filesystem::u8path(web_root_arg);
    }
    std::error_code path_error;
    const auto web_root = std::filesystem::canonical(g_web_root, path_error);
    if (path_error || !std::filesystem::is_directory(web_root, path_error)) {
        std::fprintf(stderr, "RadarServer: web root not found: %s\n",
                     g_web_root.u8string().c_str());
        return 2;
    }

    g_web_root = web_root;

#ifdef _WIN32
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        std::fprintf(stderr, "RadarServer: WSAStartup failed\n");
        return 1;
    }

    SetConsoleCtrlHandler(ConsoleCtrlHandler, TRUE);
    const Socket listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
#else
    std::signal(SIGINT, StopServer);
    std::signal(SIGTERM, StopServer);
    // Linux 上只让 listener 非阻塞，accept 得到的连接保持阻塞语义，便于逐连接读写。
    const Socket listener = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, IPPROTO_TCP);
#endif
    int result = 1;
    if (listener == kInvalidSocket) {
        std::fprintf(stderr, "RadarServer: socket() failed err=%d\n", SocketError());
    } else {
        result = RunServer(listener, host, port);
        CloseSocket(listener);
    }
#ifdef _WIN32
    WSACleanup();
#endif
    return result;
}
