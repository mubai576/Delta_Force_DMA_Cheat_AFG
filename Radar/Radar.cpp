#include "Radar.h"
#include "../Function/Logger.h"
#include <string>
#include <nlohmann/json.hpp>
#include <unordered_map>
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <boost/optional.hpp>
#include <mutex>
#include <atomic>
#include <cstdlib>  
#include <ctime>   
#include <zlib.h>
#include "../Update/Update.h"
//#include <qrencode.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../Imgui/stb_image_write.h"


using namespace boost;
using namespace nlohmann;

namespace Radar {

   
    static std::unique_ptr<asio::io_context> io_context;
    static std::unique_ptr<beast::websocket::stream<asio::ip::tcp::socket>> ws;
    static std::mutex radar_mutex;
    static std::atomic<bool> snapshot_pending{true};
    static std::atomic<bool> radar_enabled{false};
    static bool connecting = false;
    static std::string server_ip = "127.0.0.1";
    static int server_port = 9000;
    static std::string server_token;
    static std::string room_id = kDefaultRoomId;

    int ConnectLocked(const char* IP, int Port, const char* access_token) {
        if (!IP || !*IP || Port <= 0 || Port > 65535) return -1;

        try {
            io_context = std::make_unique<asio::io_context>();
            ws = std::make_unique<beast::websocket::stream<asio::ip::tcp::socket>>(*io_context);

            asio::ip::tcp::resolver resolver(*io_context);
            auto const results = resolver.resolve(IP, std::to_string(Port));
            asio::connect(ws->next_layer(), results.begin(), results.end());

            ws->set_option(beast::websocket::stream_base::timeout{
                std::chrono::seconds(5),
                std::chrono::seconds(10),
                false
            });

            const std::string token = NormalizeAccessToken(access_token ? access_token : "");
            if (!token.empty()) {
                const std::string authorization = "Bearer " + token;
                ws->set_option(beast::websocket::stream_base::decorator(
                    [authorization](beast::websocket::request_type& request) {
                        request.set(beast::http::field::authorization, authorization);
                    }));
            }

            ws->binary(true);
            ws->handshake(IP, "/");
            snapshot_pending.store(true, std::memory_order_release);
            return 0;
        }
        catch (const std::exception& e) {
            LOG_WARN("Radar", "Connect exception: %s", e.what());
            ws.reset();
            io_context.reset();
            return -1;
        }
    }

    void DisconnectLocked() {
        snapshot_pending.store(true, std::memory_order_release);
        if (ws && ws->is_open()) {
            try {
                ws->close(beast::websocket::close_code::normal);
            }
            catch (const std::exception& e) {
                LOG_WARN("Radar", "Close failed: %s", e.what());
            }
        }
        ws.reset();
        io_context.reset();
    }

    std::string compress_string(const std::string& str) {
        z_stream zs{};
        deflateInit(&zs, Z_BEST_COMPRESSION);
        zs.next_in = (Bytef*)str.data();
        zs.avail_in = static_cast<uInt>(str.size());
        int ret;
        char outbuffer[32768];
        std::string outstring;
        do {
            zs.next_out = reinterpret_cast<Bytef*>(outbuffer);
            zs.avail_out = sizeof(outbuffer);
            ret = deflate(&zs, Z_FINISH);
            if (outstring.size() < zs.total_out) {
                outstring.append(outbuffer, zs.total_out - outstring.size());
            }
        } while (ret == Z_OK);
        deflateEnd(&zs);
        if (ret != Z_STREAM_END) {
            throw std::runtime_error("Exception during zlib compression.");
        }
        return outstring;
    }

    int Connect(const char* IP, int Port, const char* access_token) {
        std::lock_guard<std::mutex> lock(radar_mutex);
        server_ip = IP ? IP : "";
        server_port = Port;
        server_token = NormalizeAccessToken(access_token ? access_token : "");
        return ConnectLocked(server_ip.c_str(), server_port, server_token.c_str());
    }

    void SetConnectionConfig(const char* IP, int Port, const char* access_token,
                             const char* configured_room_id) {
        std::lock_guard<std::mutex> lock(radar_mutex);
        server_ip = IP ? IP : "";
        server_port = Port;
        server_token = NormalizeAccessToken(access_token ? access_token : "");
        room_id = NormalizeRoomId(configured_room_id ? configured_room_id : "");
    }

    void SetEnabled(bool enabled) {
        radar_enabled.store(enabled, std::memory_order_release);
    }

    bool IsEnabled() {
        return radar_enabled.load(std::memory_order_acquire);
    }

    bool IsDisconnected() {
        std::lock_guard<std::mutex> lock(radar_mutex);
        return !ws || !ws->is_open();
    }

