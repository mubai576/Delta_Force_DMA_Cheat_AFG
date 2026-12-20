#include "Function.h"
#include "../Menu/Menu.h"
#include <devguid.h>
#include <SetupAPI.h>
#include "../RTModel/RTModel.h"
#include <unordered_set>
#include "NamePool.hpp"

#define STB_IMAGE_IMPLEMENTATION
#include "../Imgui/stb_image.h"

std::map<std::string, Item> ItemMap;
Camera GameCamera;
float px, py;
bool KmBoxNet状态 = false;
bool KmBoxBPro状态 = false;

static int LastWeaponID = -1;
static float LastFOV = -1;

uint64_t decrypt_buffer(unsigned int bufferSize, unsigned char* buffer) {
    uint64_t result = 9 * (bufferSize / 9);

    switch (bufferSize % 9) {
    case 0:
        if (*buffer) {
            result = 0;
            do {
                buffer[result] ^= (uint8_t)(bufferSize + (bufferSize & 0x1F) + 0x80) | 0x7F;
                result++;
            } while (result < bufferSize);
        }
        break;
    case 1:
        if (*buffer) {
            result = 0;
            do {
                buffer[result] ^= (uint8_t)(bufferSize + (bufferSize ^ 0xDF) + 0x80) | 0x7F;
                result++;
            } while (result < bufferSize);
        }
        break;
    case 2:
        if (*buffer) {
            result = 0;
            do {
                buffer[result] ^= (uint8_t)(bufferSize + (bufferSize | 0xCF) + 0x80) | 0x7F;
                result++;
            } while (result < bufferSize);
        }
        break;
    case 3:
        if (*buffer) {
            result = 0;
            do {
                buffer[result] ^= (uint8_t)(33 * bufferSize + 0x80) | 0x7F;
                result++;
            } while (result < bufferSize);
        }
        break;
    case 4:
        if (*buffer) {
            result = 0;
            do {
                buffer[result] ^= (uint8_t)(bufferSize + (bufferSize >> 2) + 0x80) | 0x7F;
                result++;
            } while (result < bufferSize);
        }
        break;
    case 5:
        if (*buffer) {
            result = 0;
            do {
                buffer[result] ^= (uint8_t)(3 * (bufferSize - 41)) | 0x7F;
                result++;
            } while (result < bufferSize);
        }
        break;
    case 6:
        if (*buffer) {
            result = 0;
            do {
                buffer[result] ^= (uint8_t)(bufferSize + ((4 * bufferSize) | 5) + 0x80) | 0x7F;
                result++;
            } while (result < bufferSize);
        }
        break;
    case 7:
        if (*buffer) {
            result = 0;
            do {
                buffer[result] ^= (uint8_t)(bufferSize + ((bufferSize >> 4) | 7) + 0x80) | 0x7F;
                result++;
            } while (result < bufferSize);
        }
        break;
    case 8:
        if (*buffer) {
            result = 0;
            do {
                buffer[result] ^= (uint8_t)(bufferSize + (bufferSize ^ 0xC) + 0x80) | 0x7F;
                result++;
            } while (result < bufferSize);
        }
        break;
    default:
        if (*buffer) {
            result = 0;
            do {
                buffer[result] ^= (uint8_t)(bufferSize + (bufferSize ^ 0x40) + 0x80) | 0x7F;
                result++;
            } while (result < bufferSize);
        }
        break;
    }
    return result;
}

// Retained for source compatibility; GetFname uses the synchronized resolver cache.
// Call ClearFnameCache(), rather than clearing this legacy map, to invalidate names.
std::map<int, std::string> g_FnameCache;
namespace {
    name_pool::Resolver& FnameResolver() {
        static name_pool::Resolver resolver;
        return resolver;
    }
}

void ClearFnameCache() {
    FnameResolver().ClearCache();
}

std::string GetFname(int Index) {
    // Capture one reader/session identity; do not mix live globals inside a scan.
    const auto identity = mem::ReaderIdentity();
    const auto pid = DmaData::PID;
    const auto base = mem::Baseaddr;
    const bool isCr3 = mem::isCr3;
    const std::uint64_t version = static_cast<std::uint64_t>(开关.国际服) |
        (static_cast<std::uint64_t>(开关.台服) << 1) | (static_cast<std::uint64_t>(isCr3) << 2);
    const name_pool::Context context{
        base, static_cast<std::uint32_t>(pid), Off.GFName,
        version, static_cast<std::uintptr_t>(identity)
    };
    const name_pool::Reader reader = [identity, pid, base, isCr3](std::uint64_t address, void* buffer, std::size_t size) {
        const auto sameSession = [=]() {
            return mem::ReaderIdentity() == identity && DmaData::PID == pid &&
                mem::Baseaddr == base && mem::isCr3 == isCr3;
        };
        if (!mem::ReaderReady() || pid <= 0 || size > 0xFFFFFFFFULL || !sameSession()) return false;
        // mem::Read enforces complete, fresh reads and handles the active CR3 mode.
        return mem::Read(address, buffer, size) && sameSession();
    };
    const auto name=FnameResolver().Resolve(context, Index, reader,
        [](unsigned int length, unsigned char* buffer) { decrypt_buffer(length, buffer); },
        [](const std::string& message) { LOG("[NamePool] %s\n", message.c_str()); });
    return mem::ReaderIdentity()==identity && DmaData::PID==pid && mem::Baseaddr==base &&
        mem::isCr3==isCr3 ? name : "None";
}

std::vector<KeyRoom>GetKtyroom(std::string MapName) {

    if (MapName == u8"零号大坝")
    {
        static const std::vector<KeyRoom> DBKey = {
            KeyRoom{u8"东楼经理室",6,FVector(10029.812500,-16203.713867,724.484131)},
            KeyRoom{u8"变电站技术室",6,FVector(12028.637695,7191.133301,525.814941)},
            KeyRoom{u8"西楼调控房",5,FVector(4893.195801,-21366.078125,728.762939)},
            KeyRoom{u8"西楼监视室",5,FVector(6257.988281,-18204.814453,729.673584)},
            KeyRoom{u8"售票办公室",4,FVector(35494.761719,25123.781250,3153.968506)},
            KeyRoom{u8"军营保管室",4,FVector(-20237.244141,-25270.808594,1758.612427)},
            KeyRoom{u8"设备领用室",5,FVector(12267.282227,-17873.195312,199.348618)},
            KeyRoom{u8"水泥厂宿舍201",4,FVector(-27527.087891,-3785.617676,298.301575)},
            KeyRoom{u8"中心贵宾室",4,FVector(36890.476562,20949.390625,3885.793213)},
            KeyRoom{u8"水泥厂办公室",4,FVector(-19404.158203,530.051025,-84.251022)},
            KeyRoom{u8"地下通道钥匙",4,FVector(1073.791016,-225.485291,-2512.289795)},
            KeyRoom{u8"西楼医务室",3,FVector(6316.950195,-18361.904297,185.159409)},
            KeyRoom{u8"西楼医务室",3,FVector(5708.073730,13542.834961,313.095764)},
        };

        return DBKey;
    }

    if (MapName == u8"长弓溪谷")
    {
        static const std::vector<KeyRoom> CGKey = {
            KeyRoom{u8"酒店国王房",6,FVector(25860.998047,12113.690430,452.258179)},
            KeyRoom{u8"雷达无人机平台",6,FVector(-52777.457031,-743.846069,5366.166016)},
            KeyRoom{u8"酒店王子房",5,FVector(22573.312500,10758.807617,-91.783325)},
            KeyRoom{u8"雷达数据中心",5,FVector(-51893.339844,-489.767090,5378.565430)},
            KeyRoom{u8"实验楼资料室",5,FVector(-37371.718750,-45.112183,2323.155762)},
            KeyRoom{u8"酒店黑桃房",5,FVector(30966.001953,5716.739746,-105.284798)},
            KeyRoom{u8"雷达站控制室",5,FVector(-52166.343750,110.197510,5378.652344)},
            KeyRoom{u8"实验楼办公室",5,FVector(-37162.902344,670.450256,3430.226562)},
            KeyRoom{u8"酒店将军房",5,FVector(27146.632812,12726.365234,-89.813843)},
            KeyRoom{u8"酒店方片房",5,FVector(30966.337891,8802.279297,-106.527283)},
            KeyRoom{u8"小镇餐厅",4,FVector(-779.509766,-21322.849609,2683.958496)},
            //KeyRoom{u8"运输机会议室",4,FVector()},
            KeyRoom{u8"雷达站会议室",4,FVector(-48454.773438,-1344.429199,3296.167480)},
            KeyRoom{u8"检查站库房",3,FVector(48170.980469,28528.818359,-45.243591)},
            KeyRoom{u8"雷达侧门钥匙",3,FVector(-48167.750000,6214.383789,3293.633789)},
            KeyRoom{u8"牧场管理房",3,FVector(24733.779297,60734.871094,640.957764)},
            KeyRoom{u8"铁脊车站售票室",3,FVector(5462.390625,-55394.363281,2276.620605)},
        };

        return CGKey;
    }

    if (MapName == u8"巴克什")
    {
        static const std::vector<KeyRoom> BKSKey = {
            KeyRoom{u8"地下金库储藏间",6,FVector(25860.998047,12113.690430,452.258179)},
            KeyRoom{u8"总裁会议室",6,FVector(-52777.457031,-743.846069,5366.166016)},
            KeyRoom{u8"旅店用餐间",6,FVector(22573.312500,10758.807617,-91.783325)},
            KeyRoom{u8"Relink植入手术室",5,FVector(-51893.339844,-489.767090,5378.565430)},
            KeyRoom{u8"博物馆展厅套间",6,FVector(-37371.718750,-45.112183,2323.155762)},
            KeyRoom{u8"老浴场贵宾室",6,FVector(30966.001953,5716.739746,-105.284798)},
            KeyRoom{u8"医疗会议室",5,FVector(-52166.343750,110.197510,5378.652344)},
            KeyRoom{u8"博物馆废弃展厅",5,FVector(-37162.902344,670.450256,3430.226562)},
            KeyRoom{u8"1号审讯室",5,FVector(27146.632812,12726.365234,-89.813843)},
            KeyRoom{u8"生物数据机房",5,FVector(30966.337891,8802.279297,-106.527283)},
            KeyRoom{u8"海洋监测厅",4,FVector(-779.509766,-21322.849609,2683.958496)},
            KeyRoom{u8"老浴场餐厅",4,FVector(-48454.773438,-1344.429199,3296.167480)},
            KeyRoom{u8"门诊室",5,FVector(48170.980469,28528.818359,-45.243591)},
            KeyRoom{u8"旅店员工休息室",4,FVector(-48167.750000,6214.383789,3293.633789)},
            KeyRoom{u8"博物馆监控室",5,FVector(24733.779297,60734.871094,640.957764)},
            KeyRoom{u8"东城民宅卧室",4,FVector(5462.390625,-55394.363281,2276.620605)},
            KeyRoom{u8"巴别塔供电权限卡",5,FVector(5462.390625,-55394.363281,2276.620605)},
            KeyRoom{u8"西域民宅卧室",4,FVector(5462.390625,-55394.363281,2276.620605)},
        };

        return BKSKey;
    }

    return std::vector<KeyRoom>{};
}


bool LoadTextureFromFile(const char* filename, ID3D11ShaderResourceView** out_srv, int* out_width, int* out_height)
{
    // Load from disk into a raw RGBA buffer
    int image_width = 0;
    int image_height = 0;
    unsigned char* image_data = stbi_load(filename, &image_width, &image_height, NULL, 4);
    if (image_data == NULL)
        return false;

    // Create texture
    D3D11_TEXTURE2D_DESC desc;
    ZeroMemory(&desc, sizeof(desc));
    desc.Width = image_width;
    desc.Height = image_height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;

    ID3D11Texture2D* pTexture = NULL;
    D3D11_SUBRESOURCE_DATA subResource{};
    subResource.pSysMem = image_data;
    subResource.SysMemPitch = desc.Width * 4;
    subResource.SysMemSlicePitch = 0;
    g_pd3dDevice->CreateTexture2D(&desc, &subResource, &pTexture);

    // Create texture view
    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc;
    ZeroMemory(&srvDesc, sizeof(srvDesc));
    srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = desc.MipLevels;
    srvDesc.Texture2D.MostDetailedMip = 0;
    g_pd3dDevice->CreateShaderResourceView(pTexture, &srvDesc, out_srv);
    pTexture->Release();

    *out_width = image_width;
    *out_height = image_height;
    stbi_image_free(image_data);

    return true;
}

bool ReadWeaponConfig2(const std::string& filename, int weaponID, float fov, 菜单开关& settings) {
    std::ifstream infile(filename);
    if (infile.is_open()) {
        std::string line;
        while (std::getline(infile, line)) {
            std::istringstream iss(line);
            WeaponConfig config{};
            if (iss >> config.WeaponID >> config.FOV >> config.XAxisStrength >> config.YAxisStrength >>
                config.SecondStageDelay >> config.SecondStageXAxisStrength >> config.SecondStageYAxisStrength) {
                // 如果找到匹配的WeaponID和FOV
                if (config.WeaponID == weaponID && config.FOV == fov) {
                    // 将读取的数据赋值给开关对象
                    settings.压枪X轴力度 = config.XAxisStrength;
                    settings.压枪Y轴力度 = config.YAxisStrength;
                    settings.第二阶段延迟 = config.SecondStageDelay;
                    settings.第二阶段X轴力度 = config.SecondStageXAxisStrength;
                    settings.第二阶段Y轴力度 = config.SecondStageYAxisStrength;
                    infile.close();
                    return true; // 成功找到并赋值
                }
            }
        }
        infile.close();
    }

    settings.压枪X轴力度 = 0;
    settings.压枪Y轴力度 = 5;
    settings.第二阶段延迟 = 50;
    settings.第二阶段X轴力度 = 0;
    settings.第二阶段Y轴力度 = 0;

    return false; // 未找到匹配的配置
}

void CheckAndUpdateWeaponConfig() {
    // 获取当前WeaponID和FOV（跨线程快照）
    int currentWeaponID = 0; float currentFOV = 0.0f;
    { std::shared_lock<std::shared_mutex> _pl(PlayerLock); currentWeaponID = (int)GData::LPlayere.WeaponID; }
    { std::shared_lock<std::shared_mutex> _cl(CamLock); currentFOV = GData::ACamera.FOV; }

    // 判断WeaponID和FOV是否变动
    if (currentWeaponID != LastWeaponID || currentFOV != LastFOV) {
        // 调用ReadWeaponConfig2加载新的配置
        ReadWeaponConfig2("weapon_configs.txt", currentWeaponID, static_cast<int>(currentFOV), 开关);

        // 更新记录值
        LastWeaponID = currentWeaponID;
        LastFOV = currentFOV;
    }
}

FVector2D DrawRadar(FVector2D MYxy, FVector2D Dxy, float MyYaw, float X, float Y) {
    Dxy.X = (Dxy.X - MYxy.X) / 120;
    Dxy.Y = (Dxy.Y - MYxy.Y) / 120;

    float R = std::sqrt(Dxy.X * Dxy.X + Dxy.Y * Dxy.Y);

    float Angle;
    if (Dxy.X > 0) {
        Angle = std::atan(Dxy.Y / Dxy.X) * 180 / 3.141592653589793238;
    }
    else if (Dxy.X < 0 && Dxy.Y >= 0) {
        Angle = (std::atan(Dxy.Y / Dxy.X) + 3.141592653589793238) * 180 / 3.141592653589793238;
    }
    else if (Dxy.X < 0 && Dxy.Y < 0) {
        Angle = (std::atan(Dxy.Y / Dxy.X) - 3.141592653589793238) * 180 / 3.141592653589793238;
    }
    else {
        if (Dxy.Y > 0) {
            Angle = 90;
        }
        else if (Dxy.Y < 0) {
            Angle = -90;
        }
        else {
            Angle = 0;
        }
    }

    Angle = MyYaw - Angle;
    Angle = Angle * 3.141592653589793238 / 180;

    FVector2D Point;
    Point.X = X - (R * std::sin(Angle));
    Point.Y = Y - (R * std::cos(Angle));

    Point.X = (std::max)(0.0f, (std::min)((float)px * 2, Point.X));
    Point.Y = (std::max)(0.0f, (std::min)((float)py * 2, Point.Y));

    return Point;
}

bool GetBox(std::string BoxName) {

    if (开关.快递箱 && BoxName == u8"快递箱")return true;
    if (开关.医疗包 && BoxName == u8"医疗包")return true;
    if (开关.收纳盒 && BoxName == u8"收纳盒")return true;
    if (开关.电脑机箱 && BoxName == u8"电脑机箱")return true;
    if (开关.垃圾箱 && BoxName == u8"垃圾箱")return true;
    if (开关.抽屉柜 && BoxName == u8"抽屉柜")return true;
    if (开关.一件衣服 && BoxName == u8"一件衣服")return true;
    if (开关.保险箱 && BoxName == u8"保险箱")return true;
    if (开关.大武器箱 && BoxName == u8"大武器箱")return true;
    if (开关.旅行包 && BoxName == u8"旅行包")return true;
    if (开关.鸟窝 && BoxName == u8"鸟窝")return true;
    if (开关.弹药箱 && BoxName == u8"弹药箱")return true;
    if (开关.高级旅行箱 && BoxName == u8"高级旅行箱")return true;
    if (开关.工具柜 && BoxName == u8"工具柜")return true;
    if (开关.服务器 && BoxName == u8"服务器")return true;
    if (开关.手提箱 && BoxName == u8"手提箱")return true;
    if (开关.医疗物资堆 && BoxName == u8"医疗物资堆")return true;
    if (开关.航空储物箱 && BoxName == u8"航空储物箱")return true;
    if (开关.藏匿物 && BoxName == u8"藏匿物")return true;
    if (开关.野外物资箱 && BoxName == u8"野外物资箱")return true;
    if (开关.小保险箱 && BoxName == u8"小保险箱")return true;
    if (开关.登山包 && BoxName == u8"登山包")return true;
    if (开关.高级储物箱 && BoxName == u8"高级储物箱")return true;

    return false;
}

PBox GetIsPBoxinfo(int BoxID) {

    if (BoxID == 902)return { u8"快递箱", D快递箱,To_ImColor(开关.快递箱颜色) };
    if (BoxID == 945)return { u8"快递箱", D快递箱 ,To_ImColor(开关.快递箱颜色) };
    if (BoxID == 905)return { u8"医疗包", D医疗包 ,To_ImColor(开关.医疗包颜色) };
    if (BoxID == 906)return { u8"收纳盒", D收纳盒 ,To_ImColor(开关.收纳盒颜色) };
    if (BoxID == 909)return { u8"电脑机箱", D电脑机箱 ,To_ImColor(开关.电脑机箱颜色) };
    if (BoxID == 913)return { u8"垃圾箱", D垃圾箱 ,To_ImColor(开关.垃圾箱颜色) };
    if (BoxID == 914)return { u8"抽屉柜", D抽屉柜 ,To_ImColor(开关.抽屉柜颜色) };
    if (BoxID == 916)return { u8"一件衣服", D一件衣服 ,To_ImColor(开关.一件衣服颜色) };
    if (BoxID == 947)return { u8"一件衣服", D一件衣服 ,To_ImColor(开关.一件衣服颜色) };
    if (BoxID == 920)return { u8"保险箱", D保险箱 ,To_ImColor(开关.保险箱颜色) };
    if (BoxID == 926)return { u8"大武器箱", D大武器箱 ,To_ImColor(开关.大武器箱颜色) };
    if (BoxID == 927)return { u8"旅行包", D旅行包 ,To_ImColor(开关.旅行包颜色) };
    if (BoxID == 930)return { u8"鸟窝", D鸟窝 ,To_ImColor(开关.鸟窝颜色) };
    if (BoxID == 933)return { u8"弹药箱", D弹药箱 ,To_ImColor(开关.弹药箱颜色) };
    if (BoxID == 934)return { u8"高级旅行箱", D高级旅行箱 ,To_ImColor(开关.高级旅行箱颜色) };
    if (BoxID == 936)return { u8"工具柜", D工具柜 ,To_ImColor(开关.工具柜颜色) };
    if (BoxID == 937)return { u8"服务器", D服务器 ,To_ImColor(开关.服务器颜色) };
    if (BoxID == 938)return { u8"手提箱", D手提箱 ,To_ImColor(开关.手提箱颜色) };
    if (BoxID == 940)return { u8"医疗物资堆", D医疗物资堆 ,To_ImColor(开关.医疗物资堆颜色) };
    if (BoxID == 943)return { u8"航空储物箱", D航空储物箱 ,To_ImColor(开关.航空储物箱颜色) };
    if (BoxID == 946)return { u8"藏匿物", D藏匿物 ,To_ImColor(开关.藏匿物颜色) };
    if (BoxID == 948)return { u8"野外物资箱", D野外物资箱 ,To_ImColor(开关.野外物资箱颜色) };
    if (BoxID == 950)return { u8"小保险箱", D小保险箱 ,To_ImColor(开关.小保险箱颜色) };
    if (BoxID == 956)return { u8"登山包", D登山包 ,To_ImColor(开关.登山包颜色) };
    if (BoxID == 957)return { u8"高级储物箱", D高级储物箱 ,To_ImColor(开关.高级储物箱颜色) };
    if (BoxID == 962)return { u8"哈夫克返回舱", D保险箱 ,To_ImColor(开关.保险箱颜色) };

    //return { std::to_string(BoxID).c_str(), NULL};
    return { "None", NULL };
}

// 封装绘制物品详细信息的函数
void DrawItemDetails(
    int Itemindex,                   // 当前物品的索引
    float 大小比例,                    // 缩放比例
    float 列表左边,                    // 列表的左边界位置
    float 列表顶边,                    // 列表的顶部位置
    std::string Name,          // 物品名称
    float Price,                      // 物品价格
    int Dis,                        // 距离
    ImTextureID Image,                // 物品图片
    ImColor Color              // 文本颜色
) {
    // 动态计算尺寸和位置
    float itemHeight = 40.0f * 大小比例;
    float paddingTop = 25.0f * 大小比例;
    float paddingLeft = 50.0f * 大小比例;
    float imageSize = 35.0f * 大小比例;
    float fontScaling = 12.0f * 大小比例;
    float lineGap = 1.0f * 大小比例; // 分割线与背景矩形之间的间隙

    // 格式化价格
    std::string priceText = "(";
    std::ostringstream oss;
    oss.precision(2);
    oss << std::fixed << Price;
    priceText += oss.str() + " W) ";
    if (Dis)
    {
        priceText += std::to_string(Dis) + "M";
    }



    // 绘制背景矩形（为分割线留出间隙）
    ImVec2 rectMin = { 列表左边, 列表顶边 + paddingTop + (Itemindex * itemHeight) };
    ImVec2 rectMax = { 列表左边 + 180 * 大小比例, 列表顶边 + paddingTop + itemHeight + (Itemindex * itemHeight) - lineGap };
    ImGui::GetForegroundDrawList()->AddRectFilled(rectMin, rectMax, ImColor(163, 163, 163, 255));

    // 绘制物品图片
    ImVec2 imageMin = { 列表左边 + 5 * 大小比例, 列表顶边 + paddingTop + 2 + (Itemindex * itemHeight) };
    ImVec2 imageMax = { 列表左边 + 45 * 大小比例, 列表顶边 + paddingTop + 2 + imageSize + (Itemindex * itemHeight) - lineGap };
    ImGui::GetForegroundDrawList()->AddImage(Image, imageMin, imageMax);

    // 绘制物品名称
    ImVec2 namePos = { 列表左边 + paddingLeft, 列表顶边 + paddingTop + 2 + (Itemindex * itemHeight) };
    绘制字体描边(fontScaling, namePos.x, namePos.y, Color, Name.c_str());

    // 绘制价格文本
    ImVec2 pricePos = { 列表左边 + paddingLeft, 列表顶边 + paddingTop + fontScaling + 4 + (Itemindex * itemHeight) };
    绘制字体描边(fontScaling, pricePos.x, pricePos.y, Color, priceText.c_str());

    // 绘制分割线
    ImVec2 lineStart = { 列表左边, 列表顶边 + paddingTop + itemHeight + (Itemindex * itemHeight) - lineGap };
    ImVec2 lineEnd = { 列表左边 + 180 * 大小比例, 列表顶边 + paddingTop + itemHeight + (Itemindex * itemHeight) - lineGap };
    ImGui::GetForegroundDrawList()->AddLine(lineStart, lineEnd, ImColor(255, 255, 255, 255), 1.0f * 大小比例);

}

// 封装绘制高价值物资列表头部的函数
void DrawHighValueHeader(float 大小比例, float 列表左边, float 列表顶边, std::string 标题文本) {
    // 填充颜色（RGBA）
    ImColor fillColor(130, 209, 255, 255);

    // 动态计算尺寸和位置
    float headerHeight = 25.0f * 大小比例; // 标题高度
    float headerWidth = 180.0f * 大小比例; // 标题宽度
    float lineThickness = 1.0f * 大小比例; // 线条粗细
    float textOffsetX = 40.0f * 大小比例;  // 文字水平偏移
    float textOffsetY = 5.0f * 大小比例;   // 文字垂直偏移
    float fontSize = 14.0f * 大小比例;     // 字体大小

    // 绘制背景填充矩形
    ImVec2 rectMin = { 列表左边, 列表顶边 };
    ImVec2 rectMax = { 列表左边 + headerWidth, 列表顶边 + headerHeight };
    ImGui::GetForegroundDrawList()->AddRectFilled(rectMin, rectMax, ImColor(163, 163, 163, 255));

    // 绘制顶部填充矩形（用于高亮或其他效果）
    ImVec2 headerFillMin = { 列表左边, 列表顶边 };
    ImVec2 headerFillMax = { 列表左边 + headerWidth, 列表顶边 + 5 * 大小比例 };
    ImGui::GetForegroundDrawList()->AddRectFilled(headerFillMin, headerFillMax, fillColor);

    // 绘制标题文本
    // 假设有一个函数 `绘制字体描边` 用于绘制带描边的文本
    ImVec2 textPos = { 列表左边 + textOffsetX, 列表顶边 + textOffsetY };
    绘制字体描边(fontSize, textPos.x, textPos.y + 2, ImColor(255, 255, 255, 255), 标题文本.c_str());

    // 绘制分割线
    ImVec2 lineStart = { 列表左边, 列表顶边 + headerHeight };
    ImVec2 lineEnd = { 列表左边 + headerWidth, 列表顶边 + headerHeight };
    ImGui::GetForegroundDrawList()->AddLine(lineStart, lineEnd, ImColor(255, 255, 255, 255), lineThickness);
}

Item GetItemData(std::string itemId, const std::map<std::string, Item>& itemDatabase) {
    auto it = itemDatabase.find(itemId);
    if (it == itemDatabase.end()) {
        return Item{ u8"未录入", NULL, 6, 0 };  // Indicates item not found
    }
    else {
        return it->second;  // Indicates item not found
    }
}


// 归一化向量
ImVec2 Normalize(ImVec2 Vec)
{
    float Length = sqrt(Vec.x * Vec.x + Vec.y * Vec.y);
    return ImVec2(Vec.x / Length, Vec.y / Length);
}

FVector2D 内存自瞄算法(FVector ZZpos, FVector DRpos) {

    FVector2D PointingAngle;
    FVector zbc;

    zbc.X = DRpos.X - ZZpos.X;
    zbc.Y = DRpos.Y - ZZpos.Y;
    zbc.Z = DRpos.Z - ZZpos.Z;

    double pfg = std::sqrt((zbc.X * zbc.X) + (zbc.Y * zbc.Y));

    PointingAngle.X = std::atan2(zbc.Y, zbc.X) * 180 / 3.1415926;
    PointingAngle.Y = std::atan2(zbc.Z, pfg) * 180 / 3.1415926;

    return PointingAngle;
}

bool bIsProp(uint64_t weaponCode) {
    static const std::unordered_set<uint64_t> propWeapons = {
        18080000002,  // RPG-7
        18080000003,  // AT-4
        18080000006,  // AT-4针式导弹发射器
        18080000007,  // RPG-AI专用
        18080000009,  // 巡飞弹
        18080000010,  // 三联装手炮
        18080000011,  // 虎蹲炮
        18070000030,  // 激素枪
        18100000001,  // 喷枪
        18100000003,  // 多功能维修工具
        18100000004,  // 除颤仪
        21010000001,  // 破片手雷
        21010000012,  // 磁吸炸弹
        21010000005,  // 速凝掩体
        21010000006,  // 复合型燃烧弹
        18130000001,  // 电击箭矢
        18130000002,  // 侦察箭矢
        21020300006,  // 声波陷阱
        21010000018,  // 致盲毒雾
        21010000017   // 流萤集群系统
    };

    return propWeapons.find(weaponCode) != propWeapons.end();
}

ImColor GetTeamColor(int TeamId) {
    // 预定义 20 种不同的颜色
    static const ImColor colors[] = {
        ImColor(255, 0, 0),        // 红色
        ImColor(0, 255, 0),        // 绿色
        ImColor(0, 0, 255),        // 蓝色
        ImColor(255, 255, 0),      // 黄色
        ImColor(255, 0, 255),      // 紫色
        ImColor(0, 255, 255),      // 青色
        ImColor(255, 165, 0),      // 橙色
        ImColor(128, 0, 128),      // 深紫色
        ImColor(255, 192, 203),    // 粉色
        ImColor(128, 128, 0),      // 橄榄色
        ImColor(0, 128, 128),      // 蓝绿色
        ImColor(128, 0, 0),        // 深红色
        ImColor(0, 128, 0),        // 深绿色
        ImColor(0, 0, 128),        // 深蓝色
        ImColor(128, 128, 128),    // 灰色
        ImColor(75, 0, 130),       // 靛蓝色
        ImColor(139, 69, 19),      // 棕色
        ImColor(255, 20, 147),     // 深粉色
        ImColor(0, 255, 127),      // 春绿色
        ImColor(70, 130, 180)      // 钢蓝色
    };

    // 确保 TeamId 在合法范围内
    if (TeamId >= 0 && TeamId < 20) {
        return colors[TeamId];
    }

    // 如果 TeamId 超出范围，返回默认颜色（白色）
    return ImColor(255, 255, 255);
}

std::map<int, std::string> operatorMap = {
    {2100654110,u8"红狼"},
    {2100654105,u8"威龙"},
    {2100654107,u8"蜂医"},
    {2100654109,u8"牧羊人"},
    {2100654108,u8"露娜"},
    {2100654106,u8"骇爪"},
    {2100654115,u8"乌鲁鲁"},
    {2100654116,u8"佐亚" },
    {2100654117,u8"深蓝" },
    {2100654118,u8"无名" },
    {2100654119,u8"疾风" },
    {2100654120,u8"银翼" },
    {2100654121,u8"比特" },
    {2100654122,u8"赤枭" },
    {2100654123,u8"卫队副官" },
    {2100654124,u8"卫队副官" },
    {2100654125,u8"蝶" },
    {2100654126,u8"回响" },
    {2100654127,u8"液氮" },
    {2100654131,u8"旅人" }
};

std::string GetHeroName(uint64_t operatorCode) {
    if (operatorMap.find(operatorCode) != operatorMap.end()) {
        return operatorMap[operatorCode];
    }
    else {
        return std::to_string(operatorCode);
    }
}

ImColor LevelGetColor(int L) {

    if (L == 1)
        return  To_ImColor(开关.一级物品颜色);
    if (L == 2)
        return  To_ImColor(开关.二级物品颜色);
    if (L == 3)
        return  To_ImColor(开关.三级物品颜色);
    if (L == 4)
        return  To_ImColor(开关.四级物品颜色);
    if (L == 5)
        return  To_ImColor(开关.五级物品颜色);
    if (L == 6)
        return  To_ImColor(开关.六级物品颜色);

    return To_ImColor(开关.一级物品颜色);
}

void DrawHealth(float Health, float MaxHealth, ImColor HealthColor, FQuat position) {

    // 计算血量填充比例
    float healthRatio = Health / MaxHealth;  // 比例，0到1之间

    // 设置条的尺寸
    float fillWidth = position.W * healthRatio;  // 横向条的填充宽度（根据血量比例）
    float fillHeight = position.Z * healthRatio;

    ImRect rect;
    if (开关.血条位置 == 0)
    {
        rect.Min.x = position.X;
        rect.Min.y = position.Y - 8;
        rect.Max.x = position.X + position.W;
        rect.Max.y = position.Y - 5;
    }
    if (开关.血条位置 == 1)
    {
        rect.Min.x = position.X;
        rect.Min.y = position.Y + position.Z + 8;
        rect.Max.x = position.X + position.W;
        rect.Max.y = position.Y + position.Z + 5;
    }
    if (开关.血条位置 == 2)
    {
        rect.Min.x = position.X - 8;
        rect.Min.y = position.Y;
        rect.Max.x = rect.Min.x + 3;
        rect.Max.y = position.Z + position.Y;
    }
    if (开关.血条位置 == 3)
    {
        rect.Min.x = position.X + position.W + 8;
        rect.Min.y = position.Y;
        rect.Max.x = rect.Min.x + 3;
        rect.Max.y = position.Z + position.Y;
    }

    //边框
    ImGui::GetForegroundDrawList()->AddRect(rect.Min, rect.Max, ImColor(HealthColor.Value.x, HealthColor.Value.y, HealthColor.Value.z, HealthColor.Value.w - 180));

    //健康条填充上边下边
    if (开关.血条位置 == 0 || 开关.血条位置 == 1)
    {
        // 绘制分隔线
        float interval = rect.GetWidth() / 7;
        for (int i = 1; i <= 6; i++)
        {
            ImVec2 start = ImVec2(rect.Min.x + i * interval, rect.Min.y);
            ImVec2 end = ImVec2(rect.Min.x + i * interval, rect.Max.y);
            ImGui::GetForegroundDrawList()->AddLine(start, end, IM_COL32(0, 0, 0, 255), 1.0f);  // 绘制垂直分隔线
        }

        ImRect fill_rect = ImRect(rect.Min, rect.Min + ImVec2(fillWidth, rect.GetHeight())); // 横向填充
        if (开关.玩家健康类型 == 0)
            ImGui::GetForegroundDrawList()->AddRectFilledMultiColor(fill_rect.Min, fill_rect.Max, HealthColor, ImColor(252, 245, 222), ImColor(252, 245, 222), HealthColor);  // 渐变填充
        else if (开关.玩家健康类型 == 1)
            ImGui::GetForegroundDrawList()->AddRectFilled(fill_rect.Min, fill_rect.Max, HealthColor);  // 单色填充

    }

    //健康条填充左边右边
    if (开关.血条位置 == 2 || 开关.血条位置 == 3)
    {
        // 绘制分隔线
        float interval = rect.GetHeight() / 7;
        for (int i = 1; i <= 6; i++)
        {
            ImVec2 start = ImVec2(rect.Min.x, rect.Min.y + i * interval);
            ImVec2 end = ImVec2(rect.Max.x, rect.Min.y + i * interval);
            ImGui::GetForegroundDrawList()->AddLine(start, end, IM_COL32(0, 0, 0, 255), 1.0f);  // 绘制水平分隔线
        }

        ImRect fill_rect = ImRect(rect.Min.x, rect.Min.y + (rect.GetHeight() - fillHeight), rect.Max.x, rect.Max.y);
        if (开关.玩家健康类型 == 0)
            ImGui::GetForegroundDrawList()->AddRectFilledMultiColor(fill_rect.Min, fill_rect.Max, ImColor(252, 245, 222), ImColor(252, 245, 222), HealthColor, HealthColor); // 渐变填充
        else if (开关.玩家健康类型 == 1)
            ImGui::GetForegroundDrawList()->AddRectFilled(fill_rect.Min, fill_rect.Max, HealthColor);  // 单色填充
    }
}

void 绘制字体描边(float size, int x, int y, ImColor color, const char* str)
{
    auto Draw = ImGui::GetForegroundDrawList();

    Draw->AddText(font::calibri_bold_hint, size, ImVec2(x - 开关.字体描边粗细, y + 开关.字体描边粗细), To_ImColor(开关.字体描边颜色), str);
    Draw->AddText(font::calibri_bold_hint, size, ImVec2(x - 开关.字体描边粗细, y - 开关.字体描边粗细), To_ImColor(开关.字体描边颜色), str);
    Draw->AddText(font::calibri_bold_hint, size, ImVec2(x + 开关.字体描边粗细, y + 开关.字体描边粗细), To_ImColor(开关.字体描边颜色), str);
    Draw->AddText(font::calibri_bold_hint, size, ImVec2(x + 开关.字体描边粗细, y - 开关.字体描边粗细), To_ImColor(开关.字体描边颜色), str);
    Draw->AddText(font::calibri_bold_hint, size, ImVec2(x, y), color, str);
}

void DrawBox(ImVec2 position, ImVec2 size, float Color[4], float fineness) {

    if (开关.玩家方框类型 == 0)
    {
        ImGui::GetForegroundDrawList()->AddRect(position, position + size, To_ImColor(Color), 0, 0, fineness);
    }
    else if (开关.玩家方框类型 == 1)
    {
        ImGui::GetForegroundDrawList()->AddLine(position, position + ImVec2(0, size.y / 3), To_ImColor(Color), fineness);
        ImGui::GetForegroundDrawList()->AddLine(position, position + ImVec2(size.x / 3, 0), To_ImColor(Color), fineness);
        ImGui::GetForegroundDrawList()->AddLine(position + ImVec2(size.x * 2 / 3, 0), position + ImVec2(size.x, 0), To_ImColor(Color), fineness);
        ImGui::GetForegroundDrawList()->AddLine(position + ImVec2(size.x, 0), position + ImVec2(size.x, size.y / 3), To_ImColor(Color), fineness);
        ImGui::GetForegroundDrawList()->AddLine(position + ImVec2(size.x, size.y * 2 / 3), position + size, To_ImColor(Color), fineness);
        ImGui::GetForegroundDrawList()->AddLine(position + size, position + size - ImVec2(size.x / 3, 0), To_ImColor(Color), fineness);
        ImGui::GetForegroundDrawList()->AddLine(position + ImVec2(size.x / 3, size.y), ImVec2(position.x, position.y + size.y), To_ImColor(Color), fineness);
        ImGui::GetForegroundDrawList()->AddLine(ImVec2(position.x, position.y + size.y), position + ImVec2(0, size.y * 2 / 3), To_ImColor(Color), fineness);
    }
}

bool WorldToScreen4D(FVector Position, FQuat& Screen, FMatrix Matrix, FMinimalViewInfo Camera)
{
    // if (Position.X == 0 && Position.Y == 0 && Position.Z == 0)return false;

    if (!开关.已加密) {

        if (开关.绘制大地图雷达 && 开关.大地图雷达屏蔽绘制 && Map::DrawMap)
            return false;


        float ScreenW = (Matrix._14 * Position.X) + (Matrix._24 * Position.Y) + (Matrix._34 * Position.Z + Matrix._44);
        if (ScreenW < 0.0001f) return false;

        ScreenW = 1 / ScreenW;
        float SightX = px;
        float SightY = py;

        float testx = (SightX + (Matrix._11 * Position.X + Matrix._21 * Position.Y + Matrix._31 * Position.Z + Matrix._41) * ScreenW * SightX);
        float testy = (SightY - (Matrix._12 * Position.X + Matrix._22 * Position.Y + Matrix._32 * Position.Z + Matrix._42) * ScreenW * SightY);
        float ViewY = (SightY - (Matrix._12 * Position.X + Matrix._22 * Position.Y + Matrix._32 * Position.Z + Matrix._42) * ScreenW * SightY);

        Screen.Y = SightY - (Matrix._12 * Position.X + Matrix._22 * Position.Y + Matrix._32 * (Position.Z + 170) + +Matrix._42) * ScreenW * SightY;
        Screen.Z = ViewY - Screen.Y;
        Screen.W = Screen.Z / 2;
        Screen.X = testx - (Screen.W / 2);
        return true;
    }
    else if (开关.已加密)
    {
        if (开关.绘制大地图雷达 && 开关.大地图雷达屏蔽绘制 && Map::DrawMap)
            return false;

        FQuat TEST;
        FMatrix RotationMatrix = Camera.Rotation.GetMatrix();

        FVector AxisX = RotationMatrix.GetScaledAxisX();
        FVector AxisY = RotationMatrix.GetScaledAxisY();
        FVector AxisZ = RotationMatrix.GetScaledAxisZ();

        FVector vDelta(Position - Camera.Location);
        FVector vTransformed(vDelta | AxisY, vDelta | AxisZ, vDelta | AxisX);

        if (vTransformed.Z == 0.0f)
            vTransformed.Z = -0.001f;

        auto VieW = vTransformed.Z;

        if (vTransformed.Z < 0.0f)
            vTransformed.Z = -vTransformed.Z;

        float ScreenCenterX = px;
        float ScreenCenterY = py;
        float TangentFOV = tanf(ConvertToRadians(Camera.FOV / 2));

        TEST.X = (ScreenCenterX + vTransformed.X * (ScreenCenterX / TangentFOV) / vTransformed.Z);
        TEST.Y = (ScreenCenterY - vTransformed.Y * (ScreenCenterX / TangentFOV) / vTransformed.Z);
        if (VieW != INFINITY && VieW > 0.0f) {
            Screen.Y = (ScreenCenterY - (vTransformed.Y + 170) * (ScreenCenterX / TangentFOV) / vTransformed.Z);
            Screen.Z = TEST.Y - Screen.Y;
            Screen.W = Screen.Z / 2;
            Screen.X = TEST.X - (Screen.W / 2);
            return true;
        }
        return false;
    }
}

bool WorldToScreen2D(FVector Position, FVector2D& Screen, FMatrix Matrix, FMinimalViewInfo Camera)
{
    //if (Position.X == 0 && Position.Y == 0 && Position.Z == 0)return false;

    if (!开关.已加密) {

        if (开关.绘制大地图雷达 && 开关.大地图雷达屏蔽绘制 && Map::DrawMap)
            return false;

        float ScreenW = (Matrix._14 * Position.X) + (Matrix._24 * Position.Y) + (Matrix._34 * Position.Z + Matrix._44);
        if (ScreenW < 0.0001f) return false;

        ScreenW = 1 / ScreenW;
        float SightX = px;
        float SightY = py;

        Screen.X = (SightX + (Matrix._11 * Position.X + Matrix._21 * Position.Y + Matrix._31 * Position.Z + Matrix._41) * ScreenW * SightX);
        Screen.Y = (SightY - (Matrix._12 * Position.X + Matrix._22 * Position.Y + Matrix._32 * Position.Z + Matrix._42) * ScreenW * SightY);
        return true;

    }
    else  if (开关.已加密)
    {
        if (开关.绘制大地图雷达 && 开关.大地图雷达屏蔽绘制 && Map::DrawMap)
            return false;
        FVector2D ScreenLocation;
        FMatrix RotationMatrix = Camera.Rotation.GetMatrix();
        FVector AxisX = RotationMatrix.GetScaledAxisX();
        FVector AxisY = RotationMatrix.GetScaledAxisY();
        FVector AxisZ = RotationMatrix.GetScaledAxisZ();

        FVector vDelta(Position - Camera.Location);
        FVector vTransformed(vDelta | AxisY, vDelta | AxisZ, vDelta | AxisX);

        if (vTransformed.Z == 0.0f)
            vTransformed.Z = -0.001f;

        auto VieW = vTransformed.Z;

        if (vTransformed.Z < 0.0f)
            vTransformed.Z = -vTransformed.Z;

        float ScreenCenterX = px;
        float ScreenCenterY = py;
        float TangentFOV = tanf(ConvertToRadians(Camera.FOV / 2));
        if (VieW != INFINITY && VieW > 0.0f) {
            Screen.X = (ScreenCenterX + vTransformed.X * (ScreenCenterX / TangentFOV) / vTransformed.Z);
            Screen.Y = (ScreenCenterY - vTransformed.Y * (ScreenCenterX / TangentFOV) / vTransformed.Z);
            return true;
        }
        return false;
    }
}

int GetDis(FVector MyPos, FVector PlayerPos) {
    return (int)(sqrt((MyPos.X - PlayerPos.X) * (MyPos.X - PlayerPos.X) + (MyPos.Y - PlayerPos.Y) * (MyPos.Y - PlayerPos.Y) + (MyPos.Z - PlayerPos.Z) * (MyPos.Z - PlayerPos.Z))) * 0.01f;
}

std::map<uint8_t, std::string> EAICharacterTag = {
    {1, u8"盾兵"},
    {2, u8"普通兵"},
    {3, u8"狙击兵"},
    {4, u8"Shield"},
    {5, u8"重甲兵"},
    {6, u8"伞兵"},
    {7, u8"近战兵"},
    {8, u8"火焰兵"},
    {9, u8"RPG兵"},
    {10, u8"Boss"},
    {11, u8"男团"},
    {12, u8"鳄鱼"},
    {13, u8"非人类" }
};

std::string WstringToUTF8(const std::wstring& wstr) {
    std::string res;
    int len = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) {
        return res;
    }
    res.resize(len - 1); // 减1去除末尾的 null 终止符
    WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, &res[0], len, nullptr, nullptr);
    return res;
}

int getArmorLevel(uint64_t ArmorItemID)
{
    static const std::map<uint64_t, int> ArmorLevelMap = {
        {11010001001, 1}, {11010001002, 1}, {11010001003, 1}, {11010001004, 1},
        {11010002001, 2}, {11010002002, 2}, {11010002003, 2}, {11010002004, 2},
        {11010003001, 3}, {11010003002, 3}, {11010003003, 3}, {11010003004, 3},
        {11010004001, 4}, {11010004002, 4}, {11010004003, 4}, {11010004004, 4},
        {11010005001, 5}, {11010005002, 5}, {11010005003, 5}, {11010005004, 5},{11010005009, 5},{11010005010, 5},
        {11010006002, 6}, {11010006003, 6}, {11010006004, 6}
    };


    auto it = ArmorLevelMap.find(ArmorItemID);
    if (it != ArmorLevelMap.end()) {
        return it->second;
    }
    else {
        return 0;
    }
}


int getHelmetLevel(uint64_t HelmetItemID)
{
    static const std::map<uint64_t, int> HelmetLevelMap = {
        {11050001001, 1}, {11050001002, 1}, {11050001003, 1}, {11050001004, 1},
        {11050002001, 2}, {11050002002, 2}, {11050002003, 2}, {11050002004, 2},
        {11050003001, 3}, {11050003002, 3}, {11050003003, 3}, {11050003004, 3},
        {11050004001, 4}, {11050004002, 4}, {11050004003, 4}, {11050004004, 4}, {11050004007, 4},
        {11050005001, 5}, {11050005002, 5}, {11050005003, 5}, {11050005004, 5},
        {11050006001, 6}, {11050006002, 6}, {11050006003, 6}, {11050006004, 6}
    };
    auto it = HelmetLevelMap.find(HelmetItemID);
    if (it != HelmetLevelMap.end()) {
        return it->second;
    }
    else {
        return 0;
    }
}


void UpOff() {
    //国服 (class offsets checked against SJZSDK1206; ?=SDK未导出/无法确认，保留原值)
    if (!开关.国际服)
    {
        Off.Uworld = 0x1E122428; // 解密1204 coord_current::WorldRva
        Off.Matrix = 0x1263C520;
        Off.GFName = 0x1ECE8700;////2026-12-04 build: live-verified GNamePool (entry[0]=="None", idx1000=="InterpCurveVector2D")

        Off.GameState = 0x140; // World -> GameState
        Off.MapConfig = 0x660; // ? GPGameState/DFMGameState -> MapConfig (SDK未导出)
        Off.ULevelArray = 0x158; // World -> Levels
        Off.ULevelArray_Count = 0x160; // World -> Levels
        Off.ULevel = 0xF8; // World -> PersistentLevel
        Off.WorldArray = 0x98; // 解密1203: ULevel -> Actors (not World.StreamingLevels)
        Off.WorldArray_Count = 0xA0; // ULevel -> Actors.Num
        Off.NetDriver = 0x30; // World -> NetDriver
        Off.NetDriverArray = 0x528; // ? NetDriver -> 原生数组(按+8偏移推断)
        Off.NetDriverArray_Count = 0x530; // ?
        Off.NetDriverArray2 = 0x578; // ? NetDriver -> 原生数组(按+8偏移推断)
        Off.NetDriverArray2_Count = 0x580; // ?
        Off.FName = 0x1C; // 解密1203: Actor 对象名 NamePrivate (dumper: 对象名@0x1C, 类名@0x28; 需支持 wide 条目)
        Off.GameInstance = 0x190; // World -> OwningGameInstance
        Off.LocalPlayers = 0x38; // GameInstance -> LocalPlayers
        Off.UPlayer = 0x0;
        Off.PlayerController = 0x30; // Player -> PlayerController
        Off.APlayerCameraManager = 0x408; // PlayerController -> PlayerCameraManager
        Off.CameraCachePrivate = 0x32260; // PlayerCameraManager -> CameraCachePrivate
        Off.ViewTarget = 0x30D00; // PlayerCameraManager -> ViewTarget
        Off.APawn = 0x3F0; // PlayerController -> AcknowledgedPawn
        Off.Controller = 0x120; // Actor -> Owner
        Off.ServerConnection = 0x98; // NetDriver -> ServerConnection
        Off.APlayerState = 0x390; // Pawn -> PlayerState
        Off.bFinishGame = 0; // deprecated: 0x4C8 is not bFinishGame (it is 1 for remote humans)
        Off.bIsPlayerAI = 0x520; // GPPlayerState -> bIsPlayerAI (SDK1206)
        Off.TeamId = 0x668; // GPPlayerState -> TeamID
        Off.camp = 0x66C; // GPPlayerState -> Camp
        Off.HeroID = 0xA90; // DFMPlayerState -> HeroId
        Off.PlayerNamePrivate = 0x478; // PlayerState -> PlayerNamePrivate
        Off.HealthComp = 0x10F8; // GPCharacterBase -> HealthComp
        Off.GPAttributeSetHealth = 0x280; // GPHealthDataComponent -> HealthSet
        Off.Health = 0x30 + 0x8; // GPAttributeSetHealth -> Health(BaseValue)
        Off.MaxHealth = 0x48 + 0x8; // GPAttributeSetHealth -> MaxHealth(BaseValue)
        Off.ImpendingDeathHealth = 0x108 + 0x8; // GPAttributeSetHealth -> ImpendingDeathHealth(BaseValue)
        Off.IsAlive = 0x128 + 0x8; // GPAttributeSetHealth -> IsAlive(BaseValue)
        Off.RootComponent = 0x180; // Actor -> RootComponent
        Off.RelativeLocation = 0x168; // SceneComponent -> RelativeLocation
        Off.RelativeRotation = 0x178; // SceneComponent -> RelativeRotation
        Off.BlackBoard = 0x1058; // GPCharacterBase -> Blackboard
        Off.bIsZooming = 0x663; // GPBlackboardComponent -> bIsZooming
        Off.bIsFiring = 0x664; // GPBlackboardComponent -> bIsFiring
        Off.CurrentWeapon = 0x5A8; // GPBlackboardComponent -> CurrentWeapon
        Off.CachedAttributeSetFireMode = 0x1278; // WeaponBase -> CachedAttributeSetFireMode
        Off.FiringMode = 0x120 + 0xC; // ? GPWeaponAttributeSetFireMode -> FiringMode (SDK未导出属性)
        Off.CachedAttributeSetWeaponAmmo = 0x1280; // WeaponBase -> CachedAttributeSetWeaponAmmo
        Off.WeaponAmmoCount = 0x48; // ? GPWeaponAttributeSetWeaponAmmo -> WeaponAmmoCount (SDK未导出属性) // 实机验证: +0x48=当前弹药, +0x50 恒为0
        Off.WeaponID = 0x900; // WeaponBase -> ModularReplicateInfo.PoorItemId
        Off.WeaponPartNodes = 0x8F0; // WeaponBase -> ModularReplicateInfo.WeaponPartNodes
        Off.CurrentModularWeaponDesc = 0xAA0; // WeaponBase -> CurrentModularWeaponDesc
        Off.ModularWeaponDescPoorItemId = 0x158; // GPModularWeaponDesc -> ModularWeaponInfo.PoorItemId
        Off.WeaponGUID = 0x9D8; // WeaponBase -> ServerActorName (换枪变化检测)
        Off.UWeaponDataComponentFiring = 0x438; // live-verified 2026-12-20: WeaponBase -> GPWeaponDataComponentFiring (DCFiring)
        Off.UGPWeaponFireRecoilBase = 0x580; // GPWeaponDataComponentFiring -> FireRecoilMethod
        Off.UGPWeaponFuncComponentFiring = 0x38; // GPWeaponFireRecoilBase -> FCFiring
        Off.UGPWeaponFireModeBase = 0x1E0; // GPWeaponFuncComponentFiring -> CurrentFireMode
        Off.UGPWeaponFireModeParamsBase = 0xC8; // GPWeaponFireModeBase -> Params
        Off.BulletBaseParam = 0x48 + 0x24; // GPWeaponFireModeParamsBase -> BulletBaseParam.InitSpeed
        Off.LastOwnerUin = 0x1BC8; // GPCharacter -> LastOwnerUin
        Off.CharacterEquip = 0x25B0; // DFMCharacter -> CharacterEquipComponentCache
        Off.EquipedArmorInfoArray = 0x1E8; // CharacterEquipComponent -> EquipedArmorInfoArray
        Off.LootingBox = 0xD58; // DFMHealthDataComponent -> LootingBox
        Off.RepItemArray = 0x2138; // InventoryPickup_Container -> RepItemArray
        Off.Items = 0x108; // ItemArray -> Items
        Off.USkeletalMeshComponent = 0x3D0; // CHARACTER -> Mesh
        Off.CharacterMovement = 0x3D8; // CHARACTER -> CharacterMovement
        Off.Velocity = 0x10C; // MovementComponent -> Velocity
        Off.BoneArray = 0x760; // SkeletalMeshComponent -> CachedBoneSpaceTransforms (probe-verified: DataPtr@+0, Num=75@+0x8)
        Off.FActor = 0x210; // ? 原生 ComponentToWorld (SDK未导出)
        Off.LastRenderTimeOnScreen = 0x2E8; // ? 原生字段 (SDK未导出)
        Off.LastSubmitTime = 0x2EC; // ? 原生字段 (SDK未导出)
        Off.AICharacterTags = 0x3FC0; // DFMAICharacter -> CharacterTags
        Off.FDFMCommonItemRow = 0xE40; // ? InventoryPickup -> ItemRow (SDK未导出, 新版改为ItemID结构)
        Off.Name = 0x18; // DFMCommonItemRow -> Name
        Off.GameItemType = 0x48; // DFMCommonItemRow -> GameItemType
        Off.Quality = 0x68; // DFMCommonItemRow -> Quality
        Off.Length = 0x74; // DFMCommonItemRow -> Length
        Off.Width = 0x78; // DFMCommonItemRow -> width
        Off.InitialGuidePrice = 0xDC; // DFMCommonItemRow -> InitialGuidePrice
        Off.CurrentLootingPlayers = 0x2308; // InventoryPickup_Container -> CurrentLootingPlayers
        Off.bHasOpened = 0x1C54; // ? InventoryPickup_OpenBox -> bHasOpened (BP字段)
        Off.boxId = 0x1C48; // ? InventoryPickup_OpenBox -> boxId (BP字段)
        Off.PwdSum = 0x1200; // Interactor_CodedLock -> PwdSum (SDK1206)
        Off.Password = 0x12EC; // Interactor_Oscilloscope -> Password (SDK1206，电脑密码)
        Off.PwdDigitsNum = 0x11C0; // Interactor_CodedLock -> PwdDigitsNum (SDK1206)
        Off.PassWordCorrectType = 0x1450; // Interactor_CodedLock -> PassWordCorrectType (SDK1206)
        Off.bIsEmpty = 0x2628; // InventoryPickup_Container -> bIsEmpty (SDK1206)
        Off.bLooted = 0x2A28; // InventoryPickup_DeadBody -> bLooted (SDK1206)
        Off.PlayerExitId = 0x978; // PlayerExitBase -> PlayerExitId (SDK1206)
        Off.bIsTriggerActive = 0xBA8; // PlayerExitBase -> bIsTriggerActive (SDK1206)
        Off.bExitActive = 0xC88; // PlayerExitBase -> bExitActive (SDK1206)
        Off.ExitTriggerType = 0x10A0; // Interactor_ExitTrigger -> TriggerType (SDK1206)
        Off.ExitCountDownState = 0x12D8; // Interactor_ExitTrigger -> CountDownState (SDK1206)
        Off.EvacAreaSceneRoot = 0x3C8; // EvacAreaBase -> SceneRoot (SDK1206)
        Off.MorseCodePassword = 0x178; // InteractorOptHackPCMorseCodeExecuteComponent -> Password (SDK1206，按ClassSize推断)
        Off.GeneratePasswordVerify = 0x108; // InteractorGeneratePasswordComponent -> VerifyPassword (SDK1206)
        Off.DustbinBoxID = 0x1238; // Interactor_SingleItemContainer -> DustbinBoxID (SDK1206，容器 boxId 兜底)
        Off.SafeBoxId = 0x127C; // Interactor_SingleItemContainer -> SafeBoxId (SDK1206)
        Off.CachedOpenBox = 0x1268; // Interactor_SingleItemContainer -> CachedOpenBox (SDK1206)
        Off.bFinished = 0x1298; // Interactor_SingleItemContainer -> bFinished (SDK1206，已开容器兜底)
        Off.FInventoryItemInfo = 0x898; // InventoryItemInfo 结构大小 (数组stride)
        Off.FFDFMCommonItemRow = 0x538; // ? InventoryItemInfo -> ItemRow (SDK未导出)
        Off.DeadBodyBoxInfo = 0x2B30; // InventoryPickup_DeadBody -> DeadBodyBoxInfo
        Off.DeadBodyPlayerName = 0x28C8; // InventoryPickup_DeadBody -> PlayerName_Buffer (FString)
        Off.DeadBodyIsAI = 0x2A12; // InventoryPickup_DeadBody -> bIsAI
        Off.DeadBodyOwner = 0x2A18; // InventoryPickup_DeadBody -> LootingCharacterOwner
        Off.MyHUD = 0x400; // PlayerController -> MyHUD
        Off.HUDarray = 0x490; // BaseHUD -> HUDComponents
        Off.ChildControllers = 0xB0; // BatchUIController -> ChildControllers
        Off.View = 0x88; // BaseUIController -> View
        Off.preShouldDrawOffset = 0x9CC; // DFBigMapHUDView -> preShouldDraw
        Off.MapinfoOffset = 0x8B0; // DFBigMapHUDView -> MarkSoundEvent
        Off.CurrentScaleOffset = 0x5B0; // DFMapBaseHUDView -> CurrentScale
        Off.FiringAnimOff = 0x280; // Actor -> BlueprintCreatedComponents
        Off.FireRecoil = 0; // deprecated: old WeaponFuncComponentFiringAnim+0x2818 no longer valid
        Off.FireShakeComponent = 0xBD0; // WeaponBase -> WeaponFuncComponentFireShake (live-verified)
        Off.FireShakeRecoil = 0x978; // WeaponFuncComponentFireShake -> WeaponFireRecoilDFM (SDK)
        Off.FireRecoilTargetRotation = 0x1C40; // WeaponFireRecoilDFM -> TargetRotation Vector2D{X=Yaw,Y=Pitch} (per-shot, live-verified)
    }

    //国际服
    if (开关.国际服)
    {
        Off.Uworld = 0x12809E60 + 0x1008;//48 8b 1d ?? ?? ?? ?? eb 2f
        Off.Matrix = 0x127FAE00;
        Off.GFName = 0x1311DD40;////48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B F0 C6

        Off.GameState = 0x158; // World -> GameState
        Off.MapConfig = 0x658; // DFMGameState -> MapConfig
        Off.ULevelArray = 0x178; // World -> Levels
        Off.ULevelArray_Count = 0x180; // World -> Levels
        Off.ULevel = 0x108; // World -> PersistentLevel
        Off.WorldArray = 0xB0; // World -> StreamingLevels
        Off.WorldArray_Count = 0xB8; // World -> StreamingLevels
        Off.NetDriver = 0x38; // World -> NetDriver
        Off.NetDriverArray = 0x520; // NetDriver -> Time
        Off.NetDriverArray_Count = 0x528; // NetDriver -> Time
        Off.NetDriverArray2 = 0x570; // NetDriver -> Time
        Off.NetDriverArray2_Count = 0x578; // NetDriver -> Time
        Off.FName = 0x24; 
        Off.GameInstance = 0x1B0; // World -> OwningGameInstance
        Off.LocalPlayers = 0x48; // GameInstance -> LocalPlayers
        Off.UPlayer = 0x0;
        Off.PlayerController = 0x38; // Player -> PlayerController
        Off.APlayerCameraManager = 0x428; // PlayerController -> PlayerCameraManager
        Off.CameraCachePrivate = 0x2F310; // PlayerCameraManager -> CameraCachePrivate
        Off.ViewTarget = 0x2DEF0; // PlayerCameraManager -> ViewTarget
        Off.APawn = 0x408; // PlayerController -> AcknowledgedPawn
        Off.Controller = 0x128; // Actor -> Owner
        Off.ServerConnection = 0x90; // NetDriver -> ServerConnection
        Off.APlayerState = 0x3A0; // Pawn -> PlayerState
        Off.bFinishGame = 0x4D8; // GPPlayerState -> bFinishGame
        Off.bIsPlayerAI = 0; // GPPlayerState -> bIsPlayerAI (unknown for this build)
        Off.TeamId = 0x67C; // GPPlayerState -> TeamId
        Off.camp = 0x680; // GPPlayerState -> Camp
        Off.HeroID = 0x9B8; // DFMPlayerState -> HeroID
        Off.PlayerNamePrivate = 0x488; // PlayerState -> PlayerNamePrivate
        Off.HealthComp = 0xF08; // GPCharacterBase -> HealthComp
        Off.GPAttributeSetHealth = 0x250; // GPHealthDataComponent -> HealthSet
        Off.Health = 0x50+ 0x14; // GPAttributeSetHealth -> Health
        Off.MaxHealth = 0x70+ 0x14; // GPAttributeSetHealth -> MaxHealth
        Off.ImpendingDeathHealth = 0x170+ 0x14; // GPAttributeSetHealth -> ImpendingDeathHealth
        Off.IsAlive = 0x1B0+ 0x14; // GPAttributeSetHealth -> IsAlive
        Off.RootComponent = 0x188; // Actor -> RootComponent
        Off.RelativeLocation = 0x16C; // SceneComponent -> RelativeLocation
        Off.RelativeRotation = 0x178; // SceneComponent -> RelativeRotation
        Off.BlackBoard = 0xE70; // GPCharacterBase -> BlackBoard
        Off.bIsZooming = 0x515; // GPBlackboardComponent -> bIsZooming
        Off.bIsFiring = 0x516; // GPBlackboardComponent -> bIsFiring
        Off.CurrentWeapon = 0x4A8; // GPBlackboardComponent -> CurrentWeapon
        Off.CachedAttributeSetFireMode = 0x1120; // WeaponBase -> CachedAttributeSetFireMode
        Off.FiringMode = 0x120 + 0xC; // GPWeaponAttributeSetFireMode -> FiringMode
        Off.CachedAttributeSetWeaponAmmo = 0x1128; // WeaponBase -> CachedAttributeSetWeaponAmmo
        Off.WeaponAmmoCount = 0x48; // GPWeaponAttributeSetWeaponAmmo -> WeaponAmmoCount // 实机验证: +0x48=当前弹药, +0x50 恒为0
        Off.WeaponID = 0x828; // WeaponBase -> WeaponID
        Off.WeaponPartNodes = 0x8F0; // WeaponBase -> ModularReplicateInfo.WeaponPartNodes
        Off.CurrentModularWeaponDesc = 0xAA0; // WeaponBase -> CurrentModularWeaponDesc
        Off.ModularWeaponDescPoorItemId = 0x158; // GPModularWeaponDesc -> ModularWeaponInfo.PoorItemId
        Off.WeaponGUID = 0x830; // WeaponBase -> WeaponGuid
        Off.UWeaponDataComponentFiring = 0x440;
        Off.UGPWeaponFireRecoilBase = 0x518; // GPWeaponDataComponentFiring -> FireRecoilMethod
        Off.UGPWeaponFuncComponentFiring = 0x40; // GPWeaponFireRecoilBase -> FCFiring
        Off.UGPWeaponFireModeBase = 0x180; // GPWeaponFuncComponentFiring -> CurrentFireMode
        Off.UGPWeaponFireModeParamsBase = 0xD0; // GPWeaponFireModeBase -> Params
        Off.BulletBaseParam = 0x50 + 0x24; // GPWeaponFireModeParamsBase -> BulletBaseParam
        Off.LastOwnerUin = 0x1818; // GPCharacter -> LastOwnerUin
        Off.CharacterEquip = 0x1F60; // DFMCharacter -> CharacterEquipComponentCache
        Off.EquipedArmorInfoArray = 0x1E0; // CharacterEquipComponent -> EquipmentInfoArray
        Off.LootingBox = 0x7F8; // DFMHealthDataComponent -> LootingBox
        Off.RepItemArray = 0x17C8; // InventoryPickup_Container -> RepItemArray
        Off.Items = 0x108; // ItemArray -> Items
        Off.USkeletalMeshComponent = 0x3E8; // CHARACTER -> Mesh
        Off.CharacterMovement = 0x3F0; // CHARACTER -> CharacterMovement
        Off.Velocity = 0x114; // MovementComponent -> Velocity
        Off.BoneArray = 0x720; // SkinnedMeshComponent -> MasterPoseComponent
        Off.FActor = 0x210; // PrimitiveComponent -> MinDrawDistance
        Off.LastRenderTimeOnScreen = 0x2E8; // PrimitiveComponent -> BoundsScale
        Off.LastSubmitTime = 0x2EC; // PrimitiveComponent -> BoundsScale
        Off.AICharacterTags = 0x3180; // DFMAICharacter -> CharacterTags
        Off.FDFMCommonItemRow = 0xE40; // InventoryPickup -> AttachInfo
        Off.Name = 0x18; // DFMCommonItemRow -> Name
        Off.GameItemType = 0x48; // DFMCommonItemRow -> GameItemType
        Off.Quality = 0x68; // DFMCommonItemRow -> Quality
        Off.Length = 0x74; // DFMCommonItemRow -> Length
        Off.Width = 0x78; // DFMCommonItemRow -> Width
        Off.InitialGuidePrice = 0xD8; // DFMCommonItemRow -> InitialGuidePrice
        Off.CurrentLootingPlayers = 0x19C8; // InventoryPickup_Container -> CurrentLootingPlayers
        Off.bHasOpened = 0x1C54; // InventoryPickup_OpenBox -> bHasOpened
        Off.boxId = 0x1C48; // InventoryPickup_OpenBox -> boxId
        Off.PwdSum = 0xDA0; // Interactor_CodedLock -> PwdSum
        Off.Password = 0xD44; // Interactor_HackPC -> Password
        Off.FInventoryItemInfo = 0x5B0; // InventoryItemInfo -> BindPlayerId
        Off.FFDFMCommonItemRow = 0x538; // InventoryItemInfo -> BindPlayerId
        Off.DeadBodyBoxInfo = 0x1F38; // InventoryPickup_DeadBody -> DeadBodyBoxInfo
        Off.MyHUD = 0x420; // PlayerController -> MyHUD
        Off.HUDarray = 0x478; // BaseHUD -> Controllers
        Off.ChildControllers = 0xB8; // BatchUIController -> ChildControllers
        Off.View = 0x90; // BaseUIController -> View
        Off.preShouldDrawOffset = 0x93C; // BigMapHUDView -> preShouldDraw
        Off.MapinfoOffset = 0x838; // BigMapHUDView -> MarkSoundEvent
        Off.CurrentScaleOffset = 0x540; // MapBaseHUDView -> CurrentScale
        Off.FiringAnimOff = 0x230; // Actor -> BlueprintCreatedComponents
        Off.FireRecoil = 0; // deprecated old offset
        Off.FireShakeComponent = 0; // layout not verified for this build
        Off.FireShakeRecoil = 0;
        Off.FireRecoilTargetRotation = 0;
    }

    //台服客户端
    if (开关.台服)
    {
        Off.Uworld = 0x1282A830 + 0x1008;//48 8b 1d ?? ?? ?? ?? eb 2f
        Off.Matrix = 0x1281B7D0;
        Off.GFName = 0x13145900;////48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B F0 C6

        Off.GameState = 0x158; // World -> GameState
        Off.MapConfig = 0x658; // DFMGameState -> MapConfig
        Off.ULevelArray = 0x178; // World -> Levels
        Off.ULevelArray_Count = 0x180; // World -> Levels
        Off.ULevel = 0x108; // World -> PersistentLevel
        Off.WorldArray = 0xA8; // World -> StreamingLevels
        Off.WorldArray_Count = 0xB0; // World -> StreamingLevels
        Off.NetDriver = 0x38; // World -> NetDriver
        Off.NetDriverArray = 0x520; // NetDriver -> Time
        Off.NetDriverArray_Count = 0x528; // NetDriver -> Time
        Off.NetDriverArray2 = 0x570; // NetDriver -> Time
        Off.NetDriverArray2_Count = 0x578; // NetDriver -> Time
        Off.FName = 0x24; 
        Off.GameInstance = 0x1B0; // World -> OwningGameInstance
        Off.LocalPlayers = 0x48; // GameInstance -> LocalPlayers
        Off.UPlayer = 0x0;
        Off.PlayerController = 0x38; // Player -> PlayerController
        Off.APlayerCameraManager = 0x428; // PlayerController -> PlayerCameraManager
        Off.CameraCachePrivate = 0x2F310; // PlayerCameraManager -> CameraCachePrivate
        Off.ViewTarget = 0x2DEF0; // PlayerCameraManager -> ViewTarget
        Off.APawn = 0x408; // PlayerController -> AcknowledgedPawn
        Off.Controller = 0x128; // Actor -> Owner
        Off.ServerConnection = 0x90; // NetDriver -> ServerConnection
        Off.APlayerState = 0x3A0; // Pawn -> PlayerState
        Off.bFinishGame = 0x4D8; // GPPlayerState -> bFinishGame
        Off.bIsPlayerAI = 0; // GPPlayerState -> bIsPlayerAI (unknown for this build)
        Off.TeamId = 0x67C; // GPPlayerState -> TeamId
        Off.camp = 0x680; // GPPlayerState -> Camp
        Off.HeroID = 0x9B8; // DFMPlayerState -> HeroID
        Off.PlayerNamePrivate = 0x488; // PlayerState -> PlayerNamePrivate
        Off.HealthComp = 0xF18; // GPCharacterBase -> HealthComp
        Off.GPAttributeSetHealth = 0x250; // GPHealthDataComponent -> HealthSet
        Off.Health = 0x48 + 0x14; // GPAttributeSetHealth -> Health
        Off.MaxHealth = 0x68 + 0x14; // GPAttributeSetHealth -> MaxHealth
        Off.ImpendingDeathHealth = 0x168 + 0x14; // GPAttributeSetHealth -> ImpendingDeathHealth
        Off.IsAlive = 0x1A8 + 0x14; // GPAttributeSetHealth -> IsAlive
        Off.RootComponent = 0x188; // Actor -> RootComponent
        Off.RelativeLocation = 0x16C; // SceneComponent -> RelativeLocation
        Off.RelativeRotation = 0x178; // SceneComponent -> RelativeRotation
        Off.BlackBoard = 0xE80; // GPCharacterBase -> BlackBoard
        Off.bIsZooming = 0x515; // GPBlackboardComponent -> bIsZooming
        Off.bIsFiring = 0x516; // GPBlackboardComponent -> bIsFiring
        Off.CurrentWeapon = 0x4A8; // GPBlackboardComponent -> CurrentWeapon
        Off.CachedAttributeSetFireMode = 0x1120; // WeaponBase -> CachedAttributeSetFireMode
        Off.FiringMode = 0x120 + 0xC; // GPWeaponAttributeSetFireMode -> FiringMode
        Off.CachedAttributeSetWeaponAmmo = 0x1128; // WeaponBase -> CachedAttributeSetWeaponAmmo
        Off.WeaponAmmoCount = 0x48; // GPWeaponAttributeSetWeaponAmmo -> WeaponAmmoCount // 实机验证: +0x48=当前弹药, +0x50 恒为0
        Off.WeaponID = 0x828; // WeaponBase -> WeaponID
        Off.WeaponPartNodes = 0x8F0; // WeaponBase -> ModularReplicateInfo.WeaponPartNodes
        Off.CurrentModularWeaponDesc = 0xAA0; // WeaponBase -> CurrentModularWeaponDesc
        Off.ModularWeaponDescPoorItemId = 0x158; // GPModularWeaponDesc -> ModularWeaponInfo.PoorItemId
        Off.WeaponGUID = 0x830; // WeaponBase -> WeaponGuid
        Off.UWeaponDataComponentFiring = 0x440; //
        Off.UGPWeaponFireRecoilBase = 0x518; // GPWeaponDataComponentFiring -> FireRecoilMethod
        Off.UGPWeaponFuncComponentFiring = 0x40; // GPWeaponFireRecoilBase -> FCFiring
        Off.UGPWeaponFireModeBase = 0x180; // GPWeaponFuncComponentFiring -> CurrentFireMode
        Off.UGPWeaponFireModeParamsBase = 0xD0; // GPWeaponFireModeBase -> Params
        Off.BulletBaseParam = 0x50 + 0x24; // GPWeaponFireModeParamsBase -> BulletBaseParam
        Off.LastOwnerUin = 0x1828; // GPCharacter -> LastOwnerUin
        Off.CharacterEquip = 0x1F70; // DFMCharacter -> CharacterEquipComponentCache
        Off.EquipedArmorInfoArray = 0x1E0; // CharacterEquipComponent -> EquipmentInfoArray
        Off.LootingBox = 0x7F8; // DFMHealthDataComponent -> LootingBox
        Off.RepItemArray = 0x17C8; // InventoryPickup_Container -> RepItemArray
        Off.Items = 0x108; // ItemArray -> Items
        Off.USkeletalMeshComponent = 0x3F0; // CHARACTER -> Mesh
        Off.CharacterMovement = 0x3F8; // CHARACTER -> CharacterMovement
        Off.Velocity = 0x114; // MovementComponent -> Velocity
        Off.BoneArray = 0x720; // SkinnedMeshComponent -> MasterPoseComponent
        Off.FActor = 0x210; // PrimitiveComponent -> MinDrawDistance
        Off.LastRenderTimeOnScreen = 0x2E8; // PrimitiveComponent -> BoundsScale
        Off.LastSubmitTime = 0x2EC; // PrimitiveComponent -> BoundsScale
        Off.AICharacterTags = 0x3190; // DFMAICharacter -> CharacterTags
        Off.FDFMCommonItemRow = 0xE40; // InventoryPickup -> AttachInfo
        Off.Name = 0x18; // DFMCommonItemRow -> Name
        Off.GameItemType = 0x48; // DFMCommonItemRow -> GameItemType
        Off.Quality = 0x68; // DFMCommonItemRow -> Quality
        Off.Length = 0x74; // DFMCommonItemRow -> Length
        Off.Width = 0x78; // DFMCommonItemRow -> Width
        Off.InitialGuidePrice = 0xD8; // DFMCommonItemRow -> InitialGuidePrice
        Off.CurrentLootingPlayers = 0x19C8; // InventoryPickup_Container -> CurrentLootingPlayers
        Off.bHasOpened = 0x1C54; // InventoryPickup_OpenBox -> bHasOpened
        Off.boxId = 0x1C48; // InventoryPickup_OpenBox -> boxId
        Off.PwdSum = 0xDA0; // Interactor_CodedLock -> PwdSum
        Off.Password = 0xD44; // Interactor_HackPC -> Password
        Off.FInventoryItemInfo = 0x5B0; // InventoryItemInfo -> BindPlayerId
        Off.FFDFMCommonItemRow = 0x538; // InventoryItemInfo -> BindPlayerId
        Off.DeadBodyBoxInfo = 0x1F38; // InventoryPickup_DeadBody -> DeadBodyBoxInfo
        Off.MyHUD = 0x420; // PlayerController -> MyHUD
        Off.HUDarray = 0x478; // BaseHUD -> Controllers
        Off.ChildControllers = 0xB8; // BatchUIController -> ChildControllers
        Off.View = 0x90; // BaseUIController -> View
        Off.preShouldDrawOffset = 0x93C; // BigMapHUDView -> preShouldDraw
        Off.MapinfoOffset = 0x838; // BigMapHUDView -> MarkSoundEvent
        Off.CurrentScaleOffset = 0x540; // MapBaseHUDView -> CurrentScale
        Off.FiringAnimOff = 0x230; // Actor -> BlueprintCreatedComponents
        Off.FireRecoil = 0; // deprecated old offset
        Off.FireShakeComponent = 0; // layout not verified for this build
        Off.FireShakeRecoil = 0;
        Off.FireRecoilTargetRotation = 0;



    }
}

// 读取武器配置
std::vector<WeaponConfig> ReadWeaponConfigs(const std::string& filename) {
    std::vector<WeaponConfig> configs;
    std::ifstream infile(filename);
    if (infile.is_open()) {
        std::string line;
        while (std::getline(infile, line)) {
            std::istringstream iss(line);
            WeaponConfig config{};
            if (iss >> config.WeaponID >> config.FOV >> config.XAxisStrength >> config.YAxisStrength >>
                config.SecondStageDelay >> config.SecondStageXAxisStrength >> config.SecondStageYAxisStrength) {
                configs.push_back(config);
            }
        }
        infile.close();
    }
    return configs;
}

// 保存武器配置
void SaveWeaponConfig(const std::string& filename, const WeaponConfig& config) {
    std::vector<WeaponConfig> configs = ReadWeaponConfigs(filename);

    // 检查是否有相同的WeaponID和FOV，如果有则更新
    bool found = false;
    for (auto& cfg : configs) {
        if (cfg.WeaponID == config.WeaponID && cfg.FOV == config.FOV) {
            cfg = config; // 覆盖配置
            found = true;
            break;
        }
    }

    // 如果没有找到，则添加新的配置
    if (!found) {
        configs.push_back(config);
    }

    // 写回文件
    std::ofstream outfile(filename);
    if (outfile.is_open()) {
        for (const auto& cfg : configs) {
            outfile << cfg.WeaponID << " " << cfg.FOV << " " << cfg.XAxisStrength << " " << cfg.YAxisStrength << " "
                << cfg.SecondStageDelay << " " << cfg.SecondStageXAxisStrength << " " << cfg.SecondStageYAxisStrength << "\n";
        }
        outfile.close();
    }
}

std::map<uint64_t, std::string> weaponMap = {
    //步枪
  {18010000001, "M4A1"},
  {18010000006, "AKM"},
  {18010000008, "QBZ95-1"},
  {18010000010, "AKS-74U"},
  {18010000011, "QBZ-17"},
  {18010000012, "ASh-12"},
  {18010000013, "K416"},
  {18010000014, "M16A4"},
  {18010000015, "AUG"},
  {18010000016, "M7"},
  {18010000017, "SG552"},
  {18010000018, "AK-12"},
  {18010000020, u8"橙色AK"},
  {18010000021, "SCAR-H"},
  {18010000022, "CZ805"},
  {18010000023, "G3"},
  {18010000024, "PTR-32"},
  {18010000031, "CAR-15"},
  {18010000037, "AS Val"},
  {18010000038, u8"腾龙突击步枪"},
  {18010000040, u8"K437突击步枪"},
  {18010000042, u8"KC17突击步枪"},



  //冲锋枪
  {18020000001, "MP5"},
  {18020000002, "P90"},
  {18020000003, "Vector"},
  {18020000004, "Uzi"},
  {18020000005, u8"野牛"},
  {18020000006, "SMG-45"},
  {18020000007, "Micro-Uzi"},
  {18020000008, "SR-3M"},
  {18020000009, u8"勇士冲锋枪"},
  {18020000010, u8"MP7"},//冲锋枪
  {18020000011, u8"QCQ171"},//冲锋枪

  //霰弹枪
  {18030000001, "M1014"},
  {18030000002, "S12K"},
  {18030000004, "M870"},
  {18030000005, u8"725双管霰弹枪"},

  //轻机枪
  {18040000001, "PKM"},
  {18040000002, "M249"},
  {18040000003, "M250"},
  {18040000004, "QJB201"},

  //射手步枪
  {18050000001, "SKS"},
  {18050000002, "Mini14"},
  {18050000003, "VSS"},
  {18050000004, "SVD"},
  {18050000005, "M14"},
  {18050000006, "SKS"},
  {18050000007, "SR-25"},
  {18050000008, "SR9"},
  {18050000031, "PSG-1"},//精确射手步枪

  //狙击枪
  {18060000001,u8"CS/LR5狙击枪"},
  {18060000007, "SV-98"},
  {18060000008, "R93"},
  {18060000009, "M700"},
  {18060000011, "AWM"},

  //手枪
  {18070000002, "QSZ92G"},
  {18070000003, u8".357左轮"},
  {18070000004, u8"沙漠之鹰"},
  {18070000005, "G18"},
  {18070000006, "93R"},
  {18070000007, "CF98-A"},
  {18070000008, "1911"},
  {18070000009, "FN57"},
  {18070000010, "G17"},
  {18070000033, "M1911"},

  //火炮
  {18080000002, "RPG-7"},
  {18080000003, "AT-4"},
  {18080000006, u8"AT-4针式导弹发射器"},
  {18080000007, u8"RPG-AI专用"},
  {18080000009, u8"巡飞弹"},
  {18080000010, u8"三联装手炮"},
  {18080000011, u8"虎蹲炮"},

  //战术道具
    {18070000030, u8"激素枪"},
    {18100000001, u8"喷枪"},
    {18100000002, u8"战术匕首"},
    {18100000003, u8"多功能维修工具"},
    {18100000004, u8"除颤仪"},
    {18110000001, u8"空手"},
    {21010000001, u8"破片手雷"},
    {21010000012, u8"磁吸炸弹"},
    {21010000005, u8"速凝掩体"},
    {21010000006, u8"复合型燃烧弹"},
    {18130000001, u8"电击箭矢"},
    {18130000002, u8"侦察箭矢"},
    {21020300006, u8"声波陷阱"},
    {21010000018, u8"致盲毒雾"},
    {21010000017, u8"流萤集群系统"},
    {21010000024, u8"旋刃飞行器"},

    //特殊武器
    {18150000001, u8"复合弓" },
};



int getWeaponType(uint64_t weaponID) {
    // 定义枪械ID范围与枪械类型的映射关系
    std::map<std::pair<uint64_t, uint64_t>, int> weaponTypeMap = {
        {{18010000001, 18010000050}, 0},//步枪
        {{18020000001, 18020000011}, 1},//冲锋枪
        {{18030000001, 18030000005}, 2},//霰弹枪
        {{18040000001, 18040000004}, 3},//轻机枪
        {{18050000001, 18050000031}, 4},//射手步枪
        {{18060000001, 18060000011}, 5},//狙击步枪
        {{18150000001, 18150000002}, 5},//复合弓
        {{18070000002, 18070000033}, 6}//手抢
    };
    // 遍历映射关系，查找枪械类型
    for (const auto& range : weaponTypeMap) {
        if (weaponID >= range.first.first && weaponID <= range.first.second) {
            return range.second;
        }
    }

    // 旧版本只枚举已知区间的武器；新赛季枪械后缀可能超出区间，
    // 这里按 1801~1807 前缀兜底归类，避免正常对局中武器被误判为未知(8)而跳过自瞄。
    const uint64_t prefix = weaponID / 10000000ULL;
    if (prefix >= 1801ULL && prefix <= 1807ULL) {
        return static_cast<int>(prefix - 1801ULL);
    }
    return 8;//未知枪械
}

std::string GetWeaponName(uint64_t weaponCode) {
    if (weaponMap.find(weaponCode) != weaponMap.end()) {
        return weaponMap[weaponCode];
    }
    else {
        return reinterpret_cast<const char*>(u8"未知武器");
    }
}

std::vector<std::string> list_com_ports() {
    HDEVINFO hDevInfo = SetupDiGetClassDevsA(&GUID_DEVCLASS_PORTS, 0, 0, DIGCF_PRESENT);
    if (hDevInfo == INVALID_HANDLE_VALUE) return {};

    SP_DEVINFO_DATA deviceInfoData;
    deviceInfoData.cbSize = sizeof(SP_DEVINFO_DATA);

    std::vector<std::string> comPorts;

    for (DWORD i = 0; SetupDiEnumDeviceInfo(hDevInfo, i, &deviceInfoData); ++i) {
        char buf[512];
        DWORD nSize = 0;

        // 获取设备友好名称
        if (SetupDiGetDeviceRegistryPropertyA(hDevInfo, &deviceInfoData, SPDRP_FRIENDLYNAME, NULL, (PBYTE)buf, sizeof(buf), &nSize) && nSize > 0) {
            buf[nSize] = '\0';
            std::string deviceDescription = buf;

            // 查找 COM 端口
            size_t comPos = deviceDescription.find("COM");
            if (comPos != std::string::npos) {
                // 提取 COM 端口名称
                size_t endPos = deviceDescription.find(")", comPos);
                if (endPos != std::string::npos) {
                    std::string comPort = deviceDescription.substr(comPos, endPos - comPos);
                    comPorts.push_back(comPort);
                }
            }
        }
    }

    SetupDiDestroyDeviceInfoList(hDevInfo);

    return comPorts;
}

void 悬浮提示(const char* desc, float wrap_width_multiplier) {
    if (ImGui::IsItemHovered()) {
        // 保存当前的 ImGui 样式
        ImGuiStyle& style = ImGui::GetStyle();
        ImVec2 originalWindowPadding = style.WindowPadding;
        ImVec2 originalFramePadding = style.FramePadding;

        // 去除内间距
        style.WindowPadding = ImVec2(5.0f, 5.0f); // 设置窗口内间距为较小的值

        // 设置工具提示的背景颜色和文本颜色
        ImGui::PushStyleColor(ImGuiCol_PopupBg, ImGui::GetColorU32(c::accent)); // 背景颜色
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(0, 0, 0, 255)); // 文本颜色为黑色

        // 计算基于字体大小的换行宽度
        float wrap_width = ImGui::GetFontSize() * wrap_width_multiplier;

        // 开始显示工具提示
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(wrap_width); // 设置换行宽度
        ImGui::TextUnformatted(desc); // 显示提示内容
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();

        // 恢复原先的样式
        ImGui::PopStyleColor(2); // 弹出两个颜色设置（背景颜色和文本颜色）

        // 恢复原始的 ImGui 样式
        style.WindowPadding = originalWindowPadding;
        style.FramePadding = originalFramePadding;
    }
}


ImColor To_ImColor(float Color[4]) {
    return ImColor(Color[0], Color[1], Color[2], Color[3]);
}


const char* scan_devices(LPCSTR deviceName)
{
    HDEVINFO hDevInfo = SetupDiGetClassDevsA(&GUID_DEVCLASS_PORTS, 0, 0, DIGCF_PRESENT);
    if (hDevInfo == INVALID_HANDLE_VALUE) return "";

    SP_DEVINFO_DATA deviceInfoData;
    deviceInfoData.cbSize = sizeof(SP_DEVINFO_DATA);

    static std::string comPort;

    for (DWORD i = 0; SetupDiEnumDeviceInfo(hDevInfo, i, &deviceInfoData); ++i) {
        char buf[512];
        DWORD nSize = 0;

        if (SetupDiGetDeviceRegistryPropertyA(hDevInfo, &deviceInfoData, SPDRP_FRIENDLYNAME, NULL, (PBYTE)buf, sizeof(buf), &nSize) && nSize > 0) {
            buf[nSize] = '\0';
            std::string deviceDescription = buf;
            int comPos = deviceDescription.find("COM");
            int endPos = deviceDescription.find(")", comPos);

            if (comPos != std::string::npos && endPos != std::string::npos && deviceDescription.find(deviceName) != std::string::npos) {
                comPort = deviceDescription.substr(comPos, endPos - comPos);
                break;
            }
        }
    }

    SetupDiDestroyDeviceInfoList(hDevInfo);

    return comPort.c_str();
}

bool ping(const std::string& ipAddress, int timeout) {
    // 构造 ping 命令字符串，指定 ping.exe 的完整路径
    std::string command = "C:\\Windows\\System32\\ping.exe -n 1 -w " + std::to_string(timeout) + " " + ipAddress;
    // 调用 system 函数执行命令
    int result = system(command.c_str());
    // 根据 ping 命令的返回值判断是否成功
    return result == 0;  // 返回值为 0 表示成功
}

// 辅助函数：去除字符串前后的空格
std::string Trim(const std::string& str) {
    auto start = std::find_if_not(str.begin(), str.end(), [](unsigned char c) { return std::isspace(c); });
    auto end = std::find_if_not(str.rbegin(), str.rend(), [](unsigned char c) { return std::isspace(c); }).base();
    return start < end ? std::string(start, end) : std::string();
}

void parsehitbox(const std::string& colorStr, bool color[19]) {
    std::stringstream ss(colorStr);
    char comma;
    ss >> color[0] >> comma >> color[1] >> comma >> color[2] >> comma >> color[3]
        >> comma >> color[4] >> comma >> color[5] >> comma >> color[6] >> comma >> color[7]
        >> comma >> color[8] >> comma >> color[9] >> comma >> color[10] >> comma >> color[11]
        >> comma >> color[12] >> comma >> color[13] >> comma >> color[14] >> comma >> color[15]
        >> comma >> color[16] >> comma >> color[17] >> comma >> color[18] >> comma >> color[19]; // 解析并存储为 float
}

void LoadWeaponConfig(std::array<武器配置, 9>& 武器, const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "无法打开文件: " << filename << std::endl;
        return;
    }

    std::string line;
    int currentWeaponIndex = -1; // 当前正在加载的武器索引

    while (getline(file, line)) {
        line = Trim(line); // 去除行首尾空格
        if (line.empty() || line[0] == '#') {
            continue; // 跳过空行和注释行
        }

        // 检查是否为新的武器配置块
        if (line[0] == '[' && line.back() == ']') {
            std::string weaponTag = Trim(line.substr(1, line.size() - 2)); // 去掉 '[' 和 ']'，并去除空格
            currentWeaponIndex = std::stoi(weaponTag); // 提取武器索引	
            if (currentWeaponIndex < 0 || currentWeaponIndex >= 武器.size()) {
                currentWeaponIndex = -1; // 重置为无效索引
            }


            continue;
        }

        // 如果当前武器索引无效，跳过
        if (currentWeaponIndex == -1) {
            //std::cerr << "当前武器索引无效，跳过行: " << line << std::endl;
            continue;
        }

        size_t pos = line.find('='); // 查找 '=' 的位置
        if (pos == std::string::npos) {
            //std::cerr << "行格式错误: " << line << std::endl;
            continue;
        }

        std::string key = Trim(line.substr(0, pos)); // 提取键并去除空格
        std::string valueStr = Trim(line.substr(pos + 1)); // 提取值字符串并去除空格

        //std::cout << "正在加载配置项: key=" << key << ", value=" << valueStr << std::endl;

        // 根据键设置相应的值
        武器配置& config = 武器[currentWeaponIndex];

        if (key == "自瞄按键1") config.自瞄按键1 = std::stoi(valueStr);
        if (key == "自瞄按键2") config.自瞄按键2 = std::stoi(valueStr);
        if (key == "切换部位按键") config.切换部位按键 = std::stoi(valueStr);
        if (key == "锁头按键") config.锁头按键 = std::stoi(valueStr);

        if (key == "判断子弹") config.判断子弹 = std::stoi(valueStr);
        if (key == "判断开镜") config.判断开镜 = std::stoi(valueStr);
        if (key == "算法压枪") config.算法压枪 = std::stoi(valueStr);
        if (key == "算法压枪强度") {
            std::istringstream iss(valueStr);
            iss.imbue(std::locale("C"));  // 强制使用 C 语言本地化（小数点用 .）
            float floatValue;
            iss >> floatValue;
            config.算法压枪强度 = floatValue;
        }
        if (key == "压枪保持时间") {
            std::istringstream iss(valueStr);
            iss.imbue(std::locale("C"));
            float floatValue = config.压枪保持时间;
            if (iss >> floatValue) config.压枪保持时间 = floatValue;
        }

        if (key == "启用自瞄") config.启用自瞄 = std::stoi(valueStr);
        if (key == "显示范围") config.显示范围 = std::stoi(valueStr);
        if (key == "自瞄动态范围") config.自瞄动态范围 = std::stoi(valueStr);
        if (key == "自瞄射线") config.自瞄射线 = std::stoi(valueStr);
        if (key == "启用预判") config.启用预判 = std::stoi(valueStr);
        if (key == "预判强度") {
            std::istringstream iss(valueStr);
            iss.imbue(std::locale("C"));
            float floatValue = config.预判强度;
            if (iss >> floatValue) config.预判强度 = floatValue;
        }
        if (key == "额外预判时间") {
            std::istringstream iss(valueStr);
            iss.imbue(std::locale("C"));
            float floatValue = config.额外预判时间;
            if (iss >> floatValue) config.额外预判时间 = floatValue;
        }
        if (key == "忽略障碍") config.忽略障碍 = std::stoi(valueStr);
        if (key == "忽略人机") config.忽略人机 = std::stoi(valueStr);
        if (key == "忽略倒地") config.忽略倒地 = std::stoi(valueStr);
        if (key == "持续锁定") config.持续锁定 = std::stoi(valueStr);

        if (key == "切换目标延迟") config.切换目标延迟 = std::stof(valueStr);
        if (key == "自瞄范围") config.自瞄范围 = std::stof(valueStr);
        if (key == "自瞄平滑X") config.自瞄平滑X = std::stof(valueStr);
        if (key == "自瞄平滑Y") config.自瞄平滑Y = std::stof(valueStr);
        if (key == "自瞄强度") config.自瞄强度 = std::stof(valueStr);
        if (key == "自瞄距离") config.自瞄距离 = std::stof(valueStr);

        if (key == "hitbox") parsehitbox(valueStr, config.hitbox);
        if (key == "hitbox2") parsehitbox(valueStr, config.hitbox2);

        if (key == "命中框逻辑") config.命中框逻辑 = std::stof(valueStr);
        if (key == "开启优先部位") config.开启优先部位 = std::stoi(valueStr);
        if (key == "自瞄部位") config.自瞄部位 = std::stoi(valueStr);


        //以下磁性扳机
        if (key == "扳机按键1") config.扳机按键1 = std::stoi(valueStr);
        if (key == "扳机按键2") config.扳机按键2 = std::stoi(valueStr);
        if (key == "扳机切换部位按键") config.扳机切换部位按键 = std::stoi(valueStr);
        if (key == "扳机锁头按键") config.扳机锁头按键 = std::stoi(valueStr);

        if (key == "扳机判断子弹") config.扳机判断子弹 = std::stoi(valueStr);
        if (key == "扳机判断开镜") config.扳机判断开镜 = std::stoi(valueStr);
        if (key == "扳机算法压枪") config.扳机算法压枪 = std::stoi(valueStr);
        if (key == "扳机算法压枪强度") {
            std::istringstream iss(valueStr);
            iss.imbue(std::locale("C"));  // 强制使用 C 语言本地化（小数点用 .）
            float floatValue;
            iss >> floatValue;
            config.扳机算法压枪强度 = floatValue;
        }

        if (key == "启用扳机") config.启用扳机 = std::stoi(valueStr);
        if (key == "磁性扳机") config.磁性扳机 = std::stoi(valueStr);
        if (key == "扳机显示范围") config.扳机显示范围 = std::stoi(valueStr);
        if (key == "扳机动态范围") config.扳机动态范围 = std::stoi(valueStr);
        if (key == "扳机启用预判") config.扳机启用预判 = std::stoi(valueStr);
        if (key == "扳机忽略人机") config.扳机忽略人机 = std::stoi(valueStr);
        if (key == "扳机忽略倒地") config.扳机忽略倒地 = std::stoi(valueStr);
        if (key == "扳机持续锁定") config.扳机持续锁定 = std::stoi(valueStr);

        if (key == "扳机切换目标延迟") config.扳机切换目标延迟 = std::stof(valueStr);
        if (key == "扳机范围") config.扳机范围 = std::stof(valueStr);
        if (key == "扳机平滑X") config.扳机平滑X = std::stof(valueStr);
        if (key == "扳机平滑Y") config.扳机平滑Y = std::stof(valueStr);
        if (key == "扳机强度") config.扳机强度 = std::stof(valueStr);
        if (key == "扳机距离") config.扳机距离 = std::stof(valueStr);
        if (key == "全自动延迟") config.持续按住时间 = std::stof(valueStr);

        if (key == "扳机hitbox") parsehitbox(valueStr, config.扳机hitbox);
        if (key == "扳机hitbox2") parsehitbox(valueStr, config.扳机hitbox2);

        if (key == "扳机命中框逻辑") config.扳机命中框逻辑 = std::stof(valueStr);
        if (key == "扳机开启优先部位") config.扳机开启优先部位 = std::stoi(valueStr);
        if (key == "扳机部位") config.扳机部位 = std::stoi(valueStr);

    }
}

void SaveWeaponConfig(const std::array<武器配置, 9>& 武器, const std::string& filename) {
    std::ofstream file(filename);
    if (!file.is_open()) {
        std::cerr << "无法打开文件: " << filename << std::endl;
        return;
    }

    for (size_t i = 0; i < 武器.size(); ++i) {
        const 武器配置& config = 武器[i];
        file << "[" << i << "]\n";
        file << "自瞄按键1=" << config.自瞄按键1 << "\n";
        file << "自瞄按键2=" << config.自瞄按键2 << "\n";
        file << "切换部位按键=" << config.切换部位按键 << "\n";
        file << "锁头按键=" << config.锁头按键 << "\n";

        file << "判断子弹=" << config.判断子弹 << "\n";
        file << "判断开镜=" << config.判断开镜 << "\n";
        file << "算法压枪=" << config.算法压枪 << "\n";
        file << "算法压枪强度=" << config.算法压枪强度 << "\n";
        file << "压枪保持时间=" << config.压枪保持时间 << "\n";

        file << "启用自瞄=" << config.启用自瞄 << "\n";
        file << "显示范围=" << config.显示范围 << "\n";
        file << "自瞄动态范围=" << config.自瞄动态范围 << "\n";
        file << "自瞄射线=" << config.自瞄射线 << "\n";
        file << "启用预判=" << config.启用预判 << "\n";
        file << "预判强度=" << config.预判强度 << "\n";
        file << "额外预判时间=" << config.额外预判时间 << "\n";
        file << "忽略障碍=" << config.忽略障碍 << "\n";
        file << "忽略人机=" << config.忽略人机 << "\n";
        file << "忽略倒地=" << config.忽略倒地 << "\n";
        file << "持续锁定=" << config.持续锁定 << "\n";

        file << "切换目标延迟=" << config.切换目标延迟 << "\n";
        file << "自瞄范围=" << config.自瞄范围 << "\n";
        file << "自瞄平滑X=" << config.自瞄平滑X << "\n";
        file << "自瞄平滑Y=" << config.自瞄平滑Y << "\n";
        file << "自瞄强度=" << config.自瞄强度 << "\n";
        file << "自瞄距离=" << config.自瞄距离 << "\n";

        file << "hitbox=";
        for (int i = 0; i < 19; i++) {
            file << config.hitbox[i];
            if (i < 18) { // 最后一个元素后面不需要逗号
                file << ",";
            }
        }
        file << "\n";
        file << "hitbox2=";
        for (int i = 0; i < 19; i++) {
            file << config.hitbox2[i];
            if (i < 18) { // 最后一个元素后面不需要逗号
                file << ",";
            }
        }
        file << "\n";
        file << "命中框逻辑=" << config.命中框逻辑 << "\n";


        file << "开启优先部位=" << config.开启优先部位 << "\n";
        file << "自瞄部位=" << config.自瞄部位 << "\n";

        //以下磁性扳机
        file << "扳机按键1=" << config.扳机按键1 << "\n";
        file << "扳机按键2=" << config.扳机按键2 << "\n";
        file << "扳机切换部位按键=" << config.扳机切换部位按键 << "\n";
        file << "扳机锁头按键=" << config.扳机锁头按键 << "\n";

        file << "扳机判断子弹=" << config.扳机判断子弹 << "\n";
        file << "扳机判断开镜=" << config.扳机判断开镜 << "\n";
        file << "扳机算法压枪=" << config.扳机算法压枪 << "\n";
        file << "扳机算法压枪强度=" << config.扳机算法压枪强度 << "\n";

        file << "启用扳机=" << config.启用扳机 << "\n";
        file << "磁性扳机=" << config.磁性扳机 << "\n";
        file << "扳机显示范围=" << config.扳机显示范围 << "\n";
        file << "扳机动态范围=" << config.扳机动态范围 << "\n";
        file << "扳机启用预判=" << config.扳机启用预判 << "\n";
        file << "扳机忽略人机=" << config.扳机忽略人机 << "\n";
        file << "扳机忽略倒地=" << config.扳机忽略倒地 << "\n";
        file << "扳机持续锁定=" << config.扳机持续锁定 << "\n";

        file << "扳机切换目标延迟=" << config.扳机切换目标延迟 << "\n";
        file << "扳机范围=" << config.扳机范围 << "\n";
        file << "扳机平滑X=" << config.扳机平滑X << "\n";
        file << "扳机平滑Y=" << config.扳机平滑Y << "\n";
        file << "扳机强度=" << config.扳机强度 << "\n";
        file << "扳机距离=" << config.扳机距离 << "\n";
        file << "全自动延迟=" << config.持续按住时间 << "\n";

        file << "扳机hitbox=";
        for (int i = 0; i < 19; i++) {
            file << config.扳机hitbox[i];
            if (i < 18) { // 最后一个元素后面不需要逗号
                file << ",";
            }
        }
        file << "\n";

        file << "扳机hitbox2=";
        for (int i = 0; i < 19; i++) {
            file << config.扳机hitbox2[i];
            if (i < 18) { // 最后一个元素后面不需要逗号
                file << ",";
            }
        }
        file << "\n";

        file << "扳机命中框逻辑=" << config.扳机命中框逻辑 << "\n";


        file << "扳机开启优先部位=" << config.扳机开启优先部位 << "\n";
        file << "扳机部位=" << config.扳机部位 << "\n";

        file << "\n"; // 添加空行分隔不同的武器配置
    }
}

void SaveConfig(const 菜单开关& config, const std::string& filename) {
    std::ofstream file(filename);
    if (file.is_open()) {

        file << "显示方框=" << config.玩家方框 << "\n";
        file << "显示射线=" << config.玩家射线 << "\n";
        file << "显示骨骼=" << config.玩家骨骼 << "\n";
        file << "显示头部=" << config.玩家头部 << "\n";
        file << "显示视线=" << config.玩家视线 << "\n";
        file << "显示距离=" << config.玩家距离 << "\n";
        file << "显示名称=" << config.玩家名称 << "\n";
        file << "显示团队=" << config.玩家团队 << "\n";
        file << "显示英雄=" << config.玩家英雄 << "\n";
        file << "显示头甲=" << config.玩家头甲 << "\n";
        file << "头甲耐久=" << config.玩家头甲耐久 << "\n";
        file << "显示手持=" << config.玩家手持 << "\n";
        file << "显示健康=" << config.玩家健康 << "\n";
        file << "被瞄射线=" << config.被瞄射线 << "\n";

        file << "显示预警=" << config.玩家预警 << "\n";
        file << "绘制预警距离=" << config.绘制预警距离 << "\n";
        file << "预警大小=" << config.玩家预警大小 << "\n";
        file << "显示预警距离=" << config.玩家预警距离 << "\n";

        file << "透视距离=" << config.玩家显示距离 << "\n";
        file << "玩家文本大小=" << config.玩家文本大小 << "\n";
        file << "玩家方框粗细=" << config.玩家方框粗细 << "\n";
        file << "玩家骨骼粗细=" << config.玩家骨骼粗细 << "\n";

        file << "可视颜色=" << config.玩家可视颜色[0] << "," << config.玩家可视颜色[1] << "," << config.玩家可视颜色[2] << "," << config.玩家可视颜色[3] << "\n";
        file << "方框颜色=" << config.玩家方框颜色[0] << "," << config.玩家方框颜色[1] << "," << config.玩家方框颜色[2] << "," << config.玩家方框颜色[3] << "\n";
        file << "射线颜色=" << config.玩家射线颜色[0] << "," << config.玩家射线颜色[1] << "," << config.玩家射线颜色[2] << "," << config.玩家射线颜色[3] << "\n";
        file << "骨骼颜色=" << config.玩家骨骼颜色[0] << "," << config.玩家骨骼颜色[1] << "," << config.玩家骨骼颜色[2] << "," << config.玩家骨骼颜色[3] << "\n";
        file << "头部颜色=" << config.玩家头部颜色[0] << "," << config.玩家头部颜色[1] << "," << config.玩家头部颜色[2] << "," << config.玩家头部颜色[3] << "\n";
        file << "视线颜色=" << config.玩家视线颜色[0] << "," << config.玩家视线颜色[1] << "," << config.玩家视线颜色[2] << "," << config.玩家视线颜色[3] << "\n";
        file << "距离颜色=" << config.玩家距离颜色[0] << "," << config.玩家距离颜色[1] << "," << config.玩家距离颜色[2] << "," << config.玩家距离颜色[3] << "\n";
        file << "名称颜色=" << config.玩家名称颜色[0] << "," << config.玩家名称颜色[1] << "," << config.玩家名称颜色[2] << "," << config.玩家名称颜色[3] << "\n";
        file << "手持颜色=" << config.玩家手持颜色[0] << "," << config.玩家手持颜色[1] << "," << config.玩家手持颜色[2] << "," << config.玩家手持颜色[3] << "\n";
        file << "健康颜色=" << config.玩家健康颜色[0] << "," << config.玩家健康颜色[1] << "," << config.玩家健康颜色[2] << "," << config.玩家健康颜色[3] << "\n";
        file << "被瞄颜色=" << config.被瞄射线颜色[0] << "," << config.被瞄射线颜色[1] << "," << config.被瞄射线颜色[2] << "," << config.被瞄射线颜色[3] << "\n";
        file << "预警颜色=" << config.玩家预警颜色[0] << "," << config.玩家预警颜色[1] << "," << config.玩家预警颜色[2] << "," << config.玩家预警颜色[3] << "\n";

        file << "方框类型=" << config.玩家方框类型 << "\n";
        file << "健康类型=" << config.玩家健康类型 << "\n";
        file << "血条位置=" << config.血条位置 << "\n";
        file << "自定义样式=" << config.自定义样式 << "\n";
        file << "顶部启用合并=" << config.顶部启用合并 << "\n";
        file << "底部启用合并=" << config.底部启用合并 << "\n";
        file << "顶部合并数量=" << config.顶部合并数量 << "\n";
        file << "底部合并数量=" << config.底部合并数量 << "\n";

        //boss绘制
        file << "Boss显示方框=" << config.老大方框 << "\n";
        file << "Boss显示射线=" << config.老大射线 << "\n";
        file << "Boss显示骨骼=" << config.老大骨骼 << "\n";
        file << "Boss显示头部=" << config.老大头部 << "\n";
        file << "Boss显示距离=" << config.老大距离 << "\n";
        file << "Boss显示名称=" << config.老大名称 << "\n";
        file << "Boss显示健康=" << config.老大健康 << "\n";
        file << "Boss显示头甲=" << config.老大头甲 << "\n";

        file << "Boss方框颜色=" << config.老大方框颜色[0] << "," << config.老大方框颜色[1] << "," << config.老大方框颜色[2] << "," << config.老大方框颜色[3] << "\n";
        file << "Boss射线颜色=" << config.老大射线颜色[0] << "," << config.老大射线颜色[1] << "," << config.老大射线颜色[2] << "," << config.老大射线颜色[3] << "\n";
        file << "Boss骨骼颜色=" << config.老大骨骼颜色[0] << "," << config.老大骨骼颜色[1] << "," << config.老大骨骼颜色[2] << "," << config.老大骨骼颜色[3] << "\n";
        file << "Boss头部颜色=" << config.老大头部颜色[0] << "," << config.老大头部颜色[1] << "," << config.老大头部颜色[2] << "," << config.老大头部颜色[3] << "\n";
        file << "Boss距离颜色=" << config.老大距离颜色[0] << "," << config.老大距离颜色[1] << "," << config.老大距离颜色[2] << "," << config.老大距离颜色[3] << "\n";
        file << "Boss名称颜色=" << config.老大名称颜色[0] << "," << config.老大名称颜色[1] << "," << config.老大名称颜色[2] << "," << config.老大名称颜色[3] << "\n";
        file << "Boss健康颜色=" << config.老大健康颜色[0] << "," << config.老大健康颜色[1] << "," << config.老大健康颜色[2] << "," << config.老大健康颜色[3] << "\n";


        file << "Boss透视距离=" << config.老大显示距离 << "\n";
        file << "Boss文本大小=" << config.老大文本大小 << "\n";

        //人机绘制
        file << "AI显示方框=" << config.人机方框 << "\n";
        file << "AI显示射线=" << config.人机射线 << "\n";
        file << "AI显示骨骼=" << config.人机骨骼 << "\n";
        file << "AI显示头部=" << config.人机头部 << "\n";
        file << "AI显示距离=" << config.人机距离 << "\n";
        file << "AI显示名称=" << config.人机名称 << "\n";
        file << "AI显示健康=" << config.人机健康 << "\n";
        file << "AI显示头甲=" << config.人机头甲 << "\n";

        file << "AI方框颜色=" << config.人机方框颜色[0] << "," << config.人机方框颜色[1] << "," << config.人机方框颜色[2] << "," << config.人机方框颜色[3] << "\n";
        file << "AI射线颜色=" << config.人机射线颜色[0] << "," << config.人机射线颜色[1] << "," << config.人机射线颜色[2] << "," << config.人机射线颜色[3] << "\n";
        file << "AI骨骼颜色=" << config.人机骨骼颜色[0] << "," << config.人机骨骼颜色[1] << "," << config.人机骨骼颜色[2] << "," << config.人机骨骼颜色[3] << "\n";
        file << "AI头部颜色=" << config.人机头部颜色[0] << "," << config.人机头部颜色[1] << "," << config.人机头部颜色[2] << "," << config.人机头部颜色[3] << "\n";
        file << "AI距离颜色=" << config.人机距离颜色[0] << "," << config.人机距离颜色[1] << "," << config.人机距离颜色[2] << "," << config.人机距离颜色[3] << "\n";
        file << "AI名称颜色=" << config.人机名称颜色[0] << "," << config.人机名称颜色[1] << "," << config.人机名称颜色[2] << "," << config.人机名称颜色[3] << "\n";
        file << "AI健康颜色=" << config.人机健康颜色[0] << "," << config.人机健康颜色[1] << "," << config.人机健康颜色[2] << "," << config.人机健康颜色[3] << "\n";

        file << "AI透视距离=" << config.人机显示距离 << "\n";
        file << "AI文本大小=" << config.人机文本大小 << "\n";
        file << "AI智能过滤=" << config.人机智能过滤 << "\n";



        file << "物品名称=" << config.物品名称 << "\n";
        file << "物品图片=" << config.物品图片 << "\n";
        file << "物品距离=" << config.物品距离 << "\n";
        file << "物品价值=" << config.物品价值 << "\n";
        file << "一级物品=" << config.一级物品 << "\n";
        file << "二级物品=" << config.二级物品 << "\n";
        file << "三级物品=" << config.三级物品 << "\n";
        file << "四级物品=" << config.四级物品 << "\n";
        file << "五级物品=" << config.五级物品 << "\n";
        file << "六级物品=" << config.六级物品 << "\n";
        file << "物品价格过滤=" << config.物品价格过滤 << "\n";
        file << "物品透视距离=" << config.物品显示距离 << "\n";
        file << "物品文本大小=" << config.物品文本大小 << "\n";
        file << "图片大小=" << config.图片大小比例 << "\n";

        file << "一级物品颜色=" << config.一级物品颜色[0] << "," << config.一级物品颜色[1] << "," << config.一级物品颜色[2] << "," << config.一级物品颜色[3] << "\n";
        file << "二级物品颜色=" << config.二级物品颜色[0] << "," << config.二级物品颜色[1] << "," << config.二级物品颜色[2] << "," << config.二级物品颜色[3] << "\n";
        file << "三级物品颜色=" << config.三级物品颜色[0] << "," << config.三级物品颜色[1] << "," << config.三级物品颜色[2] << "," << config.三级物品颜色[3] << "\n";
        file << "四级物品颜色=" << config.四级物品颜色[0] << "," << config.四级物品颜色[1] << "," << config.四级物品颜色[2] << "," << config.四级物品颜色[3] << "\n";
        file << "五级物品颜色=" << config.五级物品颜色[0] << "," << config.五级物品颜色[1] << "," << config.五级物品颜色[2] << "," << config.五级物品颜色[3] << "\n";
        file << "六级物品颜色=" << config.六级物品颜色[0] << "," << config.六级物品颜色[1] << "," << config.六级物品颜色[2] << "," << config.六级物品颜色[3] << "\n";

        file << "高价值物资表=" << config.高价值物资表 << "\n";
        file << "高价值大小比例=" << config.大小比例 << "\n";
        file << "列表左边=" << config.列表左边 << "\n";
        file << "列表顶边=" << config.列表顶边 << "\n";
        file << "高价值物资表价格过滤=" << config.高价值物资表价格过滤 << "\n";
        file << "高价值物资表数量过滤=" << config.高价值物资表数量过滤 << "\n";

        //尸体
        file << "玩家尸体=" << config.玩家尸体 << "\n";
        file << "AI尸体=" << config.人机尸体 << "\n";
        file << "老大尸体=" << config.老大尸体 << "\n";
        file << "尸体名称=" << config.尸体名称 << "\n";
        file << "尸体距离=" << config.尸体距离 << "\n";
        file << "尸体显示距离=" << config.尸体显示距离 << "\n";
        file << "尸体文本大小=" << config.尸体文本大小 << "\n";

        file << "盒内物品=" << config.盒内物品 << "\n";
        file << "盒内列表式呈现=" << config.盒内列表式呈现 << "\n";
        file << "盒内绘制式呈现=" << config.盒内绘制式呈现 << "\n";
        file << "盒内过滤价格=" << config.盒内过滤价格 << "\n";
        file << "盒内显示距离=" << config.盒内显示距离 << "\n";
        file << "盒内列表大小比例=" << config.盒内列表大小比例 << "\n";
        file << "盒内列表左边=" << config.盒内列表左边 << "\n";
        file << "盒内列表顶边=" << config.盒内列表顶边 << "\n";

        file << "玩家尸体颜色=" << config.玩家尸体颜色[0] << "," << config.玩家尸体颜色[1] << "," << config.玩家尸体颜色[2] << "," << config.玩家尸体颜色[3] << "\n";
        file << "AI尸体颜色=" << config.人机尸体颜色[0] << "," << config.人机尸体颜色[1] << "," << config.人机尸体颜色[2] << "," << config.人机尸体颜色[3] << "\n";
        file << "Boss尸体颜色=" << config.老大尸体颜色[0] << "," << config.老大尸体颜色[1] << "," << config.老大尸体颜色[2] << "," << config.老大尸体颜色[3] << "\n";


        file << "快递箱=" << config.快递箱 << "\n";
        file << "医疗包=" << config.医疗包 << "\n";
        file << "收纳盒=" << config.收纳盒 << "\n";
        file << "电脑机箱=" << config.电脑机箱 << "\n";
        file << "垃圾箱=" << config.垃圾箱 << "\n";
        file << "抽屉柜=" << config.抽屉柜 << "\n";
        file << "一件衣服=" << config.一件衣服 << "\n";
        file << "保险箱=" << config.保险箱 << "\n";
        file << "大武器箱=" << config.大武器箱 << "\n";
        file << "旅行包=" << config.旅行包 << "\n";
        file << "鸟窝=" << config.鸟窝 << "\n";
        file << "弹药箱=" << config.弹药箱 << "\n";
        file << "高级旅行箱=" << config.高级旅行箱 << "\n";
        file << "工具柜=" << config.工具柜 << "\n";
        file << "服务器=" << config.服务器 << "\n";
        file << "手提箱=" << config.手提箱 << "\n";
        file << "医疗物资堆=" << config.医疗物资堆 << "\n";
        file << "航空储物箱=" << config.航空储物箱 << "\n";
        file << "藏匿物=" << config.藏匿物 << "\n";
        file << "野外物资箱=" << config.野外物资箱 << "\n";
        file << "小保险箱=" << config.小保险箱 << "\n";
        file << "登山包=" << config.登山包 << "\n";
        file << "高级储物箱=" << config.高级储物箱 << "\n";

        file << "快递箱颜色=" << config.快递箱颜色[0] << "," << config.快递箱颜色[1] << "," << config.快递箱颜色[2] << "," << config.快递箱颜色[3] << "\n";
        file << "医疗包颜色=" << config.医疗包颜色[0] << "," << config.医疗包颜色[1] << "," << config.医疗包颜色[2] << "," << config.医疗包颜色[3] << "\n";
        file << "收纳盒颜色=" << config.收纳盒颜色[0] << "," << config.收纳盒颜色[1] << "," << config.收纳盒颜色[2] << "," << config.收纳盒颜色[3] << "\n";
        file << "电脑机箱颜色=" << config.电脑机箱颜色[0] << "," << config.电脑机箱颜色[1] << "," << config.电脑机箱颜色[2] << "," << config.电脑机箱颜色[3] << "\n";
        file << "垃圾箱颜色=" << config.垃圾箱颜色[0] << "," << config.垃圾箱颜色[1] << "," << config.垃圾箱颜色[2] << "," << config.垃圾箱颜色[3] << "\n";
        file << "抽屉柜颜色=" << config.抽屉柜颜色[0] << "," << config.抽屉柜颜色[1] << "," << config.抽屉柜颜色[2] << "," << config.抽屉柜颜色[3] << "\n";
        file << "一件衣服颜色=" << config.一件衣服颜色[0] << "," << config.一件衣服颜色[1] << "," << config.一件衣服颜色[2] << "," << config.一件衣服颜色[3] << "\n";
        file << "保险箱颜色=" << config.保险箱颜色[0] << "," << config.保险箱颜色[1] << "," << config.保险箱颜色[2] << "," << config.保险箱颜色[3] << "\n";
        file << "大武器箱颜色=" << config.大武器箱颜色[0] << "," << config.大武器箱颜色[1] << "," << config.大武器箱颜色[2] << "," << config.大武器箱颜色[3] << "\n";
        file << "旅行包颜色=" << config.旅行包颜色[0] << "," << config.旅行包颜色[1] << "," << config.旅行包颜色[2] << "," << config.旅行包颜色[3] << "\n";
        file << "鸟窝颜色=" << config.鸟窝颜色[0] << "," << config.鸟窝颜色[1] << "," << config.鸟窝颜色[2] << "," << config.鸟窝颜色[3] << "\n";
        file << "弹药箱颜色=" << config.弹药箱颜色[0] << "," << config.弹药箱颜色[1] << ", " << config.弹药箱颜色[2] << ", " << config.弹药箱颜色[3] << "\n";
        file << "高级旅行箱颜色=" << config.高级旅行箱颜色[0] << "," << config.高级旅行箱颜色[1] << "," << config.高级旅行箱颜色[2] << "," << config.高级旅行箱颜色[3] << "\n";
        file << "工具柜颜色=" << config.工具柜颜色[0] << "," << config.工具柜颜色[1] << "," << config.工具柜颜色[2] << "," << config.工具柜颜色[3] << "\n";
        file << "服务器颜色=" << config.服务器颜色[0] << "," << config.服务器颜色[1] << "," << config.服务器颜色[2] << "," << config.服务器颜色[3] << "\n";
        file << "手提箱颜色=" << config.手提箱颜色[0] << "," << config.手提箱颜色[1] << "," << config.手提箱颜色[2] << "," << config.手提箱颜色[3] << "\n";
        file << "医疗物资堆颜色=" << config.医疗物资堆颜色[0] << "," << config.医疗物资堆颜色[1] << "," << config.医疗物资堆颜色[2] << "," << config.医疗物资堆颜色[3] << "\n";
        file << "航空储物箱颜色=" << config.航空储物箱颜色[0] << "," << config.航空储物箱颜色[1] << "," << config.航空储物箱颜色[2] << "," << config.航空储物箱颜色[3] << "\n";
        file << "藏匿物颜色=" << config.藏匿物颜色[0] << "," << config.藏匿物颜色[1] << "," << config.藏匿物颜色[2] << "," << config.藏匿物颜色[3] << "\n";
        file << "野外物资箱颜色=" << config.野外物资箱颜色[0] << "," << config.野外物资箱颜色[1] << "," << config.野外物资箱颜色[2] << "," << config.野外物资箱颜色[3] << "\n";
        file << "小保险箱颜色=" << config.小保险箱颜色[0] << "," << config.小保险箱颜色[1] << "," << config.小保险箱颜色[2] << "," << config.小保险箱颜色[3] << "\n";
        file << "登山包颜色=" << config.登山包颜色[0] << "," << config.登山包颜色[1] << "," << config.登山包颜色[2] << "," << config.登山包颜色[3] << "\n";
        file << "高级储物箱颜色=" << config.高级储物箱颜色[0] << "," << config.高级储物箱颜色[1] << "," << config.高级储物箱颜色[2] << "," << config.高级储物箱颜色[3] << "\n";


        file << "容器全选=" << config.容器全选 << "\n";

        file << "容器图片=" << config.容器图片 << "\n";
        file << "容器名称=" << config.容器名称 << "\n";
        file << "容器距离=" << config.容器距离 << "\n";
        file << "容器忽略开启=" << config.容器忽略开启 << "\n";
        file << "容器内物品=" << config.容器内物品 << "\n";
        file << "容器内列表式呈现=" << config.容器内列表式呈现 << "\n";
        file << "容器内绘制式呈现=" << config.容器内绘制式呈现 << "\n";
        file << "容器内价格过滤=" << config.容器内价格过滤 << "\n";
        file << "容器内显示距离=" << config.容器内显示距离 << "\n";
        file << "容器显示距离=" << config.容器显示距离 << "\n";
        file << "容器文本大小=" << config.容器文本大小 << "\n";
        file << "容器内列表大小比例=" << config.容器内列表大小比例 << "\n";
        file << "容器内列表左边=" << config.容器内列表左边 << "\n";
        file << "容器内列表顶边=" << config.容器内列表顶边 << "\n";

        file << "已开容器颜色=" << config.已开容器颜色[0] << "," << config.已开容器颜色[1] << "," << config.已开容器颜色[2] << "," << config.已开容器颜色[3] << "\n";

        file << "雷达显示=" << config.绘制雷达 << "\n";
        file << "绘制人机雷达=" << config.绘制人机雷达 << "\n";
        file << "雷达左边=" << config.雷达左边 << "\n";
        file << "雷达顶边=" << config.雷达顶边 << "\n";

        file << "绘制大地图雷达=" << config.绘制大地图雷达 << "\n";
        file << "绘制大地图AI雷达=" << config.绘制大地图人机雷达 << "\n";
        file << "绘制大地图Boss雷达=" << config.绘制大地图老大雷达 << "\n";
        file << "大地图雷达屏蔽绘制=" << config.大地图雷达屏蔽绘制 << "\n";
        file << "显示自己=" << config.显示自己 << "\n";
        file << "大地图显示迷雾玩家=" << config.大地图显示迷雾玩家 << "\n";
        file << "大地图雷达字体大小=" << config.大地图雷达字体大小 << "\n";
        file << "大地图雷达圆点大小=" << config.大地图雷达圆点大小 << "\n";


        file << "密码显示=" << config.密码显示 << "\n";
        file << "撤离点显示=" << config.撤离点显示 << "\n";
        file << "拉闸点显示=" << config.拉闸点显示 << "\n";
        file << "显示准星=" << config.显示准星 << "\n";



        file << "密码锁颜色=" << config.密码锁颜色[0] << "," << config.密码锁颜色[1] << "," << config.密码锁颜色[2] << "," << config.密码锁颜色[3] << "\n";
        file << "撤离点颜色=" << config.撤离点颜色[0] << "," << config.撤离点颜色[1] << "," << config.撤离点颜色[2] << "," << config.撤离点颜色[3] << "\n";
        file << "拉闸点颜色=" << config.拉闸点颜色[0] << "," << config.拉闸点颜色[1] << "," << config.拉闸点颜色[2] << "," << config.拉闸点颜色[3] << "\n";

        file << "屏蔽距离=" << config.屏蔽距离 << "\n";
        file << "屏蔽队伍=" << config.屏蔽队伍 << "\n";
        file << "屏蔽英雄=" << config.屏蔽英雄 << "\n";
        file << "屏蔽名称=" << config.屏蔽名称 << "\n";
        file << "屏蔽头甲=" << config.屏蔽头甲 << "\n";
        file << "屏蔽手持=" << config.屏蔽手持 << "\n";
        file << "屏蔽人机=" << config.屏蔽人机 << "\n";
        file << "屏蔽BOSS=" << config.屏蔽老大 << "\n";
        file << "屏蔽高价值物资表=" << config.屏蔽高价值物资表 << "\n";

        file << "完整信息距离=" << config.完整信息距离 << "\n";


        file << "IP=" << config.IP << "\n";
        file << "Port=" << config.Port << "\n";
        file << "UUID=" << config.UUID << "\n";
        file << "波特率=" << config.波特率 << "\n";
        file << "自动连接Net=" << config.自动连接Net << "\n";
        file << "自动连接bpro=" << config.自动连接bpro << "\n";
        file << "Bpro延迟=" << config.Bpro延迟 << "\n";



        file << "在线模型=" << config.在线模型 << "\n";
        file << "离线模型=" << config.离线模型 << "\n";
        file << "离线模型自动加载=" << config.离线模型自动加载 << "\n";
        file << "离线模型手动加载=" << config.离线模型手动加载 << "\n";


        file << "模拟压枪=" << config.模拟压枪 << "\n";
        file << "调试计时=" << config.调试计时 << "\n";


        file << "菜单按键=" << config.菜单按键 << "\n";
        file << "退出按键=" << config.退出按键 << "\n";
        file << "战斗按键=" << config.战斗按键 << "\n";

        file << "国际服=" << config.国际服 << "\n";
        file << "台服=" << config.台服 << "\n";


        file << "融合器=" << config.融合器模式 << "\n";
        file << "垂直同步=" << config.垂直同步 << "\n";
        file << "信息显示左边=" << config.信息显示左边 << "\n";
        file << "信息显示顶边=" << config.信息显示顶边 << "\n";
        file << "信息字体大小=" << config.信息字体大小 << "\n";

        file << "字体描边粗细=" << config.字体描边粗细 << "\n";
        file << "字体描边颜色=" << config.字体描边颜色[0] << "," << config.字体描边颜色[1] << "," << config.字体描边颜色[2] << "," << config.字体描边颜色[3] << "\n";
        file << "自定义字体=" << config.自定义字体 << "\n";
        file << "字体序号=" << config.字体序号 << "\n";


        file << "雷达传输延迟=" << config.雷达传输延迟 << "\n";
        file << "网页雷达IP=" << config.网页雷达IP << "\n";
        file << "网页雷达端口=" << config.网页雷达端口 << "\n";

        file << "白色主题=" << config.白色主题 << "\n";



        file.close();
    }
}

void parseColor(const std::string& colorStr, float color[4]) {
    std::stringstream ss(colorStr);
    char comma;
    ss >> color[0] >> comma >> color[1] >> comma >> color[2] >> comma >> color[3]; // 解析并存储为 float
}



void LoadSelectedConfig(菜单开关& config, const std::string& selectedFile) {
    std::ifstream file(selectedFile);
    std::string line;

    if (!file.is_open()) {
        std::cerr << "无法打开文件: " << selectedFile << std::endl;
        return; // 退出函数
    }

    while (getline(file, line)) {
        if (line.empty() || line[0] == '#') continue; // 跳过空行和注释行

        size_t pos = line.find('='); // 查找 '=' 的位置
        if (pos == std::string::npos) {
            std::cerr << "行格式错误: " << line << std::endl; // 输出格式错误的行
            continue; // 跳过格式错误的行
        }

        std::string key = line.substr(0, pos); // 提取键
        std::string valueStr = line.substr(pos + 1); // 提取值字符串
        // 根据键设置相应的值


        if (key == "显示方框") config.玩家方框 = std::stoi(valueStr);
        if (key == "显示射线") config.玩家射线 = std::stoi(valueStr);
        if (key == "显示骨骼") config.玩家骨骼 = std::stoi(valueStr);
        if (key == "显示头部") config.玩家头部 = std::stoi(valueStr);
        if (key == "显示视线") config.玩家视线 = std::stoi(valueStr);
        if (key == "显示距离") config.玩家距离 = std::stoi(valueStr);
        if (key == "显示名称") config.玩家名称 = std::stoi(valueStr);
        if (key == "显示团队") config.玩家团队 = std::stoi(valueStr);
        if (key == "显示英雄") config.玩家英雄 = std::stoi(valueStr);
        if (key == "显示头甲") config.玩家头甲 = std::stoi(valueStr);
        if (key == "头甲耐久") config.玩家头甲耐久 = std::stoi(valueStr);
        if (key == "显示手持") config.玩家手持 = std::stoi(valueStr);
        if (key == "显示健康") config.玩家健康 = std::stoi(valueStr);
        if (key == "被瞄射线") config.被瞄射线 = std::stoi(valueStr);

        if (key == "显示预警") config.玩家预警 = std::stoi(valueStr);
        if (key == "绘制预警距离") config.绘制预警距离 = std::stoi(valueStr);
        if (key == "预警大小") config.玩家预警大小 = std::stoi(valueStr);
        if (key == "显示预警距离") config.玩家预警距离 = std::stoi(valueStr);

        if (key == "透视距离") config.玩家显示距离 = std::stoi(valueStr);
        if (key == "玩家文本大小") config.玩家文本大小 = std::stoi(valueStr);
        if (key == "玩家方框粗细") config.玩家方框粗细 = std::stoi(valueStr);
        if (key == "玩家骨骼粗细") config.玩家骨骼粗细 = std::stoi(valueStr);

        if (key == "可视颜色") parseColor(valueStr, config.玩家可视颜色);
        if (key == "方框颜色") parseColor(valueStr, config.玩家方框颜色);
        if (key == "射线颜色") parseColor(valueStr, config.玩家射线颜色);
        if (key == "骨骼颜色") parseColor(valueStr, config.玩家骨骼颜色);
        if (key == "头部颜色") parseColor(valueStr, config.玩家头部颜色);
        if (key == "视线颜色") parseColor(valueStr, config.玩家视线颜色);
        if (key == "距离颜色") parseColor(valueStr, config.玩家距离颜色);
        if (key == "名称颜色") parseColor(valueStr, config.玩家名称颜色);
        if (key == "手持颜色") parseColor(valueStr, config.玩家手持颜色);
        if (key == "健康颜色") parseColor(valueStr, config.玩家健康颜色);
        if (key == "被瞄颜色") parseColor(valueStr, config.被瞄射线颜色);
        if (key == "预警颜色") parseColor(valueStr, config.玩家预警颜色);

        if (key == "方框类型") config.玩家方框类型 = std::stoi(valueStr);
        if (key == "健康类型") config.玩家健康类型 = std::stoi(valueStr);
        if (key == "血条位置") config.血条位置 = std::stoi(valueStr);

        if (key == "自定义样式") config.自定义样式 = std::stoi(valueStr);
        if (key == "顶部启用合并") config.顶部启用合并 = std::stoi(valueStr);
        if (key == "底部启用合并") config.底部启用合并 = std::stoi(valueStr);
        if (key == "顶部合并数量") config.顶部合并数量 = std::stoi(valueStr);
        if (key == "底部合并数量") config.底部合并数量 = std::stoi(valueStr);



        //boss绘制
        if (key == "Boss显示方框") config.老大方框 = std::stoi(valueStr);
        if (key == "Boss显示射线") config.老大射线 = std::stoi(valueStr);
        if (key == "Boss显示骨骼") config.老大骨骼 = std::stoi(valueStr);
        if (key == "Boss显示头部") config.老大头部 = std::stoi(valueStr);
        if (key == "Boss显示距离") config.老大距离 = std::stoi(valueStr);
        if (key == "Boss显示名称") config.老大名称 = std::stoi(valueStr);
        if (key == "Boss显示健康") config.老大健康 = std::stoi(valueStr);
        if (key == "Boss显示头甲") config.老大头甲 = std::stoi(valueStr);

        if (key == "Boss方框颜色") parseColor(valueStr, config.老大方框颜色);
        if (key == "Boss射线颜色") parseColor(valueStr, config.老大射线颜色);
        if (key == "Boss骨骼颜色") parseColor(valueStr, config.老大骨骼颜色);
        if (key == "Boss头部颜色") parseColor(valueStr, config.老大头部颜色);
        if (key == "Boss距离颜色") parseColor(valueStr, config.老大距离颜色);
        if (key == "Boss名称颜色") parseColor(valueStr, config.老大名称颜色);
        if (key == "Boss健康颜色") parseColor(valueStr, config.老大健康颜色);


        if (key == "Boss透视距离") config.老大显示距离 = std::stoi(valueStr);
        if (key == "Boss文本大小") config.老大文本大小 = std::stoi(valueStr);

        //人机绘制
        if (key == "AI显示方框") config.人机方框 = std::stoi(valueStr);
        if (key == "AI显示射线") config.人机射线 = std::stoi(valueStr);
        if (key == "AI显示骨骼") config.人机骨骼 = std::stoi(valueStr);
        if (key == "AI显示头部") config.人机头部 = std::stoi(valueStr);
        if (key == "AI显示距离") config.人机距离 = std::stoi(valueStr);
        if (key == "AI显示名称") config.人机名称 = std::stoi(valueStr);
        if (key == "AI显示健康") config.人机健康 = std::stoi(valueStr);
        if (key == "AI显示头甲") config.人机头甲 = std::stoi(valueStr);

        if (key == "AI方框颜色") parseColor(valueStr, config.人机方框颜色);
        if (key == "AI射线颜色") parseColor(valueStr, config.人机射线颜色);
        if (key == "AI骨骼颜色") parseColor(valueStr, config.人机骨骼颜色);
        if (key == "AI头部颜色") parseColor(valueStr, config.人机头部颜色);
        if (key == "AI距离颜色") parseColor(valueStr, config.人机距离颜色);
        if (key == "AI名称颜色") parseColor(valueStr, config.人机名称颜色);
        if (key == "AI健康颜色") parseColor(valueStr, config.人机健康颜色);

        if (key == "AI透视距离") config.人机显示距离 = std::stoi(valueStr);
        if (key == "AI文本大小") config.人机文本大小 = std::stoi(valueStr);
        if (key == "AI智能过滤") config.人机智能过滤 = std::stoi(valueStr);


        if (key == "物品名称") config.物品名称 = std::stoi(valueStr);
        if (key == "物品图片") config.物品图片 = std::stoi(valueStr);
        if (key == "物品距离") config.物品距离 = std::stoi(valueStr);
        if (key == "物品价值") config.物品价值 = std::stoi(valueStr);
        if (key == "一级物品") config.一级物品 = std::stoi(valueStr);
        if (key == "二级物品") config.二级物品 = std::stoi(valueStr);
        if (key == "三级物品") config.三级物品 = std::stoi(valueStr);
        if (key == "四级物品") config.四级物品 = std::stoi(valueStr);
        if (key == "五级物品") config.五级物品 = std::stoi(valueStr);
        if (key == "六级物品") config.六级物品 = std::stoi(valueStr);
        if (key == "物品价格过滤") config.物品价格过滤 = std::stoi(valueStr);
        if (key == "物品透视距离") config.物品显示距离 = std::stoi(valueStr);
        if (key == "物品文本大小") config.物品文本大小 = std::stoi(valueStr);
        if (key == "图片大小") {
            std::istringstream iss(valueStr);
            iss.imbue(std::locale("C"));  // 强制使用 C 语言本地化（小数点用 .）
            float floatValue;
            iss >> floatValue;
            config.图片大小比例 = floatValue;
        }

        if (key == "一级物品颜色") parseColor(valueStr, config.一级物品颜色);
        if (key == "二级物品颜色") parseColor(valueStr, config.二级物品颜色);
        if (key == "三级物品颜色") parseColor(valueStr, config.三级物品颜色);
        if (key == "四级物品颜色") parseColor(valueStr, config.四级物品颜色);
        if (key == "五级物品颜色") parseColor(valueStr, config.五级物品颜色);
        if (key == "六级物品颜色") parseColor(valueStr, config.六级物品颜色);

        if (key == "高价值物资表") config.高价值物资表 = std::stoi(valueStr);

        if (key == "高价值大小比例") {
            std::istringstream iss(valueStr);
            iss.imbue(std::locale("C"));  // 强制使用 C 语言本地化（小数点用 .）
            float floatValue;
            iss >> floatValue;
            config.大小比例 = floatValue;
        }
        if (key == "列表左边") config.列表左边 = std::stoi(valueStr);
        if (key == "列表顶边") config.列表顶边 = std::stoi(valueStr);
        if (key == "高价值物资表价格过滤") config.高价值物资表价格过滤 = std::stoi(valueStr);
        if (key == "高价值物资表数量过滤") config.高价值物资表数量过滤 = std::stoi(valueStr);



        //尸体
        if (key == "玩家尸体")  config.玩家尸体 = std::stoi(valueStr);
        if (key == "AI尸体")  config.人机尸体 = std::stoi(valueStr);
        if (key == "老大尸体")  config.老大尸体 = std::stoi(valueStr);
        if (key == "尸体名称")  config.尸体名称 = std::stoi(valueStr);
        if (key == "尸体距离")  config.尸体距离 = std::stoi(valueStr);
        if (key == "尸体显示距离")  config.尸体显示距离 = std::stoi(valueStr);
        if (key == "尸体文本大小")  config.尸体文本大小 = std::stoi(valueStr);

        if (key == "盒内物品")  config.盒内物品 = std::stoi(valueStr);
        if (key == "盒内列表式呈现")  config.盒内列表式呈现 = std::stoi(valueStr);
        if (key == "盒内绘制式呈现")  config.盒内绘制式呈现 = std::stoi(valueStr);
        if (key == "盒内过滤价格")  config.盒内过滤价格 = std::stoi(valueStr);
        if (key == "盒内显示距离")  config.盒内显示距离 = std::stoi(valueStr);
        if (key == "盒内列表大小比例") {
            std::istringstream iss(valueStr);
            iss.imbue(std::locale("C"));  // 强制使用 C 语言本地化（小数点用 .）
            float floatValue;
            iss >> floatValue;
            config.盒内列表大小比例 = floatValue;
        }
        if (key == "盒内列表左边")  config.盒内列表左边 = std::stoi(valueStr);
        if (key == "盒内列表顶边")  config.盒内列表顶边 = std::stoi(valueStr);


        if (key == "玩家尸体颜色") parseColor(valueStr, config.玩家尸体颜色);
        if (key == "AI尸体颜色") parseColor(valueStr, config.人机尸体颜色);
        if (key == "Boss尸体颜色") parseColor(valueStr, config.老大尸体颜色);


        if (key == "快递箱") config.快递箱 = std::stoi(valueStr);
        if (key == "医疗包") config.医疗包 = std::stoi(valueStr);
        if (key == "收纳盒") config.收纳盒 = std::stoi(valueStr);
        if (key == "电脑机箱") config.电脑机箱 = std::stoi(valueStr);
        if (key == "垃圾箱") config.垃圾箱 = std::stoi(valueStr);
        if (key == "抽屉柜") config.抽屉柜 = std::stoi(valueStr);
        if (key == "一件衣服") config.一件衣服 = std::stoi(valueStr);
        if (key == "保险箱") config.保险箱 = std::stoi(valueStr);
        if (key == "大武器箱") config.大武器箱 = std::stoi(valueStr);
        if (key == "旅行包") config.旅行包 = std::stoi(valueStr);
        if (key == "鸟窝") config.鸟窝 = std::stoi(valueStr);
        if (key == "弹药箱") config.弹药箱 = std::stoi(valueStr);
        if (key == "高级旅行箱") config.高级旅行箱 = std::stoi(valueStr);
        if (key == "工具柜") config.工具柜 = std::stoi(valueStr);
        if (key == "服务器") config.服务器 = std::stoi(valueStr);
        if (key == "手提箱") config.手提箱 = std::stoi(valueStr);
        if (key == "医疗物资堆") config.医疗物资堆 = std::stoi(valueStr);
        if (key == "航空储物箱") config.航空储物箱 = std::stoi(valueStr);
        if (key == "藏匿物") config.藏匿物 = std::stoi(valueStr);
        if (key == "野外物资箱") config.野外物资箱 = std::stoi(valueStr);
        if (key == "小保险箱") config.小保险箱 = std::stoi(valueStr);
        if (key == "登山包") config.登山包 = std::stoi(valueStr);
        if (key == "高级储物箱") config.高级储物箱 = std::stoi(valueStr);

        if (key == "快递箱颜色") parseColor(valueStr, config.快递箱颜色);
        if (key == "医疗包颜色") parseColor(valueStr, config.医疗包颜色);
        if (key == "收纳盒颜色") parseColor(valueStr, config.收纳盒颜色);
        if (key == "电脑机箱颜色") parseColor(valueStr, config.电脑机箱颜色);
        if (key == "垃圾箱颜色") parseColor(valueStr, config.垃圾箱颜色);
        if (key == "抽屉柜颜色") parseColor(valueStr, config.抽屉柜颜色);
        if (key == "一件衣服颜色") parseColor(valueStr, config.一件衣服颜色);
        if (key == "保险箱颜色") parseColor(valueStr, config.保险箱颜色);
        if (key == "大武器箱颜色") parseColor(valueStr, config.大武器箱颜色);
        if (key == "旅行包颜色") parseColor(valueStr, config.旅行包颜色);
        if (key == "鸟窝颜色") parseColor(valueStr, config.鸟窝颜色);
        if (key == "弹药箱颜色") parseColor(valueStr, config.弹药箱颜色);
        if (key == "高级旅行箱颜色") parseColor(valueStr, config.高级旅行箱颜色);
        if (key == "工具柜颜色") parseColor(valueStr, config.工具柜颜色);
        if (key == "服务器颜色") parseColor(valueStr, config.服务器颜色);
        if (key == "手提箱颜色") parseColor(valueStr, config.手提箱颜色);
        if (key == "医疗物资堆颜色") parseColor(valueStr, config.医疗物资堆颜色);
        if (key == "航空储物箱颜色") parseColor(valueStr, config.航空储物箱颜色);
        if (key == "藏匿物颜色") parseColor(valueStr, config.藏匿物颜色);
        if (key == "野外物资箱颜色") parseColor(valueStr, config.野外物资箱颜色);
        if (key == "小保险箱颜色") parseColor(valueStr, config.小保险箱颜色);
        if (key == "登山包颜色") parseColor(valueStr, config.登山包颜色);
        if (key == "高级储物箱颜色") parseColor(valueStr, config.高级储物箱颜色);

        if (key == "容器全选") config.容器全选 = std::stoi(valueStr);

        if (key == "容器图片") config.容器图片 = std::stoi(valueStr);
        if (key == "容器名称") config.容器名称 = std::stoi(valueStr);
        if (key == "容器距离") config.容器距离 = std::stoi(valueStr);
        if (key == "容器忽略开启") config.容器忽略开启 = std::stoi(valueStr);
        if (key == "容器内物品") config.容器内物品 = std::stoi(valueStr);

        if (key == "容器内列表式呈现") config.容器内列表式呈现 = std::stoi(valueStr);
        if (key == "容器内绘制式呈现") config.容器内绘制式呈现 = std::stoi(valueStr);
        if (key == "容器内价格过滤") config.容器内价格过滤 = std::stoi(valueStr);
        if (key == "容器内显示距离")  config.容器内显示距离 = std::stoi(valueStr);
        if (key == "容器显示距离")  config.容器显示距离 = std::stoi(valueStr);
        if (key == "容器文本大小")  config.容器文本大小 = std::stoi(valueStr);
        if (key == "容器内列表大小比例") {
            std::istringstream iss(valueStr);
            iss.imbue(std::locale("C"));  // 强制使用 C 语言本地化（小数点用 .）
            float floatValue;
            iss >> floatValue;
            config.容器内列表大小比例 = floatValue;
        }
        if (key == "容器内列表左边")  config.容器内列表左边 = std::stoi(valueStr);
        if (key == "容器内列表顶边")  config.容器内列表顶边 = std::stoi(valueStr);

        if (key == "已开容器颜色") parseColor(valueStr, config.已开容器颜色);


        if (key == "雷达显示") config.绘制雷达 = std::stoi(valueStr);
        if (key == "绘制人机雷达") config.绘制人机雷达 = std::stoi(valueStr);
        if (key == "雷达左边") config.雷达左边 = std::stoi(valueStr);
        if (key == "雷达顶边") config.雷达顶边 = std::stoi(valueStr);

        if (key == "绘制大地图雷达") config.绘制大地图雷达 = std::stoi(valueStr);
        if (key == "绘制大地图AI雷达") config.绘制大地图人机雷达 = std::stoi(valueStr);
        if (key == "绘制大地图Boss雷达") config.绘制大地图老大雷达 = std::stoi(valueStr);
        if (key == "大地图雷达屏蔽绘制") config.大地图雷达屏蔽绘制 = std::stoi(valueStr);
        if (key == "显示自己") config.显示自己 = std::stoi(valueStr);
        if (key == "大地图显示迷雾玩家") config.大地图显示迷雾玩家 = std::stoi(valueStr);
        if (key == "大地图雷达字体大小") config.大地图雷达字体大小 = std::stoi(valueStr);
        if (key == "大地图雷达圆点大小") config.大地图雷达圆点大小 = std::stoi(valueStr);


        if (key == "密码显示") config.密码显示 = std::stoi(valueStr);
        if (key == "撤离点显示") config.撤离点显示 = std::stoi(valueStr);
        if (key == "拉闸点显示") config.拉闸点显示 = std::stoi(valueStr);
        if (key == "显示准星") config.显示准星 = std::stoi(valueStr);

        if (key == "密码锁颜色") parseColor(valueStr, config.密码锁颜色);
        if (key == "撤离点颜色") parseColor(valueStr, config.撤离点颜色);
        if (key == "拉闸点颜色") parseColor(valueStr, config.拉闸点颜色);

        if (key == "屏蔽距离") config.屏蔽距离 = std::stoi(valueStr);
        if (key == "屏蔽队伍") config.屏蔽队伍 = std::stoi(valueStr);
        if (key == "屏蔽英雄") config.屏蔽英雄 = std::stoi(valueStr);
        if (key == "屏蔽名称") config.屏蔽名称 = std::stoi(valueStr);
        if (key == "屏蔽头甲") config.屏蔽头甲 = std::stoi(valueStr);
        if (key == "屏蔽手持") config.屏蔽手持 = std::stoi(valueStr);
        if (key == "屏蔽人机") config.屏蔽人机 = std::stoi(valueStr);
        if (key == "屏蔽BOSS") config.屏蔽老大 = std::stoi(valueStr);
        if (key == "屏蔽高价值物资表") config.屏蔽高价值物资表 = std::stoi(valueStr);


        if (key == "完整信息距离") config.完整信息距离 = std::stoi(valueStr);



        if (key == "IP") strncpy(config.IP, valueStr.c_str(), sizeof(config.IP) - 1);
        if (key == "Port") strncpy(config.Port, valueStr.c_str(), sizeof(config.Port) - 1);
        if (key == "UUID") strncpy(config.UUID, valueStr.c_str(), sizeof(config.UUID) - 1);
        if (key == "波特率") strncpy(config.波特率, valueStr.c_str(), sizeof(config.波特率) - 1);


        if (key == "自动连接Net") config.自动连接Net = std::stoi(valueStr);
        if (key == "自动连接bpro") config.自动连接bpro = std::stoi(valueStr);
        if (key == "Bpro延迟") config.Bpro延迟 = std::stoi(valueStr);


        if (key == "在线模型") config.在线模型 = std::stoi(valueStr);
        if (key == "离线模型") config.离线模型 = std::stoi(valueStr);
        if (key == "离线模型自动加载") config.离线模型自动加载 = std::stoi(valueStr);
        if (key == "离线模型手动加载") config.离线模型手动加载 = std::stoi(valueStr);


        if (key == "模拟压枪") config.模拟压枪 = std::stoi(valueStr);
        if (key == "调试计时") config.调试计时 = std::stoi(valueStr);


        if (key == "菜单按键") config.菜单按键 = std::stoi(valueStr);
        if (key == "退出按键") config.退出按键 = std::stoi(valueStr);
        if (key == "战斗按键") config.战斗按键 = std::stoi(valueStr);

        if (key == "国际服") config.国际服 = std::stoi(valueStr);
        if (key == "台服") config.台服 = std::stoi(valueStr);

        if (key == "融合器") config.融合器模式 = std::stoi(valueStr);
        if (key == "垂直同步") config.垂直同步 = std::stoi(valueStr);

        if (key == "信息显示左边") config.信息显示左边 = std::stoi(valueStr);
        if (key == "信息显示顶边") config.信息显示顶边 = std::stoi(valueStr);
        if (key == "信息字体大小") config.信息字体大小 = std::stoi(valueStr);

        if (key == "字体描边粗细") config.字体描边粗细 = std::stoi(valueStr);
        if (key == "字体描边颜色") parseColor(valueStr, config.字体描边颜色);
        if (key == "自定义字体") config.自定义字体 = std::stoi(valueStr);
        if (key == "字体序号") config.字体序号 = std::stoi(valueStr);

        if (key == "雷达传输延迟") config.雷达传输延迟 = std::stoi(valueStr);
        if (key == "网页雷达IP") strncpy(config.网页雷达IP, valueStr.c_str(), sizeof(config.网页雷达IP) - 1);
        if (key == "网页雷达端口") strncpy(config.网页雷达端口, valueStr.c_str(), sizeof(config.网页雷达端口) - 1);

        if (key == "白色主题") config.白色主题 = std::stoi(valueStr);
    }

    file.close();
}

void 监控热键(菜单开关& 开关) {
    static bool isKeyPressed = false;  // 记录按键是否已经被按下
    static bool isKeyEnd = false;  // 记录按键是否已经被按下
    static bool isKeyMode = false;  // 记录按键是否已经被按下

    static bool isTildeKeyPressed = false;  // 记录 Tilde (`~) 键是否已经被按下
    static bool 切换 = false;
    static bool 扳机切换 = false;

    // 检查HOME键当前是否被按下
    if (key.IsKeyDown(开关.菜单按键)) {
        if (!isKeyPressed) {  // 如果之前未被按下
            isKeyPressed = true;  // 标记为已按下
            开关.显示菜单 = !开关.显示菜单;  // 切换菜单显示状态
        }
    }
    else {
        if (isKeyPressed) {  // 如果之前已经被按下
            isKeyPressed = false;  // 标记为未按下
        }
    }

    // 检查HOME键当前是否被按下
    if (key.IsKeyDown(开关.退出按键)) {
        if (!isKeyEnd) {  // 如果之前未被按下
            isKeyEnd = true;  // 标记为已按下
            TerminateProcess(GetCurrentProcess(), 0);  // 强制终止当前进程
        }
    }
    else {
        if (isKeyEnd) {  // 如果之前已经被按下
            isKeyEnd = false;  // 标记为未按下
        }
    }

    if (key.IsKeyDown(开关.战斗按键)) {
        if (!isTildeKeyPressed) {  // 如果之前未被按下
            isTildeKeyPressed = true;  // 标记为已按下
            开关.战斗模式 = !开关.战斗模式;  // 切换菜单显示状态
        }
    }
    else {
        if (isTildeKeyPressed) {  // 如果之前已经被按下
            isTildeKeyPressed = false;  // 标记为未按下
        }
    }

    int hotkeyWeaponType = 0;
    { std::shared_lock<std::shared_mutex> _pl(PlayerLock); hotkeyWeaponType = GData::LPlayere.WeaponType; }
    if (武器[hotkeyWeaponType].命中框逻辑 == 2 && hotkeyWeaponType != 8)
    {
        if (key.IsKeyDown(武器[hotkeyWeaponType].切换部位按键)) {
            if (!切换) {  // 如果之前未被按下
                切换 = true;  // 标记为已按下
                武器[hotkeyWeaponType].自瞄部位 += 1;  // 切换菜单显示状态
                if (武器[hotkeyWeaponType].自瞄部位 > 3)
                {
                    武器[hotkeyWeaponType].自瞄部位 = 0;
                }
            }
        }
        else {
            if (切换) {  // 如果之前已经被按下
                切换 = false;  // 标记为未按下
            }
        }
    }

    if (武器[hotkeyWeaponType].扳机命中框逻辑 == 2 && hotkeyWeaponType != 8)
    {
        if (key.IsKeyDown(武器[hotkeyWeaponType].扳机切换部位按键)) {
            if (!扳机切换) {  // 如果之前未被按下
                扳机切换 = true;  // 标记为已按下
                武器[hotkeyWeaponType].扳机部位 += 1;  // 切换菜单显示状态
                if (武器[hotkeyWeaponType].扳机部位 > 3)
                {
                    武器[hotkeyWeaponType].扳机部位 = 0;
                }
            }
        }
        else {
            if (扳机切换) {  // 如果之前已经被按下
                扳机切换 = false;  // 标记为未按下
            }
        }
    }
}

std::vector<std::string> listFontFiles(const std::filesystem::path& directory) {
    std::vector<std::string> fontFiles;

    // 遍历指定目录
    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        // 只处理文件
        if (std::filesystem::is_regular_file(entry.status())) {
            const auto& filePath = entry.path();
            // 获取文件的扩展名
            std::string extension = filePath.extension().string();

            // 如果是字体文件（.ttf 或 .otf）
            if (extension == ".ttf" || extension == ".otf") {
                // 只保存文件名（不带路径）
                fontFiles.push_back(filePath.filename().string());
            }
        }
    }


    return fontFiles;
}

void 初始化图片() {
    D3DX11_IMAGE_LOAD_INFO info;
    ID3DX11ThreadPump* pump{ nullptr };

    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010001001, sizeof(A11010001001), &info, pump, &DA11010001001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010001002, sizeof(A11010001002), &info, pump, &DA11010001002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010001003, sizeof(A11010001003), &info, pump, &DA11010001003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010001004, sizeof(A11010001004), &info, pump, &DA11010001004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010002001, sizeof(A11010002001), &info, pump, &DA11010002001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010002002, sizeof(A11010002002), &info, pump, &DA11010002002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010002003, sizeof(A11010002003), &info, pump, &DA11010002003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010002004, sizeof(A11010002004), &info, pump, &DA11010002004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010003001, sizeof(A11010003001), &info, pump, &DA11010003001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010003002, sizeof(A11010003002), &info, pump, &DA11010003002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010003003, sizeof(A11010003003), &info, pump, &DA11010003003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010003004, sizeof(A11010003004), &info, pump, &DA11010003004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010004001, sizeof(A11010004001), &info, pump, &DA11010004001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010004002, sizeof(A11010004002), &info, pump, &DA11010004002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010004003, sizeof(A11010004003), &info, pump, &DA11010004003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010004004, sizeof(A11010004004), &info, pump, &DA11010004004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010005001, sizeof(A11010005001), &info, pump, &DA11010005001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010005002, sizeof(A11010005002), &info, pump, &DA11010005002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010005003, sizeof(A11010005003), &info, pump, &DA11010005003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010005004, sizeof(A11010005004), &info, pump, &DA11010005004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010005009, sizeof(A11010005009), &info, pump, &DA11010005009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010005010, sizeof(A11010005010), &info, pump, &DA11010005010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010006002, sizeof(A11010006002), &info, pump, &DA11010006002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010006003, sizeof(A11010006003), &info, pump, &DA11010006003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010006004, sizeof(A11010006004), &info, pump, &DA11010006004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010006007, sizeof(A11010006007), &info, pump, &DA11010006007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050001001, sizeof(A11050001001), &info, pump, &DA11050001001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050001002, sizeof(A11050001002), &info, pump, &DA11050001002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050001003, sizeof(A11050001003), &info, pump, &DA11050001003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050001004, sizeof(A11050001004), &info, pump, &DA11050001004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050002001, sizeof(A11050002001), &info, pump, &DA11050002001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050002002, sizeof(A11050002002), &info, pump, &DA11050002002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050002003, sizeof(A11050002003), &info, pump, &DA11050002003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050002004, sizeof(A11050002004), &info, pump, &DA11050002004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050003001, sizeof(A11050003001), &info, pump, &DA11050003001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050003002, sizeof(A11050003002), &info, pump, &DA11050003002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050003003, sizeof(A11050003003), &info, pump, &DA11050003003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050003004, sizeof(A11050003004), &info, pump, &DA11050003004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050004001, sizeof(A11050004001), &info, pump, &DA11050004001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050004002, sizeof(A11050004002), &info, pump, &DA11050004002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050004003, sizeof(A11050004003), &info, pump, &DA11050004003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050004004, sizeof(A11050004004), &info, pump, &DA11050004004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050004007, sizeof(A11050004007), &info, pump, &DA11050004007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050005001, sizeof(A11050005001), &info, pump, &DA11050005001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050005002, sizeof(A11050005002), &info, pump, &DA11050005002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050005003, sizeof(A11050005003), &info, pump, &DA11050005003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050005004, sizeof(A11050005004), &info, pump, &DA11050005004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050006001, sizeof(A11050006001), &info, pump, &DA11050006001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050006002, sizeof(A11050006002), &info, pump, &DA11050006002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050006003, sizeof(A11050006003), &info, pump, &DA11050006003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050006004, sizeof(A11050006004), &info, pump, &DA11050006004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070001001, sizeof(A11070001001), &info, pump, &DA11070001001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070001002, sizeof(A11070001002), &info, pump, &DA11070001002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070001003, sizeof(A11070001003), &info, pump, &DA11070001003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070001004, sizeof(A11070001004), &info, pump, &DA11070001004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070002001, sizeof(A11070002001), &info, pump, &DA11070002001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070002002, sizeof(A11070002002), &info, pump, &DA11070002002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070002003, sizeof(A11070002003), &info, pump, &DA11070002003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070002004, sizeof(A11070002004), &info, pump, &DA11070002004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070003001, sizeof(A11070003001), &info, pump, &DA11070003001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070003002, sizeof(A11070003002), &info, pump, &DA11070003002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070003003, sizeof(A11070003003), &info, pump, &DA11070003003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070003004, sizeof(A11070003004), &info, pump, &DA11070003004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070004001, sizeof(A11070004001), &info, pump, &DA11070004001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070004002, sizeof(A11070004002), &info, pump, &DA11070004002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070004003, sizeof(A11070004003), &info, pump, &DA11070004003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070004004, sizeof(A11070004004), &info, pump, &DA11070004004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070005001, sizeof(A11070005001), &info, pump, &DA11070005001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070005003, sizeof(A11070005003), &info, pump, &DA11070005003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070005004, sizeof(A11070005004), &info, pump, &DA11070005004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080001001, sizeof(A11080001001), &info, pump, &DA11080001001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080001002, sizeof(A11080001002), &info, pump, &DA11080001002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080001003, sizeof(A11080001003), &info, pump, &DA11080001003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080001004, sizeof(A11080001004), &info, pump, &DA11080001004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080001005, sizeof(A11080001005), &info, pump, &DA11080001005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080002001, sizeof(A11080002001), &info, pump, &DA11080002001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080002002, sizeof(A11080002002), &info, pump, &DA11080002002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080002003, sizeof(A11080002003), &info, pump, &DA11080002003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080002004, sizeof(A11080002004), &info, pump, &DA11080002004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080003001, sizeof(A11080003001), &info, pump, &DA11080003001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080003002, sizeof(A11080003002), &info, pump, &DA11080003002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080003003, sizeof(A11080003003), &info, pump, &DA11080003003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080003004, sizeof(A11080003004), &info, pump, &DA11080003004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080003005, sizeof(A11080003005), &info, pump, &DA11080003005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080004001, sizeof(A11080004001), &info, pump, &DA11080004001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080004002, sizeof(A11080004002), &info, pump, &DA11080004002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080004003, sizeof(A11080004003), &info, pump, &DA11080004003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080004004, sizeof(A11080004004), &info, pump, &DA11080004004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080004005, sizeof(A11080004005), &info, pump, &DA11080004005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080005001, sizeof(A11080005001), &info, pump, &DA11080005001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080005002, sizeof(A11080005002), &info, pump, &DA11080005002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080005003, sizeof(A11080005003), &info, pump, &DA11080005003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080005004, sizeof(A11080005004), &info, pump, &DA11080005004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080006002, sizeof(A11080006002), &info, pump, &DA11080006002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080006003, sizeof(A11080006003), &info, pump, &DA11080006003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080006004, sizeof(A11080006004), &info, pump, &DA11080006004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000167, sizeof(A13020000167), &info, pump, &DA13020000167, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000173, sizeof(A13020000173), &info, pump, &DA13020000173, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000230, sizeof(A13020000230), &info, pump, &DA13020000230, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000231, sizeof(A13020000231), &info, pump, &DA13020000231, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000239, sizeof(A13020000239), &info, pump, &DA13020000239, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000291, sizeof(A13020000291), &info, pump, &DA13020000291, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000311, sizeof(A13020000311), &info, pump, &DA13020000311, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000320, sizeof(A13020000320), &info, pump, &DA13020000320, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000347, sizeof(A13020000347), &info, pump, &DA13020000347, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000348, sizeof(A13020000348), &info, pump, &DA13020000348, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000349, sizeof(A13020000349), &info, pump, &DA13020000349, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000350, sizeof(A13020000350), &info, pump, &DA13020000350, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000351, sizeof(A13020000351), &info, pump, &DA13020000351, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000355, sizeof(A13020000355), &info, pump, &DA13020000355, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000356, sizeof(A13020000356), &info, pump, &DA13020000356, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000357, sizeof(A13020000357), &info, pump, &DA13020000357, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000358, sizeof(A13020000358), &info, pump, &DA13020000358, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000360, sizeof(A13020000360), &info, pump, &DA13020000360, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000362, sizeof(A13020000362), &info, pump, &DA13020000362, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000364, sizeof(A13020000364), &info, pump, &DA13020000364, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000365, sizeof(A13020000365), &info, pump, &DA13020000365, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000366, sizeof(A13020000366), &info, pump, &DA13020000366, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000367, sizeof(A13020000367), &info, pump, &DA13020000367, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000369, sizeof(A13020000369), &info, pump, &DA13020000369, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000370, sizeof(A13020000370), &info, pump, &DA13020000370, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000372, sizeof(A13020000372), &info, pump, &DA13020000372, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000373, sizeof(A13020000373), &info, pump, &DA13020000373, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000378, sizeof(A13020000378), &info, pump, &DA13020000378, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000379, sizeof(A13020000379), &info, pump, &DA13020000379, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000381, sizeof(A13020000381), &info, pump, &DA13020000381, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000383, sizeof(A13020000383), &info, pump, &DA13020000383, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000386, sizeof(A13020000386), &info, pump, &DA13020000386, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000387, sizeof(A13020000387), &info, pump, &DA13020000387, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000388, sizeof(A13020000388), &info, pump, &DA13020000388, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000390, sizeof(A13020000390), &info, pump, &DA13020000390, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000391, sizeof(A13020000391), &info, pump, &DA13020000391, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000392, sizeof(A13020000392), &info, pump, &DA13020000392, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000394, sizeof(A13020000394), &info, pump, &DA13020000394, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000396, sizeof(A13020000396), &info, pump, &DA13020000396, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000397, sizeof(A13020000397), &info, pump, &DA13020000397, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000398, sizeof(A13020000398), &info, pump, &DA13020000398, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000402, sizeof(A13020000402), &info, pump, &DA13020000402, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000403, sizeof(A13020000403), &info, pump, &DA13020000403, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000406, sizeof(A13020000406), &info, pump, &DA13020000406, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000407, sizeof(A13020000407), &info, pump, &DA13020000407, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000410, sizeof(A13020000410), &info, pump, &DA13020000410, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000414, sizeof(A13020000414), &info, pump, &DA13020000414, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000416, sizeof(A13020000416), &info, pump, &DA13020000416, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000419, sizeof(A13020000419), &info, pump, &DA13020000419, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000420, sizeof(A13020000420), &info, pump, &DA13020000420, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000421, sizeof(A13020000421), &info, pump, &DA13020000421, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000423, sizeof(A13020000423), &info, pump, &DA13020000423, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000424, sizeof(A13020000424), &info, pump, &DA13020000424, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000425, sizeof(A13020000425), &info, pump, &DA13020000425, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000427, sizeof(A13020000427), &info, pump, &DA13020000427, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000428, sizeof(A13020000428), &info, pump, &DA13020000428, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000429, sizeof(A13020000429), &info, pump, &DA13020000429, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000430, sizeof(A13020000430), &info, pump, &DA13020000430, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000432, sizeof(A13020000432), &info, pump, &DA13020000432, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000433, sizeof(A13020000433), &info, pump, &DA13020000433, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000434, sizeof(A13020000434), &info, pump, &DA13020000434, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000437, sizeof(A13020000437), &info, pump, &DA13020000437, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000438, sizeof(A13020000438), &info, pump, &DA13020000438, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000439, sizeof(A13020000439), &info, pump, &DA13020000439, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000441, sizeof(A13020000441), &info, pump, &DA13020000441, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000443, sizeof(A13020000443), &info, pump, &DA13020000443, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000444, sizeof(A13020000444), &info, pump, &DA13020000444, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000448, sizeof(A13020000448), &info, pump, &DA13020000448, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000449, sizeof(A13020000449), &info, pump, &DA13020000449, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000450, sizeof(A13020000450), &info, pump, &DA13020000450, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000451, sizeof(A13020000451), &info, pump, &DA13020000451, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000453, sizeof(A13020000453), &info, pump, &DA13020000453, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000456, sizeof(A13020000456), &info, pump, &DA13020000456, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000458, sizeof(A13020000458), &info, pump, &DA13020000458, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000459, sizeof(A13020000459), &info, pump, &DA13020000459, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000461, sizeof(A13020000461), &info, pump, &DA13020000461, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000462, sizeof(A13020000462), &info, pump, &DA13020000462, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000464, sizeof(A13020000464), &info, pump, &DA13020000464, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000465, sizeof(A13020000465), &info, pump, &DA13020000465, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000466, sizeof(A13020000466), &info, pump, &DA13020000466, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000467, sizeof(A13020000467), &info, pump, &DA13020000467, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000472, sizeof(A13020000472), &info, pump, &DA13020000472, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000473, sizeof(A13020000473), &info, pump, &DA13020000473, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000474, sizeof(A13020000474), &info, pump, &DA13020000474, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000476, sizeof(A13020000476), &info, pump, &DA13020000476, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000477, sizeof(A13020000477), &info, pump, &DA13020000477, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000483, sizeof(A13020000483), &info, pump, &DA13020000483, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000484, sizeof(A13020000484), &info, pump, &DA13020000484, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000485, sizeof(A13020000485), &info, pump, &DA13020000485, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000486, sizeof(A13020000486), &info, pump, &DA13020000486, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000487, sizeof(A13020000487), &info, pump, &DA13020000487, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000488, sizeof(A13020000488), &info, pump, &DA13020000488, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000489, sizeof(A13020000489), &info, pump, &DA13020000489, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000490, sizeof(A13020000490), &info, pump, &DA13020000490, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000491, sizeof(A13020000491), &info, pump, &DA13020000491, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000492, sizeof(A13020000492), &info, pump, &DA13020000492, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000493, sizeof(A13020000493), &info, pump, &DA13020000493, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000494, sizeof(A13020000494), &info, pump, &DA13020000494, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000498, sizeof(A13020000498), &info, pump, &DA13020000498, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000499, sizeof(A13020000499), &info, pump, &DA13020000499, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000500, sizeof(A13020000500), &info, pump, &DA13020000500, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000505, sizeof(A13020000505), &info, pump, &DA13020000505, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000506, sizeof(A13020000506), &info, pump, &DA13020000506, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000507, sizeof(A13020000507), &info, pump, &DA13020000507, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000508, sizeof(A13020000508), &info, pump, &DA13020000508, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000512, sizeof(A13020000512), &info, pump, &DA13020000512, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000513, sizeof(A13020000513), &info, pump, &DA13020000513, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000514, sizeof(A13020000514), &info, pump, &DA13020000514, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000515, sizeof(A13020000515), &info, pump, &DA13020000515, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000518, sizeof(A13020000518), &info, pump, &DA13020000518, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000519, sizeof(A13020000519), &info, pump, &DA13020000519, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000520, sizeof(A13020000520), &info, pump, &DA13020000520, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000522, sizeof(A13020000522), &info, pump, &DA13020000522, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000523, sizeof(A13020000523), &info, pump, &DA13020000523, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000524, sizeof(A13020000524), &info, pump, &DA13020000524, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000528, sizeof(A13020000528), &info, pump, &DA13020000528, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000529, sizeof(A13020000529), &info, pump, &DA13020000529, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000530, sizeof(A13020000530), &info, pump, &DA13020000530, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000531, sizeof(A13020000531), &info, pump, &DA13020000531, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000532, sizeof(A13020000532), &info, pump, &DA13020000532, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000533, sizeof(A13020000533), &info, pump, &DA13020000533, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000539, sizeof(A13020000539), &info, pump, &DA13020000539, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000541, sizeof(A13020000541), &info, pump, &DA13020000541, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000543, sizeof(A13020000543), &info, pump, &DA13020000543, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000546, sizeof(A13020000546), &info, pump, &DA13020000546, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000550, sizeof(A13020000550), &info, pump, &DA13020000550, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000552, sizeof(A13020000552), &info, pump, &DA13020000552, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000553, sizeof(A13020000553), &info, pump, &DA13020000553, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000554, sizeof(A13020000554), &info, pump, &DA13020000554, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000060, sizeof(A13030000060), &info, pump, &DA13030000060, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000106, sizeof(A13030000106), &info, pump, &DA13030000106, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000109, sizeof(A13030000109), &info, pump, &DA13030000109, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000110, sizeof(A13030000110), &info, pump, &DA13030000110, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000111, sizeof(A13030000111), &info, pump, &DA13030000111, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000112, sizeof(A13030000112), &info, pump, &DA13030000112, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000113, sizeof(A13030000113), &info, pump, &DA13030000113, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000114, sizeof(A13030000114), &info, pump, &DA13030000114, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000115, sizeof(A13030000115), &info, pump, &DA13030000115, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000117, sizeof(A13030000117), &info, pump, &DA13030000117, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000121, sizeof(A13030000121), &info, pump, &DA13030000121, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000122, sizeof(A13030000122), &info, pump, &DA13030000122, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000124, sizeof(A13030000124), &info, pump, &DA13030000124, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000125, sizeof(A13030000125), &info, pump, &DA13030000125, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000127, sizeof(A13030000127), &info, pump, &DA13030000127, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000128, sizeof(A13030000128), &info, pump, &DA13030000128, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000129, sizeof(A13030000129), &info, pump, &DA13030000129, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000130, sizeof(A13030000130), &info, pump, &DA13030000130, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000131, sizeof(A13030000131), &info, pump, &DA13030000131, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000132, sizeof(A13030000132), &info, pump, &DA13030000132, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000133, sizeof(A13030000133), &info, pump, &DA13030000133, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000164, sizeof(A13030000164), &info, pump, &DA13030000164, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000165, sizeof(A13030000165), &info, pump, &DA13030000165, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000166, sizeof(A13030000166), &info, pump, &DA13030000166, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000167, sizeof(A13030000167), &info, pump, &DA13030000167, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000168, sizeof(A13030000168), &info, pump, &DA13030000168, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000169, sizeof(A13030000169), &info, pump, &DA13030000169, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000170, sizeof(A13030000170), &info, pump, &DA13030000170, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000171, sizeof(A13030000171), &info, pump, &DA13030000171, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000172, sizeof(A13030000172), &info, pump, &DA13030000172, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000174, sizeof(A13030000174), &info, pump, &DA13030000174, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000178, sizeof(A13030000178), &info, pump, &DA13030000178, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000180, sizeof(A13030000180), &info, pump, &DA13030000180, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000181, sizeof(A13030000181), &info, pump, &DA13030000181, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000184, sizeof(A13030000184), &info, pump, &DA13030000184, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000185, sizeof(A13030000185), &info, pump, &DA13030000185, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000187, sizeof(A13030000187), &info, pump, &DA13030000187, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000189, sizeof(A13030000189), &info, pump, &DA13030000189, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000006, sizeof(A13040000006), &info, pump, &DA13040000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000007, sizeof(A13040000007), &info, pump, &DA13040000007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000009, sizeof(A13040000009), &info, pump, &DA13040000009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000091, sizeof(A13040000091), &info, pump, &DA13040000091, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000092, sizeof(A13040000092), &info, pump, &DA13040000092, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000100, sizeof(A13040000100), &info, pump, &DA13040000100, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000104, sizeof(A13040000104), &info, pump, &DA13040000104, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000105, sizeof(A13040000105), &info, pump, &DA13040000105, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000106, sizeof(A13040000106), &info, pump, &DA13040000106, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000107, sizeof(A13040000107), &info, pump, &DA13040000107, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000108, sizeof(A13040000108), &info, pump, &DA13040000108, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000109, sizeof(A13040000109), &info, pump, &DA13040000109, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000110, sizeof(A13040000110), &info, pump, &DA13040000110, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000111, sizeof(A13040000111), &info, pump, &DA13040000111, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000112, sizeof(A13040000112), &info, pump, &DA13040000112, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000113, sizeof(A13040000113), &info, pump, &DA13040000113, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000114, sizeof(A13040000114), &info, pump, &DA13040000114, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000116, sizeof(A13040000116), &info, pump, &DA13040000116, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000117, sizeof(A13040000117), &info, pump, &DA13040000117, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000118, sizeof(A13040000118), &info, pump, &DA13040000118, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000119, sizeof(A13040000119), &info, pump, &DA13040000119, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000121, sizeof(A13040000121), &info, pump, &DA13040000121, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000122, sizeof(A13040000122), &info, pump, &DA13040000122, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000123, sizeof(A13040000123), &info, pump, &DA13040000123, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000127, sizeof(A13040000127), &info, pump, &DA13040000127, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000128, sizeof(A13040000128), &info, pump, &DA13040000128, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000129, sizeof(A13040000129), &info, pump, &DA13040000129, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000130, sizeof(A13040000130), &info, pump, &DA13040000130, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000132, sizeof(A13040000132), &info, pump, &DA13040000132, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000133, sizeof(A13040000133), &info, pump, &DA13040000133, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000134, sizeof(A13040000134), &info, pump, &DA13040000134, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000135, sizeof(A13040000135), &info, pump, &DA13040000135, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000137, sizeof(A13040000137), &info, pump, &DA13040000137, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000138, sizeof(A13040000138), &info, pump, &DA13040000138, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000139, sizeof(A13040000139), &info, pump, &DA13040000139, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000167, sizeof(A13040000167), &info, pump, &DA13040000167, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000172, sizeof(A13040000172), &info, pump, &DA13040000172, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000173, sizeof(A13040000173), &info, pump, &DA13040000173, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000176, sizeof(A13040000176), &info, pump, &DA13040000176, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000178, sizeof(A13040000178), &info, pump, &DA13040000178, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000179, sizeof(A13040000179), &info, pump, &DA13040000179, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000181, sizeof(A13040000181), &info, pump, &DA13040000181, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000182, sizeof(A13040000182), &info, pump, &DA13040000182, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000183, sizeof(A13040000183), &info, pump, &DA13040000183, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000184, sizeof(A13040000184), &info, pump, &DA13040000184, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000185, sizeof(A13040000185), &info, pump, &DA13040000185, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000189, sizeof(A13040000189), &info, pump, &DA13040000189, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000190, sizeof(A13040000190), &info, pump, &DA13040000190, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000193, sizeof(A13040000193), &info, pump, &DA13040000193, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000194, sizeof(A13040000194), &info, pump, &DA13040000194, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000195, sizeof(A13040000195), &info, pump, &DA13040000195, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000196, sizeof(A13040000196), &info, pump, &DA13040000196, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000197, sizeof(A13040000197), &info, pump, &DA13040000197, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000198, sizeof(A13040000198), &info, pump, &DA13040000198, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000201, sizeof(A13040000201), &info, pump, &DA13040000201, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000202, sizeof(A13040000202), &info, pump, &DA13040000202, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000219, sizeof(A13040000219), &info, pump, &DA13040000219, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000178, sizeof(A13050000178), &info, pump, &DA13050000178, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000180, sizeof(A13050000180), &info, pump, &DA13050000180, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000181, sizeof(A13050000181), &info, pump, &DA13050000181, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000182, sizeof(A13050000182), &info, pump, &DA13050000182, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000183, sizeof(A13050000183), &info, pump, &DA13050000183, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000186, sizeof(A13050000186), &info, pump, &DA13050000186, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000188, sizeof(A13050000188), &info, pump, &DA13050000188, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000191, sizeof(A13050000191), &info, pump, &DA13050000191, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000233, sizeof(A13050000233), &info, pump, &DA13050000233, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000234, sizeof(A13050000234), &info, pump, &DA13050000234, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000249, sizeof(A13050000249), &info, pump, &DA13050000249, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000250, sizeof(A13050000250), &info, pump, &DA13050000250, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000254, sizeof(A13050000254), &info, pump, &DA13050000254, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000280, sizeof(A13050000280), &info, pump, &DA13050000280, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000281, sizeof(A13050000281), &info, pump, &DA13050000281, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000285, sizeof(A13050000285), &info, pump, &DA13050000285, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000306, sizeof(A13050000306), &info, pump, &DA13050000306, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000307, sizeof(A13050000307), &info, pump, &DA13050000307, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000308, sizeof(A13050000308), &info, pump, &DA13050000308, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000325, sizeof(A13050000325), &info, pump, &DA13050000325, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000328, sizeof(A13050000328), &info, pump, &DA13050000328, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000334, sizeof(A13050000334), &info, pump, &DA13050000334, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000338, sizeof(A13050000338), &info, pump, &DA13050000338, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000040, sizeof(A13110000040), &info, pump, &DA13110000040, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000042, sizeof(A13110000042), &info, pump, &DA13110000042, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000043, sizeof(A13110000043), &info, pump, &DA13110000043, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000044, sizeof(A13110000044), &info, pump, &DA13110000044, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000046, sizeof(A13110000046), &info, pump, &DA13110000046, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000049, sizeof(A13110000049), &info, pump, &DA13110000049, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000051, sizeof(A13110000051), &info, pump, &DA13110000051, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000052, sizeof(A13110000052), &info, pump, &DA13110000052, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000053, sizeof(A13110000053), &info, pump, &DA13110000053, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000056, sizeof(A13110000056), &info, pump, &DA13110000056, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000057, sizeof(A13110000057), &info, pump, &DA13110000057, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000061, sizeof(A13110000061), &info, pump, &DA13110000061, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000062, sizeof(A13110000062), &info, pump, &DA13110000062, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000063, sizeof(A13110000063), &info, pump, &DA13110000063, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000064, sizeof(A13110000064), &info, pump, &DA13110000064, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000065, sizeof(A13110000065), &info, pump, &DA13110000065, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000066, sizeof(A13110000066), &info, pump, &DA13110000066, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000067, sizeof(A13110000067), &info, pump, &DA13110000067, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000068, sizeof(A13110000068), &info, pump, &DA13110000068, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000069, sizeof(A13110000069), &info, pump, &DA13110000069, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000070, sizeof(A13110000070), &info, pump, &DA13110000070, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000072, sizeof(A13110000072), &info, pump, &DA13110000072, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000073, sizeof(A13110000073), &info, pump, &DA13110000073, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000076, sizeof(A13110000076), &info, pump, &DA13110000076, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000077, sizeof(A13110000077), &info, pump, &DA13110000077, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000078, sizeof(A13110000078), &info, pump, &DA13110000078, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000079, sizeof(A13110000079), &info, pump, &DA13110000079, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000081, sizeof(A13110000081), &info, pump, &DA13110000081, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000082, sizeof(A13110000082), &info, pump, &DA13110000082, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000085, sizeof(A13110000085), &info, pump, &DA13110000085, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000087, sizeof(A13110000087), &info, pump, &DA13110000087, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000088, sizeof(A13110000088), &info, pump, &DA13110000088, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000089, sizeof(A13110000089), &info, pump, &DA13110000089, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000090, sizeof(A13110000090), &info, pump, &DA13110000090, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000091, sizeof(A13110000091), &info, pump, &DA13110000091, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000092, sizeof(A13110000092), &info, pump, &DA13110000092, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000093, sizeof(A13110000093), &info, pump, &DA13110000093, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000095, sizeof(A13110000095), &info, pump, &DA13110000095, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000030, sizeof(A13120000030), &info, pump, &DA13120000030, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000035, sizeof(A13120000035), &info, pump, &DA13120000035, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000036, sizeof(A13120000036), &info, pump, &DA13120000036, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000049, sizeof(A13120000049), &info, pump, &DA13120000049, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000053, sizeof(A13120000053), &info, pump, &DA13120000053, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000054, sizeof(A13120000054), &info, pump, &DA13120000054, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000150, sizeof(A13120000150), &info, pump, &DA13120000150, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000173, sizeof(A13120000173), &info, pump, &DA13120000173, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000174, sizeof(A13120000174), &info, pump, &DA13120000174, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000234, sizeof(A13120000234), &info, pump, &DA13120000234, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000235, sizeof(A13120000235), &info, pump, &DA13120000235, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000239, sizeof(A13120000239), &info, pump, &DA13120000239, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000240, sizeof(A13120000240), &info, pump, &DA13120000240, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000241, sizeof(A13120000241), &info, pump, &DA13120000241, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000243, sizeof(A13120000243), &info, pump, &DA13120000243, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000245, sizeof(A13120000245), &info, pump, &DA13120000245, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000246, sizeof(A13120000246), &info, pump, &DA13120000246, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000247, sizeof(A13120000247), &info, pump, &DA13120000247, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000249, sizeof(A13120000249), &info, pump, &DA13120000249, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000250, sizeof(A13120000250), &info, pump, &DA13120000250, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000253, sizeof(A13120000253), &info, pump, &DA13120000253, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000254, sizeof(A13120000254), &info, pump, &DA13120000254, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000256, sizeof(A13120000256), &info, pump, &DA13120000256, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000258, sizeof(A13120000258), &info, pump, &DA13120000258, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000260, sizeof(A13120000260), &info, pump, &DA13120000260, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000262, sizeof(A13120000262), &info, pump, &DA13120000262, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000263, sizeof(A13120000263), &info, pump, &DA13120000263, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000267, sizeof(A13120000267), &info, pump, &DA13120000267, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000271, sizeof(A13120000271), &info, pump, &DA13120000271, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000272, sizeof(A13120000272), &info, pump, &DA13120000272, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000273, sizeof(A13120000273), &info, pump, &DA13120000273, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000277, sizeof(A13120000277), &info, pump, &DA13120000277, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000279, sizeof(A13120000279), &info, pump, &DA13120000279, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000280, sizeof(A13120000280), &info, pump, &DA13120000280, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000282, sizeof(A13120000282), &info, pump, &DA13120000282, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000286, sizeof(A13120000286), &info, pump, &DA13120000286, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000289, sizeof(A13120000289), &info, pump, &DA13120000289, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000291, sizeof(A13120000291), &info, pump, &DA13120000291, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000293, sizeof(A13120000293), &info, pump, &DA13120000293, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000294, sizeof(A13120000294), &info, pump, &DA13120000294, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000296, sizeof(A13120000296), &info, pump, &DA13120000296, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000298, sizeof(A13120000298), &info, pump, &DA13120000298, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000299, sizeof(A13120000299), &info, pump, &DA13120000299, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000300, sizeof(A13120000300), &info, pump, &DA13120000300, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000301, sizeof(A13120000301), &info, pump, &DA13120000301, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000307, sizeof(A13120000307), &info, pump, &DA13120000307, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000313, sizeof(A13120000313), &info, pump, &DA13120000313, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000314, sizeof(A13120000314), &info, pump, &DA13120000314, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000315, sizeof(A13120000315), &info, pump, &DA13120000315, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000317, sizeof(A13120000317), &info, pump, &DA13120000317, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000318, sizeof(A13120000318), &info, pump, &DA13120000318, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000319, sizeof(A13120000319), &info, pump, &DA13120000319, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000320, sizeof(A13120000320), &info, pump, &DA13120000320, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000321, sizeof(A13120000321), &info, pump, &DA13120000321, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000327, sizeof(A13120000327), &info, pump, &DA13120000327, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000329, sizeof(A13120000329), &info, pump, &DA13120000329, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000330, sizeof(A13120000330), &info, pump, &DA13120000330, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000331, sizeof(A13120000331), &info, pump, &DA13120000331, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000332, sizeof(A13120000332), &info, pump, &DA13120000332, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000333, sizeof(A13120000333), &info, pump, &DA13120000333, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000334, sizeof(A13120000334), &info, pump, &DA13120000334, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000340, sizeof(A13120000340), &info, pump, &DA13120000340, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000341, sizeof(A13120000341), &info, pump, &DA13120000341, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000342, sizeof(A13120000342), &info, pump, &DA13120000342, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000343, sizeof(A13120000343), &info, pump, &DA13120000343, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000345, sizeof(A13120000345), &info, pump, &DA13120000345, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000348, sizeof(A13120000348), &info, pump, &DA13120000348, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000155, sizeof(A13130000155), &info, pump, &DA13130000155, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000157, sizeof(A13130000157), &info, pump, &DA13130000157, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000158, sizeof(A13130000158), &info, pump, &DA13130000158, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000159, sizeof(A13130000159), &info, pump, &DA13130000159, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000160, sizeof(A13130000160), &info, pump, &DA13130000160, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000164, sizeof(A13130000164), &info, pump, &DA13130000164, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000165, sizeof(A13130000165), &info, pump, &DA13130000165, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000166, sizeof(A13130000166), &info, pump, &DA13130000166, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000167, sizeof(A13130000167), &info, pump, &DA13130000167, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000168, sizeof(A13130000168), &info, pump, &DA13130000168, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000169, sizeof(A13130000169), &info, pump, &DA13130000169, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000172, sizeof(A13130000172), &info, pump, &DA13130000172, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000173, sizeof(A13130000173), &info, pump, &DA13130000173, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000174, sizeof(A13130000174), &info, pump, &DA13130000174, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000175, sizeof(A13130000175), &info, pump, &DA13130000175, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000176, sizeof(A13130000176), &info, pump, &DA13130000176, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000177, sizeof(A13130000177), &info, pump, &DA13130000177, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000178, sizeof(A13130000178), &info, pump, &DA13130000178, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000180, sizeof(A13130000180), &info, pump, &DA13130000180, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000181, sizeof(A13130000181), &info, pump, &DA13130000181, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000182, sizeof(A13130000182), &info, pump, &DA13130000182, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000183, sizeof(A13130000183), &info, pump, &DA13130000183, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000184, sizeof(A13130000184), &info, pump, &DA13130000184, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000186, sizeof(A13130000186), &info, pump, &DA13130000186, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000187, sizeof(A13130000187), &info, pump, &DA13130000187, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000188, sizeof(A13130000188), &info, pump, &DA13130000188, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000189, sizeof(A13130000189), &info, pump, &DA13130000189, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000190, sizeof(A13130000190), &info, pump, &DA13130000190, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000192, sizeof(A13130000192), &info, pump, &DA13130000192, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000193, sizeof(A13130000193), &info, pump, &DA13130000193, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000195, sizeof(A13130000195), &info, pump, &DA13130000195, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000196, sizeof(A13130000196), &info, pump, &DA13130000196, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000201, sizeof(A13130000201), &info, pump, &DA13130000201, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000202, sizeof(A13130000202), &info, pump, &DA13130000202, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000208, sizeof(A13130000208), &info, pump, &DA13130000208, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000209, sizeof(A13130000209), &info, pump, &DA13130000209, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000211, sizeof(A13130000211), &info, pump, &DA13130000211, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000216, sizeof(A13130000216), &info, pump, &DA13130000216, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000021, sizeof(A13140000021), &info, pump, &DA13140000021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000022, sizeof(A13140000022), &info, pump, &DA13140000022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000023, sizeof(A13140000023), &info, pump, &DA13140000023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000024, sizeof(A13140000024), &info, pump, &DA13140000024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000025, sizeof(A13140000025), &info, pump, &DA13140000025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000026, sizeof(A13140000026), &info, pump, &DA13140000026, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000027, sizeof(A13140000027), &info, pump, &DA13140000027, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000028, sizeof(A13140000028), &info, pump, &DA13140000028, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000029, sizeof(A13140000029), &info, pump, &DA13140000029, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000030, sizeof(A13140000030), &info, pump, &DA13140000030, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000032, sizeof(A13140000032), &info, pump, &DA13140000032, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000033, sizeof(A13140000033), &info, pump, &DA13140000033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000034, sizeof(A13140000034), &info, pump, &DA13140000034, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000035, sizeof(A13140000035), &info, pump, &DA13140000035, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000036, sizeof(A13140000036), &info, pump, &DA13140000036, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000037, sizeof(A13140000037), &info, pump, &DA13140000037, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000038, sizeof(A13140000038), &info, pump, &DA13140000038, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000039, sizeof(A13140000039), &info, pump, &DA13140000039, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000040, sizeof(A13140000040), &info, pump, &DA13140000040, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000041, sizeof(A13140000041), &info, pump, &DA13140000041, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000042, sizeof(A13140000042), &info, pump, &DA13140000042, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13160000005, sizeof(A13160000005), &info, pump, &DA13160000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13160000006, sizeof(A13160000006), &info, pump, &DA13160000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13160000007, sizeof(A13160000007), &info, pump, &DA13160000007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13160000008, sizeof(A13160000008), &info, pump, &DA13160000008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13160000009, sizeof(A13160000009), &info, pump, &DA13160000009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13160000010, sizeof(A13160000010), &info, pump, &DA13160000010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13160000013, sizeof(A13160000013), &info, pump, &DA13160000013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13160000014, sizeof(A13160000014), &info, pump, &DA13160000014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13160000015, sizeof(A13160000015), &info, pump, &DA13160000015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13160000016, sizeof(A13160000016), &info, pump, &DA13160000016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13160000018, sizeof(A13160000018), &info, pump, &DA13160000018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13170000001, sizeof(A13170000001), &info, pump, &DA13170000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13170000002, sizeof(A13170000002), &info, pump, &DA13170000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13170000003, sizeof(A13170000003), &info, pump, &DA13170000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13170000004, sizeof(A13170000004), &info, pump, &DA13170000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13170000005, sizeof(A13170000005), &info, pump, &DA13170000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13170000008, sizeof(A13170000008), &info, pump, &DA13170000008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13170000011, sizeof(A13170000011), &info, pump, &DA13170000011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13200000006, sizeof(A13200000006), &info, pump, &DA13200000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13210000012, sizeof(A13210000012), &info, pump, &DA13210000012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13210000013, sizeof(A13210000013), &info, pump, &DA13210000013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13220000001, sizeof(A13220000001), &info, pump, &DA13220000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13240000002, sizeof(A13240000002), &info, pump, &DA13240000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13240000005, sizeof(A13240000005), &info, pump, &DA13240000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13240000006, sizeof(A13240000006), &info, pump, &DA13240000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13250000005, sizeof(A13250000005), &info, pump, &DA13250000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13250000006, sizeof(A13250000006), &info, pump, &DA13250000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13290000001, sizeof(A13290000001), &info, pump, &DA13290000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13290000002, sizeof(A13290000002), &info, pump, &DA13290000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13290000003, sizeof(A13290000003), &info, pump, &DA13290000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000001, sizeof(A13320000001), &info, pump, &DA13320000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000005, sizeof(A13320000005), &info, pump, &DA13320000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000010, sizeof(A13320000010), &info, pump, &DA13320000010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000015, sizeof(A13320000015), &info, pump, &DA13320000015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000020, sizeof(A13320000020), &info, pump, &DA13320000020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13330000001, sizeof(A13330000001), &info, pump, &DA13330000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13330000002, sizeof(A13330000002), &info, pump, &DA13330000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13340000001, sizeof(A13340000001), &info, pump, &DA13340000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13340000002, sizeof(A13340000002), &info, pump, &DA13340000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13340000003, sizeof(A13340000003), &info, pump, &DA13340000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13340000004, sizeof(A13340000004), &info, pump, &DA13340000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13340000005, sizeof(A13340000005), &info, pump, &DA13340000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13340000006, sizeof(A13340000006), &info, pump, &DA13340000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13340000007, sizeof(A13340000007), &info, pump, &DA13340000007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13340000008, sizeof(A13340000008), &info, pump, &DA13340000008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13340000009, sizeof(A13340000009), &info, pump, &DA13340000009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13340000010, sizeof(A13340000010), &info, pump, &DA13340000010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13340000011, sizeof(A13340000011), &info, pump, &DA13340000011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13340000012, sizeof(A13340000012), &info, pump, &DA13340000012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13370000001, sizeof(A13370000001), &info, pump, &DA13370000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13380000002, sizeof(A13380000002), &info, pump, &DA13380000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13390000002, sizeof(A13390000002), &info, pump, &DA13390000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13390000003, sizeof(A13390000003), &info, pump, &DA13390000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13390000006, sizeof(A13390000006), &info, pump, &DA13390000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13390000007, sizeof(A13390000007), &info, pump, &DA13390000007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13400000002, sizeof(A13400000002), &info, pump, &DA13400000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13410000001, sizeof(A13410000001), &info, pump, &DA13410000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13420000002, sizeof(A13420000002), &info, pump, &DA13420000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13420000003, sizeof(A13420000003), &info, pump, &DA13420000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13430000001, sizeof(A13430000001), &info, pump, &DA13430000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13440000002, sizeof(A13440000002), &info, pump, &DA13440000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13440000003, sizeof(A13440000003), &info, pump, &DA13440000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13450000002, sizeof(A13450000002), &info, pump, &DA13450000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13450000003, sizeof(A13450000003), &info, pump, &DA13450000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13470000002, sizeof(A13470000002), &info, pump, &DA13470000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13500000002, sizeof(A13500000002), &info, pump, &DA13500000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13510000001, sizeof(A13510000001), &info, pump, &DA13510000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13510000002, sizeof(A13510000002), &info, pump, &DA13510000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14020000001, sizeof(A14020000001), &info, pump, &DA14020000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14020000002, sizeof(A14020000002), &info, pump, &DA14020000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14020000003, sizeof(A14020000003), &info, pump, &DA14020000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14020000004, sizeof(A14020000004), &info, pump, &DA14020000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14020000005, sizeof(A14020000005), &info, pump, &DA14020000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14020000006, sizeof(A14020000006), &info, pump, &DA14020000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14030000001, sizeof(A14030000001), &info, pump, &DA14030000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14030000002, sizeof(A14030000002), &info, pump, &DA14030000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14030000003, sizeof(A14030000003), &info, pump, &DA14030000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14040000001, sizeof(A14040000001), &info, pump, &DA14040000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14040000002, sizeof(A14040000002), &info, pump, &DA14040000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14050000001, sizeof(A14050000001), &info, pump, &DA14050000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14050000002, sizeof(A14050000002), &info, pump, &DA14050000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14050000003, sizeof(A14050000003), &info, pump, &DA14050000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14060000001, sizeof(A14060000001), &info, pump, &DA14060000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14060000002, sizeof(A14060000002), &info, pump, &DA14060000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14060000003, sizeof(A14060000003), &info, pump, &DA14060000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14060000004, sizeof(A14060000004), &info, pump, &DA14060000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14060000005, sizeof(A14060000005), &info, pump, &DA14060000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14060000006, sizeof(A14060000006), &info, pump, &DA14060000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14060000007, sizeof(A14060000007), &info, pump, &DA14060000007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14060000008, sizeof(A14060000008), &info, pump, &DA14060000008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14070000001, sizeof(A14070000001), &info, pump, &DA14070000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14070000003, sizeof(A14070000003), &info, pump, &DA14070000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14070000004, sizeof(A14070000004), &info, pump, &DA14070000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14070000005, sizeof(A14070000005), &info, pump, &DA14070000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14070000006, sizeof(A14070000006), &info, pump, &DA14070000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14070000007, sizeof(A14070000007), &info, pump, &DA14070000007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14070000008, sizeof(A14070000008), &info, pump, &DA14070000008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14070000009, sizeof(A14070000009), &info, pump, &DA14070000009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010010004, sizeof(A15010010004), &info, pump, &DA15010010004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010010008, sizeof(A15010010008), &info, pump, &DA15010010008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010010013, sizeof(A15010010013), &info, pump, &DA15010010013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010010015, sizeof(A15010010015), &info, pump, &DA15010010015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010050001, sizeof(A15010050001), &info, pump, &DA15010050001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010001, sizeof(A15020010001), &info, pump, &DA15020010001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010002, sizeof(A15020010002), &info, pump, &DA15020010002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010003, sizeof(A15020010003), &info, pump, &DA15020010003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010004, sizeof(A15020010004), &info, pump, &DA15020010004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010005, sizeof(A15020010005), &info, pump, &DA15020010005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010006, sizeof(A15020010006), &info, pump, &DA15020010006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010007, sizeof(A15020010007), &info, pump, &DA15020010007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010008, sizeof(A15020010008), &info, pump, &DA15020010008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010010, sizeof(A15020010010), &info, pump, &DA15020010010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010012, sizeof(A15020010012), &info, pump, &DA15020010012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010014, sizeof(A15020010014), &info, pump, &DA15020010014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010015, sizeof(A15020010015), &info, pump, &DA15020010015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010016, sizeof(A15020010016), &info, pump, &DA15020010016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010017, sizeof(A15020010017), &info, pump, &DA15020010017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010018, sizeof(A15020010018), &info, pump, &DA15020010018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010019, sizeof(A15020010019), &info, pump, &DA15020010019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010020, sizeof(A15020010020), &info, pump, &DA15020010020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010021, sizeof(A15020010021), &info, pump, &DA15020010021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010023, sizeof(A15020010023), &info, pump, &DA15020010023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010024, sizeof(A15020010024), &info, pump, &DA15020010024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010025, sizeof(A15020010025), &info, pump, &DA15020010025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010026, sizeof(A15020010026), &info, pump, &DA15020010026, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010027, sizeof(A15020010027), &info, pump, &DA15020010027, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010028, sizeof(A15020010028), &info, pump, &DA15020010028, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010030, sizeof(A15020010030), &info, pump, &DA15020010030, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010031, sizeof(A15020010031), &info, pump, &DA15020010031, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010032, sizeof(A15020010032), &info, pump, &DA15020010032, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010033, sizeof(A15020010033), &info, pump, &DA15020010033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010034, sizeof(A15020010034), &info, pump, &DA15020010034, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010035, sizeof(A15020010035), &info, pump, &DA15020010035, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010036, sizeof(A15020010036), &info, pump, &DA15020010036, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020010037, sizeof(A15020010037), &info, pump, &DA15020010037, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020040001, sizeof(A15020040001), &info, pump, &DA15020040001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020040002, sizeof(A15020040002), &info, pump, &DA15020040002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020040003, sizeof(A15020040003), &info, pump, &DA15020040003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020040004, sizeof(A15020040004), &info, pump, &DA15020040004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020050001, sizeof(A15020050001), &info, pump, &DA15020050001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020050002, sizeof(A15020050002), &info, pump, &DA15020050002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020050003, sizeof(A15020050003), &info, pump, &DA15020050003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020050004, sizeof(A15020050004), &info, pump, &DA15020050004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020050005, sizeof(A15020050005), &info, pump, &DA15020050005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020050006, sizeof(A15020050006), &info, pump, &DA15020050006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020050007, sizeof(A15020050007), &info, pump, &DA15020050007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15020050008, sizeof(A15020050008), &info, pump, &DA15020050008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030010001, sizeof(A15030010001), &info, pump, &DA15030010001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030010002, sizeof(A15030010002), &info, pump, &DA15030010002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030010007, sizeof(A15030010007), &info, pump, &DA15030010007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030010008, sizeof(A15030010008), &info, pump, &DA15030010008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030010009, sizeof(A15030010009), &info, pump, &DA15030010009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030010011, sizeof(A15030010011), &info, pump, &DA15030010011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030010012, sizeof(A15030010012), &info, pump, &DA15030010012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030010013, sizeof(A15030010013), &info, pump, &DA15030010013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030010014, sizeof(A15030010014), &info, pump, &DA15030010014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030010018, sizeof(A15030010018), &info, pump, &DA15030010018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030010019, sizeof(A15030010019), &info, pump, &DA15030010019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030040001, sizeof(A15030040001), &info, pump, &DA15030040001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030040002, sizeof(A15030040002), &info, pump, &DA15030040002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030040003, sizeof(A15030040003), &info, pump, &DA15030040003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030040005, sizeof(A15030040005), &info, pump, &DA15030040005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030040006, sizeof(A15030040006), &info, pump, &DA15030040006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030040007, sizeof(A15030040007), &info, pump, &DA15030040007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030040010, sizeof(A15030040010), &info, pump, &DA15030040010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030040011, sizeof(A15030040011), &info, pump, &DA15030040011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030040012, sizeof(A15030040012), &info, pump, &DA15030040012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030040013, sizeof(A15030040013), &info, pump, &DA15030040013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030040014, sizeof(A15030040014), &info, pump, &DA15030040014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050001, sizeof(A15030050001), &info, pump, &DA15030050001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050002, sizeof(A15030050002), &info, pump, &DA15030050002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050003, sizeof(A15030050003), &info, pump, &DA15030050003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050004, sizeof(A15030050004), &info, pump, &DA15030050004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050005, sizeof(A15030050005), &info, pump, &DA15030050005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050006, sizeof(A15030050006), &info, pump, &DA15030050006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050007, sizeof(A15030050007), &info, pump, &DA15030050007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050008, sizeof(A15030050008), &info, pump, &DA15030050008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050011, sizeof(A15030050011), &info, pump, &DA15030050011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050012, sizeof(A15030050012), &info, pump, &DA15030050012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050013, sizeof(A15030050013), &info, pump, &DA15030050013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050014, sizeof(A15030050014), &info, pump, &DA15030050014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050016, sizeof(A15030050016), &info, pump, &DA15030050016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050017, sizeof(A15030050017), &info, pump, &DA15030050017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050018, sizeof(A15030050018), &info, pump, &DA15030050018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050019, sizeof(A15030050019), &info, pump, &DA15030050019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010003, sizeof(A15040010003), &info, pump, &DA15040010003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010007, sizeof(A15040010007), &info, pump, &DA15040010007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010008, sizeof(A15040010008), &info, pump, &DA15040010008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010009, sizeof(A15040010009), &info, pump, &DA15040010009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010012, sizeof(A15040010012), &info, pump, &DA15040010012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010014, sizeof(A15040010014), &info, pump, &DA15040010014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010015, sizeof(A15040010015), &info, pump, &DA15040010015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010016, sizeof(A15040010016), &info, pump, &DA15040010016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010017, sizeof(A15040010017), &info, pump, &DA15040010017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010019, sizeof(A15040010019), &info, pump, &DA15040010019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010021, sizeof(A15040010021), &info, pump, &DA15040010021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010022, sizeof(A15040010022), &info, pump, &DA15040010022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010023, sizeof(A15040010023), &info, pump, &DA15040010023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040040007, sizeof(A15040040007), &info, pump, &DA15040040007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040050002, sizeof(A15040050002), &info, pump, &DA15040050002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040050003, sizeof(A15040050003), &info, pump, &DA15040050003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050500001, sizeof(A15050500001), &info, pump, &DA15050500001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050500002, sizeof(A15050500002), &info, pump, &DA15050500002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050500003, sizeof(A15050500003), &info, pump, &DA15050500003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050500004, sizeof(A15050500004), &info, pump, &DA15050500004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050500005, sizeof(A15050500005), &info, pump, &DA15050500005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050500006, sizeof(A15050500006), &info, pump, &DA15050500006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050500007, sizeof(A15050500007), &info, pump, &DA15050500007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050500008, sizeof(A15050500008), &info, pump, &DA15050500008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050500009, sizeof(A15050500009), &info, pump, &DA15050500009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050500010, sizeof(A15050500010), &info, pump, &DA15050500010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050500011, sizeof(A15050500011), &info, pump, &DA15050500011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050500012, sizeof(A15050500012), &info, pump, &DA15050500012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050500013, sizeof(A15050500013), &info, pump, &DA15050500013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060010001, sizeof(A15060010001), &info, pump, &DA15060010001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060010002, sizeof(A15060010002), &info, pump, &DA15060010002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060010003, sizeof(A15060010003), &info, pump, &DA15060010003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060010004, sizeof(A15060010004), &info, pump, &DA15060010004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060010006, sizeof(A15060010006), &info, pump, &DA15060010006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060010007, sizeof(A15060010007), &info, pump, &DA15060010007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060010008, sizeof(A15060010008), &info, pump, &DA15060010008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060010009, sizeof(A15060010009), &info, pump, &DA15060010009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060010010, sizeof(A15060010010), &info, pump, &DA15060010010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060010012, sizeof(A15060010012), &info, pump, &DA15060010012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060040001, sizeof(A15060040001), &info, pump, &DA15060040001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060040002, sizeof(A15060040002), &info, pump, &DA15060040002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060040003, sizeof(A15060040003), &info, pump, &DA15060040003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060040004, sizeof(A15060040004), &info, pump, &DA15060040004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060080001, sizeof(A15060080001), &info, pump, &DA15060080001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060080002, sizeof(A15060080002), &info, pump, &DA15060080002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060080003, sizeof(A15060080003), &info, pump, &DA15060080003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060080004, sizeof(A15060080004), &info, pump, &DA15060080004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060080005, sizeof(A15060080005), &info, pump, &DA15060080005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060080006, sizeof(A15060080006), &info, pump, &DA15060080006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060080007, sizeof(A15060080007), &info, pump, &DA15060080007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060080008, sizeof(A15060080008), &info, pump, &DA15060080008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060080009, sizeof(A15060080009), &info, pump, &DA15060080009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060080010, sizeof(A15060080010), &info, pump, &DA15060080010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060080011, sizeof(A15060080011), &info, pump, &DA15060080011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060080013, sizeof(A15060080013), &info, pump, &DA15060080013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060080014, sizeof(A15060080014), &info, pump, &DA15060080014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060080015, sizeof(A15060080015), &info, pump, &DA15060080015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060080016, sizeof(A15060080016), &info, pump, &DA15060080016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15070010001, sizeof(A15070010001), &info, pump, &DA15070010001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15070010002, sizeof(A15070010002), &info, pump, &DA15070010002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15070010005, sizeof(A15070010005), &info, pump, &DA15070010005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15070010006, sizeof(A15070010006), &info, pump, &DA15070010006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15070010007, sizeof(A15070010007), &info, pump, &DA15070010007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15070010008, sizeof(A15070010008), &info, pump, &DA15070010008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15070010009, sizeof(A15070010009), &info, pump, &DA15070010009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15070040001, sizeof(A15070040001), &info, pump, &DA15070040001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15070040002, sizeof(A15070040002), &info, pump, &DA15070040002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15070040003, sizeof(A15070040003), &info, pump, &DA15070040003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15070050001, sizeof(A15070050001), &info, pump, &DA15070050001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15070050002, sizeof(A15070050002), &info, pump, &DA15070050002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15070050003, sizeof(A15070050003), &info, pump, &DA15070050003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080010003, sizeof(A15080010003), &info, pump, &DA15080010003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080010004, sizeof(A15080010004), &info, pump, &DA15080010004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080040001, sizeof(A15080040001), &info, pump, &DA15080040001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080040002, sizeof(A15080040002), &info, pump, &DA15080040002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080040003, sizeof(A15080040003), &info, pump, &DA15080040003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080040004, sizeof(A15080040004), &info, pump, &DA15080040004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080040005, sizeof(A15080040005), &info, pump, &DA15080040005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050001, sizeof(A15080050001), &info, pump, &DA15080050001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050002, sizeof(A15080050002), &info, pump, &DA15080050002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050003, sizeof(A15080050003), &info, pump, &DA15080050003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050004, sizeof(A15080050004), &info, pump, &DA15080050004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050006, sizeof(A15080050006), &info, pump, &DA15080050006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050007, sizeof(A15080050007), &info, pump, &DA15080050007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050008, sizeof(A15080050008), &info, pump, &DA15080050008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050009, sizeof(A15080050009), &info, pump, &DA15080050009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050010, sizeof(A15080050010), &info, pump, &DA15080050010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050011, sizeof(A15080050011), &info, pump, &DA15080050011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050012, sizeof(A15080050012), &info, pump, &DA15080050012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050013, sizeof(A15080050013), &info, pump, &DA15080050013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050014, sizeof(A15080050014), &info, pump, &DA15080050014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050015, sizeof(A15080050015), &info, pump, &DA15080050015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050016, sizeof(A15080050016), &info, pump, &DA15080050016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050017, sizeof(A15080050017), &info, pump, &DA15080050017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050018, sizeof(A15080050018), &info, pump, &DA15080050018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050019, sizeof(A15080050019), &info, pump, &DA15080050019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050020, sizeof(A15080050020), &info, pump, &DA15080050020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050021, sizeof(A15080050021), &info, pump, &DA15080050021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050022, sizeof(A15080050022), &info, pump, &DA15080050022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050023, sizeof(A15080050023), &info, pump, &DA15080050023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050024, sizeof(A15080050024), &info, pump, &DA15080050024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050025, sizeof(A15080050025), &info, pump, &DA15080050025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050026, sizeof(A15080050026), &info, pump, &DA15080050026, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050027, sizeof(A15080050027), &info, pump, &DA15080050027, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050030, sizeof(A15080050030), &info, pump, &DA15080050030, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050031, sizeof(A15080050031), &info, pump, &DA15080050031, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050032, sizeof(A15080050032), &info, pump, &DA15080050032, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050033, sizeof(A15080050033), &info, pump, &DA15080050033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050034, sizeof(A15080050034), &info, pump, &DA15080050034, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050035, sizeof(A15080050035), &info, pump, &DA15080050035, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050036, sizeof(A15080050036), &info, pump, &DA15080050036, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050037, sizeof(A15080050037), &info, pump, &DA15080050037, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050038, sizeof(A15080050038), &info, pump, &DA15080050038, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050039, sizeof(A15080050039), &info, pump, &DA15080050039, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050040, sizeof(A15080050040), &info, pump, &DA15080050040, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050041, sizeof(A15080050041), &info, pump, &DA15080050041, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050042, sizeof(A15080050042), &info, pump, &DA15080050042, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050043, sizeof(A15080050043), &info, pump, &DA15080050043, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050044, sizeof(A15080050044), &info, pump, &DA15080050044, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050045, sizeof(A15080050045), &info, pump, &DA15080050045, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050046, sizeof(A15080050046), &info, pump, &DA15080050046, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050047, sizeof(A15080050047), &info, pump, &DA15080050047, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050048, sizeof(A15080050048), &info, pump, &DA15080050048, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050049, sizeof(A15080050049), &info, pump, &DA15080050049, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050050, sizeof(A15080050050), &info, pump, &DA15080050050, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050051, sizeof(A15080050051), &info, pump, &DA15080050051, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050052, sizeof(A15080050052), &info, pump, &DA15080050052, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050053, sizeof(A15080050053), &info, pump, &DA15080050053, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050054, sizeof(A15080050054), &info, pump, &DA15080050054, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050055, sizeof(A15080050055), &info, pump, &DA15080050055, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050056, sizeof(A15080050056), &info, pump, &DA15080050056, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050057, sizeof(A15080050057), &info, pump, &DA15080050057, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050058, sizeof(A15080050058), &info, pump, &DA15080050058, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050059, sizeof(A15080050059), &info, pump, &DA15080050059, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050060, sizeof(A15080050060), &info, pump, &DA15080050060, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050061, sizeof(A15080050061), &info, pump, &DA15080050061, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050062, sizeof(A15080050062), &info, pump, &DA15080050062, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050063, sizeof(A15080050063), &info, pump, &DA15080050063, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050064, sizeof(A15080050064), &info, pump, &DA15080050064, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050065, sizeof(A15080050065), &info, pump, &DA15080050065, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050066, sizeof(A15080050066), &info, pump, &DA15080050066, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050067, sizeof(A15080050067), &info, pump, &DA15080050067, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050068, sizeof(A15080050068), &info, pump, &DA15080050068, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050069, sizeof(A15080050069), &info, pump, &DA15080050069, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050070, sizeof(A15080050070), &info, pump, &DA15080050070, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050071, sizeof(A15080050071), &info, pump, &DA15080050071, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050072, sizeof(A15080050072), &info, pump, &DA15080050072, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050073, sizeof(A15080050073), &info, pump, &DA15080050073, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050074, sizeof(A15080050074), &info, pump, &DA15080050074, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050075, sizeof(A15080050075), &info, pump, &DA15080050075, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050076, sizeof(A15080050076), &info, pump, &DA15080050076, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050077, sizeof(A15080050077), &info, pump, &DA15080050077, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050078, sizeof(A15080050078), &info, pump, &DA15080050078, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050079, sizeof(A15080050079), &info, pump, &DA15080050079, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050080, sizeof(A15080050080), &info, pump, &DA15080050080, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050081, sizeof(A15080050081), &info, pump, &DA15080050081, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050082, sizeof(A15080050082), &info, pump, &DA15080050082, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050083, sizeof(A15080050083), &info, pump, &DA15080050083, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050084, sizeof(A15080050084), &info, pump, &DA15080050084, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050085, sizeof(A15080050085), &info, pump, &DA15080050085, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050086, sizeof(A15080050086), &info, pump, &DA15080050086, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050087, sizeof(A15080050087), &info, pump, &DA15080050087, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050088, sizeof(A15080050088), &info, pump, &DA15080050088, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050089, sizeof(A15080050089), &info, pump, &DA15080050089, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050090, sizeof(A15080050090), &info, pump, &DA15080050090, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050091, sizeof(A15080050091), &info, pump, &DA15080050091, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050092, sizeof(A15080050092), &info, pump, &DA15080050092, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050093, sizeof(A15080050093), &info, pump, &DA15080050093, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050094, sizeof(A15080050094), &info, pump, &DA15080050094, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050095, sizeof(A15080050095), &info, pump, &DA15080050095, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050096, sizeof(A15080050096), &info, pump, &DA15080050096, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050097, sizeof(A15080050097), &info, pump, &DA15080050097, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050098, sizeof(A15080050098), &info, pump, &DA15080050098, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050099, sizeof(A15080050099), &info, pump, &DA15080050099, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050100, sizeof(A15080050100), &info, pump, &DA15080050100, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050101, sizeof(A15080050101), &info, pump, &DA15080050101, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050102, sizeof(A15080050102), &info, pump, &DA15080050102, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050103, sizeof(A15080050103), &info, pump, &DA15080050103, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050105, sizeof(A15080050105), &info, pump, &DA15080050105, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050106, sizeof(A15080050106), &info, pump, &DA15080050106, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050107, sizeof(A15080050107), &info, pump, &DA15080050107, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050108, sizeof(A15080050108), &info, pump, &DA15080050108, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050109, sizeof(A15080050109), &info, pump, &DA15080050109, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050110, sizeof(A15080050110), &info, pump, &DA15080050110, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050111, sizeof(A15080050111), &info, pump, &DA15080050111, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050112, sizeof(A15080050112), &info, pump, &DA15080050112, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050113, sizeof(A15080050113), &info, pump, &DA15080050113, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050114, sizeof(A15080050114), &info, pump, &DA15080050114, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050115, sizeof(A15080050115), &info, pump, &DA15080050115, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050116, sizeof(A15080050116), &info, pump, &DA15080050116, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050117, sizeof(A15080050117), &info, pump, &DA15080050117, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050118, sizeof(A15080050118), &info, pump, &DA15080050118, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050119, sizeof(A15080050119), &info, pump, &DA15080050119, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050120, sizeof(A15080050120), &info, pump, &DA15080050120, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050121, sizeof(A15080050121), &info, pump, &DA15080050121, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050122, sizeof(A15080050122), &info, pump, &DA15080050122, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050123, sizeof(A15080050123), &info, pump, &DA15080050123, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050124, sizeof(A15080050124), &info, pump, &DA15080050124, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050126, sizeof(A15080050126), &info, pump, &DA15080050126, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050127, sizeof(A15080050127), &info, pump, &DA15080050127, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050128, sizeof(A15080050128), &info, pump, &DA15080050128, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050129, sizeof(A15080050129), &info, pump, &DA15080050129, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050130, sizeof(A15080050130), &info, pump, &DA15080050130, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050131, sizeof(A15080050131), &info, pump, &DA15080050131, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050132, sizeof(A15080050132), &info, pump, &DA15080050132, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050133, sizeof(A15080050133), &info, pump, &DA15080050133, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050134, sizeof(A15080050134), &info, pump, &DA15080050134, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050135, sizeof(A15080050135), &info, pump, &DA15080050135, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050136, sizeof(A15080050136), &info, pump, &DA15080050136, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050137, sizeof(A15080050137), &info, pump, &DA15080050137, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050138, sizeof(A15080050138), &info, pump, &DA15080050138, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050139, sizeof(A15080050139), &info, pump, &DA15080050139, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050140, sizeof(A15080050140), &info, pump, &DA15080050140, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050142, sizeof(A15080050142), &info, pump, &DA15080050142, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050143, sizeof(A15080050143), &info, pump, &DA15080050143, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050144, sizeof(A15080050144), &info, pump, &DA15080050144, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050148, sizeof(A15080050148), &info, pump, &DA15080050148, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050149, sizeof(A15080050149), &info, pump, &DA15080050149, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050150, sizeof(A15080050150), &info, pump, &DA15080050150, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050151, sizeof(A15080050151), &info, pump, &DA15080050151, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050161, sizeof(A15080050161), &info, pump, &DA15080050161, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050162, sizeof(A15080050162), &info, pump, &DA15080050162, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050163, sizeof(A15080050163), &info, pump, &DA15080050163, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050164, sizeof(A15080050164), &info, pump, &DA15080050164, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010024, sizeof(A15090010024), &info, pump, &DA15090010024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010026, sizeof(A15090010026), &info, pump, &DA15090010026, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010040, sizeof(A15090010040), &info, pump, &DA15090010040, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010041, sizeof(A15090010041), &info, pump, &DA15090010041, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010077, sizeof(A15090010077), &info, pump, &DA15090010077, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910016, sizeof(A15090910016), &info, pump, &DA15090910016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910017, sizeof(A15090910017), &info, pump, &DA15090910017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910019, sizeof(A15090910019), &info, pump, &DA15090910019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910022, sizeof(A15090910022), &info, pump, &DA15090910022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910023, sizeof(A15090910023), &info, pump, &DA15090910023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000031, sizeof(A15200000031), &info, pump, &DA15200000031, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000032, sizeof(A15200000032), &info, pump, &DA15200000032, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000034, sizeof(A15200000034), &info, pump, &DA15200000034, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000044, sizeof(A15200000044), &info, pump, &DA15200000044, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000048, sizeof(A15200000048), &info, pump, &DA15200000048, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000049, sizeof(A15200000049), &info, pump, &DA15200000049, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000058, sizeof(A15200000058), &info, pump, &DA15200000058, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000059, sizeof(A15200000059), &info, pump, &DA15200000059, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000061, sizeof(A15200000061), &info, pump, &DA15200000061, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000068, sizeof(A15200000068), &info, pump, &DA15200000068, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000069, sizeof(A15200000069), &info, pump, &DA15200000069, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000070, sizeof(A15200000070), &info, pump, &DA15200000070, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000071, sizeof(A15200000071), &info, pump, &DA15200000071, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000072, sizeof(A15200000072), &info, pump, &DA15200000072, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000073, sizeof(A15200000073), &info, pump, &DA15200000073, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000074, sizeof(A15200000074), &info, pump, &DA15200000074, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000075, sizeof(A15200000075), &info, pump, &DA15200000075, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000014, sizeof(A16110000014), &info, pump, &DA16110000014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000017, sizeof(A16110000017), &info, pump, &DA16110000017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000018, sizeof(A16110000018), &info, pump, &DA16110000018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000019, sizeof(A16110000019), &info, pump, &DA16110000019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000020, sizeof(A16110000020), &info, pump, &DA16110000020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000001, sizeof(A18010000001), &info, pump, &DA18010000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000006, sizeof(A18010000006), &info, pump, &DA18010000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000008, sizeof(A18010000008), &info, pump, &DA18010000008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000010, sizeof(A18010000010), &info, pump, &DA18010000010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000012, sizeof(A18010000012), &info, pump, &DA18010000012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000013, sizeof(A18010000013), &info, pump, &DA18010000013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000014, sizeof(A18010000014), &info, pump, &DA18010000014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000015, sizeof(A18010000015), &info, pump, &DA18010000015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000016, sizeof(A18010000016), &info, pump, &DA18010000016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000017, sizeof(A18010000017), &info, pump, &DA18010000017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000018, sizeof(A18010000018), &info, pump, &DA18010000018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000021, sizeof(A18010000021), &info, pump, &DA18010000021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000023, sizeof(A18010000023), &info, pump, &DA18010000023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000024, sizeof(A18010000024), &info, pump, &DA18010000024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000031, sizeof(A18010000031), &info, pump, &DA18010000031, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000037, sizeof(A18010000037), &info, pump, &DA18010000037, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000038, sizeof(A18010000038), &info, pump, &DA18010000038, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000040, sizeof(A18010000040), &info, pump, &DA18010000040, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000042, sizeof(A18010000042), &info, pump, &DA18010000042, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18020000001, sizeof(A18020000001), &info, pump, &DA18020000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18020000002, sizeof(A18020000002), &info, pump, &DA18020000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18020000003, sizeof(A18020000003), &info, pump, &DA18020000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18020000004, sizeof(A18020000004), &info, pump, &DA18020000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18020000005, sizeof(A18020000005), &info, pump, &DA18020000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18020000006, sizeof(A18020000006), &info, pump, &DA18020000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18020000008, sizeof(A18020000008), &info, pump, &DA18020000008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18020000009, sizeof(A18020000009), &info, pump, &DA18020000009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18020000010, sizeof(A18020000010), &info, pump, &DA18020000010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18020000011, sizeof(A18020000011), &info, pump, &DA18020000011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18030000001, sizeof(A18030000001), &info, pump, &DA18030000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18030000002, sizeof(A18030000002), &info, pump, &DA18030000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18030000004, sizeof(A18030000004), &info, pump, &DA18030000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18030000005, sizeof(A18030000005), &info, pump, &DA18030000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18040000001, sizeof(A18040000001), &info, pump, &DA18040000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18040000002, sizeof(A18040000002), &info, pump, &DA18040000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18040000003, sizeof(A18040000003), &info, pump, &DA18040000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18040000004, sizeof(A18040000004), &info, pump, &DA18040000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18050000002, sizeof(A18050000002), &info, pump, &DA18050000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18050000003, sizeof(A18050000003), &info, pump, &DA18050000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18050000004, sizeof(A18050000004), &info, pump, &DA18050000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18050000005, sizeof(A18050000005), &info, pump, &DA18050000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18050000006, sizeof(A18050000006), &info, pump, &DA18050000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18050000007, sizeof(A18050000007), &info, pump, &DA18050000007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18050000008, sizeof(A18050000008), &info, pump, &DA18050000008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18050000031, sizeof(A18050000031), &info, pump, &DA18050000031, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18060000007, sizeof(A18060000007), &info, pump, &DA18060000007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18060000008, sizeof(A18060000008), &info, pump, &DA18060000008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18060000009, sizeof(A18060000009), &info, pump, &DA18060000009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18060000011, sizeof(A18060000011), &info, pump, &DA18060000011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18070000002, sizeof(A18070000002), &info, pump, &DA18070000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18070000003, sizeof(A18070000003), &info, pump, &DA18070000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18070000004, sizeof(A18070000004), &info, pump, &DA18070000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18070000005, sizeof(A18070000005), &info, pump, &DA18070000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18070000006, sizeof(A18070000006), &info, pump, &DA18070000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18070000010, sizeof(A18070000010), &info, pump, &DA18070000010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18070000033, sizeof(A18070000033), &info, pump, &DA18070000033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18150000001, sizeof(A18150000001), &info, pump, &DA18150000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010020001, sizeof(A28010020001), &info, pump, &DA28010020001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010020002, sizeof(A28010020002), &info, pump, &DA28010020002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010020012, sizeof(A28010020012), &info, pump, &DA28010020012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010020052, sizeof(A28010020052), &info, pump, &DA28010020052, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010020101, sizeof(A28010020101), &info, pump, &DA28010020101, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010021103, sizeof(A28010021103), &info, pump, &DA28010021103, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010021207, sizeof(A28010021207), &info, pump, &DA28010021207, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010021405, sizeof(A28010021405), &info, pump, &DA28010021405, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010021406, sizeof(A28010021406), &info, pump, &DA28010021406, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010021407, sizeof(A28010021407), &info, pump, &DA28010021407, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010021408, sizeof(A28010021408), &info, pump, &DA28010021408, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010021409, sizeof(A28010021409), &info, pump, &DA28010021409, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010021410, sizeof(A28010021410), &info, pump, &DA28010021410, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010021411, sizeof(A28010021411), &info, pump, &DA28010021411, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010021412, sizeof(A28010021412), &info, pump, &DA28010021412, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010021413, sizeof(A28010021413), &info, pump, &DA28010021413, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010021414, sizeof(A28010021414), &info, pump, &DA28010021414, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010021415, sizeof(A28010021415), &info, pump, &DA28010021415, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010021416, sizeof(A28010021416), &info, pump, &DA28010021416, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010021417, sizeof(A28010021417), &info, pump, &DA28010021417, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010030001, sizeof(A28010030001), &info, pump, &DA28010030001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010030002, sizeof(A28010030002), &info, pump, &DA28010030002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010030003, sizeof(A28010030003), &info, pump, &DA28010030003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010030004, sizeof(A28010030004), &info, pump, &DA28010030004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010030005, sizeof(A28010030005), &info, pump, &DA28010030005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010030006, sizeof(A28010030006), &info, pump, &DA28010030006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010030007, sizeof(A28010030007), &info, pump, &DA28010030007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010030008, sizeof(A28010030008), &info, pump, &DA28010030008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010030010, sizeof(A28010030010), &info, pump, &DA28010030010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010030011, sizeof(A28010030011), &info, pump, &DA28010030011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010030012, sizeof(A28010030012), &info, pump, &DA28010030012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010030013, sizeof(A28010030013), &info, pump, &DA28010030013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010030014, sizeof(A28010030014), &info, pump, &DA28010030014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010030015, sizeof(A28010030015), &info, pump, &DA28010030015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010030016, sizeof(A28010030016), &info, pump, &DA28010030016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010040391, sizeof(A28010040391), &info, pump, &DA28010040391, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010040392, sizeof(A28010040392), &info, pump, &DA28010040392, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010040393, sizeof(A28010040393), &info, pump, &DA28010040393, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010040394, sizeof(A28010040394), &info, pump, &DA28010040394, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010050271, sizeof(A28010050271), &info, pump, &DA28010050271, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010050272, sizeof(A28010050272), &info, pump, &DA28010050272, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010050273, sizeof(A28010050273), &info, pump, &DA28010050273, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010050274, sizeof(A28010050274), &info, pump, &DA28010050274, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010050275, sizeof(A28010050275), &info, pump, &DA28010050275, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28010050276, sizeof(A28010050276), &info, pump, &DA28010050276, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28014040001, sizeof(A28014040001), &info, pump, &DA28014040001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020020001, sizeof(A28020020001), &info, pump, &DA28020020001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020020002, sizeof(A28020020002), &info, pump, &DA28020020002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020020003, sizeof(A28020020003), &info, pump, &DA28020020003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020020004, sizeof(A28020020004), &info, pump, &DA28020020004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020020005, sizeof(A28020020005), &info, pump, &DA28020020005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020020006, sizeof(A28020020006), &info, pump, &DA28020020006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020020007, sizeof(A28020020007), &info, pump, &DA28020020007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020030001, sizeof(A28020030001), &info, pump, &DA28020030001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020030002, sizeof(A28020030002), &info, pump, &DA28020030002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020030003, sizeof(A28020030003), &info, pump, &DA28020030003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020030004, sizeof(A28020030004), &info, pump, &DA28020030004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020030005, sizeof(A28020030005), &info, pump, &DA28020030005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020030006, sizeof(A28020030006), &info, pump, &DA28020030006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020041201, sizeof(A28020041201), &info, pump, &DA28020041201, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020041202, sizeof(A28020041202), &info, pump, &DA28020041202, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020041203, sizeof(A28020041203), &info, pump, &DA28020041203, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020041204, sizeof(A28020041204), &info, pump, &DA28020041204, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020050001, sizeof(A28020050001), &info, pump, &DA28020050001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28020940002, sizeof(A28020940002), &info, pump, &DA28020940002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28030020001, sizeof(A28030020001), &info, pump, &DA28030020001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28030020002, sizeof(A28030020002), &info, pump, &DA28030020002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28030020003, sizeof(A28030020003), &info, pump, &DA28030020003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28030030001, sizeof(A28030030001), &info, pump, &DA28030030001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28030030002, sizeof(A28030030002), &info, pump, &DA28030030002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28030030003, sizeof(A28030030003), &info, pump, &DA28030030003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28030030004, sizeof(A28030030004), &info, pump, &DA28030030004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28030041231, sizeof(A28030041231), &info, pump, &DA28030041231, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28030041232, sizeof(A28030041232), &info, pump, &DA28030041232, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28030041233, sizeof(A28030041233), &info, pump, &DA28030041233, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28040020001, sizeof(A28040020001), &info, pump, &DA28040020001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28040020002, sizeof(A28040020002), &info, pump, &DA28040020002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28040020003, sizeof(A28040020003), &info, pump, &DA28040020003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28040030001, sizeof(A28040030001), &info, pump, &DA28040030001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28040030002, sizeof(A28040030002), &info, pump, &DA28040030002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28040030003, sizeof(A28040030003), &info, pump, &DA28040030003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28040030004, sizeof(A28040030004), &info, pump, &DA28040030004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28050020001, sizeof(A28050020001), &info, pump, &DA28050020001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28050020002, sizeof(A28050020002), &info, pump, &DA28050020002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28050020003, sizeof(A28050020003), &info, pump, &DA28050020003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28050020004, sizeof(A28050020004), &info, pump, &DA28050020004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28050020005, sizeof(A28050020005), &info, pump, &DA28050020005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28050020006, sizeof(A28050020006), &info, pump, &DA28050020006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28050030001, sizeof(A28050030001), &info, pump, &DA28050030001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28050030002, sizeof(A28050030002), &info, pump, &DA28050030002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28050030003, sizeof(A28050030003), &info, pump, &DA28050030003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28050030004, sizeof(A28050030004), &info, pump, &DA28050030004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28050030005, sizeof(A28050030005), &info, pump, &DA28050030005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28050040001, sizeof(A28050040001), &info, pump, &DA28050040001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28060025602, sizeof(A28060025602), &info, pump, &DA28060025602, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28060025603, sizeof(A28060025603), &info, pump, &DA28060025603, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28060025604, sizeof(A28060025604), &info, pump, &DA28060025604, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28060025605, sizeof(A28060025605), &info, pump, &DA28060025605, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28060025606, sizeof(A28060025606), &info, pump, &DA28060025606, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28060025607, sizeof(A28060025607), &info, pump, &DA28060025607, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28060030001, sizeof(A28060030001), &info, pump, &DA28060030001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28060030003, sizeof(A28060030003), &info, pump, &DA28060030003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28060030004, sizeof(A28060030004), &info, pump, &DA28060030004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28060030005, sizeof(A28060030005), &info, pump, &DA28060030005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28061140002, sizeof(A28061140002), &info, pump, &DA28061140002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28070020001, sizeof(A28070020001), &info, pump, &DA28070020001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28070020002, sizeof(A28070020002), &info, pump, &DA28070020002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28070020003, sizeof(A28070020003), &info, pump, &DA28070020003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28070020004, sizeof(A28070020004), &info, pump, &DA28070020004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28070020005, sizeof(A28070020005), &info, pump, &DA28070020005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28070030001, sizeof(A28070030001), &info, pump, &DA28070030001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A28070030003, sizeof(A28070030003), &info, pump, &DA28070030003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37270300001, sizeof(A37270300001), &info, pump, &DA37270300001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37270400001, sizeof(A37270400001), &info, pump, &DA37270400001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37270500001, sizeof(A37270500001), &info, pump, &DA37270500001, 0);

    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A300BLK, sizeof(A300BLK), &info, pump, &DA300BLK, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A338, sizeof(A338), &info, pump, &DA338, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A357Magnum, sizeof(A357Magnum), &info, pump, &DA357Magnum, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A12Gauge, sizeof(A12Gauge), &info, pump, &DA12Gauge, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A127x55mm, sizeof(A127x55mm), &info, pump, &DA127x55mm, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A46x30mm, sizeof(A46x30mm), &info, pump, &DA46x30mm, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A45ACP, sizeof(A45ACP), &info, pump, &DA45ACP, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A545x39mm, sizeof(A545x39mm), &info, pump, &DA545x39mm, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A556x45mm, sizeof(A556x45mm), &info, pump, &DA556x45mm, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A57x28mm, sizeof(A57x28mm), &info, pump, &DA57x28mm, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A58x42mm, sizeof(A58x42mm), &info, pump, &DA58x42mm, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A50AE, sizeof(A50AE), &info, pump, &DA50AE, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A68x51mm, sizeof(A68x51mm), &info, pump, &DA68x51mm, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A762x39mm, sizeof(A762x39mm), &info, pump, &DA762x39mm, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A762x51mm, sizeof(A762x51mm), &info, pump, &DA762x51mm, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A762x54mm, sizeof(A762x54mm), &info, pump, &DA762x54mm, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A9x19mm, sizeof(A9x19mm), &info, pump, &DA9x19mm, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A9x39mm, sizeof(A9x39mm), &info, pump, &DA9x39mm, 0);

    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A巴克什白卡, sizeof(A巴克什白卡), &info, pump, &DA巴克什白卡, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A巴克什金卡, sizeof(A巴克什金卡), &info, pump, &DA巴克什金卡, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A航天基地白卡, sizeof(A航天基地白卡), &info, pump, &DA航天基地白卡, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A航天基地金卡, sizeof(A航天基地金卡), &info, pump, &DA航天基地金卡, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A长弓溪谷白卡, sizeof(A长弓溪谷白卡), &info, pump, &DA长弓溪谷白卡, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A长弓溪谷金卡, sizeof(A长弓溪谷金卡), &info, pump, &DA长弓溪谷金卡, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A零号大坝白卡, sizeof(A零号大坝白卡), &info, pump, &DA零号大坝白卡, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A零号大坝金卡, sizeof(A零号大坝金卡), &info, pump, &DA零号大坝金卡, 0);

    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 快递箱, sizeof(快递箱), &info, pump, &D快递箱, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 医疗包, sizeof(医疗包), &info, pump, &D医疗包, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 收纳盒, sizeof(收纳盒), &info, pump, &D收纳盒, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 电脑机箱, sizeof(电脑机箱), &info, pump, &D电脑机箱, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 垃圾箱, sizeof(垃圾箱), &info, pump, &D垃圾箱, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 抽屉柜, sizeof(抽屉柜), &info, pump, &D抽屉柜, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 一件衣服, sizeof(一件衣服), &info, pump, &D一件衣服, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 保险箱, sizeof(保险箱), &info, pump, &D保险箱, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 大武器箱, sizeof(大武器箱), &info, pump, &D大武器箱, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 旅行包, sizeof(旅行包), &info, pump, &D旅行包, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 鸟窝, sizeof(鸟窝), &info, pump, &D鸟窝, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 弹药箱, sizeof(弹药箱), &info, pump, &D弹药箱, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 高级旅行箱, sizeof(高级旅行箱), &info, pump, &D高级旅行箱, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 工具柜, sizeof(工具柜), &info, pump, &D工具柜, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 服务器, sizeof(服务器), &info, pump, &D服务器, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 手提箱, sizeof(手提箱), &info, pump, &D手提箱, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 医疗物资堆, sizeof(医疗物资堆), &info, pump, &D医疗物资堆, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 航空储物箱, sizeof(航空储物箱), &info, pump, &D航空储物箱, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 藏匿物, sizeof(藏匿物), &info, pump, &D藏匿物, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 野外物资箱, sizeof(野外物资箱), &info, pump, &D野外物资箱, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 小保险箱, sizeof(小保险箱), &info, pump, &D小保险箱, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 登山包, sizeof(登山包), &info, pump, &D登山包, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, 高级储物箱, sizeof(高级储物箱), &info, pump, &D高级储物箱, 0);
}


std::map<std::string, Item> initializeItem() {
    return {

        {"15080050152", {u8"Relink脑机实验数据-雷恩",NULL, 3, 7269}},
        {"15080050153", {u8"Relink脑机实验数据-老千", NULL,3, 9900}},
        {"15080050154", {u8"Relink脑机实验数据-白老头", NULL,3, 8973}},
        {"15080050155", {u8"Relink脑机实验数据-锤哥", NULL,4, 15735}},
        {"15080050156", {u8"Relink脑机实验数据-加文", NULL,4, 15461}},
        {"15080050157", {u8"Relink脑机实验数据-安迪", NULL,4, 19575}},
        {"15080050158", {u8"Relink脑机实验数据-呐喊先生", NULL,4, 18320}},
        {"15080050159", {u8"Relink2.0脑机实验数据-阿明长老", NULL,5, 60649}},
        {"15080050160", {u8"Relink2.0脑机实验数据-准神", NULL,5, 55225}},

        //枪械大类
        // 步枪
        {"18010000001", {u8"M4A1突击步枪", DA18010000001, 0, 92637}}, // 步枪
        {"18010000006", {u8"AKM突击步枪", DA18010000006, 0, 87652}}, // 步枪
        {"18010000008", {u8"QBZ95-1突击步枪", DA18010000008, 0, 47311}}, // 步枪
        {"18010000010", {u8"AKS-74U突击步枪", DA18010000010, 0, 11824}}, // 步枪
        {"18010000012", {u8"ASh-12战斗步枪", DA18010000012, 0, 134213}}, // 步枪
        {"18010000013", {u8"K416突击步枪", DA18010000013, 0, 127767}}, // 步枪
        {"18010000014", {u8"M16A4突击步枪", DA18010000014, 0, 12055}}, // 步枪
        {"18010000015", {u8"AUG突击步枪", DA18010000015, 0, 121721}}, // 步枪
        {"18010000016", {u8"M7战斗步枪", DA18010000016, 0, 92842}}, // 步枪
        {"18010000017", {u8"SG552突击步枪", DA18010000017, 0, 48971}}, // 步枪
        {"18010000018", {u8"AK-12突击步枪", DA18010000018, 0, 87738}}, // 步枪
        {"18010000021", {u8"SCAR-H战斗步枪", DA18010000021, 0, 116875}}, // 步枪
        {"18010000023", {u8"G3战斗步枪", DA18010000023, 0, 50772}}, // 步枪
        {"18010000024", {u8"PTR-32突击步枪", DA18010000024, 0, 48081}}, // 步枪
        {"18010000031", {u8"CAR-15突击步枪", DA18010000031, 0, 12067}}, // 步枪
        {"18010000037", {u8"AS Val突击步枪", DA18010000037, 0, 136326}}, // 步枪
        {"18010000038", {u8"腾龙突击步枪", DA18010000038, 0, 109914}}, // 步枪
        {"18010000040", {u8"K437突击步枪", DA18010000040, 0, 159745}}, // 步枪
        {"18010000042", {u8"KC17突击步枪", DA18010000042, 0, 0}}, // 步枪

        // 冲锋枪
        {"18020000001", {u8"MP5冲锋枪", DA18020000001, 0, 58266}}, // 冲锋枪
        {"18020000002", {u8"P90冲锋枪", DA18020000002, 0, 91951}}, // 冲锋枪
        {"18020000003", {u8"Vector冲锋枪", DA18020000003, 0, 126544}}, // 冲锋枪
        {"18020000004", {u8"UZI冲锋枪", DA18020000004, 0, 11777}}, // 冲锋枪
        {"18020000005", {u8"野牛冲锋枪", DA18020000005, 0, 11841}}, // 冲锋枪
        {"18020000006", {u8"SMG-45冲锋枪", DA18020000006, 0, 57328}}, // 冲锋枪
        {"18020000008", {u8"SR-3M紧凑突击步枪", DA18020000008, 0, 126170}}, // 冲锋枪
        {"18020000009", {u8"勇士冲锋枪", DA18020000009, 0, 52679}}, // 冲锋枪
        {"18020000010", {u8"MP7冲锋枪", DA18020000010, 0, 136039}}, // 冲锋枪
        {"18020000011", {u8"QCQ171冲锋枪", DA18020000011, 0, 107972}}, // 冲锋枪

        // 霰弹枪
        {"18030000001", {u8"M1014霰弹枪", DA18030000001, 0, 37432}}, // 霰弹枪
        {"18030000002", {u8"S12K霰弹枪", DA18030000002, 0, 49256}}, // 霰弹枪
        {"18030000004", {u8"M870霰弹枪", DA18030000004, 0, 4757}}, // 霰弹枪
        {"18030000005", {u8"725双管霰弹枪", DA18030000005, 0, 43092}}, // 霰弹枪

        // 轻机枪
        {"18040000001", {u8"PKM通用机枪", DA18040000001, 0, 103111}}, // 轻机枪
        {"18040000002", {u8"M249轻机枪", DA18040000002, 0, 80227}}, // 轻机枪
        {"18040000003", {u8"M250通用机枪", DA18040000003, 0, 175262}}, // 轻机枪
        {"18040000004", {u8"QJB201轻机枪", DA18040000004, 0, 108199}}, // 轻机枪

        // 精确射手步枪
        {"18050000002", {u8"Mini-14射手步枪", DA18050000002, 0, 35848}}, // 精确射手步枪
        {"18050000003", {u8"VSS射手步枪", DA18050000003, 0, 46303}}, // 精确射手步枪
        {"18050000004", {u8"SVD狙击步枪", DA18050000004, 0, 114173}}, // 精确射手步枪
        {"18050000005", {u8"M14射手步枪", DA18050000005, 0, 117459}}, // 精确射手步枪
        {"18050000006", {u8"SKS射手步枪", DA18050000006, 0, 41050}}, // 精确射手步枪
        {"18050000007", {u8"SR-25射手步枪", DA18050000007, 0, 145841}}, // 精确射手步枪
        {"18050000008", {u8"SR9射手步枪", DA18050000008, 0, 10596}}, // 精确射手步枪
        {"18050000031", {u8"PSG-1射手步枪", DA18050000031, 0, 123750}}, // 精确射手步枪

        // 狙击步枪
        {"18060000007", {u8"SV-98狙击步枪", DA18060000007, 0, 67353}}, // 狙击步枪
        {"18060000008", {u8"R93狙击步枪", DA18060000008, 0, 71940}}, // 狙击步枪
        {"18060000009", {u8"M700狙击步枪", DA18060000009, 0, 109783}}, // 狙击步枪
        {"18060000011", {u8"AWM狙击步枪", DA18060000011, 0, 293127}}, // 狙击步枪

        // 手枪
        {"18070000002", {u8"QSZ92G", DA18070000002, 0, 4697}}, // 手枪
        {"18070000003", {u8".357左轮", DA18070000003, 0, 13353}}, // 手枪
        {"18070000004", {u8"沙漠之鹰", DA18070000004, 0, 16921}}, // 手枪
        {"18070000005", {u8"G18", DA18070000005, 0, 18421}}, // 手枪
        {"18070000006", {u8"93R", DA18070000006, 0, 15719}}, // 手枪
        {"18070000010", {u8"G17", DA18070000010, 0, 4703}}, // 手枪
        {"18070000033", {u8"M1911", DA18070000033, 0, 16926}}, // 手枪

        // 特殊武器
        {"18150000001", {u8"复合弓", DA18150000001, 0, 97434}}, // 特殊武器
        //枪械大类

        //装备大类

        // 头盔
        {"11010006002", {u8"H70 精英头盔", DA11010006002, 6, 960238}}, // 头盔
        {"11010006003", {u8"DICH-9重型头盔", DA11010006003, 6, 0}}, // 头盔
        {"11010006004", {u8"GT5 指挥官头盔", DA11010006004, 6, 0}}, // 头盔
        {"11010006007", {u8"H70 夜视精英头盔", DA11010006007, 6, 0}}, // 头盔
        {"11010005001", {u8"Mask-1铁壁头盔", DA11010005001, 5, 181565}}, // 头盔
        {"11010005002", {u8"H09 防暴头盔", DA11010005002, 5, 236858}}, // 头盔
        {"11010005003", {u8"DICH-1战术头盔", DA11010005003, 5, 288785}}, // 头盔
        {"11010005004", {u8"GN 重型头盔", DA11010005004, 5, 271231}}, // 头盔
        {"11010005009", {u8"GN 重型夜视头盔", DA11010005009, 5, 368654}}, // 头盔
        {"11010005010", {u8"GN 久战重型夜视头盔", DA11010005010, 5, 213659}}, // 头盔
        {"11010004001", {u8"D6 战术头盔", DA11010004001, 4, 71009}}, // 头盔
        {"11010004002", {u8"MHS 战术头盔", DA11010004002, 4, 109012}}, // 头盔
        {"11010004003", {u8"DICH 训练头盔", DA11010004003, 4, 165785}}, // 头盔
        {"11010004004", {u8"GT1 战术头盔", DA11010004004, 4, 152770}}, // 头盔
        {"11010003001", {u8"防暴头盔", DA11010003001, 3, 23027}}, // 头盔
        {"11010003002", {u8"H07 战术头盔", DA11010003002, 3, 26391}}, // 头盔
        {"11010003003", {u8"DAS 防弹头盔", DA11010003003, 3, 40745}}, // 头盔
        {"11010003004", {u8"MC201 头盔", DA11010003004, 3, 51015}}, // 头盔
        {"11010002001", {u8"复古摩托头盔", DA11010002001, 2, 8514}}, // 头盔
        {"11010002002", {u8"H01 战术头盔", DA11010002002, 2, 7878}}, // 头盔
        {"11010002003", {u8"DRO 战术头盔", DA11010002003, 2, 7744}}, // 头盔
        {"11010002004", {u8"MC防弹头盔", DA11010002004, 2, 10016}}, // 头盔
        {"11010001001", {u8"老式钢盔", DA11010001001, 1, 1609}}, // 头盔
        {"11010001002", {u8"安保头盔", DA11010001002, 1, 1850}}, // 头盔
        {"11010001003", {u8"奔尼帽", DA11010001003, 1, 1999}}, // 头盔
        {"11010001004", {u8"户外棒球帽", DA11010001004, 1, 8926}}, // 头盔

        // 护甲
        { "11050006001", {u8"金刚防弹衣", DA11050006001, 6, 0} }, // 护甲
        { "11050006002", {u8"HA-2防弹装甲", DA11050006002, 6, 2984648} }, // 护甲
        { "11050006003", {u8"特里克MAS2.0装甲", DA11050006003, 6, 0} }, // 护甲
        { "11050006004", {u8"泰坦防弹装甲", DA11050006004, 6, 0} }, // 护甲
        { "11050005001", {u8"精英防弹背心", DA11050005001, 5, 356541} }, // 护甲
        { "11050005002", {u8"Hvk-2防弹衣", DA11050005002, 5, 361549} }, // 护甲
        { "11050005003", {u8"FS复合防弹衣", DA11050005003, 5, 375170} }, // 护甲
        { "11050005004", {u8"重型突击背心", DA11050005004, 5, 407026} }, // 护甲
        { "11050004001", {u8"武士防弹背心", DA11050004001, 4, 138377} }, // 护甲
        { "11050004002", {u8"突击手防弹背心", DA11050004002, 4, 163842} }, // 护甲
        { "11050004003", {u8"DT-AVS防弹衣", DA11050004003, 4, 183287} }, // 护甲
        { "11050004004", {u8"MK-2战术背心", DA11050004004, 4, 222141} }, // 护甲
        { "11050004007", {u8"HMP特勤防弹衣", DA11050004007, 4, 141669} }, // 护甲
        { "11050003001", {u8"制式防弹背心", DA11050003001, 3, 36750} }, // 护甲
        { "11050003002", {u8"Hvk快拆防弹衣", DA11050003002, 3, 39056} }, // 护甲
        { "11050003003", {u8"TG-H防弹衣", DA11050003003, 3, 56686} }, // 护甲
        { "11050003004", {u8"射手战术背心", DA11050003004, 3, 65723} }, // 护甲
        { "11050002001", {u8"简易防刺服", DA11050002001, 2, 7121} }, // 护甲
        { "11050002002", {u8"HT战术背心", DA11050002002, 2, 8660} }, // 护甲
        { "11050002003", {u8"TG战术防弹衣", DA11050002003, 2, 9563} }, // 护甲
        { "11050002004", {u8"通用战术背心", DA11050002004, 2, 13583} }, // 护甲
        { "11050001001", {u8"摩托马甲", DA11050001001, 1, 2055} }, // 护甲
        { "11050001002", {u8"安保防弹衣", DA11050001002, 1, 2376} }, // 护甲
        { "11050001003", {u8"尼龙防弹衣", DA11050001003, 1, 2803} }, // 护甲
        { "11050001004", {u8"轻型防弹衣", DA11050001004, 1, 3538} }, // 护甲

        // 胸挂
         { "11070005001", {u8"飓风战术胸挂", DA11070005001, 5, 0} }, // 胸挂
         { "11070005003", {u8"黑鹰野战胸挂", DA11070005003, 5, 0} }, // 胸挂
         { "11070005004", {u8"DAR突击手胸挂", DA11070005004, 5, 0} }, // 胸挂
         { "11070004001", {u8"强袭战术背心", DA11070004001, 4, 30677} }, // 胸挂
         { "11070004002", {u8"突击者战术背心", DA11070004002, 4, 52042} }, // 胸挂
         { "11070004003", {u8"DRC先进侦察胸挂", DA11070004003, 4, 81863} }, // 胸挂
         { "11070004004", {u8"GIR野战胸挂", DA11070004004, 4, 127977} }, // 胸挂
         { "11070003001", {u8"简易携行弹挂", DA11070003001, 3, 5605} }, // 胸挂
         { "11070003002", {u8"HD3战术胸挂", DA11070003002, 3, 6282} }, // 胸挂
         { "11070003003", {u8"DSA战术胸挂", DA11070003003, 3, 7175} }, // 胸挂
         { "11070003004", {u8"G01战术弹挂", DA11070003004, 3, 11522} }, // 胸挂
         { "11070002001", {u8"尼龙挎包", DA11070002001, 2, 3161} }, // 胸挂
         { "11070002002", {u8"HK3便携胸挂", DA11070002002, 2, 3379} }, // 胸挂
         { "11070002003", {u8"D01轻型胸挂", DA11070002003, 2, 3444} }, // 胸挂
         { "11070002004", {u8"通用战术胸挂", DA11070002004, 2, 4129} }, // 胸挂
         { "11070001001", {u8"便携胸包", DA11070001001, 1, 1925} }, // 胸挂
         { "11070001002", {u8"快速侦察胸挂", DA11070001002, 1, 1929} }, // 胸挂
         { "11070001003", {u8"轻型战术胸挂", DA11070001003, 1, 1967} }, // 胸挂
         { "11070001004", {u8"简易挂载包", DA11070001004, 1, 1966} }, // 胸挂

         // 背包
          { "11080006002", {u8"重型登山包", DA11080006002, 6, 591503} }, // 背包
          { "11080006003", {u8"D7战术背包", DA11080006003, 6, 0} }, // 背包
          { "11080006004", {u8"GTO重型战术包", DA11080006004, 6, 0} }, // 背包
          { "11080005001", {u8"ALS背负系统", DA11080005001, 5, 98225} }, // 背包
          { "11080005002", {u8"HLS-2重型背包", DA11080005002, 5, 98941} }, // 背包
          { "11080005003", {u8"D3战术登山包", DA11080005003, 5, 137284} }, // 背包
          { "11080005004", {u8"GT5野战背包", DA11080005004, 5, 179940} }, // 背包
          { "11080004001", {u8"MAP侦察背包", DA11080004001, 4, 45753} }, // 背包
          { "11080004002", {u8"野战徒步背包", DA11080004002, 4, 45495} }, // 背包
          { "11080004003", {u8"D2战术登山包", DA11080004003, 4, 61134} }, // 背包
          { "11080004004", {u8"GT1户外登山包", DA11080004004, 4, 65751} }, // 背包
          { "11080004005", {u8"穿山甲通用战术包", DA11080004005, 4, 62589} }, // 背包
          { "11080003001", {u8"大型登山包", DA11080003001, 3, 9599} }, // 背包
          { "11080003002", {u8"3H战术背包", DA11080003002, 3, 14616} }, // 背包
          { "11080003003", {u8"DASH战术背包", DA11080003003, 3, 17003} }, // 背包
          { "11080003004", {u8"GA野战背包", DA11080003004, 3, 24356} }, // 背包
          { "11080003005", {u8"雨林猎手背包", DA11080003005, 3, 24911} }, // 背包
          { "11080002001", {u8"轻型户外背包", DA11080002001, 2, 7001} }, // 背包
          { "11080002002", {u8"战术快拆背包", DA11080002002, 2, 9371} }, // 背包
          { "11080002003", {u8"突袭战术背包", DA11080002003, 2, 8469} }, // 背包
          { "11080002004", {u8"露营背包", DA11080002004, 2, 8460} }, // 背包
          { "11080001001", {u8"斜挎包", DA11080001001, 1, 2748} }, // 背包
          { "11080001002", {u8"运动背包", DA11080001002, 1, 3972} }, // 背包
          { "11080001003", {u8"旅行背包", DA11080001003, 1, 5199} }, // 背包
          { "11080001004", {u8"DG运动背包", DA11080001004, 1, 6123} }, // 背包
          { "11080001005", {u8"帆布背囊", DA11080001005, 1, 4957} }, // 背包

          //装备大类

          //配件大类

          // 弹匣
           { "13120000049", {u8"M14 30发弹匣", DA13120000049, 4, 27128} }, // 弹匣
           { "13120000150", {u8"SR25 20发弹匣", DA13120000150, 4, 26898} }, // 弹匣
           { "13120000254", {u8"VSS 45发弹匣", DA13120000254, 4, 57799} }, // 弹匣
           { "13120000260", {u8"ASh-12扩容30发弹匣", DA13120000260, 4, 50790} }, // 弹匣
           { "13120000263", {u8"M7 45发6.8弹鼓", DA13120000263, 4, 31934} }, // 弹匣
           { "13120000272", {u8"Vector扩容40发弹匣", DA13120000272, 4, 34559} }, // 弹匣
           { "13120000277", {u8"MP5 50发弹鼓", DA13120000277, 4, 53870} }, // 弹匣
           { "13120000307", {u8"勇士45发扩容弹匣", DA13120000307, 4, 21450} }, // 弹匣
           { "13120000314", {u8"R93 15发弹匣", DA13120000314, 4, 25276} }, // 弹匣
           { "13120000319", {u8"MP7 30发弹匣", DA13120000319, 4, 15217} }, // 弹匣
           { "13120000320", {u8"MP7 40发弹匣", DA13120000320, 4, 36539} }, // 弹匣
           { "13120000321", {u8"MP7 60发弹鼓", DA13120000321, 4, 53282} }, // 弹匣
           { "13120000331", {u8"SR25 30发扩容弹匣", DA13120000331, 4, 50865} }, // 弹匣
           { "13120000333", {u8"AR 60发扩容弹匣", DA13120000333, 4, 61708} }, // 弹匣
           { "13120000341", {u8"新式45发扩容弹匣", DA13120000341, 4, 24317} }, // 弹匣
           { "13120000345", {u8"45发 K437扩容弹匣", DA13120000345, 4, 51805} }, // 弹匣
           { "13120000348", {u8"K437 60发弹鼓", DA13120000348, 4, 23263} }, // 弹匣
           { "13120000053", {u8"M14 50发弹鼓", DA13120000053, 3, 128347} }, // 弹匣
           { "13120000173", {u8"G3 30发弹匣", DA13120000173, 3, 15555} }, // 弹匣
           { "13120000174", {u8"SCARH 50发弹鼓", DA13120000174, 3, 32296} }, // 弹匣
           { "13120000234", {u8"M4扩容45发弹匣", DA13120000234, 3, 26739} }, // 弹匣
           { "13120000235", {u8"M4弹鼓60发", DA13120000235, 3, 42956} }, // 弹匣
           { "13120000239", {u8"AKM延长匣40发", DA13120000239, 3, 25575} }, // 弹匣
           { "13120000241", {u8"AKM大弹鼓70发", DA13120000241, 3, 39324} }, // 弹匣
           { "13120000245", {u8"AKS-74U延长弹匣45发", DA13120000245, 3, 26504} }, // 弹匣
           { "13120000247", {u8"AKS-74U聚合物弹鼓75发", DA13120000247, 3, 43722} }, // 弹匣
           { "13120000249", {u8"M14 20发弹匣", DA13120000249, 3, 16639} }, // 弹匣
           { "13120000250", {u8"SCARH 30发弹匣", DA13120000250, 3, 27435} }, // 弹匣
           { "13120000253", {u8"VSS30发弹匣", DA13120000253, 3, 16398} }, // 弹匣
           { "13120000256", {u8"aug60发", DA13120000256, 3, 25842} }, // 弹匣
           { "13120000262", {u8"M7 30发6.8弹匣", DA13120000262, 3, 23627} }, // 弹匣
           { "13120000267", {u8"Mini-14 30发弹匣", DA13120000267, 3, 51658} }, // 弹匣
           { "13120000271", {u8"Vector扩容30发弹匣", DA13120000271, 3, 15219} }, // 弹匣
           { "13120000273", {u8"Vector扩容CMAG70发", DA13120000273, 3, 86590} }, // 弹匣
           { "13120000286", {u8"M700 10发弹匣", DA13120000286, 3, 16934} }, // 弹匣
           { "13120000291", {u8"S12K扩容24发弹鼓", DA13120000291, 3, 51757} }, // 弹匣
           { "13120000300", {u8"SVD 20发弹匣", DA13120000300, 3, 23177} }, // 弹匣
           { "13120000301", {u8"PKM扩容弹箱", DA13120000301, 3, 36990} }, // 弹匣
           { "13120000317", {u8"SG552 45发扩容弹匣", DA13120000317, 3, 51595} }, // 弹匣
           { "13120000318", {u8"SMG45 40发扩容弹匣", DA13120000318, 3, 34818} }, // 弹匣
           { "13120000330", {u8"PSG 20发扩容弹匣", DA13120000330, 3, 25292} }, // 弹匣
           { "13120000343", {u8"5.8新式45发 扩容弹匣", DA13120000343, 3, 22341} }, // 弹匣
           { "13120000030", {u8"5.56*45 30发聚合物弹匣", DA13120000030, 2, 6186} }, // 弹匣
           { "13120000035", {u8"Mini-14 20发弹匣", DA13120000035, 2, 6323} }, // 弹匣
           { "13120000036", {u8"5.56*45 30发铝匣", DA13120000036, 2, 3442} }, // 弹匣
           { "13120000054", {u8"G3 50发弹鼓", DA13120000054, 2, 22180} }, // 弹匣
           { "13120000240", {u8"AK762弹匣30发（木色）", DA13120000240, 2, 7017} }, // 弹匣
           { "13120000243", {u8"AK545口径30发弹匣", DA13120000243, 2, 3466} }, // 弹匣
           { "13120000246", {u8"AK12聚合物30发弹匣", DA13120000246, 2, 3437} }, // 弹匣
           { "13120000258", {u8"5.8新式60发弹鼓", DA13120000258, 2, 22597} }, // 弹匣
           { "13120000279", {u8"UZI 35发弹匣", DA13120000279, 2, 6494} }, // 弹匣
           { "13120000280", {u8"UZI 45发弹匣", DA13120000280, 2, 14105} }, // 弹匣
           { "13120000282", {u8"野牛 64发弹筒", DA13120000282, 2, 11023} }, // 弹匣
           { "13120000289", {u8"S12K扩容10发弹匣", DA13120000289, 2, 5936} }, // 弹匣
           { "13120000293", {u8"G系手枪25发弹匣", DA13120000293, 2, 4766} }, // 弹匣
           { "13120000294", {u8"G系手枪33发弹匣", DA13120000294, 2, 12583} }, // 弹匣
           { "13120000296", {u8"沙鹰13发弹匣", DA13120000296, 2, 5631} }, // 弹匣
           { "13120000298", {u8"93R 18发弹匣", DA13120000298, 2, 3820} }, // 弹匣
           { "13120000299", {u8"93R 24发弹匣", DA13120000299, 2, 5176} }, // 弹匣
           { "13120000313", {u8"AKM30发聚合物弹匣", DA13120000313, 2, 3396} }, // 弹匣
           { "13120000315", {u8"SG552 30发弹匣", DA13120000315, 2, 3499} }, // 弹匣
           { "13120000327", {u8"AKS74U 30发弹匣", DA13120000327, 2, 3433} }, // 弹匣
           { "13120000329", {u8"5.8新式30发弹匣", DA13120000329, 2, 7008} }, // 弹匣
           { "13120000332", {u8"M250 75发弹链", DA13120000332, 2, 12190} }, // 弹匣
           { "13120000334", {u8"M1911 11发扩容弹匣", DA13120000334, 2, 4296} }, // 弹匣
           { "13120000340", {u8"霰弹快速装填器", DA13120000340, 2, 7710} }, // 弹匣
           { "13120000342", {u8"AR聚合物30发 弹匣", DA13120000342, 2, 7455} }, // 弹匣

           // 瞄具
           { "13110000066", {u8"先进热融合全息瞄准镜", DA13110000066, 6, 62425} }, // 瞄具
           { "13110000067", {u8"先进白热成像战斗瞄准镜", DA13110000067, 6, 131014} }, // 瞄具
           { "13110000068", {u8"八倍先进热成像狙击镜", DA13110000068, 6, 104126} }, // 瞄具
           { "13110000051", {u8"HAMR组合瞄准镜", DA13110000051, 4, 47679} }, // 瞄具
           { "13110000052", {u8"侦察1.5/5可调瞄准镜", DA13110000052, 4, 69162} }, // 瞄具
           { "13110000056", {u8"光学狙击8倍瞄准镜", DA13110000056, 4, 34463} }, // 瞄具
           { "13110000057", {u8"3/7可调倍率狙击镜", DA13110000057, 4, 85973} }, // 瞄具
           { "13110000069", {u8"LPVO多倍率战斗瞄具", DA13110000069, 4, 56708} }, // 瞄具
           { "13110000070", {u8"6/12神射手变倍狙击镜", DA13110000070, 4, 53658} }, // 瞄具
           { "13110000072", {u8"1p-29俄制3倍瞄准镜", DA13110000072, 4, 40006} }, // 瞄具
           { "13110000073", {u8"视点3倍瞄准镜", DA13110000073, 4, 68908} }, // 瞄具
           { "13110000076", {u8"侧置全景红点瞄准镜", DA13110000076, 4, 37427} }, // 瞄具
           { "13110000077", {u8"侧置XRO快速反应瞄准镜", DA13110000077, 4, 35999} }, // 瞄具
           { "13110000078", {u8"侧置微型红点瞄准镜", DA13110000078, 4, 36056} }, // 瞄具
           { "13110000079", {u8"侧置战斗红点瞄准镜", DA13110000079, 4, 35829} }, // 瞄具
           { "13110000082", {u8"M157火控光学系统", DA13110000082, 4, 57816} }, // 瞄具
           { "13110000088", {u8"侧置Osight微型瞄准镜", DA13110000088, 4, 38760} }, // 瞄具
           { "13110000091", {u8"灵眼3/7测距狙击瞄准镜", DA13110000091, 4, 83809} }, // 瞄具
           { "13110000092", {u8"灵眼6/12测距狙击瞄准镜", DA13110000092, 4, 85171} }, // 瞄具
           { "13110000093", {u8"棱镜通用二倍光学瞄具", DA13110000093, 4, 67741} }, // 瞄具
           { "13110000095", {u8"复合弓智能倍镜", DA13110000095, 4, 26085} }, // 瞄具
           { "13110000043", {u8"全景红点瞄准镜", DA13110000043, 3, 37924} }, // 瞄具
           { "13110000044", {u8"XRO快速反应瞄准镜", DA13110000044, 3, 21443} }, // 瞄具
           { "13110000049", {u8"PSO战斗2.5倍瞄准镜", DA13110000049, 3, 20549} }, // 瞄具
           { "13110000053", {u8"XCOG突击3.5倍瞄准镜", DA13110000053, 3, 67413} }, // 瞄具
           { "13110000061", {u8"okp-7反射瞄准镜", DA13110000061, 3, 11950} }, // 瞄具
           { "13110000062", {u8"微型红点瞄准镜", DA13110000062, 3, 23858} }, // 瞄具
           { "13110000063", {u8"战斗红点瞄准镜", DA13110000063, 3, 28228} }, // 瞄具
           { "13110000064", {u8"Cobra准直式瞄准镜", DA13110000064, 3, 21003} }, // 瞄具
           { "13110000087", {u8"Osight微型瞄准镜", DA13110000087, 3, 34684} }, // 瞄具
           { "13110000089", {u8"ACOG精准六倍镜", DA13110000089, 3, 63627} }, // 瞄具
           { "13110000090", {u8"M3狙击镜", DA13110000090, 3, 77790} }, // 瞄具
           { "13210000012", {u8"微型瞄具增高架", DA13210000012, 3, 24192} }, // 瞄具
           { "13210000013", {u8"多用途战术增高架", DA13210000013, 3, 23606} }, // 瞄具
           { "13110000040", {u8"全息瞄准镜", DA13110000040, 2, 5503} }, // 瞄具
           { "13110000042", {u8"俄式准直二倍瞄准镜", DA13110000042, 2, 15917} }, // 瞄具
           { "13110000046", {u8"反射式瞄准镜", DA13110000046, 2, 5489} }, // 瞄具
           { "13110000065", {u8"全息二型瞄准镜", DA13110000065, 2, 5463} }, // 瞄具
           { "13110000081", {u8"PSO狙击8倍瞄准镜", DA13110000081, 2, 11945} }, // 瞄具
           { "13110000085", {u8"AP5000反射式瞄准镜", DA13110000085, 2, 5460} }, // 瞄具

           // 护木
           { "13050000254", {u8"SKS先进护木", DA13050000254, 4, 54531} }, // 护木
           { "13050000325", {u8"M249脚架护木", DA13050000325, 4, 17381} }, // 护木
           { "13200000006", {u8"AWM穹顶套件", DA13200000006, 4, 24362} }, // 护木
           { "13220000001", {u8"95长弓平台套件", DA13220000001, 4, 20781} }, // 护木
           { "13050000178", {u8"SR25精英护木", DA13050000178, 3, 24462} }, // 护木
           { "13050000182", {u8"Mini-14先进枪身系统", DA13050000182, 3, 42107} }, // 护木
           { "13050000183", {u8"M14先进枪身系统", DA13050000183, 3, 134160} }, // 护木
           { "13050000186", {u8"M249导轨护木", DA13050000186, 3, 18598} }, // 护木
           { "13050000233", {u8"M14聚合物一体枪托", DA13050000233, 3, 17692} }, // 护木
           { "13050000234", {u8"M14导轨一体枪托", DA13050000234, 3, 83440} }, // 护木
           { "13050000249", {u8"svd聚合物护木", DA13050000249, 3, 15037} }, // 护木
           { "13050000250", {u8"SVD导轨护木", DA13050000250, 3, 48921} }, // 护木
           { "13050000280", {u8"UZI性能护木", DA13050000280, 3, 29767} }, // 护木
           { "13050000306", {u8"M700黑色一体枪托", DA13050000306, 3, 18997} }, // 护木
           { "13050000307", {u8"M700稳定一体枪托", DA13050000307, 3, 20570} }, // 护木
           { "13050000308", {u8"M700先进枪身系统", DA13050000308, 3, 18263} }, // 护木
           { "13050000328", {u8"AKS74U导轨下护木", DA13050000328, 3, 5932} }, // 护木
           { "13050000334", {u8"M700军规护木", DA13050000334, 3, 23150} }, // 护木
           { "13050000338", {u8"M249军规导轨护木", DA13050000338, 3, 61766} }, // 护木
           { "13400000002", {u8"AKS74U导轨上护木", DA13400000002, 3, 27919} }, // 护木
           { "13050000180", {u8"Mini-14聚合物枪托", DA13050000180, 2, 11968} }, // 护木
           { "13050000181", {u8"Mini-14聚合物一体枪托", DA13050000181, 2, 18846} }, // 护木
           { "13050000188", {u8"M1014导轨护木", DA13050000188, 2, 12122} }, // 护木
           { "13050000281", {u8"UZI导轨护木", DA13050000281, 2, 29242} }, // 护木
           { "13050000285", {u8"野牛碳纤维护木", DA13050000285, 2, 24477} }, // 护木
           { "13050000191", {u8"M870导轨护木", DA13050000191, 1, 1973} }, // 护木

           // 枪管
           { "13020000173", {u8"AR特勤一体消音组合", DA13020000173, 4, 84599} }, // 枪管
           { "13020000355", {u8"AKM性能枪管组合", DA13020000355, 4, 39214} }, // 枪管
           { "13020000362", {u8"K416特勤短枪管组合", DA13020000362, 4, 48479} }, // 枪管
           { "13020000366", {u8"AUG晨零一体消音管", DA13020000366, 4, 36872} }, // 枪管
           { "13020000378", {u8"ASh-12 歼灭高精长枪管", DA13020000378, 4, 75726} }, // 枪管
           { "13020000379", {u8"ASh-12 CQB短枪管", DA13020000379, 4, 53862} }, // 枪管
           { "13020000383", {u8"M7堤风超长枪管组合", DA13020000383, 4, 54679} }, // 枪管
           { "13020000396", {u8"SR25新星超长枪管", DA13020000396, 4, 127524} }, // 枪管
           { "13020000397", {u8"SR25追风长枪管", DA13020000397, 4, 78908} }, // 枪管
           { "13020000398", {u8"SR25瞬息短枪管", DA13020000398, 4, 48544} }, // 枪管
           { "13020000406", {u8"SKS截断标准枪管", DA13020000406, 4, 23973} }, // 枪管
           { "13020000407", {u8"SKS瞬息超长枪管", DA13020000407, 4, 43616} }, // 枪管
           { "13020000410", {u8"VSS海啸长枪管组合", DA13020000410, 4, 107873} }, // 枪管
           { "13020000420", {u8"Vector堡垒重枪管组合", DA13020000420, 4, 47793} }, // 枪管
           { "13020000421", {u8"Vector长剑超长枪管组合", DA13020000421, 4, 51245} }, // 枪管
           { "13020000441", {u8"AWM天际线长枪管", DA13020000441, 4, 53844} }, // 枪管
           { "13020000443", {u8"M700一体消音管", DA13020000443, 4, 85475} }, // 枪管
           { "13020000449", {u8"S12K防御者短枪管组合", DA13020000449, 4, 37890} }, // 枪管
           { "13020000451", {u8"S12K破阵长枪管组合", DA13020000451, 4, 40365} }, // 枪管
           { "13020000474", {u8"MP5SD特勤一体消音枪管", DA13020000474, 4, 46608} }, // 枪管
           { "13020000492", {u8"K416A8枪管组合", DA13020000492, 4, 50295} }, // 枪管
           { "13020000493", {u8"K416A8长枪管组合", DA13020000493, 4, 57227} }, // 枪管
           { "13020000498", {u8"MP7蜂刺长枪管组合", DA13020000498, 4, 23939} }, // 枪管
           { "13020000500", {u8"MP7狼牙轻枪管", DA13020000500, 4, 50450} }, // 枪管
           { "13020000512", {u8"G3平台神射枪管组合", DA13020000512, 4, 53456} }, // 枪管
           { "13020000518", {u8"M7灵蜥短枪管", DA13020000518, 4, 24816} }, // 枪管
           { "13020000520", {u8"M250侍卫短枪管", DA13020000520, 4, 50817} }, // 枪管
           { "13020000524", {u8"M250钛金长枪管", DA13020000524, 4, 62000} }, // 枪管
           { "13020000529", {u8"QJB201新式獠牙短枪管", DA13020000529, 4, 16885} }, // 枪管
           { "13020000530", {u8"QJB201新式重锤战术枪管", DA13020000530, 4, 24226} }, // 枪管
           { "13020000531", {u8"QCQ171新式狡兔短枪管", DA13020000531, 4, 27506} }, // 枪管
           { "13020000532", {u8"QCQ171新式红缨战术枪管", DA13020000532, 4, 38227} }, // 枪管
           { "13020000533", {u8"QCQ171新式渗透一体消音枪管", DA13020000533, 4, 37689} }, // 枪管
           { "13020000541", {u8"K437断刃短枪管组合", DA13020000541, 4, 50877} }, // 枪管
           { "13020000543", {u8"K437长矛手长枪管组合", DA13020000543, 4, 50903} }, // 枪管
           { "13020000546", {u8"K437特攻一体消音枪管", DA13020000546, 4, 90485} }, // 枪管
           { "13020000550", {u8"725双管霰弹枪鹰隼长枪管", DA13020000550, 4, 44600} }, // 枪管
           { "13020000552", {u8"KC17长剑枪管", DA13020000552, 4, 74067} }, // 枪管
           { "13020000553", {u8"KC17短刃枪管", DA13020000553, 4, 44284} }, // 枪管
           { "13020000554", {u8"KC17影舞者消音", DA13020000554, 4, 63265} }, // 枪管
           { "13020000230", {u8"SV98升华超长枪管", DA13020000230, 3, 90250} }, // 枪管
           { "13020000231", {u8"SV98龙萤轻枪管", DA13020000231, 3, 95580} }, // 枪管
           { "13020000239", {u8"M249犀牛长枪管", DA13020000239, 3, 62671} }, // 枪管
           { "13020000291", {u8"SV98灵巧短枪管", DA13020000291, 3, 86482} }, // 枪管
           { "13020000311", {u8"M249海湾短枪管", DA13020000311, 3, 78581} }, // 枪管
           { "13020000320", {u8"SG552骑士重枪管", DA13020000320, 3, 32382} }, // 枪管
           { "13020000349", {u8"AR加百列长枪管组合", DA13020000349, 3, 39698} }, // 枪管
           { "13020000350", {u8"AR战壕标准枪管组合", DA13020000350, 3, 79261} }, // 枪管
           { "13020000351", {u8"AR特攻短枪管组合", DA13020000351, 3, 71562} }, // 枪管
           { "13020000356", {u8"AKM实用标准枪管组合", DA13020000356, 3, 17070} }, // 枪管
           { "13020000357", {u8"AKM实用长枪管组合", DA13020000357, 3, 17560} }, // 枪管
           { "13020000358", {u8"AKM超然长枪管组合", DA13020000358, 3, 39804} }, // 枪管
           { "13020000360", {u8"K416精英重枪管组合", DA13020000360, 3, 32291} }, // 枪管
           { "13020000364", {u8"AUG实用集成三倍镜枪管", DA13020000364, 3, 28469} }, // 枪管
           { "13020000365", {u8"AUG尖兵标准枪管", DA13020000365, 3, 51119} }, // 枪管
           { "13020000367", {u8"AUG精英脚架长枪管", DA13020000367, 3, 44397} }, // 枪管
           { "13020000369", {u8"AK12前线长枪管", DA13020000369, 3, 40512} }, // 枪管
           { "13020000370", {u8"AK12精英脚架长枪管", DA13020000370, 3, 37222} }, // 枪管
           { "13020000373", {u8"QBZ95-1长弓枪管组合", DA13020000373, 3, 21856} }, // 枪管
           { "13020000381", {u8"M7实用长枪管组合", DA13020000381, 3, 21791} }, // 枪管
           { "13020000386", {u8"M14漫游标准枪管", DA13020000386, 3, 63809} }, // 枪管
           { "13020000387", {u8"M14轻语短枪管", DA13020000387, 3, 44454} }, // 枪管
           { "13020000388", {u8"M14洞察超长枪管", DA13020000388, 3, 132425} }, // 枪管
           { "13020000390", {u8"SCARH海狸长枪管", DA13020000390, 3, 41719} }, // 枪管
           { "13020000391", {u8"SCARH实用标准枪管", DA13020000391, 3, 17205} }, // 枪管
           { "13020000392", {u8"SCARH零式短枪管", DA13020000392, 3, 35702} }, // 枪管
           { "13020000394", {u8"G3守卫标准枪管组合", DA13020000394, 3, 31024} }, // 枪管
           { "13020000402", {u8"svd实用长枪管", DA13020000402, 3, 15145} }, // 枪管
           { "13020000403", {u8"SVD黑刺超长枪管", DA13020000403, 3, 40446} }, // 枪管
           { "13020000414", {u8"PKM壕战短枪管", DA13020000414, 3, 80750} }, // 枪管
           { "13020000416", {u8"PKM地平线重枪管", DA13020000416, 3, 89445} }, // 枪管
           { "13020000419", {u8"Vector导轨枪管组合", DA13020000419, 3, 37743} }, // 枪管
           { "13020000424", {u8"SMG长弩超长枪管", DA13020000424, 3, 86198} }, // 枪管
           { "13020000425", {u8"SMG45竹鼠短枪管", DA13020000425, 3, 84371} }, // 枪管
           { "13020000427", {u8"MP5性能枪管组合", DA13020000427, 3, 27250} }, // 枪管
           { "13020000428", {u8"MP5战术枪管组合", DA13020000428, 3, 42558} }, // 枪管
           { "13020000429", {u8"MP5隐蔽短枪管组合", DA13020000429, 3, 58790} }, // 枪管
           { "13020000430", {u8"MP5斥候长枪管组合", DA13020000430, 3, 37547} }, // 枪管
           { "13020000437", {u8"野牛伞兵短枪管", DA13020000437, 3, 37362} }, // 枪管
           { "13020000438", {u8"野牛打击者标准枪管", DA13020000438, 3, 21362} }, // 枪管
           { "13020000439", {u8"野牛刀锋超长枪管", DA13020000439, 3, 33468} }, // 枪管
           { "13020000444", {u8"M700平流层长枪管", DA13020000444, 3, 99506} }, // 枪管
           { "13020000453", {u8"M1014断点枪管", DA13020000453, 3, 34604} }, // 枪管
           { "13020000472", {u8"P90重攻长枪管", DA13020000472, 3, 97899} }, // 枪管
           { "13020000473", {u8"P90猎豹重枪管", DA13020000473, 3, 84216} }, // 枪管
           { "13020000483", {u8"G3飓风短枪管组合", DA13020000483, 3, 23285} }, // 枪管
           { "13020000486", {u8"G3加强长枪管组合", DA13020000486, 3, 24651} }, // 枪管
           { "13020000487", {u8"R93轻盈短枪管", DA13020000487, 3, 55623} }, // 枪管
           { "13020000488", {u8"R93裂变长枪管", DA13020000488, 3, 61135} }, // 枪管
           { "13020000489", {u8"Mini-14增强枪管", DA13020000489, 3, 29024} }, // 枪管
           { "13020000490", {u8"AKM海狸枪管组合", DA13020000490, 3, 39899} }, // 枪管
           { "13020000491", {u8"AKM海狸长枪管组合", DA13020000491, 3, 28230} }, // 枪管
           { "13020000499", {u8"MP7增强枪管组合", DA13020000499, 3, 30452} }, // 枪管
           { "13020000506", {u8"勇士战术枪管", DA13020000506, 3, 46791} }, // 枪管
           { "13020000507", {u8"勇士海狸枪管", DA13020000507, 3, 25623} }, // 枪管
           { "13020000513", {u8"新式雪豹短枪管", DA13020000513, 3, 28683} }, // 枪管
           { "13020000514", {u8"新式蛟龙战术长枪管", DA13020000514, 3, 29125} }, // 枪管
           { "13020000515", {u8"M700猎食军规枪管", DA13020000515, 3, 97745} }, // 枪管
           { "13020000522", {u8"SR-3M铸钢战术枪管", DA13020000522, 3, 69468} }, // 枪管
           { "13020000523", {u8"SMG45裂变长枪管", DA13020000523, 3, 65812} }, // 枪管
           { "13020000539", {u8"725双管霰弹枪拦截者截短枪管", DA13020000539, 3, 31490} }, // 枪管
           { "13020000167", {u8".357口径左轮长枪管", DA13020000167, 2, 3859} }, // 枪管
           { "13020000347", {u8"AR碳纤维枪管组合", DA13020000347, 2, 15369} }, // 枪管
           { "13020000348", {u8"AR标准枪管组合", DA13020000348, 2, 8258} }, // 枪管
           { "13020000372", {u8"QBZ95-1实用短枪管", DA13020000372, 2, 10871} }, // 枪管
           { "13020000423", {u8"smg45实用重枪管", DA13020000423, 2, 22202} }, // 枪管
           { "13020000432", {u8"UZI竞赛性能长枪管", DA13020000432, 2, 28054} }, // 枪管
           { "13020000433", {u8"UZI突击标准枪管", DA13020000433, 2, 30095} }, // 枪管
           { "13020000434", {u8"UZI军需长枪管", DA13020000434, 2, 28863} }, // 枪管
           { "13020000448", {u8"S12K实用短枪管组合", DA13020000448, 2, 24905} }, // 枪管
           { "13020000450", {u8"S12K实用长枪管组合", DA13020000450, 2, 24200} }, // 枪管
           { "13020000456", {u8"G18冲击长枪管", DA13020000456, 2, 26665} }, // 枪管
           { "13020000458", {u8"左轮实用短管", DA13020000458, 2, 3432} }, // 枪管
           { "13020000459", {u8"左轮实用长管", DA13020000459, 2, 3439} }, // 枪管
           { "13020000461", {u8"沙鹰膛线长枪管", DA13020000461, 2, 9170} }, // 枪管
           { "13020000462", {u8"沙鹰竞技枪管", DA13020000462, 2, 9023} }, // 枪管
           { "13020000464", {u8"93R实用长枪管", DA13020000464, 2, 3826} }, // 枪管
           { "13020000465", {u8"93R实用重枪管", DA13020000465, 2, 3831} }, // 枪管
           { "13020000466", {u8"93R实用轻枪管", DA13020000466, 2, 3815} }, // 枪管
           { "13020000467", {u8"93R远射超长枪管", DA13020000467, 2, 8072} }, // 枪管
           { "13020000476", {u8"G17轻量化枪管", DA13020000476, 2, 5683} }, // 枪管
           { "13020000477", {u8"G17战术重枪管", DA13020000477, 2, 6698} }, // 枪管
           { "13020000484", {u8".357左轮逐风者枪管", DA13020000484, 2, 16617} }, // 枪管
           { "13020000485", {u8".357左轮逐风者长枪管", DA13020000485, 2, 17652} }, // 枪管
           { "13020000494", {u8"M870扩容枪管", DA13020000494, 2, 4102} }, // 枪管
           { "13020000505", {u8"QBZ95战术枪管", DA13020000505, 2, 11298} }, // 枪管
           { "13020000508", {u8"93R战术枪管", DA13020000508, 2, 8339} }, // 枪管
           { "13020000519", {u8"M1911夜鹰战术枪管", DA13020000519, 2, 8752} }, // 枪管
           { "13020000528", {u8"QSZ92G响尾蛇战术枪管", DA13020000528, 1, 5257} }, // 枪管

           // 枪口
           { "13130000159", {u8"炽火抑制器", DA13130000159, 4, 37369} }, // 枪口
           { "13130000160", {u8"钛金竞赛制退器", DA13130000160, 4, 63334} }, // 枪口
           { "13130000164", {u8"轻语战术消音器", DA13130000164, 4, 74122} }, // 枪口
           { "13130000165", {u8"海神消焰器", DA13130000165, 4, 59080} }, // 枪口
           { "13130000166", {u8"泰坦补偿器", DA13130000166, 4, 52992} }, // 枪口
           { "13130000167", {u8"堡垒水平补偿器", DA13130000167, 4, 33439} }, // 枪口
           { "13130000168", {u8"沙暴垂直补偿器", DA13130000168, 4, 76862} }, // 枪口
           { "13130000169", {u8"死寂消音器", DA13130000169, 4, 74203} }, // 枪口
           { "13130000172", {u8"冲锋枪回声消音器", DA13130000172, 4, 52902} }, // 枪口
           { "13130000173", {u8"PBS俄式消音器", DA13130000173, 4, 27415} }, // 枪口
           { "13130000176", {u8"AK勇火消音器", DA13130000176, 4, 29198} }, // 枪口
           { "13130000177", {u8"俄系冲锋枪精密消音器", DA13130000177, 4, 30563} }, // 枪口
           { "13130000180", {u8"漩涡消焰器", DA13130000180, 4, 14215} }, // 枪口
           { "13130000181", {u8"共鸣狙击枪消音器", DA13130000181, 4, 115097} }, // 枪口
           { "13130000182", {u8"余烬消音器", DA13130000182, 4, 48841} }, // 枪口
           { "13130000183", {u8"泰坦消音器", DA13130000183, 4, 75826} }, // 枪口
           { "13130000186", {u8"霰弹枪精密消音器", DA13130000186, 4, 12870} }, // 枪口
           { "13130000187", {u8"霰弹枪囚笼补偿器", DA13130000187, 4, 14868} }, // 枪口
           { "13130000188", {u8"霰弹枪巨炮制退器", DA13130000188, 4, 21432} }, // 枪口
           { "13130000189", {u8"霰弹枪涡流收束器", DA13130000189, 4, 53935} }, // 枪口
           { "13130000190", {u8"霰弹枪回声消音器", DA13130000190, 4, 23364} }, // 枪口
           { "13130000196", {u8"M7实用消音器", DA13130000196, 4, 39470} }, // 枪口
           { "13130000202", {u8"DTK制退器", DA13130000202, 4, 33371} }, // 枪口
           { "13130000208", {u8"先进多口径消音器", DA13130000208, 4, 70485} }, // 枪口
           { "13130000209", {u8"薪火螺旋消焰器", DA13130000209, 4, 49608} }, // 枪口
           { "13130000211", {u8"SR-3M隐击消音器", DA13130000211, 4, 39157} }, // 枪口
           { "13130000216", {u8"725双管霰弹枪牛仔消音器", DA13130000216, 4, 35006} }, // 枪口
           { "13130000157", {u8"实用消音器", DA13130000157, 3, 17358} }, // 枪口
           { "13130000158", {u8"钢制膛口制退器", DA13130000158, 3, 16547} }, // 枪口
           { "13130000175", {u8"AK实用补偿器", DA13130000175, 3, 11977} }, // 枪口
           { "13130000201", {u8"OPS消音器", DA13130000201, 3, 18208} }, // 枪口
           { "13130000155", {u8"实用消焰器", DA13130000155, 2, 3416} }, // 枪口
           { "13130000174", {u8"喇叭口消焰器", DA13130000174, 2, 5172} }, // 枪口
           { "13130000178", {u8"鸟笼消焰器", DA13130000178, 2, 5109} }, // 枪口
           { "13130000184", {u8"实用霰弹收束器", DA13130000184, 2, 1361} }, // 枪口
           { "13130000192", {u8"实用手枪消焰器", DA13130000192, 2, 4288} }, // 枪口
           { "13130000193", {u8"精英手枪制退器", DA13130000193, 2, 12578} }, // 枪口
           { "13130000195", {u8"净化手枪消音器", DA13130000195, 2, 9076} }, // 枪口

           // 枪托
           { "13030000115", {u8"禁区一体枪托", DA13030000115, 4, 34758} }, // 枪托
           { "13030000124", {u8"svd聚合物一体枪托", DA13030000124, 4, 31586} }, // 枪托
           { "13030000125", {u8"VSS精英一体枪托", DA13030000125, 4, 113824} }, // 枪托
           { "13030000178", {u8"共振二代一体枪托", DA13030000178, 4, 80910} }, // 枪托
           { "13040000007", {u8"影袭导轨枪托", DA13040000007, 4, 70674} }, // 枪托
           { "13040000110", {u8"UR特种战术枪托", DA13040000110, 4, 56850} }, // 枪托
           { "13040000111", {u8"416-C伸缩枪托", DA13040000111, 4, 37727} }, // 枪托
           { "13040000118", {u8"PT1特种枪托", DA13040000118, 4, 43202} }, // 枪托
           { "13040000121", {u8"ASh-12骨架枪托", DA13040000121, 4, 103211} }, // 枪托
           { "13040000122", {u8"ASh-12狙击枪托", DA13040000122, 4, 111440} }, // 枪托
           { "13040000123", {u8"Vector共振一体式枪托", DA13040000123, 4, 48164} }, // 枪托
           { "13040000137", {u8"M249精英骨架枪托", DA13040000137, 4, 16753} }, // 枪托
           { "13040000181", {u8"PT3死士枪托", DA13040000181, 4, 49369} }, // 枪托
           { "13040000183", {u8"MRGS镂空枪托", DA13040000183, 4, 68580} }, // 枪托
           { "13040000184", {u8"影袭托芯枪托", DA13040000184, 4, 74130} }, // 枪托
           { "13040000201", {u8"725双管霰弹枪州长短枪托", DA13040000201, 4, 18520} }, // 枪托
           { "13040000202", {u8"725双管霰弹枪守望者枪托", DA13040000202, 4, 17741} }, // 枪托
           { "13040000219", {u8"KC17先进战斗枪托", DA13040000219, 4, 51514} }, // 枪托
           { "13240000002", {u8"P90枪托垫", DA13240000002, 4, 55239} }, // 枪托
           { "13290000002", {u8"M700托腮板", DA13290000002, 4, 12501} }, // 枪托
           { "13040000006", {u8"闪电导轨枪托", DA13040000006, 3, 38794} }, // 枪托
           { "13040000100", {u8"G3枪托", DA13040000100, 3, 15076} }, // 枪托
           { "13040000107", {u8"枢机稳固枪托", DA13040000107, 3, 39479} }, // 枪托
           { "13040000108", {u8"侵掠核心枪托", DA13040000108, 3, 37855} }, // 枪托
           { "13040000109", {u8"精英轻型枪托", DA13040000109, 3, 23078} }, // 枪托
           { "13040000112", {u8"416轻型枪托", DA13040000112, 3, 38335} }, // 枪托
           { "13040000113", {u8"416稳固枪托", DA13040000113, 3, 40071} }, // 枪托
           { "13040000132", {u8"1014伸缩托（展开）", DA13040000132, 3, 88985} }, // 枪托
           { "13040000133", {u8"1014伸缩托（折叠）", DA13040000133, 3, 54623} }, // 枪托
           { "13040000134", {u8"1014固定枪托", DA13040000134, 3, 24944} }, // 枪托
           { "13040000135", {u8"S12K撞火枪托", DA13040000135, 3, 50106} }, // 枪托
           { "13040000139", {u8"PKM泽宁特枪托", DA13040000139, 3, 54393} }, // 枪托
           { "13040000167", {u8"枢机先进战斗枪托", DA13040000167, 3, 41042} }, // 枪托
           { "13040000173", {u8"Vector枪托尾盖", DA13040000173, 3, 7536} }, // 枪托
           { "13040000176", {u8"M14EBR枪托", DA13040000176, 3, 71061} }, // 枪托
           { "13040000182", {u8"AK19枪托", DA13040000182, 3, 27069} }, // 枪托
           { "13040000185", {u8"骨架狙击枪托", DA13040000185, 3, 44848} }, // 枪托
           { "13040000194", {u8"AS Val枪托尾盖", DA13040000194, 3, 7570} }, // 枪托
           { "13040000196", {u8"MP7枪托尾盖", DA13040000196, 3, 7561} }, // 枪托
           { "13240000005", {u8"AUG枪托垫", DA13240000005, 3, 54705} }, // 枪托
           { "13290000001", {u8"通用托腮板", DA13290000001, 3, 13991} }, // 枪托
           { "13290000003", {u8"QBZ托腮板", DA13290000003, 3, 26255} }, // 枪托
           { "13040000009", {u8"核心导轨枪托", DA13040000009, 2, 15958} }, // 枪托
           { "13040000091", {u8"SG552枪托尾盖", DA13040000091, 2, 3553} }, // 枪托
           { "13040000092", {u8"SMG45枪托尾盖", DA13040000092, 2, 3490} }, // 枪托
           { "13040000104", {u8"实用稳定枪托", DA13040000104, 2, 3426} }, // 枪托
           { "13040000105", {u8"实用战术枪托", DA13040000105, 2, 15645} }, // 枪托
           { "13040000106", {u8"实用轻型枪托", DA13040000106, 2, 3426} }, // 枪托
           { "13040000114", {u8"M16A4稳定枪托", DA13040000114, 2, 14178} }, // 枪托
           { "13040000116", {u8"AK聚合物枪托", DA13040000116, 2, 3425} }, // 枪托
           { "13040000117", {u8"AK折叠枪托", DA13040000117, 2, 15726} }, // 枪托
           { "13040000119", {u8"AK骨架枪托", DA13040000119, 2, 3448} }, // 枪托
           { "13040000127", {u8"MP5尾盖", DA13040000127, 2, 3490} }, // 枪托
           { "13040000128", {u8"G3伸缩枪托", DA13040000128, 2, 3449} }, // 枪托
           { "13040000129", {u8"MP5K折叠枪托", DA13040000129, 2, 15805} }, // 枪托
           { "13040000130", {u8"UZI枪托", DA13040000130, 2, 5150} }, // 枪托
           { "13040000138", {u8"M249尾盖", DA13040000138, 2, 5498} }, // 枪托
           { "13040000172", {u8"AK枪托尾盖", DA13040000172, 2, 1714} }, // 枪托
           { "13040000178", {u8".357左轮逐风者枪托", DA13040000178, 2, 7203} }, // 枪托
           { "13040000179", {u8"M4缓冲托芯", DA13040000179, 2, 5431} }, // 枪托
           { "13040000189", {u8"G3稳定枪托", DA13040000189, 2, 15762} }, // 枪托
           { "13040000190", {u8"MP5伸缩枪托", DA13040000190, 2, 20303} }, // 枪托
           { "13040000193", {u8"SCAR-H枪托尾盖", DA13040000193, 2, 5482} }, // 枪托
           { "13040000195", {u8"SR-3M枪托尾盖", DA13040000195, 2, 5416} }, // 枪托
           { "13040000197", {u8"UZI枪托尾盖", DA13040000197, 2, 1704} }, // 枪托
           { "13040000198", {u8"PKM枪托尾盖", DA13040000198, 2, 5468} }, // 枪托
           { "13240000006", {u8"AK枪托缓冲垫", DA13240000006, 2, 2194} }, // 枪托

           // 前握把
           { "13140000022", {u8"相位战斗前握把", DA13140000022, 4, 67372} }, // 前握把
           { "13140000024", {u8"竞赛阻手器", DA13140000024, 4, 38679} }, // 前握把
           { "13140000026", {u8"斜角阻手器", DA13140000026, 4, 29514} }, // 前握把
           { "13140000027", {u8"战术三角握把", DA13140000027, 4, 29779} }, // 前握把
           { "13140000029", {u8"RK-0前握把", DA13140000029, 4, 39519} }, // 前握把
           { "13140000030", {u8"密令斜角握把", DA13140000030, 4, 32600} }, // 前握把
           { "13140000032", {u8"战术垂直握把", DA13140000032, 4, 21257} }, // 前握把
           { "13140000033", {u8"幻影垂直握把", DA13140000033, 4, 30666} }, // 前握把
           { "13140000034", {u8"共振人体工程握把", DA13140000034, 4, 75786} }, // 前握把
           { "13140000035", {u8"X25U斜侧战斗握把", DA13140000035, 4, 43916} }, // 前握把
           { "13140000036", {u8"K1精英斜角握把", DA13140000036, 4, 17597} }, // 前握把
           { "13140000038", {u8"伸缩脚架握把", DA13140000038, 4, 27487} }, // 前握把
           { "13140000039", {u8"共振二代前握把", DA13140000039, 4, 74421} }, // 前握把
           { "13140000040", {u8"CR棱镜阻手器", DA13140000040, 4, 40690} }, // 前握把
           { "13140000041", {u8"破晓垂直手电握把", DA13140000041, 4, 24133} }, // 前握把
           { "13140000042", {u8"黎明三角手电握把", DA13140000042, 4, 54904} }, // 前握把
           { "13140000025", {u8"VFG骑士前握把", DA13140000025, 3, 13964} }, // 前握把
           { "13140000037", {u8"折叠握把", DA13140000037, 3, 13886} }, // 前握把
           { "13140000021", {u8"实用垂直握把", DA13140000021, 2, 3424} }, // 前握把
           { "13140000023", {u8"迷你阻手器", DA13140000023, 2, 3440} }, // 前握把
           { "13140000028", {u8"ZFSG战术握把", DA13140000028, 2, 3411} }, // 前握把

           // 后握把
           { "13030000106", {u8"G3后握把", DA13030000106, 4, 23917} }, // 后握把
           { "13030000111", {u8"幻影后握把", DA13030000111, 4, 52678} }, // 后握把
           { "13030000112", {u8"侵袭后握把", DA13030000112, 4, 41314} }, // 后握把
           { "13030000164", {u8"MP7平衡后握把", DA13030000164, 4, 53851} }, // 后握把
           { "13030000165", {u8"MP7稳固后握把", DA13030000165, 4, 32322} }, // 后握把
           { "13030000166", {u8"AR重塔握把", DA13030000166, 4, 25263} }, // 后握把
           { "13030000167", {u8"AK重塔握把", DA13030000167, 4, 52598} }, // 后握把
           { "13030000168", {u8"AK镂空握把", DA13030000168, 4, 51904} }, // 后握把
           { "13030000169", {u8"RK3后握把", DA13030000169, 4, 29669} }, // 后握把
           { "13030000170", {u8"天蝎座后握把", DA13030000170, 4, 67229} }, // 后握把
           { "13030000172", {u8"G3镂空握把", DA13030000172, 4, 22492} }, // 后握把
           { "13030000180", {u8"新式尖兵轻型握把", DA13030000180, 4, 13710} }, // 后握把
           { "13030000181", {u8"新式侍剑重型握把", DA13030000181, 4, 13785} }, // 后握把
           { "13030000189", {u8"兵锋新式握把", DA13030000189, 4, 26005} }, // 后握把
           { "13330000001", {u8"稳固握把底座", DA13330000001, 4, 16193} }, // 后握把
           { "13330000002", {u8"平衡握把底座", DA13330000002, 4, 31687} }, // 后握把
           { "13030000113", {u8"飓风D-1后握把", DA13030000113, 3, 13884} }, // 后握把
           { "13030000114", {u8"射手D-2后握把", DA13030000114, 3, 15402} }, // 后握把
           { "13030000117", {u8"实用AK后握把", DA13030000117, 3, 18450} }, // 后握把
           { "13030000121", {u8"射手AK后握把", DA13030000121, 3, 20287} }, // 后握把
           { "13030000122", {u8"稳定AK后握把", DA13030000122, 3, 20060} }, // 后握把
           { "13030000129", {u8"XK竞技后握", DA13030000129, 3, 25716} }, // 后握把
           { "13030000171", {u8"PSG-1后握把", DA13030000171, 3, 14049} }, // 后握把
           { "13030000187", {u8"AR MOE后握把", DA13030000187, 3, 26122} }, // 后握把
           { "13030000060", {u8"左轮狙击后握", DA13030000060, 2, 3538} }, // 后握把
           { "13030000109", {u8"416实用后握把", DA13030000109, 2, 3400} }, // 后握把
           { "13030000110", {u8"M7稳定后握把", DA13030000110, 2, 3410} }, // 后握把
           { "13030000127", {u8"XK防滑纹后握", DA13030000127, 2, 12447} }, // 后握把
           { "13030000128", {u8"XK橡胶套后握", DA13030000128, 2, 12027} }, // 后握把
           { "13030000130", {u8"沙鹰竞技后握", DA13030000130, 2, 5631} }, // 后握把
           { "13030000131", {u8"M9黑色均衡后握", DA13030000131, 2, 5063} }, // 后握把
           { "13030000132", {u8"M9木色稳定后握", DA13030000132, 2, 5065} }, // 后握把
           { "13030000133", {u8"M9肉色操控后握", DA13030000133, 2, 5055} }, // 后握把
           { "13030000174", {u8".357左轮逐风者后握把", DA13030000174, 2, 7525} }, // 后握把
           { "13030000184", {u8"SVD握把转接", DA13030000184, 2, 7365} }, // 后握把
           { "13030000185", {u8"M1911夜鹰战术后握把", DA13030000185, 2, 5651} }, // 后握把

           // 功能性配件
           { "13160000005", {u8"PEQ-2红色激光镭指", DA13160000005, 4, 26776} }, // 功能性配件
           { "13160000006", {u8"LA-3C绿色激光镭指", DA13160000006, 4, 28846} }, // 功能性配件
           { "13160000007", {u8"耀斑战术手电", DA13160000007, 4, 33942} }, // 功能性配件
           { "13160000009", {u8"PERST-7蓝色激光镭指", DA13160000009, 4, 27811} }, // 功能性配件
           { "13160000010", {u8"DBAL-X2紫色激光镭指", DA13160000010, 4, 26757} }, // 功能性配件
           { "13160000014", {u8"OLIGHT Baldr Pro R多功能手电", DA13160000014, 4, 39657} }, // 功能性配件
           { "13160000016", {u8"OLIGHT Odin S战术手电", DA13160000016, 4, 30183} }, // 功能性配件
           { "13160000018", {u8"OLIGHT WARRIOR 3S战术手电", DA13160000018, 4, 45700} }, // 功能性配件
           { "13170000011", {u8"QJB201脚架", DA13170000011, 4, 19879} }, // 功能性配件
           { "13250000005", {u8"PSG-1精确扳机", DA13250000005, 4, 99922} }, // 功能性配件
           { "13370000001", {u8"蜂网遮光罩", DA13370000001, 4, 26182} }, // 功能性配件
           { "13390000002", {u8"新式腾龙高速导气箍", DA13390000002, 4, 35066} }, // 功能性配件
           { "13390000003", {u8"新式腾龙稳固导气箍", DA13390000003, 4, 14778} }, // 功能性配件
           { "13440000002", {u8"复合弓轻型弓臂", DA13440000002, 4, 45014} }, // 功能性配件
           { "13440000003", {u8"复合弓重型弓臂", DA13440000003, 4, 54103} }, // 功能性配件
           { "13450000002", {u8"复合弓均衡握把片", DA13450000002, 4, 19010} }, // 功能性配件
           { "13450000003", {u8"复合弓增强握把片", DA13450000003, 4, 19576} }, // 功能性配件
           { "13470000002", {u8"复合弓增强弓弦", DA13470000002, 4, 119187} }, // 功能性配件
           { "13500000002", {u8"复合弓竞赛箭台", DA13500000002, 4, 92972} }, // 功能性配件
           { "13510000001", {u8"复合弓竞赛平衡杆", DA13510000001, 4, 13316} }, // 功能性配件
           { "13510000002", {u8"复合弓稳定平衡杆", DA13510000002, 4, 13244} }, // 功能性配件
           { "13160000008", {u8"实用枪灯", DA13160000008, 3, 12100} }, // 功能性配件
           { "13160000015", {u8"下挂手枪灯", DA13160000015, 3, 9163} }, // 功能性配件
           { "13170000001", {u8"AWM两脚架", DA13170000001, 3, 23161} }, // 功能性配件
           { "13170000002", {u8"PKM两脚架", DA13170000002, 3, 10010} }, // 功能性配件
           { "13170000004", {u8"实用两脚架", DA13170000004, 3, 15579} }, // 功能性配件
           { "13170000005", {u8"AUG脚架", DA13170000005, 3, 12497} }, // 功能性配件
           { "13170000008", {u8"AK12脚架", DA13170000008, 3, 10010} }, // 功能性配件
           { "13250000006", {u8"M1911夜鹰战术扳机", DA13250000006, 3, 8406} }, // 功能性配件
           { "13380000002", {u8"M1911夜鹰战术击锤", DA13380000002, 3, 8747} }, // 功能性配件
           { "13390000006", {u8"QJB201新式高速导气箍", DA13390000006, 3, 26273} }, // 功能性配件
           { "13390000007", {u8"QJB201新式稳固导气箍", DA13390000007, 3, 9102} }, // 功能性配件
           { "13160000013", {u8"CAR15绑手电", DA13160000013, 2, 2817} }, // 功能性配件
           { "13170000003", {u8"SV98两脚架", DA13170000003, 2, 11909} }, // 功能性配件
           { "13320000001", {u8"游侠护木片", DA13320000001, 2, 5402} }, // 功能性配件
           { "13320000005", {u8"KC猎犬护木片", DA13320000005, 2, 5395} }, // 功能性配件
           { "13320000010", {u8"DD蟒蛇护木片", DA13320000010, 2, 5395} }, // 功能性配件
           { "13320000015", {u8"狂蜂护木片", DA13320000015, 2, 5409} }, // 功能性配件
           { "13320000020", {u8"组合式护木片", DA13320000020, 2, 5422} }, // 功能性配件
           { "13340000001", {u8"蜜獾小口径快拔套(黑)", DA13340000001, 2, 5396} }, // 功能性配件
           { "13340000002", {u8"野蜂冲锋枪快拔套(黑)", DA13340000002, 2, 5423} }, // 功能性配件
           { "13340000003", {u8"郊狼中间威力口径快拔套(黑)", DA13340000003, 2, 5401} }, // 功能性配件
           { "13340000004", {u8"灰熊全威力口径快拔套(黑)", DA13340000004, 2, 5394} }, // 功能性配件
           { "13340000005", {u8"蜜獾小口径快拔套(绿)", DA13340000005, 2, 5413} }, // 功能性配件
           { "13340000006", {u8"野蜂冲锋枪快拔套(绿)", DA13340000006, 2, 5428} }, // 功能性配件
           { "13340000007", {u8"郊狼中间威力快拔套(绿)", DA13340000007, 2, 5430} }, // 功能性配件
           { "13340000008", {u8"灰熊全威力快拔套(绿)", DA13340000008, 2, 5400} }, // 功能性配件
           { "13340000009", {u8"蜜獾小口径快拔套(沙)", DA13340000009, 2, 5402} }, // 功能性配件
           { "13340000010", {u8"野蜂冲锋枪快拔套(沙)", DA13340000010, 2, 5419} }, // 功能性配件
           { "13340000011", {u8"郊狼中间威力快拔套(沙)", DA13340000011, 2, 5403} }, // 功能性配件
           { "13340000012", {u8"灰熊全威力快拔套(沙)", DA13340000012, 2, 5398} }, // 功能性配件
           { "13410000001", {u8"R93枪管隔热网", DA13410000001, 2, 3480} }, // 功能性配件
           { "13420000002", {u8"QCQ171新式高射速化枪机", DA13420000002, 2, 15177} }, // 功能性配件
           { "13420000003", {u8"QCQ171新式稳固枪机", DA13420000003, 2, 27106} }, // 功能性配件
           { "13430000001", {u8"泽宁特拉机柄帽", DA13430000001, 2, 1694} }, // 功能性配件

           //配件大类

           //弹药大类

           // .357 Magnum
               { "37220400001", {u8".357 Magnum FMJ", DA357Magnum, 4, 496} }, // .357 Magnum
               { "37220000001", {u8".357 Magnum 9号霰射鼠弹", DA357Magnum, 3, 195} }, // .357 Magnum
               { "37220300001", {u8".357 Magnum JHP", DA357Magnum, 3, 391} }, // .357 Magnum
               { "37220200001", {u8".357 Magnum HP", DA357Magnum, 2, 100} }, // .357 Magnum

               // .45 ACP
               { "37190400001", {u8".45 ACP AP", DA45ACP, 4, 1721} }, // .45 ACP
               { "37190000001", {u8".45 ACP RIP", DA45ACP, 3, 760} }, // .45 ACP
               { "37190300001", {u8".45 ACP FMJ", DA45ACP, 3, 572} }, // .45 ACP
               { "37190200001", {u8".45 ACP JHP", DA45ACP, 2, 114} }, // .45 ACP
               { "37190100001", {u8".45 ACP HS", DA45ACP, 1, 42} }, // .45 ACP

               // .50 AE
               { "37230400001", {u8".50 AE FMJ", DA50AE, 4, 959} }, // .50 AE
               { "37230300001", {u8".50 AE JHP", DA50AE, 3, 389} }, // .50 AE
               { "37230200001", {u8".50 AE HP", DA50AE, 2, 121} }, // .50 AE

               // 12 Gauge
               { "37250400002", {u8"12 Gauge独头 AP-20", DA12Gauge, 4, 657} }, // 12 Gauge
               { "37250000001", {u8"12 Gauge 8.5毫米鹿弹", DA12Gauge, 3, 372} }, // 12 Gauge
               { "37250300001", {u8"12 Gauge 箭形弹", DA12Gauge, 3, 575} }, // 12 Gauge
               { "37250300002", {u8"12 Gauge独头 FTX", DA12Gauge, 3, 584} }, // 12 Gauge
               { "37250000002", {u8"12 Gauge独头 RIP", DA12Gauge, 2, 181} }, // 12 Gauge
               { "37250200002", {u8"12 Gauge独头 GT", DA12Gauge, 2, 43} }, // 12 Gauge
               { "37250100001", {u8"12 Gauge 7毫米鹿弹", DA12Gauge, 1, 22} }, // 12 Gauge

               // 12.7x55mm
               { "37160500001", {u8"12.7x55mm PS12B", DA127x55mm, 5, 5350} }, // 12.7x55mm
               { "37160400001", {u8"12.7x55mm PS12", DA127x55mm, 4, 2582} }, // 12.7x55mm
               { "37160400002", {u8"12.7x55mm PD12双头弹", DA127x55mm, 4, 3273} }, // 12.7x55mm
               { "37160300001", {u8"12.7x55mm PS12A", DA127x55mm, 3, 721} }, // 12.7x55mm

               // 5.45x39mm
               { "37120500001", {u8"5.45x39mm BS", DA545x39mm, 5, 2879} }, // 5.45x39mm
               { "37120400001", {u8"5.45x39mm BT", DA545x39mm, 4, 1114} }, // 5.45x39mm
               { "37120300001", {u8"5.45x39mm PS", DA545x39mm, 3, 538} }, // 5.45x39mm
               { "37120200001", {u8"5.45x39mm T", DA545x39mm, 2, 99} }, // 5.45x39mm
               { "37120100001", {u8"5.45x39mm PRS", DA545x39mm, 1, 36} }, // 5.45x39mm

               // 5.56x45mm
               { "37100500001", {u8"5.56x45mm M995", DA556x45mm, 5, 2984} }, // 5.56x45mm
               { "37100400001", {u8"5.56x45mm M855A1", DA556x45mm, 4, 1168} }, // 5.56x45mm
               { "37100300001", {u8"5.56x45mm M855", DA556x45mm, 3, 439} }, // 5.56x45mm
               { "37100200001", {u8"5.56x45mm FMJ", DA556x45mm, 2, 77} }, // 5.56x45mm
               { "37100100001", {u8"5.56x45mm RRLP", DA556x45mm, 1, 33} }, // 5.56x45mm

               // 5.7x28mm
               { "37210500001", {u8"5.7x28mm SS190", DA57x28mm, 5, 3274} }, // 5.7x28mm
               { "37210400001", {u8"5.7x28mm SS193", DA57x28mm, 4, 1568} }, // 5.7x28mm
               { "37210000001", {u8"5.7x28mm R37.F", DA57x28mm, 3, 628} }, // 5.7x28mm
               { "37210300001", {u8"5.7x28mm L191", DA57x28mm, 3, 528} }, // 5.7x28mm
               { "37210200001", {u8"5.7x28mm SS197SR", DA57x28mm, 2, 101} }, // 5.7x28mm
               { "37210100001", {u8"5.7x28mm SS198LF", DA57x28mm, 1, 37} }, // 5.7x28mm

               // 5.8x42mm
               { "37130500001", {u8"5.8x42mm DVC12", DA58x42mm, 5, 3143} }, // 5.8x42mm
               { "37130400001", {u8"5.8x42mm DBP10", DA58x42mm, 4, 1681} }, // 5.8x42mm
               { "37130300001", {u8"5.8x42mm DVP88", DA58x42mm, 3, 560} }, // 5.8x42mm
               { "37130200001", {u8"5.8x42mm DBP87", DA58x42mm, 2, 92} }, // 5.8x42mm

               // 6.8x51mm
               { "37150600001", {u8"6.8x51mm AP", DA68x51mm, 6, 0} }, // 6.8x51mm
               { "37150500001", {u8"6.8x51mm Hybrid", DA68x51mm, 5, 4714} }, // 6.8x51mm
               { "37150400001", {u8"6.8x51mm FMJ", DA68x51mm, 4, 1991} }, // 6.8x51mm

               // 7.62x39mm
               { "37110500001", {u8"7.62x39mm AP", DA762x39mm, 5, 3622} }, // 7.62x39mm
               { "37110400001", {u8"7.62x39mm BP", DA762x39mm, 4, 1688} }, // 7.62x39mm
               { "37110300001", {u8"7.62x39mm PS", DA762x39mm, 3, 362} }, // 7.62x39mm
               { "37110200001", {u8"7.62x39mm T45M", DA762x39mm, 2, 107} }, // 7.62x39mm
               { "37110100001", {u8"7.62x39mm LP", DA762x39mm, 1, 42} }, // 7.62x39mm

               // 7.62x51mm
               { "37170600001", {u8"7.62x51mm M61", DA762x51mm, 6, 0} }, // 7.62x51mm
               { "37170500001", {u8"7.62x51mm M62", DA762x51mm, 5, 5006} }, // 7.62x51mm
               { "37170400001", {u8"7.62x51mm M80", DA762x51mm, 4, 1905} }, // 7.62x51mm
               { "37170300001", {u8"7.62x51mm BPZ", DA762x51mm, 3, 415} }, // 7.62x51mm
               { "37170200001", {u8"7.62x51mm UN", DA762x51mm, 2, 113} }, // 7.62x51mm

               // 7.62x54mm
               { "37180600001", {u8"7.62x54R SNB", DA762x54mm, 6, 0} }, // 7.62x54mm
               { "37180500001", {u8"7.62x54R BT", DA762x54mm, 5, 3654} }, // 7.62x54mm
               { "37180400001", {u8"7.62x54R LPS", DA762x54mm, 4, 1736} }, // 7.62x54mm
               { "37180300001", {u8"7.62x54R T46M", DA762x54mm, 3, 372} }, // 7.62x54mm


               // 9x19mm
               { "37200400001", {u8"9x19mm PBP", DA9x19mm, 4, 1432} }, // 9x19mm
               { "37200000001", {u8"9x19mm RIP", DA9x19mm, 3, 736} }, // 9x19mm
               { "37200300001", {u8"9x19mm AP6.3", DA9x19mm, 3, 500} }, // 9x19mm
               { "37200200001", {u8"9x19mm Pst", DA9x19mm, 2, 81} }, // 9x19mm
               { "37200100001", {u8"9x19mm PSO", DA9x19mm, 1, 28} }, // 9x19mm

               // 9x39mm
               { "37140500001", {u8"9x39mm BP", DA9x39mm, 5, 4208} }, // 9x39mm
               { "37140400001", {u8"9x39mm SP6", DA9x39mm, 4, 1970} }, // 9x39mm
               { "37140300001", {u8"9x39mm SP5", DA9x39mm, 3, 610} }, // 9x39mm

               // 4.6x30mm
                { "37260500001", {u8"4.6x30mm AP SX", DA46x30mm, 5, 2762} }, // 4.6x30mm
                { "37260400001", {u8"4.6x30mm FMJ SX", DA46x30mm, 4, 1396} }, // 4.6x30mm
                { "37260300001", {u8"4.6x30mm Subsonic SX", DA46x30mm, 3, 532} }, // 4.6x30mm

                // .338 Lap Mag
                { "37240700001", {u8".338 Lap Mag AP", DA338, 6, 0} }, // .338 Lap Mag

                //弹药大类



                //收集品大类

                // 收集品
                   { "15010050001", {u8"黄金瞪羚", DA15010050001, 6, 427838} }, // 收集品
                   { "15020010031", {u8"强化碳纤维板", DA15020010031, 6, 2185778} }, // 收集品
                   { "15020010033", {u8"火箭燃料", DA15020010033, 6, 0} }, // 收集品
                   { "15030010012", {u8"摄影机", DA15030010012, 6, 618559} }, // 收集品
                   { "15030050001", {u8"显卡", DA15030050001, 6, 331001} }, // 收集品
                   { "15030050002", {u8"军用无人机", DA15030050002, 6, 532212} }, // 收集品
                   { "15030050004", {u8"军用电台", DA15030050004, 6, 970794} }, // 收集品
                   { "15030050007", {u8"笔记本电脑", DA15030050007, 6, 1764286} }, // 收集品
                   { "15030050008", {u8"刀片服务器", DA15030050008, 6, 1420960} }, // 收集品
                   { "15030050012", {u8"高速磁盘阵列", DA15030050012, 6, 1554589} }, // 收集品
                   { "15030050013", {u8"G.T.I卫星通信天线", DA15030050013, 6, 0} }, // 收集品
                   { "15030050014", {u8"飞行记录仪", DA15030050014, 6, 1430052} }, // 收集品
                   { "15030050017", {u8"军用炮弹", DA15030050017, 6, 1441139} }, // 收集品
                   { "15030050018", {u8"军用控制终端", DA15030050018, 6, 384131} }, // 收集品
                   { "15040050002", {u8"克劳迪乌斯半身像", DA15040050002, 6, 1273924} }, // 收集品
                   { "15060040004", {u8"呼吸机", DA15060040004, 6, 443944} }, // 收集品
                   { "15060080015", {u8"奥莉薇娅香槟", DA15060080015, 6, 336662} }, // 收集品
                   { "15070040003", {u8"实验数据", DA15070040003, 6, 226099} }, // 收集品
                   { "15070050001", {u8"量子存储", DA15070050001, 6, 274523} }, // 收集品
                   { "15080040001", {u8"棘龙爪化石", DA15080040001, 6, 345791} }, // 收集品
                   { "15080050003", {u8"滑膛枪展品", DA15080050003, 6, 691815} }, // 收集品
                   { "15080050006", {u8"非洲之心", DA15080050006, 6, 12992658} }, // 收集品
                   { "15080050010", {u8"万足金条", DA15080050010, 6, 329840} }, // 收集品
                   { "15080050014", {u8"赛伊德的怀表", DA15080050014, 6, 213935} }, // 收集品
                   { "15080050030", {u8"曼德尔超算单元", DA15080050030, 6, 1998229} }, // 收集品
                   { "15080050031", {u8"便携军用雷达", DA15080050031, 6, 2087214} }, // 收集品
                   { "15080050032", {u8"军用信息终端", DA15080050032, 6, 889166} }, // 收集品
                   { "15080050040", {u8"主战坦克模型", DA15080050040, 6, 2114731} }, // 收集品
                   { "15080050041", {u8"步战车模型", DA15080050041, 6, 1299591} }, // 收集品
                   { "15080050042", {u8"名贵机械表", DA15080050042, 6, 209873} }, // 收集品
                   { "15080050044", {u8"绝密服务器", DA15080050044, 6, 2060896} }, // 收集品
                   { "15080050058", {u8"自动体外除颤器", DA15080050058, 6, 1558955} }, // 收集品
                   { "15080050061", {u8"云存储阵列", DA15080050061, 6, 1416121} }, // 收集品
                   { "15080050066", {u8"扫拖一体机器人", DA15080050066, 6, 1956725} }, // 收集品
                   { "15080050067", {u8"强力吸尘器", DA15080050067, 6, 1422889} }, // 收集品
                   { "15080050069", {u8"高级咖啡豆", DA15080050069, 6, 0} }, // 收集品
                   { "15080050097", {u8"复苏呼吸机", DA15080050097, 6, 8897448} }, // 收集品
                   { "15080050098", {u8"微型反应炉", DA15080050098, 6, 3628994} }, // 收集品
                   { "15080050099", {u8"装甲车电池", DA15080050099, 6, 2660546} }, // 收集品
                   { "15080050100", {u8"动力电池组", DA15080050100, 6, 1828040} }, // 收集品
                   { "15080050113", {u8"医疗机械人", DA15080050113, 6, 1254905} }, // 收集品
                   { "15080050120", {u8"雷斯的留声机", DA15080050120, 6, 1260979} }, // 收集品
                   { "15080050121", {u8"万金泪冠", DA15080050121, 6, 3292602} }, // 收集品
                   { "15080050122", {u8"“天圆地方”", DA15080050122, 6, 553158} }, // 收集品
                   { "15080050123", {u8"“纵横”", DA15080050123, 6, 3225490} }, // 收集品
                   { "15080050128", {u8"ECMO", DA15080050128, 6, 2245495} }, // 收集品
                   { "15080050131", {u8"“钻石”鱼子酱", DA15080050131, 6, 173646} }, // 收集品
                   { "15080050142", {u8"海洋之泪", DA15080050142, 6, 21950167} }, // 收集品
                   { "15080050144", {u8"浮力补偿设备", DA15080050144, 6, 0} }, // 收集品
                   { "15080050151", {u8"潮汐监狱地图-4", DA15080050151, 6, 309420} }, // 收集品
                   { "15080050161", {u8"Alpha脑机实验数据-渡鸦", DA15080050161, 6, 179086} }, // 收集品
                   { "15200000034", {u8"乙巳玄武", DA15200000034, 6, 0} }, // 收集品
                   { "15200000049", {u8"炫彩麦小蛋", DA15200000049, 6, 0} }, // 收集品
                   { "15200000058", {u8"幸运木雕", DA15200000058, 6, 0} }, // 收集品
                   { "15200000059", {u8"吴彦祖之镜", DA15200000059, 6, 0} }, // 收集品
                   { "15200000069", {u8"炫彩克小圈", DA15200000069, 6, 0} }, // 收集品
                   { "15200000071", {u8"手办-阿米娅（近卫）", DA15200000071, 6, 0} }, // 收集品
                   { "15200000072", {u8"至纯源石", DA15200000072, 6, 0} }, // 收集品
                   { "15020010036", {u8"燃料电池", DA15020010036, 5, 366843} }, // 收集品
                   { "15030040001", {u8"镜头", DA15030040001, 5, 165854} }, // 收集品
                   { "15030040003", {u8"CPU", DA15030040003, 5, 63911} }, // 收集品
                   { "15030040013", {u8"手机", DA15030040013, 5, 61139} }, // 收集品
                   { "15030050003", {u8"可编程处理器", DA15030050003, 5, 122810} }, // 收集品
                   { "15030050006", {u8"数码相机", DA15030050006, 5, 72422} }, // 收集品
                   { "15030050019", {u8"军用炸药", DA15030050019, 5, 128883} }, // 收集品
                   { "15040010019", {u8"E型滤毒罐", DA15040010019, 5, 55705} }, // 收集品
                   { "15040010023", {u8"移动电缆", DA15040010023, 5, 399044} }, // 收集品
                   { "15060040001", {u8"静脉定位器", DA15060040001, 5, 78456} }, // 收集品
                   { "15060040003", {u8"血氧仪", DA15060040003, 5, 62119} }, // 收集品
                   { "15060080014", {u8"咖啡", DA15060080014, 5, 68383} }, // 收集品
                   { "15070040001", {u8"资料：设计图纸", DA15070040001, 5, 67078} }, // 收集品
                   { "15080050002", {u8"纯金打火机", DA15080050002, 5, 61527} }, // 收集品
                   { "15080050004", {u8"功绩勋章", DA15080050004, 5, 81328} }, // 收集品
                   { "15080050009", {u8"亮闪闪的海盗金币", DA15080050009, 5, 57586} }, // 收集品
                   { "15080050013", {u8"雷斯的乐谱本", DA15080050013, 5, 104954} }, // 收集品
                   { "15080050015", {u8"阿萨拉特色酒杯", DA15080050015, 5, 62570} }, // 收集品
                   { "15080050025", {u8"高级子弹生产零件", DA15080050025, 5, 0} }, // 收集品
                   { "15080050033", {u8"军用卫星通讯仪", DA15080050033, 5, 230791} }, // 收集品
                   { "15080050034", {u8"单反相机", DA15080050034, 5, 129245} }, // 收集品
                   { "15080050035", {u8"军用望远镜", DA15080050035, 5, 93330} }, // 收集品
                   { "15080050062", {u8"阵列服务器", DA15080050062, 5, 1141395} }, // 收集品
                   { "15080050063", {u8"哈夫克机密档案", DA15080050063, 5, 0} }, // 收集品
                   { "15080050071", {u8"盒装挂耳咖啡", DA15080050071, 5, 213067} }, // 收集品
                   { "15080050082", {u8"本地特色首饰", DA15080050082, 5, 392358} }, // 收集品
                   { "15080050083", {u8"座钟", DA15080050083, 5, 203045} }, // 收集品
                   { "15080050088", {u8"大型电台", DA15080050088, 5, 779731} }, // 收集品
                   { "15080050089", {u8"军用弹道计算机", DA15080050089, 5, 91217} }, // 收集品
                   { "15080050090", {u8"高速固态硬盘", DA15080050090, 5, 74679} }, // 收集品
                   { "15080050092", {u8"卫队金扳指", DA15080050092, 5, 103562} }, // 收集品
                   { "15080050093", {u8"优秀雇员奖杯", DA15080050093, 5, 68377} }, // 收集品
                   { "15080050094", {u8"赛伊德的手弩", DA15080050094, 5, 183309} }, // 收集品
                   { "15080050095", {u8"脑机控制端子", DA15080050095, 5, 57326} }, // 收集品
                   { "15080050101", {u8"固体燃料", DA15080050101, 5, 68181} }, // 收集品
                   { "15080050115", {u8"体内除颤器", DA15080050115, 5, 57849} }, // 收集品
                   { "15080050118", {u8"紫外线灯", DA15080050118, 5, 91895} }, // 收集品
                   { "15080050126", {u8"卫星电话", DA15080050126, 5, 84187} }, // 收集品
                   { "15080050129", {u8"心脏支架", DA15080050129, 5, 76486} }, // 收集品
                   { "15080050132", {u8"“蓝宝石”龙舌兰", DA15080050132, 5, 80639} }, // 收集品
                   { "15080050133", {u8"珠宝头冠", DA15080050133, 5, 143446} }, // 收集品
                   { "15080050135", {u8"荷美尔陶俑", DA15080050135, 5, 90471} }, // 收集品
                   { "15080050137", {u8"发条八音盒", DA15080050137, 5, 58569} }, // 收集品
                   { "15080050138", {u8"金枝桂冠", DA15080050138, 5, 84769} }, // 收集品
                   { "15080050140", {u8"藏秘筒", DA15080050140, 5, 56992} }, // 收集品
                   { "15080050143", {u8"三角蚌小珍珠", DA15080050143, 5, 55951} }, // 收集品
                   { "15080050148", {u8"潮汐监狱地图-1", DA15080050148, 5, 10037} }, // 收集品
                   { "15080050149", {u8"潮汐监狱地图-2", DA15080050149, 5, 24916} }, // 收集品
                   { "15080050150", {u8"潮汐监狱地图-3", DA15080050150, 5, 76937} }, // 收集品
                   { "15080050162", {u8"营养粥罐头", DA15080050162, 5, 59055} }, // 收集品
                   { "15080050163", {u8"海鲜粥罐头", DA15080050163, 5, 57903} }, // 收集品
                   { "15080050164", {u8"渡鸦项坠", DA15080050164, 5, 60080} }, // 收集品
                   { "15090010040", {u8"机械工蜂模型", DA15090010040, 5, 0} }, // 收集品
                   { "15200000031", {u8"脑机relink医疗报告", DA15200000031, 5, 513263} }, // 收集品
                   { "15200000032", {u8"心灵感应.魔方", DA15200000032, 5, 181515} }, // 收集品
                   { "15200000048", {u8"麦小蛋", DA15200000048, 5, 0} }, // 收集品
                   { "15200000068", {u8"克小圈", DA15200000068, 5, 0} }, // 收集品
                   { "15200000070", {u8"手办-阿米娅", DA15200000070, 5, 0} }, // 收集品
                   { "15200000075", {u8"明日方舟OST-1", DA15200000075, 5, 0} }, // 收集品
                   { "15020010024", {u8"高出力粉碎钳", DA15020010024, 4, 55199} }, // 收集品
                   { "15020010035", {u8"高级燃料", DA15020010035, 4, 0} }, // 收集品
                   { "15020050001", {u8"自旋型手锯", DA15020050001, 4, 54184} }, // 收集品
                   { "15020050003", {u8"聚乙烯纤维", DA15020050003, 4, 47153} }, // 收集品
                   { "15020050004", {u8"防弹陶瓷", DA15020050004, 4, 0} }, // 收集品
                   { "15020050005", {u8"特种钢", DA15020050005, 4, 44805} }, // 收集品
                   { "15020050006", {u8"钛合金", DA15020050006, 4, 0} }, // 收集品
                   { "15030040005", {u8"固态硬盘", DA15030040005, 4, 33639} }, // 收集品
                   { "15030040006", {u8"内存条", DA15030040006, 4, 26127} }, // 收集品
                   { "15030040007", {u8"ASOS电脑主板", DA15030040007, 4, 47207} }, // 收集品
                   { "15030040012", {u8"收音机", DA15030040012, 4, 23915} }, // 收集品
                   { "15030040014", {u8"电子干扰器", DA15030040014, 4, 11983} }, // 收集品
                   { "15030050005", {u8"HIFI声卡", DA15030050005, 4, 24980} }, // 收集品
                   { "15030050011", {u8"GS5 手柄", DA15030050011, 4, 29317} }, // 收集品
                   { "15040010014", {u8"阿萨拉风情水壶", DA15040010014, 4, 31964} }, // 收集品
                   { "15040010015", {u8"间谍笔", DA15040010015, 4, 20952} }, // 收集品
                   { "15040040007", {u8"电动车电池", DA15040040007, 4, 82482} }, // 收集品
                   { "15040050003", {u8"已损坏的热像仪", DA15040050003, 4, 46700} }, // 收集品
                   { "15060040002", {u8"血压仪", DA15060040002, 4, 36755} }, // 收集品
                   { "15060080005", {u8"生津柠檬茶", DA15060080005, 4, 14912} }, // 收集品
                   { "15060080008", {u8"清新橘味能量凝胶", DA15060080008, 4, 27495} }, // 收集品
                   { "15070050002", {u8"资料：军事情报", DA15070050002, 4, 12479} }, // 收集品
                   { "15080040002", {u8"海盗弯刀", DA15080040002, 4, 22750} }, // 收集品
                   { "15080040003", {u8"犄角墙饰", DA15080040003, 4, 17029} }, // 收集品
                   { "15080050001", {u8"后妃耳环", DA15080050001, 4, 13927} }, // 收集品
                   { "15080050016", {u8"阿萨拉特色酒壶", DA15080050016, 4, 24586} }, // 收集品
                   { "15080050018", {u8"黄金饰章", DA15080050018, 4, 20368} }, // 收集品
                   { "15080050024", {u8"中级子弹生产零件", DA15080050024, 4, 0} }, // 收集品
                   { "15080050036", {u8"军用热像仪", DA15080050036, 4, 70234} }, // 收集品
                   { "15080050037", {u8"广角镜头", DA15080050037, 4, 51514} }, // 收集品
                   { "15080050038", {u8"专业声卡", DA15080050038, 4, 44363} }, // 收集品
                   { "15080050043", {u8"仪典匕首", DA15080050043, 4, 104488} }, // 收集品
                   { "15080050045", {u8"加密路由器", DA15080050045, 4, 44884} }, // 收集品
                   { "15080050057", {u8"无菌敷料包", DA15080050057, 4, 21193} }, // 收集品
                   { "15080050064", {u8"阿萨拉卫队机密档案", DA15080050064, 4, 23659} }, // 收集品
                   { "15080050068", {u8"胶囊咖啡机套组", DA15080050068, 4, 38473} }, // 收集品
                   { "15080050070", {u8"三角洲特种部队：黑鹰坠落（盒装版）", DA15080050070, 4, 0} }, // 收集品
                   { "15080050091", {u8"便携音响", DA15080050091, 4, 26830} }, // 收集品
                   { "15080050102", {u8"信号棒", DA15080050102, 4, 22690} }, // 收集品
                   { "15080050103", {u8"燃气喷灯", DA15080050103, 4, 33288} }, // 收集品
                   { "15080050105", {u8"军用露营灯", DA15080050105, 4, 44882} }, // 收集品
                   { "15080050106", {u8"便携生存套组", DA15080050106, 4, 23899} }, // 收集品
                   { "15080050114", {u8"人工膝关节", DA15080050114, 4, 23981} }, // 收集品
                   { "15080050117", {u8"离心机", DA15080050117, 4, 59859} }, // 收集品
                   { "15080050119", {u8"植物样本", DA15080050119, 4, 17578} }, // 收集品
                   { "15080050124", {u8"阿萨拉特色提灯", DA15080050124, 4, 35823} }, // 收集品
                   { "15080050127", {u8"生化培养箱", DA15080050127, 4, 55749} }, // 收集品
                   { "15080050130", {u8"电动马达", DA15080050130, 4, 0} }, // 收集品
                   { "15080050134", {u8"马赛克灯台", DA15080050134, 4, 119093} }, // 收集品
                   { "15080050136", {u8"鳄鱼蛋", DA15080050136, 4, 22607} }, // 收集品
                   { "15080050139", {u8"图腾箭矢", DA15080050139, 4, 14436} }, // 收集品
                   { "15200000044", {u8"OLIGHT WARRIOR 3S联名手电", DA15200000044, 4, 19714} }, // 收集品
                   { "15200000061", {u8"鳄鱼血样", DA15200000061, 4, 0} }, // 收集品
                   { "15200000074", {u8"高级情报凭证", DA15200000074, 4, 0} }, // 收集品
                   { "15020010015", {u8"一包水泥", DA15020010015, 3, 53394} }, // 收集品
                   { "15020010016", {u8"一桶油漆", DA15020010016, 3, 21371} }, // 收集品
                   { "15020010018", {u8"机械破障锤", DA15020010018, 3, 29728} }, // 收集品
                   { "15020010023", {u8"高精数显卡尺", DA15020010023, 3, 15116} }, // 收集品
                   { "15020010025", {u8"高分子布料", DA15020010025, 3, 0} }, // 收集品
                   { "15020010028", {u8"燃油", DA15020010028, 3, 0} }, // 收集品
                   { "15020010034", {u8"低级燃料", DA15020010034, 3, 14370} }, // 收集品
                   { "15020010037", {u8"燃气罐", DA15020010037, 3, 21622} }, // 收集品
                   { "15020040001", {u8"工具箱", DA15020040001, 3, 0} }, // 收集品
                   { "15020040002", {u8"芳纶纤维", DA15020040002, 3, 25232} }, // 收集品
                   { "15020050002", {u8"无线便携电钻", DA15020050002, 3, 31113} }, // 收集品
                   { "15020050008", {u8"继电器", DA15020050008, 3, 9589} }, // 收集品
                   { "15030010001", {u8"军用移动电源", DA15030010001, 3, 9581} }, // 收集品
                   { "15030010008", {u8"音频播放器", DA15030010008, 3, 10156} }, // 收集品
                   { "15030040002", {u8"摄像头", DA15030040002, 3, 11804} }, // 收集品
                   { "15030040010", {u8"液晶显示屏", DA15030040010, 3, 25085} }, // 收集品
                   { "15030050016", {u8"太阳能板", DA15030050016, 3, 33513} }, // 收集品
                   { "15040010017", {u8"火药", DA15040010017, 3, 20287} }, // 收集品
                   { "15040010021", {u8"枪械零件", DA15040010021, 3, 17542} }, // 收集品
                   { "15040010022", {u8"转换插座", DA15040010022, 3, 10399} }, // 收集品
                   { "15060010004", {u8"额温枪", DA15060010004, 3, 11507} }, // 收集品
                   { "15060010006", {u8"听诊器", DA15060010006, 3, 17066} }, // 收集品
                   { "15060010007", {u8"医用酒精", DA15060010007, 3, 8851} }, // 收集品
                   { "15060080010", {u8"香喷喷炒面", DA15060080010, 3, 8716} }, // 收集品
                   { "15060080011", {u8"可乐", DA15060080011, 3, 13260} }, // 收集品
                   { "15060080013", {u8"军用罐头", DA15060080013, 3, 18055} }, // 收集品
                   { "15060080016", {u8"大豆蛋白粉包", DA15060080016, 3, 12623} }, // 收集品
                   { "15070010001", {u8"U盘", DA15070010001, 3, 11976} }, // 收集品
                   { "15070010002", {u8"存储卡", DA15070010002, 3, 7426} }, // 收集品
                   { "15070040002", {u8"资料：商业文件", DA15070040002, 3, 7436} }, // 收集品
                   { "15070050003", {u8"情报文件", DA15070050003, 3, 15900} }, // 收集品
                   { "15080050008", {u8"古怪的海盗银币", DA15080050008, 3, 9568} }, // 收集品
                   { "15080050011", {u8"古老的海盗望远镜", DA15080050011, 3, 11371} }, // 收集品
                   { "15080050012", {u8"“起舞的女郎”挂饰", DA15080050012, 3, 15817} }, // 收集品
                   { "15080050021", {u8"阿萨拉时尚周刊", DA15080050021, 3, 16674} }, // 收集品
                   { "15080050023", {u8"初级子弹生产零件", DA15080050023, 3, 20799} }, // 收集品
                   { "15080050026", {u8"三角洲特种部队：黑鹰坠落-战队之刃", DA15080050026, 3, 9029} }, // 收集品
                   { "15080050027", {u8"三角洲特种部队：刺刀特遣队", DA15080050027, 3, 11337} }, // 收集品
                   { "15080050039", {u8"电子温度计", DA15080050039, 3, 18100} }, // 收集品
                   { "15080050065", {u8"骨锯", DA15080050065, 3, 21428} }, // 收集品
                   { "15080050072", {u8"摩卡咖啡壶", DA15080050072, 3, 14893} }, // 收集品
                   { "15080050073", {u8"维生素泡腾片", DA15080050073, 3, 9877} }, // 收集品
                   { "15080050074", {u8"英式袋泡茶", DA15080050074, 3, 10072} }, // 收集品
                   { "15080050075", {u8"木雕烟斗", DA15080050075, 3, 49305} }, // 收集品
                   { "15080050076", {u8"糖三角", DA15080050076, 3, 12440} }, // 收集品
                   { "15080050096", {u8"军情录音", DA15080050096, 3, 29383} }, // 收集品
                   { "15080050107", {u8"狩猎火柴", DA15080050107, 3, 12687} }, // 收集品
                   { "15080050108", {u8"多用途电池", DA15080050108, 3, 8848} }, // 收集品
                   { "15080050109", {u8"轻型户外炉具", DA15080050109, 3, 22854} }, // 收集品
                   { "15080050116", {u8"电子显微镜", DA15080050116, 3, 15080} }, // 收集品
                   { "15090010041", {u8"医疗无人机", DA15090010041, 3, 34767} }, // 收集品
                   { "15200000073", {u8"源石碎片", DA15200000073, 3, 0} }, // 收集品
                   { "15010010013", {u8"电火机", DA15010010013, 2, 2782} }, // 收集品
                   { "15010010015", {u8"迷你氢电池", DA15010010015, 2, 22439} }, // 收集品
                   { "15020010005", {u8"螺丝刀", DA15020010005, 2, 2859} }, // 收集品
                   { "15020010007", {u8"电动爆破锤", DA15020010007, 2, 4012} }, // 收集品
                   { "15020010008", {u8"原木木板", DA15020010008, 2, 4199} }, // 收集品
                   { "15020010012", {u8"电线", DA15020010012, 2, 2026} }, // 收集品
                   { "15020010017", {u8"便携液压扳手", DA15020010017, 2, 2159} }, // 收集品
                   { "15020010019", {u8"尖嘴钳", DA15020010019, 2, 2473} }, // 收集品
                   { "15020010020", {u8"电笔", DA15020010020, 2, 2199} }, // 收集品
                   { "15020010021", {u8"角磨机", DA15020010021, 2, 4070} }, // 收集品
                   { "15020010026", {u8"波纹软管", DA15020010026, 2, 2349} }, // 收集品
                   { "15020010027", {u8"模拟温度计", DA15020010027, 2, 2135} }, // 收集品
                   { "15020010030", {u8"喷漆", DA15020010030, 2, 3899} }, // 收集品
                   { "15020010032", {u8"LED灯管", DA15020010032, 2, 3328} }, // 收集品
                   { "15020040003", {u8"压力计", DA15020040003, 2, 4294} }, // 收集品
                   { "15020040004", {u8"水平仪", DA15020040004, 2, 4230} }, // 收集品
                   { "15020050007", {u8"电容", DA15020050007, 2, 2193} }, // 收集品
                   { "15030010002", {u8"手机电池", DA15030010002, 2, 1879} }, // 收集品
                   { "15030010007", {u8"DVD光驱", DA15030010007, 2, 3918} }, // 收集品
                   { "15030010011", {u8"电源", DA15030010011, 2, 5975} }, // 收集品
                   { "15030010013", {u8"印刷电路板", DA15030010013, 2, 2703} }, // 收集品
                   { "15030010014", {u8"键盘", DA15030010014, 2, 2518} }, // 收集品
                   { "15030010018", {u8"风冷散热器", DA15030010018, 2, 2839} }, // 收集品
                   { "15030010019", {u8"机械硬盘", DA15030010019, 2, 2806} }, // 收集品
                   { "15030040011", {u8"超高频读卡器", DA15030040011, 2, 2238} }, // 收集品
                   { "15040010003", {u8"古老的斯芬克斯像", DA15040010003, 2, 5277} }, // 收集品
                   { "15040010012", {u8"插座", DA15040010012, 2, 2032} }, // 收集品
                   { "15060010001", {u8"盐溶液", DA15060010001, 2, 2005} }, // 收集品
                   { "15060010002", {u8"手术镊子", DA15060010002, 2, 2520} }, // 收集品
                   { "15060010003", {u8"小药瓶", DA15060010003, 2, 2710} }, // 收集品
                   { "15060010010", {u8"注射器", DA15060010010, 2, 2145} }, // 收集品
                   { "15060010012", {u8"输液工具", DA15060010012, 2, 2291} }, // 收集品
                   { "15060080001", {u8"苹果", DA15060080001, 2, 2398} }, // 收集品
                   { "15060080004", {u8"无糖缓释能量棒", DA15060080004, 2, 1698} }, // 收集品
                   { "15060080006", {u8"纯净水", DA15060080006, 2, 2191} }, // 收集品
                   { "15060080009", {u8"野外能量棒", DA15060080009, 2, 2983} }, // 收集品
                   { "15070010005", {u8"建筑图纸1号", DA15070010005, 2, 3076} }, // 收集品
                   { "15070010006", {u8"建筑图纸2号", DA15070010006, 2, 3919} }, // 收集品
                   { "15070010007", {u8"建筑图纸3号", DA15070010007, 2, 3410} }, // 收集品
                   { "15070010008", {u8"建筑图纸4号", DA15070010008, 2, 4169} }, // 收集品
                   { "15070010009", {u8"建筑图纸5号", DA15070010009, 2, 3305} }, // 收集品
                   { "15080010003", {u8"非洲鼓", DA15080010003, 2, 4273} }, // 收集品
                   { "15080010004", {u8"太阳碟", DA15080010004, 2, 5463} }, // 收集品
                   { "15080040004", {u8"残弹挂坠", DA15080040004, 2, 3488} }, // 收集品
                   { "15080040005", {u8"非洲木雕", DA15080040005, 2, 4363} }, // 收集品
                   { "15080050007", {u8"锈迹斑斑的海盗铜币", DA15080050007, 2, 2273} }, // 收集品
                   { "15080050017", {u8"阿萨拉特色陶瓷", DA15080050017, 2, 6111} }, // 收集品
                   { "15080050019", {u8"酒店宣传海报", DA15080050019, 2, 4736} }, // 收集品
                   { "15080050020", {u8"阿萨拉新闻周刊", DA15080050020, 2, 6070} }, // 收集品
                   { "15080050022", {u8"阿萨拉娱乐月刊", DA15080050022, 2, 5142} }, // 收集品
                   { "15080050077", {u8"调料套组", DA15080050077, 2, 7073} }, // 收集品
                   { "15080050078", {u8"袋装咖啡豆", DA15080050078, 2, 5448} }, // 收集品
                   { "15080050079", {u8"当地再制咖啡", DA15080050079, 2, 2570} }, // 收集品
                   { "15080050080", {u8"强力胶", DA15080050080, 2, 2933} }, // 收集品
                   { "15080050084", {u8"石工锤", DA15080050084, 2, 13508} }, // 收集品
                   { "15080050087", {u8"手锯", DA15080050087, 2, 12658} }, // 收集品
                   { "15080050110", {u8"充电电池组", DA15080050110, 2, 3858} }, // 收集品
                   { "15080050111", {u8"9V电池", DA15080050111, 2, 2850} }, // 收集品
                   { "15090910017", {u8"私密笔记簿", DA15090910017, 2, 5072} }, // 收集品
                   { "15090910022", {u8"签章联运单", DA15090910022, 2, 4624} }, // 收集品
                   { "15090910023", {u8"个人信笺", DA15090910023, 2, 2938} }, // 收集品
                   { "15010010004", {u8"含氟牙膏", DA15010010004, 1, 2156} }, // 收集品
                   { "15010010008", {u8"火柴", DA15010010008, 1, 1018} }, // 收集品
                   { "15020010001", {u8"精密工具组", DA15020010001, 1, 1080} }, // 收集品
                   { "15020010002", {u8"防水胶布", DA15020010002, 1, 1073} }, // 收集品
                   { "15020010003", {u8"布基胶带", DA15020010003, 1, 1275} }, // 收集品
                   { "15020010004", {u8"油漆刷", DA15020010004, 1, 1302} }, // 收集品
                   { "15020010006", {u8"工具刀", DA15020010006, 1, 2292} }, // 收集品
                   { "15020010010", {u8"音波测距卷尺", DA15020010010, 1, 1073} }, // 收集品
                   { "15020010014", {u8"直角尺", DA15020010014, 1, 2585} }, // 收集品
                   { "15030010009", {u8"鼠标", DA15030010009, 1, 921} }, // 收集品
                   { "15040010007", {u8"扑克牌-J", DA15040010007, 1, 2505} }, // 收集品
                   { "15040010008", {u8"扑克牌-Q", DA15040010008, 1, 10621} }, // 收集品
                   { "15040010009", {u8"扑克牌-K", DA15040010009, 1, 10698} }, // 收集品
                   { "15040010016", {u8"网线", DA15040010016, 1, 1065} }, // 收集品
                   { "15060010008", {u8"手术剪刀", DA15060010008, 1, 1011} }, // 收集品
                   { "15060010009", {u8"外科手套", DA15060010009, 1, 1116} }, // 收集品
                   { "15060080002", {u8"酸奶", DA15060080002, 1, 944} }, // 收集品
                   { "15060080003", {u8"基础蛋白粉", DA15060080003, 1, 961} }, // 收集品
                   { "15060080007", {u8"昴星干脆面", DA15060080007, 1, 919} }, // 收集品
                   { "15080050046", {u8"扑克牌-10", DA15080050046, 1, 1975} }, // 收集品
                   { "15080050047", {u8"扑克牌-9", DA15080050047, 1, 1881} }, // 收集品
                   { "15080050048", {u8"扑克牌-8", DA15080050048, 1, 12323} }, // 收集品
                   { "15080050049", {u8"扑克牌-7", DA15080050049, 1, 2485} }, // 收集品
                   { "15080050050", {u8"扑克牌-6", DA15080050050, 1, 2150} }, // 收集品
                   { "15080050051", {u8"扑克牌-5", DA15080050051, 1, 2150} }, // 收集品
                   { "15080050052", {u8"扑克牌-4", DA15080050052, 1, 2399} }, // 收集品
                   { "15080050053", {u8"扑克牌-3", DA15080050053, 1, 12605} }, // 收集品
                   { "15080050054", {u8"扑克牌-2", DA15080050054, 1, 11974} }, // 收集品
                   { "15080050055", {u8"扑克牌-A", DA15080050055, 1, 7929} }, // 收集品
                   { "15080050056", {u8"资料残页", DA15080050056, 1, 903} }, // 收集品
                   { "15080050059", {u8"扑克牌-小王", DA15080050059, 1, 13379} }, // 收集品
                   { "15080050060", {u8"扑克牌-大王", DA15080050060, 1, 12968} }, // 收集品
                   { "15080050081", {u8"胡椒瓶", DA15080050081, 1, 1766} }, // 收集品
                   { "15080050085", {u8"羊角锤", DA15080050085, 1, 3632} }, // 收集品
                   { "15080050086", {u8"一盒钉子", DA15080050086, 1, 2663} }, // 收集品
                   { "15080050112", {u8"盒装蜡烛", DA15080050112, 1, 2263} }, // 收集品
                   { "15090010024", {u8"军情照片", DA15090010024, 1, 2152} }, // 收集品
                   { "15090010026", {u8"人像照片", DA15090010026, 1, 2053} }, // 收集品
                   { "15090010077", {u8"样本试管", DA15090010077, 1, 1976} }, // 收集品
                   { "15090910016", {u8"当地小报", DA15090910016, 1, 1944} }, // 收集品
                   { "15090910019", {u8"物流信息单", DA15090910019, 1, 1038} }, // 收集品

                   // 消耗品
               { "14060000003", {u8"高级头盔维修组合", DA14060000003, 6, 244225} }, // 消耗品
               { "14060000004", {u8"高级护甲维修组合", DA14060000004, 6, 563026} }, // 消耗品
               { "14020000006", {u8"战地医疗箱", DA14020000006, 5, 103056} }, // 消耗品
               { "14060000001", {u8"精密头盔维修包", DA14060000001, 5, 141408} }, // 消耗品
               { "14060000002", {u8"精密护甲维修包", DA14060000002, 5, 209971} }, // 消耗品
               { "14020000005", {u8"户外医疗箱", DA14020000005, 4, 47615} }, // 消耗品
               { "14030000003", {u8"DEK野战手术包", DA14030000003, 4, 26054} }, // 消耗品
               { "14050000003", {u8"DVE止疼片", DA14050000003, 4, 23341} }, // 消耗品
               { "14060000005", {u8"标准头盔维修包", DA14060000005, 4, 33822} }, // 消耗品
               { "14060000006", {u8"标准护甲维修包", DA14060000006, 4, 80903} }, // 消耗品
               { "14070000003", {u8"M2肌肉注射剂", DA14070000003, 4, 16510} }, // 消耗品
               { "14070000005", {u8"感知强化剂", DA14070000005, 4, 30203} }, // 消耗品
               { "14070000007", {u8"体能强化剂", DA14070000007, 4, 82904} }, // 消耗品
               { "14020000004", {u8"野战急救包", DA14020000004, 3, 15907} }, // 消耗品
               { "14060000007", {u8"自制头盔维修包", DA14060000007, 3, 16011} }, // 消耗品
               { "14060000008", {u8"自制护甲维修包", DA14060000008, 3, 19915} }, // 消耗品
               { "14070000001", {u8"M1肌肉强化针", DA14070000001, 3, 8043} }, // 消耗品
               { "14070000004", {u8"感知激活针", DA14070000004, 3, 17732} }, // 消耗品
               { "14070000006", {u8"体能激活针", DA14070000006, 3, 27240} }, // 消耗品
               { "14070000008", {u8"OE2战斗兴奋剂", DA14070000008, 3, 30669} }, // 消耗品
               { "14070000009", {u8"去甲肾上腺素", DA14070000009, 3, 8850} }, // 消耗品
               { "14020000003", {u8"强效注射器", DA14020000003, 2, 7158} }, // 消耗品
               { "14030000002", {u8"战术快拆手术包", DA14030000002, 2, 8934} }, // 消耗品
               { "14050000002", {u8"瓶装抗生素", DA14050000002, 2, 6555} }, // 消耗品
               { "14020000001", {u8"简易注射器", DA14020000001, 1, 1587} }, // 消耗品
               { "14020000002", {u8"车载急救包", DA14020000002, 1, 3037} }, // 消耗品
               { "14030000001", {u8"简易手术包", DA14030000001, 1, 2350} }, // 消耗品
               { "14040000001", {u8"CAT止血带", DA14040000001, 1, 2507} }, // 消耗品
               { "14040000002", {u8"弹力绷带", DA14040000002, 1, 1039} }, // 消耗品
               { "14050000001", {u8"缓释止痛片", DA14050000001, 1, 1960} }, // 消耗品

               //消耗品大类


               //钥匙大类

               // 钥匙
               // 钥匙
                  { "15050100008", {u8"变电站技术室", DA零号大坝白卡, 6, 3613050} }, // 钥匙
                  { "15050100019", {u8"东楼经理室", DA零号大坝金卡, 6, 4212541} }, // 钥匙
                  { "15050200001", {u8"总裁室会客厅", DA航天基地金卡, 6, 7077879} }, // 钥匙
                  { "15050200004", {u8"黑室服务器室", DA航天基地白卡, 6, 4056129} }, // 钥匙
                  { "15050200005", {u8"蓝室核心", DA航天基地白卡, 6, 4162410} }, // 钥匙
                  { "15050300001", {u8"酒店国王房", DA长弓溪谷金卡, 6, 4594744} }, // 钥匙
                  { "15050300013", {u8"雷达站无人机平台", DA长弓溪谷金卡, 6, 4006798} }, // 钥匙
                  { "15050400001", {u8"地下金库储藏间", DA巴克什金卡, 6, 3414306} }, // 钥匙
                  { "15050400002", {u8"博物馆展厅套间", DA巴克什白卡, 6, 1711804} }, // 钥匙
                  { "15050400005", {u8"老浴场贵宾室", DA巴克什白卡, 6, 1835820} }, // 钥匙
                  { "15050400006", {u8"旅店用餐间", DA巴克什白卡, 6, 2326554} }, // 钥匙
                  { "15050400013", {u8"总裁会议室", DA巴克什白卡, 6, 3247104} }, // 钥匙
                  { "15050500002", {u8"生物样本室", DA15050500002, 6, 5395769} }, // 钥匙
                  { "15050500004", {u8"典狱长收藏室", DA15050500004, 6, 5684335} }, // 钥匙
                  { "15050500013", {u8"三级监狱权限卡", DA15050500013, 6, 5583075} }, // 钥匙
                  { "15050100013", {u8"西楼调控房", DA零号大坝白卡, 5, 1317784} }, // 钥匙
                  { "15050100014", {u8"西楼监视室", DA零号大坝白卡, 5, 481025} }, // 钥匙
                  { "15050100016", {u8"设备领用室", DA零号大坝白卡, 5, 372112} }, // 钥匙
                  { "15050200002", {u8"东区吊桥", DA航天基地白卡, 5, 1382240} }, // 钥匙
                  { "15050200003", {u8"蓝室数据中心", DA航天基地白卡, 5, 1968792} }, // 钥匙
                  { "15050300005", {u8"酒店王子房", DA长弓溪谷白卡, 5, 1697248} }, // 钥匙
                  { "15050300008", {u8"酒店黑桃房", DA长弓溪谷白卡, 5, 1457225} }, // 钥匙
                  { "15050300011", {u8"酒店方片房", DA长弓溪谷白卡, 5, 1102652} }, // 钥匙
                  { "15050300014", {u8"雷达站控制室", DA长弓溪谷白卡, 5, 1210851} }, // 钥匙
                  { "15050300015", {u8"雷达站数据中心", DA长弓溪谷白卡, 5, 1576100} }, // 钥匙
                  { "15050300019", {u8"实验楼资料室", DA长弓溪谷白卡, 5, 1677231} }, // 钥匙
                  { "15050300020", {u8"实验楼办公室", DA长弓溪谷白卡, 5, 1196680} }, // 钥匙
                  { "15050300032", {u8"酒店将军房", DA长弓溪谷白卡, 5, 1130303} }, // 钥匙
                  { "15050400003", {u8"博物馆废弃展厅", DA巴克什白卡, 5, 1123542} }, // 钥匙
                  { "15050400004", {u8"博物馆监控室", DA巴克什白卡, 5, 243070} }, // 钥匙
                  { "15050400011", {u8"1号审讯室", DA巴克什白卡, 5, 877424} }, // 钥匙
                  { "15050400014", {u8"巴别塔供电权限卡", DA巴克什白卡, 5, 527425} }, // 钥匙
                  { "15050400015", {u8"生物数据机房", DA巴克什白卡, 5, 424877} }, // 钥匙
                  { "15050400016", {u8"Relink植入手术室", DA巴克什白卡, 5, 1792190} }, // 钥匙
                  { "15050400017", {u8"医疗会议室", DA巴克什白卡, 5, 1154787} }, // 钥匙
                  { "15050400018", {u8"门诊室", DA巴克什白卡, 5, 652159} }, // 钥匙
                  { "15050500001", {u8"监狱审讯室", DA15050500001, 5, 2899148} }, // 钥匙
                  { "15050500005", {u8"人偶影印室", DA15050500005, 5, 1999222} }, // 钥匙
                  { "15050500010", {u8"水位控制室", DA15050500010, 5, 2312673} }, // 钥匙
                  { "15050500012", {u8"二级监狱权限卡", DA15050500012, 5, 2706341} }, // 钥匙
                  { "15050100001", {u8"水泥厂办公室", DA零号大坝白卡, 4, 373298} }, // 钥匙
                  { "15050100003", {u8"水泥厂宿舍201", DA零号大坝白卡, 4, 387552} }, // 钥匙
                  { "15050100004", {u8"军营保管室", DA零号大坝白卡, 4, 443739} }, // 钥匙
                  { "15050100006", {u8"售票办公室", DA零号大坝白卡, 4, 557461} }, // 钥匙
                  { "15050100007", {u8"中心贵宾室", DA零号大坝白卡, 4, 344005} }, // 钥匙
                  { "15050100022", {u8"地下通道钥匙", DA零号大坝白卡, 4, 208552} }, // 钥匙
                  { "15050200006", {u8"浮力室医务间", DA航天基地白卡, 4, 413955} }, // 钥匙
                  { "15050200007", {u8"西区大门", DA航天基地白卡, 4, 808943} }, // 钥匙
                  { "15050200008", {u8"中控室三楼", DA航天基地白卡, 4, 565558} }, // 钥匙
                  { "15050200009", {u8"员工通道", DA航天基地白卡, 4, 1001393} }, // 钥匙
                  { "15050200010", {u8"组装车间二楼实验室", DA航天基地白卡, 4, 801020} }, // 钥匙
                  { "15050200011", {u8"蓝室玻璃房", DA航天基地白卡, 4, 1092185} }, // 钥匙
                  { "15050200012", {u8"3号宿舍里屋", DA航天基地白卡, 4, 1057755} }, // 钥匙
                  { "15050300017", {u8"雷达站会议室", DA长弓溪谷白卡, 4, 463243} }, // 钥匙
                  { "15050300025", {u8"运输机会议室", DA长弓溪谷白卡, 4, 468712} }, // 钥匙
                  { "15050300026", {u8"小镇餐厅", DA长弓溪谷白卡, 4, 715081} }, // 钥匙
                  { "15050400007", {u8"旅店员工休息室", DA巴克什白卡, 4, 324206} }, // 钥匙
                  { "15050400008", {u8"西城民宅卧室", DA巴克什白卡, 4, 222794} }, // 钥匙
                  { "15050400009", {u8"东城民宅卧室", DA巴克什白卡, 4, 323908} }, // 钥匙
                  { "15050400010", {u8"老浴场餐厅", DA巴克什白卡, 4, 424963} }, // 钥匙
                  { "15050400012", {u8"海洋监测厅", DA巴克什白卡, 4, 555146} }, // 钥匙
                  { "15050500003", {u8"监狱体检室", DA15050500003, 4, 856509} }, // 钥匙
                  { "15050500006", {u8"顶层办公间", DA15050500006, 4, 738163} }, // 钥匙
                  { "15050500007", {u8"仓库区监控房", DA15050500007, 4, 729879} }, // 钥匙
                  { "15050500008", {u8"监狱服务器房", DA15050500008, 4, 838838} }, // 钥匙
                  { "15050500009", {u8"食堂洗碗间", DA15050500009, 4, 1348015} }, // 钥匙
                  { "15050500011", {u8"一级监狱权限卡", DA15050500011, 4, 859074} }, // 钥匙
                  { "15050100009", {u8"变电站宿舍", DA零号大坝白卡, 3, 38626} }, // 钥匙
                  { "15050100011", {u8"西楼医务室", DA零号大坝白卡, 3, 119963} }, // 钥匙
                  { "15050300021", {u8"雷达侧门钥匙", DA长弓溪谷白卡, 3, 221046} }, // 钥匙
                  { "15050300029", {u8"检查站库房", DA长弓溪谷白卡, 3, 231926} }, // 钥匙
                  { "15050300031", {u8"牧场管理房", DA长弓溪谷白卡, 3, 47294} }, // 钥匙
                  { "15050300033", {u8"铁脊车站售票室", DA长弓溪谷白卡, 3, 38754} }, // 钥匙


                  { "15110400001", {u8"青铜身份牌", NULL,3, 1500} }, // 身份牌
                  { "15110400002", {u8"白银身份牌",NULL, 3, 1500} }, // 身份牌
                  { "15110400003", {u8"黄金身份牌",NULL, 3, 1500} }, // 身份牌
                  { "15110400004", {u8"铂金身份牌",NULL, 3, 1500} }, // 身份牌
                  { "15110400005", {u8"钻石身份牌",NULL, 3, 1500} }, // 身份牌
                  { "15110400006", {u8"黑鹰身份牌",NULL, 3, 1500} }, // 身份牌
                  { "15110400007", {u8"巅峰身份牌",NULL, 3, 1500} }, // 身份牌

                  { "15059990002",{u8"塞伊德黑卡", NULL,6, 20000} }, //零号大坝万能卡
                  { "15059990003",{u8"雷斯黑卡",NULL, 6, 20000} }, //长弓溪谷万能卡
                   { "15059900004", {u8"巴克什万能钥匙",NULL, 6, 20000} },
                   { "15059900005", {u8"航天基地万能钥匙",NULL, 6, 20000} },
                   { "15059900006", {u8"潮汐监狱万能钥匙",NULL, 6, 20000} },
                   { "15059900001", {u8"万能钥匙", NULL,6, 200000} },

                   { "16110900003", {u8"隐秘协议箱#L4",NULL, 5, 5000} },
                   { "16110900004", {u8"隐秘协议箱#L1",NULL, 5, 5000} },
                   { "16110900005", {u8"隐秘协议箱#L2",NULL, 5, 5000} },
                   { "16110900006", {u8"隐秘协议箱#L3",NULL, 5, 5000} },
                   { "16110900008", {u8"隐秘协议箱#D4",NULL, 5, 5000} },
                   { "16110900009", {u8"隐秘协议箱#D1",NULL, 5, 5000} },
                   { "16110900010", {u8"隐秘协议箱#D2",NULL, 5, 5000} },
                   { "16110900011", {u8"隐秘协议箱#D3",NULL, 5, 5000} },
                   { "16110900012", {u8"隐秘协议箱#D5",NULL, 5, 5000} },
                   { "16110900013", {u8"隐秘协议箱#L5",NULL, 5, 5000} },
                   { "16110900014", {u8"隐秘协议箱#S1",NULL, 5, 5000} },
                   { "16110900015", {u8"隐秘协议箱#S2",NULL, 5, 5000} },
                   { "16110900016", {u8"隐秘协议箱#S3",NULL, 5, 5000} },
                   { "16110900017", {u8"隐秘协议箱#L6",NULL, 5, 5000} },
                   { "16110900019", {u8"隐秘协议箱#B1",NULL, 5, 5000} },
                   { "16110900020", {u8"隐秘协议箱#B2",NULL, 5, 5000} },
                   { "16110900021", {u8"隐秘协议箱#B3",NULL, 5, 5000} },
                   { "16110900023", {u8"隐秘协议箱#D6",NULL, 5, 5000} },
                   { "16110900026", {u8"隐秘协议箱#B4",NULL, 5, 5000} },
                   { "16110900027", {u8"隐秘协议箱#X1",NULL, 5, 5000} },
                   { "16110900028", {u8"隐秘协议箱#X2",NULL, 5, 5000} },
                   { "16110900029", {u8"隐秘协议箱#X3",NULL, 5, 5000} },
                   { "16110900030", {u8"隐秘协议箱#X4",NULL, 5, 5000} },
                   { "16110900031", {u8"隐秘协议箱#B5",NULL, 5, 5000} },
                   { "16110900033", {u8"隐秘协议箱#L7",NULL, 5, 5000} },
                   { "16110900034", {u8"隐秘协议箱#D7",NULL, 5, 5000} },
                   { "16110900035", {u8"隐秘协议箱#S4",NULL, 5, 5000} },
                   { "16110900036", {u8"隐秘协议箱#B6",NULL, 5, 5000} },
                   { "16110900037", {u8"隐秘协议箱#D8", NULL,5, 5000} },
                   { "16110900038", {u8"隐秘协议箱#T1",NULL, 5, 5000} },
                   { "16110900039", {u8"隐秘协议箱#T2",NULL, 5, 5000} },
                   { "16110900040", {u8"隐秘协议箱#T3",NULL, 5, 5000} },
                   { "16110900041", {u8"隐秘协议箱#T4",NULL, 5, 5000} },
                   { "16110900051", {u8"隐秘协议箱#D9",NULL, 5, 5000} },
                   { "16110900052", {u8"隐秘协议箱#D10",NULL, 5, 5000} },
                   { "16110900053", {u8"隐秘协议箱#D11",NULL, 5, 5000} },
                   { "16110900054", {u8"隐秘协议箱#D12", NULL,5, 5000} },
                   { "16110900055", {u8"隐秘协议箱#D13", NULL,5, 5000} },
                   { "15050901001", {u8"???#L1-3",NULL, 5, 6000} },
                   { "15050901002", {u8"???#L2-3", NULL,5, 6000} },
                   { "15050901003", {u8"???#L3-3",NULL, 5, 6000} },
                   { "15050901004", {u8"???#L0-0",NULL, 5, 6000} },
                   { "15050901006", {u8"???#D1-3",NULL, 5, 6000} },
                   { "15050901007", {u8"???#D2-3",NULL, 5, 6000} },
                   { "15050901008", {u8"???#D3-3",NULL, 5, 6000} },

                  //钥匙大类

                  // 曼德尔砖
                  { "16110000014", {u8"曼德尔砖-棱镜攻势", DA16110000014, 6, 0} }, // 曼德尔砖
                  { "16110000017", {u8"曼德尔砖-美杜莎", DA16110000014, 6, 0} }, // 曼德尔砖
                  { "16110000018", {u8"曼德尔砖-电玩高手", DA16110000014, 6, 0} }, // 曼德尔砖

    };
}
