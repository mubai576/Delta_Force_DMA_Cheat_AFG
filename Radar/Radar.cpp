#include "Radar.h"
#include "../Function/Logger.h"
#include <string>
#include <nlohmann/json.hpp>
#include <unordered_map>
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <boost/optional.hpp>
#include <mutex>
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
    static bool connecting = false;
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

    int Connect(const char* IP, int Port) {
        //你现在这个情况就是多线程了，一边在连接，一边在update，要不就把连接那边，写成一个变量，update去检查他，然后这样就是单线程了，不会有这个问题了
        {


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

                //ws->set_option(beast::websocket::stream_base::decorator(
                //    [](beast::websocket::request_type& req) {
                //        req.set(beast::http::field::content_encoding, "utf-8");
                //    }));

                ws->binary(true);
                ws->handshake(IP, "/");

                return 0;
            }
            catch (const std::exception& e) {
                LOG_WARN("Radar", "Connect exception: %s", e.what());
                ws.reset();
                io_context.reset();
                return -1;
            }
        }
    }

    bool IsDisconnected() {
        
        return !ws || !ws->is_open();
    }

    void Disconnect() {
        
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

    void Updata(std::vector<Player>& Players, std::vector<Item>& Items, std::vector<DeadBox>& DeadBoxs, std::string map) {
        static json lastdata;

        if (IsDisconnected()) {
            Radar::Disconnect();
            LOG_DEBUG("Radar", "尝试重连");
            Connect(开关.网页雷达IP, atoi(开关.网页雷达端口));
            std::this_thread::sleep_for(std::chrono::seconds(2));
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

        if (lastdata == data) return;
        lastdata = data;

        try {
            std::string zip = compress_string(data.dump());
           
            if (ws && ws->is_open()) {
                ws->write(asio::buffer(zip));
            }
            else {
                Disconnect();
            }
        }
        catch (const std::exception& e) {
            LOG_WARN("Radar", "Write exception: %s", e.what());
            Disconnect();
        }
    }

    QRCodeImage GenerateQRCode(const std::string& host, const std::string& ip, const std::string& port) {
        std::string url = "http://" + host + "/?version=10&ip=" + ip + "&port=" + port;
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