    void Disconnect() {
        std::lock_guard<std::mutex> lock(radar_mutex);
        DisconnectLocked();
    }

    // 此处只处理已经解释完成的雷达数据：组织协议载荷、压缩并通过 WebSocket 发送。
    // 内存读取、坐标解密和生产数据的时机均由上游采集层负责。
    void Updata(std::vector<Player>& Players, std::vector<Item>& Items, std::vector<DeadBox>& DeadBoxs, std::string map) {
        static json lastdata;

        if (!IsEnabled()) return;

        std::string reconnect_ip;
        int reconnect_port = 9000;
        std::string reconnect_token;
        std::string current_room_id;
        {
            std::lock_guard<std::mutex> lock(radar_mutex);
            reconnect_ip = server_ip;
            reconnect_port = server_port;
            reconnect_token = server_token;
            current_room_id = room_id;
        }

        if (IsDisconnected()) {
            if (!IsEnabled()) return;
            Radar::Disconnect();
            LOG_DEBUG("Radar", "尝试重连");
            Connect(reconnect_ip.c_str(), reconnect_port, reconnect_token.c_str());
            std::this_thread::sleep_for(std::chrono::seconds(2));
            if (!IsEnabled()) {
                Radar::Disconnect();
                return;
            }
        }

        json data;
        for (const auto& d : DeadBoxs) data["DeadBox"].push_back({ {"IsAi", d.IsAi}, {"LocationX", d.LocationX}, {"LocationY", d.LocationY} });
        for (const auto& i : Items) data["Item"].push_back({ {"IdName", i.IdName}, {"ItemName", i.ItemName}, {"LocationX", i.LocationX}, {"LocationY", i.LocationY}, {"Quality", i.Quality}, {"Type", i.Type}, {"price", i.price} });
        for (const auto& p : Players) data["Player"].push_back({
            {"AngleX", p.AngleX}, {"AngleY", p.AngleY}, {"ArmorHealth", p.ArmorHealth}, {"ArmorLevel", p.ArmorLevel},
            {"HeadHealth", p.HeadHealth}, {"HeadLevel", p.HeadLevel}, {"Health", p.Health}, {"HeroName", p.HeroName},
            {"IsAi", p.IsAi}, {"IsBoss", p.IsBoss}, {"IsDown", p.IsDown}, {"IsTeam", p.IsTeam},
            {"Local", p.Local}, {"LocationX", p.LocationX}, {"LocationY", p.LocationY}, {"Name", p.Name},
            {"TeamId", p.TeamId}, {"Type", p.Type}, {"WeaponName", p.WeaponName}
            });
        data["map"] = map;
        data["roomId"] = current_room_id;

        try {
            std::string zip = compress_string(data.dump());
            std::lock_guard<std::mutex> lock(radar_mutex);
            if (!radar_enabled.load(std::memory_order_acquire)) {
                DisconnectLocked();
                return;
            }
            if (ws && ws->is_open() &&
                !snapshot_pending.load(std::memory_order_acquire) && lastdata == data)
                return;

            if (ws && ws->is_open()) {
                ws->write(asio::buffer(zip));
                lastdata = data;
                snapshot_pending.store(false, std::memory_order_release);
            }
            else {
                DisconnectLocked();
            }
        }
        catch (const std::exception& e) {
            LOG_WARN("Radar", "Write exception: %s", e.what());
            std::lock_guard<std::mutex> lock(radar_mutex);
            DisconnectLocked();
        }
    }

    QRCodeImage GenerateQRCode(const std::string& host, const std::string& ip,
                               const std::string& port,
                               const std::string& room_id,
                               const std::string& access_token) {
        const std::string url = BuildWebUrl(host, ip, port, room_id, access_token);
        QRcode* qrcode = QRcode_encodeString(url.c_str(), 0, QR_ECLEVEL_Q, QR_MODE_8, 1);
        if (!qrcode) return {};
        int size = qrcode->width, scale = 4, imgWidth = size * scale;
        QRCodeImage result;
        result.width = result.height = imgWidth;
        result.pixels.resize(imgWidth * imgWidth, 255);
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
                if (qrcode->data[y * size + x] & 0x01)
                    for (int dy = 0; dy < scale; ++dy)
                        for (int dx = 0; dx < scale; ++dx)
                            result.pixels[(y * scale + dy) * imgWidth + (x * scale + dx)] = 0;
        QRcode_free(qrcode);
        return result;
    }

    bool SaveQRCodeToPNG(const QRCodeImage& qr, const std::string& filename) {
        return !qr.pixels.empty() && qr.width && qr.height && stbi_write_png(filename.c_str(), qr.width, qr.height, 1, qr.pixels.data(), qr.width);
    }

} // namespace Radar



