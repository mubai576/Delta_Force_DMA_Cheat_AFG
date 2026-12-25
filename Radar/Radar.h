#pragma once
#include <vector>
#include <string>
#include <qrencode.h>
#include "RoomId.h"


namespace Radar
{
    struct QRCodeImage {
        std::vector<unsigned char> pixels;
        int width = 0;
        int height = 0;
    };
    struct DeadBox
    {
        bool IsAi = false;
        float LocationX = 0;
        float LocationY = 0;
    };
    struct Player
    {
        float AngleX = 0;
        float AngleY = 0.0;//无用
        int ArmorHealth = 0;
        int ArmorLevel = 0;
        int HeadHealth = 0;
        int HeadLevel = 0;
        float Health = 0;
        std::string HeroName = "None";
        bool IsAi = false;
        bool IsBoss = false;
        bool IsDown = false;//无用
        bool IsTeam = false;//是自己一队
        bool Local = false;//是自己
        float LocationX = 0;
        float LocationY = 0;
        std::string Name = "None";
        int TeamId = 0;
        int Type = 0;//无用
        std::string WeaponName = "None";
    };
    struct Item
    {
        std::string IdName = "0";//物品的id，用于匹配图片
        std::string ItemName = "None";//物品的名字
        float LocationX = 0;
        float LocationY = 0;
        int Quality = 0;//等级
        int Type = 0;//类型
        int price = 0;//价值
    };
    /*
    返回-1链接失败，0成功,1已经链接
    */
    int Connect(const char* IP, int Port, const char* access_token = nullptr);
    void SetConnectionConfig(const char* IP, int Port, const char* access_token,
                             const char* room_id);
    void SetEnabled(bool enabled);
    bool IsEnabled();
    /*
    map参数
    map_
    */
    void Updata(std::vector<Player>& Players, std::vector<Item>& Items, std::vector<DeadBox>& DeadBoxs, std::string map);

    /*
    判断是否断开
    */
    bool IsDisconnected();
    /*
    主动断开或者被动断开后，都调用一下这个函数，不然SB没指针
    */
    void Disconnect();
    QRCodeImage GenerateQRCode(const std::string& host, const std::string& ip,
                               const std::string& port,
                               const std::string& room_id = kDefaultRoomId,
                               const std::string& access_token = {});
    bool SaveQRCodeToPNG(const QRCodeImage& qr, const std::string& filename);
}
